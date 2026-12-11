#pragma once

#include "Shader.h"

class ColorGradingShader : public SpriteShader
{
public:
	ColorGradingShader(ID3D11Device* device);
	~ColorGradingShader() override = default;

	// 開始処理
	void Begin(const RenderContext& rc) override;

	// 更新処理
	void Draw(const RenderContext& rc, const Sprite* sprite) override;

	// 終了処理
	void End(const RenderContext& rc) override;

private:
	struct CBColorGrading
	{
		float	hueShift;	// 色相調整
		float	saturation;	// 彩度調整
		float	brightness;	// 明度調整
		float	dummy;
	};

	Microsoft::WRL::ComPtr<ID3D11VertexShader>		vertexShader;
	Microsoft::WRL::ComPtr<ID3D11PixelShader>		pixelShader;
	Microsoft::WRL::ComPtr<ID3D11InputLayout>		inputLayout;

	Microsoft::WRL::ComPtr<ID3D11Buffer>			colorGradingConstantBuffer;
};
