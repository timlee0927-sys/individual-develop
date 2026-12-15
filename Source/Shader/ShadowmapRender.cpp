#include "ShadowmapRender.h"
#include "System/Graphics.h"
#include "Camera/Camera.h"
#include "Light.h"
#include <imgui.h>
#include <string>
#include <cassert>
#include "Player/player.h"
#include "Scene/stage.h"
#include "Boss/Boss.h"

static FrustumPlanes ExtractFrustumPlanes(const DirectX::XMFLOAT4X4& vp)
{
	FrustumPlanes fp;
	// Left / Right / Top / Bottom / Near / Far
	auto& m = vp;
	fp.planes[0] = { m._14 + m._11, m._24 + m._21, m._34 + m._31, m._44 + m._41 }; // Left
	fp.planes[1] = { m._14 - m._11, m._24 - m._21, m._34 - m._31, m._44 - m._41 }; // Right
	fp.planes[2] = { m._14 - m._12, m._24 - m._22, m._34 - m._32, m._44 - m._42 }; // Top
	fp.planes[3] = { m._14 + m._12, m._24 + m._22, m._34 + m._32, m._44 + m._42 }; // Bottom
	fp.planes[4] = { m._13,       m._23,       m._33,       m._43 }; // Near
	fp.planes[5] = { m._14 - m._13, m._24 - m._23, m._34 - m._33, m._44 - m._43 }; // Far

	for (auto& p : fp.planes)
	{
		float len = sqrtf(p.x * p.x + p.y * p.y + p.z * p.z);
		if (len > 0) { p.x /= len; p.y /= len; p.z /= len; p.w /= len; }
	}
	return fp;
}

bool ShadowmapRendererIsAABBInFrustum(const FrustumPlanes& frustum,
	const DirectX::XMFLOAT3& aabbMin,
	const DirectX::XMFLOAT3& aabbMax)
{
	for (auto& plane : frustum.planes)
	{
		// AABB の最も「前」にある頂点を選ぶ
		DirectX::XMFLOAT3 p;
		p.x = (plane.x >= 0) ? aabbMax.x : aabbMin.x;
		p.y = (plane.y >= 0) ? aabbMax.y : aabbMin.y;
		p.z = (plane.z >= 0) ? aabbMax.z : aabbMin.z;

		float dist = plane.x * p.x + plane.y * p.y + plane.z * p.z + plane.w;
		if (dist < 0) return false; // 完全に外側
	}
	return true;
}

ShadowmapRenderer::ShadowmapRenderer()
{
	
		/*for (auto& it : shadowmapDepthStencil)
		{
			it = std::make_unique<DepthStencil>(SHADOWMAP_SIZE, SHADOWMAP_SIZE);
		}*/
		for (int i = 0; i < ShadowmapCount; ++i)
		{
			shadowmapDepthStencil[i] =
				std::make_unique<DepthStencil>(SHADOWMAP_SIZES[i], SHADOWMAP_SIZES[i]);
		}
	
}


void ShadowmapRenderer::PushRenderContext(RenderContext& rc)
{
	ID3D11DeviceContext* dc = Graphics::Instance().GetDeviceContext();
	ID3D11RenderTargetView* rtv = Graphics::Instance().GetRenderTargetView();
	ID3D11DepthStencilView* dsv = Graphics::Instance().GetDepthStencilView();

	FLOAT color[] = { 0.0f, 0.0f, 0.5f, 1.0f };
	dc->ClearRenderTargetView(rtv, color);
	dc->ClearDepthStencilView(dsv, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
	dc->OMSetRenderTargets(1, &rtv, dsv);

	D3D11_VIEWPORT vp = {};
	vp.Width = Graphics::Instance().GetScreenWidth();
	vp.Height = Graphics::Instance().GetScreenHeight();
	vp.MinDepth = 0.0f;
	vp.MaxDepth = 1.0f;
	dc->RSSetViewports(1, &vp);

	for (int i = 0; i < ShadowmapCount; ++i)
	{
		rc.shadowMapData.shadowMap[i] = shadowmapDepthStencil[i]->GetShaderResourceView().Get();
		rc.shadowMapData.lightViewProjection[i] = lightViewProjection[i];
		rc.shadowMapData.shadowBias[i] = shadowBias[i];
	}

	rc.shadowMapData.shadowColor = shadowColor;
	rc.shadowMapData.lightSizeUV = lightSizeUV;
	rc.shadowMapData.minRadius = minRadius;
	rc.shadowMapData.maxRadius = maxRadius;
	rc.shadowMapData.BLOCKER_COUNT = BLOCKER_COUNT;
	rc.shadowMapData.PCF_COUNT = PCF_COUNT;
	rc.shadowMapData.ContactRadius = ContactRadius;
	rc.shadowMapData.ContactStrength = ContactStrength;
	rc.shadowMapData.shadowMode = shadowMode;
	rc.shadowMapData.csmSplit0 = splitAreaScale[0];
	rc.shadowMapData.csmOverlap = cascadeOverlap;
	{
		DirectX::XMVECTOR eye = DirectX::XMLoadFloat3(&Camera::Instance().GetEye());
		DirectX::XMVECTOR front = DirectX::XMLoadFloat3(&Camera::Instance().GetFront());

		DirectX::XMMATRIX camView = DirectX::XMMatrixLookToLH(
			eye, front, DirectX::XMVectorSet(0, 1, 0, 0));

		DirectX::XMMATRIX camProj = DirectX::XMMatrixPerspectiveFovLH(
			Camera::Instance().GetFovY(),
			Camera::Instance().GetAspect(),
			Camera::Instance().GetNearZ(),
			Camera::Instance().GetFarZ()
		);

		DirectX::XMFLOAT4X4 camVP;
		DirectX::XMStoreFloat4x4(&camVP, camView * camProj);

		rc.enableFrustumCulling = enableFrustum_model;
		rc.frustum = ExtractFrustumPlanes(camVP);
	}
}

void ShadowmapRenderer::RenderShadowmap(Light* mainDirectionalLight)
{
	if (!mainDirectionalLight)
		return;

	Graphics& graphics = Graphics::Instance();
	ID3D11DeviceContext* dc = graphics.GetDeviceContext();

	ID3D11ShaderResourceView* nullSRV[ShadowmapCount] = {};
	dc->PSSetShaderResources(6, ShadowmapCount, nullSRV);

	// model scale が小さいほど、値も小さくする
	float splitAreaTable[] =
	{
		Camera::Instance().GetNearZ(),
		splitAreaScale[0],
		splitAreaScale[1],
		splitAreaScale[2],
		Camera::Instance().GetFarZ(),
	};

	//assert(ShadowmapCount == 2);

	DirectX::XMMATRIX viewMatrix;
	DirectX::XMMATRIX projectionMatrix;
	DirectX::XMMATRIX viewProjectionMatrix;

	FrustumPlanes cameraFrustum;
	{
		DirectX::XMVECTOR eye = DirectX::XMLoadFloat3(&Camera::Instance().GetEye());
		DirectX::XMVECTOR front = DirectX::XMLoadFloat3(&Camera::Instance().GetFront());

		DirectX::XMMATRIX camView = DirectX::XMMatrixLookToLH(
			eye, front, DirectX::XMVectorSet(0, 1, 0, 0));

		DirectX::XMMATRIX camProj = DirectX::XMMatrixPerspectiveFovLH(
			Camera::Instance().GetFovY(),
			Camera::Instance().GetAspect(),
			Camera::Instance().GetNearZ(),
			Camera::Instance().GetFarZ()
		);

		DirectX::XMFLOAT4X4 camVP;
		DirectX::XMStoreFloat4x4(&camVP, camView * camProj);
		cameraFrustum = ExtractFrustumPlanes(camVP);
	}

	{
		DirectX::XMFLOAT3 dir = mainDirectionalLight->GetDirection();
		DirectX::XMVECTOR lightPosition =
			DirectX::XMLoadFloat3(&dir);

		lightPosition = DirectX::XMVectorScale(lightPosition, -1000.0f);

		viewMatrix = DirectX::XMMatrixLookAtLH(
			lightPosition,
			DirectX::XMVectorSet(0.0f, 0.0f, 0.0f, 0.0f),
			DirectX::XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f)
		);


		projectionMatrix = DirectX::XMMatrixOrthographicLH(
			100.0f,
			100.0f,
			1.0f,
			2000.0f
		);

		viewProjectionMatrix = viewMatrix * projectionMatrix;
	}

	for (int i = 0; i < ShadowmapCount; ++i)
	{
		float nearDepth = splitAreaTable[i + 0];
		float farDepth = splitAreaTable[i + 1];
		if (i == 1)
		{
			const float overlap = (std::max)(0.0f, cascadeOverlap);

			nearDepth = (std::max)( Camera::Instance().GetNearZ(),splitAreaScale[0] - overlap);
		}

		ID3D11RenderTargetView* rtv = nullptr;
		ID3D11DepthStencilView* dsv =
			shadowmapDepthStencil[i]->GetDepthStencilView().Get();

		dc->ClearDepthStencilView(
			dsv,
			D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL,
			1.0f,
			0
		);

		dc->OMSetRenderTargets(0, &rtv, dsv);

		DirectX::XMVECTOR vertex[8];

		{
			float nearY = tanf(Camera::Instance().GetFovY() / 2.0f) * nearDepth;
			float nearX = nearY * Camera::Instance().GetAspect();

			float farY = tanf(Camera::Instance().GetFovY() / 2.0f) * farDepth;
			float farX = farY * Camera::Instance().GetAspect();

			DirectX::XMVECTOR cameraEye =
				DirectX::XMLoadFloat3(&Camera::Instance().GetEye());

			DirectX::XMVECTOR cameraFront =
				DirectX::XMLoadFloat3(&Camera::Instance().GetFront());

			DirectX::XMVECTOR cameraRight =
				DirectX::XMLoadFloat3(&Camera::Instance().GetRight());

			DirectX::XMVECTOR cameraUp =
				DirectX::XMLoadFloat3(&Camera::Instance().GetUp());

			DirectX::XMVECTOR nearPosition =
				DirectX::XMVectorAdd(
					cameraEye,
					DirectX::XMVectorScale(cameraFront, nearDepth)
				);

			DirectX::XMVECTOR farPosition =
				DirectX::XMVectorAdd(
					cameraEye,
					DirectX::XMVectorScale(cameraFront, farDepth)
				);

			vertex[0] = DirectX::XMVectorAdd(
				nearPosition,
				DirectX::XMVectorAdd(
					DirectX::XMVectorScale(cameraUp, +nearY),
					DirectX::XMVectorScale(cameraRight, +nearX)
				)
			);

			vertex[1] = DirectX::XMVectorAdd(
				nearPosition,
				DirectX::XMVectorAdd(
					DirectX::XMVectorScale(cameraUp, +nearY),
					DirectX::XMVectorScale(cameraRight, -nearX)
				)
			);

			vertex[2] = DirectX::XMVectorAdd(
				nearPosition,
				DirectX::XMVectorAdd(
					DirectX::XMVectorScale(cameraUp, -nearY),
					DirectX::XMVectorScale(cameraRight, +nearX)
				)
			);

			vertex[3] = DirectX::XMVectorAdd(
				nearPosition,
				DirectX::XMVectorAdd(
					DirectX::XMVectorScale(cameraUp, -nearY),
					DirectX::XMVectorScale(cameraRight, -nearX)
				)
			);

			vertex[4] = DirectX::XMVectorAdd(
				farPosition,
				DirectX::XMVectorAdd(
					DirectX::XMVectorScale(cameraUp, +farY),
					DirectX::XMVectorScale(cameraRight, +farX)
				)
			);

			vertex[5] = DirectX::XMVectorAdd(
				farPosition,
				DirectX::XMVectorAdd(
					DirectX::XMVectorScale(cameraUp, +farY),
					DirectX::XMVectorScale(cameraRight, -farX)
				)
			);

			vertex[6] = DirectX::XMVectorAdd(
				farPosition,
				DirectX::XMVectorAdd(
					DirectX::XMVectorScale(cameraUp, -farY),
					DirectX::XMVectorScale(cameraRight, +farX)
				)
			);

			vertex[7] = DirectX::XMVectorAdd(
				farPosition,
				DirectX::XMVectorAdd(
					DirectX::XMVectorScale(cameraUp, -farY),
					DirectX::XMVectorScale(cameraRight, -farX)
				)
			);
		}

		DirectX::XMFLOAT3 vertexMin(FLT_MAX, FLT_MAX, FLT_MAX);
		DirectX::XMFLOAT3 vertexMax(-FLT_MAX, -FLT_MAX, -FLT_MAX);

		for (auto& v : vertex)
		{
			DirectX::XMFLOAT3 p;
			DirectX::XMStoreFloat3(
				&p,
				DirectX::XMVector3TransformCoord(v, viewProjectionMatrix)
			);

			vertexMin.x = min(vertexMin.x, p.x);
			vertexMin.y = min(vertexMin.y, p.y);
			vertexMin.z = min(vertexMin.z, p.z);

			vertexMax.x = max(vertexMax.x, p.x);
			vertexMax.y = max(vertexMax.y, p.y);
			vertexMax.z = max(vertexMax.z, p.z);
		}

		DirectX::XMFLOAT4X4 clopMatrix;

		{
			float xScale = 2.0f / (vertexMax.x - vertexMin.x);
			float yScale = 2.0f / (vertexMax.y - vertexMin.y);

			float xOffset = -0.5f * (vertexMax.x + vertexMin.x) * xScale;
			float yOffset = -0.5f * (vertexMax.y + vertexMin.y) * yScale;

			clopMatrix._11 = xScale;
			clopMatrix._12 = 0.0f;
			clopMatrix._13 = 0.0f;
			clopMatrix._14 = 0.0f;

			clopMatrix._21 = 0.0f;
			clopMatrix._22 = yScale;
			clopMatrix._23 = 0.0f;
			clopMatrix._24 = 0.0f;

			clopMatrix._31 = 0.0f;
			clopMatrix._32 = 0.0f;
			clopMatrix._33 = 1.0f;
			clopMatrix._34 = 0.0f;

			clopMatrix._41 = xOffset;
			clopMatrix._42 = yOffset;
			clopMatrix._43 = 0.0f;
			clopMatrix._44 = 1.0f;
		}

		DirectX::XMMATRIX cropMatrix =
			DirectX::XMLoadFloat4x4(&clopMatrix);

		DirectX::XMMATRIX lightVP =
			viewMatrix * projectionMatrix * cropMatrix;

		float texelSize = 2.0f / static_cast<float>(SHADOWMAP_SIZES[i]);

		DirectX::XMVECTOR origin =
			DirectX::XMVectorSet(0.0f, 0.0f, 0.0f, 1.0f);

		origin = DirectX::XMVector4Transform(origin, lightVP);

		float originX = DirectX::XMVectorGetX(origin);
		float originY = DirectX::XMVectorGetY(origin);

		float snapX = roundf(originX / texelSize) * texelSize - originX;
		float snapY = roundf(originY / texelSize) * texelSize - originY;

		DirectX::XMMATRIX snapMatrix =
			DirectX::XMMatrixTranslation(snapX, snapY, 0.0f);

		lightVP = lightVP * snapMatrix;

		DirectX::XMStoreFloat4x4(&lightViewProjection[i], lightVP);


		
		
		D3D11_VIEWPORT vp = {};
		vp.Width = static_cast<float>(shadowmapDepthStencil[i]->GetWidth());
		vp.Height = static_cast<float>(shadowmapDepthStencil[i]->GetHeight());
		vp.MinDepth = 0.0f;
		vp.MaxDepth = 1.0f;
		dc->RSSetViewports(1, &vp);

		RenderContext rc;
		rc.deviceContext = dc;
		rc.renderState = graphics.GetRenderState();
		rc.camera = &Camera::Instance();
		rc.enableFrustumCulling = enableFrustum;
		rc.frustum = cameraFrustum; 


		DirectX::XMStoreFloat4x4(&rc.view, viewMatrix);

		// 重要：shadow map 描画時も snapMatrix を掛ける
		DirectX::XMStoreFloat4x4(
			&rc.projection,
			projectionMatrix * cropMatrix * snapMatrix
		);

		ModelRenderer* modelRenderer = graphics.GetModelRenderer();

		Player::Instance().RenderShadow(rc, modelRenderer);
		Boss::Instance().RenderShadow(rc, modelRenderer);
		Stage::Instance().RenderShadow(rc, modelRenderer);
		modelRenderer->Render(rc);
	}
}


void ShadowmapRenderer::DrawDebugGUI() 
{
	const char* Mode[] = { "PCF", "PCSS", "PCSS & Contact" };
	if (ImGui::BeginCombo("Mode", Mode[shadowMode])) // 現在選択中の項目を Label に表示
	{
		for (int n = 0; n < IM_ARRAYSIZE(Mode); n++)
		{
			bool is_selected = (shadowMode == n);
			if (ImGui::Selectable(Mode[n], is_selected))
			{
				shadowMode = n;
			}
			if (is_selected)
				ImGui::SetItemDefaultFocus(); // マウスまたはキーボードのフォーカス
		}
		ImGui::EndCombo();
	}
	ImGui::Checkbox("enableFrustum", &enableFrustum);
	ImGui::Checkbox("enableFrustum_model", &enableFrustum_model);
	ImGui::DragInt("BLOCK", &BLOCKER_COUNT,1,0,64);
	ImGui::DragInt("PCF", &PCF_COUNT, 1, 0, 104);
	ImGui::DragFloat("lightSizeUV", &lightSizeUV,0.1f,120.0f);
	ImGui::DragFloat("minRadius", &minRadius,0.1f,0.0f,1000.0f);
	ImGui::DragFloat("maxRadius", &maxRadius,0.1f,0.0f,1000.0f);
	ImGui::DragFloat("ContactRadius", &ContactRadius, 0.01f, 0.0f, 10.0f);
	ImGui::DragFloat("ContactStrength", &ContactStrength,0.01f,0.0f,10.0f);
	ImGui::ColorEdit3("Color", &shadowColor.x);
	for (int i = 0; i < 3; ++i)
	{
		ImGui::DragFloat((std::string("SplitAreaScale") + std::to_string(i)).c_str(),
			&splitAreaScale[i], 1.0f, 1.0f, 1000.0f);
	}
	for (int i = 0; i < ShadowmapCount; ++i)
	{
		ImGui::DragFloat((std::string("Bias") + std::to_string(i)).c_str(),
			&shadowBias[i], 0.000001f, 0.000001f, 0.001f);
	}
	ImGui::DragFloat("CascadeOverlap",&cascadeOverlap,0.01f, 0.0f, 5.0f);
	ImGui::Text("texture");
	for (int i = 0; i < ShadowmapCount; ++i)
	{
		ImGui::Image(shadowmapDepthStencil[i]->GetShaderResourceView().Get(), { 128,128 },{0,0 }, { 1, 1 }, { 1, 1, 1, 1 });
		ImGui::SameLine();
	}
	ImGui::Separator();
	
	
}


