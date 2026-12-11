#include "ArenaNavMesh.h"

#include <Recast.h>
#include <DetourNavMesh.h>
#include <DetourNavMeshQuery.h>
#include <DetourNavMeshBuilder.h>
#include <DetourAlloc.h>
#include <DetourStatus.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <memory>
#include <vector>

namespace
{
    constexpr unsigned short kWalkFlag = 0x01;
    constexpr int kMaxPolys = 256;
    constexpr int kMaxWaypoints = 256;
    constexpr float kPi = 3.14159265358979323846f;
    struct NavFilter : dtQueryFilter
    {
        NavFilter()
        {
            setIncludeFlags(kWalkFlag);
            setExcludeFlags(0);
        }
    };
    constexpr float kDirectStartTolerance = 0.01f;

    float DistanceXZ(const float* a, const float* b)
    {
        return std::hypot(a[0] - b[0], a[2] - b[2]);
    }

    bool RayReachesPolygon(const dtNavMeshQuery& query, const NavFilter& filter,
        dtPolyRef fromRef, const float* from, dtPolyRef toRef, const float* to)
    {
        dtPolyRef visited[kMaxPolys];
        dtRaycastHit hit{};
        hit.path = visited;
        hit.maxPath = kMaxPolys;
        const dtStatus status = query.raycast(fromRef, from, to, &filter, 0, &hit);
        return dtStatusSucceed(status) && !dtStatusDetail(status, DT_BUFFER_TOO_SMALL) &&
            hit.t == (std::numeric_limits<float>::max)() && hit.pathCount > 0 &&
            visited[hit.pathCount - 1] == toRef;
    }

    void TryShortenToOneCorner(const dtNavMesh& mesh, const dtNavMeshQuery& query,
        const NavFilter& filter, dtPolyRef startRef, const float* start,
        dtPolyRef endRef, const float* end, float floorExtent,
        std::vector<DirectX::XMFLOAT3>& waypoints)
    {
        float bestLength = 0.0f;
        for (size_t i = 1; i < waypoints.size(); ++i)
        {
            const auto& a = waypoints[i - 1];
            const auto& b = waypoints[i];
            bestLength += std::hypot(a.x - b.x, a.z - b.z);
        }

        const float center[] = {(start[0] + end[0]) * 0.5f, (start[1] + end[1]) * 0.5f,
            (start[2] + end[2]) * 0.5f};
        const float extents[] = {bestLength * 0.5f, floorExtent, bestLength * 0.5f};
        dtPolyRef nearby[kMaxPolys];
        int count = 0;
        if (dtStatusFailed(query.queryPolygons(center, extents, &filter, nearby, &count, kMaxPolys)))
            return;

        bool found = false;
        DirectX::XMFLOAT3 bestCorner{};
        for (int i = 0; i < count; ++i)
        {
            const dtMeshTile* tile = nullptr;
            const dtPoly* polygon = nullptr;
            if (dtStatusFailed(mesh.getTileAndPolyByRef(nearby[i], &tile, &polygon)))
                continue;

            float polygonCenter[3]{};
            for (int j = 0; j < polygon->vertCount; ++j)
            {
                const float* vertex = &tile->verts[polygon->verts[j] * 3];
                for (int axis = 0; axis < 3; ++axis)
                    polygonCenter[axis] += vertex[axis] / polygon->vertCount;
            }

            for (int j = 0; j < polygon->vertCount; ++j)
            {
                const float* vertex = &tile->verts[polygon->verts[j] * 3];
                const float distance = DistanceXZ(vertex, polygonCenter);
                if (distance <= 0.0f) continue;
                constexpr float insets[] = {0.04f, 0.20f, 0.40f, 0.65f};
                for (const float inset : insets)
                {
                    const float t = (std::min)(inset / distance, 1.0f);
                    float corner[3];
                    for (int axis = 0; axis < 3; ++axis)
                        corner[axis] = vertex[axis] + (polygonCenter[axis] - vertex[axis]) * t;

                    const float length = DistanceXZ(start, corner) + DistanceXZ(corner, end);
                    if (length + 0.01f >= bestLength ||
                        dtStatusFailed(query.getPolyHeight(nearby[i], corner, &corner[1])) ||
                        !RayReachesPolygon(query, filter, startRef, start, nearby[i], corner) ||
                        !RayReachesPolygon(query, filter, nearby[i], corner, endRef, end))
                        continue;

                    bestLength = length;
                    bestCorner = {corner[0], corner[1], corner[2]};
                    found = true;
                    if (t == 1.0f) break;
                }
            }
        }
        if (found)
        {
            const auto startPoint = waypoints.front();
            const auto endPoint = waypoints.back();
            waypoints = {startPoint, bestCorner, endPoint};
        }
    }

    using HeightfieldPtr = std::unique_ptr<rcHeightfield, decltype(&rcFreeHeightField)>;
    using CompactPtr = std::unique_ptr<rcCompactHeightfield, decltype(&rcFreeCompactHeightfield)>;
    using ContourPtr = std::unique_ptr<rcContourSet, decltype(&rcFreeContourSet)>;
    using PolyMeshPtr = std::unique_ptr<rcPolyMesh, decltype(&rcFreePolyMesh)>;
    using DetailPtr = std::unique_ptr<rcPolyMeshDetail, decltype(&rcFreePolyMeshDetail)>;
}

ArenaNavMesh::~ArenaNavMesh() { Reset(); }

void ArenaNavMesh::Reset()
{
    if (m_query) { dtFreeNavMeshQuery(m_query); m_query = nullptr; }
    if (m_nav) { dtFreeNavMesh(m_nav); m_nav = nullptr; }
}

bool ArenaNavMesh::Build(const std::vector<float>& verts,const std::vector<int>& tris,
    const ArenaNavConfig& config)
{
    Reset();
    m_lastError.clear();
    m_config = config;
    const auto fail = [&](const char* message) -> bool 
    {
        m_lastError = message;
        Reset();
        return false;
    };

    if (verts.size() < 9 || verts.size() % 3 != 0 || tris.size() < 3 || tris.size() % 3 != 0)
        return fail("Invalid navigation triangle mesh");

    if (config.cellSize <= 0 || config.cellHeight <= 0 ||
        config.agentRadius <= 0 || config.agentHeight <= 0 ||
        config.agentMaxClimb < 0 || config.floorTolerance <= 0)
        return fail("Invalid navigation build settings");

    const int vertexCount = static_cast<int>(verts.size() / 3);
    const int triangleCount = static_cast<int>(tris.size() / 3);
    for (int ix : tris)
    {
        if (ix < 0 || ix >= vertexCount)
            return fail("Triangle index outside vertex array");
    }

    rcContext ctx(false);
    rcConfig cfg{};
    cfg.cs = config.cellSize;
    cfg.ch = config.cellHeight;
    cfg.walkableSlopeAngle = config.agentMaxSlope;
    cfg.walkableHeight = static_cast<int>(std::ceil(config.agentHeight / cfg.ch));
    cfg.walkableClimb = static_cast<int>(std::floor(config.agentMaxClimb / cfg.ch));
    cfg.walkableRadius = static_cast<int>(std::ceil(config.agentRadius / cfg.cs));
    cfg.maxEdgeLen = static_cast<int>(config.maxEdgeLength / cfg.cs);
    cfg.maxSimplificationError = config.maxSimplificationError;
    cfg.minRegionArea = 8 * 8;
    cfg.mergeRegionArea = 20 * 20;
    cfg.maxVertsPerPoly = 6;
    cfg.detailSampleDist = cfg.cs * 6.0f;
    cfg.detailSampleMaxError = cfg.ch * 1.0f;

    rcCalcBounds(verts.data(), vertexCount, cfg.bmin, cfg.bmax);
    rcCalcGridSize(cfg.bmin, cfg.bmax, cfg.cs, &cfg.width, &cfg.height);
    if (cfg.width <= 0 || cfg.height <= 0)
        return fail("Invalid world-space bounding box");

    HeightfieldPtr hf(rcAllocHeightfield(), rcFreeHeightField);
    if (!hf || !rcCreateHeightfield(&ctx, *hf, cfg.width, cfg.height,
                                     cfg.bmin, cfg.bmax, cfg.cs, cfg.ch))
        return fail("rcCreateHeightfield failed");

    std::vector<unsigned char> areas(static_cast<size_t>(triangleCount), RC_NULL_AREA);
    rcMarkWalkableTriangles(&ctx, cfg.walkableSlopeAngle, verts.data(), vertexCount,
                            tris.data(), triangleCount, areas.data());

    for (int i = 0; i < triangleCount; ++i)
    {
        const int a = tris[i * 3 + 0];
        const int b = tris[i * 3 + 1];
        const int c = tris[i * 3 + 2];
        const float y0 = verts[a * 3 + 1];
        const float y1 = verts[b * 3 + 1];
        const float y2 = verts[c * 3 + 1];
        const float yMin = (std::min)({ y0, y1, y2 });
        const float yMax = (std::max)({ y0, y1, y2 });
        if (yMin < cfg.bmin[1] - 1.0f ||
            yMin < config.arenaFloorY - config.floorTolerance ||
            yMax > config.arenaFloorY + config.floorTolerance)
            areas[i] = RC_NULL_AREA;
    }

    if (!rcRasterizeTriangles(&ctx, verts.data(), vertexCount,
                              tris.data(), areas.data(), triangleCount,
                              *hf, cfg.walkableClimb))
        return fail("rcRasterizeTriangles failed");

    rcFilterLowHangingWalkableObstacles(&ctx, cfg.walkableClimb, *hf);
    rcFilterLedgeSpans(&ctx, cfg.walkableHeight, cfg.walkableClimb, *hf);
    rcFilterWalkableLowHeightSpans(&ctx, cfg.walkableHeight, *hf);

    CompactPtr chf(rcAllocCompactHeightfield(), rcFreeCompactHeightfield);
    if (!chf || !rcBuildCompactHeightfield(&ctx, cfg.walkableHeight,cfg.walkableClimb, *hf, *chf))
        return fail("rcBuildCompactHeightfield failed");
    if (!rcErodeWalkableArea(&ctx, cfg.walkableRadius, *chf))
        return fail("rcErodeWalkableArea failed");
    if (!rcBuildDistanceField(&ctx, *chf))
        return fail("rcBuildDistanceField failed");
    if (!rcBuildRegions(&ctx, *chf, 0, cfg.minRegionArea, cfg.mergeRegionArea))
        return fail("rcBuildRegions failed");

    ContourPtr cset(rcAllocContourSet(), rcFreeContourSet);
    if (!cset || !rcBuildContours(&ctx, *chf, cfg.maxSimplificationError,
                                  cfg.maxEdgeLen, *cset))
        return fail("rcBuildContours failed");
    PolyMeshPtr pmesh(rcAllocPolyMesh(), rcFreePolyMesh);
    if (!pmesh || !rcBuildPolyMesh(&ctx, *cset, cfg.maxVertsPerPoly, *pmesh))
        return fail("rcBuildPolyMesh failed");
    if (pmesh->npolys == 0)
        return fail("No walkable polygons: check arenaFloorY, slope, winding, radius and geometry transforms");
    DetailPtr dmesh(rcAllocPolyMeshDetail(), rcFreePolyMeshDetail);
    if (!dmesh || !rcBuildPolyMeshDetail(&ctx, *pmesh, *chf,
                    cfg.detailSampleDist, cfg.detailSampleMaxError, *dmesh))
        return fail("rcBuildPolyMeshDetail failed");

    for (int i = 0; i < pmesh->npolys; ++i)
    {
        if (pmesh->areas[i] == RC_WALKABLE_AREA)
        {
            pmesh->areas[i] = 0; // ground
            pmesh->flags[i] = kWalkFlag;
        }
        else
        {
            pmesh->flags[i] = 0;
        }
    }

    dtNavMeshCreateParams params{};
    params.verts = pmesh->verts;
    params.vertCount = pmesh->nverts;
    params.polys = pmesh->polys;
    params.polyAreas = pmesh->areas;
    params.polyFlags = pmesh->flags;
    params.polyCount = pmesh->npolys;
    params.nvp = pmesh->nvp;
    params.detailMeshes = dmesh->meshes;
    params.detailVerts = dmesh->verts;
    params.detailVertsCount = dmesh->nverts;
    params.detailTris = dmesh->tris;
    params.detailTriCount = dmesh->ntris;
    params.walkableHeight = config.agentHeight;
    params.walkableRadius = config.agentRadius;
    params.walkableClimb = config.agentMaxClimb;
    rcVcopy(params.bmin, pmesh->bmin);
    rcVcopy(params.bmax, pmesh->bmax);
    params.cs = cfg.cs;
    params.ch = cfg.ch;
    params.buildBvTree = true;

    unsigned char* navData = nullptr;
    int navDataSize = 0;
    if (!dtCreateNavMeshData(&params, &navData, &navDataSize))
        return fail("dtCreateNavMeshData failed");

    m_nav = dtAllocNavMesh();
    if (!m_nav)
    {
        dtFree(navData);
        return fail("dtAllocNavMesh failed");
    }
    dtStatus status = m_nav->init(navData, navDataSize, DT_TILE_FREE_DATA);
    if (dtStatusFailed(status))
    {
        dtFree(navData); 
        return fail("dtNavMesh::init failed");
    }
    m_query = dtAllocNavMeshQuery();
    if (!m_query || dtStatusFailed(m_query->init(m_nav, 2048)))
        return fail("dtNavMeshQuery::init failed");
    return true;
}

bool ArenaNavMesh::NearestFloor(const DirectX::XMFLOAT3& desired,DirectX::XMFLOAT3& out,
    unsigned long long& refOut,float maxHorizontalSnap) const
{
    if (!IsReady()) return false;
    const float pos[3] = { desired.x, m_config.arenaFloorY, desired.z };
    const float ext[3] = {
        (std::max)(maxHorizontalSnap, 0.05f),
        (std::max)(m_config.floorTolerance, 0.05f) + 0.2f,
        (std::max)(maxHorizontalSnap, 0.05f)
    };
    NavFilter filter;
    dtPolyRef ref = 0;
    float nearest[3]{};
    if (dtStatusFailed(m_query->findNearestPoly(pos, ext, &filter, &ref, nearest)) || !ref)
        return false;
    const float dx = nearest[0] - desired.x;
    const float dz = nearest[2] - desired.z;
    if (dx * dx + dz * dz > maxHorizontalSnap * maxHorizontalSnap)
        return false;
    if (std::abs(nearest[1] - m_config.arenaFloorY) > m_config.floorTolerance + 0.20f)
        return false;
    out = { nearest[0], nearest[1], nearest[2] };
    refOut = static_cast<unsigned long long>(ref);
    return true;
}

bool ArenaNavMesh::ProjectToArenaFloor(const DirectX::XMFLOAT3& desired,DirectX::XMFLOAT3& projected,
    float maxHorizontalSnap) const
{
    unsigned long long ref = 0;
    return NearestFloor(desired, projected, ref, maxHorizontalSnap);
}

bool ArenaNavMesh::CanWalkStraight(const DirectX::XMFLOAT3& from, const DirectX::XMFLOAT3& to) const
{
    DirectX::XMFLOAT3 startPos{}, endPos{};
    unsigned long long startRef = 0, endRef = 0;
    if (!NearestFloor(from, startPos, startRef, kDirectStartTolerance) ||
        !NearestFloor(to, endPos, endRef, kDirectStartTolerance))
        return false;

    const float start[] = {startPos.x, startPos.y, startPos.z};
    const float end[] = {endPos.x, endPos.y, endPos.z};
    return RayReachesPolygon(*m_query, NavFilter{}, static_cast<dtPolyRef>(startRef), start,
        static_cast<dtPolyRef>(endRef), end);
}

bool ArenaNavMesh::FindPath(const DirectX::XMFLOAT3& from,const DirectX::XMFLOAT3& to,
    std::vector<DirectX::XMFLOAT3>& waypoints, bool* directPath) const
{
    waypoints.clear();
    if (directPath) *directPath = false;
    if (!IsReady()) return false;
    DirectX::XMFLOAT3 startPos{}, endPos{};
    unsigned long long startU64 = 0, endU64 = 0;
    if (!NearestFloor(from, startPos, startU64, 2.0f) ||
        !NearestFloor(to, endPos, endU64, 2.0f))
        return false;
    const dtPolyRef startRef = static_cast<dtPolyRef>(startU64);
    const dtPolyRef endRef = static_cast<dtPolyRef>(endU64);
    const float start[3] = {startPos.x, startPos.y, startPos.z};
    const float end[3] = {endPos.x, endPos.y, endPos.z};
    NavFilter filter;
    // Shortcuts are only safe when Boss can start from its own XZ position.
    const bool canStartShortcut =
        std::hypot(startPos.x - from.x, startPos.z - from.z) <= kDirectStartTolerance;
    if (canStartShortcut && RayReachesPolygon(*m_query, filter, startRef, start, endRef, end))
    {
        waypoints = {startPos, endPos};
        if (directPath) *directPath = true;
        return true;
    }

    dtPolyRef corridor[kMaxPolys]{};
    int corridorCount = 0;
    dtStatus status = m_query->findPath(startRef, endRef, start, end, &filter,
                                         corridor, &corridorCount, kMaxPolys);
    if (dtStatusFailed(status) || corridorCount <= 0 ||
        corridor[corridorCount - 1] != endRef)
        return false; // Reject partial/unreachable paths.
    std::array<float, kMaxWaypoints * 3> straight{};
    std::array<unsigned char, kMaxWaypoints> flags{};
    std::array<dtPolyRef, kMaxWaypoints> refs{};
    int count = 0;
    status = m_query->findStraightPath(start, end, corridor, corridorCount,straight.data(), 
        flags.data(), refs.data(),&count, kMaxWaypoints);

    if (dtStatusFailed(status) || count <= 0 || count >= kMaxWaypoints)
        return false;

    for (int i = 0; i < count; ++i)
        waypoints.push_back({straight[3*i], straight[3*i+1], straight[3*i+2]});

    if (canStartShortcut && waypoints.size() > 3)
        TryShortenToOneCorner(*m_nav, *m_query, filter, startRef, start, endRef, end,
            m_config.floorTolerance + 0.2f, waypoints);
    return true;
}

bool ArenaNavMesh::FindSafeLanding(const DirectX::XMFLOAT3& desired,DirectX::XMFLOAT3& landing,
    float maxSearchRadius) const
{
    if (!IsReady()) return false;
    maxSearchRadius = (std::max)(0.0f, maxSearchRadius);

    for (float r = 0.0f; r <= maxSearchRadius + 0.001f; r += 0.5f)
    {
        const int samples = (r < 0.01f) ? 1 : 16;
        for (int i = 0; i < samples; ++i)
        {
            const float angle = (2.0f * kPi * static_cast<float>(i)) / samples;
            const DirectX::XMFLOAT3 candidate = {
                desired.x + r * std::cos(angle), m_config.arenaFloorY,
                desired.z + r * std::sin(angle)
            };
            DirectX::XMFLOAT3 projected{};
            unsigned long long ref = 0;
            if (!NearestFloor(candidate, projected, ref, 0.25f))
                continue;
            landing = projected;
            return true;
        }
    }
    return false;
}

void ArenaNavMesh::GetDebugTriangles(std::vector<DirectX::XMFLOAT3>& output) const
{
    output.clear();
    if (!m_nav) return;
    const dtNavMesh* nav = m_nav;

    for (int i = 0; i < nav->getMaxTiles(); ++i)
    {
        const dtMeshTile* tile = nav->getTile(i);
        if (!tile || !tile->header) continue;
        for (int j = 0; j < tile->header->polyCount; ++j)
        {
            const dtPoly& poly = tile->polys[j];
            if (poly.getType() == DT_POLYTYPE_OFFMESH_CONNECTION ||
                (poly.flags & kWalkFlag) == 0 || poly.vertCount < 3)
                continue;
            auto getVertex = [&](unsigned short id) -> DirectX::XMFLOAT3
            {
                const float* xyz = &tile->verts[id * 3];
                return { xyz[0], xyz[1] + 0.035f, xyz[2] };
            };
            for (int k = 2; k < poly.vertCount; ++k)
            {
                output.push_back(getVertex(poly.verts[0]));
                output.push_back(getVertex(poly.verts[k-1]));
                output.push_back(getVertex(poly.verts[k]));
            }
        }
    }
}
