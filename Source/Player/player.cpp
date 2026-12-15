#include "Player/player.h"
#include "Boss/Boss.h"
#include "Collision/Collision.h"
#include "Effect/EffectSystem.h"
#include "System/Graphics.h"
#include "System/ResourceManager.h"
#include "Camera/cameracontroller.h"
#include <algorithm>
#include <cassert>
#include <imgui.h>
#include <string>
#include <functional>
#include "Character/HitResultBuilder.h"
#include "System/AudioManager.h"

void Player::Initialize(const AttackDatabase* attackDatabase, const GameModeConfig& config)
{
    ID3D11Device* device = Graphics::Instance().GetDevice();
    m_modeConfig = config;
    //Load model
    {
        Body.model = ResourceManager::Instance().LoadModel(device, "Data/Model/Player/Aurora.glb");
    }

    // 初期状態
    {
        Body.scaleFactor = 0.6f;
        Body.position = { 19.261, 0.752, 1.269 };
        Body.angle = { 0, -1.554, 0 };
        
    }
    // Movement
    {
        c_movementComp = MovementComponent{};
        c_movementComp.MovementData.gravity = -0.5f;
        c_movementComp.MovementData.useTargetGroundVelocity = true;
        c_movementComp.MovementData.acceleration = 30.0f;

        m_inputComp = PlayerInputComponent{};
    }
    //status
    {
        c_combatComp = CombatComponent{};
        c_combatComp.Initialize(attackDatabase);
        c_combatComp.StatusData.maxHP = 100;
        c_combatComp.StatusData.health = c_combatComp.StatusData.maxHP;

        playerStamina = Stamina{};

        m_IsDead = false;
        m_hitReaction = HitReaction::none;
        executionParms = Execution{};
        m_executionAirState = ExecutionAirState::None;
    }
    //PBR
    {
        m_pbr_data_override = PBR_data_override{};
        m_pbr_data_override.roughness = 0.0f;
    }
    
    //Sperecast factor
    {
        c_movementComp.sphereCastFactor.sphereRadius = 0.27f;
        c_movementComp.sphereCastFactor.skinWidth = 0.04f;
        c_movementComp.sphereCastFactor.stepOffset = 0.19f;
        c_movementComp.sphereCastFactor.slopeLimit = 45.0f;
        c_movementComp.sphereCastFactor.mask = CollisionLayer::Layer_Player;
        c_movementComp.sphereCastFactor.debugRender = false;
    }

    //particle
    {
        c_particleRender = std::make_unique<ParticleRender>();
        c_particleRender->init();
    }

    //Animation
    {
        animationFactor = AnimationFactor{};

        c_animation.Initialize(Body.model.get());
        c_animation.SetRootMotionSourceNode("pelvis");
        c_animation.SetRootMotionRootNode("root");

        m_playAnim = PlayerAnimation{};
        m_playAnim.ResetRuntimeState();
        m_playAnim.Configure(c_animation);
        m_playAnim.SetActionStartedCallback([this](PlayerActionType action)
            {
                switch (action)
                {
                case PlayerActionType::Dash:
                    ConsumeStamina(playerStamina.dashCost);
                    break;

                case PlayerActionType::Dodge:
                    ConsumeStamina(playerStamina.dodgeCost);
                    break;

                case PlayerActionType::Counter:
                    ConsumeStamina(playerStamina.counterCost);
                    break;
                case PlayerActionType::Attack:
                    const AttackID attackID = c_animation.GetCurrentAttackID();
                    const AttackData* attack = c_combatComp.GetMutableAttackData(attackID);
                    ConsumeStamina(attack->stamiaCost);
                    break;
               
                }
            }
        );
        if (!c_animation.LoadAnimationProfile("Data/Json/PlayerAnim.json"))
            c_animation.SaveAnimationProfile("Data/Json/PlayerAnim.json");

        const bool blendConfigured = c_animation.ConfigureLocomotionBlend("RunLoop", "Sprint_0");
        c_animation.SetLocomotionRunCycleCount(3);
        c_animation.SetLocomotionPhaseOffset(0.50f);

        if (c_animation.Play("Idle",AnimationLayer::Base,true))
            c_animation.SetNormalizedTime(AnimationLayer::Base,0.0f);

        SetAnimationEvent();
    }
    //Bone
    {
        c_ikComp = IKComponent{};
        m_physicsBoneComp = PlayerPhysicsBoneComponent{};
    }

    SetCombatCapsule();
    m_physicsBoneComp.SetUpBone(Body.model.get());
    SetUpBone();
    SetUpTrail();
    ResetAttackState();
}

void Player::SetCombatCapsule()
{
        std::vector<Capsule> capsules;
    //hurtbox
    {
        //m_playerHurtBoxes.clear();
        Capsule hurtBox;
        hurtBox.boneName = "hurtbox";
        hurtBox.localOffset = { 0.07f, 0.990f, 0.0f };
        hurtBox.localAxis = { 0.0f, 1.0f, 0.0f };
        hurtBox.halfHeight = 0.28f;
        hurtBox.radius = 0.19f;
        hurtBox.type = BoxType::Hurtbox;
        capsules.push_back(hurtBox);
    }
    //hitbox
    {
        Capsule hitBox;
        hitBox.boneName = "VB root_weapon";
        hitBox.localOffset = { 0.0f, 0.02f, 0.66f };
        hitBox.localAxis = { 0.0f, 0.0f, 1.0f };
        hitBox.halfHeight = 0.40f;
        hitBox.radius = 0.07f;
        hitBox.type = BoxType::Hitbox;
        hitBox.boundAttackIDs = { AttackID::Player_Attack1,AttackID::Player_Attack2,AttackID::Player_Attack3,AttackID::Player_Attack4,AttackID::Player_JumpAttack};
        hitBox.hitWindow = HitWindowID::Normal;
        capsules.push_back(hitBox);

        hitBox.halfHeight = 0.70f;
        hitBox.boundAttackIDs = { AttackID::Player_StrongAttack };
        capsules.push_back(hitBox);

    }
    c_combatComp.SetCapsules(capsules);
}

void Player::SetUpBone()
{
    c_ikComp.SetupFootIK(Body.model,
        "thigh_l", "calf_l", "foot_l", "ball_l",
        "thigh_r", "calf_r", "foot_r", "ball_r",
        "pelvis");


    c_ikComp.RegisterLookAtProfile(Body.model, "HeadOnly",
        { { "neck_01", 0.15f },
    { "neck_02", 0.15f },
    { "head", 0.70f }
        });

    //additive hit reaction
    std::vector<const char*> upperBodyBones = {
   "spine_01","spine_02","spine_03",
    "clavicle_l","upperarm_l","lowerarm_l","hand_l",
    "clavicle_r","upperarm_r","lowerarm_r","hand_r",
    "neck_01","head" };
    c_animation.SetAdditiveMask(upperBodyBones, 1.0f);
}

void Player::SetAnimationEvent()
{
    auto& dispatcher = m_playAnim.GetEventDispatcher();

    dispatcher.Register("Death", [this](const AnimationEvent&)
        { m_IsDead = true; });

    dispatcher.Register("AttackStart", [this](const AnimationEvent&)
        {
            const auto& target = Boss::Instance().GetPosition();
            FaceLockOnBoss(target);
            AttackID attackID = c_animation.GetCurrentAttackID();

            c_combatComp.BeginAttack(attackID);
            EffectSystem::Instance().Trail().StopTrail(
                static_cast<int>(attackID));
        });

    dispatcher.Register("AttackEnd", [this](const AnimationEvent&)
        {  
            c_combatComp.EndAttack(); 

            const AttackID attackID = c_animation.GetCurrentAttackID();
            EffectSystem::Instance().Trail().StopTrail(
                static_cast<int>(attackID)); 
        });

    dispatcher.Register("HitStart", [this](const AnimationEvent& event)
        {c_combatComp.BeginHitWindow(HitWindowID::Normal); });

    dispatcher.Register("HitEnd", [this](const AnimationEvent&)
        {   c_combatComp.EndHitWindow(HitWindowID::Normal); });

    dispatcher.Register("DamegeClose", [this](const AnimationEvent&)
        {  c_combatComp.SetDamageInvincible(true); });

    dispatcher.Register("DamegeOpen", [this](const AnimationEvent&)
        {  c_combatComp.SetDamageInvincible(false); });

    dispatcher.Register("TrailOpen", [this](const AnimationEvent&)
        {
            const AttackID attackID = c_animation.GetCurrentAttackID();
            EffectSystem::Instance().Trail().StartTrail(static_cast<int>(attackID));
            AudioManager::Instance().Play(SoundID::PlayerAttack, false, true);

        });

    dispatcher.Register("TrailClose", [this](const AnimationEvent&)
        {
            const AttackID attackID = c_animation.GetCurrentAttackID();
            EffectSystem::Instance().Trail().StopTrail(static_cast<int>(attackID));
        });

    dispatcher.Register("CounterOpen", [this](const AnimationEvent&)
        {
            executionParms.counterSucceeded = false; 
            executionParms.counterWindowRemaining = 0.1f * m_modeConfig.playerParryWindowRate;
        });

    dispatcher.Register("ExecutionHit",
        [this](const AnimationEvent&)
        {
            const AttackID attackID = c_animation.GetCurrentAttackID();
            const AttackData* attack = c_combatComp.GetMutableAttackData(attackID);

            Boss::Instance().ApplyExecutionDamage(attack->damage);
            CameraController::Instance().PlayCameraShake(attack->CamShakeintensity, attack->CamShakeDuration);
            CameraController::Instance().PlayFovKick(-10.0f, 2.0f);
            AudioManager::Instance().Play(SoundID::PlayerExecution);
        });

    dispatcher.Register("SpeedDown", [this](const AnimationEvent&)
        {
            if (executionParms.counterSucceeded)
            {
                m_playbackController.SetRateForDuration(0.2f, 1.0f); 
                EffectSystem::Instance().PostProcess().SetPostProcess("Counter", {});
                AudioManager::Instance().Play(SoundID::PlayerHit, false, true);
            }
        });

    dispatcher.Register("Recovery", [this](const AnimationEvent&)
        {
                m_playbackController.SetRateForDuration(0.1f, 0.5f);
        });
}

void Player::SetUpTrail()
{
    std::string texture = "Data/TrailTexture/T_TrailMask_19.png";
    DirectX::XMFLOAT4 color0 = { 0.031f,0.173f,0.957f, 1.0f };
    DirectX::XMFLOAT4 color1 = { 0.694f,0.020f,0.843f, 1.0f };
    auto& trailManager = EffectSystem::Instance().Trail();

    trailManager.AddTrail(Body.model.get(), "Player", "Land", "weapon", texture, { 0, 0, 0 }, { 0, 0, 0 }, color0, color1,
        {
            static_cast<int>(AttackID::Player_Attack1),
            static_cast<int>(AttackID::Player_Attack2),
            static_cast<int>(AttackID::Player_Attack3),
            static_cast<int>(AttackID::Player_Attack4),
        },true, 1.5f,20);

    trailManager.AddTrail(Body.model.get(), "Player", "StrongAttack", "weapon", texture, { 0, 0, 0 }, { 0, 0, 0 }, color0, color1,
        {
            static_cast<int>(AttackID::Player_StrongAttack),
        }, true, 2.05f, 20);

    trailManager.AddTrail(Body.model.get(), "Player", "JumpAttack", "weapon", texture, { 0, 0, 0 }, { 0, 0, 0 }, color0, color1,
        {
            static_cast<int>(AttackID::Player_JumpAttack),
        }, true, 1.5f, 20);
}

void Player::SetCinematicTransform(const DirectX::XMFLOAT3& position,float yaw)
{
    Body.position = position;
    Body.angle.y = yaw;

    UpdateTransform();
    Body.model->UpdateTransform(Body.transform);
}

void Player::PlayCutsceneAnimation(const char* action)
{
    c_animation.Play(action,AnimationLayer::Base,true);
}

void Player::Finalize()
{
  
}

void Player::Update(float elapsedTime)
{
    if (m_cutsceneMode)
    {
        UpdateCutscene(elapsedTime);
        return;
    }

    if (!m_IsDead)
    {
        UpdateInternal(elapsedTime, false);
    }
}

void Player::UpdateAnimationEditor(float elapsedTime)
{
    UpdateInternal(elapsedTime, true);
}

void Player::UpdateInternal(float elapsedTime, bool editorPreview)
{
    PlayerInputState inputState = m_inputComp.ProcessInput();
    if (editorPreview)
    {
        inputState.attackPressed = false;
        inputState.strongAttackPressed = false;
        inputState.counterPressed = false;
        inputState.dodgePressed = false;
        c_movementComp.CancelBraking();
    }
    if (!editorPreview &&
        !HasStamina(playerStamina.jumpCost))
    {
        inputState.jumpPressed = false;
    }
    UpdateExecution(inputState);
    if (m_executionAirState == ExecutionAirState::None)
    {
        UpdateRunning(inputState, elapsedTime);
        InputMove(inputState, elapsedTime, editorPreview);
        InputJump(inputState, elapsedTime, editorPreview);
    }
    else
    {
        c_movementComp.Move(elapsedTime, 0, 0, 0);
    }
    if (editorPreview && IsAnimationPreview())
    {
        animationFactor.rootMotionMove = {};
        c_movementComp.UpdateVelocity(elapsedTime, animationFactor.rootMotionMove, Body.position, 
            [this]() { OnLanding(); });
        Character::UpdateAnimationPreview(elapsedTime);
        CollisionPlayerVsEnemy(elapsedTime);
        return;
    }
    if (!editorPreview) UpdateCounter(elapsedTime);
    UpdateAnimation(inputState, elapsedTime);
    UpdateStamina(elapsedTime);
    if (executionParms.active && c_animation.CurrentAction(AnimationLayer::Base) == "Execution" && c_animation.IsFinished(AnimationLayer::Base))
    {
        executionParms.active = false;
        Boss::Instance().FinishExecution();
        CameraController::Instance().EndExecutionCamera();
        m_executionAirState = ExecutionAirState::Falling;
        c_movementComp.MovementData.gravity = -16.0f;
        c_movementComp.MovementData.velocity.y = 0.0f;
        c_animation.Play("JumpFall",AnimationLayer::Base,true);
    }

    if (!editorPreview)
        UpdateExecutionAir(elapsedTime);
    c_movementComp.UpdateVelocity(elapsedTime, animationFactor.rootMotionMove, Body.position, [this]() { OnLanding(); });
    if (!editorPreview)
        UpdateExecutionAirAfterMove(elapsedTime);
    UpdateTransform();
    Body.model->UpdateTransform(Body.transform);

    //FootIK
    c_ikComp.UpdateFootIK(c_animation.GetfootIK(), Body.position, c_movementComp.sphereCastFactor.sphereRadius, Body.model, Body.transform);
    {
        DirectX::XMFLOAT3 BossPosition = Boss::Instance().GetBodynodePostion("spine_05");
        c_ikComp.UpdateLookAtIK(elapsedTime, Body.transform, BossPosition, Body.model);
    }
    
    Body.model->UpdateTransform(Body.transform);
    //particle
    {
        c_particleRender->Update(elapsedTime);
        c_particleRender->EmitArenaDust({ 0,0,0 }, elapsedTime);
    }
    c_combatComp.Update(elapsedTime, Body.model, Body.transform);

    m_physicsBoneComp.Update(elapsedTime,c_particleRender.get());

    if (!editorPreview) CollisionWeaponVsEnemy();
    if(!Boss::Instance().IsDead())CollisionPlayerVsEnemy(elapsedTime);
   
}

void Player::UpdateCutscene(float elapsedTime)
{

    c_animation.Update(elapsedTime, Body.transform);

    m_playAnim.ProcessAnimationEvent();

    // CutsceneActorTrack が制御
    (void)c_animation.ConsumeRootMotion();

    UpdateTransform();
    Body.model->UpdateTransform(Body.transform);

    if (c_particleRender)
        c_particleRender->Update(elapsedTime);
}

void Player::Render(const RenderContext& rc, ModelRenderer* renderer)
{

    if (m_pbr_data_override.usePBR == 0)
    {
        renderer->Draw(ShaderId::PBR, Body.model, m_pbr_data_override);
    }

    else if (m_pbr_data_override.usePBR == 1)
        renderer->Draw(ShaderId::Lambert, Body.model);
    
}


void Player::RenderShadow(const RenderContext& rc, ModelRenderer* renderer)
{
    renderer->Draw(ShaderId::ShadowmapCaster, Body.model, m_pbr_data_override);

}

void Player::RenderParticle(const RenderContext& rc)
{
    c_particleRender->Render(rc);
}



void Player::InputMove(const PlayerInputState& inputState, float elapsedTime,
    bool editorMovement)
{
    const float dt = (std::max)(0.0f, elapsedTime);
    const bool canMove = editorMovement || m_playAnim.CanMove();

    if (!canMove)
    {
        m_smoothedMove = { 0.0f, 0.0f };
        c_movementComp.MovementData.moveVecX = 0.0f;
        c_movementComp.MovementData.moveVecZ = 0.0f;
       
    }
    else
    {
        const float inputSq =
            inputState.moveVec.x * inputState.moveVec.x +
            inputState.moveVec.z * inputState.moveVec.z;

        const bool moving = inputSq > 0.0001f;
        const float responseTime = moving ? 0.07f : 0.10f;
        const float alpha = 1.0f - std::exp(-dt / responseTime);

        m_smoothedMove.x += (inputState.moveVec.x - m_smoothedMove.x) * alpha;
        m_smoothedMove.y += (inputState.moveVec.z - m_smoothedMove.y) * alpha;

        if (std::fabs(m_smoothedMove.x) < 0.01f)
            m_smoothedMove.x = 0.0f;

        if (std::fabs(m_smoothedMove.y) < 0.01f)
            m_smoothedMove.y = 0.0f;

        // Dash 速度を平滑化
        const float targetSpeed = playerStamina.isRunning
            ? m_inputComp.moveParams.runSpeed : m_inputComp.moveParams.walkSpeed;
        const float speedAlpha = 1.0f - std::exp(-dt / 0.12f);

        m_smoothedMoveSpeed += (targetSpeed - m_smoothedMoveSpeed) * speedAlpha;
        m_inputComp.moveParams.moveSpeed = m_smoothedMoveSpeed;
        c_movementComp.Move(elapsedTime,m_smoothedMove.x,m_smoothedMove.y,m_smoothedMoveSpeed);
        
    }
    if (editorMovement || m_playAnim.CanTurn())
    {
        c_movementComp.Turn(elapsedTime, Body.angle.y, inputState.moveVec.x, inputState.moveVec.z, DirectX::XMConvertToRadians(m_inputComp.moveParams.turnSpeed));
    }
}

void Player::UpdateRunning(const PlayerInputState& inputState,float elapsedTime)
{
    playerStamina.isRunning = false;

    // N を離すとスタミナ切れのロックを解除
    if (!inputState.dashPressed)
    {
        playerStamina.runExhausted = false;
        return;
    }

    // 移動していない場合は SP を消費しない
    const float moveLengthSq =
        inputState.moveVec.x * inputState.moveVec.x +
        inputState.moveVec.z * inputState.moveVec.z;

    if (moveLengthSq <= 0.20f * 0.20f)
        return;

    // 空中、または移動できない状態では消費しない
    if (!c_movementComp.MovementData.isGround || !m_playAnim.CanMove())
        return;

    if (playerStamina.runExhausted)
        return;

    // SP がなければ走るのを止める
    if (playerStamina.stamina <= 0.0f)
    {
        playerStamina.runExhausted = true;
        return;
    }

    // 毎秒一定量の SP を消費
    const float cost = playerStamina.dashCost * (std::max)(0.0f, elapsedTime);

    // 1 フレーム分の消費量に満たない場合は、残りの SP だけを消費
    ConsumeStamina((std::min)(cost, playerStamina.stamina));

    // SP が尽きたら強制的に走るのを止める
    if (playerStamina.stamina <= 0.0f)
    {
        playerStamina.runExhausted = true;
        return;
    }

    playerStamina.isRunning = true;
}

void Player::InputJump(const PlayerInputState& inputState, float elapsedTime,
    bool editorMovement)
{

    if (inputState.jumpPressed &&
        m_inputComp.moveParams.jumpCount < m_inputComp.moveParams.jumpLimit &&
        (editorMovement || m_playAnim.CanJump()))
    {
        if (editorMovement || ConsumeStamina(playerStamina.jumpCost))
        {
            ++m_inputComp.moveParams.jumpCount;

            c_movementComp.Jump(m_inputComp.moveParams.jumpSpeed);
        }
    }
    if (!c_movementComp.MovementData.isGround)
    {
        if (!editorMovement && m_playAnim.IsAttacking())
        {
            c_movementComp.MovementData.gravity = -16.0f;
        }
        else
        {
            c_movementComp.MovementData.gravity = -16.0f;
        }
    }
    else
    {
        c_movementComp.MovementData.gravity = -0.5f;        // 着地後に回復
    }
}

void Player::OnLanding()
{
    c_movementComp.MovementData.isGround = true;
    m_inputComp.moveParams.jumpCount = 0;
    EffectSystem::Instance().Trail().StopTrail(static_cast<int>(AttackID::Player_JumpAttack));
    if (m_executionAirState == ExecutionAirState::Falling)
    {
        
        m_executionAirState = ExecutionAirState::None;
        executionParms.riseRemaining = 0.0f;

        c_movementComp.MovementData.velocity.y = 0.0f;
        c_movementComp.MovementData.gravity = -0.5f;

        c_animation.Play("JumpRecovery",AnimationLayer::Base,true);
    }
}

void Player::UpdateStamina(float elapsedTime)
{
    if (m_playAnim.BlocksStaminaRecovery())
    {
        // 動作終了後、少し待ってから回復
        playerStamina.recoveryTimer = playerStamina.recoveryDelay;
        return;
    }

    float dt = (std::max)(0.0f, elapsedTime);

    if (playerStamina.recoveryTimer > 0.0f)
    {
        const float delayRemaining = playerStamina.recoveryTimer;
        playerStamina.recoveryTimer = (std::max)(0.0f,playerStamina.recoveryTimer - dt);
        dt = (std::max)(0.0f, dt - delayRemaining);
    }

    playerStamina.stamina = (std::min)
        (playerStamina.maxStamina, playerStamina.stamina + playerStamina.recoveryRate * dt);
}

bool Player::HasStamina(float cost) const
{
    return /*cost >= 0.0f &&*/
        playerStamina.stamina + 0.0001f >= cost;
}

bool Player::ConsumeStamina(float cost)
{
    if (!HasStamina(cost))
        return false;

    playerStamina.stamina = (std::max)(0.0f,playerStamina.stamina - cost);
    playerStamina.recoveryTimer = playerStamina.recoveryDelay;
    return true;
}

void Player::UpdateAnimation(const PlayerInputState& inputState, float elapsedTime)
{
    auto WorldToLocalMoveDir = [](float angleY, float vx, float vz) -> DirectX::XMFLOAT2
        {
            float s = sinf(angleY);
            float c = cosf(angleY);
            // forward = +Z, right = +X
            float localX = vx * c - vz * s; // 右
            float localZ = vx * s + vz * c; // 前方
            return { localX, localZ };
        };
    const bool canMove = m_playAnim.CanMove();
    const float moveX = canMove? m_smoothedMove.x: inputState.moveVec.x;
    const float moveZ = canMove? m_smoothedMove.y: inputState.moveVec.z;
    const auto local = WorldToLocalMoveDir(Body.angle.y, moveX, moveZ);

    const RootMotion rootMotion = c_animation.ConsumeRootMotion();
    AddRootMotion(rootMotion.translation,rootMotion.rootMotionScale);

    if (animationFactor.previewMode)
    {
        c_animation.Update(elapsedTime, Body.transform);   
        m_playAnim.ProcessAnimationEvent();
        return;                             
    }
    else
    {
        PlayerAnimationInput animInput{};
        animInput.localMove = local;
        animInput.verticalSpeed = c_movementComp.MovementData.velocity.y;
        animInput.grounded = c_movementComp.MovementData.isGround;

        animInput.canAffordCounter = HasStamina(playerStamina.counterCost);
        animInput.canAffordDodge = HasStamina(playerStamina.dodgeCost);

        const AttackID attackID = c_animation.GetCurrentAttackID();
        const AttackData* attack = c_combatComp.GetMutableAttackData(attackID);
        animInput.canAffordAttack = HasStamina(attack->stamiaCost);

        animInput.attackPressed = inputState.attackPressed && animInput.canAffordAttack;
        animInput.strongAttackPressed = inputState.strongAttackPressed && animInput.canAffordAttack;
        animInput.counterPressed = inputState.counterPressed && animInput.canAffordCounter;
        animInput.dodgePressed = inputState.dodgePressed && animInput.canAffordDodge;
        animInput.dashPressed = playerStamina.isRunning;
        animInput.jumpPressed = inputState.jumpPressed;

        animInput.hitReaction = m_hitReaction; 
        m_hitReaction = HitReaction::none;
        animInput.dead = c_combatComp.StatusData.health <= 0;

        const auto& velocity = c_movementComp.MovementData.velocity;
        const float currentSpeed = std::sqrt(velocity.x * velocity.x + velocity.z * velocity.z);
        animInput.horizontalSpeed = currentSpeed;
        
        c_animation.SetGameplayFloat("KnockbackDistanceProgress", c_movementComp.KnockbackDistanceProgress());
        c_animation.SetGameplayFloat("KnockbackFinished", c_movementComp.HasKnockbackFinished() ? 1.0f : 0.0f);
        c_animation.SetGameplayFloat("Grounded", animInput.grounded ? 1.0f : 0.0f);

        m_playAnim.Update(elapsedTime, animInput);
       
        m_playbackController.Update(elapsedTime);
        c_animation.SetPlaybackRate(c_animation.GetPlayBackRate() * m_playbackController.GetRate());
        c_animation.Update(elapsedTime, Body.transform);

        m_playAnim.ProcessAnimationEvent();
        if (m_playAnim.ConsumeRunFinishStarted())
        {
            c_movementComp.BeginBraking(m_inputComp.moveParams.baking);
        }
        
        const float moveInputSquared = inputState.moveVec.x * inputState.moveVec.x +
            inputState.moveVec.z * inputState.moveVec.z;
        if (m_playAnim.CanMove() && moveInputSquared > 0.20f * 0.20f)
        {
            c_movementComp.CancelBraking();
        }
    }
}

void Player::CollisionWeaponVsEnemy()
{
    void* bossPtr = &Boss::Instance();

    DirectX::XMFLOAT3 pushVector, impactPosition, impactDirection;

    const auto& bossHurtBoxes = Boss::Instance().GetCombat().GetActiveCapsules();

    for (const Capsule& hit : c_combatComp.GetActiveCapsules())
    {
        if (!hit.active || hit.type != BoxType::Hitbox)
            continue;

        if (c_combatComp.HasHitTarget(hit, bossPtr))
            continue;

        const AttackData* attack = c_combatComp.GetAttackDataForHitbox(hit);
        if (!attack)
            continue;

        if (hit.areaHitbox)
            continue;

        for (const Capsule& bossHurt : bossHurtBoxes)
        {
            if (!bossHurt.active || bossHurt.type != BoxType::Hurtbox)
                continue;

            if (!c_combatComp.SweptCapsuleVsCapsule(hit, bossHurt, pushVector,
                impactPosition, impactDirection))
            {
                continue;
            }

            HitResult result = CombatHit::BuildResult(*attack, impactPosition, impactDirection);

            Boss::Instance().GetCombat().ApplyDamage(result,
                [this](const HitResult& res) {Boss::Instance().OnDamage(res); },
                [this]() {Boss::Instance().OnDead(); });

            // 同じ Hit Window で重複してダメージを与えないよう、命中を記録
            c_combatComp.RecordHitTarget(hit, bossPtr);
            c_combatComp.MarkHitboxCollision(hit);


            // Effect

            DirectX::XMFLOAT3 slashDirection = impactDirection;

            if (hit.hasLastFrame)
            {
                const DirectX::XMVECTOR tipDelta = DirectX::XMVectorSubtract(
                    DirectX::XMLoadFloat3(&hit.worldEnd),
                    DirectX::XMLoadFloat3(&hit.lastWorldEnd));

                const float lengthSq = DirectX::XMVectorGetX(DirectX::XMVector3LengthSq(tipDelta));

                if (lengthSq > 0.000001f)
                {
                    DirectX::XMStoreFloat3(&slashDirection, DirectX::XMVector3Normalize(tipDelta));
                }
            }

            c_particleRender->EmitTreeHitImpact(impactPosition, impactDirection, slashDirection);


            CameraController::Instance().PlayCameraShake(attack->CamShakeintensity,
                attack->CamShakeDuration);

            m_playbackController.SetRateForDuration(attack->hitStopRate, attack->hitStopDuration);
            AudioManager::Instance().Play(SoundID::PlayerHit,false,true);
            return;
        }
    }
}

void Player::OnDamage(const HitResult& hitResult)
{
    //Hit Reaction
    {
        DirectX::XMVECTOR dir = (DirectX::XMLoadFloat3(&hitResult.hitDirection));
        DirectX::XMMATRIX transform = DirectX::XMLoadFloat4x4(&Body.transform);
        DirectX::XMVECTOR forward = transform.r[2];
        DirectX::XMVECTOR right = transform.r[0];

        dir = DirectX::XMVectorSetY(dir, 0.0f);
        forward = DirectX::XMVectorSetY(forward, 0.0f);
        right = DirectX::XMVectorSetY(right, 0.0f);

        if (DirectX::XMVectorGetX(DirectX::XMVector3LengthSq(dir)) < 0.000001f)
            dir = DirectX::XMVectorNegate(forward);
        dir = DirectX::XMVector3Normalize(dir);

        DirectX::XMVECTOR hitDir = DirectX::XMVectorNegate(dir);
        forward = DirectX::XMVector3Normalize(forward);
        right = DirectX::XMVector3Normalize(right);

        float forwardDot = DirectX::XMVectorGetX(DirectX::XMVector3Dot(forward, hitDir));
        float rightDot = DirectX::XMVectorGetX(DirectX::XMVector3Dot(right, hitDir));

        float knockbackDot = DirectX::XMVectorGetX(DirectX::XMVector3Dot(forward, dir));
        float knockbackSideDot = DirectX::XMVectorGetX(DirectX::XMVector3Dot(right, dir));

        DirectX::XMFLOAT3 pushDirection;
        DirectX::XMStoreFloat3(&pushDirection, dir);
        if (hitResult.playerReactionType == PlayerHitReactionType::KnockBack)
        {
            // dir はキャラクターが実際に吹き飛ばされる方向

            // 移動方向に応じて Knockback アニメーションを選択
            if (fabsf(knockbackDot) > fabsf(knockbackSideDot))
            {
                if (knockbackDot >= 0.0f)
                    m_hitReaction = HitReaction::KnockbackFwd;
                else
                    m_hitReaction = HitReaction::KnockbackBwd;
            }
            else
            {
                m_hitReaction = HitReaction::KnockbackSide;
            }

            c_movementComp.StartKnockback(pushDirection, hitResult.impulseHorizonForce, hitResult.KnockBackDistance, hitResult.impulseUpForce);
        }
        else if (hitResult.playerReactionType == PlayerHitReactionType::HeavyHit)
        {
            if (knockbackDot >= 0.0f)
                m_hitReaction = HitReaction::heavyHitFwd;
            else
                m_hitReaction = HitReaction::heavyHitBwd;
        }
        else if (hitResult.playerReactionType == PlayerHitReactionType::KnockDownSpot)
        {
            m_hitReaction = HitReaction::StandUpBack;
        }
        else if (hitResult.playerReactionType == PlayerHitReactionType::NormalHit)
        {
            // 通常の Hit: 水平方向に少しだけノックバックし、吹き飛ばさない
            DirectX::XMFLOAT3 impulse =
            {
                pushDirection.x * hitResult.impulseHorizonForce,
                0.0f,
                pushDirection.z * hitResult.impulseHorizonForce
            };

            c_movementComp.AddImpulse(impulse);
            if (!m_playAnim.IsKnockback())
            {
                if (fabsf(forwardDot) > fabsf(rightDot))
                {
                    if (forwardDot > 0.0f)
                        m_hitReaction = HitReaction::hitFront;
                    else
                        m_hitReaction = HitReaction::hitBack;
                }
                else
                {
                    if (rightDot > 0.0f)
                        m_hitReaction = HitReaction::hitRight;
                    else
                        m_hitReaction = HitReaction::hitLeft;
                }
            }
            else
            {
                m_playAnim.PlayAdditiveAction(hitResult.impulseHorizonForce);
            }
            
        }
    }

    EffectSystem::Instance().Trail().StopTrailByGroup("Player");
    c_combatComp.EndAttack();

}

void Player::OnDead()
{
    ResetAttackState();
    c_combatComp.StatusData.health = (std::max)(0, c_combatComp.StatusData.health);
}

void Player::CollisionPlayerVsEnemy(float elapsedTime)
{

    constexpr int solverIterations = 4;
    constexpr float epsilon = 0.0001f;
    constexpr float skin = 0.002f;

    //const auto& bossCapsules = Boss::Instance().GetHurtBox();
    const auto& bossCapsules = Boss::Instance().GetCombat().GetActiveCapsules();
    // 同じフレーム内で複数回解決し、接触している 2 つ以上の Boss capsule に対応する。
    for (int iteration = 0; iteration < solverIterations; ++iteration)
    {
        DirectX::XMFLOAT3 bestPush = {};
        float largestPushLength = 0.0f;
        bool foundCollision = false;

        for (const Capsule& playerBox : c_combatComp.GetActiveCapsules())
        {
            if (playerBox.type != BoxType::Hurtbox) continue;

            for (const Capsule& bossBox : bossCapsules)
            {
                if (bossBox.type != BoxType::Hurtbox) continue;
                DirectX::XMFLOAT3 push{};

                // A = Boss、B = Player。push は Player を Boss の外へ押し出す方向
                if (!Collision::IntersectCapsuleVsCapsule(
                    bossBox.worldStart,bossBox.worldEnd,bossBox.radius,
                    playerBox.worldStart,playerBox.worldEnd,playerBox.radius,
                    push))
                {
                    continue;
                }
                // Player は地面の XZ 方向だけを解決し、Y は変更しない
                push.y = 0.0f;

                const float pushLength = sqrtf(push.x * push.x + push.z * push.z);

                // 上下方向だけの接触は、地面の移動を妨げるものとして扱わない
                if (pushLength < epsilon)
                    continue;

                // 最も深く接触しているものを先に解決し、他の capsule を再確認
                if (pushLength > largestPushLength)
                {
                    largestPushLength = pushLength;

                    const float scale =(pushLength + skin) / pushLength;

                    bestPush =
                    {
                        push.x * scale,
                        0.0f,
                        push.z * scale
                    };

                    foundCollision = true;
                }
            }
        }
        if (!foundCollision)
            break;

        c_movementComp.MoveAndSlide(Body.position,bestPush, false, elapsedTime, [this]() { OnLanding(); });

        // Player の移動後、次の反復では新しい位置を使って Boss capsule を再確認
        UpdateTransform();
        Body.model->UpdateTransform(Body.transform);
        c_combatComp.SyncCapsulePositions(Body.model,Body.transform);
    }
}

void Player::UpdateCounter(float elapsedTime)
{
    if (executionParms.counterWindowRemaining > 0)
    {
        executionParms.counterWindowRemaining -= elapsedTime;
    }
}

bool Player::CounterAttack(const DirectX::XMFLOAT3& bossPosition)
{
    if (!IsCounterActive())return false;
    if (executionParms.counterWindowRemaining <= 0) return false;


    if (c_animation.CurrentAction(AnimationLayer::Base) != "Counter") return false;

    const DirectX::XMFLOAT3 playerPosition = GetPosition();

    DirectX::XMVECTOR toBoss = DirectX::XMVectorSet(
        bossPosition.x - playerPosition.x,
        0.0f,
        bossPosition.z - playerPosition.z,
        0.0f);

    const float yaw = Body.angle.y;
    DirectX::XMVECTOR forward = DirectX::XMVectorSet(sinf(yaw),0.0f,cosf(yaw),0.0f);

    if (DirectX::XMVectorGetX(DirectX::XMVector3LengthSq(toBoss)) < 0.0001f)
        return false;

    toBoss = DirectX::XMVector3Normalize(toBoss);

    float dot = DirectX::XMVectorGetX(DirectX::XMVector3Dot(forward, toBoss));

    // dot < -1.0 -> 360 度
    if (dot < 0.4f) return false;

    // パリィ成功は 1 つの window につき 1 回だけ
    executionParms.counterWindowRemaining = 0.0f;
    executionParms.counterSucceeded = true;
    ConsumeStamina(-playerStamina.counterCost);

    return true;
}

void Player::UpdateExecution(const PlayerInputState& inputState)
{
    const auto& currentAction = c_animation.CurrentAction(AnimationLayer::Base);

    const bool canStartExecution =
        currentAction == "Idle" || currentAction == "RunStart" || currentAction == "RunLoop" ||
        currentAction == "RunFinish";

    if (!executionParms.active && inputState.attackPressed && canStartExecution && 
        Boss::Instance().CanBeExecuted(Body.position, Body.angle.y))
    {
        if (m_playAnim.StartExecution())
        {
            const auto& target = Boss::Instance().GetStunPoint();
            FaceLockOnBoss(target);

            executionParms.active = true;

            m_executionAirState = ExecutionAirState::Rising;
            executionParms.riseRemaining = executionParms.riseDuration;

            auto& move = c_movementComp.MovementData;

            move.velocity.x = 0.0f;
            move.velocity.z = 0.0f;
            move.velocity.y = executionParms.riseSpeed;

            move.gravity = 0.0f;
            move.isGround = false;

            move.moveVecX = 0.0f;
            move.moveVecZ = 0.0f;

            c_movementComp.CancelBraking();
            
            // 前の動作から残った移動量をクリア
            animationFactor.rootMotionMove = {};
            Boss::Instance().BeginExecution();
            
            CameraController::Instance().BeginExecutionCamera(Body.position,
                Boss::Instance().GetPosition());
        }
    }
}

void Player::UpdateExecutionAir(float elapsedTime)
{
    auto& move = c_movementComp.MovementData;

    switch (m_executionAirState)
    {
    case ExecutionAirState::Rising:
    {
        move.gravity = 0.0f;
        move.velocity.y = executionParms.riseSpeed;
        break;
    }

    case ExecutionAirState::Holding:
    {
        move.gravity = 0.0f;
        move.velocity.y = 0.0f;
        break;
    }

    case ExecutionAirState::Falling:
    {
        move.gravity = -16.0f;

        break;
    }

    case ExecutionAirState::None:
        break;
    }
}

void Player::UpdateExecutionAirAfterMove(float elapsedTime)
{
    if (m_executionAirState != ExecutionAirState::Rising)
        return;

    executionParms.riseRemaining -= elapsedTime;

    if (executionParms.riseRemaining <= 0.0f)
    {
        executionParms.riseRemaining = 0.0f;
        m_executionAirState = ExecutionAirState::Holding;

        auto& move = c_movementComp.MovementData;

        move.velocity.y = 0.0f;
        move.gravity = 0.0f;
    }
}

void Player::FaceLockOnBoss(const DirectX::XMFLOAT3& targetPosition)
{
    if (!CameraController::Instance().IsLockOn()) return;

    if (c_combatComp.StatusData.health <= 0 ||
        Boss::Instance().GetCombat().StatusData.health <= 0) return;

    //const auto& target = Boss::Instance().GetPosition();
    const float dx = targetPosition.x - Body.position.x;
    const float dz = targetPosition.z - Body.position.z;
    const float distanceSquared = dx * dx + dz * dz;
    if (distanceSquared < 0.0001f) return;

    Body.angle.y = std::atan2(dx, dz);
}

void Player::ResetAttackState()
{
    c_combatComp.EndAttack();

    EffectSystem::Instance().Trail().StopTrailByGroup("Player");

    c_ikComp.SetLookAtProfile("HeadOnly", false);
    c_ikComp.RecoverLookAt("HeadOnly");
    c_ikComp.ResetToDefaultProfile(true);

    m_playbackController.SetRate(1.0f);
    c_animation.SetPlaybackRate(1.0f);
}

void Player::DrawDebugGUI()
{
    Character::DrawDebugGUI("-Player");
    std::string label = "-Player ";
    
    if (ImGui::TreeNode(reinterpret_cast<const char*>("Movement")))
    {
        const auto moveInput = m_inputComp.CalculateMoveVec();
        ImGui::Text("Input XZ: %.2f, %.2f", moveInput.x, moveInput.z);
        ImGui::Text("Horizontal speed: %.2f | Brake remaining: %.3fs",
            std::sqrt(c_movementComp.MovementData.velocity.x * c_movementComp.MovementData.velocity.x +c_movementComp.MovementData.velocity.z * c_movementComp.MovementData.velocity.z), c_movementComp.MovementData.brakeRemaining);
        ImGui::Checkbox(("isGround" + label).c_str(), &c_movementComp.MovementData.isGround);
        ImGui::SliderInt(("jumpCount" + label).c_str(), &m_inputComp.moveParams.jumpCount, 0, m_inputComp.moveParams.jumpLimit);
        ImGui::DragFloat(("jumpSpeed" + label).c_str(), &m_inputComp.moveParams.jumpSpeed, 0.1f, 0.0f, 20.0f);
        ImGui::DragFloat(("gravity" + label).c_str(), &c_movementComp.MovementData.gravity, 0.1f, -30.0f, 0.0f);

        ImGui::DragFloat3(("velocity" + label).c_str(), &c_movementComp.MovementData.velocity.x, 1.0f, 1.0f, 30.0f);
        ImGui::DragFloat(("accel" + label).c_str(), &c_movementComp.MovementData.acceleration, 1.0f, 1.0f, 60.0f);
        ImGui::DragFloat(("friction" + label).c_str(), &c_movementComp.MovementData.friction, 1.0f, 1.0f, 20.0f);
        ImGui::DragFloat(("airControl" + label).c_str(), &c_movementComp.MovementData.airControl, 1.0f, 1.0f, 30.0f);
        ImGui::DragFloat(("Walk Speed" + label).c_str(), &m_inputComp.moveParams.walkSpeed, 1.0f, 1.0f, 30.0f);
        ImGui::DragFloat(("Run Speed" + label).c_str(), &m_inputComp.moveParams.runSpeed, 1.0f, 1.0f, 30.0f);
        //ImGui::DragFloat(("accelSpeed" + label).c_str(), &accelSpeed, 1.0f, 1.0f, 30.0f);
        ImGui::DragFloat(("turnSpeed" + label).c_str(), &m_inputComp.moveParams.turnSpeed, 1.0f, 1.0f);
        ImGui::DragFloat(("baking" + label).c_str(), &m_inputComp.moveParams.baking, 0.1f,0.0f, 1.0f);

        
        ImGui::TreePop();
    }
    if (ImGui::TreeNode("Player Animation"))
    {
        m_playAnim.DrawDebugGUI();
        
        ImGui::TreePop();
    }
    if (ImGui::TreeNode("Player Combat"))
    {
        if (ImGui::TreeNode("Status"))
        {
            ImGui::Separator();
            ImGui::Text("HP");
            ImGui::Separator();
            int Hp = Boss::Instance().GetCombat().StatusData.health;
            ImGui::Checkbox("Death", &m_IsDead);
            ImGui::SliderInt("Boss HP", &Hp, 0, 100);
            ImGui::DragInt("Player MaxHP", &c_combatComp.StatusData.maxHP, 1, 0, c_combatComp.StatusData.maxHP);
            ImGui::DragInt("Player current HP", &c_combatComp.StatusData.health, 1, 0, c_combatComp.StatusData.maxHP);
            ImGui::Separator();
            ImGui::Text("SP");
            ImGui::Separator();
            ImGui::DragFloat("Player MaxSP", &playerStamina.maxStamina, 1, 0, playerStamina.maxStamina);
            ImGui::DragFloat("Player current SP", &playerStamina.stamina, 1, 0, playerStamina.maxStamina);
            ImGui::DragFloat("SP recoveryRate", &playerStamina.recoveryRate, 0.1, 0);
            ImGui::DragFloat("SP recoveryDelay", &playerStamina.recoveryDelay, 0.01, 0); 
            ImGui::DragFloat("SP counterCost", &playerStamina.counterCost, 0.1, 0);
            ImGui::DragFloat("SP dodgeCost", &playerStamina.dodgeCost, 0.1, 0);
            ImGui::DragFloat("SP dashCost", &playerStamina.dashCost, 0.1, 0);

            ImGui::Separator();
            ImGui::Text("Execution");
            ImGui::Separator();
            ImGui::DragFloat("Execution Rise Speed", &executionParms.riseSpeed, 0.1f, 0.0f, 10.0f);

            ImGui::DragFloat("Execution Rise Duration", &executionParms.riseDuration, 0.01f, 0.0f, 2.0f);
            ImGui::TreePop();
        }
        c_combatComp.DrawDebugGUI("Player_");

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

    if (ImGui::TreeNode("PhysicsBone"))
    {
        m_physicsBoneComp.DrawDebugGUI();
        ImGui::TreePop();
    }

    if (ImGui::TreeNode("Particle"))
    {
        
        c_particleRender->DrawPlayerDebugGUI();
        ImGui::TreePop();
    }

}

void Player::RenderDebugPrimitive(const RenderContext& rc, ShapeRenderer* renderer)
{
    ID3D11DeviceContext* dc = Graphics::Instance().GetDeviceContext();

    Character::RenderDebugPrimitive(rc, renderer);
    
    m_physicsBoneComp.RenderDebugPrimitive(rc, renderer);
    // hurtbox を描画
    c_combatComp.RenderDebugCapsule(renderer);
    renderer->Render(dc, rc.view, rc.projection);
}

void Player::PrepareAnimationPreview()
{
    Character::PrepareAnimationPreview();
    m_playbackController.SetRate(1.0f);
    executionParms.counterWindowRemaining = 0.0f;
    executionParms.counterSucceeded = false;
    EffectSystem::Instance().Trail().StopAllTrails();
}

void Player::FinishAnimationPreview()
{
    PrepareAnimationPreview();
    Character::FinishAnimationPreview();
}


void Player::ResetAnimationPreviewEffects()
{
    m_playbackController.SetRate(1.0f);
}

void Player::ResetAnimationPreviewToggles()
{
    EffectSystem::Instance().Trail().StopAllTrails();
    c_ikComp.footIK.hipsOffset = {};
}

float Player::AnimationPreviewDelta(float elapsedTime)
{
    m_playbackController.Update(elapsedTime);
    return elapsedTime * m_playbackController.GetRate();
}

void Player::DispatchAnimationPreviewEvent(const AnimationEvent& event)
{
    m_playAnim.GetEventDispatcher().Dispatch(event);
}

void Player::ApplyAnimationPreviewIK(float elapsedTime)
{
    c_ikComp.UpdateFootIK(c_animation.GetfootIK(), Body.position,
        c_movementComp.sphereCastFactor.sphereRadius, Body.model, Body.transform);
    c_ikComp.UpdateLookAtIK(elapsedTime, Body.transform,
        Boss::Instance().GetBodynodePostion("spine_05"), Body.model);
}

void Player::TickAnimationPreviewEffects(float elapsedTime)
{
    if (c_particleRender) c_particleRender->Update(elapsedTime);
}
