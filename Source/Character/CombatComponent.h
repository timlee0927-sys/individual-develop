#pragma once
#include <vector>
#include <array>
#include <string>
#include <memory>
#include <algorithm>
#include <DirectXMath.h>
#include <functional>
#include <unordered_set>
#include <unordered_map>
#include <cstdint>
#include "Character/AreaHitbox.h"

#include "Character/AttackDatabase.h"
#include "System/Model.h"
#include "System/ShapeRenderer.h"

struct AnimationAction;

enum class BoxType
{
    Hurtbox, 
    Hitbox,  
};

enum class HitWindowID
{
    None,
    Normal,
    Explosion,

    Count
};

struct HitResult
{
    int damage = 1;
    DirectX::XMFLOAT3 hitPosition = { 0, 0, 0 };
    DirectX::XMFLOAT3 hitDirection = { 0, 0, 0 };
    float impulseHorizonForce = 0.0f;
    float impulseUpForce = 0.0f;
    float KnockBackDistance = 0.0f;
    float hitStopDuration = 0.0f;
    PlayerHitReactionType playerReactionType = PlayerHitReactionType::NormalHit;
    float stunPoint = 0.0f;
};

struct Capsule
{
    std::string boneName;
    bool followParentBone = false;
    std::string parentBoneName = "";
    DirectX::XMFLOAT3 localOffset{ 0, 0, 0 }; // bone の local space における位置オフセット
    DirectX::XMFLOAT3 localAxis{ 0, 1, 0 }; // Capsule 中心線の両端を表す、bone 基準の local 軸
    float halfHeight = 0.0f;
    float radius = 0.5f;

    float anchor = 0.0f;
    float heightOffset = 1.0f;

    // 各フレームで計算した world-space capsule
    DirectX::XMFLOAT3 worldStart{};
    DirectX::XMFLOAT3 worldEnd{};
    DirectX::XMFLOAT3 lastWorldStart{};
    DirectX::XMFLOAT3 lastWorldEnd{};
    bool hasLastFrame = false;
    int cachedBoneIndex = -1;

    BoxType type = BoxType::Hurtbox;
    HitWindowID hitWindow = HitWindowID::None;
    std::vector<AttackID> boundAttackIDs;
    AttackID damageAttackID = AttackID::None;

    bool worldSpace = false;
    bool active = false;
    bool BindsToAttack(AttackID id) const;
    bool useSweep = true;

    //debug
    bool visible = false;
    bool showInAttack = false;
    bool collision = false;

    // AOE setting
    bool runtimeTemplate = false;
    uint64_t instanceID = 0; 
    bool areaHitbox = false;
    AreaHitboxShape areaShape = AreaHitboxShape::Sphere;
    float minHeight = -0.15f;
    float maxHeight = 0.35f;
    bool shareNormalHit = false;
};

class CombatComponent
{
public:
    struct Status
    {
        float invincibleTime = 1.0f;
        int maxHP = 100;
        int health = maxHP;

    }StatusData;


public:
    void Initialize(const AttackDatabase* attackDatabase);

    void BeginAttack(AttackID attackID);
    void EndAttack();
    AttackData* GetMutableAttackData(AttackID id);
    AttackData* GetAttackDataForHitbox(const Capsule& hitbox);
    

    //hitWindow
    void BeginHitWindow(HitWindowID id);
    void EndHitWindow(HitWindowID id);
    bool IsHitWindowActive(HitWindowID id) const;
    bool HasHitTarget(HitWindowID id,void* targetPtr) const;
    void RecordHitTarget(HitWindowID id,void* targetPtr);
    bool HasHitTarget(const Capsule& hitbox, void* targetPtr) const;
    void RecordHitTarget(const Capsule& hitbox, void* targetPtr);

    void SetDamageInvincible(bool enable) { m_damageInvincible = enable; }
    bool ApplyDamage(const HitResult& hitResult, std::function<void(const HitResult&)> onDamage,
        std::function<void()> onDead, float invincibleTime = 0);
    void UpdateInvincible(float elapsedTime);

    //Capsule
    void SetCapsules(const std::vector<Capsule>& capsules) { m_capsules = capsules; }
    void SetHurtboxActive(bool active);
    const std::vector<Capsule>& GetActiveCapsules() const { return m_activeCapsules; }
    void Update(float deltaTime, const std::shared_ptr<Model>& model, const DirectX::XMFLOAT4X4& bodyTransform);
    void SyncCapsulePositions(const std::shared_ptr<Model>& model,const DirectX::XMFLOAT4X4& bodyTransform);
    Capsule* FindCapsule(const std::string& name);
    void RemoveCapsule(std::vector<Capsule>& capsules, const std::string& boneName);

    //Collision
    bool SweptCapsuleVsCapsule(const Capsule& hit,const Capsule& hurt,
        DirectX::XMFLOAT3& push,DirectX::XMFLOAT3& impactPosition,DirectX::XMFLOAT3& impactDirection);

    // AOE setting
    uint64_t CreateAreaHitbox(const std::string& debugName, AttackID damageID, bool shareNormalHit);
    void UpdateAreaHitbox(uint64_t id, const AreaHitbox& area);
    void RemoveAreaHitbox(uint64_t id);
    void SetAuxiliaryDebugCapsules(const std::vector<Capsule>& capsules) { m_auxiliaryDebugCapsules = capsules; }

    //Debug
    void DrawDebugCapsuleGUI(BoxType Boxtype);
    void DrawDebugGUI(std::string AttackIDName);
    void RenderDebugCapsule(ShapeRenderer* renderer);
    void MarkHitboxCollision(const Capsule& hitbox);
    void UpdatePreview(const AnimationAction* action, float normalizedTime,
        const std::shared_ptr<Model>& model, const DirectX::XMFLOAT4X4& bodyTransform);
    void UpdatePreviewOverlaps(const CombatComponent& target);

private:
    void UpdateCapsulePositions(std::vector<Capsule>& capsules, const std::shared_ptr<Model>& model, const DirectX::XMFLOAT4X4& bodyTransform, bool advanceHistory);
    void RefreshActiveCapsules();


private:
    const AttackDatabase* m_attackDatabase = nullptr;
    const AttackData* m_currentAttackData = nullptr;
    bool m_isAttacking = false;

    std::vector<Capsule> m_capsules;       // すべての Capsule プロトタイプ
    std::vector<Capsule> m_activeCapsules; // 現在有効な Capsule
    struct RuntimeAreaHitbox
    {
        Capsule geometry;
        std::unordered_set<void*> hitTargets;
    };
    uint64_t m_nextAreaID = 1;
    std::vector<RuntimeAreaHitbox> m_runtimeAreas;
    std::unordered_map<std::string, Capsule> m_lastAreaDebug;
    std::unordered_set<void*> m_sharedNormalTargets;
    std::vector<Capsule> m_auxiliaryDebugCapsules; // e.g. energy beam debug geometry

    AttackID m_currentAttackID = AttackID::None;
    bool m_hurtboxEnabled = true;
    bool m_damageInvincible = false;

    struct HitWindowState
    {
        bool active = false;
        std::unordered_set<void*>hitTargets;
    };
    std::array<HitWindowState,static_cast<size_t>(HitWindowID::Count)>m_hitWindows;
};

