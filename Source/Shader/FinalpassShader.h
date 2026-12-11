#pragma once
#include <memory>
#include <wrl.h>
#include "Shader.h"

class FinalpassShader : public SpriteShader
{
public:
	FinalpassShader(ID3D11Device* device);
	~FinalpassShader() override {}

	void Begin(const RenderContext& rc) override;
	void Draw(const RenderContext& rc, const Sprite* sprite) override;
	void End(const RenderContext& rc) override;

private:
	struct CBFinalpass
	{
		//	色調補正情報
		float	cg_hueShift;	// 色相調整
		float	cg_saturation;	// 彩度調整
		float	cg_brightness;	// 明度調整
		float	cg_dummy;

		//	ラジアルブラー情報
		float				rb_strength;
		int					rb_samplingCount;
		DirectX::XMFLOAT2	rb_center;

		float				rb_radius;
		DirectX::XMFLOAT3	rb_dummy;


		//	ビネット情報
		DirectX::XMFLOAT4	vn_color;
		DirectX::XMFLOAT2	vn_center;
		float				vn_intensity;
		float				vn_smoothness;

		float				vn_rounded;
		float				vn_roundness;
		float				vn_iris;
		float				vn_dummy;

		//	グリッチノイズ情報
		float				gn_intensity;
		float				gn_time;
		DirectX::XMFLOAT2	gn_dummy;

		float				gn_base_intensity;
		float				gn_base_fps;
		DirectX::XMFLOAT2	gn_base_amount;

		float				gn_ca_intensity;
		DirectX::XMFLOAT3	gn_ca_color_factor;
		float				gn_ca_fps;
		DirectX::XMFLOAT3	gn_ca_dummy;

		float				gn_cs_intensity;
		float				gn_cs_dummy;
		DirectX::XMFLOAT2	gn_cs_size;
	};

	Microsoft::WRL::ComPtr<ID3D11Buffer>				finalpassConstantBuffer;

private:
	Microsoft::WRL::ComPtr<ID3D11VertexShader>			vertexShader;
	Microsoft::WRL::ComPtr<ID3D11PixelShader>			pixelShader;
	Microsoft::WRL::ComPtr<ID3D11InputLayout>			inputLayout;

};
