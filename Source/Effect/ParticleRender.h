#pragma once
#include "ParticleSystem.h"
#include "Phase2SurfaceEmitter.h"
#include <vector>

enum class TreeHitImpactMode
{
	Slash,
	Burst
};

enum class GroundBurstMode
{
	footShock,
	JumpAttack
};

enum class GlowMode
{
	Stun,
	LockOn,

	Count
};

struct EnergyShootEvent
{
	uint32_t shotId = 0;

	DirectX::XMFLOAT3 start{};
	DirectX::XMFLOAT3 target{};

	float spawnTMin = 0.0f;
	float spawnTMax = 0.0f;

	float speedMin = 0.0f;
	float speedMax = 0.0f;
};

class ParticleRender
{
public:
	ParticleRender() {};
	~ParticleRender() {};

	void init();
	void LoadParticle(ID3D11Device* device, std::unique_ptr<particle_system>& particle, const char* texturePath, int columns, int rows, int maxParticles);
	void Update(float elapsedTime, const ProjectileCollisionTest& Collision = {});
	void UpdateWind(float elapsedTime);
	//void Render(const RenderContext& rc);
	void Render(const RenderContext& rc, bool renderExecutionGlow = true);
    void ClearAttackParticles();

    void UpdatePhase2DamageParticles(float elapsedTime, bool active,
        const std::vector<Phase2ParticleEmitter>& sources);
    void ClearPhase2Particles();
    void DrawPhase2ParticleGUI();
    

	void ResetAnimationPreview();
	void DrawPlayerDebugGUI();
	void DrawBossDebugGUI();

	//Effects
	void UpdateExecutionGlow(float elapsedTime,
		const DirectX::XMFLOAT3& position, bool visible, GlowMode mode = GlowMode::Stun);
	void EmitArenaDust(const DirectX::XMFLOAT3& arenaCenter, float elapsedTime);

	//player
	void EmitTreeHitImpact(const DirectX::XMFLOAT3& position,const DirectX::XMFLOAT3& impactDirection,
		const DirectX::XMFLOAT3& slashDirection,TreeHitImpactMode mode = TreeHitImpactMode::Slash);
	void EmitExecutionBurst(const DirectX::XMFLOAT3& position, const DirectX::XMFLOAT3& outwardDirection);

	//Enemy
	void EmitGroundSlamImpact(const DirectX::XMFLOAT3& position, float spatialScale = 1.0f);

	void StartEnergyFlameTransition(float duration);
	
	void EmitEnergyFlame(const DirectX::XMFLOAT3& position);
	void EmitEnergySmoke(const DirectX::XMFLOAT3& position);

	void StartEnergyRelease(const DirectX::XMFLOAT3& center);
	
	void SetEnergyShotFront(uint32_t shotId, const DirectX::XMFLOAT3& front,
		const DirectX::XMFLOAT3& direction);
	void ImpactEnergyShot(uint32_t shotId,const DirectX::XMFLOAT3& hitPosition,
		const DirectX::XMFLOAT3& direction);

	void EmitGroundSpark(const DirectX::XMFLOAT3& position, const DirectX::XMFLOAT3& normal);
	void EmitGroundBurst(const DirectX::XMFLOAT3& position, GroundBurstMode mode = GroundBurstMode::footShock, float spatialScale = 1.0f);

	std::vector<EnergyShootEvent>ConsumeEnergyShootEvents();

	void StartDeathSmokeBurst(const DirectX::XMFLOAT3& center,float radius = 1.2f,
		float halfHeight = 2.0f);

	void UpdateJumpDropWarningParticles(float elapsedTime,bool active,
		const DirectX::XMFLOAT3& center);

    //Getters
	void SetEnergyReleaseTarget(const DirectX::XMFLOAT3& target) { energyRelease.latestTarget = target; }
	const DirectX::XMFLOAT3& GetWindDirection() const { return windSystem.windDirection; }

private:
    std::unique_ptr<particle_system> phase2SmokeParticles;
    std::unique_ptr<particle_system> phase2EmberParticles;
    std::unique_ptr<particle_system> phase2DebrisParticles;
    Phase2EmissionClock phase2EmissionClock;
	size_t phase2SmokeSourceCursor = 0;

	std::unique_ptr<particle_system> dustParticles;
	std::unique_ptr<particle_system> hitSmokeParticles;
	std::unique_ptr<particle_system> hitDebrisParticles;
	std::unique_ptr<particle_system> executionBurstFlashParticles;
	std::unique_ptr<particle_system> executionBurstSparkParticles;

	std::unique_ptr<particle_system> slamDebrisParticles;
	std::unique_ptr<particle_system> slamRockParticles;

	std::unique_ptr<particle_system> energyFlameParticles;
	std::unique_ptr<particle_system> energySmokeParticles;

	std::unique_ptr<particle_system> energyBurstParticles;
	std::unique_ptr<particle_system> energyGatherParticles;
	std::unique_ptr<particle_system> energyShootParticles;

	std::unique_ptr<particle_system> groundSparkParticles;
	std::unique_ptr<particle_system> groundBurstParticles;

	std::unique_ptr<particle_system> executionGlowParticles;
	float executionGlowTime[static_cast<int>(GlowMode::Count)] = {0};

	std::unique_ptr<particle_system> deathBlackSmokeParticles;
	std::unique_ptr<particle_system> deathWhiteSmokeParticles;
	std::unique_ptr<particle_system> deathDustParticles;
	std::unique_ptr<particle_system> deathEmberGlowParticles;
	std::unique_ptr<particle_system> deathEmberSparkParticles;

	struct WindSystem
	{
		DirectX::XMFLOAT3 windDirection = { 1.0f, 0.0f, 0.3f };
		float windChangeTime = 0.0f;
		float windChangeDuration = 3.0f;
		DirectX::XMFLOAT3 targetWindDir = { 1.0f, 0.0f, 0.3f };
	} windSystem;

	//Arena Dust Debug
	struct ArenaDust
	{
		int gridIndex = 0;
		float dustRadius = 20.0f;
		float dustEmitTimer = 0.0f;
		float dustAlpha = 0.01f;
		float dustAlphaMax = 0.5f;
		float dustSizeStart = 0.1f;
		float dustSizeEnd = 0.1f;
		float dustLife = 3.0f;
		float dustInterval = 0.1f;
		float dustUpForce = 0.01f;
		DirectX::XMFLOAT3 dustColor = { 191.0f / 255, 164.0f / 255, 96.0f / 255 };
		int   dustEmitCount = 10;
		float dustWindStrength = 5.0f;
	}arenaDust;

	//player
	struct TreeHitImpactParams
	{
		bool enable = true;

		int smokeCount = 12;
		float smokeLife = 0.80f;
		float smokeLifeRandom = 0.10f;
		float smokeStartSize = 0.35f;
		float smokeEndSize = 1.0f;
		float smokeAlpha = 0.15f;
		float smokeUpSpeed = 0.0f;
		float smokeForwardSpeed = 0.20f;
		DirectX::XMFLOAT3 smokeColor = { 0.699f, 0.677f, 0.677f };

		int debrisCount = 50;
		float debrisLife = 0.75f;
		float debrisLifeRandom = 0.20f;
		float debrisStartSize = 0.06f;
		float debrisEndSize = 0.021f;
		float debrisAlpha = 0.8f;
		float debrisForwardSpeedMin = 0.55f;
		float debrisForwardSpeedMax = 1.2f;
		DirectX::XMFLOAT3 debrisColor = { 1.0f,0.969f, 0.965f };
	}treeHitImpact;

	struct TreeBurstImpactParams
	{
		bool enable = true;
		int largeCount = 24;
		float largeSizeMin = 0.08f;
		float largeSizeMax = 0.14f;
		float largeSpeedMin = 2.0f;
		float largeSpeedMax = 7.0f;

		int smallCount = 128;
		float smallSizeMin = 0.025f;
		float smallSizeMax = 0.1f;
		float smallSpeedMin = 2.0f;
		float smallSpeedMax = 7.0f;

		float lifeMin = 1.0f;
		float lifeMax = 1.4f;
		float upwardSpeed = 1.8f;
		float gravity = -12.0f;
		float spawnRadius = 0.015f;
		float endSizeScale = 0.75f;
		float alpha = 0.80f;
		float rotationSpeedMin = 4.0f;
		float rotationSpeedMax = 5.1f;
		DirectX::XMFLOAT3 debrisColor = { 0.773f, 0.733f, 0.73f };

		int smokeCount = 20;
		float smokeLifeMin = 0.37f;
		float smokeLifeMax = 1.86f;
		float smokeStartSize = 0.56f;
		float smokeEndSizeMin = 1.54f;
		float smokeEndSizeMax = 3.0f;
		float smokeSpeed = 1.72f;
		float smokeUpwardSpeed = 0.36f;
		float smokeAlpha = 0.027f;
		float smokeRotationSpeedMin = 1.29f;
		float smokeRotationSpeedMax = 1.38f;
		DirectX::XMFLOAT3 smokeColor = { 0.961f, 0.954f, 0.942f };
	} treeBurstImpact;

	
	struct ExecutionBurst
	{
		bool enable = true;
		float surfaceOffset = 0.18f;
		float flashLife = 0.19f;
		float flashEndSize = 1.10f;
		float haloLife = 0.18f;
		float haloEndSize = 1.65f;

		int sparkCount = 300;
		float sparkSpeedMin = 1.0f;
		float sparkSpeedMax = 4.0f;
		float sparkLifeMin = 0.14f;
		float sparkLifeMax = 0.98f;
		DirectX::XMFLOAT3 SparkColor = { 1.0f, 0.525f, 0.0f };
		float SparkAlpha = 1.0f;

		int emberCount = 9;
		float emberSpeedMin = 0.11f;
		float emberSpeedMax = 3.0f;
		float emberLifeMin = 0.22f;
		float emberLifeMax = 0.85f;
		DirectX::XMFLOAT3 emberColor = { 0.997f, 0.455f, 0.021f };
		float emberAlpha = 0.85f;
	} executionBurstParams;
	
	//boss
	struct StunPoint
	{
		DirectX::XMFLOAT2 OuterSize = { 0.20f, 0.20f };
		DirectX::XMFLOAT3 OuterColor = { 0.994f, 0.588f, 0.021f, };
		float OuterAlpha = 0.35f;

		DirectX::XMFLOAT2 CoreSize = { 0.06f, 0.06f };
		DirectX::XMFLOAT3 CoreColor = { 4.0f, 4.0f, 4.0f, };
		float CoreAlpha = 1.0f;

	}stunPointParams;

	struct LockOn
	{
		DirectX::XMFLOAT2 OuterSize = { 0.20f, 0.20f };
		DirectX::XMFLOAT3 OuterColor = { 0.99f, 0.99f, 0.99f, };
		float OuterAlpha = 0.35f;

		DirectX::XMFLOAT2 CoreSize = { 0.06f, 0.06f };
		DirectX::XMFLOAT3 CoreColor = { 4.0f, 4.0f, 4.0f, };
		float CoreAlpha = 1.0f;

	}lockOnParams;

	struct GroundBurst
	{
		bool enable = true;
		int largeCount = 24;
		float largeSizeMin = 0.08f;
		float largeSizeMax = 0.14f;
		float largeSpeedMin = 1.0f;
		float largeSpeedMax = 2.0f;

		int smallCount = 100;
		float smallSizeMin = 0.025f;
		float smallSizeMax = 0.1f;
		float smallSpeedMin = 1.0f;
		float smallSpeedMax = 2.0f;

		float lifeMin = 1.0f;
		float lifeMax = 1.4f;
		float upwardSpeedMin = 1.0f;
		float upwardSpeedMax = 4.0f;
		float gravity = -12.0f;
		float spawnRadius = 2.0f;
		float endSizeScale = 0.75f;
		float alpha = 0.80f;
		float rotationSpeedMin = 2.0f;
		float rotationSpeedMax = 5.0f;
		DirectX::XMFLOAT3 debrisColor = { 0.705f, 0.616f, 0.456f };

		int smokeCount = 50;
		float smokeLifeMin = 0.9f;
		float smokeLifeMax = 2.0f;
		float smokeStartSize = 1.07f;
		float smokeEndSizeMin = 1.54f;
		float smokeEndSizeMax = 5.0f;
		float smokeSpeed = 6.0f;
		float smokeUpwardSpeed = 1.0f;
		float smokeAlpha = 0.07f;
		float smokeRotationSpeedMin = 1.0f;
		float smokeRotationSpeedMax = 2.0f;
		DirectX::XMFLOAT3 smokeColor = { 0.52f, 0.407f, 0.213f };
	} ;
	GroundBurst groundBurst;
	GroundBurst jumpBurst
	{
		true,
		26,
		0.08f,
		0.18f,
		 2.0f,
		 3.0f,

		100,
		0.032f,
		0.1f,
		1.0f,
		2.0f,

		2.0f,
		3.0f,
		1.0f,
		4.0f,
		-10.0f,
		2.0f,
		1.0f,
		0.80f,
		2.0f,
		5.0f,
		{ 0.705f, 0.616f, 0.456f },

		50,
		1.0f,
		3.0f,
		3.0f,
		1.0f,
		5.0f,
		5.0f,
		1.0f,
		0.12f,
		2.0f,
		3.0f,
		{ 0.799f, 0.602f, 0.265f }
	};

	struct JumpDropWarningParticleParams
	{
		bool enabled = true;

		float emitPerSecond = 2000.0f;

		float beamRadius = 0.0f;          // エネルギー帯の半径
		float beamThickness = 0.25f;      // リングの厚さ
		float beamHeight =8.0f;          // エネルギー帯全体の高さ

		float inwardSpeed = 0.45f;        // 中心に向けて収縮
		float swirlSpeed = 0.0f;         // わずかに回転
		float horizontalJitter = 0.08f;   // 弱い乱流

		float fallSpeedMin = 0.0f;
		float fallSpeedMax = 10.75f;

		float lifetimeMin = 1.55f;
		float lifetimeMax = 2.60f;

		float sizeMin = 0.18f;
		float sizeMax = 0.33f;

		float alpha = 0.9f;
		DirectX::XMFLOAT3 color = { 1.0f, 0.12f, 0.05f };

		float carry = 0.0f;

	}jumpDropWarningParams;

	struct GroundSlamParameters
	{
		bool enable = true;
		// 3. 爆発時の煙（Dust Cloud）
		int dustCount = 24;
		float dustStartSize = 0.8f;
		float dustEndSize = 2.0f;
		float dustLife = 1.59f;
		float dustAlpha = 0.09f;
		DirectX::XMFLOAT3 dustColor = { 0.712, 0.555, 0.359 }; 
	}groundSlamParams;

	struct GroundSlamRock
	{
		int rockCount = 600;
		float rockSpeedMin = 0.0f;
		float rockSpeedMax = 1.8f;
		float rockSize = 0.04f;
		float rockLife = 1.5f;
		float gravity = -14.0f; // 重力で岩を地面に落とす
		DirectX::XMFLOAT3 rockColor = { 173.0f / 255,140.0f / 255, 84.0f / 255 };
	};

	GroundSlamRock debrisParams =
	{
		600,
		0.0f,
		1.8f,
		0.04f,
		1.5f,
		-14.0f,
		{ 173.0f / 255, 140.0f / 255, 84.0f / 255 }
	};

	GroundSlamRock rockParams =
	{
		100,
		1.8f,
		4.2f,
		0.05f,
		1.5f,
		-20.0f,
		{ 108.0f / 255, 89.0f / 255, 56.0f / 255 }
	};

	struct EnergyFlameParams
	{
		bool enable = true;
		int emitCount = 97;

		// 光球の半径付近に生成
		float sphereRadiusMin = 0.0f;
		float sphereRadiusMax = 0.4f;

		// 外側へ伸ばす
		float outwardSpeedMin = 0.0f;
		float outwardSpeedMax = 4.3f;

		// 外側へゆっくり広げる
		float radialAccelMin = 0.0f;
		float radialAccelMax = 2.6f;

		// 接線方向に揺らす
		float tangentSpeedMin = 1.0f;
		float tangentSpeedMax = 0.0f;

		// 接線方向に少し力を加え、炎をまっすぐな形にしない
		float tangentAccelMin = 0.0f;
		float tangentAccelMax = 0.0f;

		// 生存時間
		float lifeMin = 1.1f;
		float lifeMax = 0.0f;

		// Sprite のサイズ: 細長い形
		DirectX::XMFLOAT2 sizeStartMin = { 0.1f, 0.2f };
		DirectX::XMFLOAT2 sizeStartMax = { 0.1f, 0.0f };

		DirectX::XMFLOAT2 sizeEndMin = { 0.2f, 0.5f };
		DirectX::XMFLOAT2 sizeEndMax = { 1.0f, 3.0f };

		// 不透明度
		float alphaMin = 0.0f;
		float alphaMax = 0.05f;

		// 発光色
		DirectX::XMFLOAT3 colorMin = { 0.876f, 0.836f, 0.372f };
		DirectX::XMFLOAT3 colorMax = { 1.0f, 0.971f, 0.0f };

		// 粒子が整列しすぎないよう、回転をランダムに追加
		float rotationJitter = 0.20f;

		// 自転速度
		float rotationSpeedMin = -0.8f;
		float rotationSpeedMax = 0.8f;
	};
	EnergyFlameParams energyFlameParams;

	EnergyFlameParams flameParamStart;
	EnergyFlameParams flameParamEnd;
	EnergyFlameParams flameParamDefault;

	struct EnergySmokeParams
	{
		bool enable = true;
        
		int emitCount = 2;

		float spawnRadiusMin = 0.15f;
		float spawnRadiusMax = 0.55f;

		float outwardSpeedMin = 0.05f;
		float outwardSpeedMax = 0.55f;

		float tangentSpeedMin = 0.05f;
		float tangentSpeedMax = 0.30f;

		float lifeMin = 0.45f;
		float lifeMax = 0.90f;

		float sizeStartMin = 0.15f;
		float sizeStartMax = 0.30f;

		float sizeEndMin = 0.45f;
		float sizeEndMax = 0.85f;

		float alphaMin = 0.015f;
		float alphaMax = 0.055f;

		DirectX::XMFLOAT3 colorMin = { 1.15f,0.85f,0.38f };
		DirectX::XMFLOAT3 colorMax = { 1.8f,1.30f,0.65f };
	};
	EnergySmokeParams energySmokeParams;

	enum class EnergyPulsePhase
	{
		Gather,
		Shoot,
	};


	struct EnergyReleasePulse
	{
		EnergyPulsePhase phase =
			EnergyPulsePhase::Gather;

		float timer = 0.0f;
		float beamEmitTimer = 0.0f;

		// 各 pulse の位置
		DirectX::XMFLOAT3 position = { 0,0,0 };
		DirectX::XMFLOAT3 shootTarget = { 0,0,0 };

		uint32_t shotId = 0;
	};

	uint32_t m_nextEnergyShotId = 1;

	struct EnergyReleaseState
	{
		bool active = false;

		float scatterTimer = 0.0f;
		float gatherSpawnTimer = 0.0f;
		int spawnedCount = 0;

		DirectX::XMFLOAT3 center = { 0,0,0 };
		DirectX::XMFLOAT3 latestTarget = { 0,0,0 };

		std::vector<EnergyReleasePulse> pulses;

	};

	struct EnergyFlameTransition
	{
		bool active = false;
		bool restorePending = false;
		float timer = 0.0f;
		float duration = 1.0f;
	};
	EnergyFlameTransition energyFlameTransition;

	// パーティクルを散布 -> 集束 -> 放出
	struct EnergyBurstParams
	{
		int count = 60;

		float spawnRadius = 3.0f;
		// 漂う速度
		float driftSpeedMin = 0.7f;
		float driftSpeedMax = 1.4f;

		// 少し上向きに漂う
		float upwardSpeedMin = 0.1f;
		float upwardSpeedMax = 0.3f;

		float lifeMin = 2.00f;
		float lifeMax = 3.00f;

		float sizeStartMin = 0.05f;
		float sizeStartMax = 0.07f;

		float sizeEndMin = 0.10f;
		float sizeEndMax = 0.20f;

		float alphaMin = 0.50f;
		float alphaMax = 2.00f;

		DirectX::XMFLOAT3 colorMin = { 0.992f, 0.856f, 0.644f };
		DirectX::XMFLOAT3 colorMax = { 1.0f, 0.672f, 0.0f };	
	};

	EnergyBurstParams energyBurstParams;

	struct EnergyGatherParams
	{
		bool active = true;

		int emitCount = 4;

		float spawnRadiusMin = 0.1f;
		float spawnRadiusMax = 0.5f;

		float speedMin = 1.5f;
		float speedMax = 3.0f;

		float swirlMin = -0.4f;
		float swirlMax = 0.4f;

		float sizeStartMin = 0.01f;
		float sizeStartMax = 0.02f;

		float sizeEndMin = 0.07f;
		float sizeEndMax = 0.11f;

		float alphaMin = 0.63f;
		float alphaMax = 0.81f;

		DirectX::XMFLOAT3 colorMin = { 0.985f, 0.953f, 0.559f };
		DirectX::XMFLOAT3 colorMax ={ 0.965f, 0.899f, 0.276f };

	// Gather Core
		int coreEmitCount = 50;

		float coreStartTime = 0.35f;

		float coreRadiusStart = 0.06f;
		float coreRadiusEnd = 0.23f;

		float coreSizeMin = 0.51f;
		float coreSizeMax = 0.13f;

		float coreAlphaMin = 0.01f;
		float coreAlphaMax = 0.015f;

		float coreLifeMin = 0.25f;
		float coreLifeMax = 0.14f;
	};
	EnergyGatherParams energyGatherParams;

	struct EnergyBeamFlowParams
	{
		bool enable = true;

		float particlesPerMeter = 5.0f;
		int minEmitCount = 15;
		int maxEmitCount = 150;

		float emitInterval = 0.03f;

		float spawnTMin = 0.2f;
		float spawnTMax = 0.5f;

		float speedMin = 15.0f;
		float speedMax = 20.0f;

		// Beam の周囲に少しオフセット
		float jitterRadiusMin = 0.0f;
		float jitterRadiusMax = 0.01f;

		float lifeMin = 0.0f;
		float lifeMax = 2.0f;
		float endHoldTime = 0.1f;

		float alphaMin = 0.00f;
		float alphaMax = 0.10f;

		float growDurationMin = 0.20f;
		float growDurationMax = 1.0f;

		DirectX::XMFLOAT2 sizeStartMin = { 0.0f, 0.0f };
		DirectX::XMFLOAT2 sizeStartMax = { 0.0f, 0.0f };

		DirectX::XMFLOAT2 sizeEndMin = { 0.1f, 3.0f };
		DirectX::XMFLOAT2 sizeEndMax = { 0.3f, 7.0f };

		DirectX::XMFLOAT3 colorMin = { 0.967f, 0.973f, 0.778f };
		DirectX::XMFLOAT3 colorMax = { 0.97f, 0.981f, 0.439f };
		
	};
	EnergyBeamFlowParams energyBeamFlowParams;

	struct EnergyReleaseParams
	{
		float scatterDelay = 0.35f;
		float gatherDuration = 1.05f;
		float shootDuration = 0.08f;
		float gatherInterval = 0.2f;

		float spawnYMin = 0.25f;

		int repeatCount = 10;
	};
    EnergyReleaseParams energyReleaseParams;
	EnergyReleaseState energyRelease;

	std::vector<EnergyShootEvent>m_energyShootEvents;

	struct GroundSparkParams
	{
		// メインの火花
		int sparkCount = 100;

		float speedMin = 3.0f;
		float speedMax = 6.0f;

		float lifeMin = 0.14f;
		float lifeMax = 0.34f;

		// 値が大きいほど、上方向へ強く噴き出す
		float normalBiasMin = 0.3f;
		float normalBiasMax = 0.9f;

		// 横方向へ広がる
		float tangentSpread = 1.0f;

		float gravity = -18.0f;

		DirectX::XMFLOAT2 sizeStartMin =
		{ 1.0f, 0.1f };

		DirectX::XMFLOAT2 sizeStartMax =
		{ 1.0f, 0.1f };

		DirectX::XMFLOAT2 sizeEndMin =
		{ 0.1f, 0.2f };

		DirectX::XMFLOAT2 sizeEndMax =
		{ 0.1f, 1.2f };

		float alphaMin = 0.05f;
		float alphaMax = 0.30f;

		DirectX::XMFLOAT3 colorMin =
		{ 0.973f, 0.69f, 0.485f };

		DirectX::XMFLOAT3 colorMax =
		{ 3.5f, 2.2f, 0.5f };


		// 地面近くを飛ぶ小さな火花
		int groundSparkCount = 20;

		float groundSpeedMin = 3.0f;
		float groundSpeedMax = 6.0f;

		float groundLifeMin = 0.10f;
		float groundLifeMax = 0.30f;
	};
	GroundSparkParams groundSparkParams;

	struct DeathBurstState
	{
		bool emitting = false;

		DirectX::XMFLOAT3 center{};
		float radius = 1.2f;
		float halfHeight = 2.0f;

		float elapsed = 0.0f;
		float blackAccumulator = 0.0f;
		float whiteAccumulator = 0.0f;
	}deathBurst;

	struct DeathSmokeParams
	{
		// 最初の爆発数
		int blackCount = 200;
		int whiteCount = 140;
		int dustCount = 700;

		// 継続して噴出
		float burstDuration = 0.45f;
		float blackEmitRate = 400.0f;
		float whiteEmitRate = 100.0f;

		// Black Smoke
		float blackAlpha = 0.05f;
		float blackStartSize = 0.32f;
		float blackEndSize = 1.95f;
		float blackSpeed = 7.0f;
		float blackLife = 0.9f;
		float blackDrag = 3.2f;

		// White Smoke
		float whiteAlpha = 0.046f;
		float whiteStartSize = 0.32f;
		float whiteEndSize = 1.31f;
		float whiteSpeed = 4.4f;
		float whiteLife = 0.75f;
		float whiteDrag = 0.8f;

		// White Dust
		float dustAlpha = 0.7f;
		float dustSize = 0.06f;
		float dustSpeed = 2.5f;
		float dustLife = 2.5f;
		float dustDrag = 0.6f;
		DirectX::XMFLOAT3 dustColor = { 0.95f, 0.95f, 1.0f }; //248,166,69

		// 煙の動き
		float upwardSpeed = 0.3f;
		float buoyancy = 0.8f;
		float windStrength = 2.0f;

		// 色
		DirectX::XMFLOAT3 blackColor = { 0.08f, 0.08f, 0.10f };
		DirectX::XMFLOAT3 whiteColor = { 0.82f, 0.84f, 0.88f };

		// 実際の描画時に適用する透明度倍率
		float blackOpacity = 1.0f;
		float whiteOpacity = 1.0f;

		// Burning Wood Debris
		float burningRatio = 0.60f;

		float emberGlowScale = 0.3f;
		float emberGlowAlpha = 1.0f;

		float emberSparkSize = 0.025f;
		float emberSparkSpeed = 1.5f;
		float emberSparkLife = 0.9f;
		float emberSparkChance = 0.35f;

		DirectX::XMFLOAT3 emberGlowColor = { 3.0f, 0.75f, 0.08f };
	};
	DeathSmokeParams deathSmokeParams;

	struct Phase2ParticleParams
	{
		bool enabled = true;

		float smokePerSecond = 20.0f;
		float embersPerSecond = 50.0f;
		float debrisPerSecond = 50.0f;
		float surfaceOffset = 0.015f;

		// Smoke
		float smokeAlpha = 0.28f;
		float smokeSize = 1.49f;
		float smokeEndWidthScale = 1.01f;
		float smokeEndHeightScale = 1.0f;

		float smokeOutwardSpeed = 0.54f;
		float smokeSpreadSpeed = 1.22f;
		float smokeRiseSpeed = 1.04f;
		float smokeUpForce = 0.00f;

		// Ember & Debris
		float emberSize = 0.109f;
		float debrisSize = 0.06f;

		DirectX::XMFLOAT3 smokeColor = { 0.16f, 0.13f, 0.11f };
		DirectX::XMFLOAT3 emberColor = { 1.0f, 0.18f, 0.025f };
		DirectX::XMFLOAT3 debrisColor = { 0.28f, 0.15f, 0.07f };

	} phase2ParticleParams;

private:
	void InitEnergyFlameParams();
	void UpdateEnergyFlameTransition(float elapsedTime);
	DirectX::XMFLOAT3 RandomEnergyReleasePosition(const DirectX::XMFLOAT3& center);
	void SpawnEnergyReleasePulse();

	void UpdateEnergyRelease(float elapsedTime);

	void EmitBurstScatter(const DirectX::XMFLOAT3& center);
	void EmitGatherParticles(const DirectX::XMFLOAT3& center, float gatherT);
	void EmitGatherCore(const DirectX::XMFLOAT3& center, float gatherT);
	void EmitEnergyBeamFlow(const DirectX::XMFLOAT3& start, const DirectX::XMFLOAT3& target, uint32_t shotId = 0);
	void StopEnergyShotEmission(uint32_t shotId);

	void UpdateDeathSmokeBurst(float elapsedTime);
	void EmitDeathSmoke(particle_system& particles,int count,bool white);
	void EmitDeathDust(int count);
};