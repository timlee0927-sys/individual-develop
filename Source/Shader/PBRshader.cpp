#include "System/Misc.h"
#include "System/GpuResourceUtils.h"
#include "PBRShader.h"

PBRShader::PBRShader(ID3D11Device* device)
{

	// 頂点シェーダー
	GpuResourceUtils::LoadVertexShader(
		device,
		"Data/Shader/LambertVS.cso",
		Model::InputElementDescs.data(),
		static_cast<UINT>(Model::InputElementDescs.size()),
		inputLayout.GetAddressOf(),
		vertexShader.GetAddressOf());

	// ピクセルシェーダー
	GpuResourceUtils::LoadPixelShader(
		device,
		"Data/Shader/PBR_ps.cso",
		pixelShader.GetAddressOf());

	// メッシュ用定数バッファ
	{
		
		GpuResourceUtils::CreateConstantBuffer(
			device,
			sizeof(CbScene),
			sceneConstantBuffer.GetAddressOf());

		GpuResourceUtils::CreateConstantBuffer(
			device,
			sizeof(CbShadowMap),
			shadowMapConstantBuffer.GetAddressOf());
	}

	D3D11_TEXTURE2D_DESC desc;
	GpuResourceUtils::LoadTexture(device,"Data/Noise/dissolve_animation.png",
		noiseTextureSRV.GetAddressOf(),&desc);
}

// 開始処理
void PBRShader::Begin(const RenderContext& rc)
{
	ID3D11ShaderResourceView* nullSrvs[5] = { nullptr };
	rc.deviceContext->PSSetShaderResources(0, 5, nullSrvs);

	ID3D11DeviceContext* dc = rc.deviceContext;

	const float blend_factor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
	//dc->OMSetBlendState(rc.renderState->GetBlendState(BlendState::Transparency), blend_factor, 0xFFFFFFFF);
	//dc->OMSetDepthStencilState(rc.renderState->GetDepthStencilState(DepthState::TestOnly ), 0)
	//dc->RSSetState(rc.renderState->GetRasterizerState(RasterizerState::SolidCullBack));
	ID3D11SamplerState* samplerStates[] =
	{
		rc.renderState->GetSamplerState(SamplerState::LinearWrap),
		rc.renderState->GetSamplerState(SamplerState::PointBorder),
	};
	dc->PSSetSamplers(0, ARRAYSIZE(samplerStates), samplerStates);

	// シーン用定数バッファ更新
	{

		CbScene cbScene{};
		DirectX::XMMATRIX V = DirectX::XMLoadFloat4x4(&rc.view);
		DirectX::XMMATRIX P = DirectX::XMLoadFloat4x4(&rc.projection);
		DirectX::XMStoreFloat4x4(&cbScene.view_transform, V);
		DirectX::XMStoreFloat4x4(&cbScene.projection_transform, P);
		DirectX::XMStoreFloat4x4(&cbScene.viewProjection, V * P);

		cbScene.ambientLightColor = rc.ambientLightColor; 


		cbScene.directionalLightData = { rc.directionalLightData.direction,rc.directionalLightData.color };

		memcpy_s(cbScene.pointLightData,
			sizeof(cbScene.pointLightData),
			rc.pointLightData,
			sizeof(rc.pointLightData));
		cbScene.pointLightCount = rc.pointLightCount;

		memcpy_s(cbScene.spotLightData,
			sizeof(cbScene.spotLightData),
			rc.spotLightData,
			sizeof(rc.spotLightData));
		cbScene.spotLightCount = rc.spotLightCount;

		const DirectX::XMFLOAT3& eye = rc.camera->GetEye();
		cbScene.cameraPosition.x = eye.x;
		cbScene.cameraPosition.y = eye.y;
		cbScene.cameraPosition.z = eye.z;

		dc->UpdateSubresource(sceneConstantBuffer.Get(), 0, 0, &cbScene, 0, 0);
	}


	// シャドウマップ用定数バッファ更新
	{
		CbShadowMap cbShadowMap{};
		cbShadowMap.shadowColor = rc.shadowMapData.shadowColor;
		for (int i = 0; i < ShadowmapCount; ++i)
		{
			assert(ShadowmapCount <= 4);
			(&cbShadowMap.shadowBias.x)[i] = rc.shadowMapData.shadowBias[i];
			cbShadowMap.lightViewProjection[i] = rc.shadowMapData.lightViewProjection[i];
		}
		cbShadowMap.lightSizeUV = rc.shadowMapData.lightSizeUV;
		cbShadowMap.MinRadius = rc.shadowMapData.minRadius;
		cbShadowMap.MaxRadius = rc.shadowMapData.maxRadius;
		cbShadowMap.BLOCKER_COUNT = rc.shadowMapData.BLOCKER_COUNT;
		cbShadowMap.PCF_COUNT = rc.shadowMapData.PCF_COUNT;
		cbShadowMap.ContactRadius = rc.shadowMapData.ContactRadius;
		cbShadowMap.ContactStrength = rc.shadowMapData.ContactStrength;
		cbShadowMap.shadowMode = rc.shadowMapData.shadowMode;
		cbShadowMap.csmCameraForward = Camera::Instance().GetFront();
		cbShadowMap.csmSplit0 = rc.shadowMapData.csmSplit0;
		cbShadowMap.csmOverlap = rc.shadowMapData.csmOverlap;


		dc->UpdateSubresource(shadowMapConstantBuffer.Get(), 0, 0, &cbShadowMap, 0, 0);
	}
	// シェーダー設定
	dc->IASetInputLayout(inputLayout.Get());
	dc->VSSetShader(vertexShader.Get(), nullptr, 0);
	dc->PSSetShader(pixelShader.Get(), nullptr, 0);

	// 定数バッファ設定
	ID3D11Buffer* cbs[] =
	{
		sceneConstantBuffer.Get(),
		shadowMapConstantBuffer.Get(),

	};
	dc->PSSetConstantBuffers(0, _countof(cbs), cbs);
	dc->VSSetConstantBuffers(0, _countof(cbs), cbs);

	ID3D11ShaderResourceView* shadowSrvs[ShadowmapCount];
	for (int i = 0; i < ShadowmapCount; ++i)
	{
		shadowSrvs[i] = rc.shadowMapData.shadowMap[i];
	}
	dc->PSSetShaderResources(15, ShadowmapCount, shadowSrvs);

	ID3D11ShaderResourceView* noiseSRV = noiseTextureSRV.Get();
	dc->PSSetShaderResources(23, 1, &noiseSRV);
}

// 更新処理
void PBRShader::Update(const RenderContext& rc, const Model::Mesh& mesh)
{
	
}

// 描画終了
void PBRShader::End(const RenderContext& rc)
{
	ID3D11DeviceContext* dc = rc.deviceContext;

	// シェーダー設定解除
	dc->VSSetShader(nullptr, nullptr, 0);
	dc->PSSetShader(nullptr, nullptr, 0);
	dc->IASetInputLayout(nullptr);

	// 定数バッファ設定解除
	ID3D11Buffer* cbs[] = { nullptr };
	dc->PSSetConstantBuffers(0, _countof(cbs), cbs);

	// シェーダーリソースビュー設定解除
	ID3D11ShaderResourceView* srvs[] = { nullptr, nullptr,nullptr, nullptr,nullptr };
	dc->PSSetShaderResources(0, _countof(srvs), srvs);
	ID3D11ShaderResourceView* nullShadowSrvs[ShadowmapCount] = {};
	dc->PSSetShaderResources(15,ShadowmapCount,nullShadowSrvs);
	ID3D11ShaderResourceView* nullSRV = nullptr;
	dc->PSSetShaderResources(23, 1, &nullSRV);
}