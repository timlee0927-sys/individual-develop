#pragma once
#include "Character/EventDispatcher.h"
#include "Animation/AnimationController.h"

enum HitReaction
{
    none, hitFront, hitBack, hitLeft, hitRight, KnockbackFwd, KnockbackBwd, KnockbackSide, StandUpBack, heavyHitBwd, heavyHitFwd
};

enum class PlayerActionType
{
    Dash,
    Dodge,
    Counter,
    Attack,
};

struct PlayerAnimationInput
{
    DirectX::XMFLOAT2 localMove = {0.0f, 0.0f};
    float verticalSpeed = 0.0f, horizontalSpeed = 0.0f;
    bool grounded = true;
    bool attackPressed = false, counterPressed = false, strongAttackPressed = false,
        dodgePressed = false, jumpPressed = false, dashPressed = false;
    bool dead = false;
    bool knockbackMoving = false;
    HitReaction hitReaction = HitReaction::none;

    bool canAffordAttack = true;
    bool canAffordDodge = true;
    bool canAffordCounter = true;
};

class PlayerAnimation
{
public:
    void Configure(CharacterAnimationController& animation);
    void Update(float elapsedTime, const PlayerAnimationInput& input);
    bool IsAttacking() const;
    bool IsKnockback() const;
    bool IsHitting() const;

    bool CanMove()   const { return !CombinedLock().lockMove; }
    bool CanTurn()   const { return !CombinedLock().lockTurn; }
    bool CanAttack() const { return !CombinedLock().lockAttack; }
    bool CanDodge()  const { return !CombinedLock().lockDodge; }
    bool CanCounter()  const { return !CombinedLock().lockCounter; }
    bool CanJump()   const { return !CombinedLock().lockJump; }
    bool ConsumeRunFinishStarted();
    bool BlocksStaminaRecovery() const;

    EventDispatcher& GetEventDispatcher() { return m_eventDispatcher; }
    void PlayAdditiveAction(float force);
    bool StartExecution();
    void ResetRuntimeState();

    void DrawDebugGUI();
    void ProcessAnimationEvent();
    
    using ActionStartedCallback = std::function<void(PlayerActionType)>;
    void SetActionStartedCallback(ActionStartedCallback callback)
    { m_onActionStarted = callback; }

private:
    void UpdateInputBuffers(float elapsedTime, const PlayerAnimationInput& input);
    bool HandleCriticalState(const PlayerAnimationInput& input);
    bool HandleKnockbackState(const PlayerAnimationInput& input);
    bool HandleJumpState(const PlayerAnimationInput& input);
    bool HandleRecoveryState(float moveLength, bool dashPresse);
    void HandleGroundActions(const PlayerAnimationInput& input,
        float moveX, float moveY, float moveLength);
    bool TryStandUpDodge(const PlayerAnimationInput& input,float moveX,float moveY);
    void StartAttack();
    bool FullBodyAttack();

    void StartDodge(float localX, float localY);
    void StartCounter();
    void PlayLocomotion(float moveLength, bool dashPressed);
    float NormalizeMove(float& x, float& y) const;
    ActionLock CombinedLock() const;

private:
    CharacterAnimationController* m_animation = nullptr;
    EventDispatcher m_eventDispatcher;

    bool m_wasGrounded = true;
    bool m_jumpStartedByPlayer = false;

    float m_attackBuffer = 0.0f, m_dodgeBuffer = 0.0f , m_counterBuffer = 0.0f;
    bool m_dodgeCancelOpen = false;
    bool m_counterCancelOpen = false;

    int m_combo = 0;
    bool m_comboWindowOpen = false;

    bool m_runFinishStarted = false;
    float m_runLoopAnimationSpeed = 3.0f;
    float m_moveReleaseGrace = 0.05f;
    float m_moveReleaseTime = 0.0f;

    bool m_knockdownOnBack = true;

    bool strongAttack = false;
    
    ActionStartedCallback m_onActionStarted;
};
