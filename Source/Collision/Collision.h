#pragma once

#include<DirectXMath.h>
#include "System/Model.h"
#include <memory>
#include "Character/character.h"

class Collision
{
public:
    static bool IntersectSphereVSphere(
        const DirectX::XMFLOAT3& positionA, float radiusA,
        const DirectX::XMFLOAT3& positionB, float radiusB,
        DirectX::XMFLOAT3& outPositionB);

    static bool IntersectCylinderVsCylinder(
        const DirectX::XMFLOAT3& positionA, float radiusA, float heightA,
        const DirectX::XMFLOAT3& positionB, float radiusB, float heightB,
        DirectX::XMFLOAT3& outPositionB);

    static bool IntersectSphereVsCylinder(
        const DirectX::XMFLOAT3& spherePosition, const DirectX::XMFLOAT3& sphereDirection,float sphereRadius,
        const DirectX::XMFLOAT3& cylinderPosition, float cylinderRadius, float cylinderHeight,
        DirectX::XMFLOAT3& outCylinderPosition);

    static bool RayCast(
        const DirectX::XMFLOAT3& start,
        const DirectX::XMFLOAT3& end,
        const DirectX::XMFLOAT4X4& worldTransform,
        const Model* model,
        DirectX::XMFLOAT3& hitPosition,
        DirectX::XMFLOAT3& hitNormal);

    static bool RayIntersectsSphere(
        const DirectX::XMFLOAT3& rayStart,
        const DirectX::XMFLOAT3& rayDir,   // ïKê{ normalize
        const DirectX::XMFLOAT3& sphereCenter,
        float sphereRadius,
        float& outDistance);

    static bool IntersectAABBvsAABB(
        const DirectX::XMFLOAT3& centreA, const DirectX::XMFLOAT3& extendA,
        const DirectX::XMFLOAT3& centreB, const DirectX::XMFLOAT3& extendB,
        DirectX::XMFLOAT3& outPositionB);

    static bool IntersectOBBvsOBB(
        const DirectX::XMFLOAT3& centreA,
        const DirectX::XMFLOAT3& extendA,
        float angleA,
        const DirectX::XMFLOAT3& centreB,
        const DirectX::XMFLOAT3& extendB,
        float angleB,
        DirectX::XMFLOAT3& outPositionB);

    static bool IntersectCapsuleVsCapsule(
        const DirectX::XMFLOAT3& startA,
        const DirectX::XMFLOAT3& endA,
        float radiusA,
        const DirectX::XMFLOAT3& startB,
        const DirectX::XMFLOAT3& endB,
        float radiusB,
        DirectX::XMFLOAT3& outPositionB,
        DirectX::XMFLOAT3* outImpactPosition = nullptr,
        DirectX::XMFLOAT3* outImpactDirection = nullptr);

    static void ClosestPointsOnSegments(
        const DirectX::XMFLOAT3& startA,
        const DirectX::XMFLOAT3& endA,
        const DirectX::XMFLOAT3& startB,
        const DirectX::XMFLOAT3& endB,
        DirectX::XMFLOAT3& outPointA,
        DirectX::XMFLOAT3& outPointB);
private:

};

