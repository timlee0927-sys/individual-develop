#pragma once
#include <d3d11.h>
#include <DirectXMath.h>
#include "RenderState.h"
#include "Camera/Camera.h"
// 平行光源情報
struct DirectionalLightData
{
	DirectX::XMFLOAT4 direction;	// 向き
	DirectX::XMFLOAT4 color;		// 色
};

// 点光源情報
static constexpr int PointLightMax = 32;
struct PointLightData
{
	DirectX::XMFLOAT4	position;	// 座標
	DirectX::XMFLOAT4	color;		// 色
	float				range;		// 範囲
	DirectX::XMFLOAT3	dummy;
};

// スポットライト
static constexpr int SpotLightMax = 32;
struct SpotLightData
{
	DirectX::XMFLOAT4	position;	// 座標
	DirectX::XMFLOAT4	direction;	// 向き
	DirectX::XMFLOAT4	color;		// 色
	float				range;		// 範囲
	float				innerCorn;	// インナー角度範囲
	float				outerCorn;	// アウター角度範囲
	float				dummy;
};


// シャドウマップ用情報
static	const	int	ShadowmapCount = 2;
struct ShadowMapData
{
	//	シャドウマップ用深度ステンシルバッファ
	ID3D11ShaderResourceView* shadowMap[ShadowmapCount];
	//	ライトビュープロジェクション行列
	DirectX::XMFLOAT4X4		lightViewProjection[ShadowmapCount];
	DirectX::XMFLOAT3			shadowColor;
	//	深度比較用のオフセット値
	float					shadowBias[ShadowmapCount];

	float				lightSizeUV;
	float				minRadius;
	float				maxRadius;
	int					BLOCKER_COUNT;
	int					PCF_COUNT;
	float				ContactRadius;
	float				ContactStrength;
	int					shadowMode;
	float				csmSplit0;
	float				csmOverlap;

};

// ガウスフィルター計算情報
static const int MaxKernelSize = 16;  // ガウスフィルターの最大カーネルサイズ
struct GaussianFilterData
{
	int		kernelSize = 1;		// カーネルサイズ
	float	deviation = 10.0f;	// 標準偏差
	DirectX::XMFLOAT2 textureSize;	// ぼかすテクスチャのサイズ
};


// 高輝度抽出用情報
struct LuminanceExtractionData
{
	float	threshold = 0.5f;	// 閾値
	float	intensity = 1.0f;	// ブルームの強度
	DirectX::XMFLOAT2 dummy2;
};

// 色調補正情報
struct ColorGradingData
{
	float	hueShift = 0;	// 色相調整
	float	saturation = 1.4;	// 彩度調整
	float	brightness = 1.5;	// 明度調整
	float	dummy;
};


//	ラジアルブラー情報
struct RadialBlurData
{
	DirectX::XMFLOAT3	Position = { 0,0.8,0 };
	float				strength = 0.0f;			//	ブラーの強度
	int					samplingCount = 10;				//	サンプルカウント
	DirectX::XMFLOAT2	center = { 0.5f, 0.5f };	//	ブラーの中心点

	float				radius = 0;
};

//	ビネット情報
struct VignetteData
{
	DirectX::XMFLOAT4	color = { 0.0f, 0.0f, 0.0f, 1.0f };	//	減光色
	DirectX::XMFLOAT2	center = { 0.5f, 0.5f };				//	減光中心点
	float				intensity = 0.0f;							//	強度
	float				smoothness = 0.2f;							//	滑らかさ

	bool				rounded = true;						//	スクリーンサイズを考慮
	float				roundness = 1.0f;							//	考慮度合い

	bool				iris = false;						//	アイリス処理
};

//	グリッチノイズ情報
struct GlitchNoiseData
{
	float				intensity = 0.0f;
	float				time = 0;

	float				baseIntensity = 0.0f;
	float				baseFps = 120;
	DirectX::XMFLOAT2	baseAmount = { 4.0f, 32.0f };

	//	色ごとにサンプリング位置をばらけさす
	float				caIntensity = 0.5f;
	float				caFps = 2;
	DirectX::XMFLOAT3	caColorFactor = { 0.5f, 0.5f, 0.5f };

	float				csIntensity = 0.333f;
	DirectX::XMFLOAT2	csSize = { 128, 72 };
};

struct FogData
{
	DirectX::XMFLOAT4		fogColor = { 1,1,1,1 };
	float					fogDensity = 0.0f;
	float					fogHeight = 0.0f;
	float					gama = 2.2f;
};


#if	0	//	
// 色収差
struct ChromaticAberrationData
{
	//	高輝度抽出用情報
	LuminanceExtractionData	luminanceExtractionData;

	// ガウスブラー用情報
	GaussianFilterData		gaussianFilterData[2];
};
#endif

#if	0	//	やるかは不明
// 被写界深度情報
struct DepthOfFieldData
{
	//	高輝度抽出用情報
	LuminanceExtractionData	luminanceExtractionData;

	// ガウスブラー用情報
	GaussianFilterData		gaussianFilterData[2];
};
#endif

struct FrustumPlanes
{
	DirectX::XMFLOAT4 planes[6];
};

struct RenderContext
{
	ID3D11DeviceContext*	deviceContext;
	const RenderState*		renderState;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> depthStencilSRV = nullptr;
	//	カメラ情報
	Camera*			camera;
	DirectX::XMFLOAT4		viewPosition;
	DirectX::XMFLOAT4X4		view;
	DirectX::XMFLOAT4X4		projection;

    
	//Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> noiseTextureSRV;

    //    フラスタムカリング用
	bool           enableFrustumCulling = false;
    FrustumPlanes	frustum;
	//LightManager*		lightManager = nullptr;

	// ライト情報
	DirectX::XMFLOAT4		ambientLightColor;
	DirectionalLightData	directionalLightData;
	PointLightData			pointLightData[PointLightMax];	// 点光源情報
	SpotLightData			spotLightData[SpotLightMax];	// スポットライト情報
	int						pointLightCount = 0;			// 点光源数
	int						spotLightCount = 0;				// スポットライト数

	// シャドウマップ情報
	ShadowMapData			shadowMapData;

    //postprocess用
	// 色調補正情報
	ColorGradingData		colorGradingData;

	// ガウスフィルター情報
	GaussianFilterData		gaussianFilterData;

	// 高輝度抽出用情報
	LuminanceExtractionData	luminanceExtractionData;

	//	ラジアルブラー情報
	RadialBlurData			radialBlurData;

	//	ビネット情報
	VignetteData			vignetteData;

	//	グリッチノイズ情報
	GlitchNoiseData			glitchNoiseData;

    FogData                fogData;

};
