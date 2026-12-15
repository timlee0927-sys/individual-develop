#include "CombatComponent.h"
#include "Animation/AnimationController.h"
#include "Collision/Collision.h"
#include <cmath>
#include <imgui.h>
#include <magic_enum.hpp>

void CombatComponent::Initialize(const AttackDatabase* attackDatabase)
{
    m_attackDatabase = attackDatabase;
}

void CombatComponent::BeginAttack(AttackID attackID)
{
    m_sharedNormalTargets.clear();
    if (!m_attackDatabase)
        return;

    m_currentAttackID = attackID;
    m_currentAttackData = m_attackDatabase->Get(attackID);

    if (!m_currentAttackData)
        return;

    m_isAttacking = true;
    for (auto& window : m_hitWindows)
    {
        window.active = false;
        window.hitTargets.clear();
    }
    for (auto& cap : m_capsules)
    {
        if (cap.type == BoxType::Hitbox)
        {
            cap.hasLastFrame = false;
        }
    }
    RefreshActiveCapsules();
}

void CombatComponent::EndAttack()
{
    m_sharedNormalTargets.clear();
    for (auto& window : m_hitWindows)
    {
        window.active = false;
        window.hitTargets.clear();
    }
    for (auto& cap : m_capsules)
    {
        if (cap.type == BoxType::Hitbox)
        {
            cap.active = false;
            cap.collision = false;
        }
    }
    m_isAttacking = false;
    m_currentAttackID = AttackID::None;
    m_currentAttackData = nullptr;
    RefreshActiveCapsules();
}

bool CombatComponent::ApplyDamage(const HitResult& hitResult, std::function<void(const HitResult&)> onDamage,
    std::function<void()> onDead,float invincibleTime)
{
    if (hitResult.damage <= 0 || StatusData.health <= 0 || StatusData.invincibleTime > 0.0f)
        return false;

    if (m_damageInvincible)
        return false;

    StatusData.health -= hitResult.damage;
    StatusData.invincibleTime = invincibleTime;

    if (StatusData.health <= 0)
    {
        if (onDead) onDead();
    }
    else
    {
        if (onDamage) onDamage(hitResult);
    }

    return true;

}

void CombatComponent::UpdateInvincible(float elapsedTime)
{
    if (StatusData.invincibleTime > 0.0f)
    {
        StatusData.invincibleTime -= elapsedTime;
        if (StatusData.invincibleTime < 0.0f)
        {
            StatusData.invincibleTime = 0.0f;
        }
    }
}

void CombatComponent::SetHurtboxActive(bool active)
{
    m_hurtboxEnabled = active;
    RefreshActiveCapsules();
}

bool Capsule::BindsToAttack(AttackID id) const
{
    // コンテナが空なら「共通 / すべての技で有効」とみなす
    if (boundAttackIDs.empty()) return true;

    for (const auto& boundID : boundAttackIDs)
    {
        if (boundID == id) return true;
    }
    return false;
}

void CombatComponent::RefreshActiveCapsules()
{
    m_activeCapsules.clear();

    for (auto& cap : m_capsules)
    {
        if (cap.runtimeTemplate) { cap.active = false; continue; }
        // 1. Hurtbox のロジック: 常時有効。ただし m_hurtboxEnabled の設定に従う（無敵フレームや無敵状態では無効にするなど）
        if (cap.type == BoxType::Hurtbox)
        {
            cap.active = m_hurtboxEnabled;
            if (cap.active)
                m_activeCapsules.push_back(cap);
            continue;
        }
        // 2. Hitbox のロジック: 攻撃中で、boundAttackID が現在の AttackID と一致する場合のみ有効
        else if (cap.type == BoxType::Hitbox)
        {
            bool isMatchingAttack = m_isAttacking && cap.BindsToAttack(m_currentAttackID);
            const bool windowMatched = IsHitWindowActive(cap.hitWindow);
            cap.active = isMatchingAttack && windowMatched;
            if (cap.active)
                m_activeCapsules.push_back(cap);
        }
    }
    for (const auto& area : m_runtimeAreas)
        if (area.geometry.active) m_activeCapsules.push_back(area.geometry);
}

void CombatComponent::BeginHitWindow(HitWindowID id)
{
    if (id == HitWindowID::None)
        return;

    HitWindowState& window =
        m_hitWindows[
            static_cast<size_t>(id)];

    window.active = true;

    // 各 window で target に再度命中できる
    window.hitTargets.clear();

    // 新しい window の開始時に、
    // sweep の履歴をリセット
    for (Capsule& cap : m_capsules)
    {
        if (cap.type != BoxType::Hitbox)
            continue;

        if (cap.hitWindow != id)
            continue;

        cap.hasLastFrame = false;
        cap.collision = false;
    }

    RefreshActiveCapsules();
}

void CombatComponent::EndHitWindow(HitWindowID id)
{
    if (id == HitWindowID::None)
        return;

    m_hitWindows[static_cast<size_t>(id)].active = false;
    for (auto& cap : m_capsules)
    {
        if (cap.type == BoxType::Hitbox &&
            cap.hitWindow == id)
        {
            cap.collision = false;
        }
    }
    RefreshActiveCapsules();
}

bool CombatComponent::IsHitWindowActive(HitWindowID id) const
{
    if (id == HitWindowID::None)
        return false;

    return m_hitWindows[static_cast<size_t>(id)].active;
}

bool CombatComponent::HasHitTarget(HitWindowID id,void* targetPtr) const
{
    if (id == HitWindowID::None)
        return false;

    const auto& targets = m_hitWindows[static_cast<size_t>(id)].hitTargets;

    return targets.find(targetPtr)!= targets.end();
}

void CombatComponent::RecordHitTarget(HitWindowID id,void* targetPtr)
{
    if (id == HitWindowID::None)
        return;

    m_hitWindows[static_cast<size_t>(id)].hitTargets.insert(targetPtr);
}

void CombatComponent::Update(float deltaTime, const std::shared_ptr<Model>& model, const DirectX::XMFLOAT4X4& bodyTransform)
{

    UpdateInvincible(deltaTime);

    UpdateCapsulePositions(m_capsules, model, bodyTransform,true);

    RefreshActiveCapsules();
}

void CombatComponent::UpdateCapsulePositions(std::vector<Capsule>& capsules, const std::shared_ptr<Model>& model, const DirectX::XMFLOAT4X4& bodyTransform, bool advanceHistory)
{
    if (!model) return;
    const auto& nodes = model->GetNodes();

    for (Capsule& capsule : capsules)
    {
        if (capsule.worldSpace)
        {
            continue;
        }

        const bool hadHistory = capsule.hasLastFrame;

        DirectX::XMFLOAT3 previousStart{};
        DirectX::XMFLOAT3 previousEnd{};

        if (hadHistory && advanceHistory)
        {
            previousStart = capsule.worldStart;
            previousEnd = capsule.worldEnd;
        }

        auto CommitHistory = [&]()
            {
                if (!hadHistory)
                {
                    capsule.lastWorldStart = capsule.worldStart;
                    capsule.lastWorldEnd = capsule.worldEnd;
                }
                else if (advanceHistory)
                {
                    capsule.lastWorldStart = previousStart;
                    capsule.lastWorldEnd = previousEnd;
                }

                capsule.hasLastFrame = true;
            };

        if (capsule.cachedBoneIndex == -1 && !capsule.boneName.empty())
        {
            for (size_t i = 0; i < nodes.size(); ++i)
            {
                if (nodes[i].name == capsule.boneName)
                {
                    capsule.cachedBoneIndex = static_cast<int>(i);
                    break;
                }
            }
        }

        const Model::Node* bone = (capsule.cachedBoneIndex >= 0 && capsule.cachedBoneIndex < static_cast<int>(nodes.size())) ? &nodes[capsule.cachedBoneIndex] : nullptr;

        DirectX::XMMATRIX boneWorld = bone ?
            DirectX::XMLoadFloat4x4(&bone->globalTransform) * DirectX::XMLoadFloat4x4(&bodyTransform) : DirectX::XMLoadFloat4x4(&bodyTransform);

        if (capsule.followParentBone)
        {
            const Model::Node* parentBone = nullptr;
            for (const Model::Node& node : model->GetNodes())
            {
                if (node.name == capsule.parentBoneName) { parentBone = &node; break; }
            }

            if (bone && parentBone)
            {
                DirectX::XMMATRIX parentWorld = DirectX::XMLoadFloat4x4(&parentBone->globalTransform) * DirectX::XMLoadFloat4x4(&bodyTransform);
                DirectX::XMMATRIX childWorld = DirectX::XMLoadFloat4x4(&bone->globalTransform) * DirectX::XMLoadFloat4x4(&bodyTransform);
                DirectX::XMVECTOR origin = DirectX::XMVectorSet(0, 0, 0, 1);

                DirectX::XMVECTOR parentPosition = DirectX::XMVector3TransformCoord(origin, parentWorld);
                DirectX::XMVECTOR childPosition = DirectX::XMVector3TransformCoord(origin, childWorld);
                DirectX::XMVECTOR direction = DirectX::XMVectorSubtract(childPosition, parentPosition);

                float baseLength = DirectX::XMVectorGetX(DirectX::XMVector3Length(direction));

                if (baseLength > 0.0001f)
                {
                    direction = DirectX::XMVector3Normalize(direction);

                    float capsuleLength = baseLength * capsule.heightOffset;

                    DirectX::XMVECTOR anchorPosition = DirectX::XMVectorAdd(parentPosition,
                            DirectX::XMVectorScale(DirectX::XMVectorSubtract(childPosition, parentPosition),capsule.anchor));

                    if (capsule.anchor < 0.5f)
                    {
                        DirectX::XMVECTOR start = anchorPosition;
                        DirectX::XMVECTOR end = DirectX::XMVectorAdd(start, DirectX::XMVectorScale(direction, capsuleLength));

                        DirectX::XMStoreFloat3(&capsule.worldStart, start);
                        DirectX::XMStoreFloat3(&capsule.worldEnd, end);
                    }
                    else if (capsule.anchor == 0.5f)
                    {
                        DirectX::XMVECTOR halfLength = DirectX::XMVectorScale(direction, capsuleLength * 0.5f);

                        DirectX::XMVECTOR start = DirectX::XMVectorSubtract(anchorPosition, halfLength);
                        DirectX::XMVECTOR end = DirectX::XMVectorAdd(anchorPosition, halfLength);

                        DirectX::XMStoreFloat3(&capsule.worldStart, start);
                        DirectX::XMStoreFloat3(&capsule.worldEnd, end);
                    }
                    else
                    {
                        DirectX::XMVECTOR end = anchorPosition;
                        DirectX::XMVECTOR start = DirectX::XMVectorSubtract(end, DirectX::XMVectorScale(direction, capsuleLength));

                        DirectX::XMStoreFloat3(&capsule.worldStart, start);
                        DirectX::XMStoreFloat3(&capsule.worldEnd, end);
                    }
                }

                CommitHistory();
                continue;
            }
        }

        DirectX::XMVECTOR localCenter = DirectX::XMLoadFloat3(&capsule.localOffset);
        DirectX::XMVECTOR localAxis = DirectX::XMVector3Normalize(DirectX::XMLoadFloat3(&capsule.localAxis));
        DirectX::XMVECTOR worldCenter = DirectX::XMVector3TransformCoord(localCenter, boneWorld);
        DirectX::XMVECTOR worldAxis = DirectX::XMVector3Normalize(DirectX::XMVector3TransformNormal(localAxis, boneWorld));

        DirectX::XMStoreFloat3(&capsule.worldStart, DirectX::XMVectorSubtract(worldCenter, DirectX::XMVectorScale(worldAxis, capsule.halfHeight)));
        DirectX::XMStoreFloat3(&capsule.worldEnd, DirectX::XMVectorAdd(worldCenter, DirectX::XMVectorScale(worldAxis, capsule.halfHeight)));

        CommitHistory();
    }


}

void CombatComponent::SyncCapsulePositions(const std::shared_ptr<Model>& model,
    const DirectX::XMFLOAT4X4& bodyTransform)
{
    UpdateCapsulePositions(m_capsules,model,bodyTransform,false);

    RefreshActiveCapsules();
}

Capsule* CombatComponent::FindCapsule(const std::string& name)
{
    for (Capsule& cap :m_capsules)
    {
        if (cap.boneName == name)
            return &cap;
    }

    return nullptr;
}
void CombatComponent::RemoveCapsule(std::vector<Capsule>& capsules, const std::string& boneName)
{
    capsules.erase(
        std::remove_if(capsules.begin(),capsules.end(),
            [&boneName](const Capsule& capsule)
            {
                return capsule.boneName == boneName;
            }),
        capsules.end());
}


AttackData* CombatComponent::GetAttackDataForHitbox(const Capsule& hitbox) 
{
    if (!m_attackDatabase)
        return nullptr;

    if (hitbox.damageAttackID != AttackID::None)
    {
        return const_cast<AttackData*>(m_attackDatabase->Get(hitbox.damageAttackID));
    }

    return const_cast<AttackData*>(m_currentAttackData);
}

AttackData* CombatComponent::GetMutableAttackData(AttackID id)
{
    if (!m_attackDatabase) return nullptr;
    const AttackData* data = m_attackDatabase->Get(id);
    return const_cast<AttackData*>(data);
}

void CombatComponent::MarkHitboxCollision(const Capsule& hitbox)
{
    if (hitbox.instanceID != 0)
    {
        for (auto& area : m_runtimeAreas)
            if (area.geometry.instanceID == hitbox.instanceID) { area.geometry.collision = true; return; }
        return;
    }

    for (auto& cap : m_capsules)
    {
        if (cap.type != BoxType::Hitbox)
            continue;

        if (cap.boneName == hitbox.boneName &&
            cap.hitWindow == hitbox.hitWindow &&
            cap.damageAttackID == hitbox.damageAttackID)
        {
            cap.collision = true;
            return;
        }
    }
}


uint64_t CombatComponent::CreateAreaHitbox(const std::string& debugName,
    AttackID damageID, bool shareNormalHit)
{
    if (!FindCapsule(debugName) || !GetMutableAttackData(damageID)) return 0;
    RuntimeAreaHitbox area;
    area.geometry.boneName = debugName;
    area.geometry.type = BoxType::Hitbox;
    area.geometry.worldSpace = true;
    area.geometry.useSweep = false;
    area.geometry.areaHitbox = true;
    area.geometry.damageAttackID = damageID;
    area.geometry.instanceID = m_nextAreaID++;
    area.geometry.shareNormalHit = shareNormalHit;
    const uint64_t id = area.geometry.instanceID;
    m_runtimeAreas.push_back(std::move(area));
    return id;
}

void CombatComponent::UpdateAreaHitbox(uint64_t id, const AreaHitbox& area)
{
    for (auto& runtime : m_runtimeAreas)
    {
        Capsule& geometry = runtime.geometry;
        if (geometry.instanceID != id) continue;
        geometry.worldStart = geometry.worldEnd = area.Center();
        geometry.radius = area.Radius();
        geometry.areaShape = area.Params().Shape;
        geometry.minHeight = area.Params().MinHeight;
        geometry.maxHeight = area.Params().MaxHeight;
        geometry.active = area.IsActive();
        return;
    }
}

void CombatComponent::RemoveAreaHitbox(uint64_t id)
{
    for (auto it = m_runtimeAreas.begin(); it != m_runtimeAreas.end(); ++it)
    {
        if (it->geometry.instanceID != id) continue;
        Capsule last = it->geometry;
        last.active = false;
        m_lastAreaDebug[last.boneName] = last; 
        m_runtimeAreas.erase(it);
        return;
    }
}

bool CombatComponent::HasHitTarget(const Capsule& hitbox, void* targetPtr) const
{
    if (hitbox.instanceID == 0)
        return HasHitTarget(hitbox.hitWindow, targetPtr) ||
            (hitbox.hitWindow == HitWindowID::Normal && m_sharedNormalTargets.count(targetPtr) != 0);
    for (const auto& area : m_runtimeAreas)
    {
        if (area.geometry.instanceID == hitbox.instanceID)
            return area.hitTargets.count(targetPtr) != 0 ||
            (hitbox.shareNormalHit && HasHitTarget(HitWindowID::Normal, targetPtr));
    }
    return true; 
}

void CombatComponent::RecordHitTarget(const Capsule& hitbox, void* targetPtr)
{
    if (hitbox.instanceID == 0) { RecordHitTarget(hitbox.hitWindow, targetPtr); return; }
    for (auto& area : m_runtimeAreas)
        if (area.geometry.instanceID == hitbox.instanceID)
        {
            area.hitTargets.insert(targetPtr);
            if (hitbox.shareNormalHit) m_sharedNormalTargets.insert(targetPtr);
            return;
        }
}

bool CombatComponent::SweptCapsuleVsCapsule(const Capsule& hit,const Capsule& hurt,DirectX::XMFLOAT3& push,
    DirectX::XMFLOAT3& impactPosition,DirectX::XMFLOAT3& impactDirection)
{
    if (!hit.active || !hurt.active)
        return false;

    if (hit.type != BoxType::Hitbox ||hurt.type != BoxType::Hurtbox)
        return false;

    // 1 回の Capsule 衝突判定
    auto Test = [&](const DirectX::XMFLOAT3& start,
        const DirectX::XMFLOAT3& end) -> bool
        {
            return Collision::IntersectCapsuleVsCapsule(
                start, end, hit.radius,
                hurt.worldStart, hurt.worldEnd, hurt.radius,
                push,&impactPosition,&impactDirection);
        };

    // 前フレームの位置がない / Sweep を使わない
    if (!hit.useSweep || !hit.hasLastFrame)
    {
        return Test(hit.worldStart, hit.worldEnd);
    }

    auto Distance = [](const DirectX::XMFLOAT3& a,const DirectX::XMFLOAT3& b)
        {
            const float dx = a.x - b.x;
            const float dy = a.y - b.y;
            const float dz = a.z - b.z;

            return std::sqrt(dx * dx + dy * dy + dz * dz);
        };

    const float travel = (std::max)(
        Distance(hit.lastWorldStart, hit.worldStart),
        Distance(hit.lastWorldEnd, hit.worldEnd));

    const float spacing = (std::max)(hit.radius * 0.5f, 0.025f);

    const int sampleCount = std::clamp(static_cast<int>(std::ceil(travel / spacing)),1, 24);

    // 前フレームから現在のフレームまで Capsule を補間
    for (int sample = 0; sample <= sampleCount; ++sample)
    {
        const float t = static_cast<float>(sample) / sampleCount;

        DirectX::XMFLOAT3 start;
        DirectX::XMFLOAT3 end;

        DirectX::XMStoreFloat3(&start,
            DirectX::XMVectorLerp(
                DirectX::XMLoadFloat3(&hit.lastWorldStart),
                DirectX::XMLoadFloat3(&hit.worldStart),t));

        DirectX::XMStoreFloat3(&end,
            DirectX::XMVectorLerp(
                DirectX::XMLoadFloat3(&hit.lastWorldEnd),
                DirectX::XMLoadFloat3(&hit.worldEnd),t));

        if (Test(start, end))
            return true;
    }

    return false;
}

void CombatComponent::DrawDebugGUI(std::string AttackIDName)
{
    if (ImGui::TreeNode((AttackIDName + "Attack Database").c_str()))
    {
        std::vector<AttackID> filteredIDs;
        for (auto id : magic_enum::enum_values<AttackID>())
        {
            if (magic_enum::enum_name(id).starts_with(AttackIDName))
                filteredIDs.push_back(id);
        }
        static std::unordered_map<std::string, int> selectedIndexMap;
        int& selectedIdx = selectedIndexMap[AttackIDName];
        if (!filteredIDs.empty())
        {
            auto ItemGetter = [](void* data, int idx, const char** out_text) -> bool {
                auto& ids = *static_cast<std::vector<AttackID>*>(data);
                *out_text = magic_enum::enum_name(ids[idx]).data();
                return true;
                };

            ImGui::Combo("Select Attack", &selectedIdx, ItemGetter, &filteredIDs, static_cast<int>(filteredIDs.size()));
            AttackID targetID = filteredIDs[selectedIdx];

            if (AttackData* editData = GetMutableAttackData(targetID))
            {
                ImGui::Indent();
                static std::vector<PlayerHitReactionType> values;
                if (values.empty())
                {
                    for (auto v : magic_enum::enum_values<PlayerHitReactionType>())
                        values.push_back(v);
                }

                auto ItemGetter = [](void* data, int idx, const char** out_text) -> bool {
                    auto& vec = *static_cast<std::vector<PlayerHitReactionType>*>(data);
                    *out_text = magic_enum::enum_name(vec[idx]).data();
                    return true;
                    };
                int currentIndex = 0;
                for (int i = 0; i < (int)values.size(); i++)
                {
                    if (values[i] == editData->playerReactionType)
                    {
                        currentIndex = i;
                        break;
                    }
                }

                if (ImGui::Combo("Player HitReaction", &currentIndex, ItemGetter, &values, (int)values.size()))
                {
                    editData->playerReactionType = values[currentIndex];
                }
                //boss counter reaction
                static std::vector<BossHitReactionType> value;
                if (value.empty())
                {
                    for (auto v : magic_enum::enum_values<BossHitReactionType>())
                        value.push_back(v);
                }

                auto ItemGetters = [](void* data, int idx, const char** out_text) -> bool {
                    auto& vec = *static_cast<std::vector<BossHitReactionType>*>(data);
                    *out_text = magic_enum::enum_name(vec[idx]).data();
                    return true;
                    };
                int currentIndexs = 0;
                for (int i = 0; i < (int)value.size(); i++)
                {
                    if (value[i] == editData->bossReactionType)
                    {
                        currentIndexs = i;
                        break;
                    }
                }

                if (ImGui::Combo("Counter Reaction", &currentIndexs, ItemGetters, &value, (int)value.size()))
                {
                    editData->bossReactionType = value[currentIndex];
                }

                ImGui::DragInt("Damage", &editData->damage, 1, 0, 999);
                ImGui::DragFloat("stamiaCost", &editData->stamiaCost, 1, 0, 999);
                ImGui::DragFloat("Horizon Impulse", &editData->impulseHorizonForce, 0.1f, 0.0f, 50.0f);
                ImGui::DragFloat("Up Impulse", &editData->impulseUpForce, 0.1f, 0.0f, 50.0f);
                ImGui::DragFloat("KnockBackDistance", &editData->KnockBackDistance, 0.1f, 0.0f, 50.0f);
                ImGui::DragFloat("CamShakeintensity", &editData->CamShakeintensity, 0.01f, 0.0f, 5.0f);
                ImGui::DragFloat("CamShakeDuration", &editData->CamShakeDuration, 0.01f, 0.0f, 5.0f);
                ImGui::DragFloat("hitStopRate", &editData->hitStopRate, 0.01f, 0.0f, 5.0f);
                ImGui::DragFloat("hitStopDuration", &editData->hitStopDuration, 0.01f, 0.0f, 5.0f);
                ImGui::Checkbox("counterable", &editData->counterable);
                ImGui::DragFloat("stunDamage", &editData->stunPoint, 1.0f, 0.0f, 100.0f);

                ImGui::Unindent();
            }
        }
        ImGui::TreePop();
    }
}

void CombatComponent::DrawDebugCapsuleGUI(BoxType Boxtype)
{
    ImGui::PushID(this);
    ImGui::PushID(static_cast<int>(Boxtype));
    int boxsize = 0;

    for (auto& cap : m_capsules)
    {
        if (cap.type == Boxtype) boxsize++;
    }

    if (boxsize > 1)
    {
        bool allVisible = std::all_of(m_capsules.begin(), m_capsules.end(), [Boxtype](const Capsule& cap)
            { 
                if (cap.type != Boxtype)return true; 
                return cap.visible; 
            });

        if (ImGui::Checkbox("All Always Show", &allVisible))
        {
            for (auto& cap : m_capsules)
            {
                if (cap.type != Boxtype)
                    continue;

                cap.visible = allVisible;
            }
        }
        ImGui::SameLine();

        bool showInAttack = std::all_of(m_capsules.begin(), m_capsules.end(), 
            [Boxtype](const Capsule& cap)
            { 
                if (cap.type != Boxtype) return true;
                return cap.showInAttack; 
            });

        if (ImGui::Checkbox("All showInAttack", &showInAttack))
        {
            for (auto& cap : m_capsules)
            {
                if (cap.type != Boxtype)
                    continue;
                cap.showInAttack = showInAttack;
            }
        }
    }

    for (int i = 0; i < m_capsules.size(); i++)
    {
        auto& Cap = m_capsules[i];

        if (Cap.type != Boxtype) continue;

        ImGui::Separator();
                  
        ImGui::PushID(i);
        ImGui::Text("%s",Cap.boneName.c_str());
        ImGui::SameLine();
        ImGui::Checkbox("visible", &Cap.visible);
        ImGui::SameLine();
        ImGui::Checkbox("enable", &m_hurtboxEnabled);
        ImGui::SameLine();
        if (Cap.type == BoxType::Hitbox)
        {
            ImGui::Checkbox("Attacking", &Cap.showInAttack);
        }
        ImGui::Separator();
            
        
        if (Cap.visible || Cap.showInAttack)
        {
            if (Cap.followParentBone)
            {
                ImGui::DragFloat("Anchor",&Cap.anchor,0.01f,0.0f,1.0f);
                ImGui::DragFloat("Height",&Cap.heightOffset,0.01f,0.0f,3.0f);
                ImGui::DragFloat("radius", &Cap.radius, 0.01f);
            }
            else
            {
                ImGui::DragFloat3("Offset", &Cap.localOffset.x, 0.01f);
                ImGui::DragFloat3("Axis", &Cap.localAxis.x, 0.01f);
                ImGui::DragFloat("Height", &Cap.halfHeight, 0.01f);
                ImGui::DragFloat("radius", &Cap.radius, 0.01f);
            }
        }
        ImGui::PopID();
    }
    ImGui::PopID();
    ImGui::PopID();
}

void CombatComponent::RenderDebugCapsule(ShapeRenderer* renderer)
{
    if (!renderer) return;
    const auto draw = [renderer](const Capsule& Cap)
    {
        if (Cap.areaHitbox)
        {
            const DirectX::XMFLOAT4 color = Cap.collision ?
                DirectX::XMFLOAT4{0, 1, 0, 1} : DirectX::XMFLOAT4{0, 0, 1, 1};
            if (Cap.areaShape == AreaHitboxShape::GroundCircle)
            {
                auto base = Cap.worldStart;
                base.y += Cap.minHeight;
                renderer->DrawCylinder(base, Cap.radius, Cap.maxHeight - Cap.minHeight, color);
            }
            else renderer->DrawSphere(Cap.worldStart, Cap.radius, color);
            return;
        }
        const DirectX::XMVECTOR start = XMLoadFloat3(&Cap.worldStart);
        const DirectX::XMVECTOR end = XMLoadFloat3(&Cap.worldEnd);
        const DirectX::XMVECTOR center = DirectX::XMVectorScale(DirectX::XMVectorAdd(start, end), 0.5f);
        const DirectX::XMVECTOR segment = DirectX::XMVectorSubtract(end, start);

        const float height = DirectX::XMVectorGetX(DirectX::XMVector3Length(segment));
        if (height < 0.001f)
        {
            DirectX::XMFLOAT3 centerFloat;
            DirectX::XMStoreFloat3(&centerFloat, center);
            DirectX::XMFLOAT4 color = Cap.type == BoxType::Hurtbox ? DirectX::XMFLOAT4{ 1, 0, 0, 1 }
                : Cap.collision ? DirectX::XMFLOAT4{ 0, 1, 0, 1 } : DirectX::XMFLOAT4{ 0, 0, 1, 1 };
            renderer->DrawSphere(centerFloat, Cap.radius, color);
            return;
        }

        const DirectX::XMVECTOR axisY = DirectX::XMVector3Normalize(segment);
        const DirectX::XMVECTOR up = DirectX::XMVectorSet(0, 1, 0, 0);
        const DirectX::XMVECTOR forward = DirectX::XMVectorSet(0, 0, 1, 0);

        const float upDot = std::fabs(DirectX::XMVectorGetX(DirectX::XMVector3Dot(axisY, up)));

        const DirectX::XMVECTOR reference = upDot > 0.99f ? forward : up;

        const DirectX::XMVECTOR axisX = DirectX::XMVector3Normalize( 
            DirectX::XMVector3Cross(reference, axisY));

        const DirectX::XMVECTOR axisZ = DirectX::XMVector3Normalize(
                DirectX::XMVector3Cross(axisX, axisY));

        DirectX::XMMATRIX transform;
        transform.r[0] = axisX;
        transform.r[1] = axisY;
        transform.r[2] = axisZ;
        transform.r[3] = DirectX::XMVectorSetW(center, 1.0f);

        DirectX::XMFLOAT4X4 worldTransform;
        DirectX::XMStoreFloat4x4(&worldTransform, transform);

        DirectX::XMFLOAT4 color;

        if (Cap.type == BoxType::Hurtbox) 
        { 

            color = { 1, 0, 0, 1 }; 
            renderer->DrawCapsule(worldTransform, Cap.radius, height, color);
        }
        else if (Cap.type == BoxType::Hitbox) 
        {
            if (Cap.collision)
                color = { 0, 1, 0, 1 };
            else
                color = { 0, 0, 1, 1 };
            renderer->DrawCapsule(worldTransform, Cap.radius, height, color);
        }
    };

    for (const Capsule& cap : m_capsules)
    {
        if (cap.runtimeTemplate) continue;
        if (cap.visible || (cap.type == BoxType::Hitbox && cap.active && cap.showInAttack)) draw(cap);
    }
    for (const auto& runtime : m_runtimeAreas)
    {
        const Capsule& cap = runtime.geometry;
        const Capsule* settings = FindCapsule(cap.boneName);
        if (settings && (settings->visible || (cap.active && settings->showInAttack))) draw(cap);
    }
    for (const auto& [name, cap] : m_lastAreaDebug)
    {
        const Capsule* settings = FindCapsule(name);
        const bool hasCurrent = std::any_of(m_runtimeAreas.begin(), m_runtimeAreas.end(),
            [&name](const RuntimeAreaHitbox& area) { return area.geometry.boneName == name; });
        if (settings && settings->visible && !hasCurrent) draw(cap);
    }
    for (const Capsule& cap : m_auxiliaryDebugCapsules)
        if (cap.visible) draw(cap);
}

void CombatComponent::UpdatePreview(const AnimationAction* action, float normalizedTime,
    const std::shared_ptr<Model>& model, const DirectX::XMFLOAT4X4& bodyTransform)
{
    m_isAttacking = false;
    m_currentAttackID = AttackID::None;
    m_currentAttackData = nullptr;
    for (auto& window : m_hitWindows)
    {
        window.active = false;
        window.hitTargets.clear();
    }

    if (action &&
        normalizedTime >= action->AnimationInTime &&
        normalizedTime < action->AnimationOutTime)
    {
        auto events = action->events;
        std::stable_sort(events.begin(), events.end(),
            [](const AnimationEvent& a, const AnimationEvent& b)
            { return a.normalizedTime < b.normalizedTime; });

        for (const auto& event : events)
        {
            if (event.normalizedTime > normalizedTime) break;
            if (event.name == "AttackStart")
            {
                m_isAttacking = action->attackID != AttackID::None;
                for (auto& window : m_hitWindows) window.active = false;
            }
            else if (event.name == "AttackEnd")
            {
                m_isAttacking = false;
                for (auto& window : m_hitWindows) window.active = false;
            }
            else if (event.name == "HitStart")
                m_hitWindows[static_cast<size_t>(HitWindowID::Normal)].active = true;
            else if (event.name == "HitEnd")
                m_hitWindows[static_cast<size_t>(HitWindowID::Normal)].active = false;
        }

        if (m_isAttacking)
        {
            m_currentAttackID = action->attackID;
            if (m_attackDatabase)
                m_currentAttackData = m_attackDatabase->Get(m_currentAttackID);
        }
    }

    for (auto& capsule : m_capsules)
    {
        capsule.collision = false;
        capsule.hasLastFrame = false;
    }
    UpdateCapsulePositions(m_capsules,model,bodyTransform,false);
    for (auto& capsule : m_capsules)
    {
        capsule.lastWorldStart = capsule.worldStart;
        capsule.lastWorldEnd = capsule.worldEnd;
        capsule.hasLastFrame = false;
    }

    RefreshActiveCapsules();
}

void CombatComponent::UpdatePreviewOverlaps(const CombatComponent& target)
{
    for (auto& hit : m_capsules)
    {
        hit.collision = false;
        if (hit.type != BoxType::Hitbox || !hit.active) continue;

        for (const auto& hurt : target.m_activeCapsules)
        {
            if (hurt.type != BoxType::Hurtbox || !hurt.active) continue;
            DirectX::XMFLOAT3 push{};
            if (Collision::IntersectCapsuleVsCapsule(hit.worldStart, hit.worldEnd,
                hit.radius, hurt.worldStart, hurt.worldEnd, hurt.radius, push))
            {
                hit.collision = true;
                break;
            }
        }
    }
    RefreshActiveCapsules();
}
