#pragma once
#include "Shader.h"

class SkyBox : public Sprite
{
public:
	SkyBox(ID3D11Device* device, const char* filename);
	~SkyBox() {};

	void RenderSkybox(const RenderContext& rc);
	void DrawDebugGUI();

private:
	struct scene_constants
	{
		DirectX::XMFLOAT4X4 view_projection;
		DirectX::XMFLOAT4 camera_position;
	};
	Microsoft::WRL::ComPtr<ID3D11Buffer> scene_constant_buffer;

	struct skymap_constants
	{
		DirectX::XMFLOAT4X4 inverse_view_projection;
		float Exposure;
		int ToneMappings;
		float Gamma;
		float dummy;
	};
	Microsoft::WRL::ComPtr<ID3D11Buffer> skymap_constant_buffer;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilState> skymap_depth_stencil_state;
	struct skymap_data
	{
		float Exposure = 0.4;
		int ToneMappings = 0;
		float Gamma = 2.2;
		float dummy;
	};
	skymap_data skymap_datas;
	float textureWidth = 0;
	float textureHeight = 0;


};