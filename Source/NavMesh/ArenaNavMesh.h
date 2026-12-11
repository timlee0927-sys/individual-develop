#pragma once

#include <DirectXMath.h>
#include <vector>
#include <string>

class dtNavMesh;
class dtNavMeshQuery;

struct ArenaNavConfig
{
    float cellSize = 0.10f; //數值越小,精度越高,更貼近障礙物輪廓
    float cellHeight = 0.10f; //數值越小：對地面高低差、台階、低矮障礙物判斷更細緻。

    float agentRadius = 0.7f;  //  碰撞半徑.
    float agentHeight = 3.0f;  //碰撞高度
    float agentMaxClimb = 0.3f; //地面步行時最大台階高度,
    float agentMaxSlope = 40.0f; //最大地面斜度

    float arenaFloorY = 0.0f;
    float floorTolerance = 0.45f; //代表容許地板高度同 arenaFloorY 相差幾多

    float maxSimplificationError = 1.3f; //越細越貼近原本地形
    float maxEdgeLength = 12.0f; //越細保留更多邊界頂點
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
