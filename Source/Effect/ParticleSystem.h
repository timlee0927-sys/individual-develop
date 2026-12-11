#pragma once
#include <d3d11.h>
#include <wrl.h>
#include <directxmath.h>

#include <vector>
#include <cstdint>
#include <functional>
#include <unordered_map>

#include "Shader/Shader.h"

using ProjectileCollisionTest = std::function<bool(const DirectX::XMFLOAT3& previousPosition,
	const DirectX::XMFLOAT3& currentPosition)>;

class particle_system
{
private:
	struct vertex
	{
		DirectX::XMFLOAT3 position;	//	位置
		DirectX::XMFLOAT2 texcoord;	//	UV
		DirectX::XMFLOAT4 color;	//	頂点色		
		DirectX::XMFLOAT4 param;	//	汎用パラメータ
	};

	struct particle_data
	{
		float x, y, z;
		float w, h;          // 現在のサイズ（毎フレーム計算）
		float w_start, h_start; // 開始サイズ
		float w_end, h_end;     // 終了サイズ（煙が膨らむ）
		float vx, vy, vz;
		float ax, ay, az;
		float alpha;
		float alpha_start;
		float timer;
		float max_timer;     // 元のtimer（進捗計算用）
		float type;
		bool anime;
		float anime_speed;
		float rot;           // 回転（煙の自然さ用）
		float rot_speed;
        float color_r, color_g, color_b; // 色補正（煙の自然さ用）
		bool applyForce = false;

		bool projectile = false;

		float prev_x = 0.0f;
		float prev_y = 0.0f;
		float prev_z = 0.0f;

		float travelledDistance = 0.0f;

		float projectileAge = 0.0f;
		float growDuration = 0.15f;

        float beamHeadV = 0.0f;
        uint32_t groupId = 0;
	};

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

	//	定数バッファのデータ定義
	struct constants
	{
		DirectX::XMFLOAT2 size;
		DirectX::XMFLOAT2 dummy;
	};

	struct ProjectileImpactState
	{
		DirectX::XMFLOAT3 position{};
		DirectX::XMFLOAT3 direction{};

		float timer = 0.0f;
		float duration = 0.12f;
	};

	
public:
	particle_system(ID3D11Device* device, Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> shader_resource_view, int komax = 1, int komay = 1, int num = 1000);

	~particle_system();
	void Smokeupdate(float elapsed_time);
	
	void ProjectileUpdate(float elapsedTime,const ProjectileCollisionTest& collisionTest = {});

	void render(const RenderContext& rc);

	void UseWispySmokeShader(ID3D11PixelShader* shader)
	{if (shader) { pixel_shader = shader; wispySmoke = true; }}

	void SetBillboard(int slot, const DirectX::XMFLOAT3& position,
		const DirectX::XMFLOAT2 & size, const DirectX::XMFLOAT4& color);
	void ClearBillboards(int slot);
	void ClearAll();

    void BeginProjectileGroup(uint32_t groupId, float growDuration, float lifetime);
    void SetProjectileGroupFront(uint32_t groupId, const DirectX::XMFLOAT3& front,
        const DirectX::XMFLOAT3& direction);

	void set(
		int type,
		float timer,
		DirectX::XMFLOAT3 p,
		DirectX::XMFLOAT3 v = DirectX::XMFLOAT3(0.0f, 0.0f, 0.0f),
		DirectX::XMFLOAT3 f = DirectX::XMFLOAT3(0.0f, 0.0f, 0.0f),
		DirectX::XMFLOAT2 size = DirectX::XMFLOAT2(1.0f, 1.0f),
		bool anime = false,
		float anime_speed = 24.0f
	);
	void setSmoke(
		int type,
		float timer,
		const DirectX::XMFLOAT3& p,
		const DirectX::XMFLOAT3& v,
		const DirectX::XMFLOAT3& f,
		float size_start,
		float size_end,
		float alpha_start = 0.5f,
        float rot_speed = 0.0f, 
		DirectX::XMFLOAT3 color = {1.0f, 1.0f, 1.0f}, 
		bool applyForce = false
	);

	void setFlame(
		int type,
		float timer,
		const DirectX::XMFLOAT3& position,
		const DirectX::XMFLOAT3& velocity,
		const DirectX::XMFLOAT3& force,
		const DirectX::XMFLOAT2& sizeStart,
		const DirectX::XMFLOAT2& sizeEnd,
		float alphaStart,
		float rotation,
		float rotationSpeed,
		const DirectX::XMFLOAT3& color,
		bool applyForce,
		bool anime,
		float animeSpeed,
		bool projectile = false,
		float growDuration = 0.15f,
		uint32_t groupId = 0);

	void BeginProjectileGroupImpact(uint32_t groupId,const DirectX::XMFLOAT3& hitPosition,
		const DirectX::XMFLOAT3& direction,float fadeDuration = 0.12f);

	void SetWind(DirectX::XMFLOAT3 wind) { windForce = wind; }
	void SetSmokeDrag(float drag){smokeDrag = (std::max)(drag, 0.0f);}
private:
	particle_data* data;	//	パーティクル情報
	vertex* vertices;		//	頂点バッファ書き込み情報
	int num_particles = 0;	//	パーティクル数
	int komax, komay;		//	Textureの縦横分割数
	float smokeDrag = 0.5f;

	bool wispySmoke = false;
	float smokeShaderTime = 0.0f;

	DirectX::XMFLOAT3 windForce = { 0, 0, 0 };

	Microsoft::WRL::ComPtr<ID3D11Buffer> vertex_buffer;
	Microsoft::WRL::ComPtr<ID3D11Buffer> constant_buffer;
	Microsoft::WRL::ComPtr<ID3D11Buffer> sceneConstantBuffer;

	Microsoft::WRL::ComPtr<ID3D11VertexShader> vertex_shader;
	Microsoft::WRL::ComPtr<ID3D11InputLayout> input_layout;
	Microsoft::WRL::ComPtr<ID3D11GeometryShader> geometry_shader;
	Microsoft::WRL::ComPtr<ID3D11GeometryShader> geometry_beam_shader;
	Microsoft::WRL::ComPtr<ID3D11PixelShader> pixel_shader;

	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> shader_resource_view;

    struct ProjectileGroupState
    {
        float age = 0.0f;
        float growDuration = 0.15f;
        float expireAge = 0.0f;
        bool alive = false;
        bool hasFront = false;
        DirectX::XMFLOAT3 front{};
        DirectX::XMFLOAT3 direction{};
    };
    std::unordered_map<uint32_t, ProjectileGroupState> m_projectileGroups;

	std::unordered_map<uint32_t, ProjectileImpactState>m_projectileImpacts;

private:
    std::vector<std::uint64_t> freeSlotMasks;
    int AcquireFreeSlot();
    void ActivateSlot(int slot);
    void ReleaseSlot(int slot);
    int BuildParticleVertices(bool& useBeamShader);
};
