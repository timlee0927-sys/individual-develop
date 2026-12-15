#include "Boss/Boss.h"
#include "Scene/stage.h"
#include "Player/player.h"
#include "System/Input.h"
#include "System/Graphics.h"
#include "System/ResourceManager.h"
#include "Effect/EffectSystem.h"
#include <algorithm>
#include <cmath>
#include <magic_enum.hpp>

void Boss::Initialize(AttackDatabase* attackDatabase, const GameModeConfig& config)
{
    ID3D11Device* device = Graphics::Instance().GetDevice();

    Body.model = ResourceManager::Instance().LoadModel(device, "Data/Model/Boss/SK_TreeEntAsh.glb");

    m_modeConfig = config;
    // Entrance
    {
        entrancePhase = EntrancePhase::None;
        entranceParms = Entrance{};
        entranceParms.entranceGroundY = 0.752f;
        m_cutsceneMode = false;
    }

    //初期位置
    {
        Body.position = {6.587, entranceParms.entranceHeight, 0.883 };
        Body.angle = { 0.0f, 1.585f, 0.0f };
        Body.scaleFactor = 1.2f;
        c_movementComp.MovementData.gravity = -0.5f;
        nodePos = NodePos{};
    }
    // Movement
    {
        moveParms = MoveParms{};
        move = true;
        c_movementComp.MovementData.velocity = { 0.0f, 0.0f, 0.0f };
        c_movementComp.MovementData.gravity = -0.5f;

        jumpPhase = JumpPhase::None;
        jumpParms = Jump{};
    }
    //Sperecast factor
    {
        c_movementComp.sphereCastFactor.sphereRadius = 0.80f;
        c_movementComp.sphereCastFactor.skinWidth = 0.04f;
        c_movementComp.sphereCastFactor.stepOffset = 0.19f;
        c_movementComp.sphereCastFactor.slopeLimit = 45.0f;
        c_movementComp.sphereCastFactor.mask = CollisionLayer::Layer_Enemy;
        c_movementComp.sphereCastFactor.debugRender = false;
    }
    //PBR
    {
        m_pbr_data_override = PBR_data_override{};
        m_pbr_data_override.metalness = 0.0f;
        m_pbr_data_override.dissolveThreshold = 0.0f;
        m_pbr_data_override.dissolveColor = { 1.0f, 0.3f, 0.0f };
    }
    //animation
    {
        c_animation.Initialize(Body.model.get());

        m_bossAnim.Configure(c_animation);
        if (!c_animation.LoadAnimationProfile("Data/Json/BossAnim.json"))
            c_animation.SaveAnimationProfile("Data/Json/BossAnim.json");

        c_combatComp.Initialize(attackDatabase);
        SetAnimationEvent();
        animationFactor.previewMode = false;
        m_playbackController.SetRate(1.0f);
    }
    //AI
    {
        m_bossAI.Configure();
        m_AITime = 0.0f;
        input = BossAnimationInput{};
        context = BossAIContext{};
        m_comboCheckRequested = false;
        m_comboSourceAction.clear();
    }
    //status
    {
        c_combatComp.StatusData.maxHP = 1000 * m_modeConfig.bossHealthRate;
        c_combatComp.StatusData.health = c_combatComp.StatusData.maxHP;

        phase2 = Phase2{};
        m_phase2SurfaceEmitter.Initialize(Body.model->GetMeshes());
        m_phase2ParticleSources.clear();

        stunParms = Stun{};
        stunPoint = StunPoint{};
        m_executionActive = false;
        m_executionHitApplied = false;

        deadParms = Dead{};
    }
    // Attack
    {
        attackTurn = AttackTurn{};

        m_pendingAreaAction.clear();
        m_activeAreaAction.clear();

        m_energyChargeActive = false;
    }
    
    //Particle
    {
        c_particleRender = std::make_unique<ParticleRender>();
        c_particleRender->init();
    }

    navi = Navigation{};
    m_specialAttack.Initialize(c_combatComp, *c_particleRender);
    SetUpBone();
    SetCombatCapsule();
    SetUpTrail();
}

void Boss::UpdateNodePosition()
{
    nodePos.rightPinky = GetBodynodePostion("pinky_01_r");
    nodePos.rightMiddle = GetBodynodePostion("middle_metacarpal_r");
    nodePos.LeftBall = GetBodynodePostion("ball_l");
    nodePos.lockOnPoint = GetBodynodePostion("spine_01");
    nodePos.Jaw = GetBodynodePostion("jaw");

    auto forward = GetBodynodeForward("head");
    stunPoint.position = GetBodynodePostion("head");
    stunPoint.position.x += forward.x * stunPoint.offsetXZ;
    stunPoint.position.y += stunPoint.offsetY;
    stunPoint.position.z += forward.z * stunPoint.offsetXZ;
}

void Boss::Update(float elapsedTime)
{
    navi.MoveForward = false;
    navi.DebugHasPath = false;
    navi.DebugRemainingDistance = 0.0f;

    if (m_cutsceneMode)
    {
        navi = Navigation{};
        UpdateCutscene(elapsedTime);
        return;
    }

    UpdateDissolve(elapsedTime);
    UpdateStun(elapsedTime);

    UpdateAI(elapsedTime);
    UpdateEntrance(elapsedTime);
    UpdateJumpAttack(elapsedTime);
    if (!deadParms.isDead)
    {
        UpdateAnimation(elapsedTime);
    }

    UpdateFootAttackTurn(elapsedTime);

    c_movementComp.UpdateVelocity(elapsedTime, animationFactor.rootMotionMove, Body.position, [this]() { OnLanding(); });
    UpdateNavigationProgress(elapsedTime);

    UpdateTransform();
    UpdatePhase2Appearance(elapsedTime,phase2.enable);

    if (!deadParms.isDead)
    {
        DirectX::XMFLOAT3 playerPosition = Player::Instance().GetPosition();
        playerPosition.y += 0.8f;
        c_ikComp.UpdateLookAtIK(elapsedTime, Body.transform, playerPosition, Body.model, true);
    }
    Body.model->UpdateTransform(Body.transform);
    UpdateNodePosition();

    UpdateAreaHitboxes();

    UpdateAttackEffects(elapsedTime);

    c_combatComp.Update(elapsedTime, Body.model, Body.transform);
    CollisionAttackVsPlayer();

    AudioManager::Instance().SetWalkVolume(context.distanceToPlayer);

}

void Boss::RefreshAIContext()
{
    //distance
    DirectX::XMFLOAT3 playerPosition = Player::Instance().GetPosition();
    const float dx = playerPosition.x - Body.position.x;
    const float dz = playerPosition.z - Body.position.z;
    const float distance = sqrtf(dx * dx + dz * dz);

    //angle
    float relativeAngle = atan2f(dx, dz) - Body.angle.y;
    while (relativeAngle > DirectX::XM_PI)
        relativeAngle -= DirectX::XM_2PI;
    while (relativeAngle < -DirectX::XM_PI)
        relativeAngle += DirectX::XM_2PI;
    const float angle = relativeAngle * 180.0f / DirectX::XM_PI;

    context.distanceToPlayer = distance;
    context.angleToPlayer = angle;
    context.currentTime = m_AITime;
    context.bossPosition = Body.position;
    context.playerPosition = playerPosition;
    context.getBonePosition =
        [this](const std::string& boneName)
        {
            return GetBodynodePostion(boneName);
        };
    context.getBoneForward =
        [this](const std::string& boneName)
        {
            return GetBodynodeForward(boneName);
        };

    context.attackProfile = &BossPhaseTurning::Select(m_phaseProfiles,phase2.enable);
}

void Boss::UpdateAI(float elapsedTime)
{
  
    m_AITime += elapsedTime;

    RefreshAIContext();

    if (!phase2.enable || !move || Player::Instance().IsDead() ||
        c_combatComp.StatusData.health <= 0 || stunParms.isStunned || stunParms.pendingStun ||
        m_executionActive || jumpPhase != JumpPhase::None || entrancePhase != EntrancePhase::None)
    {
        phase2.RunChasing = false;
    }

    const bool comboRequested = m_comboCheckRequested;
    const std::string comboSourceAction = m_comboSourceAction;
    m_comboCheckRequested = false;
    m_comboSourceAction.clear();

    if (entrancePhase != EntrancePhase::None)
    {
        c_movementComp.Move(elapsedTime, 0.0f, 0.0f, 0.0f);
        return;
    }

    if (c_combatComp.StatusData.health <= 0)
    {
        input.intent = BossIntent::Death;
        m_bossAnim.Update(input);
        return;
    }

    if (m_executionActive)
    {
        c_movementComp.Move(elapsedTime, 0, 0, 0);
        return;
    }

    if (c_animation.CurrentAction(AnimationLayer::Base) == "StandUp" &&
        !c_animation.IsFinished(AnimationLayer::Base))
    {
        c_movementComp.Move(elapsedTime, 0, 0, 0);
        return;
    }
    if (stunParms.isStunned)
    {
        c_movementComp.Move(elapsedTime, 0.0f, 0.0f, 0.0f);
        jumpParms.jumpEffectPlayed = false;
        m_energyChargeActive = false;
        return;
    }

    const std::string& currentAction = c_animation.CurrentAction(AnimationLayer::Base);
    if (currentAction == "Hitback1" || currentAction == "Hitback4")
    {
        c_movementComp.Move(elapsedTime, 0.0f, 0.0f, 0.0f);
        return;
    }

    if (stunParms.pendingStun)
    {
        stunParms.pendingStun = false;

        stunParms.isStunned = true;
        stunParms.stunRemaining = stunParms.stunRemainingTimer;
        stunParms.stunPoint = 0.0f;
        stunParms.stunDecayDelay = 0.0f;

        c_movementComp.Move(elapsedTime, 0.0f, 0.0f, 0.0f);

        input.intent = BossIntent::Stun;
        m_bossAnim.Update(input);
        ResetAttackState();
        return;
    }

    if (c_combatComp.StatusData.health < c_combatComp.StatusData.maxHP*0.5f && !phase2.enable)
    {
        input.intent = BossIntent::Roar;
        m_bossAnim.Update(input);
        return;
    }

    if (jumpPhase != JumpPhase::None)
    {
        return;
    }
    
    if (context.distanceToPlayer <= 0.001f)
    {
        c_movementComp.Move(elapsedTime, 0.0f, 0.0f, 0.0f);

        input.intent = BossIntent::Idle;
        m_bossAnim.Update(input);
        return;
    }

    // AI の acting 状態を実際の animation 状態と同期させる必要がある。
    m_bossAI.SetActing(m_bossAnim.IsBusyAttack());

    if (!move || Player::Instance().IsDead())
    {
        input.intent = BossIntent::Idle;
        c_movementComp.Move(elapsedTime, 0.0f, 0.0f, 0.0f);
        m_bossAnim.Update(input);
        return;
    }

    if (comboRequested && TryStartCombo(comboSourceAction))
        return;

    const BossIntent intent = m_bossAI.Decide(context, elapsedTime);

    if (intent != BossIntent::Walk &&intent != BossIntent::Run)
        phase2.RunChasing = false;

    DirectX::XMFLOAT3 playerPosition = Player::Instance().GetPosition();
    const float dx = playerPosition.x - Body.position.x;
    const float dz = playerPosition.z - Body.position.z;

    if (intent == BossIntent::JumpStart && !m_bossAnim.IsBusyAttack() &&
        !animationFactor.previewMode)
    {
        BeginJumpAttack();
        return;
    }

    if (!animationFactor.previewMode)
    {
        // 攻撃中は移動を完全に停止する。
        if (m_bossAnim.IsBusyAttack())
        {
            c_movementComp.Move(elapsedTime, 0.0f, 0.0f, 0.0f);
            input.intent = intent;
            m_bossAnim.Update(input);
            return;
        }

        if (intent == BossIntent::Idle)
        {
            c_movementComp.Move(elapsedTime, 0, 0, 0);

            auto& velocity = c_movementComp.MovementData.velocity;
            velocity.x = 0.0f;
            velocity.z = 0.0f;

            const float angleError = fabsf(context.angleToPlayer);
            const bool turning = angleError > 2.0f && context.distanceToPlayer > 0.001f;

            // 差が 2 度未満なら回転を止める
            if (turning)
            {
                // 角度が大きいときは少し速く回し、目標に近づいたら減速する
                const float turnSpeed = std::clamp(angleError * 0.65f, 8.0f, 90.0f);
                c_movementComp.Turn(elapsedTime, Body.angle.y, dx, dz, DirectX::XMConvertToRadians(turnSpeed));
            }

            input.intent = turning ? BossIntent::Walkforward : BossIntent::Idle;
            input.moving = false;

            m_bossAnim.Update(input);
            return;
        }

        if (intent == BossIntent::Walk || intent == BossIntent::Run)
        {
            const bool repositioning = m_bossAI.IsRepositioning();
            DirectX::XMFLOAT3 referencePosition = Body.position;
            if (m_bossAI.IsRepositioning())
            {
                const std::string& boneName = m_bossAI.GetRepositionDistanceBoneName();
                if (!boneName.empty())
                {
                    referencePosition = GetBodynodePostion(boneName);
                }
            }
            const float moveDx = playerPosition.x - referencePosition.x;
            const float moveDz = playerPosition.z - referencePosition.z;
            const float moveDistance = std::sqrtf(moveDx * moveDx + moveDz * moveDz);

            constexpr float approachDistance = 2.2f;
            constexpr float distanceTolerance = 0.08f;

            const float targetDistance = repositioning ?
                m_bossAI.GetRepositionTargetDistance() : approachDistance;

            const float distanceError = moveDistance - targetDistance;

            //navMesh
            DirectX::XMFLOAT3 navDirection{};
            float remainingDistance = 0.0f;

            const bool hasPath = GetNavChaseDirection(elapsedTime,playerPosition,navDirection,
                remainingDistance);
            const bool moveForward = hasPath &&remainingDistance > targetDistance + distanceTolerance;
            const bool moveBackward = repositioning && !moveForward && 
                distanceError < -distanceTolerance;

            navi.MoveForward = moveForward;
            navi.DebugHasPath = hasPath;
            navi.DebugRemainingDistance = remainingDistance;

            const bool shouldMove = moveForward || moveBackward;

            if (shouldMove && (moveForward || moveDistance > 0.001f))
            {
                float dirX = 0.0f;
                float dirZ = 0.0f;

                if (moveForward)
                {
                    // NavMesh の Waypoint に沿って進む
                    dirX = navDirection.x;
                    dirZ = navDirection.z;
                }
                else if (moveDistance > 0.001f)
                {
                    // 元の後退移動を維持
                    dirX = -dx / moveDistance;
                    dirZ = -dz / moveDistance;
                }

                // Phase 2 Run の判定
                if (phase2.enable && moveForward)
                {
                    if (context.distanceToPlayer > phase2.ChasingDistance)
                    {
                        phase2.RunChasing = true;
                    }
                }
                else
                {
                    phase2.RunChasing = false;
                }

                const bool useRun = moveForward &&
                    (intent == BossIntent::Run || (phase2.enable && phase2.RunChasing));

                const float moveSpeed = useRun ? moveParms.RunSpeed : moveParms.WalkSpeed;

                const float turnSpeed = useRun ? 110.0f : moveParms.TurnSpeed;

                const float faceX = moveForward ? navDirection.x : dx;
                const float faceZ = moveForward ? navDirection.z : dz;
                c_movementComp.Turn(elapsedTime,Body.angle.y,faceX,faceZ,
                    DirectX::XMConvertToRadians(turnSpeed));
                moveParms.MoveSpeed = moveSpeed;

                c_movementComp.Move(elapsedTime, dirX, dirZ, moveSpeed);

                input.intent = useRun ? BossIntent::Run
                    : (moveForward? BossIntent::Walkforward : BossIntent::Walkback);

                input.moving = true;
            }
            else
            {
                phase2.RunChasing = false;

                c_movementComp.Move(elapsedTime, 0.0f, 0.0f, 0.0f);

                input.intent = BossIntent::Idle;
                input.moving = false;
            }
        }
        else
        {
            // 攻撃動作を止めてから、BossAnimation に attack の再生を任せる。
            c_movementComp.Move(elapsedTime, 0.0f, 0.0f, 0.0f);
            if (std::fabs(context.angleToPlayer) > 2.0f)
            {
                c_movementComp.Turn(elapsedTime,Body.angle.y,dx, dz,
                    DirectX::XMConvertToRadians(moveParms.TurnSpeed));
            }
            input.intent = intent;
            input.moving = false;
        }

        m_bossAnim.Update(input);
    }
}

void Boss::UpdateCutscene(float elapsedTime)
{
    const bool entranceActive = entrancePhase != EntrancePhase::None;
    
    animationFactor.rootMotionMove = {};

    if (entranceActive)
    {
        UpdateEntrance(elapsedTime);
        c_movementComp.UpdateVelocity(elapsedTime,animationFactor.rootMotionMove,Body.position,
            [this]() { OnLanding(); });
    }

    if (!deadParms.isDead)
        UpdateAnimation(elapsedTime);

    UpdateTransform();
    Body.model->UpdateTransform(Body.transform);
    UpdateNodePosition();
    UpdateEntranceEffect();
    UpdatePhase2Appearance(elapsedTime, phase2.enable);
    
    if (c_particleRender)
        c_particleRender->Update(elapsedTime);
}

void Boss::StartEntrance()
{
    if (entrancePhase != EntrancePhase::None)
        return;

    if (!c_animation.Play("JumpEnd",AnimationLayer::Base,true))
        return;

    // 元の地面位置を保存
    entranceParms.entranceGroundY = 0.752;

    // Boss を高所へ移動
    Body.position.y = entranceParms.entranceHeight;

    c_movementComp.MovementData.isGround = false;

    c_movementComp.MovementData.velocity = { 0.0f, -2.0f, 0.0f };
    c_movementComp.MovementData.gravity = entranceParms.entranceGravity;

    entranceParms.entranceImpactPending = false;
    entrancePhase = EntrancePhase::Falling;

    jumpPhase = JumpPhase::None;
}

void Boss::UpdateEntrance(float elapsedTime)
{
    if (entrancePhase == EntrancePhase::None)
        return;

    c_movementComp.Move(elapsedTime, 0.0f, 0.0f, 0.0f);

    switch (entrancePhase)
    {
        case EntrancePhase::Falling:
        {
            const float height = Body.position.y - entranceParms.entranceGroundY;

            c_animation.SetGameplayFloat("JumpAttackBegin", 0.0f);
            if (height <= entranceParms.entranceAttackHeight)
            {
                c_animation.SetGameplayFloat("JumpAttackBegin", 1.0f);
                if (c_animation.Play("JumpAttack",AnimationLayer::Base,true))
                {
                    entrancePhase = EntrancePhase::AttackPose;
                }
            }

            break;
        }

        case EntrancePhase::AttackPose:
        {
            break;
        }

        case EntrancePhase::Landing:
        {
            const std::string& action =
                c_animation.CurrentAction(AnimationLayer::Base);

            if (action == "Idle" ||(action == "JumpAttack" && c_animation.IsFinished(AnimationLayer::Base)))
            {
                c_animation.Play("Idle",AnimationLayer::Base,true);

                entrancePhase = EntrancePhase::None;
                c_movementComp.MovementData.gravity = -0.5f;
            }

            break;
        }
    }
}

void Boss::PlayCutsceneAnimation(const char* action)
{
    c_animation.Play(action, AnimationLayer::Base, true);
}

void Boss::CompleteEntranceImmediately()
{
    entrancePhase = EntrancePhase::None;
    entranceParms.entranceImpactPending = false;

    jumpPhase = JumpPhase::None;

    auto& movement = c_movementComp.MovementData;

    movement.velocity = { 0.0f, 0.0f, 0.0f };
    movement.gravity = -0.5f;
    movement.isGround = true;

    c_movementComp.CancelBraking();

    Body.position.y = entranceParms.entranceGroundY;

    animationFactor.rootMotionMove = {};

    c_animation.SetGameplayFloat("JumpAttackBegin", 0.0f);

    ResetAttackState();
    m_bossAI.SetActing(false);

    input.intent = BossIntent::Idle;
    input.moving = false;

    c_animation.Play("Idle",AnimationLayer::Base,true);

    UpdateTransform();

    Body.model->UpdateTransform(Body.transform);
    UpdateNodePosition();
}

void Boss::UpdateGlowMarker(float elapsedTime, bool lockedOn)
{
    c_particleRender->UpdateExecutionGlow(elapsedTime, stunPoint.position, stunParms.isStunned, GlowMode::Stun);
    c_particleRender->UpdateExecutionGlow(elapsedTime, nodePos.lockOnPoint, lockedOn, GlowMode::LockOn);
}

void Boss::UpdateEntranceEffect()
{
    if (!entranceParms.entranceImpactPending)
        return;

    entranceParms.entranceImpactPending = false;

    c_particleRender->EmitGroundSlamImpact(Body.position);
    c_particleRender->EmitGroundBurst(Body.position,GroundBurstMode::JumpAttack);

    AudioManager::Instance().Play(SoundID::BossShock, false, true);
    CameraController::Instance().PlayCameraShake(0.2f, 0.2f);
}

void Boss::UpdateAttackEffects(float elapsedTime)
{
    UpdateEntranceEffect();

    if (m_energyChargeActive || jumpParms.jumpEffectPlayed)
    {
        const AttackID attackID = c_animation.GetCurrentAttackID();
        DirectX::XMFLOAT3 effectPos = nodePos.rightMiddle;
        if (attackID == AttackID::Boss_JumpAttack)
        {
            effectPos = GetBodynodePostion("pelvis");
        }
        c_particleRender->EmitEnergyFlame(effectPos);
        c_particleRender->EmitEnergySmoke(effectPos);
    }

    DirectX::XMFLOAT3 playerPos = Player::Instance().GetPosition();
    playerPos.y += 0.3f;

    c_particleRender->SetEnergyReleaseTarget(playerPos);

    const bool showWarning = jumpPhase == JumpPhase::LockWarning && jumpParms.dropWarningActive;
    c_particleRender->UpdateJumpDropWarningParticles(elapsedTime,showWarning,jumpParms.dropWarningPosition);
    if (showWarning)
    {
        AudioManager::Instance().Play(SoundID::EnergyPillar, false, false);
    }
    c_particleRender->Update(elapsedTime);

    m_specialAttack.Update(elapsedTime, playerPos);
}

bool Boss::GetNavChaseDirection(float elapsedTime,const DirectX::XMFLOAT3& playerPosition,
    DirectX::XMFLOAT3& outDirection,float& outRemainingDistance)
{
    outDirection = { 0.0f, 0.0f, 0.0f };
    outRemainingDistance = 0.0f;

    const ArenaNavMesh& nav = Stage::Instance().GetNavigation();

    if (!nav.IsReady())
    {
        navi = Navigation{};
        return false;
    }

    auto DistanceXZ = [](const DirectX::XMFLOAT3& a,const DirectX::XMFLOAT3& b) -> float
        {
            const float dx = b.x - a.x;
            const float dz = b.z - a.z;
            return std::sqrt(dx * dx + dz * dz);
        };

    // 新しい経路が明らかに短い場合だけ早めに切り替える
    constexpr float shortcutMinDistance = 1.5f;
    constexpr float shortcutRatio = 0.80f;
    constexpr float maxPathAge = 2.0f;
    constexpr float stallTimeout = 1.5f;

    navi.RepathTimer = (std::max)(0.0f, navi.RepathTimer - elapsedTime);
    navi.PathAge += elapsedTime;

    const auto advanceReachedWaypoints = [&]()
        {
            constexpr float cornerArrivalRadius = 0.05f;
            while (navi.PointIndex < navi.Waypoints.size())
            {
                const float distance = DistanceXZ(Body.position, navi.Waypoints[navi.PointIndex]);
                if (distance > navi.waypointRadius)
                    break;

                const size_t nextIndex = navi.PointIndex + 1;
                if (distance > cornerArrivalRadius && nextIndex < navi.Waypoints.size() &&
                    !nav.CanWalkStraight(Body.position, navi.Waypoints[nextIndex]))
                    break;

                ++navi.PointIndex;
                navi.Progress = {};
            }
        };
    advanceReachedWaypoints();

    if (navi.Progress.StalledTime >= stallTimeout && navi.RepathTimer <= 0.0f)
    {
        navi.Waypoints.clear();
        navi.PointIndex = 0;
        navi.Progress = {};
    }

    const bool hasWaypoint = navi.PointIndex < navi.Waypoints.size();

    // 途中の曲がり角が残っている場合は、定期的に直進経路へ切り替えられるか確認する。
    const bool followingDetour = hasWaypoint && navi.PointIndex + 1 < navi.Waypoints.size();
    const bool playerMoved = DistanceXZ(playerPosition,navi.LastPlayerPosition) > navi.playerMoveThreshold;

    // Path Length
    auto GetPathLength = [&](const std::vector<DirectX::XMFLOAT3>& path,size_t startIndex) -> float
        {
            if (startIndex >= path.size())
                return 0.0f;

            float length = DistanceXZ(Body.position,path[startIndex]);

            for (size_t i = startIndex;
                i + 1 < path.size(); ++i)
            {
                length += DistanceXZ(path[i],path[i + 1]);
            }

            return length;
        };

    const bool shouldCheckPath = navi.RepathTimer <= 0.0f;

    if (shouldCheckPath)
    {
        navi.RepathTimer = navi.RepathInterval;

        std::vector<DirectX::XMFLOAT3> newPath;
        bool preferDirect = false;
        const bool found = nav.FindPath(Body.position, playerPosition, newPath, &preferDirect);
        if (found && newPath.size() >= 2)
        {
            const float oldLength = hasWaypoint ? 
                GetPathLength(navi.Waypoints,navi.PointIndex): FLT_MAX;

            const float newLength = GetPathLength(newPath, 1);

            // 新しい経路のほうが明らかに短い
            const bool muchShorter = hasWaypoint &&
                newLength + shortcutMinDistance < oldLength &&
                newLength < oldLength * shortcutRatio;

            // 古い目標が無効になったため更新が必要
            const bool pathExpired = navi.PathAge >= maxPathAge && playerMoved;

            // 柱を回り込んでいない場合は、通常どおりプレイヤーの最新位置を追跡する
            const bool normalUpdate = !followingDetour && playerMoved;
            const bool acceptNewPath = !hasWaypoint || (followingDetour && preferDirect) ||
                muchShorter || normalUpdate || pathExpired;

            if (acceptNewPath)
            {
                navi.Waypoints = std::move(newPath);
                navi.PointIndex = 1;

                navi.LastPlayerPosition = playerPosition;
                navi.PathAge = 0.0f;
                navi.Progress = {};
            }
        }
        else if (!hasWaypoint)
        {
            navi.Waypoints.clear();
            navi.PointIndex = 0;
            return false;
        }
    }

    advanceReachedWaypoints();

    if (navi.PointIndex >= navi.Waypoints.size())
        return false;

    const DirectX::XMFLOAT3& target = navi.Waypoints[navi.PointIndex];

    const float dx = target.x - Body.position.x;
    const float dz = target.z - Body.position.z;

    const float distance = std::sqrt(dx * dx + dz * dz);

    if (distance <= 0.001f)
        return false;

    outDirection =
    {
        dx / distance,
        0.0f,
        dz / distance
    };

    outRemainingDistance = distance;

    for (size_t i = navi.PointIndex;i + 1 < navi.Waypoints.size();++i)
    {
        outRemainingDistance += DistanceXZ(navi.Waypoints[i],navi.Waypoints[i + 1]);
    }

    return true;
}

void Boss::UpdateNavigationProgress(float elapsedTime)
{
    if (!navi.MoveForward ||
        navi.PointIndex >= navi.Waypoints.size())
    {
        navi.Progress = {};
        return;
    }

    const auto& target = navi.Waypoints[navi.PointIndex];

    const float dx = target.x - Body.position.x;
    const float dz = target.z - Body.position.z;
    const float distance = std::sqrt(dx * dx + dz * dz);

    // 最初に現在の距離を記録
    if (navi.Progress.LastProgressDistance <= 0.0f)
    {
        navi.Progress.LastProgressDistance = distance;
        navi.Progress.StalledTime = 0.0f;
        return;
    }

    // Boss が大きく旋回している間は、スタックしたとは判定しない
    const float desiredYaw = std::atan2(dx, dz);
    const float yawError = std::atan2(
        std::sin(desiredYaw - Body.angle.y),
        std::cos(desiredYaw - Body.angle.y)
    );

    if (std::fabs(yawError) > DirectX::XMConvertToRadians(50.0f))
    {
        navi.Progress.LastProgressDistance = distance;
        navi.Progress.StalledTime = 0.0f;
        return;
    }

    constexpr float minProgress = 0.05f;

    if (distance <=
        navi.Progress.LastProgressDistance - minProgress)
    {
        navi.Progress.LastProgressDistance = distance;
        navi.Progress.StalledTime = 0.0f;
    }
    else
    {
        navi.Progress.StalledTime += elapsedTime;
    }
}


void Boss::Render(const RenderContext& rc, ModelRenderer* renderer)
{
    if (m_pbr_data_override.usePBR == 0)
        renderer->Draw(ShaderId::PBR, Body.model, m_pbr_data_override);
    else if (m_pbr_data_override.usePBR == 1)
        renderer->Draw(ShaderId::Lambert, Body.model);
}

void Boss::RenderParticle(const RenderContext& rc)
{
    c_particleRender->Render(rc);
}

void Boss::RenderShadow(const RenderContext& rc, ModelRenderer* renderer)
{
    if (deadParms.isDead)
        return;

    if (Body.position.y > 8.0f)
        return;

    renderer->Draw(ShaderId::ShadowmapCaster, Body.model, m_pbr_data_override);
}

void Boss::DrawDebugGUI()
{
    ImGui::Checkbox("Move", &move);
    std::string label = "-Boss ";
    Character::DrawDebugGUI(label);
    if (ImGui::TreeNode(reinterpret_cast<const char*>(u8"Movementパラメータ")))
    {
        ImGui::DragFloat3(("velocity" + label).c_str(), &c_movementComp.MovementData.velocity.x, 1.0f, 1.0f, 30.0f);
        ImGui::DragFloat(("accel" + label).c_str(), &c_movementComp.MovementData.acceleration, 1.0f, 1.0f, 30.0f);
        ImGui::DragFloat(("friction" + label).c_str(), &c_movementComp.MovementData.friction, 1.0f, 1.0f, 20.0f);
        ImGui::DragFloat(("airControl" + label).c_str(), &c_movementComp.MovementData.airControl, 1.0f, 1.0f, 30.0f);
        ImGui::DragFloat(("WalkSpeed" + label).c_str(), &moveParms.WalkSpeed, 1.0f, 1.0f, 30.0f);
        ImGui::DragFloat(("RunSpeed" + label).c_str(), &moveParms.RunSpeed, 1.0f, 1.0f, 30.0f);
        ImGui::DragFloat(("ChasingDis" + label).c_str(), &phase2.ChasingDistance, 1.0f, 1.0f, 30.0f);
        ImGui::DragFloat(("turnSpeed" + label).c_str(), &moveParms.TurnSpeed, 1.0f, 1.0f);
        if (ImGui::TreeNode("Entrance"))
        {
            if (ImGui::Button("Start Entrance"))
            {
                StartEntrance();
            }
            ImGui::DragFloat("entranceHeight", &entranceParms.entranceHeight, 0.01f, 0.0f, 30.0f);
            ImGui::DragFloat("entranceGravity", &entranceParms.entranceGravity, 0.01f, -10.0f, 0.0f);
            ImGui::DragFloat("entranceAttackHeight", &entranceParms.entranceAttackHeight, 0.01f, 0.0f, 100.0f);
            ImGui::TreePop();
        }
        ImGui::TreePop();
    }

    if (ImGui::TreeNode("Boss Animation"))
    {
        ImGui::Checkbox(("Animation Preview" + label).c_str(), &animationFactor.previewMode);
        m_bossAnim.DrawDebugGUI();
        ImGui::TreePop();
    }

    if (ImGui::TreeNode("Boss AI"))
    {
        m_bossAI.DrawDebugGUI(context);
        ImGui::TreePop();
    }

    if (ImGui::TreeNode("Boss Combat"))
    {
        if (ImGui::TreeNode("Status"))
        {
            ImGui::Separator();
            ImGui::Text("Base");
            ImGui::Separator();

            int Hp = Player::Instance().GetCombat().StatusData.health;
            ImGui::SliderInt("Player HP", &Hp, 0, 100);
            ImGui::DragInt("Boss Max HP", &c_combatComp.StatusData.maxHP, 1, 0, c_combatComp.StatusData.maxHP);
            ImGui::DragInt("Boss current HP", &c_combatComp.StatusData.health, 1, 0, c_combatComp.StatusData.maxHP);

           
            if (ImGui::TreeNode("Phase2"))
            {
                ImGui::Checkbox("Enable", &phase2.enable);
                if (ImGui::TreeNode("Phase 2 Attack Setting"))
                {
                    auto& phase = m_phaseProfiles[1];
                    for (const auto& [id, name] : magic_enum::enum_entries<AttackID>())
                    {
                        if (name.substr(0, 5) != "Boss_")
                            continue;

                        const std::string label(name);

                        if (ImGui::TreeNode(label.c_str()))
                        {
                            auto& timing = phase.Get(id);
                            ImGui::SliderFloat("Animation multiplier", &timing.animationRate, 0.1f, 2.0f);
                            ImGui::SliderFloat("Interval multiplier",&timing.attackIntervalScale, 0.1f, 2.0f);
                            ImGui::SliderFloat("Cooldown multiplier",&timing.cooldownScale, 0.1f, 2.0f);
                            ImGui::DragFloat("Max Distance Multiplier",&timing.maxDistance,0.01f,1.0f,
                                10.0f);
                            if (!timing.echoes.empty())
                            {
                                ImGui::SliderFloat("Echo Delay", &timing.echoes[0].delaySeconds, 0.01f, 2.0f);
                                ImGui::DragFloat("Echo Radius", &timing.echoes[0].radiusScale, 0.01f, 0.01f,3.0f);
                                ImGui::DragFloat("Echo Visual Scale", &timing.echoes[0].visualScale, 0.01f, 0.01f,3.0f);
                            }
                            ImGui::TreePop();
                        }
                    }

                    ImGui::TreePop();
                }

                if (ImGui::TreeNode("Appearance"))
                {
                    ImGui::DragFloat("surfaceColor", &phase2.surfaceColor, 0.1, 0, 1);
                    ImGui::ColorEdit4("eyeBaseColor", &phase2.eyeBaseColor.x, ImGuiColorEditFlags_Float);
                    ImGui::ColorEdit3("eyeEmissiveColor", &phase2.eyeEmissiveColor.x, ImGuiColorEditFlags_Float);


                    ImGui::Text("Crack Generation");
                    ImGui::SliderFloat("Damage Amount", &phase2.damageAmount, 0.0f, 1.0f);
                    ImGui::DragFloat("Crack Scale", &phase2.crackScale, 0.1f, 0.5f, 40.0f);
                    ImGui::DragFloat("Crack Width", &phase2.crackWidth, 0.001f, 0.002f, 0.12f, "%.3f");
                    ImGui::SliderFloat("Damage Coverage", &phase2.damageCoverage, 0.0f, 1.0f);
                    ImGui::SliderFloat("Crack Edge Darken", &phase2.crackEdgeDarken, 0.0f, 1.0f);
                    ImGui::ColorEdit3("Damage Glow Color", &phase2.damageGlowColor.x,
                        ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR);

                    ImGui::TreePop();
                }
                c_particleRender->DrawPhase2ParticleGUI();
                ImGui::TreePop();
            }
            
            if (ImGui::TreeNode("Stun"))
            {
                ImGui::SliderFloat("stunPoint", &stunParms.stunPoint, 0, 100);
                ImGui::DragFloat("Position offsetXZ", &stunPoint.offsetXZ, 0.1, -10, 10);
                ImGui::DragFloat("Position offsetY", &stunPoint.offsetY, 0.1, -10, 10);
                ImGui::DragFloat("stunRemaining", &stunParms.stunRemaining, 0.01, 0, 20);
                ImGui::DragFloat("stunRemainingTimer", &stunParms.stunRemainingTimer, 0.01, 0, 20);
                ImGui::DragFloat("stunDecayDelay", &stunParms.stunDecayDelay, 0.01, 0, 10);
                ImGui::DragFloat("stunRecoverTime", &stunParms.stunRecoverTime, 0.1, 0, 10);
                ImGui::DragFloat("DecaySpeed", &stunParms.decaySpeed, 0.01, 0, 10);
                ImGui::TreePop();
            }

            if (ImGui::TreeNode("Dead"))
            {
                if (ImGui::Button("Reset"))
                {
                    deadParms = Dead{};
                    m_pbr_data_override.dissolveThreshold = 0;
                }
                ImGui::Checkbox("isDead", &deadParms.isDead);
                ImGui::DragFloat("dissolveThreshold", &m_pbr_data_override.dissolveThreshold, 0.1f, 0, 1.0f);
                ImGui::DragFloat("dissolveDuration", &deadParms.dissolveDuration, 0.1f, 0, 10.0f);
                ImGui::DragFloat("dissolveTimer", &deadParms.dissolveTimer, 0.1f, 0, 10.0f);
                ImGui::ColorEdit3("dissolveColor", &m_pbr_data_override.dissolveColor.x, ImGuiColorEditFlags_Float);
                ImGui::TreePop();
            }
            ImGui::TreePop();
        }
        if (ImGui::TreeNode("Attacking Turn Limits"))
        {
            for (auto& [actionName, params] : attackTurn.ParamsByAction)
            {
                ImGui::PushID(actionName.c_str());
                if (ImGui::TreeNode(actionName.c_str()))
                {
                    static char pivotBoneBuffer[128];
                    strcpy_s(pivotBoneBuffer, params.PivotBone.c_str());

                    if (ImGui::InputText("Pivot", pivotBoneBuffer, IM_ARRAYSIZE(pivotBoneBuffer)))
                    {
                        params.PivotBone = pivotBoneBuffer;
                    }
                    ImGui::DragFloat("AimOffset", &params.AimOffsetDegrees, 0.1, -180, 180);
                    ImGui::DragFloat("AttackTurn Speed", &params.Speed, 0.1, 0, 180);
                    ImGui::DragFloat("Left max angle", &params.LeftMaxAngle, 0.5f, 0.0f, 180.0f);
                    ImGui::DragFloat("Right max angle", &params.RightMaxAngle, 0.5f, 0.0f, 180.0f);
                    ImGui::TextUnformatted("0 disables that direction.");
                    ImGui::TreePop();
                }
                ImGui::PopID();
            }
            ImGui::TreePop();
        }

        c_combatComp.DrawDebugGUI("Boss_");

        if (ImGui::TreeNode("Boss Special Attack"))
        {
            m_specialAttack.DrawDebugGUI();
            if (ImGui::TreeNode("Jump Parms"))
            {
                ImGui::DragFloat("jumpHeight",&jumpParms.jumpP1Height,0.01f, 0.0f, 30.0f);
                ImGui::DragFloat("riseDuration",&jumpParms.riseDuration,0.05f, 0.0f, 3.0f);

                ImGui::DragFloat("hoverDuration",&jumpParms.hoverDuration,0.01f, 0.0f, 100.0f);
                ImGui::DragFloat("diveGravity",&jumpParms.diveGravity,0.01f, -100.0f, 0.0f);
                ImGui::DragFloat("diveInitialSpeed",&jumpParms.diveInitialSpeed,0.01f, 0.0f, 100.0f);
                ImGui::DragFloat("attackBeginHeight",&jumpParms.attackBeginHeight,0.01f, 0.0f, 100.0f);
                ImGui::DragFloat("footleftTime",&jumpParms.takeoffNormalizedTime, 0.01f, 0.0f, 1.0f);

                ImGui::Checkbox("comboOnlyPhase2", &jumpParms.comboOnlyPhase2);
                ImGui::DragFloat("comboCheckNormalizedTime",&jumpParms.comboCheckNormalizedTime, 0.01f, 0.0f, 1.0f);

                ImGui::Spacing();
                ImGui::Text("Phase 2");
                ImGui::Separator();

                ImGui::DragFloat("jumpHeight", &jumpParms.jumpP2Height, 0.01f, 0.0f, 30.0f);
                ImGui::DragFloat("Offscreen Hover",&jumpParms.offscreenHoverDuration,0.01f, 0.0f, 3.0f);
                ImGui::DragFloat("Warning Duration",&jumpParms.warningDuration,0.01f, 0.0f, 3.0f);

                ImGui::DragFloat("Warning Fade Out Time",&jumpParms.warningFadeOutTime,0.01f, 0.0f, 1.0f);

                ImGui::Separator();
                ImGui::Text("Current Phase: %d",static_cast<int>(jumpPhase));
                ImGui::Text("Hover Remaining: %.2f",jumpParms.hoverRemaining);
                ImGui::Text("Vertical Velocity: %.2f",c_movementComp.MovementData.velocity.y);
                ImGui::Text("Tracking: %s",jumpParms.trackPlayerInHover ? "Yes" : "No");
                ImGui::Text("Warning Active: %s",jumpParms.dropWarningActive ? "Yes" : "No");
                ImGui::Text("Warning Remaining: %.2f",jumpParms.warningRemaining);
                ImGui::Text("Warning Position: %.2f, %.2f, %.2f",jumpParms.dropWarningPosition.x,
                    jumpParms.dropWarningPosition.y,jumpParms.dropWarningPosition.z);

                ImGui::TreePop();
            }
            ImGui::TreePop();
        }
        if (ImGui::TreeNode("HitBox"))
        {
            c_combatComp.DrawDebugCapsuleGUI(BoxType::Hitbox);
            ImGui::TreePop();
        }
        if (ImGui::TreeNode("HurtBox"))
        {
            c_combatComp.DrawDebugCapsuleGUI(BoxType::Hurtbox);
            ImGui::TreePop();
        }
        
        ImGui::TreePop();
    }
    if (ImGui::TreeNode("Boss Particle"))
    {
        c_particleRender->DrawBossDebugGUI();
        ImGui::TreePop();
    }
    if (ImGui::TreeNode("Navigation"))
    {
        ImGui::Text("Has Path: %s", navi.DebugHasPath ? "Yes" : "No");
        ImGui::Text("Move Forward: %s", navi.MoveForward ? "Yes" : "No");
        ImGui::Text("Remaining Distance: %.2f",navi.DebugRemainingDistance);
        ImGui::Text("Waypoint: %d / %d", static_cast<int>(navi.PointIndex),
            static_cast<int>(navi.Waypoints.size()));
        ImGui::Text("Repath Timer: %.2f", navi.RepathTimer);
        ImGui::Text("Path Age: %.2f", navi.PathAge);
        ImGui::Text("Stalled Time: %.2f", navi.Progress.StalledTime);

        ImGui::DragFloat("RepathInterval", &navi.RepathInterval, 0.01f, 0.0f, 30.0f);
        ImGui::DragFloat("navi.playerMoveThreshold", &navi.playerMoveThreshold, 0.01f, 0.0f, 30.0f);
        ImGui::DragFloat("navi.waypointRadius", &navi.waypointRadius, 0.01f, 0.0f, 30.0f);
        if (ImGui::TreeNode("Navigation Path"))
        {
            static bool showPath = true;
            const ArenaNavMesh& nav = Stage::Instance().GetNavigation();

            ImGui::Checkbox("Show Path", &showPath);

            ImGui::Text("Current Waypoints: %d",static_cast<int>(navi.Waypoints.size()));
            ImGui::Text("Current Index: %d",static_cast<int>(navi.PointIndex));
            ImGui::Text("Repath Timer: %.2f", navi.RepathTimer);

            const auto playerPos = Player::Instance().GetPosition();

            DirectX::XMFLOAT3 projected{};
            const bool projectedOK = nav.ProjectToArenaFloor(playerPos, projected, 2.0f);

            if (projectedOK)
            {
                const float offsetX = projected.x - playerPos.x;
                const float offsetZ = projected.z - playerPos.z;
                const float snapDistance = std::sqrt(offsetX * offsetX + offsetZ * offsetZ);
                ImGui::Text("Target Snap Distance: %.2f", snapDistance);
                ImGui::Text("Projected Goal XZ: %.2f, %.2f",
                    projected.x, projected.z);
            }

            if (showPath)
            {
                auto view = Camera::Instance().GetView();
                auto projection = Camera::Instance().GetProjection();

                DirectX::XMMATRIX VP =
                    DirectX::XMLoadFloat4x4(&view) *
                    DirectX::XMLoadFloat4x4(&projection);

                ImVec2 size = ImGui::GetIO().DisplaySize;

                auto ToScreen = [&](const DirectX::XMFLOAT3& p,
                    ImVec2& out) -> bool
                    {
                        DirectX::XMVECTOR world =
                            DirectX::XMVectorSet(p.x, p.y + 0.15f, p.z, 1.0f);

                        DirectX::XMVECTOR clip =
                            DirectX::XMVector4Transform(world, VP);

                        const float w = DirectX::XMVectorGetW(clip);

                        if (w <= 0.001f)
                            return false;

                        const float x = DirectX::XMVectorGetX(clip) / w;
                        const float y = DirectX::XMVectorGetY(clip) / w;
                        const float z = DirectX::XMVectorGetZ(clip) / w;

                        if (z < 0.0f || z > 1.0f)
                            return false;

                        out = {
                            (x * 0.5f + 0.5f) * size.x,
                            (1.0f - (y * 0.5f + 0.5f)) * size.y
                        };

                        return true;
                    };

                ImDrawList* draw = ImGui::GetForegroundDrawList();

                auto DrawPath = [&](const std::vector<DirectX::XMFLOAT3>& path,
                    size_t startIndex,
                    ImU32 color)
                    {
                        if (startIndex >= path.size())
                            return;

                        DirectX::XMFLOAT3 previous = Body.position;

                        for (size_t i = startIndex; i < path.size(); ++i)
                        {
                            ImVec2 a, b;

                            const bool visibleA = ToScreen(previous, a);
                            const bool visibleB = ToScreen(path[i], b);

                            if (visibleA && visibleB)
                            {
                                draw->AddLine(a, b, color, 3.0f);
                                draw->AddCircleFilled(b, 5.0f, color);
                            }

                            previous = path[i];
                        }
                    };

                // 黄色: Boss が現在追従している経路
                DrawPath(navi.Waypoints,navi.PointIndex,IM_COL32(255, 220, 0, 255));

                // 赤色: プレイヤーの現在位置
                ImVec2 playerScreen;
                if (ToScreen(playerPos, playerScreen))
                {
                    draw->AddCircleFilled(playerScreen, 7.0f,IM_COL32(255, 80, 80, 255));
                }
                // 紫色: NavMesh に投影した目標
                ImVec2 goalScreen;
                if (projectedOK && ToScreen(projected, goalScreen))
                {
                    draw->AddCircleFilled(goalScreen, 6.0f,IM_COL32(200, 80, 255, 255));
                }
            }

            ImGui::TreePop();
        }
        ImGui::TreePop();
    }
}

void Boss::RenderDebugPrimitive(const RenderContext& rc, ShapeRenderer* renderer)
{
    ID3D11DeviceContext* dc = Graphics::Instance().GetDeviceContext();

    Character::RenderDebugPrimitive(rc, renderer);

    c_combatComp.RenderDebugCapsule(renderer);

    m_bossAI.RenderDebugPrimitive(rc, renderer, Body.position, Body.angle.y, [this](const std::string& boneName) { return GetBodynodePostion(boneName); });


    renderer->Render(dc, rc.view, rc.projection);

}

void Boss::PrepareAnimationPreview()
{
    const float previewRate = c_animation.GetPlayBackRate();
    ResetAttackState();
    Character::PrepareAnimationPreview();
    c_animation.SetPlaybackRate(previewRate);
    m_bossAI.SetActing(false);
}

void Boss::FinishAnimationPreview()
{
    PrepareAnimationPreview();
    Character::FinishAnimationPreview();
    input.intent = BossIntent::Idle;
}

void Boss::ResetAnimationPreviewEffects()
{
    ResetAreaHitboxes();
    m_playbackController.SetRate(1.0f);
    m_energyChargeActive = false;
    m_specialAttack.ResetPreview();
    if (c_particleRender) c_particleRender->ResetAnimationPreview();
}

void Boss::ResetAnimationPreviewToggles()
{
   
    EffectSystem::Instance().Trail().StopAllTrails();
    c_ikComp.SetLookAtProfile("SpineChain", false);
    c_ikComp.RecoverLookAt("SpineChain");
    c_ikComp.ResetToDefaultProfile(true);
}

float Boss::AnimationPreviewDelta(float elapsedTime)
{
    m_playbackController.Update(elapsedTime);
    return elapsedTime * m_playbackController.GetRate();
}

void Boss::DispatchAnimationPreviewEvent(const AnimationEvent& event)
{
    nodePos.rightPinky = GetBodynodePostion("pinky_01_r");
    nodePos.rightMiddle = GetBodynodePostion("middle_metacarpal_r");
    m_bossAnim.GetEventDispatcher().Dispatch(event);
}

void Boss::ApplyAnimationPreviewIK(float elapsedTime)
{
    DirectX::XMFLOAT3 target = Player::Instance().GetPosition();
    target.y += 0.8f;
    c_ikComp.UpdateLookAtIK(elapsedTime, Body.transform, target, Body.model, true);
}

void Boss::TickAnimationPreviewEffects(float elapsedTime)
{
    UpdateAreaHitboxes();
    if (!c_particleRender) return;
    nodePos.rightPinky = GetBodynodePostion("pinky_01_r");
    nodePos.rightMiddle = GetBodynodePostion("middle_metacarpal_r");
    DirectX::XMFLOAT3 target = Player::Instance().GetPosition();
    target.y += 0.3f;
    if (m_energyChargeActive && elapsedTime > 0.0f)
    {
        c_particleRender->EmitEnergyFlame(nodePos.rightMiddle);
        c_particleRender->EmitEnergySmoke(nodePos.rightMiddle);
    }
    m_specialAttack.UpdatePreview(elapsedTime, target);
    RefreshAIContext();
}