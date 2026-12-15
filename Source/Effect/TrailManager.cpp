#include "TrailManager.h"
#include "TrailRenderer.h"
#include "System/Browse.h"
#include "System/Graphics.h"
#include <imgui.h>
#include <map>
#include <algorithm>

void TrailManager::Initialize()
{
    m_trails.clear();
    m_attackTrails.clear();
}

void TrailManager::Finalize()
{
    m_trails.clear();
    m_attackTrails.clear();
}

void TrailManager::Update(float elapsedTime)
{
    for (TrailInstance& trail : m_trails)
    {
        const bool emitting = trail.active || trail.alwaysOn;
        if (!emitting)
        {
            if (!trail.initialized || trail.freeze) continue;
            // Keep the last world-space arc and let Render erase old -> new.
            trail.fadeElapsed += elapsedTime;
            if (trail.fadeElapsed >= trail.fadeOutDuration) trail.initialized = false;
            continue;
        }
        trail.fadeElapsed = 0.0f;

        const auto& nodes = trail.model->GetNodes();
        const Model::Node& weaponNode = nodes[trail.boneIndex];
        const DirectX::XMMATRIX world = DirectX::XMLoadFloat4x4(&weaponNode.worldTransform);
        DirectX::XMFLOAT3 root, tip;
        DirectX::XMStoreFloat3(&root, DirectX::XMVector3TransformCoord(
            DirectX::XMLoadFloat3(&trail.rootOffset), world));
        if (trail.tipMeshIndex >= 0)
        {
            const Model::Mesh& mesh = trail.model->GetMeshes()[trail.tipMeshIndex];
            const Model::Vertex& vertex = mesh.vertices[trail.tipVertexIndex];
            const float weights[] = { vertex.boneWeight.x, vertex.boneWeight.y,
                vertex.boneWeight.z, vertex.boneWeight.w };
            const unsigned int joints[] = { vertex.boneIndex.x, vertex.boneIndex.y,
                vertex.boneIndex.z, vertex.boneIndex.w };
            const DirectX::XMVECTOR position = DirectX::XMVectorSet(
                vertex.position.x, vertex.position.y, vertex.position.z, 1.0f);
            DirectX::XMVECTOR skinned = DirectX::XMVectorZero();

            // Match SkinningPosition: this endpoint follows the actual mesh vertex.
            for (int i = 0; i < 4; ++i)
            {
                if (weights[i] == 0.0f) continue;
                const Model::Bone& bone = mesh.bones[joints[i]];
                const DirectX::XMMATRIX skin =
                    DirectX::XMLoadFloat4x4(&bone.offsetTransform) *
                    DirectX::XMLoadFloat4x4(&nodes[bone.nodeIndex].worldTransform);
                skinned = DirectX::XMVectorAdd(skinned, DirectX::XMVectorScale(
                    DirectX::XMVector4Transform(position, skin), weights[i]));
            }
            DirectX::XMStoreFloat3(&tip, skinned);
        }
        else
        {
            DirectX::XMStoreFloat3(&tip, DirectX::XMVector3TransformCoord(
                DirectX::XMLoadFloat3(&trail.tipOffset), world));
        }

        if (!trail.initialized)
        {
            std::fill(trail.rootPositions.begin(), trail.rootPositions.end(), root);
            std::fill(trail.tipPositions.begin(), trail.tipPositions.end(), tip);
            trail.initialized = true;
        }

        // Preserve the existing Freeze behavior while drawing the swing.
        if (trail.freeze)
        {
            const float dx = root.x - trail.rootPositions[0].x;
            const float dy = root.y - trail.rootPositions[0].y;
            const float dz = root.z - trail.rootPositions[0].z;
            const float tx = tip.x - trail.tipPositions[0].x;
            const float ty = tip.y - trail.tipPositions[0].y;
            const float tz = tip.z - trail.tipPositions[0].z;
            if (dx * dx + dy * dy + dz * dz <= 0.0001f &&
                tx * tx + ty * ty + tz * tz <= 0.0001f) continue;
        }

        for (int i = trail.maxPolygon - 1; i > 0; --i)
        {
            trail.rootPositions[i] = trail.rootPositions[i - 1];
            trail.tipPositions[i] = trail.tipPositions[i - 1];
        }
        trail.rootPositions[0] = root;
        trail.tipPositions[0] = tip;
    }
}

void TrailManager::Render(const RenderContext& rc)
{
    TrailRenderer* renderer = Graphics::Instance().GetTrailRenderer();
    if (!renderer) return;

    constexpr float uvInset = 0.002f;
    int subdivisions = Subdivisions; 

    auto CatmullPoint = [](const std::vector<DirectX::XMFLOAT3>& points,int segment, float t)
        {
            const int last = static_cast<int>(points.size()) - 1;
            const int i0 = (std::max)(segment - 1, 0);
            const int i1 = segment;
            const int i2 = segment + 1;
            const int i3 = (std::min)(segment + 2, last);

            DirectX::XMFLOAT3 result;
            DirectX::XMStoreFloat3(&result, DirectX::XMVectorCatmullRom(
                DirectX::XMLoadFloat3(&points[i0]),
                DirectX::XMLoadFloat3(&points[i1]),
                DirectX::XMLoadFloat3(&points[i2]),
                DirectX::XMLoadFloat3(&points[i3]),
                t));

            return result;
        };

    for (const TrailInstance& trail : m_trails)
    {

        if (!trail.renderDebug)
            continue;

        if (!trail.initialized)
            continue;

        if (trail.maxPolygon < 2)
            continue;
        const int segmentCount = trail.maxPolygon - 1;
        const int renderPointCount = segmentCount * subdivisions + 1;
        const float eraseProgress = trail.fadeElapsed / trail.fadeOutDuration;

        for (int sample = 0; sample < renderPointCount; ++sample)
        {
            const float path = static_cast<float>(sample) / subdivisions;
            const int segment = (std::min)(static_cast<int>(path), segmentCount - 1);

            const float t = (sample == renderPointCount - 1)
                ? 1.0f : path - static_cast<float>(segment);

            const float u = static_cast<float>(sample) /
                static_cast<float>(renderPointCount - 1);

            // i=0 is newest; oldest point fades first.
            const float alongSwing = 1.0f - u;
            float fade = std::clamp((alongSwing - eraseProgress) / trail.fadeEdge,0.0f, 1.0f);
            fade = fade * fade * (3.0f - 2.0f * fade);

            auto rootColor = trail.color[0];
            auto tipColor = trail.color[1];
            rootColor.w *= fade;
            tipColor.w *= fade;

            const DirectX::XMFLOAT3 root = CatmullPoint(trail.rootPositions, segment, t);
            const DirectX::XMFLOAT3 tip = CatmullPoint(trail.tipPositions, segment, t);

            const DirectX::XMFLOAT3 scaledTip = {
                root.x + (tip.x - root.x) * trail.lengthScale,
                root.y + (tip.y - root.y) * trail.lengthScale,
                root.z + (tip.z - root.z) * trail.lengthScale
            };

            const DirectX::XMFLOAT2 rootUV = { u, 1.0f - uvInset };
            const DirectX::XMFLOAT2 tipUV = { u, uvInset };

            renderer->AddVertex(root, rootColor, rootUV);
            renderer->AddVertex(scaledTip, tipColor, tipUV);

        }
        renderer->Render(rc, rc.view, rc.projection, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP, trail.textureSRV.Get());
    }
}

bool TrailManager::IsValidTrail(int id) const
{
    return id >= 0 && id < static_cast<int>(m_trails.size());
}

int TrailManager::CreateTrail(const TrailDesc& desc)
{
    if (!desc.model) return -1;
    if (desc.boneIndex < 0) return -1;
    if (desc.maxPolygon < 2) return -1;

    TrailInstance trail;

    trail.name = desc.name;
    trail.groupName = desc.groupName;
    trail.model = desc.model;
    trail.boneIndex = desc.boneIndex;
    trail.textureFileName = desc.textureFileName;
    strncpy_s(trail.texturePath, sizeof(trail.texturePath), trail.textureFileName.c_str(), _TRUNCATE);
    trail.rootOffset = desc.rootOffset;
    trail.tipOffset = desc.tipOffset;
    if (desc.autoTip)
    {
        float farthestDistanceSq = 0.0f;
        const auto& meshes = desc.model->GetMeshes();
        for (int meshIndex = 0; meshIndex < static_cast<int>(meshes.size()); ++meshIndex)
        {
            const Model::Mesh& mesh = meshes[meshIndex];
            if (mesh.bones.empty()) continue;

            for (int vertexIndex = 0; vertexIndex < static_cast<int>(mesh.vertices.size()); ++vertexIndex)
            {
                const Model::Vertex& vertex = mesh.vertices[vertexIndex];
                const float weights[] = { vertex.boneWeight.x, vertex.boneWeight.y,
                    vertex.boneWeight.z, vertex.boneWeight.w };
                const unsigned int joints[] = { vertex.boneIndex.x, vertex.boneIndex.y,
                    vertex.boneIndex.z, vertex.boneIndex.w };
                int dominant = 0;
                for (int i = 1; i < 4; ++i)
                    if (weights[i] > weights[dominant]) dominant = i;

                const Model::Bone& bone = mesh.bones[joints[dominant]];
                if (bone.nodeIndex != desc.boneIndex) continue;

                DirectX::XMFLOAT3 localPosition;
                DirectX::XMStoreFloat3(&localPosition, DirectX::XMVector3TransformCoord(
                    DirectX::XMLoadFloat3(&vertex.position),
                    DirectX::XMLoadFloat4x4(&bone.offsetTransform)));
                const float dx = localPosition.x - desc.rootOffset.x;
                const float dy = localPosition.y - desc.rootOffset.y;
                const float dz = localPosition.z - desc.rootOffset.z;
                const float distanceSq = dx * dx + dy * dy + dz * dz;
                if (distanceSq > farthestDistanceSq)
                {
                    farthestDistanceSq = distanceSq;
                    trail.tipMeshIndex = meshIndex;
                    trail.tipVertexIndex = vertexIndex;
                }
            }
        }
        if (trail.tipMeshIndex < 0) return -1;
    }
    trail.lengthScale = desc.lengthScale;
    trail.color[0] = desc.color[0];
    trail.color[1] = desc.color[1];
    trail.maxPolygon = desc.maxPolygon;
    trail.fadeOutDuration = desc.fadeOutDuration;
    trail.fadeEdge = desc.fadeEdge;

    trail.active = false;
    trail.freeze = false;
    trail.initialized = false;
    trail.alwaysOn = false;

    trail.rootPositions.resize(trail.maxPolygon);
    trail.tipPositions.resize(trail.maxPolygon);
    TrailRenderer* trailRenderer = Graphics::Instance().GetTrailRenderer();
    trailRenderer->AddTexture(Graphics::Instance().GetDevice(), trail.textureFileName.c_str(), trail.textureSRV.ReleaseAndGetAddressOf());

    m_trails.push_back(std::move(trail));

    return static_cast<int>(m_trails.size() - 1);
}

void TrailManager::ResetTrail(int id)
{
    if (!IsValidTrail(id)) return;
    m_trails[id].initialized = false;
    m_trails[id].fadeElapsed = 0.0f;
}

void TrailManager::AddTrail(Model* model, const char* groupName, const char* name, const char* boneName, std::string textureFileName, const DirectX::XMFLOAT3& rootOffset,
    const DirectX::XMFLOAT3& tipOffset, const DirectX::XMFLOAT4& color0, const DirectX::XMFLOAT4& color1,std::initializer_list<int> attacks,bool autoTip,float lengthScale,int maxPolygon)
{
    if (!model) return;

    const int boneIndex = model->GetNodeIndex(boneName);
    if (boneIndex < 0) return;

    TrailDesc desc{};

    desc.name = name;
    desc.groupName = groupName;
    desc.model = model;
    desc.boneIndex = boneIndex;
    desc.textureFileName = textureFileName;
    desc.rootOffset = rootOffset;
    desc.tipOffset = tipOffset;
    desc.autoTip = autoTip;
    desc.lengthScale = lengthScale;
    desc.color[0] = color0;
    desc.color[1] = color1;
    desc.maxPolygon = maxPolygon;

    const int trailID = CreateTrail(desc);
    if (trailID < 0) return;

    for (int attackID : attacks)
        m_attackTrails[attackID].push_back(trailID);
}

void TrailManager::StartTrail(int id)
{
    const auto it = m_attackTrails.find(id);

    if (it == m_attackTrails.end())
        return;

    for (int id : it->second)
    {
        if (!IsValidTrail(id)) return;

        TrailInstance& trail = m_trails[id];
        trail.active = true;
        trail.initialized = false;
        trail.fadeElapsed = 0.0f;
    }
}

void TrailManager::StopTrail(int id)
{
    const auto it = m_attackTrails.find(id);
    if (it == m_attackTrails.end())
        return;

    for (int id : it->second)
    {
        if (!IsValidTrail(id)) return;

        TrailInstance& trail = m_trails[id];
        trail.active = false;  // trail history を保持
    }
}

void TrailManager::StopTrailByGroup(const std::string& groupName)
{
    for (TrailInstance& trail : m_trails)
    {
        if (trail.groupName == groupName)
        {
            trail.active = false;
        }
    }
}

void TrailManager::StopAllTrails()
{
    for (int id = 0; id < static_cast<int>(m_trails.size()); ++id)
    {
        if (!IsValidTrail(id)) return;

        TrailInstance& trail = m_trails[id];
        trail.active = false;  // trail history を保持
    }
}


void TrailManager::DrawDebugGUI()
{
    if (!ImGui::TreeNode("Trail"))
        return;

    ImGui::DragInt("Subdivisions", &Subdivisions, 1, 1, 64);

    // Group Name ごとに Trail を整理
    std::map<std::string, std::vector<int>> groups;

    for (int i = 0; i < static_cast<int>(m_trails.size()); ++i)
    {
        const std::string& groupName = m_trails[i].groupName;
        groups[groupName.empty() ? m_trails[i].name : groupName].push_back(i);
    }

    for (auto& [groupName, ids] : groups)
    {
        ImGui::PushID(groupName.c_str());

        if (ImGui::TreeNode(groupName.c_str()))
        {
            bool allrender = std::all_of(ids.begin(), ids.end(), [&](int id)
                { return m_trails[id].renderDebug; });

            bool allActive = std::all_of(ids.begin(), ids.end(),[&](int id) 
                { return m_trails[id].active; });

            bool allFreeze = std::all_of(ids.begin(), ids.end(),[&](int id) 
                { return m_trails[id].freeze; });

            bool allAlwaysOn = std::all_of(ids.begin(), ids.end(),[&](int id) 
                { return m_trails[id].alwaysOn; });

            // Group Open
            if (ImGui::Checkbox("Render All", &allrender))
            {
                for (int id : ids)
                    m_trails[id].renderDebug = allrender;
            }

            if (ImGui::Checkbox("Open All", &allActive))
            {
                for (int id : ids)
                {
                    if (allActive) StartTrail(id);
                    else StopTrail(id);
                }
            }

            ImGui::SameLine();

            if (ImGui::Checkbox("Freeze All", &allFreeze))
            {
                for (int id : ids)
                {
                    TrailInstance& trail = m_trails[id];
                    trail.freeze = allFreeze;

                    if (!allFreeze)
                        trail.initialized = false;
                }
            }

            // Group Always On
            if (ImGui::Checkbox("Always On All", &allAlwaysOn))
            {
                for (int id : ids)
                    m_trails[id].alwaysOn = allAlwaysOn;
            }

            ImGui::Separator();

            int groupMaxPolygon = m_trails[ids[0]].maxPolygon;
            if (ImGui::DragInt("Group Trail size", &groupMaxPolygon, 1, 2, 64))
            {
                groupMaxPolygon = std::clamp(groupMaxPolygon, 2, 64);
                for (int id : ids)
                {
                    TrailInstance& trail = m_trails[id];
                    trail.maxPolygon = groupMaxPolygon;
                    trail.rootPositions.resize(trail.maxPolygon);
                    trail.tipPositions.resize(trail.maxPolygon);
                    trail.initialized = false;
                }
            }

            float groupFadeOutDuration = m_trails[ids[0]].fadeOutDuration;
            float groupFadeEdge = m_trails[ids[0]].fadeEdge;
            if (ImGui::DragFloat("Group Fade out seconds", &groupFadeOutDuration, 0.01f, 0.01f, 2.0f))
            {
                for (int id : ids)
                    m_trails[id].fadeOutDuration = groupFadeOutDuration;
            }
            if (ImGui::DragFloat("Group Fade edge", &groupFadeEdge, 0.01f, 0.01f, 1.0f))
            {
                for (int id : ids)
                    m_trails[id].fadeEdge = groupFadeEdge;
            }

            DirectX::XMFLOAT3 groupRootOffset = m_trails[ids[0]].rootOffset;
            if (ImGui::DragFloat3("Group rootOffset", &groupRootOffset.x, 0.1f, -10.0f, 10.0f))
            {
                for (int id : ids)
                {
                    m_trails[id].rootOffset = groupRootOffset;
                }
            }

            float groupLengthScale = m_trails[ids[0]].lengthScale;
            if (ImGui::DragFloat("Group Length scale", &groupLengthScale, 0.05f, 0.0f, 10.0f))
            {
                for (int id : ids)
                    m_trails[id].lengthScale = groupLengthScale;
            }

            DirectX::XMFLOAT4 groupRootColor = m_trails[ids[0]].color[0];
            DirectX::XMFLOAT4 groupTipColor = m_trails[ids[0]].color[1];
            if (ImGui::ColorEdit4("Group Root Color", &groupRootColor.x, ImGuiColorEditFlags_Float))
            {
                for (int id : ids)
                    m_trails[id].color[0] = groupRootColor;
            }

            if (ImGui::ColorEdit4("Group Tip Color", &groupTipColor.x, ImGuiColorEditFlags_Float))
            {
                for (int id : ids)
                    m_trails[id].color[1] = groupTipColor;
            }

            ImGui::Separator();

            // 個別の Trail
            for (int id : ids)
            {
                TrailInstance& trail = m_trails[id];

                ImGui::PushID(id);

                if (ImGui::TreeNode(trail.name.c_str()))
                {
                    ImGui::Checkbox("Render trail", &trail.renderDebug);

                    ImGui::Checkbox("Open", &trail.active);

                    if (ImGui::Checkbox("Freeze", &trail.freeze))
                    {
                        if (!trail.freeze)
                            trail.initialized = false;
                    }

                    ImGui::Checkbox("TrailAlwaysOn", &trail.alwaysOn);
                    ImGui::Separator();
                    // Texture
                    ImGui::InputText("Texture Path",trail.texturePath,sizeof(trail.texturePath));

                    if (ImGui::Button("Load Texture"))
                    {
                        if (OpenFileFromWindow(trail.texturePath,sizeof(trail.texturePath)))
                        {
                            trail.textureFileName = trail.texturePath;

                            Graphics::Instance().GetTrailRenderer()->AddTexture(
                                Graphics::Instance().GetDevice(),
                                trail.texturePath,
                                trail.textureSRV.ReleaseAndGetAddressOf());
                        }
                    }
                    // Trail Size
                    if (ImGui::DragInt("Trail size",&trail.maxPolygon,1, 2, 64))
                    {
                        trail.maxPolygon = std::clamp(trail.maxPolygon, 2, 64);
                        trail.rootPositions.resize(trail.maxPolygon);
                        trail.tipPositions.resize(trail.maxPolygon);
                        trail.initialized = false;
                    }
                    ImGui::DragFloat("Fade out seconds", &trail.fadeOutDuration, 0.01f, 0.01f, 2.0f);
                    ImGui::DragFloat("Fade edge", &trail.fadeEdge, 0.01f, 0.01f, 1.0f);
                    // Offset
                    ImGui::DragFloat3("rootOffset",&trail.rootOffset.x,0.1f, -10.0f, 10.0f);
                    ImGui::DragFloat3("tipOffset",&trail.tipOffset.x,0.1f, -10.0f, 10.0f);
                    ImGui::DragFloat("length",&trail.lengthScale,0.1f, 0.0f, 10.0f);
                    ImGui::ColorEdit4("rootcolor", &trail.color[0].x, ImGuiColorEditFlags_Float);
                    ImGui::ColorEdit4("tipcolor", &trail.color[1].x, ImGuiColorEditFlags_Float);

                    ImGui::TreePop();
                }
                ImGui::PopID();
            }
            ImGui::TreePop();
        }
        ImGui::PopID();
    }
    ImGui::TreePop();
}