#pragma once
#include <vector>
#include <wrl.h>
#include <d3d11.h>
#include <DirectXMath.h>
#include "Shader/Shader.h"
#include "Shader/BloomAdaptionShader.h"
#include "system/Sprite.h"

struct EffectParmsData
{
	DirectX::XMFLOAT3 fogColor = { 0.6f, 0.45f, 0.15f };
	float BasefogDensity = 0.3f;
	DirectX::XMFLOAT3 coreColor = { 1.0f, 0.9f, 0.6f };
	float FresnelPower = 1.8f; // リムライトの指数
	DirectX::XMFLOAT2 ScrollSpeed1 = { 0.4f , 0.2f };
	DirectX::XMFLOAT2 ScrollSpeed2 = { 0.6f , 0.2f };
	int NoiseTiling1 = 1.0f; // スケール倍率 / 密度
	int NoiseTiling2 = 2.0f;
	float DistortionStrength = 0.05f;
	float Flickerfrequency = 0.0f; // 点滅頻度
	float HDRIntensity = 1.0f;
	float bottomTransparency = 0.5f;
	float EdgeSoftener = 0.5f; // 中心部の透過率
	float displacementStrenth = 0.0f; // 表面の凹凸の強さ
	float NoiseContrast = 2.0f;
	float HeightFocus = 0.75f;
};

class EffectMeshRenderer
{
public:
	EffectMeshRenderer(ID3D11Device* device);
	~EffectMeshRenderer() {}

	void AddTexture(ID3D11Device* device, const char* filename, ID3D11ShaderResourceView** srv);

	// 球描画
	void DrawSphere(
		const DirectX::XMFLOAT3& position,
		float radius,
		const DirectX::XMFLOAT4& color,EffectParmsData effectParms = EffectParmsData(), ID3D11ShaderResourceView* psTex = nullptr,
		ID3D11ShaderResourceView* vsTex = nullptr, bool isHalfSphere = false);



	// 描画実行
	void Render(const RenderContext& rc,const DirectX::XMFLOAT4X4& view,
		const DirectX::XMFLOAT4X4& projection);

	void settime(float time) { m_time = time; }

private:
	struct Mesh
	{
		Microsoft::WRL::ComPtr<ID3D11Buffer>	vertexBuffer;
		UINT									vertexCount;
	};

	struct Instance
	{
		Mesh* mesh;
		DirectX::XMFLOAT4X4		worldTransform;
		DirectX::XMFLOAT4		color;
		EffectParmsData effectParms;

		ID3D11ShaderResourceView* psTexture = nullptr;
		ID3D11ShaderResourceView* vsTexture = nullptr;
	};

	struct CbMesh
	{
		DirectX::XMFLOAT4X4		worldViewProjection;
		DirectX::XMFLOAT4X4		world;
		DirectX::XMFLOAT4		color;
		DirectX::XMFLOAT4		cameraPosition;
		
	};

	struct CbEffectParms
	{
		DirectX::XMFLOAT3 fogColor;
		float BasefogDensity;
		DirectX::XMFLOAT3 coreColor ;
		float FresnelPower ; // リムライトの指数
		DirectX::XMFLOAT2 ScrollSpeed1 ;
		DirectX::XMFLOAT2 ScrollSpeed2 ;
		int NoiseTiling1 ; // スケール倍率 / 密度
		int NoiseTiling2 ;
		float DistortionStrength ;
		float Flickerfrequency ; // 点滅頻度
		float HDRIntensity ;
		float bottomTransparency ;
		float EdgeSoftener ; // 中心部の透過率
		float displacementStrenth ; // 表面の凹凸の強さ

		float time;
		float NoiseContrast;
        float HeightFocus;
		float padding;
	};

	struct EffectVertex
	{
		DirectX::XMFLOAT3 position;
		DirectX::XMFLOAT3 normal;
		DirectX::XMFLOAT2 texcoord;
	};

	// メッシュ生成
	void CreateMesh(ID3D11Device* device, const std::vector<EffectVertex>& vertices, Mesh& mesh);

	// 球メッシュ作成
	void CreateSphereMesh(ID3D11Device* device, float radius, int subdivisions);



private:
	Mesh										sphereMesh;
	Mesh										halfsphereMesh;
	std::vector<Instance>						instances;
	Microsoft::WRL::ComPtr<ID3D11VertexShader>	vertexShader;
	Microsoft::WRL::ComPtr<ID3D11PixelShader>	pixelShader;
	Microsoft::WRL::ComPtr<ID3D11InputLayout>	inputLayout;

	Microsoft::WRL::ComPtr<ID3D11Buffer>		constantBuffer;
	Microsoft::WRL::ComPtr<ID3D11Buffer>		effectparmsBuffer;

	float m_time;

};