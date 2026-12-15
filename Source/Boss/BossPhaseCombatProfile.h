#pragma once
#include "Character/AttackDatabase.h"
#include <array>
#include <cstddef>
#include <vector>

namespace BossPhaseTurning
{
    struct AreaEcho
    {
        float delaySeconds = 0.45f; 
        float radiusScale = 1.15f; 
        float visualScale = 1.5f;
        bool cancelOnAttackEnd = false;
    };

    struct Funnel
    {
        int count = 10;
        float gatherInterval = 0.20f;
    };

    struct Attack
    {
        float animationRate = 1.0f;
        float attackIntervalScale = 1.0f;
        float cooldownScale = 1.0f;
        float maxDistance = 1.0f;
        std::vector<AreaEcho> echoes;
        Funnel funnel;
    };

    struct Phase
    {

        std::array<Attack, static_cast<std::size_t>(AttackID::Count)> attacks{};

        Attack& Get(AttackID id)
        {
            return attacks.at(static_cast<std::size_t>(id));
        }
        const Attack& Get(AttackID id) const
        {
            return attacks.at(static_cast<std::size_t>(id));
        }
    };

    using Profiles = std::array<Phase, 2>;

    inline Profiles MakeProfiles()
    {
        Profiles profiles{}; 
        Phase& second = profiles[1];

        for (const AttackID id : {
            AttackID::Boss_RightHandAttack,
                AttackID::Boss_RightHandAttack2,
                AttackID::Boss_LeftHandAttack1,
                AttackID::Boss_LeftHandAttack2,
                AttackID::Boss_LeftHandAttack3,
                AttackID::Boss_LeftLegAttack,
                AttackID::Boss_LeftFootShock,
              })
        {
            second.Get(id).attackIntervalScale = 0.70f;
            second.Get(id).cooldownScale = 0.85f;
        }

        for (const AttackID id : {
            AttackID::Boss_RightHandAttack,
            AttackID::Boss_RightHandAttack2,
                AttackID::Boss_LeftHandAttack2,
                AttackID::Boss_LeftHandAttack3,
                AttackID::Boss_LeftLegAttack })
        {
            second.Get(id).animationRate = 1.20f;
        }

        for (const AttackID id : { AttackID::Boss_LeftHandAttack1, AttackID::Boss_LeftFootShock, })
            second.Get(id).animationRate = 0.80f;

        second.Get(AttackID::Boss_JumpAttack).maxDistance = 5.0f;
        second.Get(AttackID::Boss_RightHandAttack).maxDistance = 3.0f;

        // 地面叩き攻撃に追加する拡散攻撃
        auto& foot = second.Get(AttackID::Boss_LeftFootShock);
        foot.echoes.push_back({
            1.0f,   // 0.45 秒遅延
            1.5f,    // 範囲の倍率
            1.5f,
            false
            });

        return profiles;
    }

    inline const Phase& Select(const Profiles& profiles, bool phaseTwo)
    {
        return profiles[phaseTwo ? 1 : 0];
    }
}
