#include "System/Misc.h"
#include "System/GpuResourceUtils.h"
#include "System/Graphics.h"
#include "System/Browse.h"
#include "EffectMeshRender.h"
#include <imgui.h>

// コンストラクタ
EffectMeshRenderer::EffectMeshRenderer(ID3D11Device* device)
{
	// 入力レイアウト
	D3D11_INPUT_ELEMENT_DESC inputElementDesc[] =
	{
		{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,    0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	};

	// 頂点シェーダー
	GpuResourceUtils::LoadVertexShader(
		device,
		"Data/Shader/EffectMeshRenderVS.cso",
		inputElementDesc,
		_countof(inputElementDesc),
		inputLayout.GetAddressOf(),
		vertexShader.GetAddressOf());

	// ピクセルシェーダー
	GpuResourceUtils::LoadPixelShader(
		device,
		"Data/Shader/EffectMeshRenderPS.cso",
		pixelShader.GetAddressOf());

	// 定数バッファ
	GpuResourceUtils::CreateConstantBuffer(
		device,
		sizeof(CbMesh),
		constantBuffer.GetAddressOf());

	GpuResourceUtils::CreateConstantBuffer(
		device,
		sizeof(CbEffectParms),
		effectparmsBuffer.GetAddressOf());
	
	
	// 球メッシュ生成
	CreateSphereMesh(device, 1.0f, 32);

}

void EffectMeshRenderer::AddTexture(ID3D11Device* device, const char* filename, ID3D11ShaderResourceView** srv)
{
	HRESULT hr = S_OK;
	// テクスチャの生成	
	if (filename != nullptr && filename[0] != '\0')
	{
		// テクスチャファイル読み込み
		D3D11_TEXTURE2D_DESC desc;
		hr = GpuResourceUtils::LoadTexture(device, filename, srv, &desc);
		_ASSERT_EXPR(SUCCEEDED(hr), HRTrace(hr));
	}
	else
	{
		// ダミーテクスチャ生成
		D3D11_TEXTURE2D_DESC desc;
		hr = GpuResourceUtils::CreateDummyTexture(device, 0xFFFFFFFF, srv,
			&desc);
		_ASSERT_EXPR(SUCCEEDED(hr), HRTrace(hr));

	}

}

// メッシュ生成
void EffectMeshRenderer::CreateMesh(ID3D11Device* device, const std::vector<EffectVertex>& vertices, Mesh& mesh)
{
	D3D11_BUFFER_DESC desc = {};
	desc.ByteWidth = static_cast<UINT>(sizeof(EffectVertex) * vertices.size());
	desc.Usage = D3D11_USAGE_IMMUTABLE;
	desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	desc.CPUAccessFlags = 0;
	desc.MiscFlags = 0;
	desc.StructureByteStride = 0;

	D3D11_SUBRESOURCE_DATA subresourceData = {};
	subresourceData.pSysMem = vertices.data();

	HRESULT hr = device->CreateBuffer(&desc, &subresourceData, mesh.vertexBuffer.GetAddressOf());
	_ASSERT_EXPR(SUCCEEDED(hr), HRTrace(hr));

	mesh.vertexCount = static_cast<UINT>(vertices.size());
}

// 球メッシュ作成
void EffectMeshRenderer::CreateSphereMesh(ID3D11Device* device, float radius, int subdivisions)
{
	std::vector<EffectVertex> fullSphereVertices;
	std::vector<EffectVertex> halfSphereVertices;

	int slices = subdivisions;
	int stacks = subdivisions;
	int halfStacks = subdivisions / 2; // 赤道的位置 (90度)

	for (int i = 0; i < stacks; ++i)
	{
		float phi1 = DirectX::XM_PI * static_cast<float>(i) / stacks;
		float phi2 = DirectX::XM_PI * static_cast<float>(i + 1) / stacks;

		for (int j = 0; j < slices; ++j)
		{
			float theta1 = DirectX::XM_2PI * static_cast<float>(j) / slices;
			float theta2 = DirectX::XM_2PI * static_cast<float>(j + 1) / slices;

			auto getVertex = [radius](float phi, float theta) -> EffectVertex {
				EffectVertex v;
				v.normal.x = sinf(phi) * cosf(theta);
				v.normal.y = cosf(phi);
				v.normal.z = sinf(phi) * sinf(theta);

				v.position.x = v.normal.x * radius;
				v.position.y = v.normal.y * radius;
				v.position.z = v.normal.z * radius;

				v.texcoord.x = theta / DirectX::XM_2PI;
				v.texcoord.y = phi / DirectX::XM_PI; // 全球體 UV
				return v;
				};

			EffectVertex v1 = getVertex(phi1, theta1);
			EffectVertex v2 = getVertex(phi1, theta2);
			EffectVertex v3 = getVertex(phi2, theta1);
			EffectVertex v4 = getVertex(phi2, theta2);

			fullSphereVertices.push_back(v1);
			fullSphereVertices.push_back(v2);
			fullSphereVertices.push_back(v3);
			fullSphereVertices.push_back(v2);
			fullSphereVertices.push_back(v4);
			fullSphereVertices.push_back(v3);

			if (i < halfStacks)
			{
				EffectVertex hv1 = v1; hv1.texcoord.y = phi1 / DirectX::XM_PIDIV2;
				EffectVertex hv2 = v2; hv2.texcoord.y = phi1 / DirectX::XM_PIDIV2;
				EffectVertex hv3 = v3; hv3.texcoord.y = phi2 / DirectX::XM_PIDIV2;
				EffectVertex hv4 = v4; hv4.texcoord.y = phi2 / DirectX::XM_PIDIV2;

				halfSphereVertices.push_back(hv1);
				halfSphereVertices.push_back(hv2);
				halfSphereVertices.push_back(hv3);
				halfSphereVertices.push_back(hv2);
				halfSphereVertices.push_back(hv4);
				halfSphereVertices.push_back(hv3);
			}
		}
	}

	CreateMesh(device, fullSphereVertices, sphereMesh);
	CreateMesh(device, halfSphereVertices, halfsphereMesh);
}

// 球描画
void EffectMeshRenderer::DrawSphere(
	const DirectX::XMFLOAT3& position,
	float radius,
	const DirectX::XMFLOAT4& color, EffectParmsData effectParms, ID3D11ShaderResourceView* psTex,
	ID3D11ShaderResourceView* vsTex, bool isHalfSphere)
{
	Instance& instance = instances.emplace_back();
	instance.mesh = isHalfSphere ? &halfsphereMesh : &sphereMesh;
	instance.color = color;
	instance.effectParms = effectParms;
	instance.psTexture = psTex;
	instance.vsTexture = vsTex;

	DirectX::XMMATRIX S = DirectX::XMMatrixScaling(radius, radius, radius);
	DirectX::XMMATRIX T = DirectX::XMMatrixTranslation(position.x, position.y, position.z);
	DirectX::XMStoreFloat4x4(&instance.worldTransform, S * T);
}

// 描画実行
void EffectMeshRenderer::Render(
	const RenderContext& rc,
	const DirectX::XMFLOAT4X4& view,
	const DirectX::XMFLOAT4X4& projection)
{
	ID3D11DeviceContext* dc = rc.deviceContext;
	dc->OMSetBlendState(rc.renderState->GetBlendState(BlendState::Additive), nullptr, 0xFFFFFFFF);
	dc->OMSetDepthStencilState(rc.renderState->GetDepthStencilState(DepthState::TestOnly), 0);
	
	// シェーダー設定
	dc->VSSetShader(vertexShader.Get(), nullptr, 0);
	dc->PSSetShader(pixelShader.Get(), nullptr, 0);
	dc->IASetInputLayout(inputLayout.Get());

	// 定数バッファ設定
	dc->VSSetConstantBuffers(0, 1, constantBuffer.GetAddressOf());
	dc->PSSetConstantBuffers(0, 1, constantBuffer.GetAddressOf());

	dc->VSSetConstantBuffers(1, 1, effectparmsBuffer.GetAddressOf());
	dc->PSSetConstantBuffers(1, 1, effectparmsBuffer.GetAddressOf());

	ID3D11SamplerState* samplers = rc.renderState->GetSamplerState(SamplerState::LinearWrap);
	dc->PSSetSamplers(0, 1, &samplers);
	dc->VSSetSamplers(0, 1, &samplers);

	// ビュープロジェクション行列作成
	DirectX::XMMATRIX V = DirectX::XMLoadFloat4x4(&view);
	DirectX::XMMATRIX P = DirectX::XMLoadFloat4x4(&projection);
	DirectX::XMMATRIX VP = V * P;

	// プリミティブ設定
	UINT stride = sizeof(EffectVertex);
	UINT offset = 0;
	dc->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	ID3D11ShaderResourceView* depthSRV = rc.depthStencilSRV.Get();
	dc->PSSetShaderResources(1, 1, &depthSRV);

	for (const Instance& instance : instances)
	{
		//load texture
		ID3D11ShaderResourceView* psSRV = instance.psTexture;
		dc->PSSetShaderResources(0, 1, &psSRV);

		ID3D11ShaderResourceView* vsSRV = instance.vsTexture;
		dc->VSSetShaderResources(0, 1, &vsSRV);

		dc->IASetVertexBuffers(0, 1, instance.mesh->vertexBuffer.GetAddressOf(), &stride, &offset);

		DirectX::XMMATRIX W = DirectX::XMLoadFloat4x4(&instance.worldTransform);
		DirectX::XMMATRIX WVP = W * VP;

		{
			CbMesh cbMesh;
			DirectX::XMStoreFloat4x4(&cbMesh.worldViewProjection, WVP);
			DirectX::XMStoreFloat4x4(&cbMesh.world, W);
			cbMesh.color = instance.color;

			const DirectX::XMFLOAT3& eye = rc.camera->GetEye();
			cbMesh.cameraPosition.x = eye.x;
			cbMesh.cameraPosition.y = eye.y;
			cbMesh.cameraPosition.z = eye.z;
			dc->UpdateSubresource(constantBuffer.Get(), 0, 0, &cbMesh, 0, 0);
		}

		{
			CbEffectParms cbEffectParms;
			cbEffectParms.fogColor = instance.effectParms.fogColor;
			cbEffectParms.BasefogDensity = instance.effectParms.BasefogDensity;
			cbEffectParms.coreColor = instance.effectParms.coreColor;
			cbEffectParms.FresnelPower = instance.effectParms.FresnelPower;
			cbEffectParms.ScrollSpeed1 = instance.effectParms.ScrollSpeed1;
			cbEffectParms.ScrollSpeed2 = instance.effectParms.ScrollSpeed2;
			cbEffectParms.NoiseTiling1 = instance.effectParms.NoiseTiling1;
			cbEffectParms.NoiseTiling2 = instance.effectParms.NoiseTiling2;
			cbEffectParms.DistortionStrength = instance.effectParms.DistortionStrength;
			cbEffectParms.Flickerfrequency = instance.effectParms.Flickerfrequency;
			cbEffectParms.HDRIntensity = instance.effectParms.HDRIntensity;
			cbEffectParms.bottomTransparency = instance.effectParms.bottomTransparency;
			cbEffectParms.EdgeSoftener = instance.effectParms.EdgeSoftener;
			cbEffectParms.displacementStrenth = instance.effectParms.displacementStrenth;
			cbEffectParms.NoiseContrast = instance.effectParms.NoiseContrast;
			cbEffectParms.HeightFocus = instance.effectParms.HeightFocus;
			cbEffectParms.time = m_time;

			dc->UpdateSubresource(effectparmsBuffer.Get(), 0, 0, &cbEffectParms, 0, 0);

		}

		dc->Draw(instance.mesh->vertexCount, 0);
	}
	ID3D11ShaderResourceView* nullSRV = nullptr;
	//dc->PSSetShaderResources(1, 1, &nullSRV);
	instances.clear();
}

