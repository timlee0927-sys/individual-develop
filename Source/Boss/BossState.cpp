#include "Boss/Boss.h"
#include "Player/player.h"
#include "Effect/EffectSystem.h"
#include <algorithm>
#include <cmath>

void Boss::UpdatePhase2Appearance(float elapsedTime,bool Phase2)
{
    if (!Body.model)
        return;

    //Voronoi Noise
    m_pbr_data_override.damageAmount = Phase2 ? phase2.damageAmount : 0.0f;
    m_pbr_data_override.crackScale = phase2.crackScale;
    m_pbr_data_override.crackWidth = phase2.crackWidth;
    m_pbr_data_override.damageCoverage = phase2.damageCoverage;
    m_pbr_data_override.damageGlowColor = phase2.damageGlowColor;
    m_pbr_data_override.crackEdgeDarken = phase2.crackEdgeDarken;
    m_pbr_data_override.emissiveStrength = Phase2 ? 10.0f : 1.0f;

    //skin color
    for (auto& material : Body.model->GetMaterials())
    {
        if (material.name == "M_TreeEntAsh_EyeCornea")
        {
            material.baseColor = Phase2
                ? phase2.eyeBaseColor : DirectX::XMFLOAT4{ 0.1f, 0.1f, 0.05f, 0.1f };

            material.emissiveColor = Phase2
                ? phase2.eyeEmissiveColor : DirectX::XMFLOAT3{ 0.0f, 0.0f, 0.0f };
        }
        else
        {
            const float brightness = Phase2 ? phase2.surfaceColor : 1.0f;

            material.baseColor.x = brightness;
            material.baseColor.y = brightness;
            material.baseColor.z = brightness;
        }
    }

    //スキニングメッシュ表面からのパーティクル
    const bool emitBodyDamage = phase2.enable && !deadParms.isDead;
    if (emitBodyDamage)
        m_phase2SurfaceEmitter.Collect(Body.model->GetMeshes(), m_phase2ParticleSources,
            phase2.effectSurfaceOffset);
    else
        m_phase2ParticleSources.clear();
    c_particleRender->UpdatePhase2DamageParticles(elapsedTime, emitBodyDamage, m_phase2ParticleSources);

}

void Boss::UpdateDissolve(float elapsedTime)
{
    if (deadParms.isDead)
    {
        deadParms.dissolveTimer += elapsedTime;
        if (deadParms.dissolveTimer > deadParms.dissolveDuration)
            deadParms.dissolveTimer = deadParms.dissolveDuration;
        
        const float duration = (std::max)(deadParms.dissolveDuration, 0.001f);
        m_pbr_data_override.dissolveThreshold =
            std::clamp(deadParms.dissolveTimer / duration, 0.0f, 1.0f);
    }
}

void Boss::AddStunPoint(float StunPoint)
{
    if (stunParms.isStunned || StunPoint <= 0.0f)
        return;

    stunParms.stunPoint = (std::min)(stunParms.stunPoint + StunPoint,stunParms.maxStunPoint);

    // パリィ成功後は自然回復を一時停止
    stunParms.stunDecayDelay = stunParms.stunRecoverTime;
}

void Boss::UpdateStun(float elapsedTime)
{
    if (m_executionActive)
        return;

    if (stunParms.isStunned)
    {
        stunParms.stunRemaining -= elapsedTime;

        if (stunParms.stunRemaining <= 0.0f)
        {
            stunParms.isStunned = false;

            stunParms.stunRemaining = 0.0f;
        }

        return;
    }

    if (stunParms.stunDecayDelay > 0.0f)
    {
        stunParms.stunDecayDelay = (std::max)(0.0f, stunParms.stunDecayDelay - elapsedTime);
        return;
    }
    stunParms.stunPoint = (std::max)(0.0f, stunParms.stunPoint - stunParms.decaySpeed * elapsedTime);
}

void Boss::EnterStun()
{
    if (stunParms.stunPoint >= stunParms.maxStunPoint)
    {
        stunParms.pendingStun = true;
    }
}

void Boss::OnCounterSuccess(const AttackData& attack)
{
    if (stunParms.isStunned)
        return;

    AddStunPoint(attack.stunPoint);
    ResetAttackState();
    EnterStun();
    // 通常のパリィ成功 -> Hit
    if (attack.bossReactionType == BossHitReactionType::Hitback1)
    {
        input.intent = BossIntent::Hitback1;
    }
    else if (attack.bossReactionType == BossHitReactionType::Hitback4)
    {
        input.intent = BossIntent::Hitback4;

    }
    m_bossAnim.Update(input);
}

bool Boss::CanBeExecuted(const DirectX::XMFLOAT3& playerPosition, float playerYaw)
{
    if (!stunParms.isStunned || m_executionActive || c_combatComp.StatusData.health <= 0)
        return false;

    // 1. Player -> Boss の弱点
    const float dx = stunPoint.position.x - playerPosition.x;
    const float dz = stunPoint.position.z - playerPosition.z;

    const float distanceSq = dx * dx + dz * dz;

    constexpr float executeDistance = 1.0f;

    if (distanceSq > executeDistance * executeDistance || distanceSq < 0.0001f)
        return false;

    const float invDist = 1.0f / sqrtf(distanceSq);

    // 2. Player は Boss の方を向いている必要がある
    const float playerForwardX = sinf(playerYaw);
    const float playerForwardZ = cosf(playerYaw);

    const float playerDot =
        playerForwardX * dx * invDist +
        playerForwardZ * dz * invDist;

    // 左右それぞれ 60 度
    if (playerDot < 0.5f)
        return false;

    // 3. Player は Boss の正面にいる必要がある
    const float toPlayerX = playerPosition.x - Body.position.x;
    const float toPlayerZ = playerPosition.z - Body.position.z;
    const float bossDistanceSq = toPlayerX * toPlayerX + toPlayerZ * toPlayerZ;

    if (bossDistanceSq < 0.0001f)
        return false;

    const float bossInvDist = 1.0f / sqrtf(bossDistanceSq);

    const float bossForwardX = sinf(Body.angle.y);
    const float bossForwardZ = cosf(Body.angle.y);
    const float bossDot = bossForwardX * toPlayerX * bossInvDist + bossForwardZ * toPlayerZ * bossInvDist;

    // Boss の正面から左右それぞれ 60 度
    const float frontDot = 0.5f;

    if (bossDot < frontDot)
        return false;

    return true;
}

void Boss::BeginExecution()
{
    if (m_executionActive)
        return;

    ResetAttackState();

    m_executionActive = true;
    m_executionHitApplied = false;
}

void Boss::ApplyExecutionDamage(int damage)
{
    if (!m_executionActive || m_executionHitApplied)
        return;

    m_executionHitApplied = true;
    HitResult result{};
    result.damage = damage;
    const bool applied = c_combatComp.ApplyDamage(result, [](const HitResult&) {}, []() {});

    if (!applied)
        return;

    c_particleRender->EmitTreeHitImpact(stunPoint.position, {}, {}, TreeHitImpactMode::Burst);
    const auto playerPosition = Player::Instance().GetPosition();
    const DirectX::XMFLOAT3 outward =
    {
        playerPosition.x - Body.position.x,
        0.0f,
        playerPosition.z - Body.position.z

    };
    c_particleRender->EmitExecutionBurst(stunPoint.position, outward);
    EffectSystem::Instance().PostProcess().SetPostProcess("Execution", stunPoint.position);

    if (c_combatComp.StatusData.health <= 0)
    {
        input.intent = BossIntent::Death;
        m_bossAnim.Update(input);
    }
    else
    {
        c_animation.Play("SitDown", AnimationLayer::Base, true);
    }

}

void Boss::FinishExecution()
{
    if (!m_executionActive)
        return;

    m_executionActive = false;

    stunParms.isStunned = false;
    stunParms.pendingStun = false;
    stunParms.stunRemaining = 0.0f;
    stunParms.stunPoint = 0.0f;
    stunParms.stunDecayDelay = 0.0f;

    // Boss がまだ生存している
    if (c_combatComp.StatusData.health > 0)
    {
        c_animation.Play("StandUp", AnimationLayer::Base, true);
    }

}

void Boss::OnDamage(const HitResult& hitResult)
{
    m_bossAnim.PlayAdditiveAction(hitResult.impulseHorizonForce);
    stunParms.stunPoint += hitResult.stunPoint;
    stunParms.stunDecayDelay = stunParms.stunRecoverTime;
    EnterStun();
}

void Boss::OnDead()
{
    ResetAttackState();
}
