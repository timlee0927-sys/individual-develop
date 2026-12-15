#include "playerAnimation.h"
#include <algorithm>
#include <cmath>
#include <imgui.h>
#include "System/AudioManager.h"
namespace
{
    namespace Action
    {
        constexpr const char* Idle = "Idle";
        constexpr const char* Walk = "Walk";
        constexpr const char* RunStart = "RunStart";
        constexpr const char* RunLoop = "RunLoop";
        constexpr const char* RunFinish = "RunFinish";
        constexpr const char* Dash = "Dash";

        constexpr const char* Attack1 = "Attack1";
        constexpr const char* Attack2 = "Attack2";
        constexpr const char* Attack3 = "Attack3";
        constexpr const char* Attack4 = "Attack4";
        constexpr const char* StrongAttack = "StrongAttack";

        constexpr const char* Counter = "Counter";
        constexpr const char* Execution = "Execution";

        constexpr const char* DodgeF = "DodgeF";
        constexpr const char* DodgeB = "DodgeB";
        constexpr const char* DodgeL = "DodgeL";
        constexpr const char* DodgeR = "DodgeR";

        constexpr const char* JumpStart = "JumpStart";
        constexpr const char* JumpRise = "JumpRise";
        constexpr const char* JumpFall = "JumpFall";
        constexpr const char* JumpRecovery = "JumpRecovery";
        constexpr const char* JumpAttack = "JumpAttack";

        constexpr const char* HitFront = "HitFront";
        constexpr const char* HitBack = "HitBack";
        constexpr const char* HitRight = "HitRight";
        constexpr const char* HitLeft = "HitLeft";

        constexpr const char* heavyHitBwd = "heavyHitBwd";
        constexpr const char* heavyHitFwd = "heavyHitFwd";

        constexpr const char* KnockbackBwd = "Knockback_Bwd";
        constexpr const char* KnockbackFwd = "Knockback_Fwd";
        constexpr const char* Knockdown = "Knockdown";
        constexpr const char* KnockbackSide = "KnockbackSide";

        constexpr const char* StandUpFront = "StandUpFront";
        constexpr const char* StandUpBack = "StandUpBack";

        constexpr const char* Death = "Death";
    }

    constexpr float InputBufferSeconds = 0.18f;
    constexpr float MoveDeadZone = 0.20f;
    constexpr float FallVelocityThreshold = -1.0f;

    bool IsKnockbackAction(const std::string& action)
    {
        return action == Action::KnockbackBwd || action == Action::KnockbackFwd || action == Action::KnockbackSide;
    }
    bool IsAttackAction(const std::string& action)
    {
        return action == Action::Attack1 || action == Action::Attack2 || action == Action::Attack3 || action == Action::Attack4 || action == Action::JumpAttack || action == Action::StrongAttack;
    }
    bool IsHitAction(const std::string& action)
    {
        return action == Action::HitFront ||action == Action::HitBack ||
            action == Action::HitLeft ||action == Action::HitRight || action == Action::heavyHitBwd || action == Action::heavyHitFwd;
    }

    bool IsHardReaction(HitReaction reaction)
    {
        return reaction == HitReaction::KnockbackFwd || reaction == HitReaction::KnockbackBwd ||
            reaction == HitReaction::KnockbackSide || reaction == HitReaction::StandUpBack;
    }
}

void PlayerAnimation::Configure(CharacterAnimationController& animation)
{
    m_animation = &animation;
    // 動作 key、glb clip 名、loop、root、footIK、速度、blend 時間、再生後の次の動作、In、Out、event
    // Locomotion ------------------------------------------------------------
    animation.AddAction({ .name = Action::Idle,    .clipName = "Idle50",       .loop = true,.footIK = true,  .blendInSeconds = 0.30f });

    animation.AddAction({ .name = Action::Walk,  .clipName = "Walking",       .loop = true, .blendInSeconds = 0.30f });

    animation.AddAction({ .name=Action::RunStart, .clipName="JogFwdStart73", .blendInSeconds=0.12f, .nextAction=Action::RunLoop, .AnimationInTime=0.21f });

    animation.AddAction({ .name=Action::RunLoop,  .clipName="Jog_Fwd_66",       .loop=true,.blendInSeconds = 0.30f });

    animation.AddAction({ .name = Action::RunFinish,  .clipName = "Ability_Q_Stop_12",.footIK = true,.speed = 1.5f, .blendInSeconds = 0.18f, .nextAction = Action::Idle });

    animation.AddAction({ .name = Action::Dash,  .clipName = "Sprint_0",       .loop = true,.blendInSeconds = 0.30f });
    
    // Attack Combo ----------------------------------------------------------------
    animation.AddAction({ .name = Action::Attack1, .clipName = "Primary_Attack_Slow_A_135", .attackID = AttackID::Player_Attack1, .speed = 1.0f,.blendInSeconds = 0.06f, 
        .events={{ "AttackStart", 0.0f },{ "AttackEnd", .99f }, { "HitStart", .20f }, { "HitEnd", .26f }, { "ComboOpen", .5f }, { "ComboClose", .705f },{ "DodgeCancelOpen", .50f },{ "CounterCancelOpen", .50f },{ "TrailOpen", .17f }, { "TrailClose", .40f } },
        .actionLock = {.lockMove = true, .lockTurn = true, .lockJump = true} });

    animation.AddAction({ .name=Action::Attack2, .clipName="Primary_Attack_Slow_B_143", .attackID = AttackID::Player_Attack2,.blendInSeconds=0.06f,
        .events={ { "AttackStart", 0.0f },{ "AttackEnd", .99f },{ "HitStart", .185f }, { "HitEnd", .25f }, { "ComboClose", .0f } ,
    { "ComboOpen", .5f }, { "ComboClose", .80f },{ "DodgeCancelClose", .0f }, { "DodgeCancelOpen", .50f },{ "CounterCancelClose", .0f }, { "CounterCancelOpen", .50f },{ "TrailOpen", .14f }, { "TrailClose", .5f } },
        .actionLock = {.lockMove = true, .lockTurn = true, .lockJump = true} });

    animation.AddAction({ .name=Action::Attack3, .clipName="Primary_Attack_Slow_C_151", .attackID = AttackID::Player_Attack3, .blendInSeconds=0.06f,
        .events={ { "AttackStart", 0.0f },{ "AttackEnd", .99f }, { "HitStart", .175f }, { "HitEnd", .25f }, { "ComboClose", .0f } ,{ "ComboOpen", .5f }, { "ComboClose", .80f },{ "DodgeCancelClose", .0f }, { "DodgeCancelOpen", .50f },{ "CounterCancelClose", .0f }, { "CounterCancelOpen", .50f },{ "TrailOpen", .12f }, { "TrailClose", .50f } },
        .actionLock = {.lockMove = true, .lockTurn = true,.lockJump = true} });

    animation.AddAction({ .name=Action::Attack4, .clipName="Primary_Attack_Slow_D_157", .attackID = AttackID::Player_Attack4, .blendInSeconds=0.06f,
        .events = { { "AttackStart", 0.0f },{ "AttackEnd", .99f }, { "HitStart", .095f }, { "HitEnd", .145f }, { "ComboClose", .0f },{ "DodgeCancelClose", .0f }, { "DodgeCancelOpen", .5f },{ "CounterCancelClose", .0f }, { "CounterCancelOpen", .5f },{ "TrailOpen", .08f }, { "TrailClose", .30f } },
        .actionLock = {.lockMove = true, .lockTurn = true,.lockJump = true} });

    animation.AddAction({ .name=Action::StrongAttack, .clipName="StrongAttack", .attackID = AttackID::Player_StrongAttack,.rootMotion = true,.rootMotionScale = 1.0f, .speed = 1.5f,.blendInSeconds=0.3f,.AnimationOutTime = 0.85f,
        .events = { { "AttackStart", 0.0f },{ "AttackEnd", .85f }, { "HitStart", .5f }, { "HitEnd", .6f }, { "ComboClose", .0f },{ "DodgeCancelClose", .0f }, { "DodgeCancelOpen", .7f },{ "CounterCancelClose", .0f }, { "CounterCancelOpen", .7f },{ "TrailOpen", .5f }, { "TrailClose", .6f },{ "Recovery", .6f } },
        .actionLock = {.lockMove = true, .lockTurn = true,.lockJump = true} });

    //counter ----------------------------------------------------------------
    animation.AddAction({ .name = Action::Counter, .clipName = "Primary_Attack_Fast_C_127", .blendInSeconds = 0.1f,.AnimationOutTime = 0.8f,
        .events = { { "CounterOpen", 0.0f}, {"SpeedDown", 0.28f } },
       .actionLock = {.lockMove = true, .lockTurn = true, .lockAttack = true, .lockDodge = true, .lockJump = true, .lockCounter = true } });

    //Execution----------------------------------------------------------------
    animation.AddAction({ .name = Action::Execution, .clipName = "Ability_R_18", .attackID = AttackID::Player_Execution,.speed = 0.5f,.blendInSeconds = 0.06f,.AnimationInTime = 0.1f,.AnimationOutTime = 0.4f,
       .events = { { "ExecutionHit", 0.32f } },
      .actionLock = {.lockMove = true, .lockTurn = true, .lockAttack = true, .lockDodge = true, .lockJump = true, .lockCounter = true } });

    // Dodge ------------------------------------------------------------------
    animation.AddAction
    ({ .name = Action::DodgeF, .clipName ="RM_Roll_front_0", .rootMotion = true, .speed = 1.7f, .blendInSeconds = 0.12f, .nextAction = Action::Idle,
        .events = { { "DamegeClose", .02f },{ "DamegeOpen", .33f },  },
        .actionLock = {.lockMove = true, .lockTurn = true, .lockAttack = true, .lockDodge = true, .lockJump = true, .lockCounter = true } });

    animation.AddAction({ .name=Action::DodgeB, .clipName="RM_Roll_back_0",  .rootMotion=true, .speed=1.7f, .blendInSeconds=0.12f, .nextAction=Action::Idle, 
         .events = { { "DamegeClose", .02f },{ "DamegeOpen", .33f },  },
        .actionLock = {.lockMove = true, .lockTurn = true, .lockAttack = true, .lockDodge = true, .lockJump = true, .lockCounter = true } });

    animation.AddAction({ .name=Action::DodgeL, .clipName="RM_Roll_left1_0", .rootMotion=true, .speed=1.7f, .blendInSeconds=0.12f, .nextAction=Action::Idle, 
         .events = { { "DamegeClose", .02f },{ "DamegeOpen", .33f },  },
        .actionLock = {.lockMove = true, .lockTurn = true, .lockAttack = true, .lockDodge = true, .lockJump = true, .lockCounter = true } });

    animation.AddAction({ .name=Action::DodgeR, .clipName="RM_Roll_right_0", .rootMotion=true, .speed=1.7f, .blendInSeconds=0.12f, .nextAction=Action::Idle,
         .events = { { "DamegeClose", .02f },{ "DamegeOpen", .33f },  },
        .actionLock = {.lockMove = true, .lockTurn = true, .lockAttack = true, .lockDodge = true, .lockJump = true, .lockCounter = true } });

    // Jump ------------------------------------------------------------------
    animation.AddAction({ .name=Action::JumpStart,    .clipName="Jump_Start_101",    .rootMotion=false, .speed=1.0f, .blendInSeconds=0.10f, .nextAction=Action::JumpRise, .actionLock = {.lockDodge = true, .lockJump = true, .lockCounter = true } });

    animation.AddAction
({ .name=Action::JumpRise,     .clipName="Jump_Apex_96",      .rootMotion=false, .speed=1.0f, .blendInSeconds=0.45f,.actionLock = {.lockDodge = true, .lockJump = true, .lockCounter = true } });

    animation.AddAction({ .name=Action::JumpFall,     .clipName="Jump_Land_97",      .rootMotion=false, .speed=1.0f, .blendInSeconds=0.5f,.actionLock = {.lockDodge = true, .lockJump = true, .lockCounter = true } });

    animation.AddAction({ .name=Action::JumpRecovery, .clipName="Jump_Recovery_99",  .rootMotion=false, .speed=3.0f, .blendInSeconds=0.21f, .nextAction=Action::Idle, .actionLock = {.lockDodge = true, .lockJump = true, .lockCounter = true } });

    animation.AddAction({ .name = Action::JumpAttack, .clipName = "Melee_Attack_Air_105", .attackID = AttackID::Player_JumpAttack, .speed = 1.5f, .blendInSeconds = 0.1f, /*.nextAction = Action::Idle,*/  .events = { { "AttackStart", 0.0f },{ "AttackEnd", .99f }, { "HitStart", .11f }, { "HitEnd", .24f }, { "ComboClose", .0f },{ "TrailOpen", .08f }, { "TrailClose", .30f } },
        .actionLock = { .lockTurn = true,.lockDodge = true,.lockJump = true, .lockCounter = true } });
    // Hit ---------------------------------------------------------
    animation.AddAction({ .name = Action::HitFront,   .clipName = "HitReact_Front_0", .rootMotion = false, .footIK = true, .blendInSeconds = 0.04f, .nextAction = Action::Idle, 
        .events = { { "DodgeCancelOpen", .1f },  }, .actionLock = {.lockMove = true, .lockTurn = true, .lockAttack = true, .lockDodge = false, .lockJump = true, .lockCounter = true } });

    animation.AddAction({ .name = Action::HitBack,   .clipName = "hitReact_Back_0", .rootMotion = false, .footIK = true, .blendInSeconds = 0.04f, .nextAction = Action::Idle,
        .events = { { "DodgeCancelOpen", .1f },  },.actionLock = {.lockMove = true, .lockTurn = true, .lockAttack = true, .lockDodge = false, .lockJump = true, .lockCounter = true } });

    animation.AddAction({ .name = Action::HitRight,   .clipName = "HitReact_Right_0", .rootMotion = false, .footIK = true, .blendInSeconds = 0.04f, .nextAction = Action::Idle, 
        .events = { { "DodgeCancelOpen", .1f },  },.actionLock = {.lockMove = true, .lockTurn = true, .lockAttack = true, .lockDodge = false, .lockJump = true, .lockCounter = true } });

    animation.AddAction({ .name = Action::HitLeft,   .clipName = "hitReact_Left_0", .rootMotion = false, .footIK = true, .blendInSeconds = 0.04f, .nextAction = Action::Idle, 
        .events = { { "DodgeCancelOpen", .1f },  },.actionLock = {.lockMove = true, .lockTurn = true, .lockAttack = true, .lockDodge = false, .lockJump = true, .lockCounter = true } });

    animation.AddAction({ .name = Action::heavyHitBwd,   .clipName = "Hit_back_Bwd", .rootMotion = true, .blendInSeconds = 0.04f, .nextAction = Action::Idle, .events = { { "DodgeCancelOpen", .5f },  },.actionLock = {.lockMove = true, .lockTurn = true, .lockAttack = true, .lockDodge = false, .lockJump = true, .lockCounter = true } });

    animation.AddAction({ .name = Action::heavyHitFwd,   .clipName = "Hit_back_Fwd", .rootMotion = true, .blendInSeconds = 0.04f, .nextAction = Action::Idle, .events = { { "DodgeCancelOpen", .5f },  },.actionLock = {.lockMove = true, .lockTurn = true, .lockAttack = true, .lockDodge = false, .lockJump = true, .lockCounter = true } });

    //knock back---------------------------------------------------------
    animation.AddAction({ .name = Action::KnockbackBwd,   .clipName = "Knockback_Bwd_102", .loop = false,  .blendInSeconds = 0.04f,.AnimationOutTime = 0.16f, /*.nextAction = Action::None,*/ .actionLock = {.lockMove = true, .lockTurn = true, .lockAttack = true, .lockDodge = true, .lockJump = true, .lockCounter = true },.sequenceName = "KnockbackRecovery" });

    animation.AddAction({ .name = Action::KnockbackFwd,   .clipName = "Knockback_Fwd_103", .loop = false,  .blendInSeconds = 0.04f, /*.nextAction = Action::None,*/ .actionLock = {.lockMove = true, .lockTurn = true, .lockAttack = true, .lockDodge = true, .lockJump = true, .lockCounter = true } ,.sequenceName = "KnockbackRecoveryFwd" });
    animation.AddAction({ .name = Action::Knockdown,   .clipName = "DeathGround_0", .rootMotion = false,  .blendInSeconds = 0.2f, .AnimationInTime = 0.45f,/*.nextAction = Action::None,*/ .actionLock = {.lockMove = true, .lockTurn = true, .lockAttack = true, .lockDodge = true, .lockJump = true, .lockCounter = true } });

    animation.AddAction({ .name = Action::KnockbackSide,   .clipName = "Jump_Pad_98", .loop = false,  .blendInSeconds = 0.04f, /*.nextAction = Action::None,*/ .actionLock = {.lockMove = true, .lockTurn = true, .lockAttack = true, .lockDodge = true, .lockJump = true, .lockCounter = true } ,.sequenceName = "KnockbackRecoveryFwd_Copy" });

    //standup---------------------------------------------------------
    animation.AddAction({ .name = Action::StandUpFront,   .clipName = "Stand_Up_Anim_0", .rootMotion = false,  .blendInSeconds = 0.15f, .AnimationOutTime = 0.8f,/*.nextAction = Action::None,*/ .actionLock = {.lockMove = true, .lockTurn = true, .lockAttack = true, .lockDodge = false, .lockJump = true, .lockCounter = true } });

    animation.AddAction({ .name = Action::StandUpBack,   .clipName = "Standing_Up_back_Anim_0", .rootMotion = false,  .blendInSeconds = 0.04f, .AnimationOutTime = 0.71f,/*.nextAction = Action::None,*/ .actionLock = {.lockMove = true, .lockTurn = true, .lockAttack = true, .lockDodge = false, .lockJump = true, .lockCounter = true } });


    // Death---------------------------------------------------------
    animation.AddAction({ .name=Action::Death, .clipName="DeathGround_0",         .rootMotion=true, .blendInSeconds=0.05f,.events = { { "Death", 1.0f }},.actionLock = {.lockMove = true, .lockTurn = true, .lockAttack = true, .lockDodge = true, .lockJump = true,.lockCounter = true } });

    // 初期化
    animation.Play(Action::Idle);

    //Event
    m_eventDispatcher.Register("ComboOpen", [this](const AnimationEvent&)
        {m_comboWindowOpen = true; });
    m_eventDispatcher.Register("ComboClose", [this](const AnimationEvent&)
        {m_comboWindowOpen = false; });
    m_eventDispatcher.Register("DodgeCancelOpen", [this](const AnimationEvent&)
        {m_dodgeCancelOpen = true; });
    m_eventDispatcher.Register("DodgeCancelClose", [this](const AnimationEvent&)
        {m_dodgeCancelOpen = false; });
    m_eventDispatcher.Register("CounterCancelOpen", [this](const AnimationEvent&)
        {m_counterCancelOpen = true; });
    m_eventDispatcher.Register("CounterCancelClose", [this](const AnimationEvent&)
        {m_counterCancelOpen = false; });
    
}

void PlayerAnimation::Update(float elapsedTime, const PlayerAnimationInput& input)
{
    if (!m_animation) return;

    if (m_animation->CurrentAction(AnimationLayer::Base)== Action::Execution)
        return;

    m_animation->SetPlaybackRate(1.0f, AnimationLayer::Base);

    float moveX = input.localMove.x;
    float moveY = input.localMove.y;
    float moveLength = NormalizeMove(moveX, moveY);

    m_moveReleaseTime = moveLength > MoveDeadZone ? 0.0f
         : (std::min)(0.5f, m_moveReleaseTime + (std::max)(0.0f, elapsedTime));

    UpdateInputBuffers(elapsedTime, input);

    if (HandleCriticalState(input))
    {
        m_combo = 0;
        m_attackBuffer = m_dodgeBuffer = m_counterBuffer= 0.0f;
        strongAttack = false;
        m_comboWindowOpen = m_dodgeCancelOpen = m_counterCancelOpen = false;
        if (input.dead || IsHardReaction(input.hitReaction))
        {
            m_jumpStartedByPlayer = false;
            m_wasGrounded = input.grounded;
        }
        return;
    }
    if (TryStandUpDodge(input, moveX, moveY))
        return;

    if (!m_animation->IsSequenceActive() && HandleKnockbackState(input))
        return;

    if (m_animation->IsSequenceActive())
    {
        m_attackBuffer = m_dodgeBuffer = 0.0f;
        strongAttack = false;
        m_combo = 0;
        m_comboWindowOpen = m_dodgeCancelOpen = m_counterCancelOpen = false;
        m_jumpStartedByPlayer = false;
        m_wasGrounded = input.grounded;
        if (m_animation->IsFinished() && input.grounded)
            m_animation->Play(Action::Idle);
        return;
    }
    if (HandleJumpState(input)) return;
    if (HandleRecoveryState(moveLength,input.dashPressed)) return;


    HandleGroundActions(input, moveX, moveY, moveLength);

    
}

void PlayerAnimation::UpdateInputBuffers(float elapsedTime, const PlayerAnimationInput& input)
{
    if (input.strongAttackPressed)
    {
        m_attackBuffer = InputBufferSeconds;
        strongAttack = true;
    }
    else if (input.attackPressed)
    { 
        m_attackBuffer = InputBufferSeconds;  
        strongAttack = false; 
        
        
    }
    if (input.counterPressed) m_counterBuffer = InputBufferSeconds;
    if (input.dodgePressed)  m_dodgeBuffer = InputBufferSeconds;

    m_attackBuffer = (std::max)(0.0f, m_attackBuffer - elapsedTime);
    if (m_attackBuffer <= 0.0f)  strongAttack = false;

    m_counterBuffer = (std::max)(0.0f, m_counterBuffer - elapsedTime);
    m_dodgeBuffer = (std::max)(0.0f, m_dodgeBuffer - elapsedTime);
}

bool PlayerAnimation::HandleCriticalState(const PlayerAnimationInput& input)
{
    const std::string& current = m_animation->CurrentAction(AnimationLayer::Base);

    // Death
    if (input.dead)
    {
        if (current != Action::Death)
            m_animation->Play(Action::Death);

        return true;
    }

    // Hit Reaction -> Action
    const char* action = nullptr;
    bool knockback = false;

    switch (input.hitReaction)
    {
    case HitReaction::KnockbackFwd:
        action = Action::KnockbackFwd;
        knockback = true;
        break;

    case HitReaction::KnockbackBwd:
        action = Action::KnockbackBwd;
        knockback = true;
        break;

    case HitReaction::KnockbackSide:
        action = Action::KnockbackSide;
        knockback = true;
        break;

    case HitReaction::StandUpBack:
        action = Action::StandUpBack;
        break;

    case HitReaction::hitFront:
        action = Action::HitFront;
        break;

    case HitReaction::hitBack:
        action = Action::HitBack;
        break;

    case HitReaction::hitLeft:
        action = Action::HitLeft;
        break;

    case HitReaction::hitRight:
        action = Action::HitRight;
        break;

    case HitReaction::heavyHitBwd:
        action = Action::heavyHitBwd;
        break;

    case HitReaction::heavyHitFwd:
        action = Action::heavyHitFwd;
        break;

    default:
        return false;
    }

    // 同じ Hit Animation を再生し直す必要はない
    /*if (current == action)
        return false;*/

    if (knockback)
        m_knockdownOnBack = false;

    // 新しい Hit に入ったときだけ再生
    return m_animation->Play(action, AnimationLayer::Base, true);
}

bool PlayerAnimation::HandleKnockbackState(const PlayerAnimationInput& input)
{
    const std::string& action = m_animation->CurrentAction(AnimationLayer::Base);

    // Knockback: 空中を飛んでいる
    if (action == Action::KnockbackFwd || action == Action::KnockbackBwd || action == Action::KnockbackSide)
    {
        // 水平に吹き飛ばされた後、下降を開始
        const bool canFall = !input.knockbackMoving && input.verticalSpeed <= 0.0f;

        // キャラクターが実際に着地する前に、空中アニメーションが止まるのを防ぐ
        if (canFall)
        {
            m_animation->Play(Action::Knockdown,AnimationLayer::Base,true);
        }
        return true;
    }

    // Knockdown: 空中から地面に落下
    if (action == Action::Knockdown)
    {
        // アニメーション再生が終了し、キャラクターが実際に着地した
        if (input.grounded && m_animation->IsFinished(AnimationLayer::Base))
        {
            m_animation->Play(m_knockdownOnBack? Action::StandUpBack : Action::StandUpFront,AnimationLayer::Base,
                true);
        }
        return true;
    }

    // StandUp: 起き上がる
    if (action == Action::StandUpFront || action == Action::StandUpBack)
    {
        if (m_animation->IsFinished(AnimationLayer::Base))
        {
            m_animation->Play(Action::Idle,AnimationLayer::Base,true);
        }
        return true;
    }
    return false;
}

bool PlayerAnimation::HandleJumpState(const PlayerAnimationInput& input)
{

    if (input.jumpPressed && CanJump())
    {
        m_jumpStartedByPlayer = true;
        m_animation->Play(Action::JumpStart, AnimationLayer::Base, true);

        return true;
    }

    if (!input.grounded)
    {
        m_wasGrounded = false;

        const std::string& action = m_animation->CurrentAction(AnimationLayer::Base);

        if (IsHitAction(action) && !m_animation->IsFinished(AnimationLayer::Base))
        {
            return true;
        }

        // JumpAttack の再生後、空中動作に戻る
        if (action == Action::JumpAttack)
        {
            if (m_animation->IsFinished(AnimationLayer::Base))
            {
                // まだ上昇中なら JumpRise に戻る
                // 下降中なら JumpFall に戻る
                const char* nextAction = input.verticalSpeed > 0.0f
                    ? Action::JumpRise : Action::JumpFall;

                m_animation->Play(nextAction,AnimationLayer::Base,true);
            }

            return true;
        }

        // Hit の nextAction=Idle によって、空中で Idle のままになるのを防ぐ
        if (m_jumpStartedByPlayer && action == Action::Idle)
        {
            m_animation->Play(input.verticalSpeed > 0.0f? Action::JumpRise : Action::JumpFall,
                AnimationLayer::Base,
                true);

            return true;
        }

        // 空中攻撃の入力
        if (m_jumpStartedByPlayer && m_attackBuffer > 0.0f && CanAttack() && !IsAttackAction(action))
        {
            m_attackBuffer = 0.0f;
            m_animation->Play(Action::JumpAttack,AnimationLayer::Base,true);

            return true;
        }

        // 通常のジャンプ: 上昇 -> 下降
        if (m_jumpStartedByPlayer && action == Action::JumpRise &&
            input.verticalSpeed <= FallVelocityThreshold)
        {
            m_animation->Play(Action::JumpFall,AnimationLayer::Base,true);
            return true;
        }
        return true;
    }

    const bool justLanded = !m_wasGrounded;
    m_wasGrounded = true;

    if (justLanded && m_jumpStartedByPlayer)
    {
        m_jumpStartedByPlayer = false;
        m_animation->Play(Action::JumpRecovery,  AnimationLayer::Base, true);
        return true;
    }

    return false;
}

bool PlayerAnimation::HandleRecoveryState(float moveLength, bool dashPressed)
{
    if (m_animation->CurrentAction() != Action::JumpRecovery) return false;

    if (moveLength > MoveDeadZone)
    {
        m_animation->SetLocomotionBlendTarget(dashPressed ? 1.0f : 0.0f, true);
        m_animation->Play(Action::RunLoop);
        return true;
    }

    return !m_animation->IsFinished();
}

void PlayerAnimation::HandleGroundActions(const PlayerAnimationInput& input,
    float moveX, float moveY, float moveLength)
{
    if (m_animation->IsPlaying(Action::Counter))
    {
        m_counterBuffer = 0.0f;
        return;
    }
    const bool canCancelToCounter = !IsAttacking() ||m_counterCancelOpen;
    if (m_counterBuffer > 0.0f && input.canAffordCounter && input.grounded && canCancelToCounter && CanCounter())
    {
        m_counterBuffer = 0.0f;
        StartCounter();
        
        return;
    }

    const bool canCancelToDodge = (!IsAttacking() && !IsHitting()) || m_dodgeCancelOpen;
    if (m_dodgeBuffer > 0.0f && input.canAffordDodge && canCancelToDodge && CanDodge())
    {
        m_dodgeBuffer = 0.0f;
        StartDodge(moveX, moveY);
        return;
    }

    if (FullBodyAttack())
        return;

    PlayLocomotion(moveLength, input.dashPressed);
}

bool PlayerAnimation::TryStandUpDodge(const PlayerAnimationInput& input,
    float moveX,float moveY)
{
    if (!m_animation) return false;
    if (!input.grounded || !input.canAffordDodge) return false;
    if (m_dodgeBuffer <= 0.0f) return false;

    const std::string& actionName = m_animation->CurrentAction(AnimationLayer::Base);
    const AnimationAction* action = m_animation->Definition(actionName);
    if (!action) return false;

    const bool isStandUp =
        action->clipName == "Stand_Up_Anim_0" || action->clipName == "Standing_Up_back_Anim_0";
    if (!isStandUp) return false;

    constexpr float dodgeCancelOpen = 0.05f;

    float normalizedTime = m_animation->NormalizedTime(AnimationLayer::Base);
    if (normalizedTime < dodgeCancelOpen) return false;

    StartDodge(moveX, moveY);

    return true;
}

bool PlayerAnimation::StartExecution()
{
    if (!m_animation)
        return false;

    if (!m_animation->Play(Action::Execution, AnimationLayer::Base, true)) return false;

    m_attackBuffer = 0.0f;
    m_dodgeBuffer = 0.0f;
    m_counterBuffer = 0.0f;

    strongAttack = false;
    m_combo = 0;
    m_comboWindowOpen = false;
    m_dodgeCancelOpen = false;
    m_counterCancelOpen = false;

    return true;
}

ActionLock PlayerAnimation::CombinedLock() const
{
    ActionLock combined;
    if (!m_animation) return combined;

    auto orLock = [](ActionLock& dst, const ActionLock& src)
        {
            dst.lockMove |= src.lockMove;
            dst.lockTurn |= src.lockTurn;
            dst.lockAttack |= src.lockAttack;
            dst.lockDodge |= src.lockDodge;
            dst.lockCounter |= src.lockCounter;
            dst.lockJump |= src.lockJump;
        };

    if (const AnimationAction* base = m_animation->Definition(m_animation->CurrentAction(AnimationLayer::Base)))
        orLock(combined, base->actionLock);

    return combined;
}


void PlayerAnimation::StartAttack()
{
    m_combo = m_comboWindowOpen ? (std::min)(m_combo + 1, 4) : 1;
    m_dodgeCancelOpen = false;
    m_counterCancelOpen = false;
    std::string nextAction = "Attack" + std::to_string(m_combo);
    if (strongAttack)
    {
        nextAction = "StrongAttack";
    }
    m_animation->Play(nextAction,  AnimationLayer::Base, true);
    if (m_onActionStarted)
        m_onActionStarted(PlayerActionType::Attack);
    strongAttack = false;
}

bool PlayerAnimation::FullBodyAttack()
{
    const std::string& action = m_animation->CurrentAction(AnimationLayer::Base);
    const bool attacking = IsAttackAction(action);

    // ComboOpen 中は Attack1 -> Attack2 -> Attack3 -> Attack4 とつなげられる。
    if (m_attackBuffer > 0.0f && CanAttack() &&
        (!attacking || m_comboWindowOpen))
    {
        m_attackBuffer = 0.0f;
        StartAttack();
        return true;
    }

    // 攻撃の再生が終わるまで locomotion が Base Layer を上書きしないようにする。
    if (attacking && !m_animation->IsFinished(AnimationLayer::Base))
        return true;

    if (attacking)
        m_combo = 0;

    return false;
}

bool PlayerAnimation::IsAttacking() const
{
    if (!m_animation)
        return false;

    return
        IsAttackAction(m_animation->CurrentAction(AnimationLayer::Base)) ;
}

bool PlayerAnimation::IsHitting() const
{
    if (!m_animation)
        return false;

    return
        IsHitAction(m_animation->CurrentAction(AnimationLayer::Base));
}

bool PlayerAnimation::IsKnockback() const
{
    if (!m_animation)
        return false;

    return
        IsKnockbackAction(m_animation->CurrentAction(AnimationLayer::Base));
}

void PlayerAnimation::StartDodge(float x, float y)
{
    if (!m_animation)
        return;

    const char* action;
    if (std::fabs(x) > std::fabs(y))
        action = x >= 0.0f ? Action::DodgeR : Action::DodgeL;
    else
        action = y < 0.0f ? Action::DodgeB : Action::DodgeF;

    if (!m_animation->Play(action, AnimationLayer::Base, true))
        return;

    m_combo = 0;
    m_comboWindowOpen = false;
    m_dodgeCancelOpen = false;
    m_counterCancelOpen = false;
    m_attackBuffer = 0.0f;
    strongAttack = false;

    if (m_onActionStarted)
        m_onActionStarted(PlayerActionType::Dodge);
}

void PlayerAnimation::StartCounter()
{
    if (!m_animation)
        return;

    if (!m_animation->Play(Action::Counter,AnimationLayer::Base,true))
        return;

    m_combo = 0;
    m_comboWindowOpen = false;
    m_dodgeCancelOpen = false;
    m_counterCancelOpen = false;
    m_attackBuffer = 0.0f;
    strongAttack = false;
    m_animation->Play(Action::Counter, AnimationLayer::Base, true);

    if (m_onActionStarted)
        m_onActionStarted(PlayerActionType::Counter);
}

bool PlayerAnimation::ConsumeRunFinishStarted()
{
    const bool result = m_runFinishStarted;
    m_runFinishStarted = false;
    return result;
}

void PlayerAnimation::PlayLocomotion(float length, bool dashPressed)
{
    const auto& current = m_animation->CurrentAction(AnimationLayer::Base);

    if (!CanMove() && !m_animation->IsFinished(AnimationLayer::Base))
        return;

    if (length <= MoveDeadZone)
    {
        m_animation->SetLocomotionBlendTarget(0.0f);

        if (current == Action::RunLoop)
        {
            if (m_moveReleaseTime < m_moveReleaseGrace)
                return;

            if (m_animation->Play(Action::RunFinish, AnimationLayer::Base, false))
                m_runFinishStarted = true;
            return;
        }

        if (current != Action::Idle && current != Action::RunFinish)
            m_animation->Play(Action::Idle);
        return;
    }

    m_animation->SetLocomotionBlendTarget(dashPressed ? 1.0f : 0.0f,current != Action::RunLoop);

    if (current != Action::RunLoop)
        m_animation->Play(Action::RunLoop, AnimationLayer::Base, false);
}

void PlayerAnimation::PlayAdditiveAction(float force)
{
    if (m_animation->IsPlaying(Action::KnockbackBwd)||m_animation->IsPlaying(Action::KnockbackSide))
    {
        m_animation->PlayAdditive(Action::HitBack, force);
    }
    else if (m_animation->IsPlaying(Action::KnockbackFwd))
    {
        m_animation->PlayAdditive(Action::HitFront, force);
    }
}

void PlayerAnimation::ProcessAnimationEvent()
{
    
    if (!m_animation)
        return;

    for (const auto& e : m_animation->EventsThisFrame())
    {
        m_eventDispatcher.Dispatch(e);
    }

    //editor
    for (const auto& e : m_animation->ScrubEvents())
    {
        m_eventDispatcher.Dispatch(e);
    }

    m_animation->ClearScrubEvents();
}

float PlayerAnimation::NormalizeMove(float& x, float& y) const
{
    float length = std::sqrt(x * x + y * y);
    if (length > 1.0f)
    {
        x /= length;
        y /= length;
        length = 1.0f;
    }
    return length;
}

bool PlayerAnimation::BlocksStaminaRecovery() const
{
    if (!m_animation)
        return false;

    const auto& action = m_animation->CurrentAction(AnimationLayer::Base);

    // Attack
    if (IsAttackAction(action))
        return true;

    // Dodge
    if (action == Action::DodgeF || action == Action::DodgeB ||
        action == Action::DodgeL || action == Action::DodgeR)
        return true;

    // Counter
    if (action == Action::Counter)
        return true;

    // Jump
    if (action == Action::JumpStart || action == Action::JumpRise 
        /*action == Action::JumpFall || action == Action::JumpRecovery*/)
        return true;

    if (action == Action::RunLoop && m_animation->GetLocomotionBlendTarget() > 0.5f)
        return true;

    return false;
}

void PlayerAnimation::ResetRuntimeState()
{
    // Combo
    m_combo = 0;

    // Input Buffers
    m_attackBuffer = 0.0f;
    m_dodgeBuffer = 0.0f;
    m_counterBuffer = 0.0f;

    // Animation Events / Cancel Windows
    m_comboWindowOpen = false;
    m_dodgeCancelOpen = false;
    m_counterCancelOpen = false;

    // Jump
    m_jumpStartedByPlayer = false;
    m_wasGrounded = false;
    m_knockdownOnBack = false;

    // Locomotion
    m_runFinishStarted = false;
    m_moveReleaseTime = 0.0f;
    strongAttack = false;
}

void PlayerAnimation::DrawDebugGUI()
{
    float t = m_animation->NormalizedTime(AnimationLayer::Base);
    ImGui::Text("Base Layer: %s", m_animation->CurrentAction(AnimationLayer::Base).c_str());
    ImGui::SameLine();
    ImGui::Text("Normalized Time: %.3f", t);
    float playback = m_animation->GetPlayBackRate();
    ImGui::Text("Playback Rate: %.2f", playback);
    ImGui::Text("Dash Blend: %.2f -> %.2f",
        m_animation->GetLocomotionBlendWeight(),
        m_animation->GetLocomotionBlendTarget());
    ImGui::Text("Jog %.3fs  Sprint %.3fs",
        m_animation->ClipLength("Jog_Fwd_66"),
        m_animation->ClipLength("Sprint_0"));
    float dashPhaseOffset = m_animation->GetLocomotionPhaseOffset();
    if (ImGui::SliderFloat("Sprint Phase Offset", &dashPhaseOffset, 0.0f, 1.0f))
        m_animation->SetLocomotionPhaseOffset(dashPhaseOffset);
    int jogGaitCount = m_animation->GetLocomotionRunCycleCount();
    if (ImGui::SliderInt("Jog full gait cycles", &jogGaitCount, 1, 6))
        m_animation->SetLocomotionRunCycleCount(jogGaitCount);
    if (m_animation->IsSequenceActive())
        ImGui::Text("Sequence: %s | segment %d | %.3fs / %.3fs",
            m_animation->CurrentSequence().c_str(), m_animation->SequenceSegmentIndex() + 1,
            m_animation->SequenceTime(), m_animation->SequenceDuration());
    ImGui::Separator();
    ImGui::DragFloat("RunLoopAnimationSpeed", &m_runLoopAnimationSpeed, 0.1,0.0f, 10.0f);
    ImGui::DragFloat("MoveReleaseGrace (s)", &m_moveReleaseGrace, 0.005f, 0.0f, 0.2f);
    ImGui::Checkbox("comboWindowOpen", &m_comboWindowOpen);
    bool lock = CombinedLock().lockMove;
    ImGui::Checkbox("lockMove", &lock);
    

}