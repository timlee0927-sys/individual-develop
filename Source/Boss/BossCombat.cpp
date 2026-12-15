#include "Boss/Boss.h"
#include "Player/player.h"
#include "Camera/CameraController.h"
#include "Collision/Collision.h"
#include "Effect/EffectSystem.h"
#include <functional>
#include <algorithm>
#include "Character/HitResultBuilder.h"
#include "Scene/Stage.h"

void Boss::SetCombatCapsule()
{
    std::vector<Capsule> capsules;
    const auto& nodes = Body.model->GetNodes();

    std::vector<std::vector<int>> childrenOf(nodes.size());
    for (int i = 0; i < (int)nodes.size(); ++i)
    {
        if (int p = nodes[i].parentIndex; p >= 0 && p < (int)nodes.size())
            childrenOf[p].push_back(i);
    }

    auto AddManualHitbox = [&](int boneIndex, const DirectX::XMFLOAT3& offset, const DirectX::XMFLOAT3& axis, float halfHeight, float radius, const std::vector<AttackID>& attackIDs)
        {
            const Model::Node& node = nodes[boneIndex];

            Capsule c{};
            c.boneName = node.name;
            c.type = BoxType::Hitbox;
            c.followParentBone = false;
            c.localOffset = offset;
            c.localAxis = axis;
            c.halfHeight = halfHeight;
            c.radius = radius;
            c.boundAttackIDs = attackIDs;
            c.hitWindow = HitWindowID::Normal;
            c.useSweep = true;
            c.visible = false;
            capsules.push_back(c);
        };

    struct BoneSettings
    {
        float radius = 0.0f;
        float heightOffset = 1.0f;
        float anchor = 0.0f;
    };

    auto GetBoneSettings = [](const std::string& name, BoxType type)
        {
            if (type == BoxType::Hitbox)
            {
                if (name == "foot_l") return BoneSettings{ 0.30f,1.0f,0.0f };
                if (name == "ball_l") return BoneSettings{ 0.22f,0.9f,0.5f };
                return BoneSettings{};
            }
            if (name.find("spine_05") != std::string::npos) return BoneSettings{ 0.35f,1.0f,0.0f };
            if (name == "head") return BoneSettings{ 0.25f,1.0f,0.0f };
            if (name.find("upperarm") != std::string::npos || name.find("lowerarm") != std::string::npos || name.find("hand") != std::string::npos)
                return BoneSettings{ 0.14f,1.0f,0.0f };
            if (name.find("index") != std::string::npos || name.find("middle") != std::string::npos || name.find("thumb") != std::string::npos || name.find("pinky") != std::string::npos || name.find("ring") != std::string::npos)
                return BoneSettings{ 0.04f, name.find("_03") != std::string::npos ? 1.8f : 1.0f, 0.0f };
            if (name.find("thigh") != std::string::npos || name.find("calf") != std::string::npos)
                return BoneSettings{ 0.22f,1.0f,0.0f };
            if (name.find("foot") != std::string::npos || name.find("ball") != std::string::npos)
                return BoneSettings{ 0.17f,1.0f,0.0f };
            return BoneSettings{};
        };

    std::function<void(int, BoxType, const std::vector<AttackID>&)> AddBoneCapsulesRecursive;

    AddBoneCapsulesRecursive = [&](int boneIndex, BoxType type, const std::vector<AttackID>& attackIDs)
        {
            if (boneIndex < 0 || boneIndex >= (int)nodes.size()) return;

            const auto& node = nodes[boneIndex];
            bool excluded =
                node.name.find("ik") != std::string::npos ||
                node.name.find("eye") != std::string::npos ||
                node.name.find("jaw") != std::string::npos ||
                node.name.find("twist") != std::string::npos ||
                node.name.find("interaction") != std::string::npos ||
                node.name.find("center_of_mass") != std::string::npos;

            if (!excluded && node.parentIndex >= 0 && node.parentIndex < (int)nodes.size())
            {
                BoneSettings s = GetBoneSettings(node.name, type);
                if (s.radius > 0.0f)
                {
                    Capsule c{};
                    c.boneName = node.name;
                    c.parentBoneName = nodes[node.parentIndex].name;
                    c.type = type;
                    c.followParentBone = true;
                    c.radius = s.radius;
                    c.heightOffset = s.heightOffset;
                    c.anchor = s.anchor;
                    c.boundAttackIDs = attackIDs;
                    c.hitWindow = (type == BoxType::Hitbox ? HitWindowID::Normal : HitWindowID::None);
                    c.useSweep = true;
                    c.visible = false;
                    capsules.push_back(c);
                }
            }

            for (int child : childrenOf[boneIndex])
                AddBoneCapsulesRecursive(child, type, attackIDs);
        };

    AddBoneCapsulesRecursive(Body.model->GetNodeIndex("pelvis"), BoxType::Hurtbox, {});

    AddManualHitbox(Body.model->GetNodeIndex("hand_l"), { 0.13f,-0.24f,-0.77f }, { 0,-0.5,-1 }, 0.35f, 0.19f,
        { AttackID::Boss_LeftHandAttack1, AttackID::Boss_LeftHandAttack2, AttackID::Boss_LeftHandAttack3 });
    AddManualHitbox(Body.model->GetNodeIndex("upperarm_twist_01_l"), { 0.00f,0.0f,-0.0f }, { -0.35f,0.74f,1.0f }, 0.45f, 0.25f,
        { AttackID::Boss_LeftHandAttack1 });

    AddManualHitbox(Body.model->GetNodeIndex("hand_r"), { 0.04f,0.11f,-0.23f }, { 0.6,0.18,-1 }, 0.34f, 0.27f,
        { AttackID::Boss_RightHandAttack,AttackID::Boss_RightHandAttack2 });
    AddManualHitbox(Body.model->GetNodeIndex("upperarm_twist_01_r"), { 0.00f,0.0f,-0.0f }, { -0.35f,0.74f,1.0f }, 0.45f, 0.25f,
        { AttackID::Boss_RightHandAttack,AttackID::Boss_RightHandAttack2 });

    AddBoneCapsulesRecursive(Body.model->GetNodeIndex("foot_l"), BoxType::Hitbox,
        { AttackID::Boss_LeftLegAttack,AttackID::Boss_LeftFootShock });

    //Not followParentBone
    Capsule explosion{};
    explosion.boneName = "Explosion";
    explosion.type = BoxType::Hitbox;
    explosion.hitWindow = HitWindowID::Explosion;
    explosion.boundAttackIDs = { AttackID::Boss_RightHandAttack };
    explosion.damageAttackID = AttackID::Boss_RightHandExplosion;
    explosion.followParentBone = false;
    explosion.worldSpace = true;
    explosion.useSweep = false;
    explosion.halfHeight = 0.0f;
    explosion.radius = 0.9f;
    explosion.active = false;
    explosion.visible = false;
    explosion.runtimeTemplate = true; 

    capsules.push_back(explosion);

    Capsule jumpAttack{};
    jumpAttack.boneName = "JumpAttack";
    jumpAttack.type = BoxType::Hitbox;
    jumpAttack.hitWindow = HitWindowID::Explosion;
    jumpAttack.boundAttackIDs = { AttackID::Boss_JumpAttack };
    jumpAttack.damageAttackID = AttackID::Boss_JumpAttack;
    jumpAttack.followParentBone = false;
    jumpAttack.worldSpace = true;
    jumpAttack.useSweep = false;
    jumpAttack.halfHeight = 0.0f;
    jumpAttack.radius = 0.9f;
    jumpAttack.active = false;
    jumpAttack.visible = false;
    jumpAttack.runtimeTemplate = true;

    capsules.push_back(jumpAttack);

    Capsule Roar{};
    Roar.boneName = "Roar";
    Roar.type = BoxType::Hitbox;
    Roar.hitWindow = HitWindowID::Explosion;
    Roar.boundAttackIDs = { AttackID::Boss_Roar };
    Roar.damageAttackID = AttackID::Boss_Roar;
    Roar.followParentBone = false;
    Roar.worldSpace = true;
    Roar.useSweep = false;
    Roar.halfHeight = 0.0f;
    Roar.radius = 3.0f;
    Roar.active = false;
    Roar.visible = false;
    Roar.runtimeTemplate = true;

    capsules.push_back(Roar);

    c_combatComp.SetCapsules(capsules);
}

bool Boss::BeginJumpAttack()
{
    const auto* definition = c_animation.FindAction("JumpStart");
    if (!definition || definition->sequenceName != "jumpAttack" ||
        !c_animation.FindSequence("jumpAttack"))
        return false;

    const float normalGravity = jumpPhase == JumpPhase::None
        ? c_movementComp.MovementData.gravity : jumpParms.normalGravity;

    c_animation.SetGameplayFloat("JumpApex", 0.0f);
    c_animation.SetGameplayFloat("HoverFinished", 0.0f);
    c_animation.SetGameplayFloat("JumpAttackBegin", 0.0f);
    c_animation.SetGameplayFloat("JumpRecoveryFinished", 0.0f);

    if (!c_animation.Play("JumpStart", AnimationLayer::Base, true))
        return false;

    // Clean up the previous attack before opening the new jump attack.
    ResetAttackState();
    c_movementComp.MovementData.velocity = { 0.0f, 0.0f, 0.0f };
    c_movementComp.MovementData.gravity = normalGravity;
    c_movementComp.CancelBraking();
    c_movementComp.Move(0.0f, 0.0f, 0.0f, 0.0f);
    animationFactor.rootMotionMove = {};
    c_animation.ConsumeRootMotion();

    jumpPhase = JumpPhase::Startup;
    jumpParms.takeoffY = Body.position.y;
    jumpParms.normalGravity = normalGravity;
    jumpParms.hoverRemaining = 0.0f;
    jumpParms.warningRemaining = 0.0f;
    jumpParms.jumpEffectPlayed = false;
    jumpParms.trackPlayerInHover = phase2.enable;
    jumpParms.targetPosition = {};
    jumpParms.dropWarningActive = false;
    jumpParms.dropWarningPosition = {};
    jumpParms.comboCheckSent = false;

    input.intent = BossIntent::JumpStart;
    input.moving = false;
    c_combatComp.BeginAttack(AttackID::Boss_JumpAttack);
    m_bossAI.NotifyJumpAttackStarted();
    return true;
}

void Boss::EndJumpAttack()
{
    m_bossAI.NotifyJumpAttackFinished(m_AITime);

    if (jumpPhase != JumpPhase::None)
    {
        c_movementComp.MovementData.gravity = jumpParms.normalGravity;
        c_movementComp.MovementData.velocity = { 0.0f, 0.0f, 0.0f };
        c_movementComp.CancelBraking();
    }

    jumpPhase = JumpPhase::None;
    jumpParms.hoverRemaining = 0.0f;
    jumpParms.warningRemaining = 0.0f;
    jumpParms.trackPlayerInHover = false;
    jumpParms.dropWarningActive = false;
    jumpParms.jumpEffectPlayed = false;
    jumpParms.comboCheckSent = false;
    c_combatComp.EndAttack();
}

bool Boss::PlayComboAction(const std::string& actionName)
{
    if (actionName == "JumpStart")
        return BeginJumpAttack();

    if (!c_animation.Play(actionName, AnimationLayer::Base, true))
        return false;

    if (jumpPhase != JumpPhase::None)
        EndJumpAttack();

    ResetAttackState();
    input.moving = false;
    return true;
}

bool Boss::TryStartCombo(const std::string& sourceAction)
{
    if (animationFactor.previewMode || !move || Player::Instance().IsDead() ||
        deadParms.isDead || c_combatComp.StatusData.health <= 0 ||
        stunParms.isStunned || stunParms.pendingStun || m_executionActive ||
        entrancePhase != EntrancePhase::None)
        return false;

    if (jumpPhase != JumpPhase::None && jumpPhase != JumpPhase::Landing)
        return false;

    if (sourceAction != c_animation.CurrentAction(AnimationLayer::Base) ||
        !m_bossAnim.IsBusyAttack())
        return false;

    RefreshAIContext();
    m_bossAI.SetActing(true);
    return m_bossAI.StartCombo(context,
        [this](const std::string& actionName)
        {
            return PlayComboAction(actionName);
        });
}

void Boss::UpdateJumpAttack(float elapsedTime)
{
    if (jumpPhase == JumpPhase::None)
        return;

    if (deadParms.isDead || c_combatComp.StatusData.health <= 0 ||
        stunParms.isStunned || stunParms.pendingStun || m_executionActive)
    {
        m_bossAI.NotifyJumpAttackFinished(m_AITime);
        jumpPhase = JumpPhase::None;
        jumpParms.hoverRemaining = 0.0f;
        jumpParms.warningRemaining = 0.0f;
        jumpParms.trackPlayerInHover = false;
        jumpParms.dropWarningActive = false;
        jumpParms.jumpEffectPlayed = false;
        auto& velocity = c_movementComp.MovementData.velocity;

        velocity.x = 0.0f;
        velocity.z = 0.0f;

        if (velocity.y > 0.0f)
            velocity.y = 0.0f;
        c_movementComp.MovementData.gravity = jumpParms.diveGravity;
        return;
    }

    c_movementComp.Move(elapsedTime, 0, 0, 0);

    auto BeginDive = [this]()
        {
            auto& velocity = c_movementComp.MovementData.velocity;

            jumpParms.dropWarningActive = false;
            jumpParms.warningRemaining = 0.0f;
            // XZ を固定し、垂直方向の速度だけを残す
            velocity.x = 0.0f;
            velocity.z = 0.0f;

            jumpPhase = JumpPhase::Diving;
            c_movementComp.MovementData.gravity = jumpParms.diveGravity;
            velocity.y = -jumpParms.diveInitialSpeed;

            // Sequence: JumpFly -> JumpEnd
            c_animation.SetGameplayFloat("HoverFinished", 1.0f);
        };

    switch (jumpPhase)
    {
    case JumpPhase::Startup:
    {
        jumpParms.jumpEffectPlayed = true;

        // JumpStart アニメーションが両足の離地位置まで再生された
        if (c_animation.NormalizedTime(AnimationLayer::Base)
            >= jumpParms.takeoffNormalizedTime)
        {
            float height = jumpParms.trackPlayerInHover ? jumpParms.jumpP2Height : jumpParms.jumpP1Height;
            height = (std::max)(height, 0.1f);

            const float riseTime = (std::max)(jumpParms.riseDuration, 0.1f);

            const float initialSpeed = 2.0f * height / riseTime;
            const float gravity = -2.0f * height / (riseTime * riseTime);

            c_movementComp.MovementData.velocity.y = 0.0f;
            c_movementComp.MovementData.velocity.x = 0.0f;
            c_movementComp.MovementData.velocity.z = 0.0f;

            c_movementComp.MovementData.gravity = gravity;

            jumpParms.takeoffY = Body.position.y;
            c_movementComp.Jump(initialSpeed);
            jumpPhase = JumpPhase::Flying;
        }
        break;
    }

    case JumpPhase::Flying:
    {
        auto& velocity = c_movementComp.MovementData.velocity;

        if (c_movementComp.MovementData.velocity.y <= 0.0f &&
            Body.position.y > jumpParms.takeoffY + 0.1f)
        {
            jumpPhase = JumpPhase::Hover;

            velocity.x = 0.0f;
            velocity.y = 0.0f;
            velocity.z = 0.0f;
            c_movementComp.MovementData.gravity = 0.0f;

            jumpParms.hoverRemaining =jumpParms.trackPlayerInHover? jumpParms.offscreenHoverDuration : jumpParms.hoverDuration;

            c_animation.SetGameplayFloat("JumpApex", 1.0f);
        }
        break;
    }

    case JumpPhase::Hover:
    {
        auto& velocity = c_movementComp.MovementData.velocity;

        // 頂点で移動を停止
        velocity.x = 0.0f;
        velocity.y = 0.0f;
        velocity.z = 0.0f;

        c_movementComp.MovementData.gravity = 0.0f;

        jumpParms.hoverRemaining -= elapsedTime;

        if (jumpParms.hoverRemaining > 0.0f)
            break;

        jumpParms.hoverRemaining = 0.0f;

        // Phase 2: 再配置
        if (jumpParms.trackPlayerInHover && !Player::Instance().IsDead())
        {
            const DirectX::XMFLOAT3 playerPos = Player::Instance().GetPosition();

            DirectX::XMFLOAT3 landing{};
            bool found = FindJumpLanding(playerPos,landing,3.0f);
            // 最終着地点を保存
            jumpParms.targetPosition = playerPos;
            if (!found)
            {
                found = FindJumpLanding(Body.position,landing,0.0f);
            }

            if (!found)
            {
                EndJumpAttack();

                // 現在の AnimationSequence の中断処理に合わせる必要がある
                c_animation.Play("JumpEnd",AnimationLayer::Base,true);

                break;
            }
            jumpParms.targetPosition = landing;

            const float dx = landing.x - Body.position.x;
            const float dz = landing.z - Body.position.z;
            if (dx * dx + dz * dz > 0.0001f)
            {
                Body.angle.y = std::atan2(dx, dz);
            }
            // 水平位置だけを変更し、頂点の高さは変えない
            Body.position.x = landing.x;
            Body.position.z = landing.z;

            // Diving の高さ判定は新しい着地点の地面を使う
            jumpParms.takeoffY = landing.y;

            jumpParms.dropWarningPosition =
            {
                landing.x,
                landing.y + jumpParms.dropWarningGroundOffset,
                landing.z
            };

            jumpParms.trackPlayerInHover = false;
            jumpParms.warningRemaining = (std::max)(0.0f,jumpParms.warningDuration);

            jumpParms.dropWarningActive = jumpParms.warningRemaining > 0.0f;

            if (jumpParms.warningRemaining > 0.0f)
            {
                jumpPhase = JumpPhase::LockWarning;
            }
            else
            {
                BeginDive();
            }
            break;
        }

        BeginDive();
        break;
    }
    case JumpPhase::LockWarning:
    {
        auto& velocity = c_movementComp.MovementData.velocity;

        velocity.x = 0.0f;
        velocity.y = 0.0f;
        velocity.z = 0.0f;

        c_movementComp.MovementData.gravity = 0.0f;

        jumpParms.warningRemaining =(std::max)(0.0f,jumpParms.warningRemaining - elapsedTime);

        // 最後の区間ではパーティクルの生成を停止
        // 生成済みのパーティクルは自然に消えるようにする
        const float fadeTime = std::clamp(jumpParms.warningFadeOutTime,0.0f,jumpParms.warningDuration);

        jumpParms.dropWarningActive = jumpParms.warningRemaining > fadeTime;

        // 警告時間がまだ残っている
        if (jumpParms.warningRemaining > 0.0f)
            break;

        // 光柱の生成を止め、本格的に落下を開始
        BeginDive();

        break;
    }

    case JumpPhase::Diving:
    {
        // 地面からの高さで JumpAttack 姿勢へ移るタイミングを判定
        const float heightAboveStart = Body.position.y - jumpParms.takeoffY;

        if (heightAboveStart <= jumpParms.attackBeginHeight)
        {
            // Sequence: JumpEnd -> JumpAttack
            c_animation.SetGameplayFloat("JumpAttackBegin", 1.0f);
        }

        break;
    }

    case JumpPhase::Landing:
    {
        const bool jumpSequence = c_animation.IsSequenceActive() && 
            c_animation.CurrentSequence() == "jumpAttack";
        const auto* action = c_animation.Definition(c_animation.CurrentAction(AnimationLayer::Base));
        const bool recovery = jumpSequence && action && action->clipName == "Anim_Attack7_6";

        if (recovery && c_movementComp.MovementData.isGround)
        {
            const float time = c_animation.NormalizedTime(AnimationLayer::Base);
            const float comboTime = std::clamp(jumpParms.comboCheckNormalizedTime, 0.0f, 0.95f);

            if (!jumpParms.comboCheckSent && time >= comboTime)
            {
                jumpParms.comboCheckSent = true;
                m_bossAnim.GetEventDispatcher().Dispatch(AnimationEvent{ "ComboCheck", comboTime });

                const bool requested = m_comboCheckRequested;
                const std::string sourceAction = m_comboSourceAction;
                m_comboCheckRequested = false;
                m_comboSourceAction.clear();

                if (requested && TryStartCombo(sourceAction))
                    return;
            }

            if (time >= 0.95f)
                c_animation.SetGameplayFloat("JumpRecoveryFinished", 1.0f);
        }

        if (!c_animation.IsSequenceActive())
            EndJumpAttack();

        break;
    }

    default:
        break;
    }
}

bool Boss::IsValidJumpLanding(const DirectX::XMFLOAT3& landing) const
{
    // Boss の現在の衝突半径を使う
    const float radius =
        c_movementComp.sphereCastFactor.sphereRadius + c_movementComp.sphereCastFactor.skinWidth;

    // 現在の空中高度、または地面より上から判定を開始
    const float startY = (std::max)(Body.position.y + 0.5f,landing.y + radius + 5.0f);

    const DirectX::XMFLOAT3 start =
    {
        landing.x,
        startY,
        landing.z
    };

    const DirectX::XMFLOAT3 direction =
    {
        0.0f, -1.0f, 0.0f
    };

    const float expectedDistance = startY - (landing.y + radius);
    float castDistance = expectedDistance + 0.3f;

    DirectX::XMFLOAT3 hitPos{};
    DirectX::XMFLOAT3 hitNormal{};

    const bool hit = Spherecast::Instance().SphereCast(
            start, direction, radius, castDistance,
            hitPos, hitNormal, c_movementComp.sphereCastFactor.mask);

    if (!hit)
        return false;

    // 衝突対象は想定した床に近い必要がある
    constexpr float groundTolerance = 0.25f;

    if (std::fabs(castDistance - expectedDistance) > groundTolerance)
    {
        return false;
    }

    // 上向きの地面である必要がある
    if (hitNormal.y < 0.7f)
        return false;

    return true;
}

bool Boss::FindJumpLanding(const DirectX::XMFLOAT3& desired,DirectX::XMFLOAT3& outLanding,
    float maxSearchRadius) const
{
    const ArenaNavMesh& nav = Stage::Instance().GetNavigation();

    if (!nav.IsReady())
        return false;

    const float PI = DirectX::XM_PI;
    const float step = 0.4f; // 各周回で増やす半径
    const int samples = 16;

    maxSearchRadius = (std::max)(0.0f, maxSearchRadius);

    // まずプレイヤーの真下を試し、その後、周囲を外側へ順に検索
    for (float r = 0.0f;r <= maxSearchRadius + 0.001f;r += step)
    {
        const int count = r < 0.001f ? 1 : samples;

        for (int i = 0; i < count; ++i)
        {
            const float angle = (2.0f * PI * i) / count;

            const DirectX::XMFLOAT3 candidate =
            {
                desired.x + cosf(angle) * r,
                desired.y,
                desired.z + sinf(angle) * r
            };

            DirectX::XMFLOAT3 projected{};

            // 有効な NavMesh の地面に近い必要がある
            if (!nav.ProjectToArenaFloor(candidate,projected,0.12f))
            {
                continue;
            }

            // 落下する球体が障害物に先に衝突しないようにする
            if (!IsValidJumpLanding(projected))
                continue;

            outLanding = projected;
            return true;
        }
    }

    return false;
}

void Boss::OnLanding()
{
    c_movementComp.MovementData.isGround = true;
    c_movementComp.MovementData.velocity.y = 0.0f;
    c_movementComp.MovementData.gravity = jumpParms.normalGravity;

    if (entrancePhase == EntrancePhase::Falling ||
        entrancePhase == EntrancePhase::AttackPose)
    {
        entrancePhase = EntrancePhase::Landing;

        if (c_animation.CurrentAction(AnimationLayer::Base) != "JumpAttack")
        {
            c_animation.Play("JumpAttack",AnimationLayer::Base,true);
        }

        entranceParms.entranceImpactPending = true;

        return;
    }

    if (jumpPhase != JumpPhase::Diving)
        return;

    jumpPhase = JumpPhase::Landing;
    jumpParms.dropWarningActive = false;
    jumpParms.warningRemaining = 0.0f;
    c_animation.SetGameplayFloat("JumpAttackBegin", 1.0f);

    DirectX::XMFLOAT3 center = Body.position;

    DirectX::XMFLOAT3 start = { center.x, center.y + 1.0f, center.z };
    DirectX::XMFLOAT3 end = { center.x, center.y - 3.0f, center.z };

    DirectX::XMFLOAT3 ground{}, normal{};

    if (Spherecast::Instance().RayCast(start, end, ground, normal) && normal.y > 0.3f)
        center.y = ground.y;

    m_specialAttack.SpawnArea("JumpAttack", center, AttackID::Boss_JumpAttack);

    jumpParms.jumpEffectPlayed = false;
}

void Boss::CollisionAttackVsPlayer()
{
    void* playerPtr = &Player::Instance();

    DirectX::XMFLOAT3 pushVector, impactPosition, impactDirection;
    const auto& playerHurtBoxes = Player::Instance().GetCombat().GetActiveCapsules();

    for (const Capsule& hit : c_combatComp.GetActiveCapsules())
    {
        if (!hit.active || hit.type != BoxType::Hitbox)
            continue;

        if (c_combatComp.HasHitTarget(hit, playerPtr))
            continue;

        
        for (const Capsule& playerHurt : playerHurtBoxes)
        {
            if (!playerHurt.active ||playerHurt.type != BoxType::Hurtbox)
                continue;

            bool overlaps = false;

            pushVector = {};
            impactPosition = {};
            impactDirection = {};

            if (hit.areaHitbox)
            {
                overlaps = m_specialAttack.IntersectAreaHitbox(hit,playerHurt,
                    Player::Instance().GetPosition(),impactPosition);
            }
            // 通常攻撃: 共通の Sweep を使う
            else
            {
                overlaps = c_combatComp.SweptCapsuleVsCapsule(hit,playerHurt,pushVector,
                    impactPosition,impactDirection);
            }

            if (!overlaps)
                continue;

            const AttackData* attack = c_combatComp.GetAttackDataForHitbox(hit);

            if (!attack)
                continue;
                
            DirectX::XMVECTOR attackDirection = DirectX::XMVectorZero();

            if (hit.areaHitbox)
            {
                DirectX::XMVECTOR explosionCenter = XMLoadFloat3(&hit.worldStart);
                DirectX::XMVECTOR playerCenter = DirectX::XMVectorScale(
                    DirectX::XMVectorAdd(
                        DirectX::XMLoadFloat3(&playerHurt.worldStart),
                        DirectX::XMLoadFloat3(&playerHurt.worldEnd)), 0.5f);

                attackDirection = DirectX::XMVectorSubtract(playerCenter, explosionCenter);
                attackDirection = DirectX::XMVectorSetY(attackDirection, 0.0f);

                // プレイヤーが爆発の中心にいる場合は、
                // Boss → Player を予備の方向として使う
                if (DirectX::XMVectorGetX(
                    DirectX::XMVector3LengthSq(attackDirection)) < 0.000001f)
                {
                    DirectX::XMVECTOR bossPosition = XMLoadFloat3(&Body.position);
                    attackDirection = DirectX::XMVectorSubtract(playerCenter, bossPosition);
                    attackDirection = DirectX::XMVectorSetY(attackDirection, 0.0f);
                }
            }
            // 通常攻撃: Hitbox の移動方向を使う
            else if (hit.hasLastFrame)
            {
                DirectX::XMVECTOR currentCenter = DirectX::XMVectorScale(
                    DirectX::XMVectorAdd(
                        DirectX::XMLoadFloat3(&hit.worldStart),
                        DirectX::XMLoadFloat3(&hit.worldEnd)), 0.5f);

                DirectX::XMVECTOR previousCenter = DirectX::XMVectorScale(
                    DirectX::XMVectorAdd(
                        XMLoadFloat3(&hit.lastWorldStart),
                        XMLoadFloat3(&hit.lastWorldEnd)), 0.5f);

                attackDirection = DirectX::XMVectorSubtract(currentCenter, previousCenter);
                attackDirection = DirectX::XMVectorSetY(attackDirection, 0.0f);
            }

            // 共通処理
            float lengthSq = DirectX::XMVectorGetX(
                DirectX::XMVector3LengthSq(attackDirection));

            if(lengthSq <= 0.000001f)
            {
                const DirectX::XMFLOAT3 playerPosition = Player::Instance().GetPosition();

                attackDirection = DirectX::XMVectorSubtract(
                    DirectX::XMLoadFloat3(&playerPosition),
                    DirectX::XMLoadFloat3(&Body.position));

                attackDirection = DirectX::XMVectorSetY(attackDirection, 0.0f);
                lengthSq = DirectX::XMVectorGetX(DirectX::XMVector3LengthSq(attackDirection));
            }

            if (lengthSq <= 0.000001f)
            {
                attackDirection = DirectX::XMVectorSet(
                    std::sin(Body.angle.y),
                    0.0f,
                    std::cos(Body.angle.y),
                    0.0f);
            }
            else
            {
                attackDirection = DirectX::XMVector3Normalize(attackDirection);
            }

            DirectX::XMFLOAT3 direction;
            DirectX::XMStoreFloat3(&direction, attackDirection);

            HitResult result = CombatHit::BuildResult(*attack,impactPosition,direction);
            //Counter
            if (attack && attack->counterable &&
                Player::Instance().CounterAttack(Body.position))
            {
                c_combatComp.RecordHitTarget(hit, playerPtr);
                OnCounterSuccess(*attack);
                c_particleRender->EmitTreeHitImpact(impactPosition, {}, {},
                    TreeHitImpactMode::Burst);
                return;
            }

            // ダメージを与えて効果を発生させる
            const bool applied = Player::Instance().GetCombat().ApplyDamage(
                result,
                [this](const HitResult& res) { Player::Instance().OnDamage(res); },
                [this]() { Player::Instance().OnDead(); }
            );

            // 命中済みとして記録
            c_combatComp.RecordHitTarget(hit, playerPtr);
            c_combatComp.MarkHitboxCollision(hit);
            
            if (applied)
            {
                CameraController::Instance().PlayCameraShake(
                    attack->CamShakeintensity,attack->CamShakeDuration);
                AudioManager::Instance().Play(SoundID::BossHit, false, true);
                AudioManager::Instance().Play(SoundID::PlayerHurt, false, true);
            }
            break;
        }
    }
}

void Boss::ResetAttackState()
{
    ResetAreaHitboxes();

    c_combatComp.EndAttack();

    EffectSystem::Instance().Trail().StopTrailByGroup("Boss-LeftHand");
    EffectSystem::Instance().Trail().StopTrailByGroup("Boss-RightHand");

    c_ikComp.SetLookAtProfile("SpineChain", false);
    c_ikComp.RecoverLookAt("SpineChain");
    c_ikComp.ResetToDefaultProfile(true);

    m_energyChargeActive = false;

    m_playbackController.SetRate(1.0f);
    c_animation.SetPlaybackRate(1.0f);

    ResetFootAttackTurn();
    m_comboCheckRequested = false;
    m_comboSourceAction.clear();

    AudioManager::Instance().Stop(SoundID::BossAttack);
}
