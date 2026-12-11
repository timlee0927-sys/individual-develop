#pragma once
#include <DirectXMath.h>
#include <algorithm>
#include <cmath>
#include "Collision/Spherecast.h"
#include <functional>

class MovementComponent
{
public:
    struct MovementData
    {
        float moveVecX = 0.0f;
        float moveVecZ = 0.0f;
        DirectX::XMFLOAT3 velocity = { 0, 0, 0 };
        float maxMoveSpeed = 0.0f;
        float gravity = -0.5f;
        bool isGround = false;
        float acceleration = 20.0f;
        float friction = 15.0f;
        float airControl = 3.0f;
        float brakeRemaining = 0.0f;

        bool useTargetGroundVelocity = false;
    } MovementData;

    struct SphereCastFactor
    {
        float sphereRadius = 0.5f;
        float skinWidth = 0.01f;
        float stepOffset = 0.3f;
        float slopeLimit = 45.0f;
        uint32_t mask = 0xFFFFFFFF;
        bool debugRender = false;
    } sphereCastFactor;

   

public:
    void Move(float elapsedTime, float vx, float vz, float speed);
    void Turn(float elapsedTime, float& angleY, float vx, float vz, float speed);
    void Jump(float speed) { MovementData.velocity.y += speed; }
    void AddImpulse(const DirectX::XMFLOAT3& impulse);

    void BeginBraking(float seconds) { MovementData.brakeRemaining = (std::max)(seconds, 0.001f); }
    void CancelBraking() { MovementData.brakeRemaining = 0.0f; }

    void UpdateVelocity(float elapsedTime, DirectX::XMFLOAT3& rootMotion, DirectX::XMFLOAT3& position, std::function<void()> onLanding);
    void UpdateVerticalVelocity(float elapsedTime);
    void UpdateVerticalMove(float elapsedTime, DirectX::XMFLOAT3& position, std::function<void()> onLanding);
    void UpdateHorizontalVelocity(float elapsedTime);
    void UpdateHorizontalMove(float elapsedTime, DirectX::XMFLOAT3& rootMotion, DirectX::XMFLOAT3& position, std::function<void()> onLanding);

    void MoveAndSlide(DirectX::XMFLOAT3& position, const DirectX::XMFLOAT3& move, bool vertical, float elapsedTime, std::function<void()> onLanding);

    void StartKnockback(const DirectX::XMFLOAT3& direction,float horizontalSpeed, 
        float horizontalDistance,float upwardSpeed);

    float KnockbackDistanceProgress() const
    {
        if (!knockbackData.Started) return 0.0f;
        return knockbackData.TargetDistance > 0.0001f
            ? std::clamp(knockbackData.TravelledDistance / knockbackData.TargetDistance, 0.0f, 1.0f) : 1.0f;
    }
    bool HasKnockbackFinished() const { return knockbackData.Started && knockbackData.Remaining <= 0.0f; }

private:
    struct Knockback
    {
        DirectX::XMFLOAT3 FrameMove = {};
        float TargetDistance = 0.0f;
        float TravelledDistance = 0.0f;
        float Remaining = 0.0f;
        float Deceleration = 0.0f;

        bool Started = false;
        bool usedKnockbackThisFrame = false;
    }knockbackData;
};

