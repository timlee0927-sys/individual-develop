#pragma once

#include <DirectXMath.h>
#include <vector>
#include <string>

class dtNavMesh;
class dtNavMeshQuery;

struct ArenaNavConfig
{
    float cellSize = 0.10f; // 値が小さいほど精度が上がり、障害物の輪郭に近づく
    float cellHeight = 0.10f; // 値が小さいほど、地面の高低差、段差、低い障害物を細かく判定する。

    float agentRadius = 0.7f;  // 衝突半径
    float agentHeight = 3.0f;  // 衝突高さ
    float agentMaxClimb = 0.3f; // 歩行時に越えられる最大段差
    float agentMaxSlope = 40.0f; // 地面の最大傾斜

    float arenaFloorY = 0.0f;
    float floorTolerance = 0.45f; // 床面と arenaFloorY の高低差として許容する値

    float maxSimplificationError = 1.3f; // 値が小さいほど元の地形に近づく
    float maxEdgeLength = 12.0f; // 値が小さいほど、より多くの境界頂点を保持する
};

class ArenaNavMesh
{
public:
    ArenaNavMesh() = default;
    ~ArenaNavMesh();
    ArenaNavMesh(const ArenaNavMesh&) = delete;
    ArenaNavMesh& operator=(const ArenaNavMesh&) = delete;

    bool Build(const std::vector<float>& worldVertices,const std::vector<int>& triangles,
        const ArenaNavConfig& config);

    bool CanWalkStraight(const DirectX::XMFLOAT3& from, const DirectX::XMFLOAT3& to) const;

    bool FindPath(const DirectX::XMFLOAT3& from,const DirectX::XMFLOAT3& to,
        std::vector<DirectX::XMFLOAT3>& waypoints, bool* directPath = nullptr) const;

    bool FindSafeLanding(const DirectX::XMFLOAT3& desired,DirectX::XMFLOAT3& landing,
        float maxSearchRadius = 3.0f) const;

    bool ProjectToArenaFloor(const DirectX::XMFLOAT3& desired,DirectX::XMFLOAT3& projected,
        float maxHorizontalSnap = 1.0f) const;

    void GetDebugTriangles(std::vector<DirectX::XMFLOAT3>& outTriangles) const;

    bool IsReady() const { return m_nav != nullptr && m_query != nullptr; }
    const std::string& LastError() const { return m_lastError; }
    const ArenaNavConfig& Config() const { return m_config; }
    void Reset();

private:
    bool NearestFloor(const DirectX::XMFLOAT3& desired,DirectX::XMFLOAT3& projected,
        unsigned long long& outRef,float maxHorizontalSnap) const;

    dtNavMesh* m_nav = nullptr;
    dtNavMeshQuery* m_query = nullptr;
    ArenaNavConfig m_config{};
    std::string m_lastError;
};
