#pragma once
#include <memory>
#include <wrl.h>
#include "Shader.h"

class ShadowmapCasterShader : public ModelShader
{
public:
	ShadowmapCasterShader(ID3D11Device* device);
	~ShadowmapCasterShader() override {}

	// 開始処理
	void Begin(const RenderContext& rc) override;

	// 更新処理
	void Update(const RenderContext& rc, const Model::Mesh& mesh) override;

	// 終了処理
	void End(const RenderContext& rc) override;

private:
	struct CbScene
	{
		DirectX::XMFLOAT4X4		viewProjection;
	};
	


	Microsoft::WRL::ComPtr<ID3D11Buffer>			sceneConstantBuffer;

	Microsoft::WRL::ComPtr<ID3D11VertexShader>		vertexShader;
	Microsoft::WRL::ComPtr<ID3D11InputLayout>		inputLayout;

	Microsoft::WRL::ComPtr<ID3D11BlendState>		blendState;
};