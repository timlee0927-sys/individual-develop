#pragma once
#include <memory>
#include <wrl.h>
#include "Shader.h"

class PBRShader : public ModelShader
{
public:
	PBRShader(ID3D11Device* device);
	~PBRShader() override = default;

	// 開始処理
	void Begin(const RenderContext& rc) override;

	// 更新処理
	void Update(const RenderContext& rc, const Model::Mesh& mesh) override;

	// 終了処理
	void End(const RenderContext& rc) override;

private:
	struct CbScene
	{
		DirectX::XMFLOAT4		cameraPosition;
		DirectX::XMFLOAT4X4		viewProjection;
		DirectX::XMFLOAT4X4		view_transform;
		DirectX::XMFLOAT4X4		projection_transform;
		DirectX::XMFLOAT4		ambientLightColor;
		DirectionalLightData	directionalLightData;
		PointLightData			pointLightData[PointLightMax];	// 点光源
		SpotLightData			spotLightData[SpotLightMax];	// スポットライト
		int						pointLightCount;				// 点光源数
		int						spotLightCount;					// スポットライト数
		DirectX::XMFLOAT2		dummy;
	};

	struct CbShadowMap
	{
		DirectX::XMFLOAT4X4	lightViewProjection[ShadowmapCount];	//	ライトビュープロジェクション行列
		DirectX::XMFLOAT4	shadowBias;								//	深度比較用のオフセット値
		DirectX::XMFLOAT3	shadowColor;								//	影の色
		float				lightSizeUV;
		float				MinRadius;
		float				MaxRadius;
		int BLOCKER_COUNT;
		int PCF_COUNT;
		float				ContactRadius;
		float				ContactStrength;
		int					shadowMode;
		float csmOverlap;
		DirectX::XMFLOAT3 csmCameraForward;
		float csmSplit0;
		//float	dummy;
	};
	Microsoft::WRL::ComPtr<ID3D11VertexShader>		vertexShader;
	Microsoft::WRL::ComPtr<ID3D11PixelShader>		pixelShader;
	Microsoft::WRL::ComPtr<ID3D11InputLayout>		inputLayout;

	Microsoft::WRL::ComPtr<ID3D11Buffer>			sceneConstantBuffer;
	Microsoft::WRL::ComPtr<ID3D11Buffer>			shadowMapConstantBuffer;

	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> noiseTextureSRV;
};

