#pragma once
#include <DirectXMath.h>
#include <vector>
#include <unordered_map>
#include <string>
#include "Character/AreaHitbox.h"
#include "Character/CombatComponent.h"
#include "Effect/ParticleRender.h"
#include "BossPhaseCombatProfile.h"
#include "BossAreaEchoQueue.h"

class BossSpecialAttack
{
public:
    enum class AreaVisual 
    { 
        None, 
        GroundSlam, 
        Explosion,
        JumpAttack,
        Roar,
    };

    struct AreaAttackParams
    {
        std::string Event = "AreaHit"; // AreaHit, Particle or Explosion
        std::string Bone;             // empty = Body.position
        DirectX::XMFLOAT3 WorldOffset{};
        bool ProjectToGround = false;
        float GroundSearchUp = 1.0f;
        float GroundSearchDown = 3.0f;
        AttackID DamageAttackID = AttackID::None; // None = current attack's damage
        AreaVisual Visual = AreaVisual::None;
        AreaHitboxParams Hitbox;
        std::string HitboxName = "Explosion";
        bool CancelOnAttackEnd = true;
    };

    void Initialize(CombatComponent& combat, ParticleRender& particles);
    void Update(float elapsedTime,const DirectX::XMFLOAT3& playerPosition);

    //AreaAttack
    const AreaAttackParams* FindAreaAttack(const std::string& name) const;
    uint64_t SpawnArea(const std::string& name, const DirectX::XMFLOAT3& center,
        AttackID ownerAttackID = AttackID::None, 
        const std::vector<BossPhaseTurning::AreaEcho>& echoes = {});
    void StopArea(uint64_t id);
    void StopActionAreas();
    void StopAllAreas();
    bool IntersectAreaHitbox(const Capsule& hit, const Capsule& hurt,
        const DirectX::XMFLOAT3& targetFeet, DirectX::XMFLOAT3& hitPosition) const;

    //Energy Beam
    void StartFunnel(const DirectX::XMFLOAT3& position);

    //Debug
    void DrawDebugGUI();
    void UpdatePreview(float elapsedTime, const DirectX::XMFLOAT3& playerPosition);
    void ResetPreview();
private:
    CombatComponent* m_combat = nullptr;
    ParticleRender* m_particles = nullptr;

    struct AreaInstance
    {
        uint64_t hitboxID = 0;
        AreaHitbox area;
        bool cancelOnAttackEnd = true;
    };
    std::unordered_map<std::string, AreaAttackParams> m_areaAttacks;
    std::vector<AreaInstance> m_areaInstances;

    struct PendingAreaEcho
    {
        AreaAttackParams params;
        DirectX::XMFLOAT3 center{};
        AttackID ownerAttackID = AttackID::None;
        float visualScale = 1.0f;
    };
    BossAreaEchoQueue<PendingAreaEcho> m_areaEchoes;

    struct EnergyBeamHit
    {
        bool active = true;
        bool visible = false;

        uint32_t shotId = 0;

        DirectX::XMFLOAT3 start{};
        DirectX::XMFLOAT3 direction{};

        float beamLength = 0.0f;

        float timer = 0.0f;

        float spawnTMin = 0.0f;
        float spawnTMax = 0.4f;

        float speedMin = 15.0f;
        float speedMax = 30.0f;

        float radius = 0.10f;

        float maxDistance = 0.0f;

        AttackID damageAttackID =
            AttackID::Boss_EnergyShoot;

        DirectX::XMFLOAT3 previousFront{};
        bool hasPreviousFront = false;

        DirectX::XMFLOAT3 debugStart{};
        DirectX::XMFLOAT3 debugEnd{};

    };
    std::vector<EnergyBeamHit>m_energyBeamHits;

    struct EnergyBeamHitParams
    {
        float radius = 0.03f;
        float extraDistance = 2.0f;
    };
    EnergyBeamHitParams  m_energyBeamHitParams;

    int m_funnelShotCount = 0;
private:
    //AreaAttack
    void ConfigureAreaAttacks();
    void UpdateAreas(float elapsedTime);
    void UpdateAreaEchoes(float elapsedTime);
    uint64_t SpawnAreaOnce(const AreaAttackParams& params, const DirectX::XMFLOAT3& center,
        AttackID ownerAttackID, float visualScale = 1.0f);

    void PlayExplosionEffect(const DirectX::XMFLOAT3& center);

    //Energy Beam
    void SpawnEnergyBeamHit(uint32_t shotId, const DirectX::XMFLOAT3& start,const DirectX::XMFLOAT3& target,
        float spawnTMin,float spawnTMax,float speedMin,float speedMax);
    void UpdateEnergyBeamHits(float elapsedTime);
    bool CollisionEnergyBeamVsPlayer(const DirectX::XMFLOAT3& start, const DirectX::XMFLOAT3& end,
        float radius, const DirectX::XMFLOAT3& direction,
        AttackID damageAttackID, DirectX::XMFLOAT3& outHitPosition);
    void PublishBeamDebug();

   
};