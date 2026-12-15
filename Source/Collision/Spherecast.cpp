#include "Spherecast.h"
#include <DirectXCollision.h>
uint64_t Spherecast::inital(Model* stage, const DirectX::XMFLOAT4X4& stageTransform, uint32_t layer,
    uint32_t mask)
{

    DirectX::XMVECTOR VolumeMin = DirectX::XMVectorReplicate(FLT_MAX);
    DirectX::XMVECTOR VolumeMax = DirectX::XMVectorReplicate(-FLT_MAX);

    CollisionMesh mesh;
    mesh.id = m_nextCollisionID++;
    mesh.triangles.clear();
    mesh.layer = layer;
    mesh.mask = mask;
    
    DirectX::XMMATRIX StageWorld = DirectX::XMLoadFloat4x4(&stageTransform);

    const auto& meshes = stage->GetMeshes();
    const auto& nodes = stage->GetNodes();

    for (const auto& m : meshes)
    {
        if (m.nodeIndex < 0 || m.nodeIndex >= (int)nodes.size())
            continue;

        const Model::Node& node = nodes[m.nodeIndex];
        DirectX::XMMATRIX NodeWorld = DirectX::XMLoadFloat4x4(&node.globalTransform);
        DirectX::XMMATRIX World = NodeWorld * StageWorld;


        for (size_t i = 0; i < m.indices.size(); i += 3)
        {
            UINT ia = m.indices[i];
            UINT ib = m.indices[i + 1];
            UINT ic = m.indices[i + 2];

            DirectX::XMVECTOR A = DirectX::XMLoadFloat3(&m.vertices[ia].position);
            DirectX::XMVECTOR B = DirectX::XMLoadFloat3(&m.vertices[ib].position);
            DirectX::XMVECTOR C = DirectX::XMLoadFloat3(&m.vertices[ic].position);

            A = DirectX::XMVector3Transform(A, World);
            B = DirectX::XMVector3Transform(B, World);
            C = DirectX::XMVector3Transform(C, World);

            DirectX::XMVECTOR N = DirectX::XMVector3Cross(DirectX::XMVectorSubtract(B, A), DirectX::XMVectorSubtract(C, A));
            if (DirectX::XMVector3Equal(N, DirectX::XMVectorZero()))
                continue;

            N = DirectX::XMVector3Normalize(N);

            auto& tri = mesh.triangles.emplace_back();
            DirectX::XMStoreFloat3(&tri.positions[0], A);
            DirectX::XMStoreFloat3(&tri.positions[1], B);
            DirectX::XMStoreFloat3(&tri.positions[2], C);
            DirectX::XMStoreFloat3(&tri.normal, N);

            // モデル全体のAABBを計測
            VolumeMin = DirectX::XMVectorMin(VolumeMin, A);
            VolumeMin = DirectX::XMVectorMin(VolumeMin, B);
            VolumeMin = DirectX::XMVectorMin(VolumeMin, C);
            VolumeMax = DirectX::XMVectorMax(VolumeMax, A);
            VolumeMax = DirectX::XMVectorMax(VolumeMax, B);
            VolumeMax = DirectX::XMVectorMax(VolumeMax, C);
        }
    }

	// モデル全体のAABB
	DirectX::XMFLOAT3 volumeMin, volumeMax;
	DirectX::XMStoreFloat3(&volumeMin, VolumeMin);
	DirectX::XMStoreFloat3(&volumeMax, VolumeMax);

	// モデル全体のAABBからXZ平面に指定のサイズで分割されたコリジョンエリアを作成する
	{
		const int cellSize = 8;
		for (float x = volumeMin.x; x < volumeMax.x; x += cellSize)
		{
			for (float z = volumeMin.z; z < volumeMax.z; z += cellSize)
			{
				// AABBを算出
				auto& area = mesh.areas.emplace_back();
				area.boundingBox.Center.x = x + cellSize * 0.5f;
				area.boundingBox.Center.y = (volumeMin.y + volumeMax.y) * 0.5f;
				area.boundingBox.Center.z = z + cellSize * 0.5f;
				area.boundingBox.Extents.x = cellSize * 0.5;
				area.boundingBox.Extents.y = (volumeMax.y - volumeMin.y) * 0.5f;
				area.boundingBox.Extents.z = cellSize * 0.5;

				// AABBに所属する三角形を抽出
				int triangleIndex = 0;
				for (auto& triangle : mesh.triangles)
				{
					DirectX::XMVECTOR A = DirectX::XMLoadFloat3(&triangle.positions[0]);
					DirectX::XMVECTOR B = DirectX::XMLoadFloat3(&triangle.positions[1]);
					DirectX::XMVECTOR C = DirectX::XMLoadFloat3(&triangle.positions[2]);
					if (area.boundingBox.Intersects(A, B, C))
					{
						area.triangleIndices.push_back(triangleIndex);
					}
					triangleIndex++;
				}
			}
		}
	}

    uint64_t id = mesh.id;

    m_collisionMeshes.push_back(std::move(mesh));

    return id;
}

bool Spherecast::SphereCast(
    const DirectX::XMFLOAT3& origin,
    const DirectX::XMFLOAT3& direction,
    float radius,
    float& distance,
    DirectX::XMFLOAT3& hitPosition,
    DirectX::XMFLOAT3& hitNormal, uint32_t casterLayer)
{
    bool hit = false;

    DirectX::XMVECTOR Start =
        DirectX::XMLoadFloat3(&origin);

    DirectX::XMVECTOR Direction =
        DirectX::XMLoadFloat3(&direction);

    DirectX::XMVECTOR End =
        DirectX::XMVectorAdd(
            Start,
            DirectX::XMVectorScale(
                Direction,
                distance));

    //-----------------------------------
    // Sweep AABB
    //-----------------------------------

    DirectX::XMVECTOR SweepMin =
        DirectX::XMVectorMin(Start, End);

    DirectX::XMVECTOR SweepMax =
        DirectX::XMVectorMax(Start, End);

    DirectX::XMVECTOR RadiusVec =
        DirectX::XMVectorReplicate(radius);

    SweepMin =
        DirectX::XMVectorSubtract(
            SweepMin,
            RadiusVec);

    SweepMax =
        DirectX::XMVectorAdd(
            SweepMax,
            RadiusVec);

    DirectX::XMFLOAT3 sweepMin;
    DirectX::XMFLOAT3 sweepMax;

    DirectX::XMStoreFloat3(
        &sweepMin,
        SweepMin);

    DirectX::XMStoreFloat3(
        &sweepMax,
        SweepMax);

    DirectX::BoundingBox sweepBox;

    sweepBox.Center.x =
        (sweepMin.x + sweepMax.x) * 0.5f;

    sweepBox.Center.y =
        (sweepMin.y + sweepMax.y) * 0.5f;

    sweepBox.Center.z =
        (sweepMin.z + sweepMax.z) * 0.5f;

    sweepBox.Extents.x =
        (sweepMax.x - sweepMin.x) * 0.5f;

    sweepBox.Extents.y =
        (sweepMax.y - sweepMin.y) * 0.5f;

    sweepBox.Extents.z =
        (sweepMax.z - sweepMin.z) * 0.5f;

    //-----------------------------------
    // 最も近い衝突
    //-----------------------------------

    float nearestDistance = distance;

    DirectX::XMFLOAT3 nearestPos = {};
    DirectX::XMFLOAT3 nearestNormal = {};

    //-----------------------------------
    // 三角形を走査
    //-----------------------------------

    for (const auto& mesh : m_collisionMeshes)
    {
        if ((mesh.mask & casterLayer) == 0)
            continue;

        for (const auto& area : mesh.areas)
        {
            if (!area.boundingBox.Intersects(sweepBox))
                continue;

            for (int triangleIndex : area.triangleIndices)
            {
                const auto& triangle =
                    mesh.triangles[triangleIndex];

                DirectX::XMVECTOR Positions[3] =
                {
                    DirectX::XMLoadFloat3(
                        &triangle.positions[0]),

                    DirectX::XMLoadFloat3(
                        &triangle.positions[1]),

                    DirectX::XMLoadFloat3(
                        &triangle.positions[2])
                };

                SphereCastResult result;

                if (!IntersectSphereCastVsTriangle(
                    Start,
                    End,
                    radius,
                    Positions,
                    &result))
                {
                    continue;
                }

                //-----------------------------------
                // 無効な衝突を除外
                //-----------------------------------

                if (result.distance < 0.001f)
                    continue;

                if (result.distance >= nearestDistance)
                    continue;

                //-----------------------------------
                // 地面を無視
                //-----------------------------------

                /*if (fabsf(triangle.normal.y) > 0.99f)
                    continue;*/

                //-----------------------------------
                // 最も近い衝突を更新
                //-----------------------------------

                nearestDistance =
                    result.distance;

                DirectX::XMVECTOR HitPosition =
                    DirectX::XMVectorAdd(
                        Start,
                        DirectX::XMVectorScale(
                            Direction,
                            result.distance));

                DirectX::XMStoreFloat3(
                    &nearestPos,
                    HitPosition);

                nearestNormal =
                    triangle.normal;

                hit = true;
               
            }
        }
    }

    //-----------------------------------
    // 結果を出力
    //-----------------------------------

    if (hit)
    {
        distance =
            nearestDistance;

        hitPosition =
            nearestPos;

        DirectX::XMVECTOR N =
            DirectX::XMLoadFloat3(
                &nearestNormal);

        N =
            DirectX::XMVector3Normalize(N);

        DirectX::XMStoreFloat3(
            &hitNormal,
            N);
    }

    return hit;
}

bool Spherecast::RayCast(
    const DirectX::XMFLOAT3& start,
    const DirectX::XMFLOAT3& end,
    DirectX::XMFLOAT3& hitPosition,
    DirectX::XMFLOAT3& hitNormal)
{
    bool hit = false;

    DirectX::XMVECTOR Start = DirectX::XMLoadFloat3(&start);
    DirectX::XMVECTOR End = DirectX::XMLoadFloat3(&end);
    DirectX::XMVECTOR RayVec = DirectX::XMVectorSubtract(End, Start);

    float nearestDist = DirectX::XMVectorGetX(DirectX::XMVector3Length(RayVec));
    if (nearestDist <= 0.0f) return false;

    DirectX::XMVECTOR Direction = DirectX::XMVector3Normalize(RayVec);

    DirectX::XMVECTOR BoxMin = DirectX::XMVectorMin(Start, End);
    DirectX::XMVECTOR BoxMax = DirectX::XMVectorMax(Start, End);

    DirectX::XMFLOAT3 boxMin, boxMax;
    DirectX::XMStoreFloat3(&boxMin, BoxMin);
    DirectX::XMStoreFloat3(&boxMax, BoxMax);

    DirectX::BoundingBox rayBox;
    rayBox.Center.x = (boxMin.x + boxMax.x) * 0.5f;
    rayBox.Center.y = (boxMin.y + boxMax.y) * 0.5f;
    rayBox.Center.z = (boxMin.z + boxMax.z) * 0.5f;

    rayBox.Extents.x = (boxMax.x - boxMin.x) * 0.5f + 0.001f;
    rayBox.Extents.y = (boxMax.y - boxMin.y) * 0.5f + 0.001f;
    rayBox.Extents.z = (boxMax.z - boxMin.z) * 0.5f + 0.001f;

    for (const auto& mesh : m_collisionMeshes)
    {
        for (const auto& area : mesh.areas)
        {
            if (!area.boundingBox.Intersects(rayBox))
                continue;

            for (int triangleIndex : area.triangleIndices)
            {
                const auto& triangle = mesh.triangles[triangleIndex];

                DirectX::XMVECTOR A = DirectX::XMLoadFloat3(&triangle.positions[0]);
                DirectX::XMVECTOR B = DirectX::XMLoadFloat3(&triangle.positions[1]);
                DirectX::XMVECTOR C = DirectX::XMLoadFloat3(&triangle.positions[2]);

                float dist = 0.0f;
                if (!DirectX::TriangleTests::Intersects(Start, Direction, A, B, C, dist))
                    continue;

                if (dist < 0.0f || dist > nearestDist)
                    continue;

                DirectX::XMVECTOR N = DirectX::XMVector3Cross(DirectX::XMVectorSubtract(B, A), DirectX::XMVectorSubtract(C, A));

                if (DirectX::XMVector3Equal(N, DirectX::XMVectorZero()))
                    continue;

                N = DirectX::XMVector3Normalize(N);

                // normal を ray と反対向きにする。三角形の表裏によって normal が反転するのを防ぐ。
                if (DirectX::XMVectorGetX(DirectX::XMVector3Dot(N, Direction)) > 0.0f)
                    N = DirectX::XMVectorNegate(N);

                DirectX::XMVECTOR HitPosition = DirectX::XMVectorAdd(Start, DirectX::XMVectorScale(Direction, dist));

                DirectX::XMStoreFloat3(&hitPosition, HitPosition);
                DirectX::XMStoreFloat3(&hitNormal, N);

                nearestDist = dist;
                hit = true;
            }
        }
    }

    return hit;
}

// 三角形上で P に最も近い点
DirectX::XMVECTOR Spherecast::ClosestPointOnTriangle(DirectX::XMVECTOR P,
    DirectX::XMVECTOR A, DirectX::XMVECTOR B, DirectX::XMVECTOR C)
{

    DirectX::XMVECTOR AB = DirectX::XMVectorSubtract(B, A);
    DirectX::XMVECTOR AC = DirectX::XMVectorSubtract(C, A);
    DirectX::XMVECTOR AP = DirectX::XMVectorSubtract(P, A);

    float d1 = DirectX::XMVectorGetX(DirectX::XMVector3Dot(AB, AP));
    float d2 = DirectX::XMVectorGetX(DirectX::XMVector3Dot(AC, AP));

    // P は頂点 A の外側
    if (d1 <= 0.0f && d2 <= 0.0f)
        return A;

    DirectX::XMVECTOR BP = DirectX::XMVectorSubtract(P, B);

    float d3 = DirectX::XMVectorGetX(DirectX::XMVector3Dot(AB, BP));
    float d4 = DirectX::XMVectorGetX(DirectX::XMVector3Dot(AC, BP));

    if (d3 >= 0.0f && d4 <= d3)
        return B;

    // AB の辺上
    float vc = d1 * d4 - d3 * d2;

    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f)
    {
        float v = d1 / (d1 - d3);

        return DirectX::XMVectorAdd(A,DirectX::XMVectorScale(AB, v));
    }

    DirectX::XMVECTOR CP = DirectX::XMVectorSubtract(P, C);

    float d5 = DirectX::XMVectorGetX(DirectX::XMVector3Dot(AB, CP));
    float d6 = DirectX::XMVectorGetX(DirectX::XMVector3Dot(AC, CP));

    if (d6 >= 0.0f && d5 <= d6)
        return C;

    // AC の辺上
    float vb = d5 * d2 - d1 * d6;

    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f)
    {
        float w = d2 / (d2 - d6);

        return DirectX::XMVectorAdd(A,DirectX::XMVectorScale(AC, w));
    }

    // BC の辺上
    float va = d3 * d6 - d5 * d4;

    if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f)
    {
        float w = (d4 - d3) / ((d4 - d3) + (d5 - d6));

        return DirectX::XMVectorAdd(B,DirectX::XMVectorScale(
                DirectX::XMVectorSubtract(C, B),w));
    }

    // P は三角形の内側
    float denom = 1.0f / (va + vb + vc);
    float v = vb * denom;
    float w = vc * denom;

    return DirectX::XMVectorAdd(A,DirectX::XMVectorAdd(
            DirectX::XMVectorScale(AB, v),
            DirectX::XMVectorScale(AC, w)));
}


void Spherecast::Remove(uint64_t id)
{
    auto it = std::find_if(
        m_collisionMeshes.begin(),
        m_collisionMeshes.end(),
        [id](const CollisionMesh& mesh)
        {
            return mesh.id == id;
        });

    if (it != m_collisionMeshes.end())
    {
        m_collisionMeshes.erase(it);
    }
}

void Spherecast::clear()
{
    m_collisionMeshes.clear();
    m_nextCollisionID = 1;
}

