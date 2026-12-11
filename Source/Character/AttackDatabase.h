#pragma once
#include <array>
#include <string>

enum class AttackID
{
    None,

    Player_Attack1,
    Player_Attack2,
    Player_Attack3,
    Player_Attack4,
    Player_JumpAttack,
    Player_Execution,
    Player_StrongAttack,

    Boss_RightHandAttack,
    Boss_RightHandExplosion,
    Boss_EnergyShoot,
    Boss_RightHandAttack2,
    Boss_LeftHandAttack1,
    Boss_LeftHandAttack2,
    Boss_LeftHandAttack3,
    Boss_LeftLegAttack,
    Boss_LeftFootShock,
    Boss_JumpAttack,
    Boss_Roar,

    Count
};

enum class PlayerHitReactionType
{
    NormalHit,
    KnockBack,
    KnockDownSpot,
    HeavyHit,
};

enum class BossHitReactionType
{
    Hitback1,
    Hitback4,
};

struct AttackData
{
    //AttackID id;
    PlayerHitReactionType playerReactionType = PlayerHitReactionType::NormalHit;
    BossHitReactionType bossReactionType = BossHitReactionType::Hitback1;

    int damage = 10;
    float stamiaCost = 0.0f;
    float impulseHorizonForce = 5.0f;
    float impulseUpForce = 5.0f;
    float KnockBackDistance = 5.0f;
    float CamShakeintensity = 0.03f;
    float CamShakeDuration = 0.2f;
    float hitStopRate = 0.0f;
    float hitStopDuration = 0.05f;

    bool counterable = false;
    float stunPoint = 5.0f;
};

class AttackDatabase
{
public:
    void Initialize(bool weakMode);

    const AttackData* Get(AttackID id) const;

private:
    // PlayerHitReactionType,
    // BossHitReactionType,
    // damage,stamiaCost
    // impulseHorizon,impulseUp,KnockBackDistance
    // CamShakeintensity, CamShakeDuration,
    // hitStopRate, hitStopDuration
    // counterable,stunPoint
    std::array<AttackData, static_cast<size_t>(AttackID::Count)> m_attacks;
};