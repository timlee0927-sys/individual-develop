#include "Model.h"
#include <vector>
#include <unordered_map>
#include "ModelMessDivide.h"

std::vector<Model::Mesh> ModelMessDivide::Split(
    ID3D11Device* device,
    const Model::Mesh& src,
    float chunkSize)
{
    // cell → triangle index list
    std::unordered_map<ChunkKey, std::vector<uint32_t>, ChunkKeyHash> cellMap;

    for (size_t i = 0; i + 2 < src.indices.size(); i += 3)
    {
        // triangle の重心で cell を決定
        const auto& v0 = src.vertices[src.indices[i + 0]].position;
        const auto& v1 = src.vertices[src.indices[i + 1]].position;
        const auto& v2 = src.vertices[src.indices[i + 2]].position;

        float cx = (v0.x + v1.x + v2.x) / 3.0f;
        float cz = (v0.z + v1.z + v2.z) / 3.0f;

        ChunkKey key;
        key.x = static_cast<int>(floorf(cx / chunkSize));
        key.z = static_cast<int>(floorf(cz / chunkSize));

        cellMap[key].push_back(static_cast<uint32_t>(i));
    }

    std::vector<Model::Mesh> chunks;

    for (auto& [key, triIndices] : cellMap)
    {
        Model::Mesh chunk;
        chunk.material = src.material;
        chunk.node = src.node;
        chunk.nodeIndex = src.nodeIndex;
        chunk.materialIndex = src.materialIndex;

        // vertex の重複排除用 map
        std::unordered_map<uint32_t, uint32_t> indexRemap;

        for (uint32_t triStart : triIndices)
        {
            for (int j = 0; j < 3; ++j)
            {
                uint32_t oldIdx = src.indices[triStart + j];
                auto it = indexRemap.find(oldIdx);
                if (it == indexRemap.end())
                {
                    uint32_t newIdx = static_cast<uint32_t>(chunk.vertices.size());
                    indexRemap[oldIdx] = newIdx;
                    chunk.vertices.push_back(src.vertices[oldIdx]);
                    chunk.indices.push_back(newIdx);
                }
                else
                {
                    chunk.indices.push_back(it->second);
                }
            }
        }
        float centerX = (chunk.aabbMin.x + chunk.aabbMax.x) * 0.5f;
        float centerY = (chunk.aabbMin.y + chunk.aabbMax.y) * 0.5f;
        float centerZ = (chunk.aabbMin.z + chunk.aabbMax.z) * 0.5f;

        // オフセットを記録
        chunk.localOffset = { centerX, centerY, centerZ };
        // 頂点を移動し、chunk の中心を原点にする
        for (auto& v : chunk.vertices)
        {
            v.position.x -= centerX;
            v.position.y -= centerY;
            v.position.z -= centerZ;
        }

        // AABB を更新（chunk の中心を基準にする）
        chunk.aabbMin.x -= centerX;
        chunk.aabbMin.y -= centerY;
        chunk.aabbMin.z -= centerZ;
        chunk.aabbMax.x -= centerX;
        chunk.aabbMax.y -= centerY;
        chunk.aabbMax.z -= centerZ;
        // AABB を計算
        chunk.aabbMin = { FLT_MAX,  FLT_MAX,  FLT_MAX };
        chunk.aabbMax = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
        for (auto& v : chunk.vertices)
        {
            chunk.aabbMin.x = min(chunk.aabbMin.x, v.position.x);
            chunk.aabbMin.y = min(chunk.aabbMin.y, v.position.y);
            chunk.aabbMin.z = min(chunk.aabbMin.z, v.position.z);
            chunk.aabbMax.x = max(chunk.aabbMax.x, v.position.x);
            chunk.aabbMax.y = max(chunk.aabbMax.y, v.position.y);
            chunk.aabbMax.z = max(chunk.aabbMax.z, v.position.z);
        }

        // GPU buffer 作成
        {
            D3D11_BUFFER_DESC bd = {};
            D3D11_SUBRESOURCE_DATA sd = {};
            bd.ByteWidth = static_cast<UINT>(sizeof(Model::Vertex) * chunk.vertices.size());
            bd.Usage = D3D11_USAGE_IMMUTABLE;
            bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
            sd.pSysMem = chunk.vertices.data();
            device->CreateBuffer(&bd, &sd, chunk.vertexBuffer.GetAddressOf());
        }
        {
            D3D11_BUFFER_DESC bd = {};
            D3D11_SUBRESOURCE_DATA sd = {};
            bd.ByteWidth = static_cast<UINT>(sizeof(uint32_t) * chunk.indices.size());
            bd.Usage = D3D11_USAGE_IMMUTABLE;
            bd.BindFlags = D3D11_BIND_INDEX_BUFFER;
            sd.pSysMem = chunk.indices.data();
            device->CreateBuffer(&bd, &sd, chunk.indexBuffer.GetAddressOf());
        }

        chunks.push_back(std::move(chunk));
    }

    return chunks;
}