#pragma once
#include "Model.h"
#include <vector>




class ModelMessDivide
{
public:

    // chunkSize = 每個 chunk 的世界空間大小
    static std::vector<Model::Mesh> Split(
        ID3D11Device* device,
        const Model::Mesh& srcMesh,
        float chunkSize = 50.0f);

private:
    // Grid cell ごとに triangle を振り分け
    struct ChunkKey {
        int x, z;
        bool operator==(const ChunkKey& o) const { return x == o.x && z == o.z; }
    };
    struct ChunkKeyHash {
        size_t operator()(const ChunkKey& k) const {
            return std::hash<int>()(k.x) ^ (std::hash<int>()(k.z) << 16);
        }
    };
    
};