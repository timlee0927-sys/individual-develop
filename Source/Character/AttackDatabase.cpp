#include "AttackDatabase.h"

void AttackDatabase::Initialize(bool weakMode)
{
    m_attacks.fill(AttackData{ PlayerHitReactionType::NormalHit,BossHitReactionType::Hitback1,0,0.0f,0.0f,0.0f,0.0f,0.0f, 0.0f, 0.0f,0.0f,false,0.0f });

    float stamiaCostMultiplier = weakMode ? 0.5f : 1.0f;
    m_attacks[static_cast<int>(AttackID::Player_Attack1)] =
    {
        PlayerHitReactionType::NormalHit,
        BossHitReactionType::Hitback1,
        10,10.0f * stamiaCostMultiplier,
        0.1f,0.0f,0.0f,
        0.06f, 0.2f,
        0.0f, 0.15f,
        false, 2.0f,
    };

    m_attacks[static_cast<int>(AttackID::Player_Attack2)] =
    {
        PlayerHitReactionType::NormalHit,
        BossHitReactionType::Hitback1,
        12,10.0f * stamiaCostMultiplier,
        0.1f,0.0f,0.0f,
        0.06f, 0.2f,
        0.0f, 0.15f,
        false, 2.0f,
    };

    m_attacks[static_cast<int>(AttackID::Player_Attack3)] =
    {
        PlayerHitReactionType::NormalHit,
        BossHitReactionType::Hitback1,
       16,12.0f * stamiaCostMultiplier,
        0.1f,0.0f,0.0f,
        0.06f, 0.2f,
        0.0f, 0.15f,
        false, 3.0f,
    };

    m_attacks[static_cast<int>(AttackID::Player_Attack4)] =
    {
        PlayerHitReactionType::NormalHit,
        BossHitReactionType::Hitback1,
        22,14.0f * stamiaCostMultiplier,
        0.25f,0.0f,0.0f,
        0.1f, 0.2f,
        0.0f, 0.15f,
        false, 4.0f,
    };

    m_attacks[static_cast<int>(AttackID::Player_JumpAttack)] =
    {
        PlayerHitReactionType::NormalHit,
        BossHitReactionType::Hitback1,
        10,10.0f * stamiaCostMultiplier,
        0.25f,0.0f,0.0f,
        0.1f, 0.2f,
        0.0f, 0.15f,
        false, 2.0f,
    };

    m_attacks[static_cast<int>(AttackID::Player_Execution)] =
    {
        PlayerHitReactionType::NormalHit,
        BossHitReactionType::Hitback1,
        200,0,
        0.25f,0.0f,0.0f,
        0.4f, 0.2f,
        0.1f, 0.1f,
    };

    m_attacks[static_cast<int>(AttackID::Player_StrongAttack)] =
    {
        PlayerHitReactionType::NormalHit,
        BossHitReactionType::Hitback1,
        25,25 * stamiaCostMultiplier,
        0.3f,0.0f,0.0f,
        0.3f, 0.2f,
        0.1f, 0.1f,
        false, 4.0f,
    };

    /////////////////////////////////////////////////////////////////////////////////////////////
    //Boss --------------------------------------------------------------------------------------
    /////////////////////////////////////////////////////////////////////////////////////////////
    float damageMultiplier = weakMode ? 0.5f : 1.0f;
    float stunMultiplier = weakMode ? 1.3f : 1.0f;
    m_attacks[static_cast<int>(AttackID::Boss_RightHandAttack)] =
    {
        PlayerHitReactionType::KnockDownSpot,
        BossHitReactionType::Hitback1,
        static_cast<int>(15 * damageMultiplier),0,
        0.29f,0.0f,0.0f,
        0.1f, 0.2f,
        2.0f, 0.3f,
        true,20.0f * stunMultiplier
    };

    m_attacks[static_cast<int>(AttackID::Boss_RightHandExplosion)] =
    {
        PlayerHitReactionType::KnockBack,
        BossHitReactionType::Hitback1,
        static_cast<int>(20 * damageMultiplier),0,
        11.0f,5.0f,6.0f,
        0.3f, 0.2f,
        2.0f, 0.3f,
    };

    m_attacks[static_cast<int>(AttackID::Boss_EnergyShoot)] =
    {
        PlayerHitReactionType::NormalHit,
        BossHitReactionType::Hitback1,
        static_cast<int>(7 * damageMultiplier),0,
       0.3f,0.0f,0.0f,
        0.0f, 0.0f,
        2.0f, 0.3f,
    };

    m_attacks[static_cast<int>(AttackID::Boss_RightHandAttack2)] =
    {
        PlayerHitReactionType::HeavyHit,
        BossHitReactionType::Hitback1,
        static_cast<int>(10 * damageMultiplier),0,
       0.29f,0.0f,0.0f,
        0.0f, 0.0f,
        3.0f, 0.14f,
        true,20.0f * stunMultiplier
    };

    m_attacks[static_cast<int>(AttackID::Boss_LeftHandAttack1)] =
    {
        PlayerHitReactionType::KnockBack,
        BossHitReactionType::Hitback1,
        static_cast<int>(15 * damageMultiplier),0,
       10.0f,4.0f,4.0f,
        0.0f, 0.0f,
        2.7f, 0.1f,
        true,15.0f * stunMultiplier
    };

    m_attacks[static_cast<int>(AttackID::Boss_LeftHandAttack2)] =
    {
        PlayerHitReactionType::HeavyHit,
        BossHitReactionType::Hitback1,
       static_cast<int>(10 * damageMultiplier),0,
       0.29f,0.0f,0.0f,
        0.0f, 0.0f,
        3.0f, 0.1f,
       true,15.0f * stunMultiplier
    };

    m_attacks[static_cast<int>(AttackID::Boss_LeftHandAttack3)] =
    {
        PlayerHitReactionType::HeavyHit,
        BossHitReactionType::Hitback1,
        static_cast<int>(10 * damageMultiplier),0,
       0.29f,0.0f,0.0f,
        0.0f, 0.0f,
        3.0f, 0.14f,
        true,15.0f * stunMultiplier
    };

    m_attacks[static_cast<int>(AttackID::Boss_LeftLegAttack)] =
    {
        PlayerHitReactionType::KnockBack,
        BossHitReactionType::Hitback4,
        static_cast<int>(15 * damageMultiplier),0,
        6.0f,6.0f,3.0f,
        0.0f, 0.0f,
        2.5f, 0.15f,
        true,15.0f * stunMultiplier
    };

    m_attacks[static_cast<int>(AttackID::Boss_LeftFootShock)] =
    {
        PlayerHitReactionType::KnockBack,
        BossHitReactionType::Hitback4,
        static_cast<int>(20 * damageMultiplier),0,
        6.0f,4.0f,3.0f,
       0.1f, 0.2f,
        2.5f, 0.15f,
    };

    m_attacks[static_cast<int>(AttackID::Boss_JumpAttack)] =
    {
        PlayerHitReactionType::KnockBack,
        BossHitReactionType::Hitback4,
        static_cast<int>(25 * damageMultiplier),0,
        6.0f,4.0f,3.0f,
       0.2f, 0.2f,
        2.5f, 0.15f,
    };

    m_attacks[static_cast<int>(AttackID::Boss_Roar)] =
    {
        PlayerHitReactionType::KnockBack,
        BossHitReactionType::Hitback4,
        1,0,
        11.0f,5.0f,6.0f,
       0.1f, 0.2f,
        2.5f, 0.15f,
    };
}

const AttackData* AttackDatabase::Get(AttackID id) const
{
    size_t index = static_cast<size_t>(id);
    if (index >= m_attacks.size()) return nullptr;
    return &m_attacks[index];
}