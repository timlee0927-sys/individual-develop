#include "Skybox.h"
#include "System/GpuResourceUtils.h"
#include"System/Misc.h"
#include "System/Graphics.h"
#include <imgui.h>

SkyBox::SkyBox(ID3D11Device* device, const char* filename)
{

	HRESULT hr{ S_OK };

	// 定数バッファ
	GpuResourceUtils::CreateConstantBuffer(
		device,
		sizeof(scene_constants),
		scene_constant_buffer.GetAddressOf());

	GpuResourceUtils::CreateConstantBuffer(
		device,
		sizeof(skymap_constants),
		skymap_constant_buffer.GetAddressOf());

	// スカイマップ用に深度値を書き込まない深度ステンシルステートの生成
	{
		D3D11_DEPTH_STENCIL_DESC depth_stencil_desc{};
		depth_stencil_desc.DepthEnable = TRUE;
		depth_stencil_desc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
		depth_stencil_desc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
		hr = device->CreateDepthStencilState(&depth_stencil_desc,
			skymap_depth_stencil_state.GetAddressOf());
		_ASSERT_EXPR(SUCCEEDED(hr), HRTrace(hr));
	}

	
	{
		D3D11_TEXTURE2D_DESC desc;
		hr = GpuResourceUtils::LoadTexture(device, filename, shaderResourceView.ReleaseAndGetAddressOf(), &desc);
		_ASSERT_EXPR(SUCCEEDED(hr), HRTrace(hr));

		textureWidth = static_cast<float>(desc.Width);
		textureHeight = static_cast<float>(desc.Height);
		
	}

	// 入力レイアウト
	D3D11_INPUT_ELEMENT_DESC inputElementDesc[] =
	{
		{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT,    0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	};
	hr = GpuResourceUtils::LoadVertexShader(
		device,
		"Data/Shader/Skybox_vs.cso",
		inputElementDesc,
		ARRAYSIZE(inputElementDesc),
		inputLayout.ReleaseAndGetAddressOf(),
		vertexShader.ReleaseAndGetAddressOf());
	_ASSERT_EXPR(SUCCEEDED(hr), HRTrace(hr));

	// ピクセルシェーダー
	{
		hr = GpuResourceUtils::LoadPixelShader(
			device,
			"Data/Shader/Skybox_ps.cso",
			pixelShader.ReleaseAndGetAddressOf());
		_ASSERT_EXPR(SUCCEEDED(hr), HRTrace(hr));
	}


}

void SkyBox::RenderSkybox(const RenderContext& rc)
{

	DirectX::XMMATRIX V = DirectX::XMLoadFloat4x4(&Camera::Instance().GetView());
	DirectX::XMMATRIX P = DirectX::XMLoadFloat4x4(&Camera::Instance().GetProjection());

	ID3D11DeviceContext* immediate_context = Graphics::Instance().GetDeviceContext();

	scene_constants scene{};
	scene.camera_position.x = Camera::Instance().GetEye().x;
	scene.camera_position.y = Camera::Instance().GetEye().y;
	scene.camera_position.z = Camera::Instance().GetEye().z;
	DirectX::XMStoreFloat4x4(&scene.view_projection, V * P);

	immediate_context->UpdateSubresource(scene_constant_buffer.Get(), 0, 0, &scene, 0, 0);
	immediate_context->VSSetConstantBuffers(0, 1, scene_constant_buffer.GetAddressOf());
	immediate_context->PSSetConstantBuffers(0, 1, scene_constant_buffer.GetAddressOf());

	immediate_context->OMSetDepthStencilState(skymap_depth_stencil_state.Get(), 0);
	immediate_context->RSSetState(rc.renderState->GetRasterizerState(RasterizerState::SolidCullNone));

	skymap_constants skymap{};
	skymap.Exposure = skymap_datas.Exposure;
	skymap.ToneMappings = skymap_datas.ToneMappings;
	skymap.Gamma = skymap_datas.Gamma;
	DirectX::XMStoreFloat4x4(&skymap.inverse_view_projection, DirectX::XMMatrixInverse(nullptr, V * P));

	immediate_context->UpdateSubresource(skymap_constant_buffer.Get(), 0, 0, &skymap, 0, 0);
	immediate_context->PSSetConstantBuffers(1, 1, skymap_constant_buffer.GetAddressOf());
	immediate_context->VSSetConstantBuffers(1, 1, skymap_constant_buffer.GetAddressOf());


	Render(rc, 0, 0, 0, Graphics::Instance().GetScreenWidth(), Graphics::Instance().GetScreenHeight(),
		1, 1, 0, 0, textureWidth, textureHeight, 0, 1, 1, 1, 1);

};

void SkyBox::DrawDebugGUI()
{
	
		const char* Tone[] = { reinterpret_cast<const char*>(u8"ReinhardToneMapping(写真)"), reinterpret_cast<const char*>(u8"ACESToneMapping(映画)"), "Exponential","None" };
		if (ImGui::BeginCombo("ToneMapping", Tone[skymap_datas.ToneMappings])) // Label 顯示目前選中項目
		{
			for (int n = 0; n < IM_ARRAYSIZE(Tone); n++)
			{
				bool is_selected = (skymap_datas.ToneMappings == n);
				if (ImGui::Selectable(Tone[n], is_selected))
				{
					skymap_datas.ToneMappings = n;
				}
				if (is_selected)
					ImGui::SetItemDefaultFocus(); // 滑鼠或鍵盤焦點
			}
			ImGui::EndCombo();
		}
		ImGui::DragFloat("exposure", &skymap_datas.Exposure, 0.1f, 0.1f, 20);
		ImGui::DragFloat("Gamma", &skymap_datas.Gamma, 0.1f, 0.1f, 10.0f);
	
	
}
