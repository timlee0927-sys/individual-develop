#include "Collision.h"
#include <DirectXCollision.h>

void Collision::ClosestPointsOnSegments(
    const DirectX::XMFLOAT3& startA,
    const DirectX::XMFLOAT3& endA,
    const DirectX::XMFLOAT3& startB,
    const DirectX::XMFLOAT3& endB,
    DirectX::XMFLOAT3& outPointA,
    DirectX::XMFLOAT3& outPointB)
{
    constexpr float Epsilon = 0.000001f;

    // Load
    DirectX::XMVECTOR A0 = XMLoadFloat3(&startA);
    DirectX::XMVECTOR A1 = XMLoadFloat3(&endA);
    DirectX::XMVECTOR B0 = XMLoadFloat3(&startB);
    DirectX::XMVECTOR B1 = XMLoadFloat3(&endB);

    // Directions
    DirectX::XMVECTOR dirA = DirectX::XMVectorSubtract(A1, A0);
    DirectX::XMVECTOR dirB = DirectX::XMVectorSubtract(B1, B0);
    DirectX::XMVECTOR delta = DirectX::XMVectorSubtract(A0, B0);

    float a = DirectX::XMVectorGetX(DirectX::XMVector3Dot(dirA, dirA));
    float b = DirectX::XMVectorGetX(DirectX::XMVector3Dot(dirA, dirB));
    float c = DirectX::XMVectorGetX(DirectX::XMVector3Dot(dirA, delta));
    float e = DirectX::XMVectorGetX(DirectX::XMVector3Dot(dirB, dirB));
    float f = DirectX::XMVectorGetX(DirectX::XMVector3Dot(dirB, delta));

    float s = 0.0f;
    float t = 0.0f;

    if (a <= Epsilon && e <= Epsilon)
    {
        outPointA = startA;
        outPointB = startB;
        return;
    }

    if (a <= Epsilon)
    {
        s = 0.0f;
        t = std::clamp(f / e, 0.0f, 1.0f);
    }
    else if (e <= Epsilon)
    {
        t = 0.0f;
        s = std::clamp(-c / a, 0.0f, 1.0f);
    }
    else
    {
        float denom = a * e - b * b;

        if (denom > Epsilon)
        {
            s = std::clamp((b * f - c * e) / denom, 0.0f, 1.0f);
        }

        t = (b * s + f) / e;

        if (t < 0.0f)
        {
            t = 0.0f;
            s = std::clamp(-c / a, 0.0f, 1.0f);
        }
        else if (t > 1.0f)
        {
            t = 1.0f;
            s = std::clamp((b - c) / a, 0.0f, 1.0f);
        }
    }

    // Compute closest points
    DirectX::XMVECTOR PA = DirectX::XMVectorAdd(A0, DirectX::XMVectorScale(dirA, s));
    DirectX::XMVECTOR PB = DirectX::XMVectorAdd(B0, DirectX::XMVectorScale(dirB, t));

    DirectX::XMStoreFloat3(&outPointA, PA);
    DirectX::XMStoreFloat3(&outPointB, PB);
}

bool Collision::IntersectSphereVSphere(
    const DirectX::XMFLOAT3& positionA, float radiusA,
    const DirectX::XMFLOAT3& positionB, float radiusB,DirectX::XMFLOAT3& outPositionB)

{
    //2つの球の中心間の距離を求める
    DirectX::XMVECTOR PositionA = DirectX::XMLoadFloat3(&positionA);
    DirectX::XMVECTOR PositionB = DirectX::XMLoadFloat3(&positionB);
    DirectX::XMVECTOR Vec = DirectX::XMVectorSubtract(PositionB, PositionA);
    DirectX::XMVECTOR LenghtSq = DirectX::XMVector3Length(Vec);

    float lengthSq;
    DirectX::XMStoreFloat(&lengthSq, LenghtSq);

    //2つの球の半径の和を求める
    float range = radiusA + radiusB;
    if (range* range < lengthSq)
    {
        return false;
    }
    //押し出しベクトルを求める
    DirectX::XMVECTOR pushVec = DirectX::XMVectorScale(DirectX::XMVector3Normalize(Vec),(range));

    DirectX::XMVECTOR NewPositionB = DirectX::XMVectorAdd(PositionA, pushVec);

    DirectX::XMStoreFloat3(&outPositionB, NewPositionB);
    return true;
}

bool Collision::IntersectCylinderVsCylinder(
    const DirectX::XMFLOAT3& positionA, float radiusA, float heightA,
    const DirectX::XMFLOAT3& positionB, float radiusB, float heightB,DirectX::XMFLOAT3& outPositionB)

{

    if (positionA.y > positionB.y + heightB)
    {
        return false;
    }
    if (positionA.y +heightA < positionB.y)
    {
        return false;
    }
    //水平距離を求める
    float vx = positionB.x - positionA.x;
    float vz = positionB.z - positionA.z;
    float distXZ = sqrtf(vx * vx + vz * vz);
    //当たり判定して押し出しベクトルを求める
    float range = radiusA + radiusB;
    if (range < distXZ)
    {
        return false;
    }

    float vecX = vx/distXZ;
    float vecZ = vz / distXZ;
    //押し出しベクトルを求める
    float vecLength = range - distXZ;

    outPositionB.x = positionB.x + vecX * vecLength;
    outPositionB.y = positionB.y;
    outPositionB.z = positionB.z + vecZ* vecLength;
    return true;
}

bool Collision::IntersectSphereVsCylinder(
    const DirectX::XMFLOAT3& spherePosition, const DirectX::XMFLOAT3& sphereDirection, float sphereRadius,
    const DirectX::XMFLOAT3& cylinderPosition, float cylinderRadius, float cylinderHeight,
    DirectX::XMFLOAT3& outCylinderPosition)

{
    DirectX::XMVECTOR Position = DirectX::XMLoadFloat3(&spherePosition);
    DirectX::XMVECTOR Dir = DirectX::XMLoadFloat3(&sphereDirection);
    float offset = 0.6f;
    DirectX::XMVECTOR Newpos = DirectX::XMVectorAdd(Position, DirectX::XMVectorScale(Dir, offset));
    DirectX::XMFLOAT3 newpos{};
    DirectX::XMStoreFloat3(&newpos, Newpos);

    if (newpos.y > cylinderPosition.y + cylinderHeight)
    {
        return false;
    }
    if (newpos.y + sphereRadius < cylinderPosition.y)
    {
        return false;
    }
    //水平距離を求める
    float vx = cylinderPosition.x - newpos.x;
    float vz = cylinderPosition.z - newpos.z;
    float distXZ = sqrtf(vx * vx + vz * vz);
    //当たり判定して押し出しベクトルを求める
    float range = sphereRadius + cylinderRadius;
    if (range < distXZ)
    {
        return false;
    }

    float vecX = vx / distXZ;
    float vecZ = vz / distXZ;
    //押し出しベクトルを求める
    float vecLength = range - distXZ;

    outCylinderPosition.x = cylinderPosition.x + vecX * vecLength;
    outCylinderPosition.y = cylinderPosition.y;
    outCylinderPosition.z = cylinderPosition.z + vecZ * vecLength;
    return true;
}

bool Collision::RayCast(
    const DirectX::XMFLOAT3& start,
    const DirectX::XMFLOAT3& end,
    const DirectX::XMFLOAT4X4& worldTransform,
    const Model* model, 
    DirectX::XMFLOAT3& hitPosition,
    DirectX::XMFLOAT3& hitNormal)
{
    bool hit = false;

    // 始点と終点からレイのベクトルと長さを求める
    DirectX::XMVECTOR WorldRayStart = DirectX::XMLoadFloat3(&start);
    DirectX::XMVECTOR WorldRayEnd = DirectX::XMLoadFloat3(&end);
    DirectX::XMVECTOR WorldRayVec = DirectX::XMVectorSubtract(WorldRayEnd, WorldRayStart);
    DirectX::XMVECTOR WorldRayLength = DirectX::XMVector3Length(WorldRayVec);

    float nearestDist = DirectX::XMVectorGetX(WorldRayLength);
    if (nearestDist <= 0.0f) return false;

    DirectX::XMMATRIX ParentWorldTransform = DirectX::XMLoadFloat4x4(&worldTransform);

    // モデル内の全てのメッシュと交差判定を行う
    const auto& Mesh = model->GetMeshes();
    for (const auto& mesh : Mesh)
    {
        // メッシュのワールド行列を求める
        const Model::Node& node = model->GetNodes().at(mesh.nodeIndex);
        DirectX::XMMATRIX GlobalTransform = DirectX::XMLoadFloat4x4(&node.globalTransform);
        DirectX::XMMATRIX WorldTransform = DirectX::XMMatrixMultiply(GlobalTransform, ParentWorldTransform);

        // レイをメッシュのローカル空間に変換する
        DirectX::XMMATRIX InverseWorldTransform = DirectX::XMMatrixInverse(nullptr, WorldTransform);
        DirectX::XMVECTOR LocalRayStart = DirectX::XMVector3Transform(WorldRayStart, InverseWorldTransform);
        DirectX::XMVECTOR LocalRayEnd = DirectX::XMVector3Transform(WorldRayEnd, InverseWorldTransform);
        DirectX::XMVECTOR LocalRayVec = DirectX::XMVectorSubtract(LocalRayEnd, LocalRayStart);
        DirectX::XMVECTOR LocalRayDirection = DirectX::XMVector3Normalize(LocalRayVec);
        float distance = DirectX::XMVectorGetX(DirectX::XMVector3Length(LocalRayVec));

        // メッシュ内の全ての三角形と交差判定を行う
        for (size_t i = 0; i < mesh.indices.size(); i += 3)
        {
            // 三角形の頂点座標を取得
            const Model::Vertex& a = mesh.vertices.at(mesh.indices.at(i + 0));
            const Model::Vertex& b = mesh.vertices.at(mesh.indices.at(i + 1));
            const Model::Vertex& c = mesh.vertices.at(mesh.indices.at(i + 2));

            DirectX::XMVECTOR A = DirectX::XMLoadFloat3(&a.position);
            DirectX::XMVECTOR B = DirectX::XMLoadFloat3(&b.position);
            DirectX::XMVECTOR C = DirectX::XMLoadFloat3(&c.position);

            // 三角形の交差判定
            if (DirectX::TriangleTests::Intersects(LocalRayStart, LocalRayDirection, A, B, C, distance))
            {
                // メッシュのローカル空間での交点を求める
                DirectX::XMVECTOR LocalHitVec = DirectX::XMVectorScale(LocalRayDirection, distance);
                DirectX::XMVECTOR LocalHitPosition = DirectX::XMVectorAdd(LocalRayStart, LocalHitVec);

                // メッシュのローカル空間での交点をワールド空間に変換する
                DirectX::XMVECTOR WorldHitPosition = DirectX::XMVector3Transform(LocalHitPosition, WorldTransform);

                // ワールド空間でのレイの始点から交点までの距離を求める
                DirectX::XMVECTOR WorldHitVec = DirectX::XMVectorSubtract(WorldHitPosition, WorldRayStart);
                DirectX::XMVECTOR WorldHitDist = DirectX::XMVector3Length(WorldHitVec);
                float worldHitDist = DirectX::XMVectorGetX(WorldHitDist);

                // 交点までの距離が今までに計算した交点より近い場合は交差したと判定する
                if (worldHitDist <= nearestDist)
                {
                    // メッシュのローカル空間での三角形の法線ベクトルを算出
                    DirectX::XMVECTOR AB = DirectX::XMVectorSubtract(B, A);
                    DirectX::XMVECTOR BC = DirectX::XMVectorSubtract(C, B);
                    DirectX::XMVECTOR LocalHitNormal = DirectX::XMVector3Cross(AB, BC);


                    // メッシュのローカル空間での法線ベクトルをワールド空間に変換する
                    DirectX::XMVECTOR WorldHitNormal = DirectX::XMVector3TransformNormal(LocalHitNormal, WorldTransform);

                    // 三角形の裏表判定（内積の結果がマイナスならば表向き）
                    DirectX::XMVECTOR Dot = DirectX::XMVector3Dot(LocalRayDirection, LocalHitNormal);
                    float dot = DirectX::XMVectorGetX(Dot);
                    if (dot < 0)
                    {
                        // 交差したのでヒット情報を格納
                        DirectX::XMStoreFloat3(&hitNormal, DirectX::XMVector3Normalize(WorldHitNormal));
                        DirectX::XMStoreFloat3(&hitPosition, WorldHitPosition);

                        // 交点までの距離を更新する
                        nearestDist = worldHitDist;
                        hit = true;
                    }
                }
            }
        }
    }
    return hit;
}


bool Collision::IntersectAABBvsAABB(
    const DirectX::XMFLOAT3& centreA, const DirectX::XMFLOAT3& extendA,
    const DirectX::XMFLOAT3& centreB, const DirectX::XMFLOAT3& extendB,
    DirectX::XMFLOAT3& outPositionB)
{
    float overlapX =
        (extendA.x + extendB.x) -
        fabsf(centreB.x - centreA.x);

    float overlapY =
        (extendA.y + extendB.y) -
        fabsf(centreB.y - centreA.y);

    float overlapZ =
        (extendA.z + extendB.z) -
        fabsf(centreB.z - centreA.z);

    // 衝突なし
    if (overlapX <= 0.0f ||
        overlapY <= 0.0f ||
        overlapZ <= 0.0f)
    {
        return false;
    }

    outPositionB = centreB;

    // 最小貫通軸（MTV）
    if (overlapX < overlapY && overlapX < overlapZ)
    {
        if (centreB.x > centreA.x)
            outPositionB.x += overlapX;
        else
            outPositionB.x -= overlapX;
    }
    else if (overlapY < overlapZ)
    {
        if (centreB.y > centreA.y)
            outPositionB.y += overlapY;
        else
            outPositionB.y -= overlapY;
    }
    else
    {
        if (centreB.z > centreA.z)
            outPositionB.z += overlapZ;
        else
            outPositionB.z -= overlapZ;
    }

    return true;
}

bool Collision::IntersectOBBvsOBB(
    const DirectX::XMFLOAT3& centreA,
    const DirectX::XMFLOAT3& extendA,
    float angleA,                          
    const DirectX::XMFLOAT3& centreB,
    const DirectX::XMFLOAT3& extendB,
    float angleB,                          
    DirectX::XMFLOAT3& outPositionB)
{

    // ---- それぞれの local 軸 ----
    // A の軸
    DirectX::XMFLOAT3 axisA[2] =
    {
        { cosf(angleA), 0, -sinf(angleA) }, // A の右軸
        { sinf(angleA), 0,  cosf(angleA) }  // A の前方軸
    };

    // B の軸
    DirectX::XMFLOAT3 axisB[2] =
    {
        { cosf(angleB), 0, -sinf(angleB) }, // B の右軸
        { sinf(angleB), 0,  cosf(angleB) }  // B の前方軸
    };

    // ---- 中心間の距離ベクトル ----
    DirectX::XMFLOAT3 d =
    {
        centreB.x - centreA.x,
        0.0f,
        centreB.z - centreA.z
    };

    // ---- 4 本の軸すべてをテスト ----
    // A の 2 本の軸 + B の 2 本の軸
    DirectX::XMFLOAT3 axes[4] = { axisA[0], axisA[1], axisB[0], axisB[1] };

    float minOverlap = FLT_MAX;
    DirectX::XMFLOAT3 minAxis = {};

    for (int i = 0; i < 4; i++)
    {
        DirectX::XMFLOAT3& ax = axes[i];

        // 中心間距離を軸に投影
        float dProj = d.x * ax.x + d.z * ax.z;

        // A の投影半径
        float rA =
            extendA.x * fabsf(axisA[0].x * ax.x + axisA[0].z * ax.z) +
            extendA.z * fabsf(axisA[1].x * ax.x + axisA[1].z * ax.z);

        // B の投影半径
        float rB =
            extendB.x * fabsf(axisB[0].x * ax.x + axisB[0].z * ax.z) +
            extendB.z * fabsf(axisB[1].x * ax.x + axisB[1].z * ax.z);

        float overlap = (rA + rB) - fabsf(dProj);

        // 分離軸がある = 衝突なし
        if (overlap <= 0.0f)
            return false;

        // 最小貫通軸を記録
        if (overlap < minOverlap)
        {
            minOverlap = overlap;
            float sign = dProj < 0.0f ? -1.0f : 1.0f;
            minAxis = { ax.x * sign, 0.0f, ax.z * sign };
        }
    }

    // ---- 衝突発生、B を押し出す ----
    outPositionB =
    {
        centreB.x + minAxis.x * minOverlap,
        centreB.y,
        centreB.z + minAxis.z * minOverlap
    };

    return true;
}

bool Collision::RayIntersectsSphere(
    const DirectX::XMFLOAT3& rayStart,
    const DirectX::XMFLOAT3& rayDir,   // normalize すること
    const DirectX::XMFLOAT3& sphereCenter,
    float sphereRadius,
    float& outDistance)
{
    

    DirectX::XMVECTOR S = XMLoadFloat3(&rayStart);
    DirectX::XMVECTOR D = XMLoadFloat3(&rayDir);
    DirectX::XMVECTOR C = XMLoadFloat3(&sphereCenter);

    DirectX::XMVECTOR m = DirectX::XMVectorSubtract(S, C);

    float b = DirectX::XMVectorGetX(DirectX::XMVector3Dot(m, D));
    float c = DirectX::XMVectorGetX(DirectX::XMVector3Dot(m, m)) - sphereRadius * sphereRadius;

    // ray の始点がすでに球の内部にある場合
    if (c <= 0.0f)
    {
        outDistance = 0.0f;
        return true;
    }

    // レイの方向が球から外へ向かっている場合
    if (b > 0.0f)
        return false;

    float discr = b * b - c;
    if (discr < 0.0f)
        return false;

    outDistance = -b - sqrtf(discr);
    return true;
}

bool Collision::IntersectCapsuleVsCapsule(
    const DirectX::XMFLOAT3& startA,
    const DirectX::XMFLOAT3& endA,
    float radiusA,
    const DirectX::XMFLOAT3& startB,
    const DirectX::XMFLOAT3& endB,
    float radiusB,
    DirectX::XMFLOAT3& outPositionB,
    DirectX::XMFLOAT3* outImpactPosition,
    DirectX::XMFLOAT3* outImpactDirection)
{
    outPositionB = { 0,0,0 };

    // Closest points
    DirectX::XMFLOAT3 closestA;
    DirectX::XMFLOAT3 closestB;
    ClosestPointsOnSegments(startA, endA, startB, endB, closestA, closestB);

    DirectX::XMVECTOR CA = XMLoadFloat3(&closestA);
    DirectX::XMVECTOR CB = XMLoadFloat3(&closestB);

    // delta = B - A
    DirectX::XMVECTOR delta = DirectX::XMVectorSubtract(CB, CA);

    float distance = DirectX::XMVectorGetX(DirectX::XMVector3Length(delta));
    float range = radiusA + radiusB;

    if (distance >= range)
        return false;

    // Normal direction
    DirectX::XMVECTOR normal;

    if (distance > 0.0001f)
    {
        normal = DirectX::XMVectorScale(delta, 1.0f / distance);
    }
    else
    {
        // fallback direction
        normal = DirectX::XMVectorSet(1.0f, 0.0f, 0.0f, 0.0f);
    }

    float pushDistance = range - distance;

    DirectX::XMVECTOR pushVec = DirectX::XMVectorScale(normal, pushDistance);

    DirectX::XMStoreFloat3(&outPositionB, pushVec);

    DirectX::XMVECTOR outward =
        DirectX::XMVectorNegate(normal);

    DirectX::XMVECTOR impactPosition =
        DirectX::XMVectorAdd(
            CB,
            DirectX::XMVectorScale(outward, radiusB));

    if (outImpactPosition != nullptr)
    {
        DirectX::XMStoreFloat3(
            outImpactPosition,
            impactPosition);
    }

    if (outImpactDirection != nullptr)
    {
        DirectX::XMStoreFloat3(
            outImpactDirection,
            outward);
    }

    return true;
}

