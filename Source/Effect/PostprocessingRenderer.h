#pragma once
#include "shader/Shader.h"
#include "system/Sprite.h"
#include "system/RenderTarget.h"
#include "system/DepthStencil.h"
#include <memory>
#include <vector>
#include <wrl.h>
#include <d3d11.h>
#include <DirectXMath.h>
#include <optional>

enum class SpriteShaderId
{
	ColorGrading,
	GaussianBlur,
	LuminanceExtraction,
	BloomAdaption,
	Finalpass,

	EnumCount
};

struct SceneViewData
{
	std::shared_ptr<RenderTarget>	rt;
	std::shared_ptr<DepthStencil>	ds;
};

struct PostProcessImpulse
{
	float duration = 0.5f;
	float timer = 0.0f;

	// 各個後處理目標強度（未設定則代表不觸發該項效果）
	std::optional<float> bloomIntensity;    // Bloom 爆發倍數
	std::optional<float> bloomThreshold;    

	std::optional<DirectX::XMFLOAT3> radialBlurPosition; // 徑向模糊位置
	std::optional<float> radialBlurStrength; // 徑向模糊強度
	std::optional<float> radialBlurRadius; // 徑向模糊半徑

	std::optional<DirectX::XMFLOAT4> vignetteColor;   // 暗角強度
	std::optional<float> vignetteStrength;   // 暗角強度

	std::optional<float> glitchIntensity;    // 故障雜訊強度

	std::optional<float> colorHueShift;    // colorgrading
	std::optional<float> colorSaturation;    // colorgrading
	std::optional<float> colorBrightness;    // colorgrading
};

// ポストプロセス用のレンダラー
class PostprocessingRenderer
{
	// ブルーム情報
	struct BloomData
	{
		//	高輝度抽出用情報
		LuminanceExtractionData	luminanceExtractionData;

		// ガウスブラー用情報
		GaussianFilterData		gaussianFilterData;
	};

public:
	PostprocessingRenderer(ID3D11Device* device);
	~PostprocessingRenderer() {};

	void Update(float elapsedTime);
	void Reset();
	void TriggerImpulse(const PostProcessImpulse& impulse);

	//	描画
	void	Render(ID3D11DeviceContext* deviceContext);

	//	シーン情報の設定
	void	SetSceneData(SceneViewData sceneViewData);

	//	デバッグ情報の表示
	void	DrawDebugGUI();

private:
	// シーン描画データ
	SceneViewData					sceneData;

	// 描画用スプライト
	std::unique_ptr<Sprite>			renderSprite;

	ColorGradingData				colorGradingData;
	BloomData						bloomData;
	RadialBlurData					radialBlurData;
	VignetteData					vignetteData;
	GlitchNoiseData					glitchNoiseData;

	ColorGradingData				defaultColorGradingData;
	BloomData						defaultBloomData;
	RadialBlurData					defaultRadialBlurData;
	VignetteData					defaultVignetteData;
	GlitchNoiseData					defaultGlitchData;

	// 高輝度抽出テクスチャ
	std::unique_ptr<RenderTarget>	workRenderTargets[2];

	std::unique_ptr<SpriteShader>					shaders[static_cast<int>(SpriteShaderId::EnumCount)];

	PostProcessImpulse currentImpulse;

	bool isDefaultSaved = false;
};