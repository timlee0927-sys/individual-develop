#include <algorithm>
#include "Misc.h"
#include "GpuResourceUtils.h"
#include "ModelRenderer.h"
#include "Shader/BasicShader.h"
#include "Shader/LambertShader.h"
#include "Shader/PBRshader.h"
#include "Shader/ShadowmapCasterShader.h"
#include <imgui.h>

// コンストラクタ
ModelRenderer::ModelRenderer(ID3D11Device* device)
{
	

	// シーン用定数バッファ
	GpuResourceUtils::CreateConstantBuffer(
		device,
		sizeof(CbMesh),
		meshConstantBuffer.GetAddressOf());

	GpuResourceUtils::CreateConstantBuffer(
		device,
		sizeof(CBFog),
		fogConstantBuffer.GetAddressOf());

	// スケルトン用定数バッファ
	GpuResourceUtils::CreateConstantBuffer(
		device,
		sizeof(CbSkeleton),
		skeletonConstantBuffer.GetAddressOf());

	// シェーダー生成
	shaders[static_cast<int>(ShaderId::Basic)] = std::make_unique<BasicShader>(device);
	shaders[static_cast<int>(ShaderId::Lambert)] = std::make_unique<LambertShader>(device);
	shaders[static_cast<int>(ShaderId::PBR)] = std::make_unique<PBRShader>(device);
	shaders[static_cast<int>(ShaderId::ShadowmapCaster)] = std::make_unique<ShadowmapCasterShader>(device);

	HRESULT hr{ S_OK };
	D3D11_TEXTURE2D_DESC desc;
	 hr = GpuResourceUtils::LoadTexture(device, "Data/Skybox2/diffuse_iem.dds", 
		diffuse_iem_shader_resource_view.ReleaseAndGetAddressOf(), &desc);
	_ASSERT_EXPR(SUCCEEDED(hr), HRTrace(hr));
	 hr = GpuResourceUtils::LoadTexture(device, "Data/Skybox2/specular_pmrem.dds", 
		specular_pmrem_shader_resource_view.ReleaseAndGetAddressOf(), &desc);
	_ASSERT_EXPR(SUCCEEDED(hr), HRTrace(hr));
	 hr = GpuResourceUtils::LoadTexture(device, "Data/Skybox2/lut_ggx.dds", 
		lut_ggx_shader_resource_view.ReleaseAndGetAddressOf(), &desc);
	_ASSERT_EXPR(SUCCEEDED(hr), HRTrace(hr));

}

// 箱描画
void ModelRenderer::Draw(ShaderId shaderId, std::shared_ptr<Model> model, 
	const PBR_data_override& pbr_data_override,
	const DirectX::XMFLOAT4X4& worldTransform) 
{
	DrawInfo& drawInfo = drawInfos.emplace_back();
	drawInfo.shaderId = shaderId;
	drawInfo.model = model;
	drawInfo.worldTransform = worldTransform;
	drawInfo.pbr_data_override = pbr_data_override;
	
}

// 分割描画
void ModelRenderer::DrawChunks(ShaderId shaderId,
	const std::vector<Model::Mesh>& chunks,
	const PBR_data_override& pbr_data_override,
	const DirectX::XMFLOAT4X4& worldTransform)
{
	for (const auto& chunk : chunks)
	{
		ChunkDrawInfo& info = chunkDrawInfos.emplace_back();
		info.shaderId = shaderId;
		info.mesh = &chunk;
		info.worldTransform = worldTransform;
		info.pbr_data_override = pbr_data_override;
	}
}

// 描画実行
void ModelRenderer::Render(const RenderContext& rc)
{
	ID3D11DeviceContext* dc = rc.deviceContext;

	// 定数バッファ設定
	ID3D11Buffer* vsConstantBuffers[] =
	{
		skeletonConstantBuffer.Get(),
		nullptr,
	};
	
	dc->VSSetConstantBuffers(6, _countof(vsConstantBuffers), vsConstantBuffers);

	// サンプラステート設定
	ID3D11SamplerState* samplerStates[] =
	{
		rc.renderState->GetSamplerState(SamplerState::LinearWrap)
	};
	dc->PSSetSamplers(0, _countof(samplerStates), samplerStates);

	// レンダーステート設定
	dc->OMSetDepthStencilState(rc.renderState->GetDepthStencilState(DepthState::TestAndWrite), 0);
	dc->RSSetState(rc.renderState->GetRasterizerState(RasterizerState::SolidCullBack));

	// メッシュ描画関数
	auto drawMesh = [&](const Model::Mesh& mesh, ModelShader* shader, ShaderId shaderId,
		const DirectX::XMFLOAT4X4& worldTransform, 
		const PBR_data_override& pbr_data_override)
	{

			// ↓ Frustum Culling（追加）
			if (rc.enableFrustumCulling)
			{
				DirectX::XMMATRIX ChunkOffset =
					DirectX::XMMatrixTranslation(mesh.localOffset.x,
						mesh.localOffset.y,
						mesh.localOffset.z);
				// Local AABB → World AABB（8頂点変換）
				DirectX::XMMATRIX W = DirectX::XMLoadFloat4x4(&worldTransform);
				DirectX::XMMATRIX NodeTransform = DirectX::XMLoadFloat4x4(&mesh.node->worldTransform);
				DirectX::XMMATRIX FinalW = NodeTransform * W* ChunkOffset;
				const auto& lo = mesh.aabbMin;
				const auto& hi = mesh.aabbMax;

				DirectX::XMFLOAT3 corners[8] = {
					{lo.x,lo.y,lo.z},{hi.x,lo.y,lo.z},
					{lo.x,hi.y,lo.z},{hi.x,hi.y,lo.z},
					{lo.x,lo.y,hi.z},{hi.x,lo.y,hi.z},
					{lo.x,hi.y,hi.z},{hi.x,hi.y,hi.z},
				};

				DirectX::XMFLOAT3 wMin(FLT_MAX, FLT_MAX, FLT_MAX);
				DirectX::XMFLOAT3 wMax(-FLT_MAX, -FLT_MAX, -FLT_MAX);
				for (auto& c : corners)
				{
					DirectX::XMFLOAT3 p;
					DirectX::XMStoreFloat3(&p,
						DirectX::XMVector3TransformCoord(DirectX::XMLoadFloat3(&c), FinalW));
					wMin.x = min(wMin.x, p.x); wMin.y = min(wMin.y, p.y); wMin.z = min(wMin.z, p.z);
					wMax.x = max(wMax.x, p.x); wMax.y = max(wMax.y, p.y); wMax.z = max(wMax.z, p.z);
				}

				// 各 plane に対して AABB の最近点が外側なら skip
				bool outside = false;
				for (const auto& plane : rc.frustum.planes)
				{
					DirectX::XMFLOAT3 p;
					p.x = (plane.x >= 0) ? wMax.x : wMin.x;
					p.y = (plane.y >= 0) ? wMax.y : wMin.y;
					p.z = (plane.z >= 0) ? wMax.z : wMin.z;
					if (plane.x * p.x + plane.y * p.y + plane.z * p.z + plane.w < 0)
					{
						outside = true;
						break;
					}
				}
				if (outside) return; // ← スキップ
			}

		// 頂点バッファ設定
		UINT stride = sizeof(Model::Vertex);
		UINT offset = 0;
		dc->IASetVertexBuffers(0, 1, mesh.vertexBuffer.GetAddressOf(), &stride, &offset);
		dc->IASetIndexBuffer(mesh.indexBuffer.Get(), DXGI_FORMAT_R32_UINT, 0);
		dc->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

		// スケルトン用定数バッファ更新
		CbSkeleton cbSkeleton{};
		DirectX::XMMATRIX World = DirectX::XMLoadFloat4x4(&worldTransform);
		if (mesh.bones.size() > 0)
		{
			for (size_t i = 0; i < mesh.bones.size(); ++i)
			{
				const Model::Bone& bone = mesh.bones.at(i);
				DirectX::XMMATRIX WorldTransform = DirectX::XMLoadFloat4x4(&bone.node->worldTransform);
				DirectX::XMMATRIX OffsetTransform = DirectX::XMLoadFloat4x4(&bone.offsetTransform);
				DirectX::XMMATRIX BoneTransform = OffsetTransform * WorldTransform * World;
				DirectX::XMStoreFloat4x4(&cbSkeleton.boneTransforms[i], BoneTransform);
			}
		}
		else
		{
			//cbSkeleton.boneTransforms[0] = mesh.node->worldTransform;
			DirectX::XMMATRIX NodeTransform = DirectX::XMLoadFloat4x4(&mesh.node->worldTransform);
			DirectX::XMStoreFloat4x4(&cbSkeleton.boneTransforms[0], NodeTransform * World);
		}
		dc->UpdateSubresource(skeletonConstantBuffer.Get(), 0, 0, &cbSkeleton, 0, 0);

        if (shaderId == ShaderId::ShadowmapCaster)
        {
            dc->DrawIndexed(static_cast<UINT>(mesh.indices.size()), 0, 0);
            return;
        }

		// 更新
		shader->Update(rc, mesh);
		{
            CBFog fog{};
            fog.fogColor = rc.fogData.fogColor;
            fog.fogDensity = rc.fogData.fogDensity;
            fog.fogHeight = rc.fogData.fogHeight;
            fog.gama = rc.fogData.gama;
			dc->UpdateSubresource(fogConstantBuffer.Get(), 0, 0, &fog, 0, 0);
			dc->VSSetConstantBuffers(3, 1, fogConstantBuffer.GetAddressOf());
			dc->PSSetConstantBuffers(3, 1, fogConstantBuffer.GetAddressOf());
		}

		// メッシュ用定数バッファ更新
		{
			CbMesh cbMesh{};
			cbMesh.materialColor = mesh.material->baseColor;
			cbMesh.emissiveColor = mesh.material->emissiveColor;
			cbMesh.alphaCutoff = mesh.material->alphaCutoff;
			cbMesh.alphaMode = static_cast<int>(mesh.material->alphaMode);
			cbMesh.baseIndex = mesh.material->baseIndex;
			cbMesh.normalIndex = mesh.material->normalIndex;
			cbMesh.emissiveIndex = mesh.material->emissiveIndex;
			cbMesh.occlusionIndex = mesh.material->occlusionIndex;
			cbMesh.metalnessRoughnessIndex = mesh.material->metalnessRoughnessIndex;
			cbMesh.pbr_data_override = pbr_data_override;
            // Apply cracks to solid textured surfaces, not eye corneas or foliage cards.
            if (mesh.material->alphaMode != Model::AlphaMode::Opaque ||
                mesh.material->baseIndex < 0)
            {
                cbMesh.pbr_data_override.damageAmount = 0.0f;
            }
			cbMesh.pbr_data_override.metalness = mesh.material->metalness + pbr_data_override.metalness;
			cbMesh.pbr_data_override.roughness = mesh.material->roughness + pbr_data_override.roughness;

			dc->UpdateSubresource(meshConstantBuffer.Get(), 0, 0, &cbMesh, 0, 0);
			ID3D11Buffer* meshCb = meshConstantBuffer.Get();
			dc->PSSetConstantBuffers(2, 1, &meshCb);
			dc->VSSetConstantBuffers(2, 1, &meshCb);
		}
		

		// シェーダーリソースビュー設定
		ID3D11ShaderResourceView* srvs[] =
		{
			mesh.material->baseMap.Get(),
			mesh.material->normalMap.Get(),
			mesh.material->emissiveMap.Get(),
			mesh.material->occlusionMap.Get(),
			mesh.material->metalnessRoughnessMap.Get(),
			mesh.material->bumpMap.Get(),

		};
		dc->PSSetShaderResources(0, _countof(srvs), srvs);

		ID3D11ShaderResourceView* IBL[] =
		{
			diffuse_iem_shader_resource_view.Get(),
				specular_pmrem_shader_resource_view.Get(),
				lut_ggx_shader_resource_view.Get(),

		};
		dc->PSSetShaderResources(20, _countof(IBL), IBL);
		// 描画

		dc->DrawIndexed(static_cast<UINT>(mesh.indices.size()), 0, 0);
	};

	DirectX::XMVECTOR CameraPosition = DirectX::XMLoadFloat3(&rc.camera->GetEye());
	DirectX::XMVECTOR CameraFront = DirectX::XMLoadFloat3(&rc.camera->GetFront());

	// ブレンドステート設定
	dc->OMSetBlendState(rc.renderState->GetBlendState(BlendState::Opaque), nullptr, 0xFFFFFFFF);

	// 不透明描画処理
	for (DrawInfo& drawInfo : drawInfos)
	{
		ModelShader* shader = shaders[static_cast<int>(drawInfo.shaderId)].get();
		shader->Begin(rc);

		for (const Model::Mesh& mesh : drawInfo.model->GetMeshes())
		{
			// 半透明メッシュ登録
			if (mesh.material->alphaMode == Model::AlphaMode::Blend ||
				(mesh.material->baseColor.w > 0.01f && mesh.material->baseColor.w < 0.99f))
			{
				

				if (rc.enableFrustumCulling)
				{
					DirectX::XMMATRIX W = DirectX::XMLoadFloat4x4(&drawInfo.worldTransform);
					DirectX::XMMATRIX NodeTransform = DirectX::XMLoadFloat4x4(&mesh.node->worldTransform);
					DirectX::XMMATRIX FinalW = NodeTransform * W;

					const auto& lo = mesh.aabbMin;
					const auto& hi = mesh.aabbMax;

					DirectX::XMFLOAT3 corners[8] = {
						{lo.x,lo.y,lo.z},{hi.x,lo.y,lo.z},
						{lo.x,hi.y,lo.z},{hi.x,hi.y,lo.z},
						{lo.x,lo.y,hi.z},{hi.x,lo.y,hi.z},
						{lo.x,hi.y,hi.z},{hi.x,hi.y,hi.z},
					};

					DirectX::XMFLOAT3 wMin(FLT_MAX, FLT_MAX, FLT_MAX);
					DirectX::XMFLOAT3 wMax(-FLT_MAX, -FLT_MAX, -FLT_MAX);
					for (auto& c : corners)
					{
						DirectX::XMFLOAT3 p;
						DirectX::XMStoreFloat3(&p,
							DirectX::XMVector3TransformCoord(DirectX::XMLoadFloat3(&c), FinalW));
						wMin.x = min(wMin.x, p.x); wMin.y = min(wMin.y, p.y); wMin.z = min(wMin.z, p.z);
						wMax.x = max(wMax.x, p.x); wMax.y = max(wMax.y, p.y); wMax.z = max(wMax.z, p.z);
					}

					bool outside = false;
					for (const auto& plane : rc.frustum.planes)
					{
						DirectX::XMFLOAT3 p;
						p.x = (plane.x >= 0) ? wMax.x : wMin.x;
						p.y = (plane.y >= 0) ? wMax.y : wMin.y;
						p.z = (plane.z >= 0) ? wMax.z : wMin.z;
						if (plane.x * p.x + plane.y * p.y + plane.z * p.z + plane.w < 0)
						{
							outside = true; break;
						}
					}
					if (outside) continue; // ← 透明メッシュも skip
				}
				TransparencyDrawInfo& transparencyDrawInfo = transparencyDrawInfos.emplace_back();
				transparencyDrawInfo.shaderId = drawInfo.shaderId;
				transparencyDrawInfo.mesh = &mesh;
				// カメラとの距離を算出
				DirectX::XMVECTOR NodePos = DirectX::XMVectorSet(
					mesh.node->worldTransform._41,
					mesh.node->worldTransform._42,
					mesh.node->worldTransform._43,
					0.0f);
				DirectX::XMMATRIX World = DirectX::XMLoadFloat4x4(&drawInfo.worldTransform);
				DirectX::XMVECTOR Position = DirectX::XMVector4Transform(NodePos, World);
				DirectX::XMVECTOR Vec = DirectX::XMVectorSubtract(Position, CameraPosition);
				transparencyDrawInfo.distance = DirectX::XMVectorGetX(DirectX::XMVector3Dot(CameraFront, Vec));
				transparencyDrawInfo.worldTransform = drawInfo.worldTransform;
				transparencyDrawInfo.pbr_data_override = drawInfo.pbr_data_override;

				continue;
			}

			// 描画
			drawMesh(mesh, shader, drawInfo.shaderId, drawInfo.worldTransform, drawInfo.pbr_data_override);
		}

		shader->End(rc);
	}

	if (!chunkDrawInfos.empty())
	{
		// shaderId でソート（同じ shader をまとめる）
		std::sort(chunkDrawInfos.begin(), chunkDrawInfos.end(),
			[](const ChunkDrawInfo& a, const ChunkDrawInfo& b) {
				return static_cast<int>(a.shaderId) < static_cast<int>(b.shaderId);
			});

		ModelShader* currentShader = nullptr;
		for (ChunkDrawInfo& info : chunkDrawInfos)
		{
			ModelShader* shader = shaders[static_cast<int>(info.shaderId)].get();
			if (shader != currentShader)
			{
				if (currentShader) currentShader->End(rc);
				shader->Begin(rc);
				currentShader = shader;
			}
			drawMesh(*info.mesh, shader, info.shaderId, info.worldTransform, info.pbr_data_override);
		}
		if (currentShader) currentShader->End(rc);
		chunkDrawInfos.clear();
	}

	drawInfos.clear();
	
	// ブレンドステート設定
	dc->OMSetBlendState(rc.renderState->GetBlendState(BlendState::Transparency), nullptr, 0xFFFFFFFF);
	dc->OMSetDepthStencilState(rc.renderState->GetDepthStencilState(DepthState::TestOnly), 0);

	dc->RSSetState(rc.renderState->GetRasterizerState(RasterizerState::SolidCullBack));
	// カメラから遠い順にソート
	std::sort(transparencyDrawInfos.begin(), transparencyDrawInfos.end(),
		[](const TransparencyDrawInfo& lhs, const TransparencyDrawInfo& rhs)
		{
			return lhs.distance > rhs.distance;
		});

	// 半透明描画処理
	for (const TransparencyDrawInfo& transparencyDrawInfo : transparencyDrawInfos)
	{

		ModelShader* shader = shaders[static_cast<int>(transparencyDrawInfo.shaderId)].get();

		shader->Begin(rc);

		drawMesh(*transparencyDrawInfo.mesh, shader, transparencyDrawInfo.shaderId,transparencyDrawInfo.worldTransform, transparencyDrawInfo.pbr_data_override);

		shader->End(rc);
	}
	transparencyDrawInfos.clear();

	dc->RSSetState(rc.renderState->GetRasterizerState(RasterizerState::SolidCullBack));
	dc->OMSetDepthStencilState(rc.renderState->GetDepthStencilState(DepthState::TestAndWrite), 0);
	// 定数バッファ設定解除
	for (ID3D11Buffer*& vsConstantBuffer : vsConstantBuffers) { vsConstantBuffer = nullptr; }
	dc->VSSetConstantBuffers(6, _countof(vsConstantBuffers), vsConstantBuffers);

	// サンプラステート設定解除
	for (ID3D11SamplerState*& samplerState : samplerStates) { samplerState = nullptr; }
	dc->PSSetSamplers(0, _countof(samplerStates), samplerStates);
}

void ModelRenderer::DrawDebugGUI()
{
}