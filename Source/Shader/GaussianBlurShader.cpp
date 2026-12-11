#include "System/GpuResourceUtils.h"
#include"System/Misc.h"
#include "System/Graphics.h"
#include <imgui.h>
#include "GaussianBlurShader.h"

GaussianBlurShader::GaussianBlurShader(ID3D11Device* device)
{

	HRESULT hr{ S_OK };

	// 定数バッファ
	GpuResourceUtils::CreateConstantBuffer(
		device,
		sizeof(CBFilter),
		filterConstantBuffer.GetAddressOf());


	// 入力レイアウト
	D3D11_INPUT_ELEMENT_DESC inputElementDesc[] =
	{
		{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT,    0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	};
	hr = GpuResourceUtils::LoadVertexShader(
		device,
		"Data/Shader/SpriteVS.cso",
		inputElementDesc,
		ARRAYSIZE(inputElementDesc),
		inputLayout.ReleaseAndGetAddressOf(),
		vertexShader.ReleaseAndGetAddressOf());
	_ASSERT_EXPR(SUCCEEDED(hr), HRTrace(hr));

	// ピクセルシェーダー
	{
		hr = GpuResourceUtils::LoadPixelShader(
			device,
			"Data/Shader/GaussianBlurPS.cso",
			pixelShader.ReleaseAndGetAddressOf());
		_ASSERT_EXPR(SUCCEEDED(hr), HRTrace(hr));
	}
}

void GaussianBlurShader::Begin(const RenderContext& rc)
{
	ID3D11DeviceContext* dc = rc.deviceContext;

	dc->VSSetShader(vertexShader.Get(), nullptr, 0);
	dc->PSSetShader(pixelShader.Get(), nullptr, 0);
	dc->IASetInputLayout(inputLayout.Get());

	dc->IASetIndexBuffer(nullptr, DXGI_FORMAT_UNKNOWN, 0);
	dc->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);

	ID3D11Buffer* constantBuffers[] =
	{
		filterConstantBuffer.Get(),
	};
	dc->VSSetConstantBuffers(0, ARRAYSIZE(constantBuffers), constantBuffers);
	dc->PSSetConstantBuffers(0, ARRAYSIZE(constantBuffers), constantBuffers);

	const float blend_factor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
	dc->OMSetBlendState(rc.renderState->GetBlendState(BlendState::Transparency), blend_factor, 0xFFFFFFFF);
	dc->OMSetDepthStencilState(rc.renderState->GetDepthStencilState(DepthState::TestAndWrite), 0);
	dc->RSSetState(rc.renderState->GetRasterizerState(RasterizerState::SolidCullBack));
	ID3D11SamplerState* samplerStates[] =
	{
		rc.renderState->GetSamplerState(SamplerState::LinearClamp),
	};
	dc->PSSetSamplers(0, ARRAYSIZE(samplerStates), samplerStates);
}

// 描画
void GaussianBlurShader::Draw(const RenderContext& rc, const Sprite* sprite)
{
	CBFilter cbFilter;
	CalcGaussianFilter(cbFilter, rc.gaussianFilterData);
	rc.deviceContext->UpdateSubresource(filterConstantBuffer.Get(), 0, 0, &cbFilter, 0, 0);

	UINT stride = sizeof(Sprite::Vertex);
	UINT offset = 0;
	rc.deviceContext->IASetVertexBuffers(0, 1, sprite->GetVertexBuffer().GetAddressOf(), &stride, &offset);
	rc.deviceContext->PSSetShaderResources(0, 1, sprite->GetShaderResourceView().GetAddressOf());
	rc.deviceContext->Draw(4, 0);
}

// 描画終了
void GaussianBlurShader::End(const RenderContext& rc)
{
	rc.deviceContext->VSSetShader(nullptr, nullptr, 0);
	rc.deviceContext->PSSetShader(nullptr, nullptr, 0);
	ID3D11ShaderResourceView* srvs[] = { nullptr };
	rc.deviceContext->PSSetShaderResources(0, ARRAYSIZE(srvs), srvs);
	rc.deviceContext->IASetInputLayout(nullptr);
}

void GaussianBlurShader::CalcGaussianFilter(CBFilter& cbFilter, const GaussianFilterData& gaussianFilterData)
{
	int kernelSize = gaussianFilterData.kernelSize;
	// 偶数のが愛は奇数に直す
	if (kernelSize % 2 == 0) kernelSize++;
	kernelSize = max(1, min(MaxKernelSize - 1, kernelSize));
	cbFilter.kernelSize = kernelSize;
	cbFilter.texcel.x = 1.0f / gaussianFilterData.textureSize.x;
	cbFilter.texcel.y = 1.0f / gaussianFilterData.textureSize.y;

	float deviationPow2 = 2.0f * gaussianFilterData.deviation * gaussianFilterData.deviation;
	float sum = 0.0f;
	int id = 0;

	for (int y = -kernelSize / 2; y <= kernelSize / 2; y++)
	{
		for (int x = -kernelSize / 2; x <= kernelSize / 2; x++)
		{
			cbFilter.weights[id].x = (float)x;
			cbFilter.weights[id].y = (float)y;
			cbFilter.weights[id].z = (float)exp(-(x * x + y * y) / (2.0f * deviationPow2 * deviationPow2)) / (2.0f * DirectX::XM_PI * deviationPow2);

			sum += cbFilter.weights[id].z;
			id++;
		}
	}
	for (int i = 0; i < cbFilter.kernelSize * cbFilter.kernelSize; i++)
	{
		cbFilter.weights[i].z /= sum;
	}
}