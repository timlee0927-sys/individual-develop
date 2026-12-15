#include "character.h"
#include "System/Graphics.h"
#include <imgui.h>
#include <algorithm>

void Character::UpdateTransform()
{
    Body.scale = { Body.scaleFactor, Body.scaleFactor, Body.scaleFactor };
    DirectX::XMMATRIX S = DirectX::XMMatrixScaling(Body.scale.x, Body.scale.y, Body.scale.z);
    DirectX::XMMATRIX R = DirectX::XMMatrixRotationRollPitchYaw(Body.angle.x, Body.angle.y, Body.angle.z);
    DirectX::XMMATRIX T = DirectX::XMMatrixTranslation(Body.position.x, Body.position.y, Body.position.z);
    DirectX::XMMATRIX W = S * R * T;
    DirectX::XMStoreFloat4x4(&Body.transform, W);

    Monster.scale = { Monster.scaleFactor, Monster.scaleFactor, Monster.scaleFactor };
    DirectX::XMMATRIX S1 = DirectX::XMMatrixScaling(Monster.scale.x, Monster.scale.y, Monster.scale.z);
    DirectX::XMMATRIX R1 = DirectX::XMMatrixRotationRollPitchYaw(Monster.angle.x, Monster.angle.y, Monster.angle.z);
    DirectX::XMMATRIX T1 = DirectX::XMMatrixTranslation(Monster.position.x, Monster.position.y, Monster.position.z);
    DirectX::XMMATRIX W1 = S1 * R1 * T1;
    DirectX::XMStoreFloat4x4(&Monster.transform, W1);
}

void Character::SetEquipment(Transform& equipment, const char* nodeName)
{
    DirectX::XMMATRIX S1 = DirectX::XMMatrixScaling(equipment.scale.x, equipment.scale.y, equipment.scale.z);
    DirectX::XMMATRIX R1 = DirectX::XMMatrixRotationRollPitchYaw(equipment.angle.x, equipment.angle.y, equipment.angle.z);
    DirectX::XMMATRIX T1 = DirectX::XMMatrixTranslation(equipment.position.x, equipment.position.y, equipment.position.z);
    DirectX::XMMATRIX M1 = S1 * R1 * T1;
    
    for (const Model::Node& node : Body.model->GetNodes())
    {
        if (node.name == nodeName)
        {
            DirectX::XMMATRIX RHT = DirectX::XMLoadFloat4x4(&node.globalTransform) * DirectX::XMLoadFloat4x4(&Body.transform);
            DirectX::XMMATRIX W1 = M1  * RHT;
            DirectX::XMStoreFloat4x4(&equipment.transform, W1);
            break;
        }
    }
}

DirectX::XMFLOAT3 Character::GetBodynodePostion(const std::string& nodeName)
{
    const auto& nodes = Body.model->GetNodes();

    for (const auto& node : nodes)
    {
        if (node.name == nodeName)
        {
            DirectX::XMMATRIX M = DirectX::XMLoadFloat4x4(&node.globalTransform) * DirectX::XMLoadFloat4x4(&Body.transform);

            DirectX::XMVECTOR world = DirectX::XMVector3Transform( DirectX::XMVectorSet(0, 0, 0, 1), M);

            DirectX::XMFLOAT3 pos;
            DirectX::XMStoreFloat3(&pos, world);
            return pos;   
        }
    }

    return { 0,0,0 };
}

const DirectX::XMFLOAT3 Character::GetBodynodeForward(const std::string& nodeName)
{
    const auto& nodes = Body.model->GetNodes();

    for (const auto& node : nodes)
    {
        if (node.name == nodeName)
        {
            DirectX::XMMATRIX M =
                XMLoadFloat4x4(&node.globalTransform) *
                XMLoadFloat4x4(&Body.transform);

            // Node の local +Z 方向
            DirectX::XMVECTOR localForward = DirectX::XMVectorSet(0, 0, 1, 0);
            DirectX::XMVECTOR worldForward = DirectX::XMVector3TransformNormal(localForward, M);
            worldForward = DirectX::XMVector3Normalize(worldForward);

            DirectX::XMFLOAT3 forward;
            DirectX::XMStoreFloat3(&forward, worldForward);

            return forward;
        }
    }
    return { 0,0,1 };
}

void Character::AddRootMotion(const DirectX::XMFLOAT3& localMotion,float MotionScale)
{
    const DirectX::XMVECTOR local = DirectX::XMVectorSet(
        localMotion.x * MotionScale,
        0.0f,
        localMotion.z * MotionScale,
        0.0f);

    const DirectX::XMMATRIX rotation = DirectX::XMMatrixRotationY(Body.angle.y);

    DirectX::XMFLOAT3 worldMotion;
    DirectX::XMStoreFloat3(&worldMotion,XMVector3TransformNormal(local, rotation));

    animationFactor.rootMotionMove.x += worldMotion.x;
    animationFactor.rootMotionMove.z += worldMotion.z;
}

void Character::DrawDebugGUI(std::string label)
{
    const char* shaderID[] = { "PBR","Lambert" };
    if (ImGui::BeginCombo(("ShaderMode" + label).c_str(), shaderID[m_pbr_data_override.usePBR])) // 現在選択中の項目を Label に表示
    {
        for (int n = 0; n < IM_ARRAYSIZE(shaderID); n++)
        {
            bool is_selected = (m_pbr_data_override.usePBR == n);
            if (ImGui::Selectable(shaderID[n], is_selected))
            {
                m_pbr_data_override.usePBR = n;
            }
            if (is_selected)
                ImGui::SetItemDefaultFocus(); // マウスまたはキーボードのフォーカス
        }
        ImGui::EndCombo();
    }

    if (ImGui::TreeNode(reinterpret_cast<const char*>(u8"PBRパラメータ")))
    {
        ImGui::DragFloat(("Metal" + label).c_str(), &m_pbr_data_override.metalness, 0.0001f, -1.0f, +1.0f);
        ImGui::DragFloat(("Rough" + label).c_str(), &m_pbr_data_override.roughness, 0.0001f, -1.0f, +1.0f);
        ImGui::DragFloat((reinterpret_cast<const char*>(u8"モデル間受光") + label).c_str(), &m_pbr_data_override.occlusionStrength, 0.1f, 0.0f, +1.0f);
        ImGui::DragFloat((reinterpret_cast<const char*>(u8"凹凸感(法線強度") + label).c_str(), &m_pbr_data_override.normalStrength, 0.1f, 0.0f, +1.0f);
        ImGui::DragFloat((reinterpret_cast<const char*>(u8"非金属反射率") + label).c_str(), &m_pbr_data_override.albedoStrength, 0.1f, 0.0f, +1.0f);
        ImGui::DragFloat((reinterpret_cast<const char*>(u8"自己発光") + label).c_str(), &m_pbr_data_override.emissiveStrength, 0.1f, 0.0f, +1.0f);
        ImGui::TreePop();
    }

    if (ImGui::TreeNode("Transform"))
    {
        ImGui::DragFloat3(("Position" + label).c_str(), &Body.position.x, 0.1f);
        ImGui::DragFloat3(("Rotation" + label).c_str(), &Body.angle.x, 0.1f);
        ImGui::DragFloat(("Scale" + label).c_str(), &Body.scaleFactor, 0.1f);


        ImGui::TreePop();
    }


    if (ImGui::TreeNode("SphereCast"))
    {
        ImGui::Checkbox("Render", &c_movementComp.sphereCastFactor.debugRender);
        ImGui::DragFloat("Radius", &c_movementComp.sphereCastFactor.sphereRadius, 0.01f, 0.01f, 0);
        ImGui::DragFloat("SkinWidth", &c_movementComp.sphereCastFactor.skinWidth, 0.01f, 0.01f, 0);
        ImGui::DragFloat("StepOffset", &c_movementComp.sphereCastFactor.stepOffset, 0.01f, 0.01f, 0);
        ImGui::DragFloat("SlopeLimit", &c_movementComp.sphereCastFactor.slopeLimit, 0.01f, 0.01f, 0);

        ImGui::TreePop();
    }


    if (ImGui::TreeNode("IK"))
    {
        c_ikComp.DrawDebugGUI();
        ImGui::TreePop();
    }

}

void Character::RenderDebugPrimitive(const RenderContext& rc,ShapeRenderer* renderer)
{
    ///// カプセル描画spherecast
    {
        if (c_movementComp.sphereCastFactor.debugRender)
        {
            const DirectX::XMFLOAT4 capsuleColor = { 0, 1, 0, 1 };
            DirectX::XMMATRIX CapsuleTransform = DirectX::XMMatrixTranslation(Body.position.x, Body.position.y, Body.position.z);
            DirectX::XMFLOAT4X4 capsuleTransform;
            DirectX::XMStoreFloat4x4(&capsuleTransform, CapsuleTransform);
            capsuleTransform._42 += c_movementComp.sphereCastFactor.sphereRadius + c_movementComp.sphereCastFactor.stepOffset * 0.5f;
            renderer->DrawCapsule(capsuleTransform, c_movementComp.sphereCastFactor.sphereRadius, c_movementComp.sphereCastFactor.stepOffset, capsuleColor);
            renderer->DrawCapsule(capsuleTransform, c_movementComp.sphereCastFactor.sphereRadius + c_movementComp.sphereCastFactor.skinWidth, c_movementComp.sphereCastFactor.stepOffset, { 1,0,0,1 });
        }
    }
}

void Character::PrepareAnimationPreview()
{
    c_combatComp.EndAttack();
    c_animation.ConsumeRootMotion();
    c_animation.Stop(AnimationLayer::UpperBody);
    c_animation.Stop(AnimationLayer::Additive);
    animationFactor.rootMotionMove = {};
    m_lastPreviewRevision = static_cast<size_t>(-1);
    m_lastPreviewAction.clear();
    m_previewToggleEvents.clear();
    ResetAnimationPreviewEffects();
    ResetAnimationPreviewToggles();
}

void Character::UpdateAnimationPreview(float elapsedTime)
{
    if (!Body.model) return;
    if (c_animation.PreviewRevision() != m_lastPreviewRevision)
        ResetAnimationPreviewEffects();
    const size_t revisionBeforeUpdate = c_animation.PreviewRevision();
    const bool playing = c_animation.GetPlayBackRate() > 0.0f;
    const float previewDelta = playing ? AnimationPreviewDelta(elapsedTime) : 0.0f;
    UpdateTransform();
    c_animation.UpdatePreview(previewDelta, Body.transform);
    if (c_animation.PreviewRevision() != revisionBeforeUpdate)
        ResetAnimationPreviewEffects();
    c_animation.ConsumeRootMotion();
    animationFactor.rootMotionMove = {};
    Body.model->UpdateTransform(Body.transform);

    const auto states = IsAnimationPreview() ? c_animation.PreviewStateEvents() :
        std::vector<AnimationEvent>{};
    const bool sameStates = states.size() == m_previewToggleEvents.size() &&
        std::equal(states.begin(), states.end(), m_previewToggleEvents.begin(),
            [](const AnimationEvent& a, const AnimationEvent& b)
            { return a.name == b.name && a.normalizedTime == b.normalizedTime; });
    const bool restarted = c_animation.PreviewRevision() != m_lastPreviewRevision ||
        c_animation.CurrentAction() != m_lastPreviewAction;
    if (restarted || !sameStates)
    {
        ResetAnimationPreviewToggles();
        for (const auto& event : states) DispatchAnimationPreviewEvent(event);
        m_previewToggleEvents = states;
    }
    m_lastPreviewRevision = c_animation.PreviewRevision();
    m_lastPreviewAction = c_animation.CurrentAction();

    auto events = c_animation.ScrubEvents();
    const auto playedEvents = c_animation.EventsThisFrame();
    events.insert(events.end(), playedEvents.begin(), playedEvents.end());
    c_animation.ClearScrubEvents();
    if (IsAnimationPreview())
        for (const auto& event : events)
            if (!CharacterAnimationController::IsPreviewStateEvent(event) &&
                !CharacterAnimationController::IsPreviewGameplayEvent(event))
                DispatchAnimationPreviewEvent(event);

    ApplyAnimationPreviewIK(elapsedTime);
    Body.model->UpdateTransform(Body.transform);
    const AnimationAction* action = c_animation.IsSequenceActive() ? nullptr :
        c_animation.Definition(c_animation.CurrentAction(AnimationLayer::Base));
    c_combatComp.UpdatePreview(action,
        c_animation.NormalizedTime(AnimationLayer::Base), Body.model, Body.transform);
    TickAnimationPreviewEffects(elapsedTime);
}

void Character::FinishAnimationPreview()
{
    PrepareAnimationPreview();
    c_animation.Play("Idle", AnimationLayer::Base, true);
    c_animation.SetPlaybackRate(1.0f);
    animationFactor.previewMode = false;
}
