#include "System/GpuResourceUtils.h"
#include"System/Misc.h"
#include "System/Graphics.h"
#include <imgui.h>
#include "FinalpassShader.h"

FinalpassShader::FinalpassShader(ID3D11Device* device)
{

	HRESULT hr{ S_OK };

	// 定数バッファ
	GpuResourceUtils::CreateConstantBuffer(
		device,
		sizeof(CBFinalpass),
		finalpassConstantBuffer.GetAddressOf());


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
			"Data/Shader/FinalpassPS.cso",
			pixelShader.ReleaseAndGetAddressOf());
		_ASSERT_EXPR(SUCCEEDED(hr), HRTrace(hr));
	}
}

void FinalpassShader::Begin(const RenderContext& rc)
{
	ID3D11DeviceContext* dc = rc.deviceContext;

	dc->VSSetShader(vertexShader.Get(), nullptr, 0);
	dc->PSSetShader(pixelShader.Get(), nullptr, 0);
	dc->IASetInputLayout(inputLayout.Get());

	dc->IASetIndexBuffer(nullptr, DXGI_FORMAT_UNKNOWN, 0);
	dc->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);

	ID3D11Buffer* constantBuffers[] =
	{
		finalpassConstantBuffer.Get(),
	};
	dc->VSSetConstantBuffers(0, ARRAYSIZE(constantBuffers), constantBuffers);
	dc->PSSetConstantBuffers(0, ARRAYSIZE(constantBuffers), constantBuffers);

	const float blend_factor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
	dc->OMSetBlendState(rc.renderState->GetBlendState(BlendState::Opaque), blend_factor, 0xFFFFFFFF);
	dc->OMSetDepthStencilState(rc.renderState->GetDepthStencilState(DepthState::TestAndWrite), 0);
	dc->RSSetState(rc.renderState->GetRasterizerState(RasterizerState::SolidCullBack));
	ID3D11SamplerState* samplerStates[] =
	{
		rc.renderState->GetSamplerState(SamplerState::LinearWrap),
	};
	dc->PSSetSamplers(0, ARRAYSIZE(samplerStates), samplerStates);
}

// 描画
void FinalpassShader::Draw(const RenderContext& rc, const Sprite* sprite)
{
	ID3D11DeviceContext* dc = rc.deviceContext;

	CBFinalpass cbFinalpass;
	cbFinalpass.cg_hueShift = rc.colorGradingData.hueShift;
	cbFinalpass.cg_saturation = rc.colorGradingData.saturation;
	cbFinalpass.cg_brightness = rc.colorGradingData.brightness;

	//	ラジアルブラー
	cbFinalpass.rb_center = rc.radialBlurData.center;
	cbFinalpass.rb_strength = rc.radialBlurData.strength;
	cbFinalpass.rb_samplingCount = rc.radialBlurData.samplingCount;

	cbFinalpass.rb_radius = rc.radialBlurData.radius;


	//	ビネット情報
	cbFinalpass.vn_color = rc.vignetteData.color;
	cbFinalpass.vn_center = rc.vignetteData.center;
	cbFinalpass.vn_rounded = rc.vignetteData.rounded ? 1.0f : 0.0f;
	cbFinalpass.vn_iris = rc.vignetteData.iris ? 1.0f : 0.0f;

	//	そのままの数値だとちょっと強度が弱いので調整する
	if (rc.vignetteData.iris)
	{
		cbFinalpass.vn_intensity = rc.vignetteData.intensity;
		cbFinalpass.vn_smoothness = rc.vignetteData.smoothness;
	}
	else
	{
		cbFinalpass.vn_intensity = rc.vignetteData.intensity * 3.0f;
		cbFinalpass.vn_smoothness = max(0.00001f, rc.vignetteData.smoothness * 5.0f);
	}
	cbFinalpass.vn_roundness = 6.0f * (1.0f - rc.vignetteData.roundness) + rc.vignetteData.roundness;

	//	グリッチノイズ情報
	cbFinalpass.gn_intensity = rc.glitchNoiseData.intensity;
	cbFinalpass.gn_time = rc.glitchNoiseData.time;

	cbFinalpass.gn_base_intensity = rc.glitchNoiseData.baseIntensity;
	cbFinalpass.gn_base_fps = rc.glitchNoiseData.baseFps;
	cbFinalpass.gn_base_amount = rc.glitchNoiseData.baseAmount;

	cbFinalpass.gn_ca_intensity = rc.glitchNoiseData.caIntensity;
	cbFinalpass.gn_ca_fps = rc.glitchNoiseData.caFps;
	cbFinalpass.gn_ca_color_factor = rc.glitchNoiseData.caColorFactor;

	cbFinalpass.gn_cs_intensity = rc.glitchNoiseData.csIntensity;
	cbFinalpass.gn_cs_size = rc.glitchNoiseData.csSize;


	dc->UpdateSubresource(finalpassConstantBuffer.Get(), 0, 0, &cbFinalpass, 0, 0);

	UINT stride = sizeof(Sprite::Vertex);
	UINT offset = 0;
	dc->IASetVertexBuffers(0, 1, sprite->GetVertexBuffer().GetAddressOf(), &stride, &offset);
	ID3D11ShaderResourceView* srvs[] =
	{
		sprite->GetShaderResourceView().Get(),
		rc.depthStencilSRV.Get()
	};
	dc->PSSetShaderResources(0, ARRAYSIZE(srvs), srvs);
	dc->Draw(4, 0);
}

// 描画終了
void FinalpassShader::End(const RenderContext& rc)
{
	ID3D11DeviceContext* dc = rc.deviceContext;

	dc->VSSetShader(nullptr, nullptr, 0);
	dc->PSSetShader(nullptr, nullptr, 0);
	ID3D11ShaderResourceView* srvs[] = { nullptr, nullptr };
	dc->PSSetShaderResources(0, ARRAYSIZE(srvs), srvs);
	dc->IASetInputLayout(nullptr);
}