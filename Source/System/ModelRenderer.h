#pragma once

#include <memory>
#include <vector>
#include <wrl.h>
#include <d3d11.h>
#include <DirectXMath.h>
#include "Model.h"
#include "Shader/Shader.h"

enum class ShaderId
{
	Basic,
	Lambert,
	PBR,
	ShadowmapCaster,

	EnumCount
};

struct PBR_data_override
{
	int						usePBR = 0;
	float					metalness = 1.0f;
	float					roughness = 1.0f;
	float					occlusionStrength = 1.0f;
	float					normalStrength = 1.0f;
	float					albedoStrength = 1.0f;
	float					emissiveStrength = 1.0f;

	//stage
	float					bumpStrength = 80.0f;
    float					heightScale = 0.1f;
    int						usePom = 0;
	float macroScale = 3.0f;
	float macroStrength = 0.5f;
	DirectX::XMFLOAT4 macroColorDry = {232.0/255.0f, 184.0/255.0f, 129.0/255.0f, 1.0f};
	DirectX::XMFLOAT4 macroColorWet = { 17.0 / 255.0f, 15.0 / 255.0f, 14.0 / 255.0f, 1.0f };

    //Dissolve
    float dissolveThreshold = 0.0f;
    DirectX::XMFLOAT3		dissolveColor;

    // Procedural surface damage: two 16-byte constant-buffer registers.
    float damageAmount = 0.0f;
    float crackScale = 8.0f;
    float crackWidth = 0.025f;
    float damageCoverage = 0.45f;
    DirectX::XMFLOAT3 damageGlowColor = { 6.0f, 0.08f, 0.015f };
    float crackEdgeDarken = 0.90f;

};



class ModelRenderer
{
public:
	ModelRenderer(ID3D11Device* device);
	~ModelRenderer() {}

	// î†ï`âÊ
	void Draw(ShaderId shaderId, std::shared_ptr<Model> model, 
		const PBR_data_override& pbr_data_override = {},
		const DirectX::XMFLOAT4X4& worldTransform = {
		1,0,0,0,
		0,1,0,0,
		0,0,1,0,
		0,0,0,1
		});

    //ï™äÑï`âÊ
	void DrawChunks(ShaderId shaderId,
		const std::vector<Model::Mesh>& chunks,
		const PBR_data_override& pbr_data_override = {},
		const DirectX::XMFLOAT4X4& worldTransform = {
			1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1
		});

	// ï`âÊé¿çs
	void Render(const RenderContext& rc);

	void DrawDebugGUI();
private:

	//slot b1, lambert.hlsli
	struct CbMesh
	{
		DirectX::XMFLOAT4		materialColor;
		DirectX::XMFLOAT3		emissiveColor;
		float					alphaCutoff;
		int						alphaMode;        // 0=Opaque, 1=Mask, 2=Blend
		int						baseIndex;
		int						normalIndex;
		int						emissiveIndex;
		int						occlusionIndex;
		int						metalnessRoughnessIndex;
		int						bumpIndex;
		float		dummyMesh;

		PBR_data_override		pbr_data_override;
	};

    struct CBFog
	{
		DirectX::XMFLOAT4		fogColor;
		float fogDensity;
		float fogHeight;
		float gama;
        float dummy1;
		//DirectX::XMFLOAT3		dummyfog;
	};
    
	//slot b6, skinning
	struct CbSkeleton
	{
		DirectX::XMFLOAT4X4		boneTransforms[256];
	};

	struct DrawInfo
	{
		ShaderId				shaderId;
		std::shared_ptr<Model>	model;
		DirectX::XMFLOAT4X4 worldTransform;
		PBR_data_override pbr_data_override;
	};

	struct ChunkDrawInfo
	{
		ShaderId                shaderId;
		const Model::Mesh* mesh;       // íºê⁄éwå¸ meshÅCöIåWêÆå¬ model
		DirectX::XMFLOAT4X4     worldTransform;
		PBR_data_override       pbr_data_override;
	};

	struct TransparencyDrawInfo
	{
		ShaderId				shaderId;
		const Model::Mesh*		mesh;
		float					distance;
		DirectX::XMFLOAT4X4 worldTransform;
		PBR_data_override pbr_data_override;
	};

	std::unique_ptr<ModelShader>					shaders[static_cast<int>(ShaderId::EnumCount)];
	std::vector<DrawInfo>					drawInfos;
	std::vector<TransparencyDrawInfo>		transparencyDrawInfos;
	std::vector<ChunkDrawInfo> chunkDrawInfos;

	//constant buffer
	Microsoft::WRL::ComPtr<ID3D11Buffer>	meshConstantBuffer;
	Microsoft::WRL::ComPtr<ID3D11Buffer>	fogConstantBuffer;
	Microsoft::WRL::ComPtr<ID3D11Buffer>	skeletonConstantBuffer;

	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> diffuse_iem_shader_resource_view;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> specular_pmrem_shader_resource_view;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> lut_ggx_shader_resource_view;
};
