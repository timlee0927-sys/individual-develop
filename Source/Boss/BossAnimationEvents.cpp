#include "Boss/Boss.h"
#include "Player/player.h"
#include "Camera/CameraController.h"
#include "Effect/EffectSystem.h"
#include <algorithm>
#include <cmath>

void Boss::SetAnimationEvent()
{
    auto& dispatcher = m_bossAnim.GetEventDispatcher();
    dispatcher.Register("WalkSound", [this](const AnimationEvent&)
        {
            AudioManager::Instance().Play(SoundID::BossWalk,false,true);
        });

    dispatcher.Register("AttackSound", [this](const AnimationEvent&)
        {
            AudioManager::Instance().Play(SoundID::BossAttack, false,true);

        });

    dispatcher.Register("Death", [this](const AnimationEvent&)
        { 
            deadParms.isDead = true; 
            c_particleRender->StartDeathSmokeBurst(GetBodynodePostion("pelvis"),1.2f,2.0f);
            EffectSystem::Instance().PostProcess().SetPostProcess("BossDeath", GetBodynodePostion("pelvis"));
            AudioManager::Instance().Play(SoundID::BossDeath);
        });

    dispatcher.Register("AttackStart", [this](const AnimationEvent&)
        {
            AttackID attackID = c_animation.GetCurrentAttackID();

            c_combatComp.BeginAttack(attackID);
            EffectSystem::Instance().Trail().StopTrail(static_cast<int>(attackID));
            ResetAreaHitboxes();
            ResetFootAttackTurn();
        });

    dispatcher.Register("AttackEnd", [this](const AnimationEvent&)
        { 
            c_combatComp.EndAttack(); 
            AttackID attackID = c_animation.GetCurrentAttackID();
            EffectSystem::Instance().Trail().StopTrail(static_cast<int>(attackID));
            ResetAreaHitboxes(); 
            ResetFootAttackTurn(); 
        });

    dispatcher.Register("HitStart", [this](const AnimationEvent&)
        {c_combatComp.BeginHitWindow(HitWindowID::Normal); });

    dispatcher.Register("HitEnd", [this](const AnimationEvent&)
        {
            c_combatComp.EndHitWindow(HitWindowID::Normal);
        });

    dispatcher.Register("TrackStart", [this](const AnimationEvent& event)
        {
            const std::string& action = c_animation.CurrentAction(AnimationLayer::Base);
            if (GetFootAttackPivotBone(action) != nullptr)
            {
                ResetFootAttackTurn();
                attackTurn.Enabled = true;
                attackTurn.Action = action;
                attackTurn.LastTime = event.normalizedTime;

                c_ikComp.RecoverLookAt("SpineChain");
                c_ikComp.SetLookAtProfile("HeadOnly");
                return;
            }

            c_ikComp.SetLookAtProfile("SpineChain");
            c_ikComp.RecoverLookAt("HeadOnly");
            
        });

    dispatcher.Register("TrackEnd", [this](const AnimationEvent&)
        {
            const std::string& action = c_animation.CurrentAction(AnimationLayer::Base);

            if (GetFootAttackPivotBone(action) != nullptr)
            {
                ResetFootAttackTurn();
                return;
            }
            c_ikComp.SetLookAtProfile("SpineChain", false);
        });

    dispatcher.Register("TrackRecover", [this](const AnimationEvent&)
        { 
            c_ikComp.RecoverLookAt("SpineChain");
            c_ikComp.ResetToDefaultProfile(true); 
        });

    dispatcher.Register("TrailOpen", [this](const AnimationEvent&)
        { 
            const AttackID attackID = c_animation.GetCurrentAttackID();
            EffectSystem::Instance().Trail().StartTrail(static_cast<int>(attackID));
        });

    dispatcher.Register("TrailClose", [this](const AnimationEvent&)
        {
            const AttackID attackID = c_animation.GetCurrentAttackID();
            EffectSystem::Instance().Trail().StopTrail(static_cast<int>(attackID));
        });

    dispatcher.Register("Particle", [this](const AnimationEvent&)
        {
            const AttackID attackID = c_animation.GetCurrentAttackID();
            const AttackData* attack = c_combatComp.GetMutableAttackData(attackID);
            nodePos.rightPinky.y = 0.8;
            if (attackID == AttackID::Boss_RightHandAttack)
            {
                c_particleRender->EmitGroundSlamImpact(nodePos.rightPinky);
                AudioManager::Instance().Play(SoundID::BossGroundSlam, false, true);
            }
            QueueAreaHitbox("Particle"); 

            if (attack)
                CameraController::Instance().PlayCameraShake(attack->CamShakeintensity, attack->CamShakeDuration);
        });

    dispatcher.Register("Explosion", [this](const AnimationEvent&)
        {
            m_playbackController.SetRate(1.0f);
            m_energyChargeActive = false;
            QueueAreaHitbox("Explosion");
        });

    dispatcher.Register("AreaHit", [this](const AnimationEvent&)
        { QueueAreaHitbox("AreaHit"); });

    dispatcher.Register("Charge", [this](const AnimationEvent&)
        {
            float duration = 1.0f;
            m_playbackController.SetRateForDuration(0, duration);
            m_energyChargeActive = true;
            c_particleRender->StartEnergyFlameTransition(duration);
        });

    dispatcher.Register("Funnel", [this](const AnimationEvent&)
        {
            m_specialAttack.StartFunnel(nodePos.rightMiddle);
        });

    dispatcher.Register("SpeedUp", [this](const AnimationEvent&)
        {
            const AttackID attackID = c_animation.GetCurrentAttackID();
            const AttackData* attack = c_combatComp.GetMutableAttackData(attackID);
            if (!attack) return;
            m_playbackController.SetRateForDuration(attack->hitStopRate, attack->hitStopDuration);
        });

    dispatcher.Register("SpeedDown", [this](const AnimationEvent&)
        {
            m_playbackController.SetRateForDuration(0.2f, 1.0f);
        });

    dispatcher.Register("Phase2", [this](const AnimationEvent&)
        {
            if (!m_cutsceneMode)
            {
                phase2.enable = true;
                AudioManager::Instance().PlayBGM(SoundID::Phase2BGM);
                EffectSystem::Instance().PostProcess().SetPostProcess("BossRoar", nodePos.Jaw);
            }
            else
                EffectSystem::Instance().PostProcess().SetPostProcess("BossEntranceRoar", nodePos.Jaw);
            m_specialAttack.SpawnArea("Roar", {nodePos.Jaw.x,0.8,nodePos.Jaw.z}, AttackID::Boss_Roar);
            AudioManager::Instance().Play(SoundID::BossRoar);
        });

    dispatcher.Register("ComboCheck", [this](const AnimationEvent&)
        {
           
            if (!m_bossAnim.IsBusyAttack())
                return;
            if (c_animation.IsSequenceActive() && c_animation.CurrentSequence() == "jumpAttack")
            {
                if (jumpPhase != JumpPhase::Landing || !c_movementComp.MovementData.isGround ||
                    (jumpParms.comboOnlyPhase2 && !phase2.enable))
                    return;
            }
            m_comboCheckRequested = true;
            m_comboSourceAction = c_animation.CurrentAction(AnimationLayer::Base);
        });

    
}
void Boss::SetUpBone()
{
    // ルックアットボーン
    c_ikComp.RegisterLookAtProfile(Body.model, "HeadOnly", {
        { "neck_01", 0.15f },
    { "neck_02", 0.15f },
    { "head", 0.70f },
        });

    c_ikComp.RegisterLookAtProfile(Body.model, "SpineChain", {
    { "spine_01", 0.10f },
    { "spine_02", 0.15f },
    { "spine_03", 0.15f },
    { "spine_04", 0.20f },
    { "spine_05", 0.20f },
    { "clavicle_l", 0.25f },
    { "upperarm_l", 0.25f } },
        { 80, 80 }, { 0,0 }, 0.1f, 0.1f);


    //additive hit reaction
    std::vector<const char*> upperBodyBones = 
    {"spine_01", "spine_02", "spine_03","spine_04","spine_05","neck_01","neck_02", "head" };
    c_animation.SetAdditiveMask(upperBodyBones, 1.0f);
}

void Boss::SetUpTrail()
{
    std::string texture = "Data/TrailTexture/T_TrailMask_21.png";
    DirectX::XMFLOAT4 color= { 3.0f, 1.5f, 0.5f, 1.0f };
    auto& trailManager = EffectSystem::Instance().Trail();

    trailManager.AddTrail(Body.model.get(),"Boss-LeftHand", "index", "index_03_l", texture,{ 0, 0, 0 }, { -0.8f, 0, -0.6f }, color, color,
        {
            static_cast<int>(AttackID::Boss_LeftHandAttack2),
            static_cast<int>(AttackID::Boss_LeftHandAttack3),
        });

    trailManager.AddTrail(Body.model.get(), "Boss-LeftHand","middle","middle_03_l", texture,{ 0, 0, 0 },{ -0.9f, -1.0f, -0.3f }, color, color,
        {
             static_cast<int>(AttackID::Boss_LeftHandAttack2),
            static_cast<int>(AttackID::Boss_LeftHandAttack3),
        },false,0.8f);

    trailManager.AddTrail(Body.model.get(), "Boss-LeftHand","ring","ring_03_l", texture,{ 0, 0, 0 },{ -0.8f, 0, 0.1f }, color, color,
    {
        static_cast<int>(AttackID::Boss_LeftHandAttack2),
        static_cast<int>(AttackID::Boss_LeftHandAttack3),
    });

    trailManager.AddTrail(Body.model.get(), "Boss-LeftHand","pinky","pinky_03_l", texture,{ 0, 0, 0 },{ -0.8f, 0, 0 }, color, color,
    {
        static_cast<int>(AttackID::Boss_LeftHandAttack2),
        static_cast<int>(AttackID::Boss_LeftHandAttack3),
    });

    trailManager.AddTrail(Body.model.get(), "Boss-LeftHand","thumb","thumb_03_l", texture,{ 0, 0, 0 },{ -1.0f, -0.2f, 0.0f }, color, color,
    {
        static_cast<int>(AttackID::Boss_LeftHandAttack2),
        static_cast<int>(AttackID::Boss_LeftHandAttack3),
    });

    // 右手 Attack2 専用 Trail
    trailManager.AddTrail(Body.model.get(), "Boss-RightHand", "index", "index_03_r", texture,{ 0, 0, 0 }, { -1.3f, 0.4, -0.0f }, color, color,
    {
        static_cast<int>(AttackID::Boss_RightHandAttack2)
    },false, 0.5f);

    trailManager.AddTrail(Body.model.get(), "Boss-RightHand", "middle", "middle_03_r", texture, { 0, 0, 0 }, { -1.3f, 0.4, -0.0f }, color, color,
    {
        static_cast<int>(AttackID::Boss_RightHandAttack2)
    },false, 0.5f);

    trailManager.AddTrail(Body.model.get(), "Boss-RightHand", "ring", "ring_03_r", texture, { 0, 0, 0 }, { -0.8f, 0, 0.1f }, color, color,
    {
        static_cast<int>(AttackID::Boss_RightHandAttack2)
    });

    trailManager.AddTrail(Body.model.get(), "Boss-RightHand", "pinky", "pinky_03_r", texture, { 0, 0, 0 }, { -0.8f, 0, 0 }, color, color,
    {
        static_cast<int>(AttackID::Boss_RightHandAttack2)
    });

    trailManager.AddTrail(Body.model.get(), "Boss-RightHand", "thumb", "thumb_03_r", texture, { 0, 0, 0 }, { -1.1f, 0.6f, 0.3f }, color, color,
    {
        static_cast<int>(AttackID::Boss_RightHandAttack2)
    });
    
}

float Boss::GetPhaseAttackAnimationRate() const
{
    const auto& profile = BossPhaseTurning::Select(m_phaseProfiles, phase2.enable);
    return profile.Get(c_animation.GetCurrentAttackID()).animationRate;
}

void Boss::UpdateAnimation(float elapsedTime)
{
    static bool lastPreviewMode = false;
    if (animationFactor.previewMode != lastPreviewMode)
    {
        c_animation.SetPlaybackRate(1.0f);
        lastPreviewMode = animationFactor.previewMode; // 状態の記録を更新
    }
    const RootMotion rootMotion = c_animation.ConsumeRootMotion();
    AddRootMotion(rootMotion.translation, rootMotion.rootMotionScale);
    if (animationFactor.previewMode)
    {
        c_animation.Update(elapsedTime, Body.transform);
        m_bossAnim.ProcessAnimationEvent();
        return;
    }
    m_playbackController.Update(elapsedTime);

    c_animation.SetPlaybackRate(m_playbackController.GetRate() * GetPhaseAttackAnimationRate());
    c_animation.Update(elapsedTime, Body.transform);
    m_bossAnim.ProcessAnimationEvent();
}

const char* Boss::GetFootAttackPivotBone(const std::string& action) const
{
    const auto it = attackTurn.ParamsByAction.find(action);
    if (it == attackTurn.ParamsByAction.end() || it->second.PivotBone.empty())
        return nullptr;

    return it->second.PivotBone.c_str();
}

void Boss::ResetFootAttackTurn()
{
    attackTurn.Enabled = false;
    attackTurn.UsedLeftRadians = 0.0f;
    attackTurn.UsedRightRadians = 0.0f;
    attackTurn.LastTime = 0.0f;
    attackTurn.Action.clear();
}

void Boss::UpdateFootAttackTurn(float elapsedTime)
{
    if (!attackTurn.Enabled)
        return;

    if (animationFactor.previewMode || !move || deadParms.isDead ||
        c_combatComp.StatusData.health <= 0 || m_executionActive ||
        stunParms.isStunned || stunParms.pendingStun ||
        !m_bossAnim.IsBusyAttack() || !Body.model)
    {
        ResetFootAttackTurn();
        return;
    }

    const std::string& action = c_animation.CurrentAction(AnimationLayer::Base);
    const char* pivotBone = GetFootAttackPivotBone(action);
    const auto paramsIt = attackTurn.ParamsByAction.find(action);
    if (pivotBone == nullptr || paramsIt == attackTurn.ParamsByAction.end() ||
        action != attackTurn.Action)
    {
        ResetFootAttackTurn();
        return;
    }

    if (elapsedTime <= 0.0f)
        return;

    const float currentTime = c_animation.NormalizedTime(AnimationLayer::Base);
    if (currentTime < attackTurn.LastTime - 0.0001f)
    {
        ResetFootAttackTurn();
        return;
    }

    // アニメーション／hitstop 中は旋回も停止する。
    if (currentTime <= attackTurn.LastTime)
        return;
    attackTurn.LastTime = currentTime;

    const AttackTurn::Params& params = paramsIt->second;
    if (params.Speed <= 0.0f)
    {
        ResetFootAttackTurn();
        return;
    }

    const DirectX::XMFLOAT3 playerPosition = Player::Instance().GetPosition();
    const float dx = playerPosition.x - Body.position.x;
    const float dz = playerPosition.z - Body.position.z;
    const float distanceSq = dx * dx + dz * dz;
    if (distanceSq < 0.000001f)
        return;

    // Body の右側をプレイヤーに向ける: 必要な Body yaw = プレイヤー方向の yaw - 90 度。
    // プレイヤー方向を -AimOffset だけ回転し、Turn に渡す Body の正面方向を求める。
    const float aimOffset = DirectX::XMConvertToRadians(
        std::remainder(params.AimOffsetDegrees, 360.0f));
    const float cosOffset = std::cos(aimOffset);
    const float sinOffset = std::sin(aimOffset);
    const float turnDirX = dx * cosOffset - dz * sinOffset;
    const float turnDirZ = dx * sinOffset + dz * cosOffset;

    // 負の deltaYaw = Body が左旋回、正の deltaYaw = Body が右旋回。
    const float targetYaw = std::atan2(turnDirX, turnDirZ);
    const float deltaYaw = std::remainder(targetYaw - Body.angle.y, DirectX::XM_2PI);
    if (std::fabs(deltaYaw) <= 0.0001f)
        return;

    const bool turnLeft = deltaYaw < 0.0f;
    const float configuredAngle = turnLeft ? params.LeftMaxAngle : params.RightMaxAngle;

    // 目標が旋回禁止方向にある場合はその向きを維持し、反対側を回って追わない。
    if (configuredAngle <= 0.0f)
        return;

    const float allowedAngle = DirectX::XMConvertToRadians(
        std::clamp(configuredAngle, 0.0f, 360.0f));
    const float usedAngle = turnLeft ? attackTurn.UsedLeftRadians : attackTurn.UsedRightRadians;
    const float remainingAngle = allowedAngle - usedAngle;
    if (remainingAngle <= 0.0001f)
        return;

    const int pivotIndex = Body.model->GetNodeIndex(pivotBone);
    const auto& nodes = Body.model->GetNodes();
    if (pivotIndex < 0 || static_cast<size_t>(pivotIndex) >= nodes.size())
    {
        ResetFootAttackTurn();
        return;
    }

    UpdateTransform();
    Body.model->UpdateTransform(Body.transform);

    const DirectX::XMFLOAT4X4& footGlobal = nodes[pivotIndex].globalTransform;
    const DirectX::XMFLOAT3 footInModel =
    {
        footGlobal._41, footGlobal._42, footGlobal._43
    };
    const DirectX::XMVECTOR foot = DirectX::XMLoadFloat3(&footInModel);
    const DirectX::XMVECTOR footBefore = DirectX::XMVector3TransformCoord(
        foot, DirectX::XMLoadFloat4x4(&Body.transform));

    // 元の MovementComponent::Turn を使い、今回の残りの補正角度だけを制限する。
    const float turnSpeed = (std::min)(DirectX::XMConvertToRadians(params.Speed),
        remainingAngle / elapsedTime);
    const float oldYaw = Body.angle.y;
    c_movementComp.Turn(elapsedTime, Body.angle.y, turnDirX, turnDirZ, turnSpeed);
    const float actualTurn = std::remainder(Body.angle.y - oldYaw, DirectX::XM_2PI);
    if (actualTurn < 0.0f)
        attackTurn.UsedLeftRadians -= actualTurn;
    else
        attackTurn.UsedRightRadians += actualTurn;

    UpdateTransform();
    const DirectX::XMVECTOR footAfter = DirectX::XMVector3TransformCoord(
        foot, DirectX::XMLoadFloat4x4(&Body.transform));

    // 旋回による足の水平移動を補正し、元のアニメーションの足上げを維持する。
    DirectX::XMFLOAT3 correction;
    DirectX::XMStoreFloat3(&correction, DirectX::XMVectorSubtract(footBefore, footAfter));
    correction.y = 0.0f;

    c_movementComp.MoveAndSlide(Body.position, correction, false, elapsedTime,
            [this]() { OnLanding(); });

    UpdateTransform();
}
