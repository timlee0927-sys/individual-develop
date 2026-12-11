#pragma once
#include "Character/CombatComponent.h"

namespace CombatHit
{
    inline HitResult BuildResult(const AttackData& attack,const DirectX::XMFLOAT3& hitPosition,
        const DirectX::XMFLOAT3& hitDirection)
    {
        HitResult result{};

        result.playerReactionType = attack.playerReactionType;
        result.damage = attack.damage;
        result.impulseHorizonForce = attack.impulseHorizonForce;
        result.impulseUpForce = attack.impulseUpForce;
        result.KnockBackDistance = attack.KnockBackDistance;
        result.stunPoint = attack.stunPoint;

        result.hitPosition = hitPosition;
        result.hitDirection = hitDirection;

        return result;
    }
}
