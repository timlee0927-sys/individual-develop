#include "BossAI.h"
#include <cstdlib>
#include<imgui.h>
#include "System/Graphics.h"
#include <algorithm>

inline float RandomFloat(float min, float max)
{
    const float t =
        static_cast<float>(rand()) /
        static_cast<float>(RAND_MAX);

    return min + t * (max - min);
}

const  BossAI::BossAIActionCandidate* BossAI::FindCandidateByIntent(BossIntent intent) const
{
    for (const auto& c : candidates)
    {
        if (c.intent == intent)
            return &c;
    }
    return nullptr;   
}

const char* BossAI::IntentToString(BossIntent intent)
{
    switch (intent)
    {
        case BossIntent::Idle:                  return "Idle";
        case BossIntent::Walk:                  return "Walk";
        case BossIntent::Walkforward:           return "Walkforward";
        case BossIntent::Walkback:              return "Walkback";
        case BossIntent::Run:                   return "Run";
        case BossIntent::RightHandAttack:       return "RightHandAttack";
        case BossIntent::RightHandAttack2:      return "RightHandAttack2";
        case BossIntent::LeftHandAttack1:       return "LeftHandAttack1";
        case BossIntent::LeftHandAttack2:       return "LeftHandAttack2";
        case BossIntent::LeftHandAttack3:       return "LeftHandAttack3";
        case BossIntent::LegAttack:             return "LegAttack";
        case BossIntent::LeftFootShock:         return "LeftFootShock";
        case BossIntent::JumpStart:             return "JumpAttack";
        case BossIntent::JumpFly:               return "JumpFly";
        case BossIntent::JumpAttack:            return "JumpAttack";
        case BossIntent::Hitback1:              return "Hitback1";
        case BossIntent::Hitback4:              return "Hitback4";
        case BossIntent::Roar:                  return "Roar";
        case BossIntent::Stun:                  return "Stun";
        case BossIntent::Death:                 return "Death";
    }
}


float BossAI::GetEffectiveCooldown(const BossAIActionCandidate& candidate, const BossAIContext& context) const
{
    const float scale = context.attackProfile ?
        context.attackProfile->Get(candidate.attackID).cooldownScale : 1.0f;
    return candidate.cooldown * scale;
}

float BossAI::GetEffectiveAttackInterval(const BossAIActionCandidate& candidate, const BossAIContext& context) const
{
    const float scale = context.attackProfile ?
        context.attackProfile->Get(candidate.attackID).attackIntervalScale : 1.0f;
    return candidate.attackInterval * scale;
}

float BossAI::GetEffectiveMaxDistance(const BossAIActionCandidate& candidate, const BossAIContext& context) const
{
    const float scale = context.attackProfile ?
        context.attackProfile->Get(candidate.attackID).maxDistance : 1.0f;
    return candidate.maxDistance * scale;
}

void BossAI::Configure()
{

    candidates.clear();

    // 蹴り
    candidates.push_back({
        .intent = BossIntent::LegAttack,
         .attackID = AttackID::Boss_LeftLegAttack,
        .baseWeight = 1.5f,
        .minDistance = 0.0f,
        .maxDistance = 1.1f,
        .cooldown = 3.0f,
        .attackInterval = 0.3f,

         .angleRanges =
    {
        { -53.0f,  165.0f },   // 前方
        { -180.0f, -165.0f }, // 左後方
        { 150.0f, 180.0f },   // 右後方
    },

        .lastUsedTime = -99999.0f,
        .repositionCost = 1.5f,
        .maxConsecutiveUses = 2,

        .distanceBoneName = "ball_l",
        });

    // 地面を叩く
    candidates.push_back({
        .intent = BossIntent::LeftFootShock,
         .attackID = AttackID::Boss_LeftFootShock,
        .baseWeight = 1.2f,
        .minDistance = 0.0f,
        .maxDistance = 1.1f,
        .cooldown = 5.0f,
        .attackInterval = 0.5f,

         .angleRanges =
    {
        { -180.0f,  180.0f },   
    },

        .lastUsedTime = -99999.0f,
        .repositionCost = 1.5f,
        .distanceBoneName = "ball_l",
        });

    //JumpAttack
    candidates.push_back({
        .intent = BossIntent::JumpStart,
         .attackID = AttackID::Boss_JumpAttack,
        .baseWeight = 1.2f,
        .minDistance = 0.0f,
        .maxDistance = 1.5f,
        .cooldown = 10.0f,
        .attackInterval = 0.5f,

         .angleRanges =
    {
        { -180.0f,  180.0f },
    },

        .lastUsedTime = 20.0f,
        .repositionCost = 1.5f,
        });

    // 近距離での右手の強打
    candidates.push_back({
        .intent = BossIntent::RightHandAttack,
         .attackID = AttackID::Boss_RightHandAttack,
        .baseWeight = 1.2f,
        .minDistance = 0.0f,
        .maxDistance = 2.0f,
        .cooldown = 30.0f,
        .attackInterval = 1.0f,
        .isHeavyAttack = true,
         .angleRanges =
        { { -90.0f,  90.0f }, },

        .lastUsedTime = 10.0f,
        .repositionCost = 1.5f,
        });

    candidates.push_back({
        .intent = BossIntent::RightHandAttack2,
        .attackID = AttackID::Boss_RightHandAttack2,
        .baseWeight = 1.5f,
        .minDistance = 0.6f,
        .maxDistance = 1.7f,
        .cooldown = 3.0f,
        .attackInterval = 0.15f,
         .angleRanges =
        { { -180.0f,  45.0f }, },

        .lastUsedTime = -99999.0f,
        .repositionCost = 1.5f,
        .maxConsecutiveUses = 2,

        });

    // 左手で左側を攻撃（大きく前進）
    candidates.push_back({
       .intent = BossIntent::LeftHandAttack1,
        .attackID = AttackID::Boss_LeftHandAttack1,
       .baseWeight = 1.0f,
       .minDistance = 0.0f,
       .maxDistance = 2.6f,
       .cooldown = 2.0f,
       .attackInterval = 0.4f,

        .angleRanges =
    {
        { -30.0f,  130.0f },
    },

       .lastUsedTime = -99999.0f,
       .repositionCost = 1.5f,
        });

    // 左手で左側を攻撃（地面を攻撃）
    candidates.push_back({
       .intent = BossIntent::LeftHandAttack2,
        .attackID = AttackID::Boss_LeftHandAttack2,
       .baseWeight = 2.0f,
       .minDistance = 0.5f,
       .maxDistance = 1.3f,
       .cooldown = 2.0f,
       .attackInterval = 0.3f,

        .angleRanges =
    {
        { -120.0f,  130.0f },
    },

       .lastUsedTime = -99999.0f,
       .repositionCost = 1.5f,
        .maxConsecutiveUses = 2,
        });

    // 左手で右側を攻撃（前方）
    candidates.push_back({
       .intent = BossIntent::LeftHandAttack3,
        .attackID = AttackID::Boss_LeftHandAttack3,
       .baseWeight = 2.0f,
       .minDistance = 0.7f,
       .maxDistance = 1.5f,
       .cooldown = 2.0f,
        .attackInterval = 0.4f,
        .angleRanges =
    {
        { -105.0f,  160.0f },
    },
       
       .lastUsedTime = -99999.0f,
       .repositionCost = 1.5f,
        .maxConsecutiveUses = 2,
        });


    SetCombo();

    ResetRuntimeState();

    //debug
    ShapeRenderer* shapeRenderer = Graphics::Instance().GetShapeRenderer();
    for (auto& c : candidates)
    {
        c.sectorMeshIds.clear();
        for (const auto& range : c.angleRanges)
        {
            int meshId = shapeRenderer->CreateSolidSectorMesh(
                    Graphics::Instance().GetDevice(),
                    c.minDistance,c.maxDistance,
                    range.minAngle * DirectX::XM_PI / 180.0f,
                    range.maxAngle * DirectX::XM_PI / 180.0f,
                    0.01f);

            c.sectorMeshIds.push_back(meshId);
        }
    }
}

void BossAI::SetCombo()
{
    auto setupCombo = [this](BossIntent intent, const char* actionName, std::vector<ComboLink> followUps,
        float endWeight = 1.0f, bool canStartCombo = true)
        {
            for (auto& candidate : candidates)
            {
                if (candidate.intent != intent)
                    continue;

                candidate.actionName = actionName;
                candidate.followUps = std::move(followUps);
                candidate.comboEndWeight = endWeight;
                candidate.canStartCombo = canStartCombo;
                return;
            }
        };

    setupCombo(BossIntent::RightHandAttack2, "RightHandAttack2",
        {
            { BossIntent::LeftHandAttack1, 1.0f },
        },
        0.0f);

    setupCombo(BossIntent::LeftHandAttack1, "LeftHandAttack1",
        {}, 1.0f, false);

    setupCombo(BossIntent::LeftHandAttack2, "LeftHandAttack2",
        {
             { BossIntent::RightHandAttack2, 1.1f },
             { BossIntent::LeftHandAttack1, 1.0f },
        }, 0.0f);

    setupCombo(BossIntent::LeftHandAttack3, "LeftHandAttack3",
        {
            { BossIntent::RightHandAttack2, 1.1f },
            { BossIntent::LeftHandAttack1, 1.0f },
        }, 0.0f);

    setupCombo(BossIntent::JumpStart, "JumpStart",
        {
            { BossIntent::JumpStart, 1.0f },
        }, 0.0f);
}

BossAI::BossAIEvaluation BossAI::EvaluateCandidates(const BossAIContext& context) const
{
    BossAIEvaluation eval;

    for (const auto& c : candidates)
    {
        if (!c.canStartCombo || !c.isEnabled || IsRepeatBlocked(c) ||
            context.currentTime < c.repositionRetryAfter)
            continue;

        const bool cooldownOk = (context.currentTime - c.lastUsedTime >= GetEffectiveCooldown(c, context));
        if (!cooldownOk) continue;

        const float distance = GetDistanceToPlayer(c, context);
        const float maxDistance = GetEffectiveMaxDistance(c, context);
        if (maxDistance < c.minDistance)
            continue;
        const float range = maxDistance - c.minDistance;
        const float margin = (std::min)(0.15f, range * 0.25f);

        const float targetDistance = 
            std::clamp(distance,c.minDistance + margin, maxDistance - margin);

        const float travelDistance = fabsf(distance - targetDistance);
        const float distPenalty = 1.0f / (1.0f + travelDistance * c.repositionCost);

        float distFactor = 1.0f;

        const float angle = GetAngleToPlayer(c, context);
        const float angleGap = GetAngleGap(angle, c);
        const float anglePenalty = 1.0f / (1.0f + angleGap / 45.0f);

        const float effectiveWeight = c.baseWeight * distPenalty * anglePenalty * distFactor;

        if (effectiveWeight < 0.01f)
            continue;

        eval.reachable.push_back(const_cast<BossAIActionCandidate*>(&c));
        eval.effectiveWeights.push_back(effectiveWeight);
        eval.targetDistances.push_back(targetDistance);
    }

    return eval;
}

bool BossAI::CanStartAttackNow(const BossAIActionCandidate& c, const BossAIContext& context) const
{
    if (!c.canStartCombo || !c.isEnabled || IsRepeatBlocked(c) || c.baseWeight <= 0.0f)
        return false;
    if (context.currentTime - c.lastUsedTime < GetEffectiveCooldown(c, context))
        return false;
    const float distance = GetDistanceToPlayer(c, context);
    return distance >= c.minDistance && distance <= GetEffectiveMaxDistance(c, context) &&
        IsAngleInRange(GetAngleToPlayer(c, context), c);
}

bool BossAI::IsRepeatBlocked(const BossAIActionCandidate& candidate) const
{
    // 0 = 制限なし
    if (candidate.maxConsecutiveUses <= 0)
        return false;

    return m_lastAttackIntent == candidate.intent &&
        m_consecutiveAttackCount >= candidate.maxConsecutiveUses;
}

void BossAI::RecordAttack(BossIntent intent)
{
    if (m_lastAttackIntent == intent)
    {
        ++m_consecutiveAttackCount;
    }
    else
    {
        m_lastAttackIntent = intent;
        m_consecutiveAttackCount = 1;
    }
}

DirectX::XMFLOAT3 BossAI::GetReferencePosition(const BossAIActionCandidate& candidate,const BossAIContext& context) const
{
    // Bone の指定なし
    if (candidate.distanceBoneName.empty())
        return context.bossPosition;

    // Bone の指定あり
    if (!context.getBonePosition)
        return context.bossPosition;

    // 指定した Bone を使用
    return context.getBonePosition(candidate.distanceBoneName);
}

float BossAI::GetDistanceToPlayer(const BossAIActionCandidate& candidate,const BossAIContext& context) const
{
    const DirectX::XMFLOAT3 referencePosition = GetReferencePosition(candidate, context);
    const float dx = context.playerPosition.x - referencePosition.x;
    const float dz = context.playerPosition.z - referencePosition.z;

    return std::sqrtf(dx * dx +dz * dz);
}

float BossAI::GetAngleToPlayer(const BossAIActionCandidate& candidate,const BossAIContext& context) const
{
    // Bone の指定がなければ、元の Body angle を使う
    if (candidate.distanceBoneName.empty())
        return context.angleToPlayer;

    // Bone Forward callback がない
    if (!context.getBoneForward)
        return context.angleToPlayer;

    DirectX::XMFLOAT3 bonePosition = GetReferencePosition(candidate, context);
    DirectX::XMFLOAT3 forward = context.getBoneForward(candidate.distanceBoneName);

    DirectX::XMFLOAT3 toPlayer =
    {
        context.playerPosition.x - bonePosition.x,
        0.0f,
        context.playerPosition.z - bonePosition.z
    };

    const float length = std::sqrtf(toPlayer.x * toPlayer.x + toPlayer.z * toPlayer.z);

    if (length <= 0.0001f)
        return 0.0f;

    toPlayer.x /= length;
    toPlayer.z /= length;

    const float forwardLength = std::sqrtf(forward.x * forward.x + forward.z * forward.z);

    if (forwardLength <= 0.0001f)
        return context.angleToPlayer;

    forward.x /= forwardLength;
    forward.z /= forwardLength;

    const float dot = forward.x * toPlayer.x + forward.z * toPlayer.z;
    const float cross = forward.x * toPlayer.z - forward.z * toPlayer.x;
    float angle = DirectX::XMConvertToDegrees(std::atan2f(cross, dot));

    return angle;
}

const std::string& BossAI::GetRepositionDistanceBoneName() const
{
    const BossAIActionCandidate* pending = FindCandidateByIntent(m_pendingIntent);

    static const std::string empty;

    if (!pending)
        return empty;

    return pending->distanceBoneName;
}

bool BossAI::IsAngleInRange(float angle,const BossAIActionCandidate& candidate) const
{
    for (const auto& range : candidate.angleRanges)
    {
        if (angle >= range.minAngle && angle <= range.maxAngle)
        {
            return true;
        }
    }

    return false;
}

float BossAI::GetAngleGap(float angle, const BossAIActionCandidate& candidate) const
{
    float minGap = 180.0f;

    for (const auto& range : candidate.angleRanges)
    {
        if (angle >= range.minAngle && angle <= range.maxAngle)
            return 0.0f;

        const float gapToMin = std::fabs(std::remainder(angle - range.minAngle, 360.0f));
        const float gapToMax = std::fabs(std::remainder(angle - range.maxAngle, 360.0f));
        minGap = (std::min)(minGap,(std::min)(gapToMin, gapToMax));
    }
    return minGap;
}

BossIntent BossAI::Decide(const BossAIContext& context, float elapsedTime)
{
    // 攻撃中は現在の攻撃を続ける
    if (m_IsAttacking) return m_CurrentIntent;

    // 攻撃後の待ち時間
    if (m_attackIntervalTimer > 0.0f)
    {
        m_attackIntervalTimer = (std::max)(0.0f, m_attackIntervalTimer - elapsedTime);

        constexpr float approachDistance = 2.2f;

        tacticalReposition.isRepositioning = false;
        m_pendingIntent = BossIntent::Idle;

        m_CurrentIntent = context.distanceToPlayer > approachDistance ? BossIntent::Walk : BossIntent::Idle;

        return m_CurrentIntent;
    }

    // 追跡距離を超過
    if (context.distanceToPlayer > m_chaseDistance)
    {
        if (tacticalReposition.isRepositioning)
            tacticalReposition.LastCancelReason = "Outside chase distance";
        tacticalReposition.isRepositioning = false;
        m_pendingIntent = BossIntent::Idle;
        m_CurrentIntent = BossIntent::Walk;
        return m_CurrentIntent;
    }

    // 共通処理: 攻撃の予備動作を開始
    auto startAttack = [&](BossAIActionCandidate& chosen) -> BossIntent
        {
            if (chosen.intent != BossIntent::JumpStart)
                chosen.lastUsedTime = context.currentTime;
            RecordAttack(chosen.intent);

            m_CurrentIntent = chosen.intent;
            m_IsAttacking = true;

            tacticalReposition.isRepositioning = false;
            m_pendingIntent = BossIntent::Idle;

            m_attackIntervalTimer = GetEffectiveAttackInterval(chosen, context);

            comboParms.comboHits = 1;
            comboParms.comboChecked = false;

            return m_CurrentIntent;
        };

    // 共通処理: Weight に基づいて index をランダムに選択
    auto pickWeighted = [](const std::vector<float>& weights) -> size_t
        {
            float total = 0.0f;

            for (float w : weights)
                total += (std::max)(0.0f, w);

            float roll = RandomFloat(0.0f, total);

            for (size_t i = 0; i < weights.size(); ++i)
            {
                roll -= (std::max)(0.0f, weights[i]);

                if (roll <= 0.0f)
                    return i;
            }

            return weights.size() - 1;
        };

    // Step 1: 選択済みの Reposition 目標を優先して完了する
    const auto distanceGap = [&](const BossAIActionCandidate& candidate, float distance)
    {
        return (std::max)({ 0.0f, candidate.minDistance - distance,
            distance - GetEffectiveMaxDistance(candidate, context) });
    };

    const auto beginReposition = [&](const BossAIActionCandidate& target, float targetDistance, bool hadReadyAttack)
    {
        m_pendingIntent = target.intent;
        tacticalReposition.isRepositioning = true;
        tacticalReposition.repositionTargetDistance = targetDistance;
        tacticalReposition.StartTime = context.currentTime;
        tacticalReposition.InitialDistanceGap = distanceGap(target, GetDistanceToPlayer(target, context));
        tacticalReposition.InitialAngleGap = GetAngleGap(GetAngleToPlayer(target, context), target);
        tacticalReposition.HadReadyAttack = hadReadyAttack;
        m_CurrentIntent = BossIntent::Walk;
        return m_CurrentIntent;
    };

    bool cancelledReposition = false;
    if (tacticalReposition.isRepositioning)
    {
        auto pending = std::find_if(candidates.begin(), candidates.end(), [&](const auto& c)
        {
            return c.intent == m_pendingIntent;
        });

        const char* reason = nullptr;
        if (pending == candidates.end() || !pending->isEnabled || !pending->canStartCombo ||
            IsRepeatBlocked(*pending) || pending->baseWeight <= 0.0f ||
            GetEffectiveMaxDistance(*pending, context) < pending->minDistance)
        {
            reason = "Pending attack unavailable";
        }
        else if (CanStartAttackNow(*pending, context))
        {
            return startAttack(*pending);
        }
        else
        {
            const float age = context.currentTime - tacticalReposition.StartTime;
            if (age >= tacticalReposition.Timeout)
            {
                reason = "Timeout";
            }
            else if (age >= tacticalReposition.MinCommitTime)
            {
                const float gap = distanceGap(*pending, GetDistanceToPlayer(*pending, context));
                const float angleGap = GetAngleGap(GetAngleToPlayer(*pending, context), *pending);
                if (gap > tacticalReposition.InitialDistanceGap + tacticalReposition.DistanceLossMargin)
                    reason = "Range changed";
                else if (angleGap > tacticalReposition.InitialAngleGap + tacticalReposition.AngleLossMargin)
                    reason = "Angle lost";
                else if (!tacticalReposition.HadReadyAttack &&
                    std::any_of(candidates.begin(), candidates.end(), [&](const auto& c)
                    {
                        return CanStartAttackNow(c, context);
                    }))
                    reason = "Direct attack available";
            }
        }

        if (!reason)
        {
            m_CurrentIntent = BossIntent::Walk;
            return m_CurrentIntent;
        }

        if (pending != candidates.end())
            pending->repositionRetryAfter = context.currentTime + tacticalReposition.RetryDelay;
        tacticalReposition.LastCancelReason = reason;
        tacticalReposition.isRepositioning = false;
        m_pendingIntent = BossIntent::Idle;
        cancelledReposition = true;
    }

    std::vector<BossAIActionCandidate*> readyCandidates;
    std::vector<float> readyWeights;

    for (auto& c : candidates)
    {
        if (CanStartAttackNow(c, context))
        {
            readyCandidates.push_back(&c);
            readyWeights.push_back(c.baseWeight);
        }
    }

    // Step 3：Tactical Reposition
    if (!readyCandidates.empty())
    {
        const bool tryTactical = !cancelledReposition &&
            RandomFloat(0.0f, 1.0f) < tacticalReposition.Chance;

        if (tryTactical)
        {
            BossAIEvaluation eval = EvaluateCandidates(context);

            std::vector<size_t> tacticalIndices;
            std::vector<float> tacticalWeights;

            for (size_t i = 0; i < eval.reachable.size(); ++i)
            {
                const auto* c = eval.reachable[i];

                const float distance = GetDistanceToPlayer(*c, context);

                const float maxDistance =GetEffectiveMaxDistance(*c, context);
                const float distanceGap = (std::max)(0.0f,
                        (std::max)(c->minDistance - distance,distance - maxDistance));

                if (distanceGap <tacticalReposition.MinTravel || distanceGap > tacticalReposition.MaxTravel)
                    continue;

                const float angle = GetAngleToPlayer(*c, context);

                // 距離だけを処理
                if (!IsAngleInRange(angle, *c))
                    continue;

                tacticalIndices.push_back(i);
                tacticalWeights.push_back(eval.effectiveWeights[i]);
            }

            if (!tacticalIndices.empty())
            {
                const size_t selected = pickWeighted(tacticalWeights);
                const size_t evalIndex = tacticalIndices[selected];

                BossAIActionCandidate* target = eval.reachable[evalIndex];

                return beginReposition(*target, eval.targetDistances[evalIndex], true);
            }
        }

        // Tactical が選択されていなければ、通常どおりすぐに攻撃
        const size_t selected = pickWeighted(readyWeights);
        return startAttack(*readyCandidates[selected]);
    }

    // Step 4: すぐに使える攻撃がなければ Reposition
    BossAIEvaluation eval = EvaluateCandidates(context);

    if (eval.reachable.empty())
    {
        m_CurrentIntent = BossIntent::Walk;
        return m_CurrentIntent;
    }

    const size_t selected = pickWeighted(eval.effectiveWeights);

    BossAIActionCandidate* target = eval.reachable[selected];

    return beginReposition(*target, eval.targetDistances[selected], false);
}

bool BossAI::StartCombo(const BossAIContext& context,const std::function<bool(const std::string&)>& playAction)
{
    if (!m_IsAttacking || comboParms.comboChecked || !playAction)
        return false;

    // 今回の判定に失敗したら、元の攻撃後動作を終え、プレイヤーが範囲内に入るのを待たない。
    comboParms.comboChecked = true;

    if (comboParms.comboHits >= comboParms.maxComboHits)
        return false;

    const auto* current = FindCandidateByIntent(m_CurrentIntent);

    if (!current)
        return false;

    struct Option
    {
        BossAIActionCandidate* move;
        float weight;
    };

    std::vector<Option> options;

    const float endWeight = (std::max)(0.0f, current->comboEndWeight);
    float totalWeight = endWeight;

    for (const auto& link : current->followUps)
    {
        if (link.weight <= 0.0f)
            continue;

        auto found = std::find_if(candidates.begin(),candidates.end(),
            [&](const BossAIActionCandidate& candidate)
            {
                return candidate.intent == link.next;
            });

        if (found == candidates.end())
            continue;

        auto& next = *found;

        if (next.actionName.empty())
            continue;

        const float distance = GetDistanceToPlayer(next, context);
        const float angle = GetAngleToPlayer(next, context);
        const float minDistance = link.overrideDistance ? link.minDistance : next.minDistance;
        const float maxDistance = link.overrideDistance ? link.maxDistance : GetEffectiveMaxDistance(next, context);

        const bool distanceOK = distance >= minDistance && distance <= maxDistance;
        const bool angleOK = IsAngleInRange(angle, next);
        const bool jumpFollowUp =
            current->intent == BossIntent::JumpStart &&
            next.intent == BossIntent::JumpStart;

        if (jumpFollowUp && 
            (!comboParms.jumpChainActive || comboParms.jumpChainCount >=comboParms.jumpMaxChainCount))
            continue;

        const bool cooldownOK = jumpFollowUp ||
            context.currentTime - next.lastUsedTime >= GetEffectiveCooldown(next, context);

        if (!distanceOK || !angleOK || !cooldownOK || !next.isEnabled)
            continue;

        options.push_back({ &next, link.weight });
        totalWeight += link.weight;
    }

    if (options.empty())
        return false;

    float roll = RandomFloat(0.0f, totalWeight);

    if (roll < endWeight)
        return false;

    roll -= endWeight;

    BossAIActionCandidate* chosen = options.back().move;

    for (const auto& option : options)
    {
        roll -= option.weight;

        if (roll <= 0.0f)
        {
            chosen = option.move;
            break;
        }
    }

    const int nextHitCount = comboParms.comboHits + 1;

    // アニメーションの切り替えに成功した場合のみ、AI の状態を確定する。
    if (!playAction(chosen->actionName))
        return false;

    if (chosen->intent != BossIntent::JumpStart)
        chosen->lastUsedTime = context.currentTime;

    m_CurrentIntent = chosen->intent;
    m_IsAttacking = true;
    tacticalReposition.isRepositioning = false;

    comboParms.comboHits = nextHitCount;
    comboParms.comboChecked = false;

    // 一連の攻撃が終わった後、最後の攻撃の後の待ち時間を使う。
    m_attackIntervalTimer = GetEffectiveAttackInterval(*chosen, context);

    return true;
}

void BossAI::NotifyJumpAttackStarted()
{
    if (!comboParms.jumpChainActive)
        comboParms.jumpChainCount = 0;

    comboParms.jumpChainActive = true;
    ++comboParms.jumpChainCount;
}

void BossAI::NotifyJumpAttackFinished(float currentTime)
{
    if (!comboParms.jumpChainActive)
        return;

    for (auto& candidate : candidates)
    {
        if (candidate.intent == BossIntent::JumpStart)
        {
            candidate.lastUsedTime = currentTime;
            break;
        }
    }

    comboParms.jumpChainActive = false;
    comboParms.jumpChainCount = 0;
}

void BossAI::ResetRuntimeState()
{
    m_CurrentIntent = m_pendingIntent = m_lastAttackIntent = BossIntent::Idle;
    m_consecutiveAttackCount = 0;

    m_IsAttacking = false;
    comboParms.jumpChainActive = false;
    comboParms.jumpChainCount = 0;

    tacticalReposition.isRepositioning = false;
    tacticalReposition.repositionTargetDistance = 1.0f;

    m_attackIntervalTimer = 0.0f;

    comboParms = ComboParms{};
    tacticalReposition = TacticalReposition{};
    for (auto& c : candidates) c.repositionRetryAfter = 0.0f;
}

void BossAI::DrawDebugGUI(const BossAIContext& context)
{
    // AI Status
    if (ImGui::TreeNode("AI Status"))
    {
        ImGui::Text("Current : %s", IntentToString(m_CurrentIntent));
        ImGui::Text("Distance: %.2f  Angle: %.1f", context.distanceToPlayer, context.angleToPlayer);
        ImGui::Text("Attacking: %s", m_IsAttacking ? "Yes" : "No");
        ImGui::Text("Repositioning: %s", tacticalReposition.isRepositioning ? "Yes" : "No");
        ImGui::Text("Pending: %s", IntentToString(m_pendingIntent));
        ImGui::Text("Last reposition cancel: %s", tacticalReposition.LastCancelReason);
        ImGui::Text("Target Distance: %.2f", tacticalReposition.repositionTargetDistance);
        ImGui::Text("Last Start: %s  Repeat: %d", IntentToString(m_lastAttackIntent),
            m_consecutiveAttackCount);
        ImGui::DragFloat("ChaseDis", &m_chaseDistance, 0.01f, 0.1f, 12.0f);
        ImGui::TreePop();
    }

    // Tactical Reposition
    if (ImGui::TreeNode("Tactical Reposition"))
    {
        ImGui::SliderFloat("Chance", &tacticalReposition.Chance, 0.0f, 1.0f, "%.2f");
        ImGui::DragFloat("Min Travel", &tacticalReposition.MinTravel, 0.01f, 0.1f, 3.0f);
        ImGui::DragFloat("Max Travel", &tacticalReposition.MaxTravel, 0.01f, 0.1f, 3.0f);
        ImGui::DragFloat("Timeout", &tacticalReposition.Timeout, 0.1f, 0.5f, 10.0f);
        ImGui::DragFloat("Min Commit", &tacticalReposition.MinCommitTime, 0.01f, 0.0f, 0.5f);
        ImGui::DragFloat("Distance Loss Margin", &tacticalReposition.DistanceLossMargin, 0.05f, 0.05f, 3.0f);
        ImGui::DragFloat("Angle Loss Margin", &tacticalReposition.AngleLossMargin, 1.0f, 5.0f, 90.0f);
        ImGui::TreePop();
    }

    if (candidates.empty())
        return;

    static int selectedIndex = 0;

    if (selectedIndex < 0 || selectedIndex >= static_cast<int>(candidates.size()))
        selectedIndex = 0;

    // Calculate Direct Attack Weights
    std::vector<float> weights(candidates.size(), 0.0f);
    float totalWeight = 0.0f;

    for (size_t i = 0; i < candidates.size(); ++i)
    {
        const auto& c = candidates[i];

        if (!c.isEnabled || !c.canStartCombo || IsRepeatBlocked(c))
            continue;

        const float dist = GetDistanceToPlayer(c, context);
        const float angle = GetAngleToPlayer(c, context);

        const bool distanceOK = dist >= c.minDistance && dist <= GetEffectiveMaxDistance(c, context);
        const bool angleOK = IsAngleInRange(angle, c);
        const bool cooldownOK = context.currentTime - c.lastUsedTime >= GetEffectiveCooldown(c, context);

        if (!distanceOK || !angleOK || !cooldownOK)
            continue;

        float weight = c.baseWeight;

        /* if (dist <= 1.0f)
            weight *= c.isHeavyAttack ? 0.2f : 2.0f; */

        weights[i] = (std::max)(0.0f, weight);
        totalWeight += weights[i];
    }
    if (ImGui::TreeNode("Combo"))
    {
        ImGui::DragInt("Normal Attack", &comboParms.maxComboHits, 1.0f, 0.0f, 4.0f);
        ImGui::DragInt("Jump Attack", &comboParms.jumpMaxChainCount, 1.0f, 0.0f, 4.0f);
        ImGui::TreePop();
    }
    // Attack Candidates
    if (ImGui::TreeNode("Attack Candidates"))
    {
        ImGui::BeginChild("CandidateList", ImVec2(0.0f, 240.0f), true);

        ImGui::Columns(4, "CandidateColumns", false);

        ImGui::Text("Attack"); ImGui::NextColumn();
        ImGui::Text("Status"); ImGui::NextColumn();
        ImGui::Text("Chance"); ImGui::NextColumn();
        ImGui::Text("Enable"); ImGui::NextColumn();

        ImGui::Separator();

        for (int i = 0; i < static_cast<int>(candidates.size()); ++i)
        {
            auto& c = candidates[i];

            ImGui::PushID(i);

            const float dist = GetDistanceToPlayer(c, context);
            const float angle = GetAngleToPlayer(c, context);

            const float cdLeft = 
                (std::max)(0.0f, GetEffectiveCooldown(c, context) - (context.currentTime - c.lastUsedTime));

            const bool distanceOK = dist >= c.minDistance && dist <= GetEffectiveMaxDistance(c, context);
            const bool angleOK = IsAngleInRange(angle, c);
            const bool repeatBlocked = IsRepeatBlocked(c);
            const bool ready = weights[i] > 0.0f;

            const char* status = "READY";

            if (!c.isEnabled) status = "Disabled";
            else if (!c.canStartCombo) status = "Combo Only";
            else if (repeatBlocked) status = "Repeat";
            else if (cdLeft > 0.0f) status = "Cooldown";
            else if (!distanceOK) status = "Distance";
            else if (!angleOK) status = "Angle";
            else if (!ready) status = "Weight 0";

            if (ImGui::Selectable(IntentToString(c.intent), selectedIndex == i))
                selectedIndex = i;
            ImGui::NextColumn();

            if (ready)
                ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.3f, 1.0f), "%s", status);
            else
                ImGui::TextDisabled("%s", status);
            ImGui::NextColumn();

            if (ready && totalWeight > 0.0f)
                ImGui::Text("%.1f%%", weights[i] / totalWeight * 100.0f);
            else
                ImGui::TextDisabled("-");
            ImGui::NextColumn();

            ImGui::Checkbox("##Enable", &c.isEnabled);
            ImGui::NextColumn();
            ImGui::PopID();
        }

        ImGui::Columns(1);
        ImGui::EndChild();

        ImGui::TextDisabled("Chance: Direct Attack only");
        ImGui::TreePop();
    }

    // Selected Attack Settings
    if (ImGui::TreeNode("Selected Attack Settings"))
    {
        auto& c = candidates[selectedIndex];

        ImGui::PushID(selectedIndex);
        ImGui::Text("Attack: %s",IntentToString(c.intent));
        ImGui::Separator();

        ImGui::Checkbox("Show Range", &c.renderattackRange);
        ImGui::Checkbox("Heavy Attack", &c.isHeavyAttack);
        ImGui::Checkbox("Can Start Attack", &c.canStartCombo);

        ImGui::DragFloat("Weight", &c.baseWeight,0.05f, 0.0f, 10.0f);
        ImGui::DragFloat("Min Distance", &c.minDistance,0.05f, 0.0f, c.maxDistance);
        ImGui::DragFloat("Max Distance", &c.maxDistance,0.05f, c.minDistance, 30.0f);
        ImGui::DragFloat("Base Cooldown", &c.cooldown,0.1f, 0.0f, 60.0f);
        ImGui::DragFloat("Base Attack Interval", &c.attackInterval,0.05f, 0.0f, 5.0f);
        ImGui::DragFloat("Reposition Cost", &c.repositionCost, 0.1f, 0.0f, 100.0f);
        ImGui::DragInt("Max Consecutive Starts", &c.maxConsecutiveUses, 1.0f, 0, 10);

        ImGui::TextDisabled("0 = Unlimited, Combo attacks are excluded");

        const float cdLeft = (std::max)(0.0f, GetEffectiveCooldown(c, context) - (context.currentTime - c.lastUsedTime));

        ImGui::Text("Cooldown Left: %.2fs", cdLeft);
        ImGui::Text("Effective cooldown: %.2fs", GetEffectiveCooldown(c, context));
        ImGui::Text("Effective interval: %.2fs", GetEffectiveAttackInterval(c, context));
        ImGui::Text("Effective Max Distance: %.2f",GetEffectiveMaxDistance(c, context));

        if (ImGui::Button("Reset Cooldown"))
            c.lastUsedTime = -99999.0f;

        // Angle Ranges
        ImGui::Separator();

        if (ImGui::TreeNode("Angle Ranges"))
        {
            for (int i = 0; i < static_cast<int>(c.angleRanges.size()); ++i)
            {
                ImGui::PushID(i);

                float values[2] = { c.angleRanges[i].minAngle, c.angleRanges[i].maxAngle };

                ImGui::PushItemWidth(170.0f);

                if (ImGui::DragFloat2("##Range", values, 1.0f, -180.0f, 180.0f, "%.0f"))
                {
                    c.angleRanges[i].minAngle = (std::min)(values[0], values[1]);
                    c.angleRanges[i].maxAngle = (std::max)(values[0], values[1]);
                }
                ImGui::PopItemWidth();
                ImGui::SameLine();

                if (ImGui::SmallButton("Remove"))
                {
                    c.angleRanges.erase(c.angleRanges.begin() + i);

                    if (i < static_cast<int>(c.sectorMeshIds.size()))
                        c.sectorMeshIds.erase(c.sectorMeshIds.begin() + i);

                    ImGui::PopID();
                    break;
                }
                ImGui::PopID();
            }

            if (ImGui::Button("Add Angle Range"))
            {
                ShapeRenderer* renderer = Graphics::Instance().GetShapeRenderer();

                if (renderer)
                {
                    const AngleRange range = { -30.0f, 30.0f };

                    const int meshId = renderer->CreateSolidSectorMesh(
                            Graphics::Instance().GetDevice(),
                            c.minDistance,
                            c.maxDistance,
                            range.minAngle * DirectX::XM_PI / 180.0f,
                            range.maxAngle * DirectX::XM_PI / 180.0f,
                            0.01f);

                    c.angleRanges.push_back(range);
                    c.sectorMeshIds.push_back(meshId);
                }
            }
            ImGui::TreePop();
        }
        ImGui::PopID();
        ImGui::TreePop();
    }
}

void BossAI::RenderDebugPrimitive(const RenderContext& rc, ShapeRenderer* renderer,DirectX::XMFLOAT3& position,float rotationY, std::function<DirectX::XMFLOAT3(const std::string&)> getBonePosition)
{
    ID3D11DeviceContext* dc = Graphics::Instance().GetDeviceContext();

    std::vector<DirectX::XMFLOAT3> vertices;

    for (auto& c : candidates)
    {
        DirectX::XMFLOAT3 renderPosition = position;

        if (!c.distanceBoneName.empty() && getBonePosition)
            renderPosition = getBonePosition(c.distanceBoneName);

        for (size_t i = 0; i < c.angleRanges.size(); ++i)
        {
            const auto& range = c.angleRanges[i];

            renderer->UpdateSolidSectorMesh(vertices,c.sectorMeshIds[i],c.minDistance,c.maxDistance,
                range.minAngle * DirectX::XM_PI / 180.0f,
                range.maxAngle * DirectX::XM_PI / 180.0f,
                0.05f);

            if (c.renderattackRange)
            {
                renderer->RenderSolidSector(rc,c.sectorMeshIds[i],renderPosition,rotationY,0.05f,{ 1, 0, 0, 0.3f });
            }
        }
    }
        renderer->Render(dc, rc.view, rc.projection);
}