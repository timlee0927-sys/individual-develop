#include "IKComponent.h"
#include <imgui.h>

void IKComponent::SetupFootIK(const std::shared_ptr<Model>& model, const char* leftThigh, const char* leftLeg, const char* leftFoot, const char* leftToe,
    const char* rightThigh, const char* rightLeg, const char* rightFoot, const char* rightToe,
    const char* pelvis)
{
    auto findNode = [model](const char* name) -> Model::Node*
        {
            for (Model::Node& node : model->GetNodes())
            {
                if (node.name == name) return &node;
            }
            return nullptr;
        };

        footIK.leftFootIKBone.thighNode = findNode(leftThigh);
        footIK.leftFootIKBone.legNode = findNode(leftLeg);
        footIK.leftFootIKBone.footNode = findNode(leftFoot);
        footIK.leftFootIKBone.toeNode = findNode(leftToe);
        footIK.rightFootIKBone.thighNode = findNode(rightThigh);
        footIK.rightFootIKBone.legNode = findNode(rightLeg);
        footIK.rightFootIKBone.footNode = findNode(rightFoot);
        footIK.rightFootIKBone.toeNode = findNode(rightToe);
        footIK.hipsNodeIndex = model->GetNodeIndex(pelvis);
}

void IKComponent::RegisterLookAtProfile(const std::shared_ptr<Model>& model, const std::string& profileName, 
    const std::vector<std::pair<const char*, float>>& boneDefs, DirectX::XMFLOAT2 yawLimit, DirectX::XMFLOAT2 pitchLimit, float trackingSpeed, float recoverSpeed)
{
    if (!model) return;

    LookAtProfileData profileData;
    profileData.yawLimit = yawLimit;
    profileData.pitchLimit = pitchLimit;
    profileData.trackingSpeed = trackingSpeed;
    profileData.recoverSpeed = recoverSpeed;

    for (const auto& def : boneDefs)
    {
        int idx = model->GetNodeIndex(def.first);
        if (idx < 0) continue;

        Model::Node& node = model->GetNodes().at(idx);

        LookAtIKBone boneData;
        boneData.node = &node;
        boneData.weight = def.second; // この bone が担当する割合を設定（例: 0.15f）

        // bone の Local Forward を計算
        DirectX::XMMATRIX worldTransform = DirectX::XMLoadFloat4x4(&node.worldTransform);
        DirectX::XMMATRIX invWorld = DirectX::XMMatrixInverse(nullptr, worldTransform);
        DirectX::XMVECTOR forward = DirectX::XMVector3Normalize(
            DirectX::XMVector3TransformNormal(DirectX::XMVectorSet(0, 0, 1, 0), invWorld)
        );
        DirectX::XMStoreFloat3(&boneData.forward, forward);

        profileData.chain.push_back(boneData);
    }

    m_lookAtProfiles[profileName] = std::move(profileData);

    if (m_defaultProfile.empty())
    {
        m_defaultProfile = profileName; 
        m_currentProfile = profileName;
    }

  
}

void IKComponent::SetLookAtProfile(const std::string& profileName, bool track)
{
    if (m_lookAtProfiles.find(profileName) != m_lookAtProfiles.end())
    {
        m_currentProfile = profileName;
        m_track = track;
    }
}

void IKComponent::ResetToDefaultProfile(bool track)
{
    if (!m_defaultProfile.empty())
    {
        SetLookAtProfile(m_defaultProfile, track);
    }
}

void IKComponent::UpdateLookAtIK(float elapsedTime, const DirectX::XMFLOAT4X4& bodyTransform, const DirectX::XMFLOAT3& targetPos, const std::shared_ptr<Model>& model, bool vertical)
{
    for (auto& [profileName, profileData] : m_lookAtProfiles)
    {
        bool isCurrent = (profileName == m_currentProfile);

        ikSolver.SetLookAtIKParam(
            profileData.yawLimit,
            profileData.pitchLimit,
            profileData.trackingSpeed,
            profileData.recoverSpeed
        );

        // Recover 中の bone が Profile 内にあるか確認
        bool isRecovering = false;
        for (const auto& bone : profileData.chain) {
            if (bone.recovering) { isRecovering = true; break; }
        }

        // 現在使用中、または Recover 中の Profile だけ IK を計算する
        if (isCurrent || isRecovering)
        {
            for (LookAtIKBone& boneData : profileData.chain)
            {
                if (isCurrent && !boneData.recovering)
                {
                    boneData.target = targetPos;
                }
                bool canTrack = isCurrent && m_track && !boneData.recovering;
                // track 状態を渡す。現在の Profile なら true、Recover 中なら false
                ikSolver.UpdateLookAtIK(elapsedTime, boneData, bodyTransform, targetPos, model, canTrack, vertical);
            }
        }
    }
}

void IKComponent::RecoverLookAt(const std::string& profileName)
{
    auto it = m_lookAtProfiles.find(profileName);
    if (it == m_lookAtProfiles.end()) return;

    std::vector<LookAtIKBone>& chain = it->second.chain;

    ikSolver.ResetLookAtIK(chain);
   

}

void IKComponent::DrawDebugGUI()
{
    if (ImGui::TreeNode("FootIK"))
    {
        ikSolver.DrawFootIKDebugGUI();
        ImGui::TreePop();
    }
    if (ImGui::TreeNode("LookAt"))
    {
        for (auto& [profileName, profileData] : m_lookAtProfiles)
        {
            // 現在使用中の Profile として記録
            bool isActive = (profileName == m_currentProfile);
            std::string treeLabel = profileName + "###Profile_" + profileName;

            if (ImGui::TreeNode(treeLabel.c_str()))
            {
                if (isActive)
                {
                    ImGui::SameLine();
                    ImGui::TextColored(ImVec4(0.2f, 0.8f, 0.2f, 1.0f), "[ACTIVE]");
                }
                // この Profile に切り替えるボタン
                if (ImGui::Button("Activate This Profile"))
                {
                    SetLookAtProfile(profileName);
                }
                ImGui::SameLine();
                if (ImGui::Button("Trigger Recover"))
                {
                    RecoverLookAt(profileName);
                }

                ImGui::Spacing();
                ImGui::TextDisabled("--- IK Parameters ---");

                ImGui::SliderFloat2("Yaw Limit (L/R)", &profileData.yawLimit.x, 0.1f, 180.0f, "%.1f deg");
                ImGui::SliderFloat2("Pitch Limit (U/D)", &profileData.pitchLimit.x, 0.1f, 90.0f, "%.1f deg");
                ImGui::SliderFloat("Tracking Speed", &profileData.trackingSpeed, 0.01f, 5.0f, "%0.2f");
                ImGui::SliderFloat("Recover Speed", &profileData.recoverSpeed, 0.01f, 5.0f, "%0.2f");

                ImGui::Spacing();
                if (ImGui::TreeNode("Bones"))
                {
                    for (size_t i = 0; i < profileData.chain.size(); ++i)
                    {
                        auto& bone = profileData.chain[i];
                        std::string boneName = bone.node ? bone.node->name : "Unknown";

                        ImGui::Text("[%d] %s", static_cast<int>(i), boneName.c_str());
                        if (bone.recovering)
                        {
                            ImGui::SameLine();
                            ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.0f, 1.0f), "(Recovering)");
                        }
                        //ImGui::SameLine();
                        std::string sliderID = "Weight###Weight_" + profileName + "_" + std::to_string(i);
                        ImGui::SliderFloat(sliderID.c_str(), &bone.weight,0.01,1.0f,"%.2f");
                        
                    }
                    ImGui::TreePop(); 
                }
                ImGui::TreePop(); 
            }
        }
        ImGui::TreePop();
    }
}


