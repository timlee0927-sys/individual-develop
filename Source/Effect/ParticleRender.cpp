#include "ParticleRender.h"
#include "System/GpuResourceUtils.h"
#include "System/Graphics.h"
#include "System/Misc.h"
#include<imgui.h>
#include <algorithm>
#include <cmath>

//helpers
inline float RandomRange(float minValue, float maxValue)
{
	const float t = static_cast<float>(rand()) / static_cast<float>(RAND_MAX);
	return minValue + (maxValue - minValue) * t;
}

static float LerpFloat(float a, float b, float t)
{
	return a + (b - a) * t;
}

static DirectX::XMFLOAT2 LerpFloat(const DirectX::XMFLOAT2& a, const DirectX::XMFLOAT2& b, float t)
{
	return { LerpFloat(a.x, b.x, t), LerpFloat(a.y, b.y, t) };
}

static DirectX::XMFLOAT3 LerpFloat(const DirectX::XMFLOAT3& a, const DirectX::XMFLOAT3& b, float t)
{
	return { LerpFloat(a.x, b.x, t), LerpFloat(a.y, b.y, t), LerpFloat(a.z, b.z, t) };
}

static DirectX::XMFLOAT3 NormalizeSafe(const DirectX::XMFLOAT3& v, const DirectX::XMFLOAT3& fallback = { 0.0f, 1.0f, 0.0f })
{
	const float lenSq = v.x * v.x + v.y * v.y + v.z * v.z;
	if (lenSq <= 0.0000001f) return fallback;
	const float invLen = 1.0f / sqrtf(lenSq);
	return { v.x * invLen, v.y * invLen, v.z * invLen };
}

static DirectX::XMFLOAT3 Cross(const DirectX::XMFLOAT3& a, const DirectX::XMFLOAT3& b)
{
	return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}

static DirectX::XMFLOAT3 RandomUnitDirection(float yMin = -1.0f, float yMax = 1.0f)
{
	const float y = RandomRange(yMin, yMax);
	const float angle = RandomRange(0.0f, DirectX::XM_2PI);
	const float h = sqrtf((std::max)(0.0f, 1.0f - y * y));
	return { h * cosf(angle), y, h * sinf(angle) };
}

static DirectX::XMFLOAT3 RandomTangentDirection(const DirectX::XMFLOAT3& normal)
{
	DirectX::XMFLOAT3 helper = fabsf(normal.y) < 0.90f ? DirectX::XMFLOAT3{ 0,1,0 } : DirectX::XMFLOAT3{ 1,0,0 };
	DirectX::XMFLOAT3 tangentA = NormalizeSafe(Cross(helper, normal));
	DirectX::XMFLOAT3 tangentB = NormalizeSafe(Cross(normal, tangentA));
	const float angle = RandomRange(0.0f,DirectX::XM_2PI);

	return
	{
		tangentA.x * cosf(angle) + tangentB.x * sinf(angle),
		tangentA.y * cosf(angle) + tangentB.y * sinf(angle),
		tangentA.z * cosf(angle) + tangentB.z * sinf(angle)
	};
}

static DirectX::XMFLOAT2 RandomRange(const DirectX::XMFLOAT2& minValue,const DirectX::XMFLOAT2& maxValue)
{
	return
	{ RandomRange(minValue.x, maxValue.x),RandomRange(minValue.y, maxValue.y) };
}

static DirectX::XMFLOAT3 RandomRange(const DirectX::XMFLOAT3& minValue,const DirectX::XMFLOAT3& maxValue)
{
	return
	{
		RandomRange(minValue.x, maxValue.x),
		RandomRange(minValue.y, maxValue.y),
		RandomRange(minValue.z, maxValue.z)
	};
}

void ParticleRender::LoadParticle(ID3D11Device* device, std::unique_ptr<particle_system>& particle, const char* texturePath, int columns, int rows, int maxParticles)
{
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv;

	HRESULT hr = GpuResourceUtils::LoadTexture(device,texturePath,srv.GetAddressOf(),nullptr);
	_ASSERT_EXPR(SUCCEEDED(hr), HRTrace(hr));

	particle = std::make_unique<particle_system>(device,srv,columns,rows,maxParticles);
}


//Main
void ParticleRender::init()
{
	ID3D11Device* device = Graphics::Instance().GetDevice();
	
    // 砂ぼこり
	LoadParticle(device, dustParticles, "Data\\Particle\\T_Smoke_D.png", 1, 1, 3000);

	// Player に命中した後の煙
	LoadParticle(device, hitSmokeParticles, "Data\\Particle\\T_Smoke_D.png", 1, 1, 300);
	// Player に命中した後の破片 / 火花
	LoadParticle(device, hitDebrisParticles, "Data\\Particle\\ki2.png", 2, 2, 600);

	LoadParticle(device, executionBurstFlashParticles,"Data/Particle/Particle_Soft.png", 1, 1, 16);
	LoadParticle(device, executionBurstSparkParticles,"Data/Particle/Particle_Soft.png", 1, 1, 512);

	// Boss が地面を叩いたときの破片
	LoadParticle(device, slamDebrisParticles, "Data\\Particle\\T_GenericChunks.PNG", 3, 3, 1000);
	// big Rock
	LoadParticle(device, slamRockParticles, "Data\\Particle\\T_Stones2x2.PNG", 2, 2, 1000);

    //charge flame
	LoadParticle(device,energyFlameParticles,"Data\\Particle\\Particle_Soft.png",1,1,1200);
	LoadParticle(device,energySmokeParticles,"Data\\Particle\\T_Smoke_D.png",1, 1,1000);

	//funnel
	LoadParticle(device,energyBurstParticles,"Data\\Particle\\HitEffect01_Yellow.png",1,1,2000);
	LoadParticle(device,energyGatherParticles,"Data\\Particle\\Particle_Soft.png",1,1,3000);
	LoadParticle(device,energyShootParticles,"Data\\Particle\\Thunder_Thin.png",1,1,1000);

	LoadParticle(device,groundSparkParticles,"Data\\Particle\\Burst_1.png",1,1,1000);

	LoadParticle(device, groundBurstParticles, "Data\\Particle\\T_Stones2x2.PNG", 2, 2, 600);

	LoadParticle(device, executionGlowParticles, "Data\\Particle\\Particle_Soft.png", 1, 1, 10);

	LoadParticle(device,deathBlackSmokeParticles,"Data/Particle/T_Smoke_D.png",1, 1, 600);	
	LoadParticle(device,deathWhiteSmokeParticles,"Data/Particle/T_Smoke_D.png",1, 1, 450);
	LoadParticle(device,deathDustParticles,"Data/Particle/ki2.png",2, 2, 800);
	LoadParticle(device,deathEmberGlowParticles,"Data/Particle/Particle_Soft.png",1, 1, 800);
	LoadParticle(device, deathEmberSparkParticles,"Data/Particle/Particle_Soft.png",1, 1, 1600);

    LoadParticle(device, phase2SmokeParticles, "Data/Particle/T_Smoke_D.png", 1, 1, 3000);
	Microsoft::WRL::ComPtr<ID3D11PixelShader> bodySmokeShader;
	GpuResourceUtils::LoadPixelShader(device, "Data/Shader/SmokePS.cso",
		bodySmokeShader.GetAddressOf());
	phase2SmokeParticles->UseWispySmokeShader(bodySmokeShader.Get());

    LoadParticle(device, phase2EmberParticles, "Data/Particle/Particle_Soft.png", 1, 1, 3000);
    LoadParticle(device, phase2DebrisParticles, "Data/Particle/ki2.png", 2, 2, 200);

	ClearAttackParticles();
	ClearPhase2Particles();

	InitEnergyFlameParams();
}

void ParticleRender::Update(float elapsedTime, const ProjectileCollisionTest& Collision)
{
	UpdateEnergyFlameTransition(elapsedTime);
	UpdateEnergyRelease(elapsedTime);
	UpdateWind(elapsedTime);
	DirectX::XMFLOAT3 scaledWind = {
	windSystem.windDirection.x * arenaDust.dustWindStrength,
	0.0f,
	windSystem.windDirection.z * arenaDust.dustWindStrength
	};
	dustParticles->SetWind(scaledWind);
	dustParticles->Smokeupdate(elapsedTime);

	UpdateDeathSmokeBurst(elapsedTime);

	const auto& p = deathSmokeParams;
	deathBlackSmokeParticles->SetSmokeDrag(p.blackDrag);
	deathWhiteSmokeParticles->SetSmokeDrag(p.whiteDrag);
	deathDustParticles->SetSmokeDrag(p.dustDrag);
	DirectX::XMFLOAT3 deathWind =
	{
		windSystem.windDirection.x * p.windStrength,
		0.0f,
		windSystem.windDirection.z * p.windStrength
	};
	deathBlackSmokeParticles->SetWind(deathWind);
	deathWhiteSmokeParticles->SetWind(deathWind);
	deathDustParticles->SetWind(deathWind);
	deathEmberGlowParticles->SetWind(deathWind);
	deathEmberSparkParticles->SetWind(deathWind);
	deathBlackSmokeParticles->Smokeupdate(elapsedTime);
	deathWhiteSmokeParticles->Smokeupdate(elapsedTime);
	deathDustParticles->Smokeupdate(elapsedTime);
	deathEmberGlowParticles->Smokeupdate(elapsedTime);
	deathEmberSparkParticles->Smokeupdate(elapsedTime);

	hitSmokeParticles->Smokeupdate(elapsedTime);
	hitDebrisParticles->Smokeupdate(elapsedTime);

	executionBurstFlashParticles->Smokeupdate(elapsedTime);
	executionBurstSparkParticles->Smokeupdate(elapsedTime);

	slamDebrisParticles->Smokeupdate(elapsedTime);
	slamRockParticles->Smokeupdate(elapsedTime);

	energyFlameParticles->Smokeupdate(elapsedTime);
	energySmokeParticles->Smokeupdate(elapsedTime);

	energyBurstParticles->Smokeupdate(elapsedTime);
	energyGatherParticles->Smokeupdate(elapsedTime);
	energyShootParticles->ProjectileUpdate(elapsedTime);

	groundSparkParticles->ProjectileUpdate(elapsedTime);
	groundBurstParticles->Smokeupdate(elapsedTime);

    const float phase2Dt = std::clamp(elapsedTime, 0.0f, 0.1f);
    const DirectX::XMFLOAT3 bodyWind = {
        windSystem.windDirection.x * 0.05f, 0, windSystem.windDirection.z * 0.05f };
    phase2SmokeParticles->SetWind(bodyWind);
    phase2SmokeParticles->SetSmokeDrag(0.6f);
    phase2SmokeParticles->Smokeupdate(phase2Dt);
    phase2EmberParticles->Smokeupdate(phase2Dt);
    phase2DebrisParticles->Smokeupdate(phase2Dt);
}

void ParticleRender::UpdateWind(float elapsedTime)
{
	windSystem.windChangeTime += elapsedTime;

	if (windSystem.windChangeTime >= windSystem.windChangeDuration)
	{
		windSystem.windChangeTime = 0.0f;

		// 水平面に新しい風向きをランダムに設定（Y はごく小さく）
		float angle = RandomRange(0.0f,DirectX::XM_2PI);
		float str = RandomRange(0.5f,1.5f);

		windSystem.targetWindDir.x = cosf(angle) * str;
		windSystem.targetWindDir.y = 0.0f;
		windSystem.targetWindDir.z = sinf(angle) * str;

		// ときどき強い風を吹かせる
		if (rand() % 5 == 0)
		{
			windSystem.targetWindDir.x *= 2.5f;
			windSystem.targetWindDir.z *= 2.5f;
			windSystem.windChangeDuration = 1.0f; // 強風は短時間だけ続く
		}
		else
		{
			windSystem.windChangeDuration = 2.5f + RandomRange(0.0f, 2.0f);
		}
	}

	// 風向きを滑らかに補間（lerp）し、急変を防ぐ
	float lerpSpeed = 0.8f * elapsedTime;
	windSystem.windDirection.x += (windSystem.targetWindDir.x - windSystem.windDirection.x) * lerpSpeed;
	windSystem.windDirection.y += (windSystem.targetWindDir.y - windSystem.windDirection.y) * lerpSpeed;
	windSystem.windDirection.z += (windSystem.targetWindDir.z - windSystem.windDirection.z) * lerpSpeed;
}

void ParticleRender::UpdateExecutionGlow(float elapsedTime,
	const DirectX::XMFLOAT3 & position, bool visible, GlowMode mode)
{
	if (!executionGlowParticles)
		return;
	
	const int index = static_cast<int>(mode);
	const int baseSlot = index * 2;
	float& time = executionGlowTime[index];

	if (!visible)
	{
		executionGlowParticles->ClearBillboards(baseSlot);
		executionGlowParticles->ClearBillboards(baseSlot + 1);
		time = 0.0f; 
		return;
	}

	constexpr float frequency = 1.5f;
	const float dt = (std::max)(elapsedTime, 0.0f);
	time = std::fmod(time + dt, 1.0f / frequency);
	const float pulse = 1.0f + 0.10f * std::sin(
	DirectX::XM_2PI * frequency * time);
	
	const auto updateSlots = [&](const auto& params)
	{
		executionGlowParticles->SetBillboard(baseSlot, position,
			{ params.OuterSize.x* pulse, params.OuterSize.y* pulse },
			{ params.OuterColor.x, params.OuterColor.y,
			params.OuterColor.z, params.OuterAlpha });
		executionGlowParticles->SetBillboard(baseSlot + 1, position,
			{ params.CoreSize.x* pulse, params.CoreSize.y* pulse },
			{ params.CoreColor.x, params.CoreColor.y,
			params.CoreColor.z, params.CoreAlpha });
	};
	
	if (mode == GlowMode::Stun)
		updateSlots(stunPointParams);
	else if (mode == GlowMode::LockOn)
		updateSlots(lockOnParams);
}

//stage
void ParticleRender::EmitArenaDust(const DirectX::XMFLOAT3& arenaCenter,float elapsedTime)
{
	arenaDust.dustEmitTimer += elapsedTime;
	if (arenaDust.dustEmitTimer < arenaDust.dustInterval) return;
	arenaDust.dustEmitTimer = 0.0f;

	// 格子状に噴出: 円形のステージを複数の区画に分け、順番に噴出させる
	const int gridCount = 16; 
	arenaDust.gridIndex = (arenaDust.gridIndex + 1) % gridCount;

	float sectorAngle = (float)arenaDust.gridIndex / gridCount * DirectX::XM_2PI;
	float sectorRadius = arenaDust.dustRadius * RandomRange(0.3f, 0.9f);

	// この区画の近くに小さなランダム位置を設定
	DirectX::XMFLOAT3 sectorCenter;
	sectorCenter.x = arenaCenter.x + cosf(sectorAngle) * sectorRadius;
	sectorCenter.y = arenaCenter.y;
	sectorCenter.z = arenaCenter.z + sinf(sectorAngle) * sectorRadius;

	for (int i = 0; i < arenaDust.dustEmitCount; i++)
	{
		DirectX::XMFLOAT3 p;
		// 区画の中心付近にランダムに広げる
		p.x = sectorCenter.x + RandomRange(-5.0f, 5.0f);
		p.y = sectorCenter.y + 0.05f;
		p.z = sectorCenter.z + RandomRange(-5.0f, 5.0f);

		// 初速は非常に小さくし、主に風で漂わせる
		float windBias = 0.8f;
		DirectX::XMFLOAT3 v;
		v.x = RandomRange(-0.1f, 0.1f) + windSystem.windDirection.x * windBias;
		v.y = 0.02f + RandomRange(0.0f, 0.05f); // ごくゆっくり上昇
		v.z = RandomRange(-0.1f, 0.1f) + windSystem.windDirection.z * windBias;

		DirectX::XMFLOAT3 f = { 0.0f, arenaDust.dustUpForce * 0.3f, 0.0f }; // 浮力はごく小さい

		float life = arenaDust.dustLife + RandomRange(0.0f, 3.0f);
		float sizeStart = arenaDust.dustSizeStart + RandomRange(0.0f, 2.0f);
		float sizeEnd = arenaDust.dustSizeEnd + RandomRange(0.0f, 10.0f);
		float alpha = arenaDust.dustAlpha + RandomRange(0.0f, 0.03f);
		if (alpha > arenaDust.dustAlphaMax) alpha = arenaDust.dustAlphaMax;
		float rotSpd = 0.02f + RandomRange(0.0f, 0.05f); // ごくゆっくり回転

		int texType = rand() % 4;
		dustParticles->setSmoke(texType, life, p, v, f,
			sizeStart, sizeEnd, alpha, rotSpd,
			arenaDust.dustColor);
	}
}

//Player & Enemy
void ParticleRender::EmitTreeHitImpact(const DirectX::XMFLOAT3& position,
	const DirectX::XMFLOAT3& impactDirection,
	const DirectX::XMFLOAT3& slashDirection,
	TreeHitImpactMode mode)
{
	if (!hitSmokeParticles || !groundBurstParticles) return;

	if (mode == TreeHitImpactMode::Burst)
	{
		const auto& p = treeBurstImpact;
		if (!p.enable) return;
		const int largeCount = std::clamp(p.largeCount, 0, 128);
		const int smallCount = std::clamp(p.smallCount, 0, 128);
		const int smokeCount = std::clamp(p.smokeCount, 0, 50);
		const float radius = (std::max)(p.spawnRadius, 0.0f);
		const float endScale = std::clamp(p.endSizeScale, 0.0f, 1.0f);
		const auto sample = [](float low, float high)
			{
				return RandomRange((std::min)(low, high), (std::max)(low, high));
			};

		for (int i = 0; i < largeCount + smallCount; ++i)
		{
			const bool large = i < largeCount;
			const DirectX::XMFLOAT3 direction = RandomUnitDirection();
			const float speed = (std::max)(0.0f, large ?
				sample(p.largeSpeedMin, p.largeSpeedMax) : sample(p.smallSpeedMin, p.smallSpeedMax));
			const DirectX::XMFLOAT3 spawnPosition =
			{
				position.x + direction.x * radius,
				position.y + direction.y * radius,
				position.z + direction.z * radius
			};
			const DirectX::XMFLOAT3 velocity =
			{
				direction.x * speed,
				direction.y * speed + p.upwardSpeed,
				direction.z * speed
			};
			const float size = (std::max)(0.001f, large ?
				sample(p.largeSizeMin, p.largeSizeMax) : sample(p.smallSizeMin, p.smallSizeMax));
			const float life = (std::max)(0.01f, sample(p.lifeMin, p.lifeMax));

			hitDebrisParticles->setSmoke(
				rand() % 4, life, spawnPosition, velocity,
				{ 0.0f, p.gravity, 0.0f },
				size, size * endScale, std::clamp(p.alpha, 0.0f, 1.0f),
				sample(p.rotationSpeedMin, p.rotationSpeedMax), p.debrisColor, true);
		}

		for (int i = 0; i < smokeCount; ++i)
		{
			const DirectX::XMFLOAT3 direction = RandomUnitDirection();
			const float speed = (std::max)(p.smokeSpeed, 0.0f);
			const DirectX::XMFLOAT3 velocity =
			{
				direction.x * speed,
				direction.y * speed + p.smokeUpwardSpeed,
				direction.z * speed
			};
			hitSmokeParticles->setSmoke(
				0, (std::max)(0.01f, sample(p.smokeLifeMin, p.smokeLifeMax)), position, velocity,
				{ 0.0f, 0.0f, 0.0f },
				(std::max)(0.001f, p.smokeStartSize),
				(std::max)(0.001f, sample(p.smokeEndSizeMin, p.smokeEndSizeMax)),
				std::clamp(p.smokeAlpha, 0.0f, 1.0f),
				sample(p.smokeRotationSpeedMin, p.smokeRotationSpeedMax), p.smokeColor);
		}
		return;
	}

	if (!treeHitImpact.enable) return;

	// Boss の表面から外側へ向かう方向
	DirectX::XMFLOAT3 outward = NormalizeSafe(impactDirection, { 0.0f, 0.0f, 1.0f });
	DirectX::XMFLOAT3 slashDir = NormalizeSafe(slashDirection, { 0.0f, -1.0f, 0.0f });
	DirectX::XMFLOAT3 side = NormalizeSafe(Cross(slashDir, outward), { 1.0f, 0.0f, 0.0f });

	// 煙: 命中位置の近くで短時間膨張
	for (int i = 0; i < treeHitImpact.smokeCount; ++i)
	{
		DirectX::XMFLOAT3 spawnPosition =
		{
			position.x + RandomRange(-0.07f, 0.07f),
			position.y + RandomRange(-0.07f, 0.07f),
			position.z + RandomRange(-0.07f, 0.07f)
		};

		DirectX::XMFLOAT3 velocity =
		{
			outward.x * treeHitImpact.smokeForwardSpeed +
				side.x * RandomRange(-0.20f, 0.20f),

			outward.y * treeHitImpact.smokeForwardSpeed +
				treeHitImpact.smokeUpSpeed +
				RandomRange(-0.05f, 0.20f),

			outward.z * treeHitImpact.smokeForwardSpeed +
				side.z * RandomRange(-0.20f, 0.20f)
		};

		const float life = treeHitImpact.smokeLife +
			RandomRange(-treeHitImpact.smokeLifeRandom, treeHitImpact.smokeLifeRandom);

		hitSmokeParticles->setSmoke(
			0,
			(std::max)(life, 0.01f),
			spawnPosition,
			velocity,
			{ 0.0f, 0.12f, 0.0f }, // わずかに上昇
			treeHitImpact.smokeStartSize * RandomRange(0.85f, 1.15f),
			treeHitImpact.smokeEndSize * RandomRange(0.85f, 1.15f),
			treeHitImpact.smokeAlpha * RandomRange(0.75f, 1.00f),
			RandomRange(0.15f, 0.80f),
			treeHitImpact.smokeColor);
	}

	// 木片: 中心で爆発させず、斬撃方向に沿って帯状に飛び散らせる
	for (int i = 0; i < treeHitImpact.debrisCount; ++i)
	{
		// 斬撃の経路に沿って後方へ伸ばす
		const float behindDistance = RandomRange(0.0f, 0.32f);
		// 斬撃面の両側へ広げる
		const float sideOffset = RandomRange(-0.10f, 0.10f);
		// Boss の表面から少し外側へずらす
		const float outwardOffset = RandomRange(0.00f, 0.04f);

		DirectX::XMFLOAT3 spawnPosition =
		{
			position.x
				- slashDir.x * behindDistance
				+ side.x * sideOffset
				+ outward.x * outwardOffset,

			position.y
				- slashDir.y * behindDistance
				+ side.y * sideOffset
				+ outward.y * outwardOffset,

			position.z
				- slashDir.z * behindDistance
				+ side.z * sideOffset
				+ outward.z * outwardOffset
		};

		const float slashSpeed = 1.0 * RandomRange(treeHitImpact.debrisForwardSpeedMin, treeHitImpact.debrisForwardSpeedMax);

		DirectX::XMFLOAT3 velocity =
		{
			// 主方向: 斬撃方向に沿う
			slashDir.x * slashSpeed +

			// 一部を Boss の表面から外側へ向ける
			outward.x * RandomRange(0.15f, 0.55f) +

			// 両側へ扇状に広げる
			side.x * RandomRange(-0.45f, 0.45f),

			slashDir.y * slashSpeed +
			outward.y * RandomRange(0.15f, 0.55f) +
			side.y * RandomRange(-0.45f, 0.45f),

			slashDir.z * slashSpeed +
			outward.z * RandomRange(0.15f, 0.55f) +
			side.z * RandomRange(-0.45f, 0.45f)
		};

		const float life = treeHitImpact.debrisLife + RandomRange(-treeHitImpact.debrisLifeRandom,
			treeHitImpact.debrisLifeRandom);

		const int texType = rand() % 4;

		hitDebrisParticles->setSmoke(texType, (std::max)(life, 0.01f), spawnPosition, velocity,
			{ 0.0f, -3.0f, 0.0f },
			treeHitImpact.debrisStartSize * RandomRange(0.70f, 1.30f),
			treeHitImpact.debrisEndSize * RandomRange(0.70f, 1.30f),
			treeHitImpact.debrisAlpha,
			RandomRange(1.0f, 3.0f),
			treeHitImpact.debrisColor, true);
	}
}

void ParticleRender::EmitGroundBurst(const DirectX::XMFLOAT3& position, GroundBurstMode mode, float spatialScale)
{
	if (!hitSmokeParticles || !groundBurstParticles) return;

    const float scale = spatialScale > 0 ? spatialScale : 1.0f;
    auto p = (mode == GroundBurstMode::JumpAttack) ? jumpBurst : groundBurst;
    p.spawnRadius *= scale;
    p.largeSpeedMin *= scale; p.largeSpeedMax *= scale;
    p.smallSpeedMin *= scale; p.smallSpeedMax *= scale;
    p.largeSizeMin *= scale; p.largeSizeMax *= scale;
    p.smallSizeMin *= scale; p.smallSizeMax *= scale;
    p.smokeSpeed *= scale;
    p.smokeStartSize *= scale;
    p.smokeEndSizeMin *= scale; p.smokeEndSizeMax *= scale;
	if (!p.enable) return;

	const int largeCount = std::clamp(p.largeCount, 0, 128);
	const int smallCount = std::clamp(p.smallCount, 0, 128);
	const int smokeCount = std::clamp(p.smokeCount, 0, 50);
	const float radius = (std::max)(p.spawnRadius, 0.0f);
	const float endScale = std::clamp(p.endSizeScale, 0.0f, 1.0f);
	const auto sample = [](float low, float high)
		{
			return RandomRange((std::min)(low, high), (std::max)(low, high));
		};

	for (int i = 0; i < largeCount + smallCount; ++i)
	{
		const bool large = i < largeCount;
		const DirectX::XMFLOAT3 direction = RandomUnitDirection();
		const float speed = (std::max)(0.0f, large ?
			sample(p.largeSpeedMin, p.largeSpeedMax) : sample(p.smallSpeedMin, p.smallSpeedMax));
		const DirectX::XMFLOAT3 spawnPosition =
		{
			position.x + direction.x * radius,
			position.y + direction.y * radius,
			position.z + direction.z * radius
		};
		const DirectX::XMFLOAT3 velocity =
		{
			direction.x * speed,
			direction.y * speed + RandomRange(p.upwardSpeedMin,p.upwardSpeedMax),
			direction.z * speed
		};
		const float size = (std::max)(0.001f, large ?
			sample(p.largeSizeMin, p.largeSizeMax) : sample(p.smallSizeMin, p.smallSizeMax));
		const float life = (std::max)(0.01f, sample(p.lifeMin, p.lifeMax));

		groundBurstParticles->setSmoke(
			rand() % 4, life, spawnPosition, velocity,
			{ 0.0f, p.gravity, 0.0f },
			size, size * endScale, std::clamp(p.alpha, 0.0f, 1.0f),
			sample(p.rotationSpeedMin, p.rotationSpeedMax), p.debrisColor, true);
	}

	for (int i = 0; i < smokeCount; ++i)
	{
		const DirectX::XMFLOAT3 direction = RandomUnitDirection();
		const float speed = (std::max)(p.smokeSpeed, 0.0f);
		const DirectX::XMFLOAT3 velocity =
		{
			direction.x * speed,
			direction.y * speed + p.smokeUpwardSpeed,
			direction.z * speed
		};
		hitSmokeParticles->setSmoke(
			0, (std::max)(0.01f, sample(p.smokeLifeMin, p.smokeLifeMax)), position, velocity,
			{ 0.0f, 0.0f, 0.0f },
			(std::max)(0.001f, p.smokeStartSize),
			(std::max)(0.001f, sample(p.smokeEndSizeMin, p.smokeEndSizeMax)),
			std::clamp(p.smokeAlpha, 0.0f, 1.0f),
			sample(p.smokeRotationSpeedMin, p.smokeRotationSpeedMax), p.smokeColor);
	}
}

 void ParticleRender::EmitExecutionBurst(const DirectX::XMFLOAT3 & position,
	const DirectX::XMFLOAT3 & outwardDirection)
{
	if (!executionBurstFlashParticles || !executionBurstSparkParticles || !executionBurstParams.enable)
		return;
	
	const auto& p = executionBurstParams;
	const auto outward = NormalizeSafe(outwardDirection, { 0, 0, 1 });
	const DirectX::XMFLOAT3 helper = std::fabs(outward.y) < 0.9f
		? DirectX::XMFLOAT3{ 0, 1, 0 } : DirectX::XMFLOAT3{ 1, 0, 0 };
	const auto tangent = NormalizeSafe(Cross(helper, outward), { 1, 0, 0 });
	const auto up = NormalizeSafe(Cross(outward, tangent), { 0, 1, 0 });
	const float offset = (std::max)(p.surfaceOffset, 0.0f);
	const DirectX::XMFLOAT3 center = {
	position.x + outward.x * offset,
	position.y + outward.y * offset,
	position.z + outward.z * offset };
	
	const auto emitFlash = [&](float life, float startSize, float endSize,
		const DirectX::XMFLOAT3 & color, float alpha)
	{
		executionBurstFlashParticles->setFlame(0, (std::max)(life, 0.01f),
			center, {}, {}, { startSize, startSize }, { endSize, endSize },
			alpha, 0.0f, 0.0f, color, false, false, 0.0f);
	};
	emitFlash(p.flashLife, 0.18f, (std::max)(p.flashEndSize, 0.18f),
		{ 6.0f, 4.0f, 1.5f }, 1.0f);
	emitFlash(p.haloLife, 0.30f, (std::max)(p.haloEndSize, 0.30f),
	{ 2.4f, 1.2f, 0.12f }, 0.65f);
	
	const auto emitStreak = [&](const DirectX::XMFLOAT3& velocity, float life, float width, 
		float length, float gravity, const DirectX::XMFLOAT3 & color, float alpha)
	{
		const DirectX::XMFLOAT3 spawn = 
		{
			center.x + RandomRange(-0.025f, 0.025f),
			center.y + RandomRange(-0.025f, 0.025f),
			center.z + RandomRange(-0.025f, 0.025f) 
		};
		executionBurstSparkParticles->setFlame(0, (std::max)(life, 0.01f),
			spawn, velocity, { 0.0f, gravity, 0.0f },
			{ width, length }, { 0.001f, 0.02f },
			alpha, 0.0f, 0.0f, color, true, false, 0.0f, true);
	};
	const auto sample = [](float a, float b)
	{
		return RandomRange((std::min)(a, b), (std::max)(a, b));
	};
	
	//spark
	for (int i = 0; i < std::clamp(p.sparkCount, 0, 256);++i)
	{
		const float angle = RandomRange(0.0f, DirectX::XM_2PI);
		const float front = RandomRange(0.15f, 0.65f);
		const auto direction = NormalizeSafe({
		tangent.x * std::cos(angle)+ up.x * std::sin(angle) + outward.x * front,
		tangent.y * std::cos(angle)+ up.y * std::sin(angle) + outward.y * front,
		tangent.z * std::cos(angle)+ up.z * std::sin(angle) + outward.z * front }, outward);
		const float speed = (std::max)(0.0f, sample(p.sparkSpeedMin, p.sparkSpeedMax));
		emitStreak({ direction.x * speed, direction.y * speed, direction.z * speed },
			sample(p.sparkLifeMin, p.sparkLifeMax),
			RandomRange(0.006f, 0.018f), RandomRange(0.18f, 0.55f), -3.0f,
			{ p.SparkColor},p.SparkAlpha);
	}
	
	//ember
	for (int i = 0; i < std::clamp(p.emberCount, 0, 128); ++i)
	{
		emitStreak({ outward.x * 0.35f + RandomRange(-0.55f, 0.55f),
		(std::max)(0.0f, sample(p.emberSpeedMin, p.emberSpeedMax)),
		outward.z * 0.35f + RandomRange(-0.55f, 0.55f) },
			sample(p.emberLifeMin, p.emberLifeMax),
			RandomRange(0.006f, 0.012f), RandomRange(0.04f, 0.12f), -4.0f,
			{ p.emberColor }, p.emberAlpha);
	}
	
}

//Enemy
void ParticleRender::EmitGroundSlamImpact(const DirectX::XMFLOAT3& position, float spatialScale)
{
    const float scale = spatialScale > 0 ? spatialScale : 1.0f;
    auto scaledDust = groundSlamParams;
    auto scaledDebris = debrisParams;
    auto scaledRocks = rockParams;
    scaledDust.dustStartSize *= scale; scaledDust.dustEndSize *= scale;
    scaledDebris.rockSpeedMin *= scale; scaledDebris.rockSpeedMax *= scale;
    scaledRocks.rockSpeedMin *= scale; scaledRocks.rockSpeedMax *= scale;
    scaledDebris.rockSize *= scale; scaledRocks.rockSize *= scale;
	if (!scaledDust.enable) return;

	// 地面の岩を四方へ飛ばす（Rock Chunks）
	{
			auto EmitRocks = [&](particle_system* particles, int textureCount,const GroundSlamRock& params)
				{
					if (!particles)
						return;

					for (int i = 0; i < params.rockCount; ++i)
					{
						// XZ 平面上で半球状にランダムに広がる（Hemisphere）
						float angle = RandomRange(0.0f, DirectX::XM_2PI);

						float speed = RandomRange(
							params.rockSpeedMin,
							params.rockSpeedMax); 

						float upSpeed = RandomRange(3.0f, 8.0f); // 勢いよく上方へ飛ばす

						DirectX::XMFLOAT3 velocity =
						{
							cosf(angle) * speed,
							upSpeed,
							sinf(angle) * speed
						};

						// 地面を叩いた位置の周囲で少しランダムにずらす
						DirectX::XMFLOAT3 spawnPos =
						{
							position.x + RandomRange(-0.2f, 0.2) * scale,
							position.y,
							position.z + RandomRange(-0.2f, 0.2f) * scale
						};

						int texType = rand() % textureCount;

						float life = params.rockLife *RandomRange(0.8f, 1.2f);

						float rockSize = params.rockSize * RandomRange(0.6f, 1.4f);

						particles->setSmoke(
							texType,
							life,
							spawnPos,
							velocity,
							{ 0.0f, params.gravity, 0.0f },
							rockSize,
							rockSize * 0.8f, // 飛び出す岩のサイズはあまり変えない
							1.0f,
							RandomRange(2.0f, 6.0f),
							params.rockColor,
							true);
					}
				};
			
			EmitRocks(slamDebrisParticles.get(),9,scaledDebris);
			EmitRocks(slamRockParticles.get(), 4, scaledRocks);
		}

	// 衝撃による煙が広がる（Dust Cloud Burst）
	if (hitSmokeParticles)
	{
		for (int i = 0; i < scaledDust.dustCount; ++i)
		{
			float angle = RandomRange(0.0f, 6.28318f);
			float speed = RandomRange(1.0f, 3.5f) * scale;

			// 煙を主に地面に沿って四方へ押し広げる
			DirectX::XMFLOAT3 velocity = {
				cosf(angle) * speed,
				RandomRange(0.2f, 1.0f), // 上向きの力を弱く加える
				sinf(angle) * speed
			};

			DirectX::XMFLOAT3 spawnPos = {
				position.x + RandomRange(-0.3f, 0.3f) * scale,
				position.y + 0.05f,
				position.z + RandomRange(-0.3f, 0.3f) * scale
			};

			float life = scaledDust.dustLife * RandomRange(0.8f, 1.3f);

			// 既存の hitSmokeParticles を使い、小さいサイズから急速に大きくする
			hitSmokeParticles->setSmoke(
				0,
				life,
				spawnPos,
				velocity,
				{ 0.0f, 0.2f, 0.0f }, // 煙をわずかに上昇させる
				scaledDust.dustStartSize * RandomRange(0.8f, 1.2f),
				scaledDust.dustEndSize * RandomRange(0.8f, 1.2f),
				scaledDust.dustAlpha, // 初期 Alpha
				RandomRange(0.2f, 0.6f),
				scaledDust.dustColor,
				true
			);
		}
	}
}

// Energy charge flame
void ParticleRender::InitEnergyFlameParams()
{
	flameParamDefault = energyFlameParams;
	flameParamStart = flameParamDefault;
	flameParamEnd = flameParamDefault;

	//start
	flameParamStart.emitCount = 1;
	flameParamStart.sphereRadiusMax = 0.0f;
	flameParamStart.outwardSpeedMax = 0.1f;
	flameParamStart.sizeStartMin = { 0.0f, 0.0f };
	flameParamStart.sizeStartMax = { 0.0f, 0.0f };
	flameParamStart.sizeEndMin = { 0.0f, 0.0f };
	flameParamStart.sizeEndMax = { 0.0f, 0.0f };
	flameParamStart.alphaMin = 0.10f;
	flameParamStart.alphaMax = 0.10f;
	flameParamStart.colorMax = { 0.938f, 0.923f, 0.417f };
	flameParamStart.colorMin = { 0.876f, 0.836f, 0.372f };
	flameParamStart.colorMax = { 0.888f, 0.875f, 0.442f };

	// Finish
	flameParamEnd.emitCount = 97;
	flameParamEnd.sphereRadiusMax = 0.4f;
	flameParamEnd.outwardSpeedMax = 4.3f;
	flameParamEnd.sizeStartMin = { 0.60f, 0.40f };
	flameParamEnd.sizeStartMax = { 0.0f, 0.0f };
	flameParamEnd.sizeEndMin = { 0.0f, 0.0f };
	flameParamEnd.sizeEndMax = { 0.0f, 0.0f };
	flameParamEnd.alphaMin = 0.00f;
	flameParamEnd.alphaMax = 0.10f;
	flameParamEnd.colorMin = { 0.876f, 0.836f, 0.372f };
	flameParamEnd.colorMax = { 0.888f, 0.875f, 0.442f };

	// 初期値
	energyFlameParams = flameParamDefault;
}

void ParticleRender::StartEnergyFlameTransition(float duration)
{
	energyFlameTransition.active = true;
	energyFlameTransition.timer = 0.0f;
	energyFlameTransition.duration =(std::max)(duration, 0.001f);
	energyFlameParams = flameParamStart;
}

void ParticleRender::UpdateEnergyFlameTransition(float elapsedTime)

{
	if (energyFlameTransition.restorePending)
	{
		energyFlameParams = flameParamDefault;
		energyFlameTransition.restorePending = false;
		return;
	}

	if (!energyFlameTransition.active)
		return;

	energyFlameTransition.timer += elapsedTime;

	float t = energyFlameTransition.timer / energyFlameTransition.duration;
	t = std::clamp(t, 0.0f, 1.0f);
	// 通常の平滑化
	float smoothT = t * t * (3.0f - 2.0f * t);
	// チャージ: 後半に急速に強める
	float chargeT = powf(t, 2.5f);
	// パーティクル密度は最後に急増
	float densityT = powf(t, 3.0f);

	const auto& a = flameParamStart;
	const auto& b = flameParamEnd;

// Radius
	energyFlameParams.sphereRadiusMin = LerpFloat(a.sphereRadiusMin, b.sphereRadiusMin, smoothT);
	energyFlameParams.sphereRadiusMax = LerpFloat(a.sphereRadiusMax, b.sphereRadiusMax, smoothT);

	// Movement
	energyFlameParams.outwardSpeedMin = LerpFloat(a.outwardSpeedMin, b.outwardSpeedMin, chargeT);
	energyFlameParams.outwardSpeedMax = LerpFloat(a.outwardSpeedMax, b.outwardSpeedMax, chargeT);

	energyFlameParams.radialAccelMin = LerpFloat(a.radialAccelMin, b.radialAccelMin, chargeT);
	energyFlameParams.radialAccelMax = LerpFloat(a.radialAccelMax, b.radialAccelMax, chargeT);

	energyFlameParams.tangentSpeedMin = LerpFloat(a.tangentSpeedMin, b.tangentSpeedMin, smoothT);
	energyFlameParams.tangentSpeedMax = LerpFloat(a.tangentSpeedMax, b.tangentSpeedMax, smoothT);

	energyFlameParams.tangentAccelMin = LerpFloat(a.tangentAccelMin, b.tangentAccelMin, smoothT);
	energyFlameParams.tangentAccelMax = LerpFloat(a.tangentAccelMax, b.tangentAccelMax, smoothT);

	// Life
	energyFlameParams.lifeMin = LerpFloat(a.lifeMin, b.lifeMin, smoothT);
	energyFlameParams.lifeMax = LerpFloat(a.lifeMax, b.lifeMax, smoothT);

	// Size
	energyFlameParams.sizeStartMin = LerpFloat(a.sizeStartMin, b.sizeStartMin, chargeT);
	energyFlameParams.sizeStartMax = LerpFloat(a.sizeStartMax, b.sizeStartMax, chargeT);
	energyFlameParams.sizeEndMin = LerpFloat(a.sizeEndMin, b.sizeEndMin, chargeT);
	energyFlameParams.sizeEndMax = LerpFloat(a.sizeEndMax, b.sizeEndMax, chargeT);
	// Alpha
	energyFlameParams.alphaMin = LerpFloat(a.alphaMin, b.alphaMin, chargeT);
	energyFlameParams.alphaMax = LerpFloat(a.alphaMax, b.alphaMax, chargeT);
	// Color
	energyFlameParams.colorMin = LerpFloat(a.colorMin, b.colorMin, smoothT);
	energyFlameParams.colorMax = LerpFloat(a.colorMax, b.colorMax, smoothT);
	// Count（最後の区間で急増）
	energyFlameParams.emitCount =
		static_cast<int>(std::round(LerpFloat(static_cast<float>(a.emitCount),
			static_cast<float>(b.emitCount),
			densityT)));
	// Finish
	if (t >= 1.0f)
	{
		energyFlameParams = flameParamEnd;
		energyFlameTransition.active = false;
		energyFlameTransition.restorePending = true;
	}
}

void ParticleRender::EmitEnergyFlame(const DirectX::XMFLOAT3& position)
{
	if (!energyFlameParticles || !energyFlameParams.enable) return;
	
	const DirectX::XMFLOAT4X4 view = Camera::Instance().GetView();
	const DirectX::XMMATRIX V = DirectX::XMLoadFloat4x4(&view);

	for (int i = 0; i < energyFlameParams.emitCount; ++i)
	{
		// 1. Uniform Sphere Direction
		DirectX::XMFLOAT3 radialDir = RandomUnitDirection();

		// 2. Tangent Basis
		DirectX::XMFLOAT3 tangentDir = RandomTangentDirection(radialDir);

		// 3. Spawn
		const float sphereRadius = RandomRange(energyFlameParams.sphereRadiusMin, energyFlameParams.sphereRadiusMax);

		DirectX::XMFLOAT3 spawnPosition = {
			position.x + radialDir.x * sphereRadius,
			position.y + radialDir.y * sphereRadius,
			position.z + radialDir.z * sphereRadius
		};

		// 4. Velocity
		const float outwardSpeed = RandomRange(energyFlameParams.outwardSpeedMin, energyFlameParams.outwardSpeedMax);
		float tangentSpeed = RandomRange(energyFlameParams.tangentSpeedMin, energyFlameParams.tangentSpeedMax);
		if ((rand() & 1) == 0) tangentSpeed = -tangentSpeed;

		DirectX::XMFLOAT3 velocity = {
			radialDir.x * outwardSpeed + tangentDir.x * tangentSpeed,
			radialDir.y * outwardSpeed + tangentDir.y * tangentSpeed,
			radialDir.z * outwardSpeed + tangentDir.z * tangentSpeed
		};

		// 5. Acceleration
		const float radialAccel = RandomRange(energyFlameParams.radialAccelMin, energyFlameParams.radialAccelMax);
		float tangentAccel = RandomRange(energyFlameParams.tangentAccelMin, energyFlameParams.tangentAccelMax);
		if ((rand() & 1) == 0) tangentAccel = -tangentAccel;

		DirectX::XMFLOAT3 force = {
			radialDir.x * radialAccel + tangentDir.x * tangentAccel,
			radialDir.y * radialAccel + tangentDir.y * tangentAccel,
			radialDir.z * radialAccel + tangentDir.z * tangentAccel
		};

		// 6. Life
		const float life = RandomRange(energyFlameParams.lifeMin, energyFlameParams.lifeMax);

		// 7. Size
		DirectX::XMFLOAT2 sizeStart = 
			RandomRange(energyFlameParams.sizeStartMin,energyFlameParams.sizeStartMax);

		DirectX::XMFLOAT2 sizeEnd =
			RandomRange(energyFlameParams.sizeEndMin,energyFlameParams.sizeEndMax);

		// 8. Alpha
		const float alpha = RandomRange(energyFlameParams.alphaMin, energyFlameParams.alphaMax);

		// 9. HDR Color
		DirectX::XMFLOAT3 color = RandomRange(energyFlameParams.colorMin, energyFlameParams.colorMax);

		// 10. Rotation
		const DirectX::XMVECTOR radialWorld = DirectX::XMVectorSet(radialDir.x, radialDir.y, radialDir.z, 0.0f);
		const DirectX::XMVECTOR radialView = DirectX::XMVector3TransformNormal(radialWorld, V);

		DirectX::XMFLOAT3 projectedDir;
		DirectX::XMStoreFloat3(&projectedDir, radialView);

		float rotation = atan2f(projectedDir.x, projectedDir.y);
		rotation += RandomRange(-energyFlameParams.rotationJitter, energyFlameParams.rotationJitter);

		const float rotationSpeed = RandomRange(energyFlameParams.rotationSpeedMin, energyFlameParams.rotationSpeedMax);

		// Spawn
		energyFlameParticles->setFlame(
			0,
			life,
			spawnPosition,
			velocity,
			force,
			sizeStart,
			sizeEnd,
			alpha,
			rotation,
			rotationSpeed,
			color,
			true,
			true,
			RandomRange(8.0f, 13.0f));

	}
}

void ParticleRender::EmitEnergySmoke(const DirectX::XMFLOAT3& position)
{
	if (!energySmokeParticles || !energySmokeParams.enable) return;

	for (int i = 0; i < energySmokeParams.emitCount; ++i)
	{
		// 1. Sphere Direction
		DirectX::XMFLOAT3 radialDir = RandomUnitDirection();

		// 2. Tangent
		DirectX::XMFLOAT3 tangentDir = RandomTangentDirection(radialDir);

		// 3. Spawn Radius
		const float radius = RandomRange(energySmokeParams.spawnRadiusMin, energySmokeParams.spawnRadiusMax);

		DirectX::XMFLOAT3 spawnPosition = {
			position.x + radialDir.x * radius,
			position.y + radialDir.y * radius,
			position.z + radialDir.z * radius
		};

		// 4. Velocity
		const float outwardSpeed = RandomRange(energySmokeParams.outwardSpeedMin, energySmokeParams.outwardSpeedMax);
		const float tangentSpeed = RandomRange(energySmokeParams.tangentSpeedMin, energySmokeParams.tangentSpeedMax) * 0.20f;

		DirectX::XMFLOAT3 velocity = {
			radialDir.x * outwardSpeed + tangentDir.x * tangentSpeed,
			radialDir.y * outwardSpeed + tangentDir.y * tangentSpeed,
			radialDir.z * outwardSpeed + tangentDir.z * tangentSpeed
		};

		// 5. Force
		const float radialForce = RandomRange(0.02f, 0.10f);

		DirectX::XMFLOAT3 force = {
			radialDir.x * radialForce,
			radialDir.y * radialForce,
			radialDir.z * radialForce
		};

		// 6. Life
		const float life = RandomRange(energySmokeParams.lifeMin, energySmokeParams.lifeMax);

		// 7. Size
		const float sizeStart = RandomRange(energySmokeParams.sizeStartMin, energySmokeParams.sizeStartMax);
		const float sizeEnd = RandomRange(energySmokeParams.sizeEndMin, energySmokeParams.sizeEndMax);

		// 8. Alpha
		const float alpha = RandomRange(energySmokeParams.alphaMin, energySmokeParams.alphaMax);

		// 9. Color
		DirectX::XMFLOAT3 color = RandomRange(energySmokeParams.colorMin, energySmokeParams.colorMax);

		// 10. Spawn
		energySmokeParticles->setSmoke(
			0,
			life,
			spawnPosition,
			velocity,
			force,
			sizeStart,
			sizeEnd,
			alpha,
			RandomRange(0.05f, 0.30f),
			color,
			true);
	}
}

// Energy funnel
void ParticleRender::SpawnEnergyReleasePulse()
{
	EnergyReleasePulse pulse;
	pulse.position = RandomEnergyReleasePosition(energyRelease.center);
	energyRelease.pulses.push_back(pulse);
	++energyRelease.spawnedCount;
}

void ParticleRender::StartEnergyRelease(const DirectX::XMFLOAT3& center)
{
	energyRelease.active = true;
	energyRelease.center = center;
	energyRelease.scatterTimer = 0.0f;
	energyRelease.spawnedCount = 0;
	energyRelease.gatherSpawnTimer = 0.0f;
	energyRelease.pulses.clear();
	energyRelease.pulses.reserve(energyReleaseParams.repeatCount);

	EmitBurstScatter(center);

}

void ParticleRender::UpdateEnergyRelease(float elapsedTime)
{
	if (!energyRelease.active) return;
	if (energyReleaseParams.repeatCount <= 0)return;
	// 1. Scatter
	if (energyRelease.spawnedCount == 0)
	{
		energyRelease.scatterTimer += elapsedTime;
		if (energyRelease.scatterTimer < energyReleaseParams.scatterDelay) return;

		SpawnEnergyReleasePulse();
		energyRelease.gatherSpawnTimer = 0.0f;
	}

	// 2. Master Gather Interval
	if (energyRelease.spawnedCount < energyReleaseParams.repeatCount)
	{
		energyRelease.gatherSpawnTimer += elapsedTime;

		float gatherInterval =(std::max)(energyReleaseParams.gatherInterval,0.001f);

		while (energyRelease.gatherSpawnTimer >= gatherInterval &&
			energyRelease.spawnedCount < energyReleaseParams.repeatCount)
		{
			energyRelease.gatherSpawnTimer -= gatherInterval;
			SpawnEnergyReleasePulse();
		}
	}

	// 3. すべての Pulse を更新
	for (auto& pulse : energyRelease.pulses)
	{
		pulse.timer += elapsedTime;

		// Gather
		if (pulse.phase == EnergyPulsePhase::Gather)
		{
			float gatherDuration =(std::max)(energyReleaseParams.gatherDuration,0.001f);
			float gatherT = std::clamp(pulse.timer / gatherDuration, 0.0f, 1.0f);

			EmitGatherParticles(pulse.position, gatherT);
			EmitGatherCore(pulse.position, gatherT);

			// Gather 完了後 -> Shoot
			if (pulse.timer >= energyReleaseParams.gatherDuration)
			{
				pulse.shootTarget = energyRelease.latestTarget;
				pulse.shotId = m_nextEnergyShotId++;

				EnergyShootEvent event{};
				event.shotId = pulse.shotId;
				event.start =pulse.position;
				event.target =pulse.shootTarget;
				event.spawnTMin =energyBeamFlowParams.spawnTMin;
				event.spawnTMax =energyBeamFlowParams.spawnTMax;
				event.speedMin = energyBeamFlowParams.speedMin;
				event.speedMax = energyBeamFlowParams.speedMax;
				m_energyShootEvents.push_back(event);

				pulse.phase = EnergyPulsePhase::Shoot;
				pulse.timer = 0.0f;
				pulse.beamEmitTimer = 0.0f;
			}
		}
		else
		{
			pulse.beamEmitTimer += elapsedTime;

			float beamInterval = (std::max)(energyBeamFlowParams.emitInterval, 0.001f);
			while (pulse.beamEmitTimer >= beamInterval)
			{
				pulse.beamEmitTimer -= beamInterval;
				EmitEnergyBeamFlow(pulse.position, pulse.shootTarget, pulse.shotId);
			}
		}
	}

	// 4. Shoot が完了した Pulse を削除
	energyRelease.pulses.erase(
		std::remove_if(
			energyRelease.pulses.begin(),
			energyRelease.pulses.end(),
			[&](const EnergyReleasePulse& pulse)
			{
				return pulse.phase == EnergyPulsePhase::Shoot &&
					pulse.timer >= energyReleaseParams.shootDuration;
			}),
		energyRelease.pulses.end());

	// 5. すべて生成し、すべて Shoot した後
	if (energyRelease.spawnedCount >= energyReleaseParams.repeatCount &&
		energyRelease.pulses.empty())
	{
		energyRelease.active = false;
	}
}

void ParticleRender::EmitBurstScatter(const DirectX::XMFLOAT3& center)
{
	if (!energyBurstParticles) return;

	for (int i = 0; i < energyBurstParams.count; ++i)
	{
		// 1. Random direction
		const DirectX::XMFLOAT3 dir = RandomUnitDirection();

		// 2. Random position inside sphere
		const float random01 = RandomRange(0.0f, 1.0f);
		const float radius = cbrtf(random01) * energyBurstParams.spawnRadius;

		DirectX::XMFLOAT3 spawnPosition = {
			center.x + dir.x * radius,
			center.y + dir.y * radius,
			center.z + dir.z * radius
		};

		// 3. 漂う方向
		DirectX::XMFLOAT3 driftDir = {
			RandomRange(-1.0f, 1.0f),
			RandomRange(-0.3f, 0.6f),
			RandomRange(-1.0f, 1.0f)
		};

		driftDir = NormalizeSafe(driftDir,{ 0.0f, 1.0f, 0.0f });

		const float driftSpeed = RandomRange(energyBurstParams.driftSpeedMin, energyBurstParams.driftSpeedMax);

		DirectX::XMFLOAT3 velocity = {
			driftDir.x * driftSpeed,
			driftDir.y * driftSpeed + RandomRange(energyBurstParams.upwardSpeedMin, energyBurstParams.upwardSpeedMax),
			driftDir.z * driftSpeed
		};

		// 4. force はほとんどない
		DirectX::XMFLOAT3 force = { 0.0f, RandomRange(0.0f, 0.03f), 0.0f };

		// 5. Size
		const float sizeStart = RandomRange(energyBurstParams.sizeStartMin, energyBurstParams.sizeStartMax);
		const float sizeEnd = RandomRange(energyBurstParams.sizeEndMin, energyBurstParams.sizeEndMax);

		// 6. Color
		DirectX::XMFLOAT3 color = RandomRange(energyBurstParams.colorMin, energyBurstParams.colorMax);

		// Spawn
		energyBurstParticles->setSmoke(
			0,
			RandomRange(energyBurstParams.lifeMin, energyBurstParams.lifeMax),
			spawnPosition,
			velocity,
			force,
			sizeStart,
			sizeEnd,
			RandomRange(energyBurstParams.alphaMin, energyBurstParams.alphaMax),
			RandomRange(-0.5f, 0.5f),
			color,
			true);
	}
}

void ParticleRender::EmitGatherParticles(const DirectX::XMFLOAT3& center, float gatherT)
{
	if (!energyGatherParticles) return;
	if (!energyGatherParams.active) return;

	gatherT = std::clamp(gatherT, 0.0f, 1.0f);

	// 1. Emit Count
	int emitCount = static_cast<int>(std::round(LerpFloat(1.0f, static_cast<float>(energyGatherParams.emitCount), gatherT)));

	for (int i = 0; i < emitCount; ++i)
	{
		// 2. Random sphere direction
		const DirectX::XMFLOAT3 dir = RandomUnitDirection();

		// 3. Spawn Radius
		float radius = RandomRange(energyGatherParams.spawnRadiusMin, energyGatherParams.spawnRadiusMax);

		DirectX::XMFLOAT3 spawnPosition = {
			center.x + dir.x * radius,
			center.y + dir.y * radius,
			center.z + dir.z * radius
		};

		// 4. Towards center
		DirectX::XMFLOAT3 toCenter = { -dir.x,-dir.y,-dir.z };

		float distance = radius;

		// 5. Tangent
		DirectX::XMFLOAT3 helper = fabsf(toCenter.y) < 0.95f ? DirectX::XMFLOAT3{ 0,1,0 }
		: DirectX::XMFLOAT3{ 1,0,0 };

		DirectX::XMFLOAT3 tangent = NormalizeSafe(Cross(helper,toCenter));

		// 6. Speed
		float baseSpeed = RandomRange(energyGatherParams.speedMin, energyGatherParams.speedMax);
		float speed = baseSpeed * LerpFloat(0.70f, 1.25f, gatherT);

		float swirl = RandomRange(energyGatherParams.swirlMin, energyGatherParams.swirlMax);
		swirl *= LerpFloat(1.0f, 0.25f, gatherT);

		DirectX::XMFLOAT3 velocity = {
			toCenter.x * speed + tangent.x * swirl,
			toCenter.y * speed + tangent.y * swirl,
			toCenter.z * speed + tangent.z * swirl
		};

		// 7. Life
		float life = distance / (std::max)(speed, 0.001f);
		life *= RandomRange(0.92f, 1.03f);

		// 8. Size
		float sizeStart = RandomRange(energyGatherParams.sizeStartMin, energyGatherParams.sizeStartMax);
		float sizeEnd = RandomRange(energyGatherParams.sizeEndMin, energyGatherParams.sizeEndMax);

		sizeStart *= LerpFloat(0.8f, 1.2f, gatherT);
		sizeEnd *= LerpFloat(0.8f, 1.4f, gatherT);

		// 9. Alpha
		float alpha = RandomRange(energyGatherParams.alphaMin, energyGatherParams.alphaMax);
		alpha *= LerpFloat(0.6f, 1.0f, gatherT);

		// 10. Color
		DirectX::XMFLOAT3 color = RandomRange(energyGatherParams.colorMin,energyGatherParams.colorMax);

		// Spawn
		energyGatherParticles->setSmoke(
			0,
			life,
			spawnPosition,
			velocity,
			{ 0.0f, 0.0f, 0.0f },
			sizeStart,
			sizeEnd,
			alpha,
			RandomRange(-0.5f, 0.5f),
			color,
			false);
	}
}

void ParticleRender::EmitGatherCore(const DirectX::XMFLOAT3& center, float gatherT)
{
	if (!energyGatherParticles) return;
	if (!energyGatherParams.active) return;
	if (gatherT < energyGatherParams.coreStartTime) return;

	float coreT = (gatherT - energyGatherParams.coreStartTime) / (1.0f - energyGatherParams.coreStartTime);
	coreT = std::clamp(coreT, 0.0f, 0.999f);

	int emitCount = static_cast<int>(std::round(LerpFloat(1.0f, static_cast<float>(energyGatherParams.coreEmitCount), coreT)));

	for (int i = 0; i < emitCount; ++i)
	{
		const DirectX::XMFLOAT3 dir = RandomUnitDirection();

		float coreRadius = LerpFloat(energyGatherParams.coreRadiusStart, energyGatherParams.coreRadiusEnd, coreT);
		float radius = RandomRange(0.0f, coreRadius);

		DirectX::XMFLOAT3 spawnPosition = {
			center.x + dir.x * radius,
			center.y + dir.y * radius,
			center.z + dir.z * radius
		};

		float size = LerpFloat(energyGatherParams.coreSizeMin, energyGatherParams.coreSizeMax, coreT);
		size *= RandomRange(0.8f, 1.2f);

		float alpha = LerpFloat(energyGatherParams.coreAlphaMin, energyGatherParams.coreAlphaMax, coreT);

		DirectX::XMFLOAT3 color = RandomRange(energyGatherParams.colorMin, energyGatherParams.colorMax);

		energyGatherParticles->setSmoke(
			0,
			RandomRange(energyGatherParams.coreLifeMin, energyGatherParams.coreLifeMax),
			spawnPosition,
			{ RandomRange(-0.02f, 0.02f), RandomRange(-0.02f, 0.02f), RandomRange(-0.02f, 0.02f) },
			{ 0,0,0 },
			size,
			size,
			alpha,
			RandomRange(-0.2f, 0.2f),
			color,
			false);
	}
}

DirectX::XMFLOAT3 ParticleRender::RandomEnergyReleasePosition(const DirectX::XMFLOAT3& center)
{
	const DirectX::XMFLOAT3 dir = RandomUnitDirection(energyReleaseParams.spawnYMin,1.0f);

	float radius = cbrtf(RandomRange(0.0f,1.0f))* energyBurstParams.spawnRadius;

	return
	{
		center.x + dir.x * radius,
		center.y + dir.y * radius,
		center.z + dir.z * radius
	};
}

void ParticleRender::EmitEnergyBeamFlow(const DirectX::XMFLOAT3& start, const DirectX::XMFLOAT3& target, uint32_t shotId)
{
	if (!energyShootParticles) return;
	if (!energyBeamFlowParams.enable) return;

	// Beam direction
	DirectX::XMFLOAT3 beam = { target.x - start.x, target.y - start.y, target.z - start.z };
	float beamLength = sqrtf(beam.x * beam.x + beam.y * beam.y + beam.z * beam.z);
	if (beamLength <= 0.00001f) return;

	DirectX::XMFLOAT3 dir = { beam.x / beamLength, beam.y / beamLength, beam.z / beamLength };

	DirectX::XMFLOAT3 helper = fabsf(dir.y) < 0.95f ? DirectX::XMFLOAT3{ 0,1,0 } : DirectX::XMFLOAT3{ 1,0,0 };
	DirectX::XMFLOAT3 sideA = NormalizeSafe(Cross(helper, dir));
	DirectX::XMFLOAT3 sideB = Cross(dir, sideA);

	float spawnRange = fabsf(energyBeamFlowParams.spawnTMax - energyBeamFlowParams.spawnTMin);
	float spawnWorldLength = beamLength * spawnRange;
	int emitCount = std::clamp(static_cast<int>(std::ceil(spawnWorldLength * energyBeamFlowParams.particlesPerMeter)),energyBeamFlowParams.minEmitCount, energyBeamFlowParams.maxEmitCount);

    float frontFlightTime = beamLength * (1.0f - std::clamp(energyBeamFlowParams.spawnTMax, 0.0f, 1.0f))
        / (std::max)(energyBeamFlowParams.speedMax, 0.001f);
    float configuredGrowTime = RandomRange(energyBeamFlowParams.growDurationMin, energyBeamFlowParams.growDurationMax);
    float groupGrowTime = (std::max)(0.001f, (std::min)(configuredGrowTime, frontFlightTime * 0.5f));
    float groupLife = (std::max)(energyBeamFlowParams.lifeMax,
        beamLength * (1.0f - energyBeamFlowParams.spawnTMin)
            / (std::max)(energyBeamFlowParams.speedMin, 0.001f) + energyBeamFlowParams.endHoldTime);
    energyShootParticles->BeginProjectileGroup(shotId, groupGrowTime, groupLife);

	// Emit moving particles
	for (int i = 0; i < emitCount; ++i)
	{
		float normalizedIndex = emitCount > 1 ? static_cast<float>(i) / static_cast<float>(emitCount - 1) : 0.0f;

		float spawnT = LerpFloat(energyBeamFlowParams.spawnTMin, energyBeamFlowParams.spawnTMax, normalizedIndex);

		float step = spawnRange / (std::max)(emitCount - 1, 1);
		spawnT += RandomRange(-step * 0.35f, step * 0.35f);
		spawnT = std::clamp(spawnT, energyBeamFlowParams.spawnTMin, energyBeamFlowParams.spawnTMax);

		DirectX::XMFLOAT3 spawn = {
			start.x + beam.x * spawnT,
			start.y + beam.y * spawnT,
			start.z + beam.z * spawnT
		};

		float jitterRadius = RandomRange(energyBeamFlowParams.jitterRadiusMin, energyBeamFlowParams.jitterRadiusMax);
		float jitterAngle = RandomRange(0.0f, DirectX::XM_2PI);

		spawn.x += sideA.x * cosf(jitterAngle) * jitterRadius + sideB.x * sinf(jitterAngle) * jitterRadius;
		spawn.y += sideA.y * cosf(jitterAngle) * jitterRadius + sideB.y * sinf(jitterAngle) * jitterRadius;
		spawn.z += sideA.z * cosf(jitterAngle) * jitterRadius + sideB.z * sinf(jitterAngle) * jitterRadius;

		// 実際に Player の方へ飛ぶ
		float speed = RandomRange(energyBeamFlowParams.speedMin, energyBeamFlowParams.speedMax);
		DirectX::XMFLOAT3 velocity = { dir.x * speed, dir.y * speed, dir.z * speed };

		// Size
		DirectX::XMFLOAT2 sizeStart = RandomRange(energyBeamFlowParams.sizeStartMin, energyBeamFlowParams.sizeStartMax);
		DirectX::XMFLOAT2 sizeEnd = RandomRange(energyBeamFlowParams.sizeEndMin, energyBeamFlowParams.sizeEndMax);

		// Color
		DirectX::XMFLOAT3 color = RandomRange(energyBeamFlowParams.colorMin, energyBeamFlowParams.colorMax);

		float alpha = RandomRange(energyBeamFlowParams.alphaMin, energyBeamFlowParams.alphaMax);
		float growDuration = RandomRange(energyBeamFlowParams.growDurationMin, energyBeamFlowParams.growDurationMax);

		// Life
		const float visualLife = RandomRange(energyBeamFlowParams.lifeMin, energyBeamFlowParams.lifeMax);
		const float remainingDistance = beamLength * (1.0f - spawnT);
		const float travelLife = remainingDistance / (std::max)(speed, 0.001f) + energyBeamFlowParams.endHoldTime;
		const float life = (std::max)(visualLife, travelLife);

		energyShootParticles->setFlame(
			0,
			life,
			spawn,
			velocity,
			{ 0,0,0 },
			sizeStart,
			sizeEnd,
			alpha,
			0.0f,
			0.0f,
			color,
			false,
			false,
			0.0f,
			true,
			growDuration,
			shotId);
	}
}

std::vector<EnergyShootEvent>ParticleRender::ConsumeEnergyShootEvents()
{
	std::vector<EnergyShootEvent> result;

	result.swap(m_energyShootEvents);

	return result;
}

void ParticleRender::EmitGroundSpark(const DirectX::XMFLOAT3& position, const DirectX::XMFLOAT3& normal)
{
	if (!groundSparkParticles) return;

	DirectX::XMVECTOR N = DirectX::XMVector3Normalize(DirectX::XMLoadFloat3(&normal));
	DirectX::XMVECTOR helper = fabsf(normal.y) > 0.9f ? DirectX::XMVectorSet(1, 0, 0, 0) : DirectX::XMVectorSet(0, 1, 0, 0);
	DirectX::XMVECTOR tangent = DirectX::XMVector3Normalize(DirectX::XMVector3Cross(helper, N));
	DirectX::XMVECTOR bitangent = DirectX::XMVector3Normalize(DirectX::XMVector3Cross(N, tangent));

	// メインの火花
	for (int i = 0; i < groundSparkParams.sparkCount; ++i)
	{
		float x = RandomRange(-groundSparkParams.tangentSpread, groundSparkParams.tangentSpread);
		float z = RandomRange(-groundSparkParams.tangentSpread, groundSparkParams.tangentSpread);
		float up = RandomRange(groundSparkParams.normalBiasMin, groundSparkParams.normalBiasMax);

		DirectX::XMVECTOR dir = DirectX::XMVector3Normalize(
			DirectX::XMVectorAdd(
				DirectX::XMVectorAdd(
					DirectX::XMVectorScale(tangent, x),
					DirectX::XMVectorScale(bitangent, z)),
				DirectX::XMVectorScale(N, up)));

		DirectX::XMFLOAT3 d; DirectX::XMStoreFloat3(&d, dir);
		float speed = RandomRange(groundSparkParams.speedMin, groundSparkParams.speedMax);

		DirectX::XMFLOAT3 velocity = { d.x * speed, d.y * speed, d.z * speed };
		DirectX::XMFLOAT3 spawn = { position.x + d.x * 0.03f, position.y + 0.03f, position.z + d.z * 0.03f };

		DirectX::XMFLOAT2 sizeStart = RandomRange(groundSparkParams.sizeStartMin, groundSparkParams.sizeStartMax);
		DirectX::XMFLOAT2 sizeEnd = RandomRange(groundSparkParams.sizeEndMin, groundSparkParams.sizeEndMax);
		DirectX::XMFLOAT3 color = RandomRange(groundSparkParams.colorMin, groundSparkParams.colorMax);
		float alpha = RandomRange(groundSparkParams.alphaMin, groundSparkParams.alphaMax);
		float life = RandomRange(groundSparkParams.lifeMin, groundSparkParams.lifeMax);

		groundSparkParticles->setFlame(
			0, life, spawn, velocity,
			{ 0.0f, groundSparkParams.gravity, 0.0f },
			sizeStart, sizeEnd,
			alpha, 0.0f, 0.0f,
			color,
			false, false, 0.0f,
			true, 0.04f);
	}

	// 地面近くに広がる火花
	for (int i = 0; i < groundSparkParams.groundSparkCount; ++i)
	{
		float angle = RandomRange(0.0f, DirectX::XM_2PI);
		float x = cosf(angle), z = sinf(angle);

		DirectX::XMVECTOR flatDir = DirectX::XMVector3Normalize(
			DirectX::XMVectorAdd(
				DirectX::XMVectorAdd(
					DirectX::XMVectorScale(tangent, x),
					DirectX::XMVectorScale(bitangent, z)),
				DirectX::XMVectorScale(N, RandomRange(0.05f, 0.20f))));

		DirectX::XMFLOAT3 d; DirectX::XMStoreFloat3(&d, flatDir);
		float speed = RandomRange(groundSparkParams.groundSpeedMin, groundSparkParams.groundSpeedMax);
		DirectX::XMFLOAT3 velocity = { d.x * speed, d.y * speed, d.z * speed };

		groundSparkParticles->setFlame(
			0,
			RandomRange(groundSparkParams.groundLifeMin, groundSparkParams.groundLifeMax),
			{ position.x, position.y + 0.02f, position.z },
			velocity,
			{ 0.0f, -10.0f, 0.0f },
			{ 0.01f, 0.08f },
			{ 0.005f, 0.30f },
			1.0f,
			0.0f, 0.0f,
			{ 2.5f, 1.2f, 0.2f },
			false, false, 0.0f,
			true, 0.03f);
	}
}

void ParticleRender::StopEnergyShotEmission(uint32_t shotId)
{
	if (shotId == 0)
		return;

	energyRelease.pulses.erase(std::remove_if(
			energyRelease.pulses.begin(),energyRelease.pulses.end(),
			[shotId](const EnergyReleasePulse& pulse)
			{
				return pulse.phase == EnergyPulsePhase::Shoot &&
					pulse.shotId ==shotId;
			}),

		energyRelease.pulses.end());
}

void ParticleRender::SetEnergyShotFront(uint32_t shotId,
    const DirectX::XMFLOAT3& front, const DirectX::XMFLOAT3& direction)
{
    if (energyShootParticles)
        energyShootParticles->SetProjectileGroupFront(shotId, front, direction);
}

void ParticleRender::ImpactEnergyShot(uint32_t shotId,
	const DirectX::XMFLOAT3& hitPosition,const DirectX::XMFLOAT3& direction)
{
	if (shotId == 0)
		return;

	StopEnergyShotEmission(shotId);

	// truncate + freeze + fade
	if (energyShootParticles)
	{
		energyShootParticles ->BeginProjectileGroupImpact(shotId,hitPosition,direction,0.10f);
	}
}

void ParticleRender::StartDeathSmokeBurst(const DirectX::XMFLOAT3& center,float radius,
	float halfHeight)
{
	if (!deathBlackSmokeParticles || !deathWhiteSmokeParticles || !deathDustParticles)
		return;

	deathBurst = {};

	deathBurst.emitting = true;
	deathBurst.center = center;
	deathBurst.radius = (std::max)(radius, 0.1f);
	deathBurst.halfHeight = (std::max)(halfHeight, 0.1f);

	// 最初の爆発
	const auto& p = deathSmokeParams;
	EmitDeathSmoke(*deathBlackSmokeParticles, p.blackCount, false);
	EmitDeathSmoke(*deathWhiteSmokeParticles, p.whiteCount, true);
	EmitDeathDust(p.dustCount);
}

void ParticleRender::EmitDeathSmoke(particle_system& particles,int count,bool white)
{
	const auto& s = deathBurst;
	const auto& p = deathSmokeParams;

	const float scale = s.radius / 1.2f;

	for (int i = 0; i < count; ++i)
	{
		DirectX::XMFLOAT3 dir =
			RandomUnitDirection(-0.25f, 0.85f);

		DirectX::XMFLOAT3 spawn =
		{
			s.center.x + RandomRange(-0.5f, 0.5f) * s.radius,
			s.center.y + RandomRange(-0.7f, 0.7f) * s.halfHeight,
			s.center.z + RandomRange(-0.5f, 0.5f) * s.radius
		};

		// Speed
		float speed = white ? p.whiteSpeed : p.blackSpeed;

		speed *= RandomRange(0.8f, 1.2f);

		DirectX::XMFLOAT3 velocity =
		{
			dir.x * speed,
			dir.y * speed + p.upwardSpeed,
			dir.z * speed
		};

		DirectX::XMFLOAT3 force =
		{
			0.0f,
			p.buoyancy,
			0.0f
		};

		// Life
		float life = white? p.whiteLife: p.blackLife;

		life *= RandomRange(0.8f, 1.2f);

		// Size
		float startSize = white? p.whiteStartSize: p.blackStartSize;

		float endSize = white? p.whiteEndSize: p.blackEndSize;

		startSize *= scale * RandomRange(0.8f, 1.2f);
		endSize *= scale * RandomRange(0.8f, 1.2f);

		// Alpha
		float alpha = white ? p.whiteAlpha : p.blackAlpha;

		alpha = std::clamp(alpha * RandomRange(0.8f, 1.2f),0.0f,1.0f);

		// Color
		DirectX::XMFLOAT3 color = white ? p.whiteColor : p.blackColor;

		float brightness = RandomRange(0.85f, 1.15f);
		color.x = std::clamp(color.x * brightness, 0.0f, 1.0f);
		color.y = std::clamp(color.y * brightness, 0.0f, 1.0f);
		color.z = std::clamp(color.z * brightness, 0.0f, 1.0f);

		particles.setSmoke(
			0,
			(std::max)(life, 0.01f),
			spawn,
			velocity,
			force,
			(std::max)(startSize, 0.001f),
			(std::max)(endSize, 0.001f),
			alpha,
			RandomRange(0.15f, 0.65f),
			color,
			true
		);
	}
}

void ParticleRender::EmitDeathDust(int count)
{
	if (!deathDustParticles || !deathEmberGlowParticles || !deathEmberSparkParticles)
		return;

	const auto& p = deathBurst;
	const auto& d = deathSmokeParams;

	const float scale = p.radius / 1.2f;

	for (int i = 0; i < count; ++i)
	{
		// 飛び散る方向
		DirectX::XMFLOAT3 dir = RandomUnitDirection(-0.4f, 1.0f);

		// 発生位置
		DirectX::XMFLOAT3 spawn = {
			p.center.x + RandomRange(-0.5f, 0.5f) * p.radius,
			p.center.y + RandomRange(-0.8f, 0.8f) * p.halfHeight,
			p.center.z + RandomRange(-0.5f, 0.5f) * p.radius
		};

		float speed = d.dustSpeed * RandomRange(0.75f, 1.25f);

		DirectX::XMFLOAT3 velocity = {
			dir.x * speed,
			dir.y * speed + 1.0f,
			dir.z * speed
		};

		DirectX::XMFLOAT3 force = { 0.0f, -0.15f, 0.0f };

		float size = d.dustSize * scale * RandomRange(0.8f, 1.2f);
		float life = d.dustLife * RandomRange(0.75f, 1.25f);

		const bool burning = RandomRange(0.0f, 1.0f) < d.burningRatio;

		DirectX::XMFLOAT3 woodColor = burning ? DirectX::XMFLOAT3{ 0.95f, 0.60f, 0.35f } : d.dustColor;

		const int texType = rand() % 4;

		deathDustParticles->setFlame(
			texType,
			life,
			spawn,
			velocity,
			force,
			{ size, size },
			{ size * 1.25f, size * 1.25f },
			d.dustAlpha,
			RandomRange(0.0f, DirectX::XM_2PI),
			RandomRange(-3.0f, 3.0f),
			woodColor,
			true,
			false,
			0.0f,
			false,
			0.1f,
			0);

		if (!burning)
			continue;

		const float glowSize = size * d.emberGlowScale;

		deathEmberGlowParticles->setFlame(
			0,
			life,
			spawn,
			velocity,
			force,
			{ glowSize, glowSize },
			{ glowSize * 1.25f, glowSize * 1.25f },
			d.emberGlowAlpha * RandomRange(0.7f, 1.0f),
			0.0f,
			0.0f,
			d.emberGlowColor,
			true,
			false,
			0.0f,
			false,
			0.1f,
			0);

		int sparkCount = 1;

		if (RandomRange(0.0f, 1.0f) < d.emberSparkChance)
			sparkCount = 2;

		for (int j = 0; j < sparkCount; ++j)
		{
			DirectX::XMFLOAT3 sparkVelocity = {
				velocity.x + RandomRange(-d.emberSparkSpeed, d.emberSparkSpeed),
				velocity.y + RandomRange(0.0f, 2.0f),
				velocity.z + RandomRange(-d.emberSparkSpeed, d.emberSparkSpeed)
			};

			float sparkSize = d.emberSparkSize * RandomRange(0.5f, 1.2f);
			float sparkLife = d.emberSparkLife * RandomRange(0.6f, 1.4f);

			DirectX::XMFLOAT3 sparkColor = {
				RandomRange(1.5f, 3.0f),
				RandomRange(0.3f, 1.0f),
				RandomRange(0.02f, 0.15f)
			};

			deathEmberSparkParticles->setFlame(
				0,
				sparkLife,
				spawn,
				sparkVelocity,
				{ 0.0f, 0.15f, 0.0f },
				{ sparkSize, sparkSize },
				{ sparkSize * 1.1f, sparkSize * 1.1f },
				RandomRange(0.45f, 0.9f),
				0.0f,
				0.0f,
				sparkColor,
				true,
				false,
				0.0f,
				false,
				0.1f,
				0);
		}
	}
}

void ParticleRender::UpdateDeathSmokeBurst(float elapsedTime)
{
	if (!deathBurst.emitting)
		return;
	const auto& p = deathSmokeParams;
	const float dt = (std::max)(elapsedTime, 0.0f);
	const float duration = p.burstDuration;

	// 噴出中の時間だけを計算
	const float remaining =
		(std::max)(duration - deathBurst.elapsed, 0.0f);

	const float emitDt = (std::min)(dt, remaining);

	// 1 秒あたりの生成数
	deathBurst.blackAccumulator += emitDt * p.blackEmitRate;
	deathBurst.whiteAccumulator += emitDt * p.whiteEmitRate;

	const int blackCount = static_cast<int>(deathBurst.blackAccumulator);
	const int whiteCount = static_cast<int>(deathBurst.whiteAccumulator);

	deathBurst.blackAccumulator -= blackCount;
	deathBurst.whiteAccumulator -= whiteCount;

	if (blackCount > 0)
	{
		EmitDeathSmoke(*deathBlackSmokeParticles,blackCount,false);
	}

	if (whiteCount > 0)
	{
		EmitDeathSmoke(*deathWhiteSmokeParticles,whiteCount,true);
	}

	deathBurst.elapsed += dt;

	if (deathBurst.elapsed >= duration)
	{
		deathBurst.emitting = false;
	}
}

void ParticleRender::UpdatePhase2DamageParticles(float elapsedTime, bool active,
	const std::vector<Phase2ParticleEmitter>& sources)
{
	const auto& p = phase2ParticleParams;

	const bool emit = active && p.enabled && !sources.empty() &&
		phase2SmokeParticles && phase2EmberParticles && phase2DebrisParticles;

	const auto counts = phase2EmissionClock.Tick(elapsedTime, emit,
		{ p.smokePerSecond, p.embersPerSecond, p.debrisPerSecond });

	if (!emit) return;

	const auto source = [&]() -> const Phase2ParticleEmitter&
		{
			return sources[static_cast<size_t>(rand()) % sources.size()];
		};

	// Ember / Debris の元の速度
	const auto velocity = [](const DirectX::XMFLOAT3& normal, float speed, float up)
		{
			const DirectX::XMFLOAT3 tangent = RandomTangentDirection(normal);

			return DirectX::XMFLOAT3{
				normal.x * speed + tangent.x * speed * 0.25f,
				normal.y * speed + tangent.y * speed * 0.25f + up,
				normal.z * speed + tangent.z * speed * 0.25f
			};
		};

	// Smoke
	const size_t smokeSourceCount = (std::min)(size_t{ 8 }, sources.size());

	for (int i = 0; i < counts[0]; ++i)
	{
		const size_t slot = phase2SmokeSourceCursor++ % smokeSourceCount;
		const auto& s = sources[slot * sources.size() / smokeSourceCount];

		const float size = p.smokeSize * RandomRange(0.8f, 1.2f);

		// モデル表面の周囲へランダムに漂わせる
		const auto tangent = RandomTangentDirection(s.normal);

		const float outwardSpeed = p.smokeOutwardSpeed * RandomRange(0.7f, 1.3f);
		const float spreadSpeed = p.smokeSpreadSpeed * RandomRange(0.6f, 1.4f);
		const float riseSpeed = p.smokeRiseSpeed * RandomRange(0.7f, 1.3f);

		DirectX::XMFLOAT3 smokeVelocity =
		{
			s.normal.x * outwardSpeed + tangent.x * spreadSpeed,
			s.normal.y * outwardSpeed + tangent.y * spreadSpeed + riseSpeed,
			s.normal.z * outwardSpeed + tangent.z * spreadSpeed
		};

		phase2SmokeParticles->setFlame(
			0,
			RandomRange(1.3f, 1.9f),
			s.position,
			smokeVelocity,
			{ 0, p.smokeUpForce, 0 },
			{ size, size },
			{ size * p.smokeEndWidthScale, size * p.smokeEndHeightScale },
			p.smokeAlpha,
			RandomRange(-0.12f, 0.12f),
			RandomRange(-0.06f, 0.06f),
			p.smokeColor,
			true, false, 0
		);
	}

	// Ember
	for (int i = 0; i < counts[1]; ++i)
	{
		const auto& s = source();
		const float size = p.emberSize * RandomRange(0.65f, 1.3f);

		phase2EmberParticles->setFlame(
			0,
			RandomRange(0.7f, 1.4f),
			s.position,
			velocity(s.normal,
				RandomRange(0.08f, 0.25f),
				RandomRange(0.25f, 0.65f)),
			{ 0, 0.15f, 0 },
			{ size, size },
			{ size * 0.12f, size * 0.12f },
			0.75f,
			0, 0,
			p.emberColor,
			true, false, 0
		);
	}

	// Debris
	for (int i = 0; i < counts[2]; ++i)
	{
		const auto& s = source();
		const float size = p.debrisSize * RandomRange(0.65f, 1.3f);
		const float width = size * RandomRange(0.55f, 1.0f);

		phase2DebrisParticles->setFlame(
			rand() % 4,
			RandomRange(0.65f, 1.25f),
			s.position,
			velocity(s.normal,
				RandomRange(0.15f, 0.55f),
				RandomRange(0.15f, 0.35f)),
			{ 0, -2.5f, 0 },
			{ width, size },
			{ width * 0.65f, size * 0.65f },
			0.95f,
			RandomRange(0, DirectX::XM_2PI),
			RandomRange(-4.0f, 4.0f),
			p.debrisColor,
			true, false, 0
		);
	}
}

void ParticleRender::UpdateJumpDropWarningParticles(float elapsedTime,bool active,
	const DirectX::XMFLOAT3& center)
{
	auto& p = jumpDropWarningParams;

	if (!active || !p.enabled || !phase2EmberParticles)
	{
		p.carry = 0.0f;
		return;
	}

	p.carry += elapsedTime * p.emitPerSecond;

	const int count = static_cast<int>(std::floor(p.carry));
	p.carry -= count;

	// Outer Beam
	for (int i = 0; i < count; ++i)
	{
		const float angle =RandomRange(0.0f, DirectX::XM_2PI);

		const float radius = RandomRange((std::max)(
			0.0f,p.beamRadius - p.beamThickness),p.beamRadius);

		const float cosA = std::cos(angle);
		const float sinA = std::sin(angle);

		const float height =RandomRange(0.0f, p.beamHeight);

		DirectX::XMFLOAT3 spawnPos =
		{
			center.x + cosA * radius,
			center.y + height,
			center.z + sinA * radius
		};

		// 中心へ収束 + 接線方向に回転
		DirectX::XMFLOAT3 velocity =
		{
			-cosA * p.inwardSpeed
			- sinA * p.swirlSpeed
			+ RandomRange(-p.horizontalJitter,p.horizontalJitter),

			-RandomRange(p.fallSpeedMin,p.fallSpeedMax),

			-sinA * p.inwardSpeed
			+ cosA * p.swirlSpeed
			+ RandomRange(-p.horizontalJitter,p.horizontalJitter)
		};

		const float size =RandomRange(p.sizeMin, p.sizeMax);

		phase2EmberParticles->setFlame(
			0,
			RandomRange(p.lifetimeMin, p.lifetimeMax),
			spawnPos,
			velocity,
			{ 0.0f, 0.0f, 0.0f },
			{ size, size },
			{ size * 0.06f, size * 0.06f },
			p.alpha,
			RandomRange(0.0f, DirectX::XM_2PI),
			RandomRange(-1.0f, 1.0f),
			p.color,
			true,
			false,
			0
		);
	}

	// Inner Beam
	for (int i = 0; i < count / 2; ++i)
	{
		const float angle =RandomRange(0.0f, DirectX::XM_2PI);

		const float radius =RandomRange(0.0f, p.beamRadius * 0.35f);

		const float cosA = std::cos(angle);
		const float sinA = std::sin(angle);

		const float height =RandomRange(0.0f, p.beamHeight);

		DirectX::XMFLOAT3 spawnPos =
		{
			center.x + cosA * radius,
			center.y + height,
			center.z + sinA * radius
		};

		DirectX::XMFLOAT3 velocity =
		{
			-cosA * (p.inwardSpeed * 0.6f),
			-RandomRange(p.fallSpeedMin * 1.1f,p.fallSpeedMax * 1.2f),
			-sinA * (p.inwardSpeed * 0.6f)
		};

		const float size = RandomRange(p.sizeMin * 0.7f,p.sizeMax * 0.8f);

		phase2EmberParticles->setFlame(
			0,
			RandomRange(p.lifetimeMin, p.lifetimeMax),
			spawnPos,
			velocity,
			{ 0.0f, 0.0f, 0.0f },
			{ size, size },
			{ size * 0.04f, size * 0.04f },
			1.0f,
			0.0f,
			0.0f,
			{ 1.0f, 0.25f, 0.10f },
			true,
			false,
			0
		);
	}
}

void ParticleRender::Render(const RenderContext& rc, bool renderExecutionGlow)
{
	ID3D11DeviceContext* dc = rc.deviceContext;
	const float blend_factor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
	dc->OMSetDepthStencilState(rc.renderState->GetDepthStencilState(DepthState::TestOnly), 0);
	dc->RSSetState(rc.renderState->GetRasterizerState(RasterizerState::SolidCullNone));

	ID3D11SamplerState* samplers[] = {
		rc.renderState->GetSamplerState(SamplerState::PointWrap),
		rc.renderState->GetSamplerState(SamplerState::LinearWrap),
		rc.renderState->GetSamplerState(SamplerState::ANISOTROPIC),
	};
	dc->PSSetSamplers(0, 3, samplers);

	//Additive
	dc->OMSetBlendState(rc.renderState->GetBlendState(BlendState::Additive), blend_factor, 0xFFFFFFFF);
	energyFlameParticles->render(rc);
	energyBurstParticles->render(rc);
	energyGatherParticles->render(rc);
	energyShootParticles->render(rc);
	groundSparkParticles->render(rc);
	//deathDustParticles->render(rc);
	deathEmberGlowParticles->render(rc);
	deathEmberSparkParticles->render(rc);
    phase2EmberParticles->render(rc);
	executionBurstFlashParticles->render(rc);
	executionBurstSparkParticles->render(rc);
	if (renderExecutionGlow && executionGlowParticles)
	{
		dc->OMSetDepthStencilState(rc.renderState->GetDepthStencilState(DepthState::NoTestNoWrite),0);
		executionGlowParticles->render(rc);
		dc->OMSetDepthStencilState(rc.renderState->GetDepthStencilState(DepthState::TestOnly),0);
	}

	// スモークは半透明合成
	dc->OMSetBlendState(rc.renderState->GetBlendState(BlendState::Transparency), blend_factor, 0xFFFFFFFF);
	// 砂ぼこり（半透明、砂色）
	dustParticles->render(rc);  
	hitSmokeParticles->render(rc);
	hitDebrisParticles->render(rc);
	groundBurstParticles->render(rc);
	slamDebrisParticles->render(rc);
	slamRockParticles->render(rc);
	energySmokeParticles->render(rc);
	deathBlackSmokeParticles->render(rc);
	deathWhiteSmokeParticles->render(rc);
	deathDustParticles->render(rc);
    phase2SmokeParticles->render(rc);
    phase2DebrisParticles->render(rc);
}

void ParticleRender::DrawPlayerDebugGUI()
{
	if (ImGui::TreeNode("Dust"))
	{
		ImGui::SliderFloat("Alpha", &arenaDust.dustAlpha, 0.0f, 0.5f);
		ImGui::SliderFloat("AlphaMax", &arenaDust.dustAlphaMax, 0.0f, 0.5f);
		ImGui::SliderFloat("SizeStart", &arenaDust.dustSizeStart, 0.1f, 5.0f);
		ImGui::SliderFloat("SizeEnd", &arenaDust.dustSizeEnd, 0.1f, 20.0f);
		ImGui::SliderFloat("Life", &arenaDust.dustLife, 0.1f, 20.0f);
		ImGui::SliderFloat("Interval", &arenaDust.dustInterval, 0.01f, 0.2f);
		ImGui::SliderFloat("UpForce", &arenaDust.dustUpForce, 0.0f, 0.5f);
		ImGui::DragInt("EmitCount", &arenaDust.dustEmitCount, 1,1, 100);
		ImGui::DragFloat("DustRadius", &arenaDust.dustRadius, 0.1f, 0.1f, 100.0f);
		ImGui::ColorEdit3("DustColor", &arenaDust.dustColor.x,ImGuiColorEditFlags_Float);
		if (ImGui::TreeNode("Wind"))
		{
			ImGui::SliderFloat3("WindDir", &windSystem.windDirection.x, -3.0f, 3.0f);
			ImGui::SliderFloat("ChangeDur", &windSystem.windChangeDuration, 0.5f, 8.0f);
			ImGui::Text("Target: %.2f, %.2f, %.2f",
				windSystem.targetWindDir.x, windSystem.targetWindDir.y, windSystem.targetWindDir.z);
			ImGui::SliderFloat("WindStrength", &arenaDust.dustWindStrength, 0.0f, 30.0f);
			ImGui::TreePop();
		}
		ImGui::TreePop();
	}
	if (ImGui::TreeNode("Hit Effect"))
	{
		ImGui::Checkbox("Enable", &treeHitImpact.enable);

		if (ImGui::TreeNode("Smoke"))
		{
			ImGui::DragInt("Smoke Count",&treeHitImpact.smokeCount,1.0f, 0, 50);
			ImGui::DragFloat("Smoke Life",&treeHitImpact.smokeLife,0.01f, 0.01f, 5.0f);
			ImGui::DragFloat("Smoke Life Random",&treeHitImpact.smokeLifeRandom,0.01f, 0.0f, 3.0f);
			ImGui::DragFloat("Smoke Start Size",&treeHitImpact.smokeStartSize,0.01f, 0.01f, 5.0f);
			ImGui::DragFloat("Smoke End Size",&treeHitImpact.smokeEndSize,0.01f, 0.01f, 10.0f);
			ImGui::DragFloat("Smoke Alpha",&treeHitImpact.smokeAlpha,0.01f, 0.0f, 1.0f);
			ImGui::DragFloat("Smoke Up Speed",&treeHitImpact.smokeUpSpeed,0.01f, 0.0f, 10.0f);
			ImGui::DragFloat("Smoke Forward Speed",&treeHitImpact.smokeForwardSpeed,0.01f, 0.0f, 10.0f);
			ImGui::ColorEdit3("Smoke Color",&treeHitImpact.smokeColor.x, ImGuiColorEditFlags_Float);
			ImGui::TreePop();
		}

		if (ImGui::TreeNode("Debris"))
		{
			ImGui::DragInt("Debris Count",&treeHitImpact.debrisCount,1.0f, 0, 100);
			ImGui::DragFloat("Debris Life",&treeHitImpact.debrisLife,0.01f, 0.01f, 5.0f);
			ImGui::DragFloat("Debris Life Random",&treeHitImpact.debrisLifeRandom,0.01f, 0.0f, 3.0f);
			ImGui::DragFloat("Debris Start Size",&treeHitImpact.debrisStartSize,0.001f, 0.001f, 1.0f);
			ImGui::DragFloat("Debris End Size",&treeHitImpact.debrisEndSize,0.001f, 0.001f, 1.0f);
			ImGui::DragFloat("Debris Alpha",&treeHitImpact.debrisAlpha,0.01f, 0.0f, 1.0f);
			ImGui::DragFloatRange2("Debris Forward Speed",&treeHitImpact.debrisForwardSpeedMin, &treeHitImpact.debrisForwardSpeedMax, 0.01f, 0.0f, 20.0f);
			ImGui::ColorEdit3("Debris Color",&treeHitImpact.debrisColor.x, ImGuiColorEditFlags_Float);

			ImGui::TreePop();
		}
		
		ImGui::TreePop();
	}
}

void ParticleRender::DrawBossDebugGUI()
{
	if (ImGui::TreeNode("StunPoint"))
	{

		ImGui::DragFloat2("OuterSize", &stunPointParams.OuterSize.x, 0.01f, 0.0f, 15.0f, "%.2f");
		ImGui::ColorEdit3("OuterColor", &stunPointParams.OuterColor.x, ImGuiColorEditFlags_Float);
		ImGui::DragFloat("OuterAlpha", &stunPointParams.OuterAlpha, 0.01f, 0.0f, 1.0f, "%.2f");
		ImGui::DragFloat2("CoreSize", &stunPointParams.CoreSize.x, 0.01f, 0.0f, 15.0f, "%.2f");
		ImGui::ColorEdit3("CoreColor", &stunPointParams.CoreColor.x, ImGuiColorEditFlags_Float);
		ImGui::DragFloat("CoreAlpha", &stunPointParams.CoreAlpha, 0.01f, 0.0f, 1.0f, "%.2f");

		ImGui::TreePop();
	}
	if (ImGui::TreeNode("Execution Burst"))
	{
		if (ImGui::TreeNode("Spark"))
		{
			ImGui::Checkbox("Enable", &executionBurstParams.enable);

			ImGui::DragFloat("Surface Offset", &executionBurstParams.surfaceOffset, 0.01f);
			ImGui::DragFloat("Flash Life", &executionBurstParams.flashLife, 0.01f);
			ImGui::DragFloat("Flash End Size", &executionBurstParams.flashEndSize, 0.01f);
			ImGui::DragFloat("Halo Life", &executionBurstParams.haloLife, 0.01f);
			ImGui::DragFloat("Halo End Size", &executionBurstParams.haloEndSize, 0.01f);

			ImGui::Separator();
			ImGui::DragInt("Spark Count", &executionBurstParams.sparkCount, 1);
			ImGui::DragFloat("Spark Speed Min", &executionBurstParams.sparkSpeedMin, 0.01f);
			ImGui::DragFloat("Spark Speed Max", &executionBurstParams.sparkSpeedMax, 0.01f);
			ImGui::DragFloat("Spark Life Min", &executionBurstParams.sparkLifeMin, 0.01f);
			ImGui::DragFloat("Spark Life Max", &executionBurstParams.sparkLifeMax, 0.01f);
			ImGui::ColorEdit3("Spark Color", &executionBurstParams.SparkColor.x, ImGuiColorEditFlags_Float);
			ImGui::DragFloat("Spark Alpha", &executionBurstParams.SparkAlpha, 0.01f, 0.0f, 1.0f, "%.2f");

			ImGui::Separator();
			ImGui::DragInt("Ember Count", &executionBurstParams.emberCount, 1);
			ImGui::DragFloat("Ember Speed Min", &executionBurstParams.emberSpeedMin, 0.01f);
			ImGui::DragFloat("Ember Speed Max", &executionBurstParams.emberSpeedMax, 0.01f);
			ImGui::DragFloat("Ember Life Min", &executionBurstParams.emberLifeMin, 0.01f);
			ImGui::DragFloat("Ember Life Max", &executionBurstParams.emberLifeMax, 0.01f);
			ImGui::ColorEdit3("Ember Color", &executionBurstParams.emberColor.x, ImGuiColorEditFlags_Float);
			ImGui::DragFloat("Ember Alpha", &executionBurstParams.emberAlpha, 0.01f, 0.0f, 1.0f, "%.2f");

			ImGui::TreePop();
		}
		if (ImGui::TreeNode("Tree Burst"))
		{
			auto& p = treeBurstImpact;
			ImGui::Checkbox("Enable Burst", &p.enable);
			if (ImGui::Button("Reset Burst")) p = TreeBurstImpactParams{};
			ImGui::TextUnformatted("Changes apply to the next burst on this character.");

			if (ImGui::TreeNode("Large chips"))
			{
				ImGui::DragInt("Large count", &p.largeCount, 1.0f, 0, 128);
				ImGui::DragFloatRange2("Large size", &p.largeSizeMin, &p.largeSizeMax, 0.001f, 0.001f, 1.0f);
				ImGui::DragFloatRange2("Large speed", &p.largeSpeedMin, &p.largeSpeedMax, 0.05f, 0.0f, 20.0f);
				ImGui::TreePop();
			}
			if (ImGui::TreeNode("Small chips"))
			{
				ImGui::DragInt("Small count", &p.smallCount, 1.0f, 0, 128);
				ImGui::DragFloatRange2("Small size", &p.smallSizeMin, &p.smallSizeMax, 0.001f, 0.001f, 1.0f);
				ImGui::DragFloatRange2("Small speed", &p.smallSpeedMin, &p.smallSpeedMax, 0.05f, 0.0f, 20.0f);
				ImGui::TreePop();
			}
			if (ImGui::TreeNode("Motion"))
			{
				ImGui::DragFloatRange2("Life", &p.lifeMin, &p.lifeMax, 0.01f, 0.01f, 5.0f);
				ImGui::DragFloat("Upward speed", &p.upwardSpeed, 0.05f, -10.0f, 20.0f);
				ImGui::DragFloat("Gravity", &p.gravity, 0.1f, -40.0f, 0.0f);
				ImGui::DragFloat("Spawn radius", &p.spawnRadius, 0.001f, 0.0f, 0.5f);
				ImGui::SliderFloat("End size scale", &p.endSizeScale, 0.0f, 1.0f);
				ImGui::SliderFloat("Alpha", &p.alpha, 0.0f, 1.0f);
				ImGui::DragFloatRange2("Rotation speed", &p.rotationSpeedMin, &p.rotationSpeedMax, 0.05f, 0.0f, 30.0f);
				ImGui::ColorEdit3("Bark color", &p.debrisColor.x, ImGuiColorEditFlags_Float);
				ImGui::TreePop();
			}
			if (ImGui::TreeNode("Smoke"))
			{
				ImGui::DragInt("Smoke count", &p.smokeCount, 1.0f, 0, 50);
				ImGui::DragFloatRange2("Smoke life", &p.smokeLifeMin, &p.smokeLifeMax, 0.01f, 0.01f, 3.0f);
				ImGui::DragFloat("Smoke start size", &p.smokeStartSize, 0.01f, 0.001f, 2.0f);
				ImGui::DragFloatRange2("Smoke end size", &p.smokeEndSizeMin, &p.smokeEndSizeMax, 0.01f, 0.001f, 3.0f);
				ImGui::DragFloat("Smoke speed", &p.smokeSpeed, 0.01f, 0.0f, 10.0f);
				ImGui::DragFloat("Smoke upward speed", &p.smokeUpwardSpeed, 0.01f, -5.0f, 10.0f);
				ImGui::SliderFloat("Smoke alpha", &p.smokeAlpha, 0.0f, 1.0f);
				ImGui::DragFloatRange2("Smoke rotation speed", &p.smokeRotationSpeedMin, &p.smokeRotationSpeedMax, 0.01f, 0.0f, 10.0f);
				ImGui::ColorEdit3("Smoke color", &p.smokeColor.x, ImGuiColorEditFlags_Float);
				ImGui::TreePop();
			}
			ImGui::TreePop();
		}

		ImGui::TreePop();
	}
	if (ImGui::TreeNode("LockOn"))
	{

		ImGui::DragFloat2("OuterSize", &lockOnParams.OuterSize.x, 0.01f, 0.0f, 15.0f, "%.2f");
		ImGui::ColorEdit3("OuterColor", &lockOnParams.OuterColor.x, ImGuiColorEditFlags_Float);
		ImGui::DragFloat("OuterAlpha", &lockOnParams.OuterAlpha, 0.01f, 0.0f, 1.0f, "%.2f");
		ImGui::DragFloat2("CoreSize", &lockOnParams.CoreSize.x, 0.01f, 0.0f, 15.0f, "%.2f");
		ImGui::ColorEdit3("CoreColor", &lockOnParams.CoreColor.x, ImGuiColorEditFlags_Float);
		ImGui::DragFloat("CoreAlpha", &lockOnParams.CoreAlpha, 0.01f, 0.0f, 1.0f, "%.2f");

		ImGui::TreePop();
	}

	if (ImGui::TreeNode("GroundSlam"))
	{
		ImGui::Checkbox("Enable Effect", &groundSlamParams.enable);

		// 地面の岩（Rock Chunks）
		if (ImGui::TreeNode("Rock Debris"))
		{
			ImGui::DragInt("Rock Count", &debrisParams.rockCount, 0, 100);
			ImGui::DragFloat("Min Horizontal Speed", &debrisParams.rockSpeedMin, 0.01f,0.0f, 15.0f, "%.1f");
			ImGui::DragFloat("Max Horizontal Speed", &debrisParams.rockSpeedMax, 0.01f,0.0f, 20.0f, "%.1f");
			ImGui::DragFloat("Rock Size", &debrisParams.rockSize, 0.01f,0.0f, 2.0f, "%.2f");
			ImGui::DragFloat("Rock Lifetime", &debrisParams.rockLife, 0.1f,0.0f, 3.0f, "%.2f sec");
			ImGui::DragFloat("Gravity", &debrisParams.gravity, 0.1f,-30.0f, 0.0f, "%.1f m/s²");
			ImGui::ColorEdit3("Rock Color", &debrisParams.rockColor.x, ImGuiColorEditFlags_Float);
			ImGui::TreePop();
		}
		if (ImGui::TreeNode("Big Rock Debris"))
		{
			ImGui::DragInt("Rock Count", &rockParams.rockCount, 0, 100);
			ImGui::DragFloat("Min Horizontal Speed", &rockParams.rockSpeedMin, 0.01f, 0.0f, 15.0f, "%.1f");
			ImGui::DragFloat("Max Horizontal Speed", &rockParams.rockSpeedMax, 0.01f, 0.0f, 20.0f, "%.1f");
			ImGui::DragFloat("Rock Size", &rockParams.rockSize, 0.01f, 0.0f, 2.0f, "%.2f");
			ImGui::DragFloat("Rock Lifetime", &rockParams.rockLife, 0.1f, 0.0f, 3.0f, "%.2f sec");
			ImGui::DragFloat("Gravity", &rockParams.gravity, 0.1f, -30.0f, 0.0f, "%.1f m/s²");
			ImGui::ColorEdit3("Rock Color", &rockParams.rockColor.x, ImGuiColorEditFlags_Float);
			ImGui::TreePop();
		}
		// 爆発の煙（Dust Cloud）
		if (ImGui::TreeNode("Dust Cloud"))
		{
			ImGui::DragInt("Dust Count", &groundSlamParams.dustCount, 1, 0, 60);
			ImGui::DragFloat("Start Size", &groundSlamParams.dustStartSize, 0.1f,0.0f, 3.0f, "%.1f");
			ImGui::DragFloat("End Size (Expansion)", &groundSlamParams.dustEndSize, 0.1f,0.0f, 10.0f, "%.1f");
			ImGui::DragFloat("Dust Lifetime", &groundSlamParams.dustLife, 0.1f,0.0f, 3.0f, "%.2f sec");
			ImGui::DragFloat("Dust Alpha ", &groundSlamParams.dustAlpha, 0.01f,0.0f, 1.0f, "%.2f");
			ImGui::ColorEdit3("Dust Color", &groundSlamParams.dustColor.x, ImGuiColorEditFlags_Float);

			ImGui::TreePop();
		}

		ImGui::TreePop();
	}

	if (ImGui::TreeNode("Ground Burst"))
	{
		auto drawBurstControls = [](GroundBurst& p) 
			{
				ImGui::Checkbox("Enable Burst", &p.enable);

				if (ImGui::TreeNode("Large chips"))
				{
					ImGui::DragInt("Large count", &p.largeCount, 1.0f, 0, 128);
					ImGui::DragFloatRange2("Large size", &p.largeSizeMin, &p.largeSizeMax, 0.001f, 0.001f, 1.0f);
					ImGui::DragFloatRange2("Large speed", &p.largeSpeedMin, &p.largeSpeedMax, 0.05f, 0.0f, 20.0f);
					ImGui::TreePop();
				}
				if (ImGui::TreeNode("Small chips"))
				{
					ImGui::DragInt("Small count", &p.smallCount, 1.0f, 0, 128);
					ImGui::DragFloatRange2("Small size", &p.smallSizeMin, &p.smallSizeMax, 0.001f, 0.001f, 1.0f);
					ImGui::DragFloatRange2("Small speed", &p.smallSpeedMin, &p.smallSpeedMax, 0.05f, 0.0f, 20.0f);
					ImGui::TreePop();
				}
				if (ImGui::TreeNode("Motion"))
				{
					ImGui::DragFloatRange2("Life", &p.lifeMin, &p.lifeMax, 0.01f, 0.01f, 5.0f);
					ImGui::DragFloatRange2("Upward speed", &p.upwardSpeedMin, &p.upwardSpeedMax, 0.01f, 0.01f, 5.0f);
					ImGui::DragFloat("Gravity", &p.gravity, 0.1f, -40.0f, 0.0f);
					ImGui::DragFloat("Spawn radius", &p.spawnRadius, 0.001f, 0.0f, 0.5f);
					ImGui::SliderFloat("End size scale", &p.endSizeScale, 0.0f, 1.0f);
					ImGui::SliderFloat("Alpha", &p.alpha, 0.0f, 1.0f);
					ImGui::DragFloatRange2("Rotation speed", &p.rotationSpeedMin, &p.rotationSpeedMax, 0.05f, 0.0f, 30.0f);
					ImGui::ColorEdit3("Bark color", &p.debrisColor.x, ImGuiColorEditFlags_Float);
					ImGui::TreePop();
				}
				if (ImGui::TreeNode("Smoke"))
				{
					ImGui::DragInt("Smoke count", &p.smokeCount, 1.0f, 0, 50);
					ImGui::DragFloatRange2("Smoke life", &p.smokeLifeMin, &p.smokeLifeMax, 0.01f, 0.01f, 3.0f);
					ImGui::DragFloat("Smoke start size", &p.smokeStartSize, 0.01f, 0.001f, 2.0f);
					ImGui::DragFloatRange2("Smoke end size", &p.smokeEndSizeMin, &p.smokeEndSizeMax, 0.01f, 0.001f, 3.0f);
					ImGui::DragFloat("Smoke speed", &p.smokeSpeed, 0.01f, 0.0f, 10.0f);
					ImGui::DragFloat("Smoke upward speed", &p.smokeUpwardSpeed, 0.01f, -5.0f, 10.0f);
					ImGui::SliderFloat("Smoke alpha", &p.smokeAlpha, 0.0f, 1.0f);
					ImGui::DragFloatRange2("Smoke rotation speed", &p.smokeRotationSpeedMin, &p.smokeRotationSpeedMax, 0.01f, 0.0f, 10.0f);
					ImGui::ColorEdit3("Smoke color", &p.smokeColor.x, ImGuiColorEditFlags_Float);
					ImGui::TreePop();
				}
			};

		if (ImGui::TreeNode("Ground Burst"))
		{
			drawBurstControls(groundBurst);
			ImGui::TreePop();
		}

		if (ImGui::TreeNode("Jump Burst"))
		{
			drawBurstControls(jumpBurst);
			ImGui::TreePop();
		}
		ImGui::TreePop();
	}

	if (ImGui::TreeNode("Explosion"))
	{
		ImGui::DragInt("Count", &energyFlameParams.emitCount, 1, 0, 200);
		ImGui::DragFloat("sphereRadiusMin", &energyFlameParams.sphereRadiusMin, 0.1f, 0.0f, 10.0f, "%.1f");
		ImGui::DragFloat("sphereRadiusMax", &energyFlameParams.sphereRadiusMax, 0.1f, 0.0f, 10.0f, "%.1f");
		ImGui::DragFloat("outwardSpeedMin", &energyFlameParams.outwardSpeedMin, 0.1f, 0.0f, 10.0f, "%.2f sec");
		ImGui::DragFloat("outwardSpeedMax", &energyFlameParams.outwardSpeedMax, 0.1f, 0.0f, 10.0f, "%.2f sec");
		
		ImGui::DragFloat("radialAccelMin", &energyFlameParams.radialAccelMin, 0.1f, 0.0f, 10.0f, "%.2f sec");
		ImGui::DragFloat("radialAccelMax", &energyFlameParams.radialAccelMax, 0.1f, 0.0f, 10.0f, "%.2f sec");
		ImGui::DragFloat("tangentSpeedMin", &energyFlameParams.tangentSpeedMin, 0.1f, 0.0f, 10.0f, "%.2f sec");
		ImGui::DragFloat("tangentSpeedMax", &energyFlameParams.tangentSpeedMax, 0.1f, 0.0f, 10.0f, "%.2f sec");
		ImGui::DragFloat("tangentAccelMin", &energyFlameParams.tangentAccelMin, 0.1f, 0.0f, 10.0f, "%.2f sec");
		ImGui::DragFloat("tangentAccelMax", &energyFlameParams.tangentAccelMax, 0.1f, 0.0f, 10.0f, "%.2f sec");
		ImGui::DragFloat("lifeMin", &energyFlameParams.lifeMin, 0.1f, 0.0f, 3.0f, "%.2f sec");
		ImGui::DragFloat("lifeMax", &energyFlameParams.lifeMax, 0.1f, 0.0f, 3.0f, "%.2f sec");
		ImGui::DragFloat2("sizeStartMin", &energyFlameParams.sizeStartMin.x, 0.1f, 0.0f, 3.0f, "%.2f sec");
		ImGui::DragFloat2("sizeStartMax", &energyFlameParams.sizeStartMax.x, 0.1f, 0.0f, 3.0f, "%.2f sec");
		ImGui::DragFloat2("sizeEndMin", &energyFlameParams.sizeEndMin.x, 0.1f, 0.0f, 3.0f, "%.2f sec");
		ImGui::DragFloat2("sizeEndMax", &energyFlameParams.sizeEndMax.x, 0.1f, 0.0f, 3.0f, "%.2f sec");
		ImGui::DragFloat("alphaMin", &energyFlameParams.alphaMin, 0.1f, 0.0f, 3.0f, "%.2f sec");
		ImGui::DragFloat("alphaMax", &energyFlameParams.alphaMax, 0.1f, 0.0f, 3.0f, "%.2f sec");
		ImGui::ColorEdit3("Colormin", &energyFlameParams.colorMin.x, ImGuiColorEditFlags_Float);
		ImGui::ColorEdit3("Colormax", &energyFlameParams.colorMax.x, ImGuiColorEditFlags_Float);
		

		ImGui::TreePop();
	}

	if (ImGui::TreeNode("Funnel"))
	{
		if (ImGui::TreeNode("Transit Time"))
		{
            ImGui::Text("Time: %.2f sec", energyRelease.scatterTimer);
			ImGui::DragFloat("scatterDelay", &energyReleaseParams.scatterDelay, 0.1f, 0.0f, 10.0f, "%.2f sec");

			ImGui::DragFloat("gatherDuration", &energyReleaseParams.gatherDuration, 0.1f, 0.0f, 10.0f, "%.2f sec");
			ImGui::DragFloat("shootDuration", &energyReleaseParams.shootDuration, 0.1f, 0.0f, 10.0f, "%.2f sec");
			ImGui::DragFloat("gatherInterval", &energyReleaseParams.gatherInterval, 0.1f, 0.0f, 10.0f, "%.2f sec");
			ImGui::DragInt("repeatCount", &energyReleaseParams.repeatCount, 1, 0, 10);
			ImGui::TreePop();
		}
		if (ImGui::TreeNode("Scatter"))
		{
			ImGui::DragInt("count", &energyBurstParams.count, 1, 0, 2000);
			ImGui::DragFloat("spawnRadius", &energyBurstParams.spawnRadius, 0.1f, 0.0f, 10.0f);

			ImGui::DragFloat("driftSpeedMin", &energyBurstParams.driftSpeedMin, 0.1f, 0.0f, 10.0f, "%.2f sec");
			ImGui::DragFloat("driftSpeedMax", &energyBurstParams.driftSpeedMax, 0.1f, 0.0f, 10.0f, "%.2f sec");
			ImGui::DragFloat("upwardSpeedMin", &energyBurstParams.upwardSpeedMin, 0.1f, 0.0f, 10.0f, "%.2f sec");
			ImGui::DragFloat("upwardSpeedMax", &energyBurstParams.upwardSpeedMax, 0.1f, 0.0f, 10.0f, "%.2f sec");
			ImGui::DragFloat("lifeMin", &energyBurstParams.lifeMin, 0.1f, 0.0f, 3.0f, "%.2f sec");
			ImGui::DragFloat("lifeMax", &energyBurstParams.lifeMax, 0.1f, 0.0f, 3.0f, "%.2f sec");
			ImGui::DragFloat("sizeStartMin", &energyBurstParams.sizeStartMin, 0.1f, 0.0f, 3.0f, "%.2f sec");
			ImGui::DragFloat("sizeStartMax", &energyBurstParams.sizeStartMax, 0.1f, 0.0f, 3.0f, "%.2f sec");
			ImGui::DragFloat("sizeEndMin", &energyBurstParams.sizeEndMin, 0.1f, 0.0f, 3.0f, "%.2f sec");
			ImGui::DragFloat("sizeEndMax", &energyBurstParams.sizeEndMax, 0.1f, 0.0f, 3.0f, "%.2f sec");
			ImGui::DragFloat("alphaMin", &energyBurstParams.alphaMin, 0.1f, 0.0f, 3.0f, "%.2f sec");
			ImGui::DragFloat("alphaMax", &energyBurstParams.alphaMax, 0.1f, 0.0f, 3.0f, "%.2f sec");
			ImGui::ColorEdit3("Colormin", &energyBurstParams.colorMin.x, ImGuiColorEditFlags_Float);
			ImGui::ColorEdit3("Colormax", &energyBurstParams.colorMax.x, ImGuiColorEditFlags_Float);
			ImGui::TreePop();
		}
		if (ImGui::TreeNode("Gather"))
		{
			ImGui::Checkbox("active", &energyGatherParams.active);

			ImGui::DragInt("emitCount", &energyGatherParams.emitCount, 1, 0, 200);
			ImGui::DragFloat("spawnYMin", &energyReleaseParams.spawnYMin, 0.01f, -10.0f, 10.0f);

			ImGui::DragFloat("spawnRadiusMin", &energyGatherParams.spawnRadiusMin, 0.1f, 0.0f, 10.0f);
			ImGui::DragFloat("spawnRadiusMax", &energyGatherParams.spawnRadiusMax, 0.1f, 0.0f, 10.0f);

			ImGui::DragFloat("speedMin", &energyGatherParams.speedMin, 0.1f, 0.0f, 20.0f);
			ImGui::DragFloat("speedMax", &energyGatherParams.speedMax, 0.1f, 0.0f, 20.0f);

			ImGui::DragFloat("swirlMin", &energyGatherParams.swirlMin, 0.1f, -10.0f, 10.0f);
			ImGui::DragFloat("swirlMax", &energyGatherParams.swirlMax, 0.1f, -10.0f, 10.0f);

			ImGui::DragFloat("sizeStartMin", &energyGatherParams.sizeStartMin, 0.01f, 0.0f, 1.0f);
			ImGui::DragFloat("sizeStartMax", &energyGatherParams.sizeStartMax, 0.01f, 0.0f, 1.0f);

			ImGui::DragFloat("sizeEndMin", &energyGatherParams.sizeEndMin, 0.01f, 0.0f, 1.0f);
			ImGui::DragFloat("sizeEndMax", &energyGatherParams.sizeEndMax, 0.01f, 0.0f, 1.0f);

			ImGui::DragFloat("alphaMin", &energyGatherParams.alphaMin, 0.01f, 0.0f, 1.0f);
			ImGui::DragFloat("alphaMax", &energyGatherParams.alphaMax, 0.01f, 0.0f, 1.0f);

			ImGui::ColorEdit3("colorMin", &energyGatherParams.colorMin.x, ImGuiColorEditFlags_Float);
			ImGui::ColorEdit3("colorMax", &energyGatherParams.colorMax.x, ImGuiColorEditFlags_Float);
			if (ImGui::TreeNode("Core"))
			{
                ImGui::DragInt("coreEmitCount", &energyGatherParams.coreEmitCount, 1, 0, 200);
                ImGui::DragFloat("coreStartTime", &energyGatherParams.coreStartTime, 0.01f, 0.0f, 10.0f);
                ImGui::DragFloat("coreRadiusStart", &energyGatherParams.coreRadiusStart, 0.01f, 0.0f, 10.0f);
                ImGui::DragFloat("coreRadiusEnd", &energyGatherParams.coreRadiusEnd, 0.01f, 0.0f, 10.0f);
                ImGui::DragFloat("coreSizeMin", &energyGatherParams.coreSizeMin, 0.01f, 0.0f, 3.0f);
                ImGui::DragFloat("coreSizeMax", &energyGatherParams.coreSizeMax, 0.01f, 0.0f, 3.0f);
                ImGui::DragFloat("coreAlphaMin", &energyGatherParams.coreAlphaMin, 0.01f, 0.0f, 1.0f);
                ImGui::DragFloat("coreAlphaMax", &energyGatherParams.coreAlphaMax, 0.01f, 0.0f, 1.0f);
                ImGui::DragFloat("coreLifeMin", &energyGatherParams.coreLifeMin, 0.01f, 0.0f, 1.0f);
                ImGui::DragFloat("coreLifeMax", &energyGatherParams.coreLifeMax, 0.01f, 0.0f, 1.0f);

				ImGui::TreePop();
			}
			ImGui::TreePop();
		}
		
		if (ImGui::TreeNode("Shoot"))
		{
			ImGui::DragFloat("EmitPerMeter", &energyBeamFlowParams.particlesPerMeter, 1, 0, 200);
			ImGui::DragInt("minEmitCount", &energyBeamFlowParams.minEmitCount, 1, 0, 200);
			ImGui::DragInt("maxEmitCount", &energyBeamFlowParams.maxEmitCount, 1, 0, 200);
			ImGui::DragFloat("emitInterval", &energyBeamFlowParams.emitInterval, 0.01f, 0.01f, 10.0f);
			

			ImGui::DragFloat("spawnTMin", &energyBeamFlowParams.spawnTMin, 0.01f, 0.0f, 10.0f);
			ImGui::DragFloat("spawnTMax", &energyBeamFlowParams.spawnTMax, 0.01f, 0.0f, 10.0f);
			ImGui::DragFloat("speedMin", &energyBeamFlowParams.speedMin, 0.01f, 0.0f, 3.0f);
			ImGui::DragFloat("speedMax", &energyBeamFlowParams.speedMax, 0.01f, 0.0f, 3.0f);
			ImGui::DragFloat("jitterRadiusMin", &energyBeamFlowParams.jitterRadiusMin, 0.01f, 0.0f, 1.0f);
			ImGui::DragFloat("jitterRadiusMax", &energyBeamFlowParams.jitterRadiusMax, 0.01f, 0.0f, 1.0f);
			ImGui::DragFloat("lifeMin", &energyBeamFlowParams.lifeMin, 0.01f, 0.0f, 1.0f);
			ImGui::DragFloat("lifeMax", &energyBeamFlowParams.lifeMax, 0.01f, 0.0f, 1.0f);
			ImGui::DragFloat("alphaMin", &energyBeamFlowParams.alphaMin, 0.01f, 0.0f, 1.0f);
			ImGui::DragFloat("alphaMax", &energyBeamFlowParams.alphaMax, 0.01f, 0.0f, 1.0f);
			ImGui::DragFloat("growDurationMin", &energyBeamFlowParams.growDurationMin, 0.01f, 0.0f, 1.0f);
			ImGui::DragFloat("growDurationMax", &energyBeamFlowParams.growDurationMax, 0.01f, 0.0f, 1.0f);

			ImGui::DragFloat2("sizeStartMin", &energyBeamFlowParams.sizeStartMin.x, 0.1f, 0.0f, 3.0f, "%.2f sec");
			ImGui::DragFloat2("sizeStartMax", &energyBeamFlowParams.sizeStartMax.x, 0.1f, 0.0f, 3.0f, "%.2f sec");
			ImGui::DragFloat2("sizeEndMin", &energyBeamFlowParams.sizeEndMin.x, 0.1f, 0.0f, 3.0f, "%.2f sec");
			ImGui::DragFloat2("sizeEndMax", &energyBeamFlowParams.sizeEndMax.x, 0.1f, 0.0f, 3.0f, "%.2f sec");

			ImGui::ColorEdit3("colorMin", &energyBeamFlowParams.colorMin.x, ImGuiColorEditFlags_Float);
			ImGui::ColorEdit3("colorMax", &energyBeamFlowParams.colorMax.x, ImGuiColorEditFlags_Float);

			ImGui::TreePop();
		}
		if (ImGui::TreeNode("GroundSpark"))
		{
			ImGui::DragInt("Count", &groundSparkParams.sparkCount, 1, 0, 200);

			ImGui::DragFloat("speedMin", &groundSparkParams.speedMin, 0.01f, 0.0f, 50.0f);
			ImGui::DragFloat("speedMax", &groundSparkParams.speedMax, 0.01f, 0.0f, 50.0f);
			ImGui::DragFloat("lifeMin", &groundSparkParams.lifeMin, 0.01f, 0.0f, 1.0f);
			ImGui::DragFloat("lifeMax", &groundSparkParams.lifeMax, 0.01f, 0.0f, 1.0f);
			ImGui::DragFloat("normalBiasMin", &groundSparkParams.normalBiasMin, 0.01f, 0.0f, 1.0f);
			ImGui::DragFloat("normalBiasMax", &groundSparkParams.normalBiasMax, 0.01f, 0.0f, 1.0f);
			ImGui::DragFloat("tangentSpread", &groundSparkParams.tangentSpread, 0.01f, 0.0f, 1.0f);
			ImGui::DragFloat("gravity", &groundSparkParams.gravity, 0.01f, 0.0f, 1.0f);

			ImGui::DragFloat2("sizeStartMin", &groundSparkParams.sizeStartMin.x, 0.1f, 0.0f, 3.0f, "%.2f sec");
			ImGui::DragFloat2("sizeStartMax", &groundSparkParams.sizeStartMax.x, 0.1f, 0.0f, 3.0f, "%.2f sec");
			ImGui::DragFloat2("sizeEndMin", &groundSparkParams.sizeEndMin.x, 0.1f, 0.0f, 3.0f, "%.2f sec");
			ImGui::DragFloat2("sizeEndMax", &groundSparkParams.sizeEndMax.x, 0.1f, 0.0f, 3.0f, "%.2f sec");
			ImGui::DragFloat("alphaMin", &groundSparkParams.alphaMin, 0.01f, 0.0f, 1.0f);
			ImGui::DragFloat("alphaMax", &groundSparkParams.alphaMax, 0.01f, 0.0f, 1.0f);
			ImGui::ColorEdit3("colorMin", &groundSparkParams.colorMin.x, ImGuiColorEditFlags_Float);
			ImGui::ColorEdit3("colorMax", &groundSparkParams.colorMax.x, ImGuiColorEditFlags_Float);
			if (ImGui::TreeNode("SubSpark"))
			{
				ImGui::DragInt("EmitCount", &groundSparkParams.groundSparkCount, 1, 0, 200);
				ImGui::DragFloat("groundSpeedMin", &groundSparkParams.groundSpeedMin, 0.01f, 0.0f, 10.0f);
				ImGui::DragFloat("groundSpeedMax", &groundSparkParams.groundSpeedMax, 0.01f, 0.0f, 10.0f);
				ImGui::DragFloat("groundLifeMax", &groundSparkParams.groundLifeMax, 0.01f, 0.0f, 10.0f);
				ImGui::TreePop();
			}
			ImGui::TreePop();
		}
		
		ImGui::TreePop();
	}
	if (ImGui::TreeNode("DeathEffect"))
	{
		auto& p = deathSmokeParams;

		if (ImGui::Button("Test Burst"))
		{
			if (deathBlackSmokeParticles) deathBlackSmokeParticles->ClearAll();
			if (deathWhiteSmokeParticles) deathWhiteSmokeParticles->ClearAll();
			if (deathDustParticles) deathDustParticles->ClearAll();
			if (deathEmberGlowParticles)deathEmberGlowParticles->ClearAll();
			if (deathEmberSparkParticles)deathEmberSparkParticles->ClearAll();
			StartDeathSmokeBurst({ 0,1,0 }, 1.2f, 2.0f);
		}

		ImGui::SameLine();

		if (ImGui::Button("Clear Death Particles"))
		{
			deathBurst = {};

			if (deathBlackSmokeParticles) deathBlackSmokeParticles->ClearAll();
			if (deathWhiteSmokeParticles) deathWhiteSmokeParticles->ClearAll();
			if (deathDustParticles) deathDustParticles->ClearAll();
		}

		ImGui::Separator();

		if (ImGui::TreeNode("Emission"))
		{
			ImGui::DragInt("Black Count", &p.blackCount, 1,0, 300);
			ImGui::DragInt("White Count", &p.whiteCount, 1,0, 250);
			ImGui::DragInt("Dust Count", &p.dustCount, 1,0, 700);

			ImGui::DragFloat("Burst Duration", &p.burstDuration, 0.01f, 0.01f,2.0f);
			ImGui::DragFloat("Black Emit Rate", &p.blackEmitRate, 0.01f, 0.0f, 700.0f);
			ImGui::DragFloat("White Emit Rate", &p.whiteEmitRate, 0.01f, 0.0f, 700.0f);

			ImGui::TreePop();
		}
		if (ImGui::TreeNode("Black Smoke"))
		{
			ImGui::DragFloat("Alpha##Black", &p.blackAlpha, 0.001f,0.0f, 0.5f, "%.3f");
			ImGui::DragFloat("Start Size##Black", &p.blackStartSize, 0.01f,0.0f, 3.0f);
			ImGui::DragFloat("End Size##Black", &p.blackEndSize, 0.1f,0.0f, 5.0f);
			ImGui::DragFloat("Speed##Black", &p.blackSpeed, 0.01,0.0f, 15.0f);
			ImGui::DragFloat("Life##Black", &p.blackLife, 0.1f,0.0f, 6.0f);
			ImGui::DragFloat("Drag##Black", &p.blackDrag, 0.01f,0.0f, 8.0f);
			ImGui::ColorEdit3("Color##Black", &p.blackColor.x,ImGuiColorEditFlags_Float);
			ImGui::DragFloat("Live Opacity##Black", &p.blackOpacity, 0.01f,0.0f, 2.0f);

			ImGui::TreePop();
		}
		if (ImGui::TreeNode("White Smoke"))
		{
			ImGui::DragFloat("Alpha##White", &p.whiteAlpha, 0.001f, 0.0f, 0.5f, "%.3f");
			ImGui::DragFloat("Start Size##White", &p.whiteStartSize, 0.01f, 0.0f, 3.0f);
			ImGui::DragFloat("End Size##White", &p.whiteEndSize, 0.1f, 0.0f, 5.0f);
			ImGui::DragFloat("Speed##White", &p.whiteSpeed, 0.01f,0.0f, 15.0f);
			ImGui::DragFloat("Life##White", &p.whiteLife, 0.01, 0.0f, 15.0f);
			ImGui::DragFloat("Drag##White", &p.whiteDrag, 0.01f, 0.0f, 8.0f);
			ImGui::ColorEdit3("Color##White", &p.whiteColor.x, ImGuiColorEditFlags_Float);
			ImGui::DragFloat("Live Opacity##White", &p.whiteOpacity, 0.01f, 0.0f, 2.0f);

			ImGui::TreePop();
		}
		if (ImGui::TreeNode("White Dust"))
		{
			ImGui::DragFloat("Dust Alpha", &p.dustAlpha, 0.01f,0.0f, 1.0f);
			ImGui::DragFloat("Dust Size", &p.dustSize, 0.005f,0.0f, 1.0f);
			ImGui::DragFloat("Dust Speed", &p.dustSpeed, 0.01f,0.0f, 20.0f);
			ImGui::DragFloat("Dust Life", &p.dustLife, 0.1f,0.0f, 6.0f);
			ImGui::DragFloat("Dust Drag", &p.dustDrag, 0.01f,0.0f, 8.0f);
			ImGui::ColorEdit3("Color##Dust", &p.dustColor.x, ImGuiColorEditFlags_Float);

			ImGui::TreePop();
		}
		if (ImGui::TreeNode("Motion"))
		{
			ImGui::DragFloat("Upward Speed", &p.upwardSpeed, 0.01f,-2.0f, 8.0f);
			ImGui::DragFloat("Buoyancy", &p.buoyancy, 0.01f,-2.0f, 3.0f);
			ImGui::DragFloat("Wind Strength", &p.windStrength, 0.01f,0.0f, 2.0f);

			ImGui::TreePop();
		}
		if (ImGui::TreeNode("Burning Wood Debris"))
		{
			ImGui::DragFloat("Burning Ratio", &p.burningRatio, 0.01f,0.0f, 1.0f);
			ImGui::DragFloat("Glow Scale", &p.emberGlowScale, 0.01f, 0.0f,5.0f);
			ImGui::DragFloat("Glow Alpha", &p.emberGlowAlpha, 0.01f,0.0f, 1.0f);
			ImGui::DragFloat3("Glow HDR Color", &p.emberGlowColor.x, 0.05f, 0.0f, 8.0f);
			ImGui::Separator();
			ImGui::DragFloat("Spark Size", &p.emberSparkSize, 0.001f, 0.0f,0.15f);
			ImGui::DragFloat("Spark Speed", &p.emberSparkSpeed, 0.01f,0.0f, 5.0f);
			ImGui::DragFloat("Spark Life", &p.emberSparkLife, 0.01f,0.0f, 3.0f);
			ImGui::DragFloat("Extra Spark Chance", &p.emberSparkChance, 0.01,0.0f, 1.0f);
			ImGui::TreePop();
		}
		ImGui::TreePop();
	}
	if (ImGui::TreeNode("JumpDropWarning"))
	{
		auto& p = jumpDropWarningParams;

		ImGui::Checkbox("Enable", &p.enabled);

		ImGui::Separator();

		// Emit
		ImGui::DragFloat("EmitPerSecond",
			&p.emitPerSecond, 1.0f, 0.0f, 500.0f);

		// Beam Shape
		ImGui::DragFloat("BeamRadius",
			&p.beamRadius, 0.01f, 0.0f, 10.0f);

		ImGui::DragFloat("BeamThickness",
			&p.beamThickness, 0.01f, 0.0f, 5.0f);

		ImGui::DragFloat("BeamHeight",
			&p.beamHeight, 0.05f, 0.0f, 30.0f);

		ImGui::Separator();

		// Movement
		ImGui::DragFloat("InwardSpeed",
			&p.inwardSpeed, 0.01f, 0.0f, 10.0f);

		ImGui::DragFloat("SwirlSpeed",
			&p.swirlSpeed, 0.01f, 0.0f, 10.0f);

		ImGui::DragFloat("HorizontalJitter",
			&p.horizontalJitter, 0.01f, 0.0f, 5.0f);

		ImGui::DragFloat("FallSpeedMin",
			&p.fallSpeedMin, 0.05f, 0.0f, 30.0f);

		ImGui::DragFloat("FallSpeedMax",
			&p.fallSpeedMax, 0.05f, 0.0f, 30.0f);

		ImGui::Separator();

		// Lifetime
		ImGui::DragFloat("LifeMin",
			&p.lifetimeMin, 0.01f, 0.01f, 5.0f);

		ImGui::DragFloat("LifeMax",
			&p.lifetimeMax, 0.01f, 0.01f, 5.0f);

		// Size
		ImGui::DragFloat("SizeMin",
			&p.sizeMin, 0.01f, 0.01f, 3.0f);

		ImGui::DragFloat("SizeMax",
			&p.sizeMax, 0.01f, 0.01f, 3.0f);

		// Appearance
		ImGui::DragFloat("Alpha",
			&p.alpha, 0.01f, 0.0f, 1.0f);

		ImGui::ColorEdit3("Color",
			&p.color.x,
			ImGuiColorEditFlags_Float);

		// Inner Beam
		if (ImGui::TreeNode("Inner Beam"))
		{
			ImGui::Text("Inner Emit: Outer Count / 2");
			ImGui::Text("Radius Scale: 0.35");
			ImGui::Text("Inward Scale: 0.60");
			ImGui::Text("Fall Speed: 1.10 - 1.20");
			ImGui::Text("Size Scale: 0.70 - 0.80");

			ImGui::Text("Color: 1.0, 0.25, 0.10");

			ImGui::TreePop();
		}

		ImGui::TreePop();
	}


}

void ParticleRender::DrawPhase2ParticleGUI()
{
	ImGui::PushID(this);

	if (ImGui::TreeNode("Particle & Smoke"))
	{
		auto& p = phase2ParticleParams;

		ImGui::Checkbox("Emit body particles", &p.enabled);

		ImGui::DragFloat("Smoke / second", &p.smokePerSecond, 0.1f, 0, 200, "%.1f");
		ImGui::DragFloat("Embers / second", &p.embersPerSecond, 0.1f, 0, 1000, "%.1f");
		ImGui::DragFloat("Debris / second", &p.debrisPerSecond, 0.1f, 0, 200, "%.1f");

		ImGui::DragFloat("Surface offset", &p.surfaceOffset, 0.001f, 0, 1.0f, "%.3f");

		ImGui::Separator();

		// Smoke
		ImGui::Text("Smoke");

		ImGui::DragFloat("Smoke alpha", &p.smokeAlpha, 0.01f, 0, 1.0f, "%.3f");
		ImGui::DragFloat("Smoke start size", &p.smokeSize, 0.01f, 0.02f, 5.0f, "%.3f");

		ImGui::DragFloat("Smoke end width", &p.smokeEndWidthScale, 0.1f, 1.01f, 10.0f, "%.2f");
		ImGui::DragFloat("Smoke end height", &p.smokeEndHeightScale, 0.1f, 1.0f, 10.0f, "%.2f");

		ImGui::DragFloat("Smoke outward speed", &p.smokeOutwardSpeed, 0.01f, 0, 2.0f, "%.3f");
		ImGui::DragFloat("Smoke spread speed", &p.smokeSpreadSpeed, 0.01f, 0, 2.0f, "%.3f");
		ImGui::DragFloat("Smoke rise speed", &p.smokeRiseSpeed, 0.01f, 0, 2.0f, "%.3f");
		ImGui::DragFloat("Smoke up force", &p.smokeUpForce, 0.01f, 0, 1.0f, "%.3f");

		ImGui::ColorEdit3("Smoke color", &p.smokeColor.x, ImGuiColorEditFlags_Float);

		ImGui::Separator();

		// Ember & Debris
		ImGui::Text("Ember & Debris");
		ImGui::DragFloat("Ember size", &p.emberSize, 0.001f, 0.001f, 1.0f, "%.3f");
		ImGui::DragFloat("Debris size", &p.debrisSize, 0.001f, 0.001f, 1.0f, "%.3f");

		ImGui::ColorEdit3("Ember color", &p.emberColor.x, ImGuiColorEditFlags_Float);
		ImGui::ColorEdit3("Debris color", &p.debrisColor.x, ImGuiColorEditFlags_Float);

		ImGui::TreePop();
	}

	ImGui::PopID();
}

void ParticleRender::ClearAttackParticles()
{
	energyFlameParticles->ClearAll();
	energyBurstParticles->ClearAll();
	energyGatherParticles->ClearAll();
	energyShootParticles->ClearAll();

	groundSparkParticles->ClearAll();
    groundBurstParticles->ClearAll();

	dustParticles->ClearAll();
	hitSmokeParticles->ClearAll();
	hitDebrisParticles->ClearAll();
	slamDebrisParticles->ClearAll();
	slamRockParticles->ClearAll();
	energySmokeParticles->ClearAll();

	energyRelease = EnergyReleaseState{};
	energyFlameTransition = EnergyFlameTransition{};
	energyFlameParams = flameParamDefault;
	m_energyShootEvents.clear();
}

void ParticleRender::ClearPhase2Particles()
{
	if (phase2SmokeParticles) phase2SmokeParticles->ClearAll();
	if (phase2EmberParticles) phase2EmberParticles->ClearAll();
	if (phase2DebrisParticles) phase2DebrisParticles->ClearAll();
	phase2EmissionClock.Reset();
}

void ParticleRender::ResetAnimationPreview()
{
    ClearPhase2Particles();
	if (executionBurstFlashParticles)
	{
		for (int i = 0; i < 16; ++i)
			executionBurstFlashParticles->ClearBillboards(i);
	}
	 if (executionBurstSparkParticles)
	{
		for (int i = 0; i < 512; ++i)
			executionBurstSparkParticles->ClearBillboards(i);
	}
	 energyRelease = EnergyReleaseState{};
	 energyFlameTransition = EnergyFlameTransition{};
	 energyFlameParams = flameParamDefault;
	 m_energyShootEvents.clear();
}

