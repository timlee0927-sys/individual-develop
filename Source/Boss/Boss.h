#pragma once
#include "System/AudioManager.h"
#include "system/ModelRenderer.h"
#include "Shader/ShadowmapRender.h"
#include "Scene/SceneGame.h"
#include "Animation/AnimationSpeedControl.h"
#include "Bone/IKbone.h"
#include "Character/character.h"
#include "Spherecast.h"

#include "BossAnimation.h"
#include "BossAI.h"
#include "BossSpecialAttack.h"

#include <cfloat>
#include <unordered_map>

class Boss : public Character
{
private:
    Boss() {};
    ~Boss()override {};
public:
    void Initialize(AttackDatabase* attackDatabase, const GameModeConfig& config);
    void Update(float elapsedTime);
    void PrepareAnimationPreview();
    void FinishAnimationPreview();
    void RenderParticle(const RenderContext& rc);
    void Render(const RenderContext& rc, ModelRenderer* renderer);
    void RenderShadow(const RenderContext& rc, ModelRenderer* renderer);
    void DrawDebugGUI();
    void RenderDebugPrimitive(const RenderContext& rc, ShapeRenderer* renderer);

    void OnDamage(const HitResult& hitResult);
    void OnDead();

    void StartEntrance();
    void PlayCutsceneAnimation(const char* action);
    void CompleteEntranceImmediately();

    bool CanBeExecuted(const DirectX::XMFLOAT3& playerPosition, float playerYaw);
    void BeginExecution();
    void ApplyExecutionDamage(int damage);
    void FinishExecution();

    void UpdateGlowMarker(float elapsedTime, bool lockedOn);

    const DirectX::XMFLOAT3 GetStunPoint() const { return stunPoint.position; }
    const bool IsDead() const { return deadParms.isDead; }
    int GetHP() const { return c_combatComp.StatusData.health; }
    int GetMaxHP() const { return c_combatComp.StatusData.maxHP; }
    void SetCutsceneMode(bool enabled){m_cutsceneMode = enabled;}

private:
    BossAI m_bossAI;
    BossAnimation m_bossAnim;
    BossAnimationInput input{};

    BossSpecialAttack m_specialAttack;
    PlaybackController m_playbackController;
    BossPhaseTurning::Profiles m_phaseProfiles = BossPhaseTurning::MakeProfiles();
    GameModeConfig m_modeConfig;

    struct MoveParms
    {
        float MoveSpeed = 0.5f;
        float WalkSpeed = 0.5f;
        float RunSpeed = 1.5f;
        float TurnSpeed = 90;
    }moveParms;

    float m_AITime = 0.0f;
    bool m_cutsceneMode = false;

    bool m_energyChargeActive = false;

    std::string m_pendingAreaAction;
    std::string m_activeAreaAction;

    bool m_executionActive = false;
    bool m_executionHitApplied = false;

    bool m_comboCheckRequested = false;
    std::string m_comboSourceAction;

    struct NodePos
    {
        DirectX::XMFLOAT3 rightPinky = { 0,0,0 };
        DirectX::XMFLOAT3 rightMiddle = { 0,0,0 };
        DirectX::XMFLOAT3 LeftBall = { 0,0,0 };
        DirectX::XMFLOAT3 lockOnPoint = { 0,0,0 };
        DirectX::XMFLOAT3 Jaw = { 0,0,0 };
    }nodePos;

    
    enum class EntrancePhase
    {
        None,
        Falling,
        AttackPose,
        Landing
    };
    EntrancePhase entrancePhase = EntrancePhase::None;

    struct Entrance
    {
        float entranceHeight = 12.0f;
        float entranceGroundY = 0.0f;
        float entranceGravity = -15.0f;
        float entranceAttackHeight = 0.5f;

        bool entranceImpactPending = false;
    }entranceParms;

    enum class JumpPhase
    {
        None,
        Startup,
        Flying,
        Hover,
        LockWarning,
        Diving,
        Landing
    };
    JumpPhase jumpPhase = JumpPhase::None;

    struct Jump
    {
        float jumpP1Height = 3.0f;       // ジャンプの高さ（ワールド単位）
        float riseDuration = 0.75f;    // ジャンプ開始から頂点に達するまでの時間

        float hoverDuration = 0.0f;
        float hoverRemaining = 0.0f;

        float diveGravity = -28.0f;
        float diveInitialSpeed = 3.0f;

        float attackBeginHeight = 3.0f;
        float takeoffNormalizedTime = 0.20f;

        float takeoffY = 0.0f;
        float normalGravity = -0.5f;

        bool jumpEffectPlayed = false;
        bool comboCheckSent = false;
        bool comboOnlyPhase2 = true;
        float comboCheckNormalizedTime = 0.50f;

        //phase2 trace
        bool trackPlayerInHover = false;
        float jumpP2Height = 10.0f;
        DirectX::XMFLOAT3 targetPosition{};
        float offscreenHoverDuration = 0.1f;

        float warningDuration = 0.45f;
        float warningRemaining = 0.0f;
        float warningFadeOutTime = 0.20f;
        bool dropWarningActive = false;
        DirectX::XMFLOAT3 dropWarningPosition{};
        float dropWarningGroundOffset = 0.05f;

    }jumpParms;

    struct AttackTurn
    {
        struct Params
        {
            std::string PivotBone = "ball_r";
            float AimOffsetDegrees = 0;   // 向きを合わせる方向: 0 前、90 右、-90 左
            float Speed = 90.0f;              // 回転速度
            float LeftMaxAngle = 45.0f;   // 左方向への累積回転上限（度）。0 = 無効
            float RightMaxAngle = 45.0f;  // 右方向への累積回転上限（度）。0 = 無効
        };

        bool Enabled = false;
        float UsedLeftRadians = 0.0f;
        float UsedRightRadians = 0.0f;
        float LastTime = 0.0f;
        std::string Action;

        // { action 名、{ 支持脚、左回転上限、右回転上限 } }
        std::unordered_map<std::string, Params> ParamsByAction =
        {
             { "RightHandAttack2", { "pelvis", 0.0f,720.0f, 360.0f, 20.0f } },
            { "LeftLegAttack", { "ball_r", 0.0f,90.0f, 45.0f, 45.0f } },
            { "LeftFootShock", { "ball_r", -60.0f,360.0f, 180.0f, 180.0f } },
            { "LeftHandAttack1", { "pelvis", 0.0f,720.0f, 30.0f, 360.0f } },
        };
    }attackTurn;

   
    struct StunPoint
    {
        DirectX::XMFLOAT3 position = { 0,0,0 };
        float offsetXZ = -0.3;
        float offsetY = -0.03;
    }stunPoint;

    struct Stun
    {
        bool isStunned = false;
        bool pendingStun = false;
        float stunPoint = 0;
        float maxStunPoint = 100.0f;
        float stunRemaining = 0.0f;
        float stunRemainingTimer = 5.0f;
        float stunDecayDelay = 0.0f;
        float stunRecoverTime = 3.0f; // 回復開始までの秒数
        float decaySpeed = 0.5f; // 1 秒あたりに回復する stun point

    }stunParms;

    struct Phase2
    {
        bool enable = false;
        float surfaceColor = 0.1f;
        DirectX::XMFLOAT4 eyeBaseColor = { 0.1f, 0.0f, 0.0f, 1.0f };
        DirectX::XMFLOAT3 eyeEmissiveColor = { 4.0f, 0.0f, 0.0f };

        float damageAmount = 0.60f;
        float crackScale = 6.0f;
        float crackWidth = 0.002f;
        float damageCoverage = 0.8f;
        DirectX::XMFLOAT3 damageGlowColor = { 1.0f, 0.107f, 0.011f };
        float crackEdgeDarken = 0.90f;

        float effectSurfaceOffset = 0.015;

        bool RunChasing = false;
        float ChasingDistance = 3.0f;

    }phase2;
    Phase2SurfaceEmitter m_phase2SurfaceEmitter;
    std::vector<Phase2ParticleEmitter> m_phase2ParticleSources;

    struct Dead
    {
        bool isDead = false;
        float dissolveTimer = 0.0f;
        float dissolveDuration = 0.5f;
    }deadParms;

    struct Navigation
    {
        std::vector<DirectX::XMFLOAT3> Waypoints;
        size_t PointIndex = 0; // 現在向かっている Waypoint
        float waypointRadius = 0.45f; // Waypoint の到達判定誤差
        float RepathTimer = 0.0f;
        float RepathInterval = 0.45f;
        float playerMoveThreshold = 1.5f;  // プレイヤーがこの距離だけ移動したら経路を再計算
        float PathAge = 0.0f; // 現在の経路を使い始めてからの追跡時間
        DirectX::XMFLOAT3 LastPlayerPosition = {};

        struct WaypointProgress
        {
            float LastProgressDistance = FLT_MAX;
            float StalledTime = 0.0f; // スタックした場合に経路を再計算
        } Progress;

        bool MoveForward = false;
        bool DebugHasPath = false;
        float DebugRemainingDistance = 0.0f;

    }navi;

    //debug
    BossAIContext context{};
    bool move = true; //lock boss move

private:
    void RefreshAIContext();

    void SetAnimationEvent();
    void SetUpBone();
    void SetCombatCapsule();

    void SetUpTrail();

    bool BeginJumpAttack();
    void UpdateJumpAttack(float elapsedTime);
    bool IsValidJumpLanding(const DirectX::XMFLOAT3& landing) const;
    bool FindJumpLanding(const DirectX::XMFLOAT3& desired,DirectX::XMFLOAT3& outLanding,
        float maxSearchRadius = 3.0f) const;
    void EndJumpAttack();
    void OnLanding() override;

    bool PlayComboAction(const std::string& actionName);
    bool TryStartCombo(const std::string& sourceAction);

    void UpdateNodePosition();
    void UpdateAnimation(float elapsedTime);
    void UpdateAI(float elapsedTime);
    void UpdateAttackEffects(float elapsedTime);

    //opening cutscene
    void UpdateCutscene(float elapsedTime);
    void UpdateEntrance(float elapsedTime);
    void UpdateEntranceEffect();


    void CollisionAttackVsPlayer();

    void UpdatePhase2Appearance(float elapsedTime,bool phase2);
    float GetPhaseAttackAnimationRate() const;

    void UpdateDissolve(float elapsedTime);

    //Navigation
    bool GetNavChaseDirection(float elapsedTime,const DirectX::XMFLOAT3& playerPosition,
        DirectX::XMFLOAT3& outDirection,float& outRemainingDistance);
    void UpdateNavigationProgress(float elapsedTime);

    //Stun
    void AddStunPoint(float StunPoint);
    void UpdateStun(float elapsedTime);
    void EnterStun();
    void OnCounterSuccess(const AttackData& attack);
    void ResetAttackState();

    // Area Hitbox
    void QueueAreaHitbox(const std::string& eventName);
    void ResetAreaHitboxes();
    void UpdateAreaHitboxes();

    // Foot Attack Turn
    const char* GetFootAttackPivotBone(const std::string& action) const;
    void UpdateFootAttackTurn(float elapsedTime);
    void ResetFootAttackTurn();

    // Editor Preview Overrides
    void ResetAnimationPreviewEffects() override;
    void ResetAnimationPreviewToggles() override;
    float AnimationPreviewDelta(float elapsedTime) override;
    void DispatchAnimationPreviewEvent(const AnimationEvent& event) override;
    void ApplyAnimationPreviewIK(float elapsedTime) override;
    void TickAnimationPreviewEffects(float elapsedTime) override;
public:
    static Boss& Instance()
    {
        static Boss instance;
        return instance;
    }
};