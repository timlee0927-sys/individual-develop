#include "PlayerPhysicsBoneComponent.h"
#include <imgui.h>
#include "System/Graphics.h"
#include "System/PrimitiveRenderer.h"

void PlayerPhysicsBoneComponent::SetUpBone(Model* model)
{
    if (!model) return;

    auto findNode = [model](const char* name) -> Model::Node* 
        {
            for (Model::Node& node : model->GetNodes()) 
            {
                if (node.name == name) return &node;
            }
            return nullptr;
        };

    // ï®óùbone
    {
        struct PhysicsBoneParam
        {
            const char* name;
            bool         isRoot;
            float collisionRadius;
        };
        struct PhysicsBoneGroupDef
        {
            const char* groupName;
            std::vector<PhysicsBoneParam> params;
        };
        const std::vector<PhysicsBoneGroupDef> groupDefs =
        {
            { "hairBack",       { {"hair_back_01",true,debugSize}, {"hair_back_02",false,debugSize}, {"hair_back_03",false,debugSize} } },

            { "hairFrL",        { {"hair_fr_l_01",true,debugSize}, {"hair_fr_l_02",false,debugSize}, {"hair_fr_l_03",false,debugSize} } },

            { "hairFrR",        { {"hair_fr_r_01",true,debugSize}, {"hair_fr_r_02",false,debugSize}, {"hair_fr_r_03",false,debugSize} } },

            { "hairMidL",       { {"hair_mid_l_01",true,debugSize}, {"hair_mid_l_02",false,debugSize}, {"hair_mid_l_03",false,debugSize}}},

            { "hairMidStrandL",       { {"hair_mid_l_01",true,debugSize},
                                   {"hair_mid_strand_l_01",false,debugSize}, {"hair_mid_strand_l_02",false,debugSize} } },

            { "hairMidR",       { {"hair_mid_r_01",true,debugSize}, {"hair_mid_r_02",false,debugSize}, {"hair_mid_r_03",false,debugSize} } },

            { "hairStrandBackA", { {"hair_strand_back_01",true,debugSize}, {"hair_strand_back_02",false,debugSize}, {"hair_strand_back_03",false,debugSize} } },

            { "hairStrandBackB", { {"hair_strand_back_01",true,debugSize}, {"hair_strand_back_04",false,debugSize}, {"hair_strand_back_05",false,debugSize} } },

            { "hairStrandBkL",  { {"hair_strand_bk_l_01",true,debugSize},{"hair_strand_bk_l_02",false,debugSize}, {"hair_strand_bk_l_03",false,debugSize} } },

            { "hairStrandMidA", { {"hair_strand_mid_r_01",true,debugSize}, {"hair_strand_mid_r_02",false,debugSize}, {"hair_strand_mid_r_03",false,debugSize} } },

            { "hairStrandMidB", { {"hair_strand_mid_r_01",true,debugSize}, {"hair_strand_mid_r_04",false,debugSize}, {"hair_strand_mid_r_05",false,debugSize} } },

            { "hairTopFrL",     { {"hair_top_fr_l_01",true,debugSize}, {"hair_top_fr_l_02",false,debugSize} } },

            { "hairTopFrR",     { {"hair_top_fr_r_01",true,debugSize}, {"hair_top_fr_r_02",false,debugSize} } },

            { "hairTopMid",     { {"hair_top_mid_01",true,debugSize}, {"hair_top_mid_02",false,debugSize} } },

            { "hairTopMidL",    { {"hair_top_mid_l_01",true,debugSize}, {"hair_top_mid_l_02",false,debugSize} } },


        };

        hairGroups.clear();
        hairGroups.reserve(groupDefs.size());
        for (const auto& def : groupDefs)
        {
            HairBoneGroup group;
            group.name = def.groupName;
            group.bones.resize(def.params.size());
            for (size_t i = 0; i < def.params.size(); ++i)
            {
                PhysicsBone& bone = group.bones[i];
                bone.node = findNode(def.params[i].name);
                bone.collisionRadius = def.params[i].collisionRadius;
                bone.localPosition = bone.node->position;
                bone.localRotation = bone.node->rotation;
                bone.defaultLocalRotation = bone.node->rotation;
                bone.defaultLocalTransform = bone.node->localTransform;
                bone.worldTransform = bone.node->worldTransform;
                bone.oldWorldPosition.x = bone.node->worldTransform._41;
                bone.oldWorldPosition.y = bone.node->worldTransform._42;
                bone.oldWorldPosition.z = bone.node->worldTransform._43;
                bone.isRoot = (i == 0);

            }
            hairGroups.push_back(std::move(group));
        }
    }
    // Collision bone
    {
        struct CollisionBoneParam
        {
            const char* name;
            float				radius;
            DirectX::XMFLOAT3	offset;
        };
        const CollisionBoneParam upperBodyCollisionBoneParams[] =
        {
            { "neck_01",        0.06f, { 0.00f, 0.0f, 0.0f } },
            { "neck_02",          0.03f, { 0.00f, 0.0f, 0.0f } },
            { "head",          0.2f, {-0.04f, 0.0f, 0.48f } },

        };
        auto setupCollisionBones = [&](std::vector<CollisionBone>& bones, const CollisionBoneParam boneParams[], int boneCount)
            {
                bones.resize(boneCount);
                for (int i = 0; i < boneCount; ++i)
                {
                    const CollisionBoneParam& param = boneParams[i];
                    CollisionBone& bone = bones.at(i);
                    bone.node = findNode(param.name);
                    bone.offset = param.offset;
                    bone.radius = param.radius;
                }
            };
        setupCollisionBones(CollisionBones, upperBodyCollisionBoneParams, _countof(upperBodyCollisionBoneParams));
    }
}

void PlayerPhysicsBoneComponent::Update(float elapsedTime, ParticleRender* particleRender)
{
    const DirectX::XMFLOAT3& wind = particleRender->GetWindDirection();
    DirectX::XMFLOAT3 gravity = { 0, -0.2f * elapsedTime, 0 };
    DirectX::XMFLOAT3 baseForce = { 0, 0, 0 };
    DirectX::XMFLOAT3 windForce =
    {
        wind.x * windToHairScale * elapsedTime,
        wind.y * windToHairScale * elapsedTime,
        wind.z * windToHairScale * elapsedTime
    };

    for (HairBoneGroup& group : hairGroups)
    {
        if (!group.enabled)
            continue;

        DirectX::XMFLOAT3 force =
        {
            gravity.x + windForce.x + group.force.x * elapsedTime,
            gravity.y + windForce.y + group.force.y * elapsedTime,
            gravity.z + windForce.z + group.force.z * elapsedTime,
        };


        physicalBoneSolver.ComputePhysicsBones(group.bones, CollisionBones, force, 0.05f);
    }
}

void PlayerPhysicsBoneComponent::DrawDebugGUI()
{
    bool visibleCollisionBone = visibleCollisionBones;

    //collision bone
    if (ImGui::Checkbox("Collision Bone", &visibleCollisionBone))
        visibleCollisionBones = visibleCollisionBone;
    ImGui::Separator();
    {
        auto drawCollisionBoneInfo = [&](const char* name, std::vector<CollisionBone>& bones, bool& visible)
            {
                ImGui::Checkbox(name, &visible);

                if (visible)
                {
                    // ï\ÇÃï`âÊ
                    ImGui::Columns(3, "columns");
                    ImGui::SetColumnWidth(0, 130);
                    ImGui::SetColumnWidth(1, 60);
                    ImGui::SetColumnWidth(2, 200);
                    ImGui::Separator();

                    ImGui::Text("Name"); ImGui::NextColumn();
                    ImGui::Text("Radius"); ImGui::NextColumn();
                    ImGui::Text("Offset"); ImGui::NextColumn();
                    ImGui::Separator();

                    for (CollisionBone& bone : bones)
                    {
                        ImGui::Text(bone.node->name.c_str()); ImGui::NextColumn();
                        ImGui::PushID(&bone.radius);
                        ImGui::DragFloat("", &bone.radius, 0.01f, 0, 1.0f); ImGui::NextColumn();
                        ImGui::PopID();
                        ImGui::PushID(&bone.offset);
                        ImGui::DragFloat3("", &bone.offset.x, 0.01f); ImGui::NextColumn();
                        ImGui::PopID();
                    }
                    ImGui::Columns(1);
                }
            };
        drawCollisionBoneInfo("UpperBody", CollisionBones, visibleCollisionBones);
    }

    ImGui::Separator();

    bool anyVisible = false;
    for (auto& g : hairGroups)
        anyVisible |= g.visible;

    //physics bone
    ImGui::DragFloat("windToHairScale", &windToHairScale, 0.01f, 0.0f, 5.0f);
    if (ImGui::Checkbox("Physics Bone Visible", &anyVisible))
    {
        for (auto& g : hairGroups)
            g.visible = anyVisible;
    }
    ImGui::Separator();

    bool anyEnable = false;
    for (auto& g : hairGroups)
        anyEnable |= g.enabled;

    if (ImGui::Checkbox("Physics Bone Enable", &anyEnable))
    {
        for (auto& g : hairGroups)
            g.enabled = anyEnable;
    }
    ImGui::Separator();

    // ?ëgàÍçsÅFName / Visible / Enable / Force
    ImGui::Columns(4, "group_columns");
    ImGui::SetColumnWidth(0, 150);
    ImGui::SetColumnWidth(1, 60);
    ImGui::SetColumnWidth(2, 60);
    ImGui::SetColumnWidth(3, 200);
    ImGui::Text("Name");    ImGui::NextColumn();
    ImGui::Text("Visible"); ImGui::NextColumn();
    ImGui::Text("Enable");  ImGui::NextColumn();
    ImGui::Text("Force");   ImGui::NextColumn();
    ImGui::Separator();

    for (HairBoneGroup& g : hairGroups)
    {
        ImGui::PushID(&g);

        ImGui::Text(g.name.c_str());              ImGui::NextColumn();
        ImGui::Checkbox("##visible", &g.visible);  ImGui::NextColumn();
        ImGui::Checkbox("##enabled", &g.enabled);  ImGui::NextColumn();
        ImGui::DragFloat3("##force", &g.force.x, 0.01f, 0.0f, 5.0f); ImGui::NextColumn();
        ImGui::PopID();
    }
    ImGui::Columns(1);
    ImGui::Separator();

    for (HairBoneGroup& g : hairGroups)
    {
        if (!g.visible) continue;

        ImGui::PushID(&g);
        if (ImGui::TreeNode(g.name.c_str()))
        {
            ImGui::Columns(2, "bone_columns");
            ImGui::SetColumnWidth(0, 150);
            ImGui::SetColumnWidth(1, 60);
            ImGui::Separator();
            ImGui::Text("Name");   ImGui::NextColumn();
            ImGui::Text("Radius"); ImGui::NextColumn();
            ImGui::Separator();
            for (PhysicsBone& bone : g.bones)
            {
                ImGui::PushID(&bone);
                ImGui::Text(bone.node->name.c_str()); ImGui::NextColumn();
                ImGui::DragFloat("", &bone.collisionRadius, 0.01f, 0, 1.0f); ImGui::NextColumn();
                ImGui::PopID();
            }
            ImGui::Columns(1);
            ImGui::TreePop();
        }
        ImGui::PopID();
    }

    
}

void PlayerPhysicsBoneComponent::RenderDebugPrimitive(const RenderContext& rc, ShapeRenderer* renderer)
{
    ID3D11DeviceContext* dc = Graphics::Instance().GetDeviceContext();
    PrimitiveRenderer* primitiveRenderer = Graphics::Instance().GetPrimitiveRenderer();

    // ï®óùÉ{Å[Éìï`âÊ
    {
        auto drawPhysicsBones = [&](const std::vector<PhysicsBone>& bones)
            {
                if (bones.size() < 2) return;
                for (size_t i = 0; i < bones.size() - 1; ++i)
                {
                    const PhysicsBone& bone = bones[i];
                    const PhysicsBone& child = bones[i + 1];

                    DirectX::XMMATRIX World = DirectX::XMLoadFloat4x4(&bone.worldTransform);

                    // é≤ï`âÊ
                    float length = child.localPosition.x;
                    World.r[0] = DirectX::XMVectorScale(DirectX::XMVector3Normalize(World.r[0]), length);
                    World.r[1] = DirectX::XMVectorScale(DirectX::XMVector3Normalize(World.r[1]), length);
                    World.r[2] = DirectX::XMVectorScale(DirectX::XMVector3Normalize(World.r[2]), length);
                    DirectX::XMFLOAT4X4 world;
                    DirectX::XMStoreFloat4x4(&world, World);
                    primitiveRenderer->DrawAxis(world, { 1, 1, 0, 1 });

                    // É{Å[Éìï`âÊ
                    World = DirectX::XMLoadFloat4x4(&bone.worldTransform);
                    DirectX::XMMATRIX Offset = DirectX::XMMatrixRotationY(DirectX::XMConvertToRadians(90));
                    World = DirectX::XMMatrixMultiply(Offset, World);
                    DirectX::XMStoreFloat4x4(&world, World);
                    renderer->DrawBone(world, length, { 1, 1, 0, 1 });

                    DirectX::XMMATRIX ChildWorld = DirectX::XMLoadFloat4x4(&child.worldTransform);
                    // ÉRÉäÉWÉáÉìï`âÊ
                    DirectX::XMFLOAT3 position;
                    DirectX::XMStoreFloat3(&position, ChildWorld.r[3]);
                    renderer->DrawSphere(position, child.collisionRadius, { 0, 1, 0, 1 });
                }
            };
        for (const HairBoneGroup& group : hairGroups)
        {
            if (group.visible)
                drawPhysicsBones(group.bones);
        }
    }

    // ÉRÉäÉWÉáÉìï`âÊ
    {
        auto drawCollisionBones = [&](const std::vector<CollisionBone>& bones)
            {
                for (const CollisionBone& bone : bones)
                {
                    DirectX::XMMATRIX World = DirectX::XMLoadFloat4x4(&bone.node->worldTransform);

                    // é≤ï`âÊ
                    World.r[0] = DirectX::XMVectorScale(DirectX::XMVector3Normalize(World.r[0]), bone.radius);
                    World.r[1] = DirectX::XMVectorScale(DirectX::XMVector3Normalize(World.r[1]), bone.radius);
                    World.r[2] = DirectX::XMVectorScale(DirectX::XMVector3Normalize(World.r[2]), bone.radius);
                    DirectX::XMFLOAT4X4 world;
                    DirectX::XMStoreFloat4x4(&world, World);
                    primitiveRenderer->DrawAxis(world, { 1, 1, 0, 1 });
                    // ãÖï`âÊ
                    DirectX::XMVECTOR Offset = DirectX::XMLoadFloat3(&bone.offset);
                    DirectX::XMVECTOR Position = DirectX::XMVector3Transform(Offset, World);
                    DirectX::XMFLOAT3 position;
                    DirectX::XMStoreFloat3(&position, Position);
                    renderer->DrawSphere(position, bone.radius, { 1, 0, 0, 1 });
                }
            };
        if (visibleCollisionBones)
        {
            drawCollisionBones(CollisionBones);
        }
    }

    primitiveRenderer->Render(dc, rc.view, rc.projection, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
}