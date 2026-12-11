#pragma once
#include "System/Model.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

struct Phase2ParticleEmitter
{
    DirectX::XMFLOAT3 position{};
    DirectX::XMFLOAT3 normal{ 0, 1, 0 };
};

//計算本幀粒子數量
class Phase2EmissionClock
{
public:
    void Reset() { carry = {}; }

    //控制粒子生成速度
    std::array<int, 3> Tick(float dt, bool enabled, const std::array<float, 3>& rates)
    {
        std::array<int, 3> counts{};
        if (!enabled) { Reset(); return counts; }
        const double step = (std::min)(static_cast<double>(dt), 0.1);
        for (size_t i = 0; i < carry.size(); ++i)
        {
            carry[i] += step * rates[i];
            counts[i] = static_cast<int>(std::floor(carry[i] + 0.000001));
            carry[i] = (std::max)(0.0, carry[i] - counts[i]);
        }
        return counts;
    }
private:
    std::array<double, 3> carry{};
};

// 從 Boss 模型表面取得粒子生成位置
class Phase2SurfaceEmitter
{
public:
    void Initialize(const std::vector<Model::Mesh>& meshes, size_t count = 48)
    {
        anchors.clear();

        struct Triangle
        {
            size_t mesh;
            std::array<uint32_t, 3> indices;
            double endArea;
        };

        std::vector<Triangle> triangles;
        double totalArea = 0;

        for (size_t m = 0; m < meshes.size(); ++m)
        {
            const auto& mesh = meshes[m];
            if (!mesh.material || mesh.material->alphaMode != Model::AlphaMode::Opaque ||
                mesh.material->baseIndex < 0)
                continue;

            for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3)
            {
                uint32_t a = mesh.indices[i];
                uint32_t b = mesh.indices[i + 1];
                uint32_t c = mesh.indices[i + 2];

                if (a >= mesh.vertices.size() ||
                    b >= mesh.vertices.size() ||
                    c >= mesh.vertices.size())
                    continue;

                const DirectX::XMVECTOR p0 = DirectX::XMLoadFloat3(&mesh.vertices[a].position);
                const DirectX::XMVECTOR p1 = DirectX::XMLoadFloat3(&mesh.vertices[b].position);
                const DirectX::XMVECTOR p2 = DirectX::XMLoadFloat3(&mesh.vertices[c].position);
                DirectX::XMVECTOR length1 = DirectX::XMVectorSubtract(p1, p0);
                DirectX::XMVECTOR length2 = DirectX::XMVectorSubtract(p2, p0);
                // 三角形面積
                const float area = 0.5f * DirectX::XMVectorGetX(DirectX::XMVector3Length(DirectX::XMVector3Cross(length1, length2)));
                totalArea += area;
                triangles.push_back({ m, { a, b, c }, totalArea });
            }
        }

        if (triangles.empty()) return;

        // 固定亂數，保持每次生成點分布一致
        uint32_t seed = 0x71ee20u;

        const auto random = [&seed]()
            {
                seed = seed * 1664525u + 1013904223u;
                return static_cast<float>(seed >> 8) / 16777216.0f;
            };

        // 隨機選擇模型表面位置
        count = (std::min)(count, size_t{ 128 });
        for (size_t i = 0; i < count; ++i)
        {
            // 面積越大，越容易被選中
            const double target = totalArea * random();
            const auto tri = std::lower_bound(triangles.begin(), triangles.end(), target,
                [](const Triangle& t, double value) { return t.endArea < value; });

            const float root = std::sqrt(random());
            const float v = random();
            anchors.push_back({ tri->mesh, tri->indices, { 1 - root, root * (1 - v), root * v } });
        }
    }

    void Collect(const std::vector<Model::Mesh>& meshes,
        std::vector<Phase2ParticleEmitter>& out, float surfaceOffset) const
    {
        out.clear();
        out.reserve(anchors.size());

        float offset = std::clamp(surfaceOffset, 0.0f, 1.0f);

        for (const auto& anchor : anchors)
        {
            if (anchor.meshIndex >= meshes.size())
                continue;

            const auto& mesh = meshes[anchor.meshIndex];

            DirectX::XMVECTOR position = DirectX::XMVectorZero();
            DirectX::XMVECTOR normal = DirectX::XMVectorZero();
            bool valid = true;

            // 使用三個頂點計算表面位置
            for (size_t i = 0; i < 3; ++i)
            {
                uint32_t index = anchor.vertexIndices[i];

                if (index >= mesh.vertices.size())
                {
                    valid = false;
                    break;
                }

                const auto& vertex = mesh.vertices[index];

                DirectX::XMVECTOR vertexPos;
                DirectX::XMVECTOR vertexNormal;

                SkinVertex(mesh, vertex, vertexPos, vertexNormal);

                float weight = anchor.weights[i];

                position = DirectX::XMVectorAdd(position, DirectX::XMVectorScale(vertexPos, weight));
                normal = DirectX::XMVectorAdd(normal, DirectX::XMVectorScale(vertexNormal, weight));
            }

            if (!valid)
                continue;

            // 修正無效法線
            if (DirectX::XMVectorGetX(DirectX::XMVector3LengthSq(normal)) < 1e-8f)
            {
                normal = DirectX::XMVectorSet(0, 1, 0, 0);
            }

            normal = DirectX::XMVector3Normalize(normal);

            // 沿表面法線向外偏移
            Phase2ParticleEmitter emitter;

            DirectX::XMStoreFloat3(&emitter.position,
                DirectX::XMVectorAdd(position, DirectX::XMVectorScale(normal, offset)));

            DirectX::XMStoreFloat3(&emitter.normal, normal);
            out.push_back(emitter);
        }
    }
private:
    struct Anchor
    {
        size_t meshIndex;
        std::array<uint32_t, 3> vertexIndices;
        std::array<float, 3> weights;
    };
    std::vector<Anchor> anchors;

    static void SkinVertex(const Model::Mesh& mesh, const Model::Vertex& vertex,
        DirectX::XMVECTOR& position, DirectX::XMVECTOR& normal)
    {
        DirectX::XMVECTOR localPos = DirectX::XMLoadFloat3(&vertex.position);
        DirectX::XMVECTOR localNormal = DirectX::XMLoadFloat3(&vertex.normal);

        const float weights[4] =
        {
            vertex.boneWeight.x,
            vertex.boneWeight.y,
            vertex.boneWeight.z,
            vertex.boneWeight.w
        };

        const uint32_t indices[4] =
        {
            vertex.boneIndex.x,
            vertex.boneIndex.y,
            vertex.boneIndex.z,
            vertex.boneIndex.w
        };

        position = DirectX::XMVectorZero();
        normal = DirectX::XMVectorZero();

        float totalWeight = 0.0f;

        // 最多四條骨骼影響一個頂點
        for (size_t i = 0; i < 4; ++i)
        {
            float weight = weights[i];
            uint32_t boneIndex = indices[i];

            if (weight <= 0.0f || boneIndex >= mesh.bones.size())
                continue;

            const auto& bone = mesh.bones[boneIndex];

            if (!bone.node)
                continue;

            DirectX::XMMATRIX transform =
                XMLoadFloat4x4(&bone.offsetTransform) *
                XMLoadFloat4x4(&bone.node->worldTransform);

            position = DirectX::XMVectorAdd(position, DirectX::XMVectorScale(XMVector3TransformCoord(localPos, transform), weight));
            normal = DirectX::XMVectorAdd(normal, DirectX::XMVectorScale(DirectX::XMVector3TransformNormal(localNormal, transform), weight));

            totalWeight += weight;
        }

        // 有骨骼權重
        if (totalWeight > 0.000001f)
        {
            position = DirectX::XMVectorScale(position, 1 / totalWeight);
            normal = DirectX::XMVectorScale(normal, 1 / totalWeight);
        }
        // 無有效骨骼時使用 Mesh Transform
        else
        {
            DirectX::XMMATRIX transform = mesh.node
                ? DirectX::XMLoadFloat4x4(&mesh.node->worldTransform)
                : DirectX::XMMatrixIdentity();

            position = DirectX::XMVector3TransformCoord(localPos, transform);
            normal = DirectX::XMVector3TransformNormal(localNormal, transform);
        }
    }
};
