#include <imgui.h>
#include <algorithm>
#include <cmath>
#include "BossSpecialAttack.h"
#include "Player/player.h"
#include "Collision/Collision.h"
#include "Effect/EffectSystem.h"
#include "Camera/CameraController.h"
#include "Character/HitResultBuilder.h"
#include "System/AudioManager.h"
void BossSpecialAttack::Initialize(CombatComponent& combat, ParticleRender& particles)
{
    m_combat = &combat;
    m_particles = &particles;
    StopAllAreas();
    m_energyBeamHits.clear();
    m_energyBeamHitParams = EnergyBeamHitParams{};

    ConfigureAreaAttacks();
    PublishBeamDebug();
}

void BossSpecialAttack::ConfigureAreaAttacks()
{
    m_areaAttacks.clear();

    auto& explosion = m_areaAttacks["RightHandAttack"];
    explosion.Event = "Explosion";
    explosion.Bone = "pinky_01_r";
    explosion.ProjectToGround = true;
    explosion.WorldOffset.y = 0.05f;
    explosion.DamageAttackID = AttackID::Boss_RightHandExplosion;
    explosion.Visual = AreaVisual::Explosion;
    explosion.Hitbox.Shape = AreaHitboxShape::Sphere;
    explosion.Hitbox.StartRadius = 0.9f;
    explosion.Hitbox.EndRadius = 3.0f;
    explosion.Hitbox.Duration = 1.0f;
    explosion.Hitbox.ShareNormalHit = false;

    auto& foot = m_areaAttacks["LeftFootShock"];
    foot.Event = "Particle";
    foot.Bone = "ball_l";
    foot.ProjectToGround = true;
    foot.Visual = AreaVisual::GroundSlam;
    foot.Hitbox.Shape = AreaHitboxShape::GroundCircle;
    foot.Hitbox.StartRadius = foot.Hitbox.EndRadius = 2.0f;
    foot.Hitbox.Duration = 0.12f;
    foot.Hitbox.MinHeight = -0.15f;
    foot.Hitbox.MaxHeight = 0.35f;
    foot.Hitbox.ShareNormalHit = true;

    auto& jumpAttack = m_areaAttacks["JumpAttack"];
    jumpAttack.Event = "";
    jumpAttack.Bone = "";
    jumpAttack.ProjectToGround = false;
    jumpAttack.DamageAttackID = AttackID::Boss_JumpAttack;
    jumpAttack.Visual = AreaVisual::JumpAttack;
    jumpAttack.Hitbox.Shape = AreaHitboxShape::GroundCircle;
    jumpAttack.Hitbox.StartRadius = jumpAttack.Hitbox.EndRadius = 4.0f;
    jumpAttack.Hitbox.Duration = 0.18f;
    jumpAttack.Hitbox.MinHeight = -0.2f;
    jumpAttack.Hitbox.MaxHeight = 0.5f;
    jumpAttack.Hitbox.ShareNormalHit = true;
    jumpAttack.CancelOnAttackEnd = false;
    jumpAttack.HitboxName = "JumpAttack";

    auto& Roar = m_areaAttacks["Roar"];
    Roar.Event = "";
    Roar.Bone = "jaw";
    Roar.ProjectToGround = true;
    Roar.DamageAttackID = AttackID::Boss_Roar;
    Roar.Visual = AreaVisual::None;
    Roar.Hitbox.Shape = AreaHitboxShape::Sphere;
    Roar.Hitbox.StartRadius = Roar.Hitbox.EndRadius = 3.0f;
    Roar.Hitbox.Duration = 0.18f;
    Roar.Hitbox.MinHeight = -0.2f;
    Roar.Hitbox.MaxHeight = 0.5f;
    Roar.Hitbox.ShareNormalHit = true;
    Roar.CancelOnAttackEnd = false;
    Roar.HitboxName = "Roar";
}

void BossSpecialAttack::Update(float elapsedTime,const DirectX::XMFLOAT3& playerPosition)
{
    if (!m_combat ||!m_particles) return;

    UpdateAreaEchoes(elapsedTime);
    UpdateAreas(elapsedTime);

    const auto shootEvents = m_particles->ConsumeEnergyShootEvents();
    for (const auto& event : shootEvents)
    {
        SpawnEnergyBeamHit(event.shotId,event.start,event.target,
            event.spawnTMin,event.spawnTMax,
            event.speedMin,event.speedMax);
    }

    UpdateEnergyBeamHits(elapsedTime);
    PublishBeamDebug();
}

const BossSpecialAttack::AreaAttackParams* BossSpecialAttack::FindAreaAttack(const std::string& name) const
{
    const auto it = m_areaAttacks.find(name);
    return it == m_areaAttacks.end() ? nullptr : &it->second;
}

uint64_t BossSpecialAttack::SpawnArea(const std::string& name,
    const DirectX::XMFLOAT3& center, AttackID ownerAttackID,
    const std::vector<BossPhaseTurning::AreaEcho>& echoes)
{
    const AreaAttackParams* params = FindAreaAttack(name);
    if (!params) return 0;

    const uint64_t originalID = SpawnAreaOnce(*params, center, ownerAttackID);
    if (originalID == 0) return 0;

    for (const auto& echo : echoes)
    {
        if (echo.delaySeconds < 0 || echo.radiusScale <= 0) continue;

        PendingAreaEcho pending;
        pending.params = *params;
        pending.params.Hitbox.StartRadius *= echo.radiusScale;
        pending.params.Hitbox.EndRadius *= echo.radiusScale;
        pending.params.Hitbox.ShareNormalHit = false;
        pending.params.CancelOnAttackEnd = echo.cancelOnAttackEnd;
        pending.center = center;
        pending.ownerAttackID = ownerAttackID;
        pending.visualScale = echo.visualScale;
        if (echo.delaySeconds == 0)
            SpawnAreaOnce(pending.params, pending.center, pending.ownerAttackID, pending.visualScale);
        else
            m_areaEchoes.Push(echo.delaySeconds, std::move(pending));
    }
    return originalID;

}

uint64_t BossSpecialAttack::SpawnAreaOnce(const AreaAttackParams& params,
    const DirectX::XMFLOAT3& center, AttackID ownerAttackID, float visualScale)
{
    if (!m_combat) return 0;
    const AttackID damageID = params.DamageAttackID == AttackID::None ? ownerAttackID : params.DamageAttackID;
    if (damageID == AttackID::None) return 0;

    AreaInstance instance;
    if (!instance.area.Start(center, params.Hitbox)) return 0;

    instance.hitboxID =
        m_combat->CreateAreaHitbox(params.HitboxName, damageID, params.Hitbox.ShareNormalHit);
    if (instance.hitboxID == 0) return 0;

    instance.cancelOnAttackEnd = params.CancelOnAttackEnd;
    m_combat->UpdateAreaHitbox(instance.hitboxID, instance.area);

    const uint64_t id = instance.hitboxID;
    m_areaInstances.push_back(std::move(instance));

    if (params.Visual == AreaVisual::GroundSlam && m_particles)
    {
        m_particles->EmitGroundSlamImpact(center, visualScale);
        m_particles->EmitGroundBurst(center, GroundBurstMode::footShock, visualScale);
        AudioManager::Instance().Play(SoundID::BossShock, false, true);

    }
    else if (params.Visual == AreaVisual::JumpAttack && m_particles)
    {
        m_particles->EmitGroundSlamImpact(center, visualScale);
        m_particles->EmitGroundBurst(center, GroundBurstMode::JumpAttack, visualScale);
        AudioManager::Instance().Play(SoundID::BossShock, false, true);
    }
    else if (params.Visual == AreaVisual::Explosion)
    {
        PlayExplosionEffect(center);
        AudioManager::Instance().Play(SoundID::BossBigExplosion, false, true);
    }
    const AttackData* attack =
        m_combat->GetMutableAttackData(damageID);
    CameraController::Instance().PlayCameraShake(attack->CamShakeintensity, attack->CamShakeDuration);
    return id;
}

void BossSpecialAttack::UpdateAreaEchoes(float elapsedTime)
{
    auto ready = m_areaEchoes.Update(elapsedTime);
    for (const auto& echo : ready)
        SpawnAreaOnce(echo.params, echo.center, echo.ownerAttackID, echo.visualScale);
}

void BossSpecialAttack::UpdateAreas(float elapsedTime)
{
    for (auto it = m_areaInstances.begin(); it != m_areaInstances.end(); )
    {
        it->area.Update(elapsedTime);
        if (!it->area.IsActive())
        {
            if (m_combat) m_combat->RemoveAreaHitbox(it->hitboxID);
            it = m_areaInstances.erase(it);
        }
        else
        {
            if (m_combat) m_combat->UpdateAreaHitbox(it->hitboxID, it->area);
            ++it;
        }
    }
}

void BossSpecialAttack::StopArea(uint64_t id)
{
    for (auto it = m_areaInstances.begin(); it != m_areaInstances.end(); ++it)
        if (it->hitboxID == id)
        {
            if (m_combat) m_combat->RemoveAreaHitbox(id);
            m_areaInstances.erase(it);
            return;
        }
}

void BossSpecialAttack::StopActionAreas()
{
    m_areaEchoes.CancelIf([](const PendingAreaEcho& echo) 
        { return echo.params.CancelOnAttackEnd; });
    for (auto it = m_areaInstances.begin(); it != m_areaInstances.end(); )
        if (it->cancelOnAttackEnd)
        {
            if (m_combat) m_combat->RemoveAreaHitbox(it->hitboxID);
            it = m_areaInstances.erase(it);
        }
        else ++it;
}

void BossSpecialAttack::StopAllAreas()
{
    m_areaEchoes.Clear();
    if (m_combat)
        for (const auto& instance : m_areaInstances) m_combat->RemoveAreaHitbox(instance.hitboxID);
    m_areaInstances.clear();
}

bool BossSpecialAttack::IntersectAreaHitbox(const Capsule& hit, const Capsule& hurt,
    const DirectX::XMFLOAT3& targetFeet, DirectX::XMFLOAT3& hitPosition) const
{
    for (const auto& instance : m_areaInstances)
        if (instance.hitboxID == hit.instanceID)
            return instance.area.Intersects(hurt.worldStart, hurt.worldEnd, hurt.radius, targetFeet, hitPosition);
    return false;
}

void BossSpecialAttack::PlayExplosionEffect(const DirectX::XMFLOAT3& center)
{
    EffectSystem::Instance().Mesh().PlayEffectPreset("BossExplosion1", center);
    EffectSystem::Instance().Mesh().PlayEffectPreset("BossExplosion2", center);
    EffectSystem::Instance().Mesh().PlayEffectPreset("BossExplosion3", center);
    EffectSystem::Instance().Mesh().PlayEffectPreset("BossExplosion4", center);
    EffectSystem::Instance().PostProcess().SetPostProcess("Explosion", center);
}

void BossSpecialAttack::StartFunnel(const DirectX::XMFLOAT3& position)
{
    if (!m_particles) return;
    m_funnelShotCount = 0;
    m_particles->StartEnergyRelease(position);
    AudioManager::Instance().Play(SoundID::BossCharge, false, true);
}

void BossSpecialAttack::SpawnEnergyBeamHit(uint32_t shotId, const DirectX::XMFLOAT3& start, const DirectX::XMFLOAT3& target, float spawnTMin, float spawnTMax, float speedMin, float speedMax)
{
    DirectX::XMFLOAT3 dir = { target.x - start.x, target.y - start.y, target.z - start.z };
    float length = sqrtf(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
    if (length <= 0.0001f) return;

    dir.x /= length; dir.y /= length; dir.z /= length;

    EnergyBeamHit beam{};
    beam.shotId = shotId;
    beam.start = start;
    beam.direction = dir;
    beam.beamLength = length;
    beam.timer = 0.0f;
    beam.spawnTMin = spawnTMin;
    beam.spawnTMax = spawnTMax;
    beam.speedMin = speedMin;
    beam.speedMax = speedMax;
    beam.radius = m_energyBeamHitParams.radius;
    beam.maxDistance = length + m_energyBeamHitParams.extraDistance;
    beam.damageAttackID = AttackID::Boss_EnergyShoot;
    beam.previousFront = start;
    beam.hasPreviousFront = true;

    beam.debugStart = start;
    beam.debugEnd = start;

    m_energyBeamHits.push_back(beam);
    EffectSystem::Instance().PostProcess().SetPostProcess("Funnel", {});

    const bool lastShot = (m_funnelShotCount == 9);
    AudioManager::Instance().PlayFunnelShot(lastShot);
    ++m_funnelShotCount;
}

void BossSpecialAttack::UpdateEnergyBeamHits(float elapsedTime)
{
    for (auto& beam : m_energyBeamHits)
    {
        if (!beam.active) continue;

        beam.timer += elapsedTime;

        float rearDistance = std::clamp(beam.beamLength * beam.spawnTMin + beam.speedMin * beam.timer, 0.0f, beam.maxDistance);
        float frontDistance = std::clamp(beam.beamLength * beam.spawnTMax + beam.speedMax * beam.timer, 0.0f, beam.maxDistance);

        DirectX::XMFLOAT3 rearPos = { beam.start.x + beam.direction.x * rearDistance,  beam.start.y + beam.direction.y * rearDistance,  beam.start.z + beam.direction.z * rearDistance };
        DirectX::XMFLOAT3 frontPos = { beam.start.x + beam.direction.x * frontDistance, beam.start.y + beam.direction.y * frontDistance, beam.start.z + beam.direction.z * frontDistance };

        beam.debugStart = rearPos;
        beam.debugEnd = frontPos;

        m_particles->SetEnergyShotFront(beam.shotId, frontPos, beam.direction);
        if (beam.hasPreviousFront)
        {
            DirectX::XMFLOAT3 hitPos{};
            DirectX::XMFLOAT3 hitNormal{};

            if (Spherecast::Instance().RayCast(beam.previousFront,frontPos,
                hitPos,hitNormal))
            {
                m_particles->EmitGroundSpark(hitPos,hitNormal);
                m_particles->EmitGroundSlamImpact(hitPos);
                m_particles->ImpactEnergyShot(beam.shotId,hitPos,beam.direction);
                beam.active = false;
                continue;
            }
        }

        beam.previousFront = frontPos;
        beam.hasPreviousFront = true;
        DirectX::XMFLOAT3 hitPosition{};

        if (CollisionEnergyBeamVsPlayer(rearPos, frontPos, beam.radius, beam.direction, beam.damageAttackID, hitPosition))
        {
            m_particles->ImpactEnergyShot(beam.shotId,hitPosition,beam.direction);
            beam.active = false;
            continue;
        }

        if (rearDistance >= beam.maxDistance)
        {
            m_particles->ImpactEnergyShot(beam.shotId, frontPos, beam.direction);
            beam.active = false;
        }
    }

    m_energyBeamHits.erase(
        std::remove_if(m_energyBeamHits.begin(), m_energyBeamHits.end(),
            [](const EnergyBeamHit& b) { return !b.active; }),
        m_energyBeamHits.end());
}

bool BossSpecialAttack::CollisionEnergyBeamVsPlayer(const DirectX::XMFLOAT3& start, const DirectX::XMFLOAT3& end, float radius, const DirectX::XMFLOAT3& direction,
    AttackID damageAttackID, DirectX::XMFLOAT3& outHitPosition)
{
    if (!m_combat) return false;
    const AttackData* attack = m_combat->GetMutableAttackData(damageAttackID);
    if (!attack) return false;

    const auto& hurtBoxes = Player::Instance().GetCombat().GetActiveCapsules();
    DirectX::XMFLOAT3 push{}, impactPos{}, impactDir{};
    for (const Capsule& hurt : hurtBoxes)
    {
        if (!hurt.active || hurt.type != BoxType::Hurtbox) continue;

        if (!Collision::IntersectCapsuleVsCapsule(start, end, radius, hurt.worldStart, hurt.worldEnd, hurt.radius, push, &impactPos, &impactDir))
            continue;

        HitResult result = CombatHit::BuildResult(*attack, impactPos, direction);

        const bool applied = Player::Instance().GetCombat().ApplyDamage(
            result,
            [](const HitResult& r) { Player::Instance().OnDamage(r); },
            []() { Player::Instance().OnDead(); }, 0.1f);

        if (applied)
        {
            CameraController::Instance().PlayCameraShake(
                attack->CamShakeintensity, attack->CamShakeDuration);
            AudioManager::Instance().Play(SoundID::BossHit, false, true);
            AudioManager::Instance().Play(SoundID::PlayerHurt, false, true);
        }
       
        outHitPosition = impactPos;
        return true;
    }

    return false;
}

void BossSpecialAttack::PublishBeamDebug()
{
    if (!m_combat) return;
    std::vector<Capsule> geometry;
    for (const auto& beam : m_energyBeamHits)
    {
        Capsule cap;
        cap.type = BoxType::Hitbox;
        cap.worldStart = beam.debugStart;
        cap.worldEnd = beam.debugEnd;
        cap.radius = beam.radius;
        cap.visible = beam.visible;
        geometry.push_back(cap);
    }
    m_combat->SetAuxiliaryDebugCapsules(geometry);
}


void BossSpecialAttack::DrawDebugGUI()
{
    ImGui::Text("Active AoE instances: %d", static_cast<int>(m_areaInstances.size()));
        if (ImGui::TreeNode("Area Attacks"))
        {
            for (auto& [actionName, params] : m_areaAttacks)
            {
                ImGui::PushID(actionName.c_str());
                if (ImGui::TreeNode(actionName.c_str()))
                {
                    ImGui::Text("Event: %s | Bone: %s", params.Event.c_str(), params.Bone.c_str());
                    int shape = static_cast<int>(params.Hitbox.Shape);
                    if (ImGui::Combo("Shape", &shape, "Sphere\0Ground Circle\0"))
                        params.Hitbox.Shape = static_cast<AreaHitboxShape>(shape);
                    ImGui::DragFloat("Start radius", &params.Hitbox.StartRadius, 0.05f, 0.0f, 20.0f);
                    ImGui::DragFloat("End radius", &params.Hitbox.EndRadius, 0.05f, 0.0f, 20.0f);
                    ImGui::DragFloat("Duration", &params.Hitbox.Duration, 0.01f, 0.01f, 10.0f);
                    ImGui::Checkbox("Project to ground", &params.ProjectToGround);
                    ImGui::DragFloat3("World offset", &params.WorldOffset.x, 0.01f);
                    if (params.Hitbox.Shape == AreaHitboxShape::GroundCircle)
                    {
                        ImGui::DragFloat("Min feet height", &params.Hitbox.MinHeight, 0.01f, -5.0f, 5.0f);
                        ImGui::DragFloat("Max feet height", &params.Hitbox.MaxHeight, 0.01f, -5.0f, 5.0f);
                    }
                    ImGui::Checkbox("Share normal hit", &params.Hitbox.ShareNormalHit);
                    ImGui::Checkbox("Cancel on attack end", &params.CancelOnAttackEnd);
                    ImGui::TreePop();
                }
                ImGui::PopID();
            }
            ImGui::TreePop();
        }
    if (ImGui::TreeNode("Energy Beam"))
    {
        static bool visible = false;
        ImGui::Checkbox("Render", &visible);
        for (auto& beam : m_energyBeamHits)
            beam.visible = visible;
        ImGui::Text("Active Beam Count: %d", static_cast<int>(m_energyBeamHits.size()));
        ImGui::DragFloat("Collision Radius", &m_energyBeamHitParams.radius, 0.005f, 0.005f, 1.0f);
        ImGui::DragFloat("Extra Distance", &m_energyBeamHitParams.extraDistance, 0.1f, 0.0f, 20.0f);
        ImGui::TreePop();
    }

    PublishBeamDebug();
}

void BossSpecialAttack::UpdatePreview(float elapsedTime,
    const DirectX::XMFLOAT3& playerPosition)
{
    UpdateAreas(elapsedTime);
    if (!m_particles) return;
    m_particles->SetEnergyReleaseTarget(playerPosition);
    m_particles->Update(elapsedTime);
    m_particles->ConsumeEnergyShootEvents();
    PublishBeamDebug();
}

void BossSpecialAttack::ResetPreview()
{
    StopAllAreas();
    m_energyBeamHits.clear();
    PublishBeamDebug();
}



