#include "stage.h"
#include "System/Graphics.h"
#include "System/ResourceManager.h"
#include "Collision/Spherecast.h"
#include <imgui.h>
#include "System/ModelMessDivide.h"
#include "System/Input.h"
#include <algorithm>

void Stage::Initialize()
{
    ID3D11Device* device = Graphics::Instance().GetDevice();
    
    terrain = Transform{};
    door = Transform{};

    terrain.model = ResourceManager::Instance().LoadModel(device, "Data/Model/Stage/terrain.glb");
    door.model = ResourceManager::Instance().LoadModel(device, "Data/Model/Stage/door.glb");
    
    skyBox = std::make_shared<SkyBox>(device, "Data/Skybox2/skybox.dds");

    //updata transform
    {
        terrain.scale = { 0.1,0.1,0.1 };
        UpdateTransform(terrain);
        
        door.scale = { 0.1,0.1,0.1 };
        UpdateTransform(door);
    }

    {
        InitializeNavMesh();
        BuildNavMesh();
    }

    Spherecast::Instance().clear();
    CollisionID[Terrain] = Spherecast::Instance().inital(terrain.model.get(), terrain.transform,Layer_Stage,Layer_Player | Layer_Enemy);
    
    //pbr
    {
        m_pbr_data_override = PBR_data_override{};
        m_pbr_data_override.metalness = 0.0f;
        m_pbr_data_override.roughness = 1.0f;
        m_pbr_data_override.normalStrength = 2.0f;
        m_pbr_data_override.albedoStrength = 0.0f;
    }
    entranceScene = EntranceScene{};
    entranceScene.closedDoorY = door.position.y;
}

void Stage::Update(float elapsedTime)
{
    
    UpdateTransform(terrain);
    UpdateTransform(door);
    UpdateEntranceDoor(elapsedTime);
    if (entranceScene.Collision)
    {
        CollisionID[Door] = Spherecast::Instance().inital(door.model.get(), door.transform, Layer_Stage, Layer_Player | Layer_Enemy);
        entranceScene.Collision = false;
    }
}

void Stage::UpdateTransform(Transform& transform)
{
    DirectX::XMMATRIX S = DirectX::XMMatrixScaling(transform.scale.x, transform.scale.y, transform.scale.z);
    DirectX::XMMATRIX R = DirectX::XMMatrixRotationRollPitchYaw(transform.rotation.x, transform.rotation.y, transform.rotation.z);
    DirectX::XMMATRIX T = DirectX::XMMatrixTranslation(transform.position.x, transform.position.y, transform.position.z);
    DirectX::XMMATRIX W = S * R * T;
    DirectX::XMStoreFloat4x4(&transform.transform, W);
}

void Stage::BeginOpenDoor()
{
    entranceScene.doorTarget = 1.0f;
}

void Stage::BeginCloseDoor()
{
    entranceScene.doorTarget = 0.0f;
}

void Stage::CloseDoorImmediately()
{
    entranceScene.doorProgress = 0.0f;
    entranceScene.doorTarget = 0.0f;

    door.position.y = entranceScene.closedDoorY;
    entranceScene.Collision = true;
    UpdateTransform(door);
}

void Stage::UpdateEntranceDoor(float elapsedTime)
{

    const float speed = 1.0f / (std::max)(entranceScene.doorDuration, 0.01f);
    const float step = (std::max)(elapsedTime, 0.0f) * speed;

    if (entranceScene.doorProgress < entranceScene.doorTarget)
    {
        entranceScene.doorProgress = 
            (std::min)(entranceScene.doorProgress + step,entranceScene.doorTarget);
    }
    else if (entranceScene.doorProgress > entranceScene.doorTarget)
    {
        entranceScene.doorProgress = 
            (std::max)(entranceScene.doorProgress - step,entranceScene.doorTarget);
    }

    // SmoothStep
    float t = entranceScene.doorProgress;
    t = t * t * (3.0f - 2.0f * t);

    door.position.y = entranceScene.closedDoorY + entranceScene.doorOpenHeight * t;

    UpdateTransform(door);

}

bool Stage::ExtractStageWorldTriangles(const Model& model,const DirectX::XMFLOAT4X4& stageWorld,
    std::vector<float>& verticesXYZ,std::vector<int>& triangles)
{
    verticesXYZ.clear();
    triangles.clear();

   
    const DirectX::XMMATRIX stageW = DirectX::XMLoadFloat4x4(&stageWorld);

    for (const Model::Mesh& mesh : model.GetMeshes())
    {
        if (!mesh.node || mesh.vertices.empty() || mesh.indices.empty())
            continue;
        if (mesh.indices.size() % 3 != 0)
            return false;
        if (mesh.bones.size() > 0)
            continue; // Static arena only; no animated meshes.

        const DirectX::XMMATRIX nodeW = DirectX::XMLoadFloat4x4(&mesh.node->worldTransform);
        const DirectX::XMMATRIX world = nodeW * stageW;
        const int vertexOffset = static_cast<int>(verticesXYZ.size() / 3);

        for (const Model::Vertex& v : mesh.vertices)
        {
            const DirectX::XMVECTOR p = DirectX::XMVector3TransformCoord(DirectX::XMLoadFloat3(&v.position), world);
            DirectX::XMFLOAT3 pos;
            DirectX::XMStoreFloat3(&pos, p);
            verticesXYZ.push_back(pos.x);
            verticesXYZ.push_back(pos.y);
            verticesXYZ.push_back(pos.z);
        }
        for (unsigned int index : mesh.indices)
        {
            if (index >= mesh.vertices.size())
                return false;
            triangles.push_back(vertexOffset + static_cast<int>(index));
        }
    }
    return !verticesXYZ.empty() && !triangles.empty();
}

void Stage::InitializeNavMesh()
{
    m_navConfig = ArenaNavConfig{};

    m_navConfig.cellSize = 0.10f;
    m_navConfig.cellHeight = 0.10f;

    m_navConfig.agentRadius = 0.80f;
    m_navConfig.agentHeight = 3.0f;
    m_navConfig.agentMaxClimb = 0.30f;
    m_navConfig.agentMaxSlope = 40.0f;

    m_navConfig.arenaFloorY = 0.752f;
    m_navConfig.floorTolerance = 0.45f;

    m_navConfig.maxSimplificationError = 1.3f;
    m_navConfig.maxEdgeLength = 12.0f;

    m_navBuildMessage.clear();
    m_navDebugTriangles.clear();
}

void Stage::BuildNavMesh()
{
    
    if (!terrain.model)
    {
        m_navBuildMessage = "Terrain model is null";
        return;
    }

    // 最新の Stage Transform を使う
    UpdateTransform(terrain);

    std::vector<float> navVertices;
    std::vector<int> navTriangles;

    const bool geometryOK = ExtractStageWorldTriangles(*terrain.model,terrain.transform,
        navVertices,navTriangles);

    if (!geometryOK)
    {
        m_navBuildMessage = "Geometry extraction failed";
        return;
    }

    // ImGui から設定を調整できる
    const bool buildOK = m_navMesh.Build(navVertices,navTriangles,m_navConfig);

    if (!buildOK)
    {
        m_navBuildMessage = m_navMesh.LastError();
        return;
    }

    m_navMesh.GetDebugTriangles(m_navDebugTriangles);

    m_navBuildMessage = "Build Success";
   
}
void Stage::Render( RenderContext& rc, ModelRenderer* renderer)
{
    skyBox->RenderSkybox(rc);

    rc.fogData.fogColor = m_fogData.fogColor;
    rc.fogData.fogDensity = m_fogData.fogDensity;
    rc.fogData.fogHeight = m_fogData.fogHeight;
    rc.fogData.gama = m_fogData.gama;

    if (m_pbr_data_override.usePBR == 0)
    {
        renderer->Draw(ShaderId::PBR, terrain.model, m_pbr_data_override, terrain.transform);
        renderer->Draw(ShaderId::PBR, door.model, m_pbr_data_override, door.transform);
    }
    else
        renderer->Draw(ShaderId::Lambert, terrain.model, m_pbr_data_override, terrain.transform);
   
    
}

void Stage::RenderShadow(const RenderContext& rc, ModelRenderer* renderer)
{
    if (m_divide)
    {
        renderer->Draw(ShaderId::ShadowmapCaster, terrain.model, m_pbr_data_override, terrain.transform);
        renderer->Draw(ShaderId::ShadowmapCaster, door.model, m_pbr_data_override, door.transform);
    }
    
   
}
void Stage::DrawDebugGUI()
{
    std::string label = "-Stage ";
    ImGui::Checkbox(("Divide" + label).c_str(), &m_divide);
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
        ImGui::DragFloat((reinterpret_cast<const char*>(u8"bump") + label).c_str(), &m_pbr_data_override.bumpStrength, 0.1f, 0.0f, +1.0f);

        bool pom = (m_pbr_data_override.usePom == 1);

        if (ImGui::Checkbox("Use POM", &pom))
        {
            m_pbr_data_override.usePom = pom ? 1 : 0;
        }
        ImGui::DragFloat((reinterpret_cast<const char*>(u8"heightScale") + label).c_str(), &m_pbr_data_override.heightScale, 0.1f, 0.0f, +1.0f);
        if (ImGui::TreeNode("Macro Variation"))
        {
            ImGui::DragFloat((reinterpret_cast<const char*>(u8"macroScale") + label).c_str(), &m_pbr_data_override.macroScale, 0.0001f, -1.0f, +1.0f);
            ImGui::DragFloat((reinterpret_cast<const char*>(u8"macroStrength") + label).c_str(), &m_pbr_data_override.macroStrength, 0.0001f, -1.0f, +1.0f);
            ImGui::ColorEdit4((reinterpret_cast<const char*>(u8"macroColorDry") + label).c_str(), &m_pbr_data_override.macroColorDry.x);
            ImGui::ColorEdit4((reinterpret_cast<const char*>(u8"macroColorWet") + label).c_str(), &m_pbr_data_override.macroColorWet.x);
            ImGui::TreePop();
        }
        
        ImGui::TreePop();
    }
    if (ImGui::TreeNode(reinterpret_cast<const char*>(u8"Stageパラメータ")))
    {
        ImGui::DragFloat3("Terrain Position" , &terrain.position.x, 0.1f);
        ImGui::DragFloat3("Terrain Rotation" , &terrain.rotation.x, 0.1f);
        ImGui::DragFloat3("Terrain Scale" , &terrain.scale.x, 0.00001f);

        ImGui::Separator();
        ImGui::DragFloat3("Door Position" , &door.position.x, 0.1f);
        ImGui::DragFloat3("Door Rotation" , &door.rotation.x, 0.1f);
        ImGui::DragFloat3("Door Scale" , &door.scale.x, 0.00001f);
        ImGui::TreePop();

    }
    if (ImGui::TreeNode("Fog"))
    {
        ImGui::ColorEdit4(reinterpret_cast<const char*>(u8"fogColor"), &m_fogData.fogColor.x);
        ImGui::DragFloat((reinterpret_cast<const char*>(u8"fogDensity")), &m_fogData.fogDensity, 0.0001f, -1.0f, +1.0f);
        ImGui::DragFloat((reinterpret_cast<const char*>(u8"fogHeight")), &m_fogData.fogHeight, 0.0001f, -1.0f, +1.0f);
        ImGui::DragFloat((reinterpret_cast<const char*>(u8"gama")), &m_fogData.gama, 0.01f, -1.0f, +10.0f);

        ImGui::TreePop();
    }

    if (ImGui::TreeNode("SkyBox"))
    {
        skyBox->DrawDebugGUI();
        ImGui::TreePop();
    }
    
    if (ImGui::TreeNode("NavMesh"))
    {
        ImGui::Checkbox("Show NavMesh", &m_showNavMesh);
        ImGui::Text("Ready: %s",m_navMesh.IsReady() ? "Yes" : "No");
        ImGui::Text("Triangles: %d",static_cast<int>(m_navDebugTriangles.size() / 3));
        ImGui::Separator();


        // Rasterization
        if (ImGui::TreeNode("Rasterization"))
        {
            ImGui::DragFloat("Cell Size",&m_navConfig.cellSize,0.01f, 0.05f, 1.0f, "%.3f");
            ImGui::DragFloat("Cell Height",&m_navConfig.cellHeight,0.01f, 0.02f, 0.5f, "%.3f");
            ImGui::TreePop();
        }

        // Boss Size
        if (ImGui::TreeNode("Agent"))
        {
            ImGui::DragFloat("Radius",&m_navConfig.agentRadius,0.05f, 0.1f, 5.0f);
            ImGui::DragFloat("Height",&m_navConfig.agentHeight,0.1f, 0.5f, 10.0f);
            ImGui::DragFloat("Max Climb",&m_navConfig.agentMaxClimb,0.05f, 0.0f, 3.0f);
            ImGui::DragFloat("Max Slope",&m_navConfig.agentMaxSlope,1.0f, 0.0f, 85.0f);

            ImGui::TreePop();
        }

        // Arena Floor
        if (ImGui::TreeNode("Arena Floor"))
        {
            ImGui::DragFloat("Floor Y",&m_navConfig.arenaFloorY,0.01f, -10.0f, 10.0f, "%.3f");
            ImGui::DragFloat("Floor Tolerance",&m_navConfig.floorTolerance,0.01f, 0.01f, 5.0f,"%.3f");
            ImGui::Text("Allowed source triangle heights:");
            ImGui::Text("%.3f ~ %.3f",m_navConfig.arenaFloorY - m_navConfig.floorTolerance,
                m_navConfig.arenaFloorY + m_navConfig.floorTolerance);

            ImGui::TreePop();
        }

        if (ImGui::TreeNode("Polygon Detail"))
        {
            ImGui::DragFloat("Simplification Error",&m_navConfig.maxSimplificationError,0.05f, 0.1f, 3.0f);
            ImGui::DragFloat("Max Edge Length",&m_navConfig.maxEdgeLength,0.1f, 1.0f, 30.0f);

            ImGui::TreePop();
        }
        ImGui::Separator();

        // Build
        if (ImGui::Button("Rebuild NavMesh"))
        {
            BuildNavMesh();
        }

        ImGui::SameLine();

        if (ImGui::Button("Reset Settings"))
        {
            InitializeNavMesh();
            BuildNavMesh();
        }

        if (!m_navBuildMessage.empty())
        {
            ImGui::TextWrapped("Build: %s",m_navBuildMessage.c_str());
        }

        ImGui::TreePop();
    }

    // NavMesh の三角形を画面に投影
    if (m_showNavMesh && !m_navDebugTriangles.empty())
    {
        auto view = Camera::Instance().GetView();
        auto projection = Camera::Instance().GetProjection();

        DirectX::XMMATRIX VP = DirectX::XMLoadFloat4x4(&view) * DirectX::XMLoadFloat4x4(&projection);

        ImVec2 displaySize = ImGui::GetIO().DisplaySize;

        auto ProjectToScreen = [&](const DirectX::XMFLOAT3& position,ImVec2& screen) -> bool
            {
                DirectX::XMVECTOR world = DirectX::XMVectorSet(position.x,position.y,position.z,1.0f);

                DirectX::XMVECTOR clip = DirectX::XMVector4Transform(world, VP);

                float w = DirectX::XMVectorGetW(clip);

                if (w <= 0.0001f)
                    return false;

                float x = DirectX::XMVectorGetX(clip) / w;
                float y = DirectX::XMVectorGetY(clip) / w;
                float z = DirectX::XMVectorGetZ(clip) / w;

                // DirectX NDC depth: 0 ~ 1
                if (z < 0.0f || z > 1.0f)
                    return false;

                screen.x = (x * 0.5f + 0.5f) * displaySize.x;
                screen.y = (1.0f - (y * 0.5f + 0.5f)) * displaySize.y;
                return true;
            };

        ImDrawList* draw = ImGui::GetForegroundDrawList();

        const ImU32 color = IM_COL32(0, 255, 80, 220);

        draw->PushClipRect(ImVec2(0.0f, 0.0f),displaySize,true);

        for (size_t i = 0; i + 2 < m_navDebugTriangles.size(); i += 3)
        {
            ImVec2 a, b, c;

            if (!ProjectToScreen(m_navDebugTriangles[i], a))
                continue;

            if (!ProjectToScreen(m_navDebugTriangles[i + 1], b))
                continue;

            if (!ProjectToScreen(m_navDebugTriangles[i + 2], c))
                continue;

            draw->AddLine(a, b, color, 1.5f);
            draw->AddLine(b, c, color, 1.5f);
            draw->AddLine(c, a, color, 1.5f);
        }

        draw->PopClipRect();
    }
}

void Stage::RenderDebugPrimitive(const RenderContext& rc,ShapeRenderer* renderer)
{
    ShapeRenderer* shapeRenderer = Graphics::Instance().GetShapeRenderer();
    ID3D11DeviceContext* dc = Graphics::Instance().GetDeviceContext();

    shapeRenderer->Render(dc, rc.view, rc.projection);
}