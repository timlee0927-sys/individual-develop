#pragma once
#include <array>
#include "Character/character.h"
#include "System/ModelRenderer.h"

#include "playerAnimation.h"
#include "PlayerInputComponent.h"
#include "PlayerPhysicsBoneComponent.h"
#include "Animation/AnimationSpeedControl.h"

class Player : public Character
{
private:
    Player() {};
    ~Player()override {};

    struct Stamina
    {
        bool isRunning = false;
        bool runExhausted = false;

        float maxStamina = 100.0f;
        float stamina = 100.0f;
        float recoveryRate = 55.0f; // 1 秒あたりに回復するスタミナ量
        float recoveryDelay = 0.45f; // スタミナ回復までの遅延時間
        float recoveryTimer = 0.0f; // 遅延時間を計るタイマー

        float counterCost = 10.0f;
        float dodgeCost = 15.0f;
        float jumpCost = 12.0f;
        float dashCost = 10.0f;
    }playerStamina;

public:
    void Initialize(const AttackDatabase* attackDatabase, const GameModeConfig& config);
    void Finalize();
    void PrepareAnimationPreview();
    void FinishAnimationPreview();
    void Update(float elapsedTime);
    void UpdateAnimationEditor(float elapsedTime);
    void Render(const RenderContext& rc, ModelRenderer* renderer);
    void RenderShadow(const RenderContext& rc, ModelRenderer* renderer);
    void RenderParticle(const RenderContext& rc);

    void DrawDebugGUI();
    void RenderDebugPrimitive(const RenderContext& rc, ShapeRenderer* renderer);

    void OnDamage(const HitResult& hitResult);
    void OnDead();

    bool CounterAttack(const DirectX::XMFLOAT3& bossPosition);

    void SetCinematicTransform(const DirectX::XMFLOAT3& position,float yaw);
    void PlayCutsceneAnimation(const char* action);

    //setter/getter
    int GetHP() const { return c_combatComp.StatusData.health; }
    int GetMaxHP() const { return c_combatComp.StatusData.maxHP; }
    Stamina GetStamina() const { return playerStamina; }
    bool IsCounterActive() const { return executionParms.counterWindowRemaining > 0.0f; }
    const bool IsDead() const { return m_IsDead; }

    void SetCutsceneMode(bool enabled) { m_cutsceneMode = enabled; }
    

private:
    PlayerInputComponent m_inputComp;
    PlayerPhysicsBoneComponent m_physicsBoneComp;
    PlayerAnimation m_playAnim;
    PlaybackController m_playbackController;
    
    HitReaction m_hitReaction = HitReaction::none;

    GameModeConfig m_modeConfig;

    bool m_IsDead = false;
    bool m_cutsceneMode = false;

    DirectX::XMFLOAT2 m_smoothedMove = { 0.0f, 0.0f };
    float m_smoothedMoveSpeed = 0.0f;

    enum class ExecutionAirState
    {
        None,
        Rising,
        Holding,
        Falling
    };
    ExecutionAirState m_executionAirState = ExecutionAirState::None;

    struct Execution
    {
        float counterWindowRemaining = 0.0f;
        bool counterSucceeded = false;

        bool active = false;
        float riseRemaining = 0.0f;
        float riseSpeed = 2.3f;
        float riseDuration = 0.25f;
    }executionParms;
    
private:
    void ResetAnimationPreviewEffects() override;
    void ResetAnimationPreviewToggles() override;
    float AnimationPreviewDelta(float elapsedTime) override;
    void DispatchAnimationPreviewEvent(const AnimationEvent& event) override;
    void ApplyAnimationPreviewIK(float elapsedTime) override;
    void TickAnimationPreviewEffects(float elapsedTime) override;

    void SetAnimationEvent();
    void SetCombatCapsule();
    void SetUpBone();
    void SetUpTrail();

   
    void UpdateInternal(float elapsedTime, bool editorPreview);
    void InputMove(const PlayerInputState& inputState, float elapsedTime,bool editorMovement = false);
    void UpdateRunning(const PlayerInputState& inputState, float elapsedTime);
    void InputJump(const PlayerInputState& inputState, float elapsedTime,bool editorMovement = false);
    void OnLanding() override;
    void FaceLockOnBoss(const DirectX::XMFLOAT3& targetPosition);

    void UpdateStamina(float elapsedTime);
    bool HasStamina(float cost) const;
    bool ConsumeStamina(float amount);

    void CollisionPlayerVsEnemy(float elapsedTime);
    void CollisionWeaponVsEnemy();

    void UpdateAnimation(const PlayerInputState& inputState, float elapsedTime);

    void UpdateCounter(float elapsedTime);
    void UpdateExecution(const PlayerInputState& inputState);
    void UpdateExecutionAir(float elapsedTime);
    void UpdateExecutionAirAfterMove(float elapsedTime);

    void UpdateCutscene(float elapsedTime);

    void ResetAttackState();
public:
    static Player& Instance()
    {
        static Player instance;
        return instance;
    }
};