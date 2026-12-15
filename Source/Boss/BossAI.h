#pragma once
#include <DirectXMath.h>
#include <vector>
#include <functional>
#include "System/RenderContext.h"
#include "System/ShapeRenderer.h"
#include "BossPhaseCombatProfile.h"

enum class BossIntent
{
    Idle,
    Walk,
    Walkforward,
    Walkback,
    Run,
    LeftHandAttack1,
    LeftHandAttack2,
    LeftHandAttack3,
    RightHandAttack,
    RightHandAttack2,
    LegAttack,
    LeftFootShock,
    JumpStart,
    JumpFly,
    JumpEnd,
    JumpAttack,
    Hitback1,
    Hitback4,
    Roar,
    Stun,
    Death
};

struct AngleRange
{
    float minAngle;
    float maxAngle;
};

struct ComboLink
{
    BossIntent next = BossIntent::Idle;
    float weight = 1.0f;

    bool overrideDistance = false;
    float minDistance = 0.0f;
    float maxDistance = 999.0f;
};

struct BossAIContext
{
    float distanceToPlayer = 0.0f;
    float angleToPlayer = 180.0f; 
    float currentTime = 0.0f;
    const BossPhaseTurning::Phase* attackProfile = nullptr;

    DirectX::XMFLOAT3 bossPosition = {};
    DirectX::XMFLOAT3 playerPosition = {};
    std::function<DirectX::XMFLOAT3(const std::string&)> getBonePosition;
    std::function<DirectX::XMFLOAT3(const std::string&)> getBoneForward;
};



class BossAI
{
public:
    static const char* IntentToString(BossIntent intent);

    void Configure();
    void ResetRuntimeState();
    void NotifyJumpAttackStarted();
    void NotifyJumpAttackFinished(float currentTime);

    BossIntent Decide(const BossAIContext& context, float elapsedTime);
    bool StartCombo(const BossAIContext& context,const std::function<bool(const std::string&)>& playAction);

    void SetActing(bool attacking) { m_IsAttacking = attacking; }
    float GetRepositionTargetDistance() const { return tacticalReposition.repositionTargetDistance; }
    bool IsRepositioning() { return tacticalReposition.isRepositioning; };

    const std::string& GetRepositionDistanceBoneName() const;

    void DrawDebugGUI(const BossAIContext& lastContext);
    void RenderDebugPrimitive(const RenderContext& rc, ShapeRenderer* renderer, DirectX::XMFLOAT3& position, float rotationY, std::function<DirectX::XMFLOAT3(const std::string&)> getBonePosition);
    
private:
    struct BossAIActionCandidate
    {
        BossIntent intent = BossIntent::Idle;
        AttackID attackID = AttackID::None;
        bool isEnabled = true;
        float baseWeight = 1.0f;
        float minDistance = 0.0f;
        float maxDistance = 999.0f;
        float cooldown = 0.0f;
        float attackInterval = 0.1f; 

        bool  isHeavyAttack = false;     // 強攻撃かどうか（圧力値の減少や減衰に使用）

        std::vector<AngleRange> angleRanges;

        std::string actionName;
        std::vector<ComboLink> followUps;
        float comboEndWeight = 1.0f; // Combo をランダムに終了する確率。0.0f の場合は必ず次の Combo に続く
        bool canStartCombo = true;

        float lastUsedTime = -99999.0f;
        float repositionRetryAfter = 0.0f;
        float repositionCost = 1.0f;
        int maxConsecutiveUses = 0;

        bool renderattackRange = false;
        std::vector<int> sectorMeshIds;
        std::string distanceBoneName = "";
    };

    struct BossAIEvaluation
    {
        std::vector<BossAIActionCandidate*> reachable;
        std::vector<float> effectiveWeights;
        std::vector<float> targetDistances; // 各候補に対応する実際の目標距離
    };

    std::vector<BossAIActionCandidate> candidates;

    BossIntent m_CurrentIntent = BossIntent::Idle;
    BossIntent m_pendingIntent = BossIntent::Idle;

    bool m_IsAttacking = false;
    float m_attackIntervalTimer = 0.0f; // 攻撃間の待ち時間を計るタイマー

    

    float m_chaseDistance = 15.0f; // この距離を超えると、条件に合う skill があっても追跡しない

    BossIntent m_lastAttackIntent = BossIntent::Idle;
    int m_consecutiveAttackCount = 0;  // 同じ攻撃の使用上限

    struct TacticalReposition
    {
        bool isRepositioning = false;
        float repositionTargetDistance = 1.0f;

        float Chance = 0.2f;
        float MinTravel = 0.12f; //Reposition gap
        float MaxTravel = 0.4f; 

        // 同じ攻撃目標を長時間追い続けるのを防ぐ
        float StartTime = 0.0f;
        float Timeout = 3.0f;
        float InitialDistanceGap = 0.0f;
        float InitialAngleGap = 0.0f;
        bool HadReadyAttack = false;
        const char* LastCancelReason = "None";
        float RetryDelay = 0.45f; // 攻撃変更後の CD
        float MinCommitTime = 0.30f; // 攻撃を変更するまでに必要な最短移動時間
        // 攻撃変更の条件
        float DistanceLossMargin = 0.75f; 
        float AngleLossMargin = 35.0f;
    }tacticalReposition;

    struct ComboParms
    {
        //normal attack
        bool comboChecked = false; // 各攻撃につき一度だけ判定する
        int comboHits = 0;
        int maxComboHits = 3;       // 最初は最大 2 回攻撃

        //jump attack
        bool jumpChainActive = false;
        int jumpChainCount = 0;
        int jumpMaxChainCount = 2;
    }comboParms;

private:
    void SetCombo();
    BossAIEvaluation EvaluateCandidates(const BossAIContext& context) const;
    bool CanStartAttackNow(const BossAIActionCandidate& candidate, const BossAIContext& context) const;
    bool IsRepeatBlocked(const BossAIActionCandidate& candidate) const;
    void RecordAttack(BossIntent intent);

    const BossAIActionCandidate* FindCandidateByIntent(BossIntent intent) const;
    bool IsAngleInRange(float angle, const BossAIActionCandidate& candidate) const;
    float GetAngleGap(float angle,const BossAIActionCandidate& candidate) const;
    DirectX::XMFLOAT3 GetReferencePosition(const BossAIActionCandidate& candidate,
        const BossAIContext& context) const;

    float GetDistanceToPlayer(const BossAIActionCandidate& candidate,
        const BossAIContext& context) const;
    float GetAngleToPlayer(const BossAIActionCandidate& candidate,
        const BossAIContext& context) const;

    
    float GetEffectiveCooldown(const BossAIActionCandidate& candidate, const BossAIContext& context) const;
    float GetEffectiveAttackInterval(const BossAIActionCandidate& candidate, const BossAIContext& context) const;
    float GetEffectiveMaxDistance(const BossAIActionCandidate& candidate, const BossAIContext& context) const;
};