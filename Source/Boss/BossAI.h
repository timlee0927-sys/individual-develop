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

        bool  isHeavyAttack = false;     // 是否為重招 (用嚟扣/減壓迫值或做衰減)

        std::vector<AngleRange> angleRanges;

        std::string actionName;
        std::vector<ComboLink> followUps;
        float comboEndWeight = 1.0f; //隨機結束 Combo 的機率, 0.0f為一定可接combo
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
        std::vector<float> targetDistances; // 每個候選對應嘅實際目標距離
    };

    std::vector<BossAIActionCandidate> candidates;

    BossIntent m_CurrentIntent = BossIntent::Idle;
    BossIntent m_pendingIntent = BossIntent::Idle;

    bool m_IsAttacking = false;
    float m_attackIntervalTimer = 0.0f; // 攻擊之間的間隔計時器

    

    float m_chaseDistance = 15.0f; // 超過這距離,就算有符合距離的skill都不會追擊

    BossIntent m_lastAttackIntent = BossIntent::Idle;
    int m_consecutiveAttackCount = 0;  //相同攻擊限額

    struct TacticalReposition
    {
        bool isRepositioning = false;
        float repositionTargetDistance = 1.0f;

        float Chance = 0.2f;
        float MinTravel = 0.12f; //Reposition gap
        float MaxTravel = 0.4f; 

        // 防止長時間追住同一個攻擊目標
        float StartTime = 0.0f;
        float Timeout = 3.0f;
        float InitialDistanceGap = 0.0f;
        float InitialAngleGap = 0.0f;
        bool HadReadyAttack = false;
        const char* LastCancelReason = "None";
        float RetryDelay = 0.45f; //變招後既CD
        float MinCommitTime = 0.30f; //變招最低移動時間
        //變招條件
        float DistanceLossMargin = 0.75f; 
        float AngleLossMargin = 35.0f;
    }tacticalReposition;

    struct ComboParms
    {
        //normal attack
        bool comboChecked = false; // 每次攻擊只判斷一次
        int comboHits = 0;
        int maxComboHits = 3;       // 初期最多兩擊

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