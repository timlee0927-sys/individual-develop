#include "cameracontroller.h"
#include "camera.h"

#include <algorithm>
#include <cmath>

#include "System/Input.h"
#include "System/MouseInput.h"
#include "System/Graphics.h"

#include "Collision/Collision.h"
#include "Collision/spherecast.h"
#include "Scene/stage.h"
#include "Player/player.h"
#include "Boss/Boss.h"

#include <imgui.h>

namespace
{
    constexpr float CameraFov = DirectX::XM_PI / 3.0f;

    float WrapAngle(float value)
    {
        return std::atan2(std::sin(value), std::cos(value));
    }

    float DampFactor(float sharpness, float elapsedTime)
    {
        return 1.0f - std::exp(-(std::max)(sharpness, 0.0f) * elapsedTime);
    }

    DirectX::XMVECTOR ViewRotation(DirectX::FXMVECTOR eye, DirectX::FXMVECTOR focus)
    {
        DirectX::XMVECTOR direction = DirectX::XMVector3Normalize(
                DirectX::XMVectorSubtract(focus, eye));
        DirectX::XMVECTOR up = DirectX::XMVectorSet(0, 1, 0, 0);
        if (std::fabs(DirectX::XMVectorGetX(DirectX::XMVector3Dot(direction, up))) > 0.9999f)
            up = DirectX::XMVectorSet(0, 0, 1, 0);
        const DirectX::XMMATRIX view = DirectX::XMMatrixLookToLH(DirectX::XMVectorZero(), direction, up);
        return DirectX::XMQuaternionNormalize(XMQuaternionRotationMatrix(XMMatrixTranspose(view)));
    }
}

void CameraController::Initialize()
{
    normalSetting.charPos = { 0, 0.752, 0 };
    normalSetting.camYaw = normalSetting.camYawSmoothed = -1.57f;
    normalSetting.upOffset = -2.0f;
    normalSetting.camPitch = normalSetting.camPitchSmoothed = DirectX::XMConvertToRadians(normalSetting.upOffset);
    normalSetting.distance = normalSetting.currentDistance = 2.6f;
    normalSetting.sideOffset = normalSetting.targetOffset = 0.0f;
    normalSetting.height = 1.0f;
    normalSetting.rotateSpeed = DirectX::XMConvertToRadians(2.0f);
    normalSetting.smoothFactor = 100.0f;
    normalSetting.hasRenderedView = false;

    m_lockSettings = LockOnSettings{};

    lockOnParms.lockOn = lockOnParms.hasLockTarget = lockOnParms.targetUpdated = false;
    lockOnParms.lockPitchAtAcquire = normalSetting.camPitch;
    lockOnParms.lockDistanceAtAcquire = normalSetting.distance;
    lockOnParms.lockRadius = 2.2f;
    lockOnParms.requiredLockDistance = m_lockSettings.minDistance;
    lockOnParms.lockPoint = lockOnParms.smoothedLockPoint = { 0, 0, 0 };
    transition = CameraTransition{};
    cameraShake = CameraShake{};
    cameraPenetration = CameraPenetration{};
    cameraPenetration.currentCameraDistance = normalSetting.distance;
    fovKick = Fovkick{};

    m_externalControl = false;
    executionCamera = ExecutionCamera{};
}

void CameraController::AddInput(float yaw, float pitch)
{
    if (lockOnParms.lockOn) return;
    normalSetting.camYaw = WrapAngle(normalSetting.camYaw + yaw * normalSetting.rotateSpeed);
    if (pitch != 0.0f)
        normalSetting.upOffset = std::clamp(normalSetting.upOffset + DirectX::XMConvertToDegrees(pitch * normalSetting.rotateSpeed), -60.0f, 60.0f);
}

void CameraController::SetCameraFactor(float centrePos, float distance, float height,
    float sideOffset, float upOffset)
{
    normalSetting.targetOffset = centrePos;
    normalSetting.distance = (std::max)(distance, 0.1f);
    normalSetting.height = height;
    normalSetting.sideOffset = sideOffset;
    normalSetting.upOffset = std::clamp(upOffset, -30.0f, 30.0f);
}

void CameraController::SetLockTarget(const DirectX::XMFLOAT3& position, float framingRadius)
{
    lockOnParms.lockPoint = position;
    lockOnParms.lockRadius = (std::max)(framingRadius, 0.1f);
    lockOnParms.hasLockTarget = lockOnParms.targetUpdated = true;
}

void CameraController::ClearLockTarget()
{
    SetLockOn(false);
    lockOnParms.hasLockTarget = lockOnParms.targetUpdated = false;
}

float CameraController::TargetDistance() const
{
    DirectX::XMVECTOR pivot = DirectX::XMVectorAdd(DirectX::XMLoadFloat3(&normalSetting.charPos),
            DirectX::XMVectorSet(0.0f, normalSetting.height, 0.0f, 0.0f));

    return DirectX::XMVectorGetX(DirectX::XMVector3Length(DirectX::XMVectorSubtract(
                DirectX::XMLoadFloat3(&lockOnParms.lockPoint),pivot)));
}

void CameraController::SetLockOn(bool enabled)
{
    if (enabled == lockOnParms.lockOn) return;
    if (enabled)
    {
        if (!lockOnParms.hasLockTarget || !lockOnParms.targetUpdated ||
            TargetDistance() > (std::max)(m_lockSettings.acquireDistance, 0.0f)) return;
        lockOnParms.smoothedLockPoint = lockOnParms.lockPoint;
        SyncFreeViewAngles();
        lockOnParms.lockPitchAtAcquire = normalSetting.camPitchSmoothed;

        const DirectX::XMVECTOR pivot =DirectX::XMVectorAdd(
                DirectX::XMLoadFloat3(&normalSetting.charPos),
                DirectX::XMVectorSet(0.0f, normalSetting.height, 0.0f, 0.0f));
        const DirectX::XMVECTOR focus = DirectX::XMVectorLerp(pivot, DirectX::XMLoadFloat3(&lockOnParms.lockPoint),
            std::clamp(m_lockSettings.targetWeight, 0.0f, 1.0f));
        lockOnParms.lockDistanceAtAcquire = (std::max)(DirectX::XMVectorGetX(DirectX::XMVector3Length(
                        DirectX::XMVectorSubtract(focus,
                            DirectX::XMLoadFloat3(&Camera::Instance().GetEye())))),0.1f);
        CaptureTransition();
        lockOnParms.lockOn = true;
    }
    else
    {
        lockOnParms.lockOn = false;
        if (normalSetting.hasRenderedView) SyncFreeViewAngles();
        CaptureTransition();
    }
}

void CameraController::SyncFreeViewAngles()
{
    const Camera& camera = Camera::Instance();
    DirectX::XMVECTOR direction = DirectX::XMVectorSubtract(
            DirectX::XMLoadFloat3(&camera.GetFocus()),
            DirectX::XMLoadFloat3(&camera.GetEye()));
    if (DirectX::XMVectorGetX(DirectX::XMVector3LengthSq(direction)) < 0.000001f) return;
    direction = DirectX::XMVector3Normalize(direction);
    DirectX::XMFLOAT3 front;
    DirectX::XMStoreFloat3(&front, direction);
    normalSetting.camYaw = normalSetting.camYawSmoothed = WrapAngle(std::atan2(front.x, front.z) - DirectX::XMConvertToRadians(normalSetting.sideOffset));
    normalSetting.camPitch = normalSetting.camPitchSmoothed = std::asin(std::clamp(front.y, -0.9999f, 0.9999f));
    normalSetting.upOffset = DirectX::XMConvertToDegrees(normalSetting.camPitch);
}

void CameraController::SyncFromCamera()
{
    SyncFreeViewAngles();
    lockOnParms.lockOn = lockOnParms.hasLockTarget = lockOnParms.targetUpdated = false;
    CaptureTransition();
}

void CameraController::CaptureTransition()
{
    const Camera& camera = Camera::Instance();

    transition.active = true;
    transition.primeGoal = true;
    transition.elapsed = 0.0f;
    transition.duration = std::clamp(
        m_lockSettings.transitionSeconds, 0.05f, 2.0f);

    transition.fromEye = camera.GetEye();
    transition.fromFocus = camera.GetFocus();
    transition.playerOrigin = normalSetting.charPos;

    const DirectX::XMVECTOR pivot = DirectX::XMVectorAdd(
        DirectX::XMLoadFloat3(&normalSetting.charPos),DirectX::XMVectorSet(0.0f, normalSetting.height, 0.0f, 0.0f));

    cameraPenetration.currentCameraDistance =
        DirectX::XMVectorGetX(DirectX::XMVector3Length(
            DirectX::XMVectorSubtract(
                DirectX::XMLoadFloat3(&transition.fromEye), pivot)));
}

void CameraController::ApplyTransition(float elapsedTime, DirectX::XMFLOAT3& eye,
    DirectX::XMFLOAT3& focus)
{
    if (!transition.active) return;

    // Player の中心
    const DirectX::XMVECTOR pivot = DirectX::XMVectorAdd(
        DirectX::XMLoadFloat3(&normalSetting.charPos),
        DirectX::XMVectorSet(0.0f, normalSetting.height, 0.0f, 0.0f));

    // Player の移動時は、開始位置から Camera を追従させる
    const DirectX::XMVECTOR playerDelta = DirectX::XMVectorSubtract(
        DirectX::XMLoadFloat3(&normalSetting.charPos),
        DirectX::XMLoadFloat3(&transition.playerOrigin));

    const DirectX::XMVECTOR fromEye = DirectX::XMVectorAdd(
        DirectX::XMLoadFloat3(&transition.fromEye), playerDelta);

    const DirectX::XMVECTOR fromFocus = DirectX::XMVectorAdd(
        DirectX::XMLoadFloat3(&transition.fromFocus), playerDelta);

    const DirectX::XMVECTOR goalEye = DirectX::XMLoadFloat3(&eye);
    const DirectX::XMVECTOR goalFocus = DirectX::XMLoadFloat3(&focus);

    // Player に対する Camera の相対位置
    DirectX::XMFLOAT3 start, goal;
    DirectX::XMStoreFloat3(&start,DirectX::XMVectorSubtract(fromEye, pivot));
    DirectX::XMStoreFloat3(&goal,DirectX::XMVectorSubtract(goalEye, pivot));

    // 水平方向の回転角
    const float startYaw = std::atan2(start.x, start.z);
    const float goalYaw = std::atan2(goal.x, goal.z);
    const float yawDelta = WrapAngle(goalYaw - startYaw);

    // 回転角に応じて最短の Transition 時間を決める
    if (transition.primeGoal)
    {
        const float maxRate = DirectX::XMConvertToRadians(
            (std::max)(m_lockSettings.maxYawDegreesPerSecond, 1.0f));

        transition.duration = (std::max)(transition.duration,
            std::fabs(yawDelta) * 1.875f / maxRate);

        transition.primeGoal = false;
    }

    // Transition 時間
    transition.elapsed = (std::min)(transition.elapsed + elapsedTime,transition.duration);

    const float t = transition.elapsed / transition.duration;

    // SmootherStep
    const float blend = t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);

    // Camera の水平距離
    const float startRadius = std::sqrt(start.x * start.x + start.z * start.z);
    const float goalRadius = std::sqrt(goal.x * goal.x + goal.z * goal.z);
    const float radius = startRadius + (goalRadius - startRadius) * blend;

    // Player を中心に回転
    const float yaw = startYaw + yawDelta * blend;
    // 高さを平滑化
    const float height = start.y + (goal.y - start.y) * blend;

    const DirectX::XMVECTOR resultEye = DirectX::XMVectorAdd(pivot, 
        DirectX::XMVectorSet(
            std::sin(yaw) * radius,
            height,
            std::cos(yaw) * radius,
            0.0f));

    // Focus を滑らかに移動
    const DirectX::XMVECTOR resultFocus = DirectX::XMVectorLerp(fromFocus, goalFocus, blend);

    DirectX::XMStoreFloat3(&eye, resultEye);
    DirectX::XMStoreFloat3(&focus, resultFocus);

    if (t >= 1.0f)
        transition.active = false;
}

float CameraController::CalculateFramingDistance(DirectX::FXMVECTOR focus,
    DirectX::FXMVECTOR forward, DirectX::FXMVECTOR playerPivot, float aspect) const
{
    const DirectX::XMVECTOR right = DirectX::XMVector3Normalize(DirectX::XMVector3Cross(DirectX::XMVectorSet(0, 1, 0, 0), forward));
    const DirectX::XMVECTOR up = DirectX::XMVector3Cross(forward, right);
    const float fill = std::clamp(m_lockSettings.framingFill, 0.2f, 0.95f);
    const float tanV = std::tan(CameraFov * 0.5f) * fill;
    const float tanH = tanV * (std::max)(aspect, 0.1f);
    float required = (std::max)(m_lockSettings.minDistance, 0.1f);

    auto fitSphere = [&](DirectX::FXMVECTOR center, float radius)
        {
            const DirectX::XMVECTOR relative = DirectX::XMVectorSubtract(center, focus);
            const float x = DirectX::XMVectorGetX(DirectX::XMVector3Dot(relative, right));
            const float y = DirectX::XMVectorGetX(DirectX::XMVector3Dot(relative, up));
            const float z = DirectX::XMVectorGetX(DirectX::XMVector3Dot(relative, forward));
            radius = (std::max)(radius, 0.1f);
            required = (std::max)(required, (std::fabs(x) + radius * std::sqrt(1.0f + tanH * tanH)) / tanH - z);
            required = (std::max)(required, (std::fabs(y) + radius * std::sqrt(1.0f + tanV * tanV)) / tanV - z);
            required = (std::max)(required, radius + 0.15f - z);
        };
    fitSphere(playerPivot, m_lockSettings.playerRadius);
    fitSphere(XMLoadFloat3(&lockOnParms.smoothedLockPoint), lockOnParms.lockRadius);
    return required;
}

void CameraController::Update(float elapsedTime)
{
    if (m_externalControl)
        return;

    if (executionCamera.active)
    {
        UpdateExecutionCamera(elapsedTime);
        return;
    }
    const bool freshTarget = lockOnParms.targetUpdated;
    lockOnParms.targetUpdated = false;
    if (!freshTarget) lockOnParms.hasLockTarget = false;

    const float releaseDistance = 
        (std::max)(m_lockSettings.releaseDistance, m_lockSettings.acquireDistance);
    if (lockOnParms.lockOn && (!lockOnParms.hasLockTarget || TargetDistance() > releaseDistance)) SetLockOn(false);

    DirectX::XMVECTOR pivot = DirectX::XMVectorAdd(
            DirectX::XMLoadFloat3(&normalSetting.charPos),
            DirectX::XMVectorSet(0.0f, normalSetting.height, 0.0f, 0.0f));

    if (freshTarget && lockOnParms.lockOn)
        DirectX::XMStoreFloat3(&lockOnParms.smoothedLockPoint,DirectX::XMVectorLerp(
                DirectX::XMLoadFloat3(&lockOnParms.smoothedLockPoint),
                DirectX::XMLoadFloat3(&lockOnParms.lockPoint),
                DampFactor(m_lockSettings.targetSharpness, elapsedTime)));

    float angleSharpness = normalSetting.smoothFactor;
    if (lockOnParms.lockOn)
    {
        DirectX::XMFLOAT3 delta;
        DirectX::XMStoreFloat3(&delta,DirectX::XMVectorSubtract(DirectX::XMLoadFloat3(&lockOnParms.smoothedLockPoint),pivot));

        if (delta.x * delta.x + delta.z * delta.z > 0.0001f)
            normalSetting.camYaw = WrapAngle(std::atan2(delta.x, delta.z) - DirectX::XMConvertToRadians(normalSetting.sideOffset));
        normalSetting.camPitch = m_lockSettings.preservePitchOnLock ? lockOnParms.lockPitchAtAcquire
            : DirectX::XMConvertToRadians(std::clamp(m_lockSettings.pitchDegrees, -60.0f, 60.0f));
        angleSharpness = m_lockSettings.yawSharpness;
    }
    else
    {
        GamePad& pad = Input::Instance().GetGamePad();
        normalSetting.camYaw = WrapAngle(normalSetting.camYaw + pad.GetAxisRX() * DirectX::XMConvertToRadians(180.0f) * elapsedTime);
        if (std::fabs(pad.GetAxisRY()) > 0.0001f)
            normalSetting.upOffset = std::clamp(normalSetting.upOffset + pad.GetAxisRY() * 90.0f * elapsedTime, -30.0f, 10.0f);
        normalSetting.camPitch = DirectX::XMConvertToRadians(normalSetting.upOffset);
    }

    const bool primeGoal = transition.active && transition.primeGoal;
    if (primeGoal)
    {
        normalSetting.camYawSmoothed = normalSetting.camYaw;
        normalSetting.camPitchSmoothed = normalSetting.camPitch;
    }
    else
    {
        const float angleFactor = DampFactor(angleSharpness, elapsedTime);
        float yawStep = WrapAngle(normalSetting.camYaw - normalSetting.camYawSmoothed) * angleFactor;
        if (lockOnParms.lockOn)
        {
            const float maxStep = DirectX::XMConvertToRadians((std::max)(m_lockSettings.maxYawDegreesPerSecond, 1.0f)) * elapsedTime;
            yawStep = std::clamp(yawStep, -maxStep, maxStep);
        }
        normalSetting.camYawSmoothed = WrapAngle(normalSetting.camYawSmoothed + yawStep);
        normalSetting.camPitchSmoothed += (normalSetting.camPitch - normalSetting.camPitchSmoothed) * angleFactor;
    }

    const float yaw = normalSetting.camYawSmoothed + DirectX::XMConvertToRadians(normalSetting.sideOffset);
    const float pitch = normalSetting.camPitchSmoothed;
    const DirectX::XMVECTOR forward = DirectX::XMVectorSet(std::cos(pitch) * std::sin(yaw),
        std::sin(pitch), std::cos(pitch) * std::cos(yaw), 0);
    const DirectX::XMVECTOR right = DirectX::XMVector3Normalize(DirectX::XMVector3Cross(DirectX::XMVectorSet(0, 1, 0, 0), forward));
    const DirectX::XMVECTOR focus =lockOnParms.lockOn? DirectX::XMVectorLerp(pivot,
            DirectX::XMLoadFloat3(&lockOnParms.smoothedLockPoint),
            std::clamp(m_lockSettings.targetWeight, 0.0f, 1.0f))
            : DirectX::XMVectorSubtract(pivot,DirectX::XMVectorScale(right, normalSetting.targetOffset));

    Graphics& graphics = Graphics::Instance();
    const float width = (std::max)(static_cast<float>(graphics.GetScreenWidth()), 1.0f);
    const float height = (std::max)(static_cast<float>(graphics.GetScreenHeight()), 1.0f);
    const float aspect = width / height;
    float desiredDistance = normalSetting.distance;
    if (lockOnParms.lockOn)
    {
        const float minimum = (std::max)(m_lockSettings.minDistance, 0.1f);
        const float maximum = (std::max)(m_lockSettings.maxDistance, minimum);
        lockOnParms.requiredLockDistance = m_lockSettings.autoFraming
            ? CalculateFramingDistance(focus, forward, pivot, aspect) : lockOnParms.lockDistanceAtAcquire;
        desiredDistance = std::clamp(lockOnParms.requiredLockDistance, m_lockSettings.autoFraming ? minimum : 0.1f, maximum);
    }
    else lockOnParms.requiredLockDistance = m_lockSettings.minDistance;

    if (primeGoal) normalSetting.currentDistance = desiredDistance;
    else
    {
        const float sharpness = lockOnParms.lockOn
            ? (desiredDistance > normalSetting.currentDistance ? m_lockSettings.zoomOutSharpness : m_lockSettings.zoomInSharpness)
            : normalSetting.smoothFactor;
        normalSetting.currentDistance += (desiredDistance - normalSetting.currentDistance) * DampFactor(sharpness, elapsedTime);
    }

    DirectX::XMFLOAT3 eyeF, focusF;
    DirectX::XMStoreFloat3(&eyeF,DirectX::XMVectorSubtract(focus,DirectX::XMVectorScale(forward, normalSetting.currentDistance)));
    DirectX::XMStoreFloat3(&focusF, focus);
    const bool transitioning = transition.active;
    ApplyTransition(elapsedTime, eyeF, focusF);
    CameraShakeUpdate(elapsedTime, eyeF, focusF);
    CameraAntiClipping(elapsedTime, pivot, eyeF, focusF, lockOnParms.lockOn || transitioning);

    const float viewX = focusF.x - eyeF.x;
    const float viewZ = focusF.z - eyeF.z;
    if (viewX * viewX + viewZ * viewZ < 0.000001f)
    {
        focusF.x = eyeF.x + std::sin(yaw) * 0.01f;
        focusF.z = eyeF.z + std::cos(yaw) * 0.01f;
    }
    Camera::Instance().SetLookAt(eyeF, focusF, { 0, 1, 0 });

    const float weight = fovKick.remaining / fovKick.duration;
    const float fov = CameraFov + fovKick.deltaRadians * weight * weight;
    fovKick.remaining =(std::max)(0.0f, fovKick.remaining - elapsedTime);
    Camera::Instance().SetPerspectiveFov(fov, aspect, 0.1f, 1000.0f);
    normalSetting.hasRenderedView = true;
}

void CameraController::PlayCameraShake(float intensity, float duration)
{
    if (duration <= 0.0f)
    {
        cameraShake = CameraShake{};
        return;
    }
    cameraShake.shakeIntensity = (std::max)(intensity, 0.0f);
    cameraShake.shakeTimer = cameraShake.shakeTotalDuration = duration;
}

void CameraController::CameraShakeUpdate(float elapsedTime, DirectX::XMFLOAT3& eye,
    DirectX::XMFLOAT3& focus)
{
    if (cameraShake.shakeTimer <= 0.0f || cameraShake.shakeTotalDuration <= 0.0f) return;
    cameraShake.shakeTimer = (std::max)(cameraShake.shakeTimer - elapsedTime, 0.0f);
    const float intensity = cameraShake.shakeIntensity * cameraShake.shakeTimer / cameraShake.shakeTotalDuration;
    auto noise = [intensity]() { return (static_cast<float>(std::rand()) / RAND_MAX * 2.0f - 1.0f) * intensity; };
    const DirectX::XMFLOAT3 offset = { noise(), noise(), noise() };
    eye.x += offset.x; eye.y += offset.y; eye.z += offset.z;
    focus.x += offset.x; focus.y += offset.y; focus.z += offset.z;
}

void CameraController::PlayFovKick(float deltaDegrees, float seconds)
{
    fovKick.deltaRadians = DirectX::XMConvertToRadians(deltaDegrees);
    fovKick.duration = (std::max)(seconds, 0.001f);
    fovKick.remaining = fovKick.duration;
}

// 壁へのめり込みを防ぐ
void CameraController::CameraAntiClipping(float elapsedTime, DirectX::FXMVECTOR pivot,
    DirectX::XMFLOAT3& eye, DirectX::XMFLOAT3& focus, bool keepFocus)
{
    DirectX::XMVECTOR desiredEye = DirectX::XMLoadFloat3(&eye);
    DirectX::XMVECTOR desiredFocus = DirectX::XMLoadFloat3(&focus);
    DirectX::XMVECTOR viewOffset = DirectX::XMVectorSubtract(desiredFocus, desiredEye);
    DirectX::XMVECTOR toEye = DirectX::XMVectorSubtract(desiredEye, pivot);
    float desiredDistance = DirectX::XMVectorGetX(DirectX::XMVector3Length(toEye));
    if (desiredDistance <= 0.0001f) return;

    DirectX::XMVECTOR direction = DirectX::XMVectorScale(toEye, 1.0f / desiredDistance);

    DirectX::XMFLOAT3 pivotF; DirectX::XMStoreFloat3(&pivotF, pivot);
    DirectX::XMFLOAT3 directionF; DirectX::XMStoreFloat3(&directionF, direction);

    float safeDistance = desiredDistance;

    DirectX::XMFLOAT3 hitPosition{}, hitNormal{};
    bool blocked = Spherecast::Instance().SphereCast(pivotF, directionF, cameraPenetration.cameraRadius, safeDistance, hitPosition, hitNormal, 0x00000001u);
    safeDistance = blocked ? (std::max)(safeDistance - cameraPenetration.cameraWallOffset, 0.0f) : safeDistance;

    cameraPenetration.currentCameraDistance =
        (safeDistance < cameraPenetration.currentCameraDistance) ? safeDistance
        : cameraPenetration.currentCameraDistance +
        (safeDistance - cameraPenetration.currentCameraDistance) *
        DampFactor(cameraPenetration.cameraRecoverSpeed, elapsedTime);

    // 安全距離を超えない
    cameraPenetration.currentCameraDistance =
        std::clamp(cameraPenetration.currentCameraDistance, 0.0f, safeDistance);

    // 最終的なカメラ位置
    DirectX::XMVECTOR safeEye = DirectX::XMVectorAdd(pivot,
        DirectX::XMVectorScale(direction, cameraPenetration.currentCameraDistance));

    DirectX::XMStoreFloat3(&eye, safeEye);
    DirectX::XMStoreFloat3(&focus, keepFocus ? desiredFocus
        : DirectX::XMVectorAdd(safeEye, viewOffset));
}

void CameraController::BeginExecutionCamera(const DirectX::XMFLOAT3& playerPos,
    const DirectX::XMFLOAT3& bossPos)
{
    if (m_externalControl || executionCamera.active)
        return;

    const float dx = bossPos.x - playerPos.x;
    const float dz = bossPos.z - playerPos.z;

    const float length = std::sqrt(dx * dx + dz * dz);

    if (length < 0.001f)
        return;


    auto& ec = executionCamera;
    ec.active = true;
    ec.elapsed = 0.0f;

    ec.fromEye = Camera::Instance().GetEye();
    ec.fromFocus = Camera::Instance().GetFocus();

    // Player -> Boss
    ec.forward = {
        dx / length,
        0.0f,
        dz / length
    };

    // 側面方向
    ec.right = {
        ec.forward.z,
        0.0f,
        -ec.forward.x
    };

    ec.active = true;
    ec.elapsed = 0.0f;
}

void CameraController::UpdateExecutionCamera(float elapsedTime)
{

    auto& ec = executionCamera;

    ec.elapsed += elapsedTime;

    const auto player = Player::Instance().GetPosition();
    const auto weakPoint = Boss::Instance().GetStunPoint();

    // Player と Boss の弱点の中間に向ける
    DirectX::XMFLOAT3 targetFocus = {
        player.x * 0.4f + weakPoint.x * 0.6f,

        (player.y + 1.2f) * 0.4f +
        weakPoint.y * 0.6f,

        player.z * 0.4f + weakPoint.z * 0.6f
    };

    // Camera を両者の側面後方に配置
    DirectX::XMFLOAT3 targetEye = {
        targetFocus.x
            - ec.forward.x * ec.backOffset
            + ec.right.x * ec.sideOffset,

        targetFocus.y + ec.heightOffset,

        targetFocus.z
            - ec.forward.z * ec.backOffset
            + ec.right.z * ec.sideOffset
    };

    // 滑らかに切り替える
    float t = (std::clamp)(ec.elapsed / (std::max)(ec.blendDuration, 0.001f),0.0f,1.0f);

    t = t * t * (3.0f - 2.0f * t);

    auto Lerp3 = [](const DirectX::XMFLOAT3& a, const DirectX::XMFLOAT3& b, float t) -> DirectX::XMFLOAT3
        {
            return {
                a.x + (b.x - a.x) * t,
                a.y + (b.y - a.y) * t,
                a.z + (b.z - a.z) * t
            };
        };

    DirectX::XMFLOAT3 eye = Lerp3(ec.fromEye, targetEye, t);
    DirectX::XMFLOAT3 focus = Lerp3(ec.fromFocus, targetFocus, t);

    CameraShakeUpdate(elapsedTime, eye, focus);

    // 従来の壁へのめり込み防止処理を使う
    const DirectX::XMVECTOR pivot = DirectX::XMVectorAdd(XMLoadFloat3(&player), DirectX::XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f));

    CameraAntiClipping(elapsedTime,pivot,eye,focus,true);

    Camera::Instance().SetLookAt(eye, focus, { 0, 1, 0 });

    auto& graphics = Graphics::Instance();

    const float aspect =
        static_cast<float>(graphics.GetScreenWidth()) /
        (std::max)(1.0f,static_cast<float>(graphics.GetScreenHeight()));

    const float weight = fovKick.remaining / fovKick.duration;
    const float fov = CameraFov + fovKick.deltaRadians * weight * weight;
    fovKick.remaining = (std::max)(0.0f, fovKick.remaining - elapsedTime);
    Camera::Instance().SetPerspectiveFov(fov,aspect,0.1f,1000.0f);
}

void CameraController::EndExecutionCamera()
{
    if (!executionCamera.active)
        return;

    executionCamera.active = false;

    normalSetting.charPos = Player::Instance().GetPosition();

    CaptureTransition();

    transition.duration = 0.45f;
}

void CameraController::ResumeFromCutscene(float playerYaw)
{
    // Cutscene の最後のフレームのカメラ位置を維持
    lockOnParms.lockOn = false;
    lockOnParms.hasLockTarget = false;
    lockOnParms.targetUpdated = false;

    CaptureTransition();

    // 次の目標位置は Player の背後
    normalSetting.camYaw = normalSetting.camYawSmoothed = WrapAngle(playerYaw);

    normalSetting.upOffset = -8.0f;
    normalSetting.camPitch = normalSetting.camPitchSmoothed =
        DirectX::XMConvertToRadians(normalSetting.upOffset);

    m_externalControl = false;
}

void CameraController::DrawDebugGUI()
{
    
    ImGui::Text("Rig distance: %.2f / needed: %.2f", normalSetting.currentDistance, lockOnParms.requiredLockDistance);
    ImGui::DragFloat("Centre", &normalSetting.targetOffset, 0.05f, -2.0f, 2.0f);
    ImGui::DragFloat("distance", &normalSetting.distance, 0.05f, 0.5f, 15.0f);
    ImGui::DragFloat("camYaw", &normalSetting.camYaw, 0.01f, -180.0f, 180.0f);
    ImGui::DragFloat("side yaw", &normalSetting.sideOffset, 1.0f, -180.0f, 180.0f);
    ImGui::DragFloat("pitch", &normalSetting.upOffset, 1.0f, -60.0f, 60.0f);
    ImGui::DragFloat("height", &normalSetting.height, 0.05f, 0.1f, 5.0f);
    ImGui::DragFloat("smooth", &normalSetting.smoothFactor, 1.0f, 1.0f, 100.0f);
    ImGui::Separator();
    if (ImGui::TreeNode("Lock on"))
    {
        ImGui::Text("Camera lock-on: %s", lockOnParms.lockOn ? "ON" : "OFF");
        ImGui::Checkbox("Keep current lock pitch", &m_lockSettings.preservePitchOnLock);
        ImGui::Checkbox("Lock auto framing", &m_lockSettings.autoFraming);
        ImGui::DragFloat("Lock transition seconds", &m_lockSettings.transitionSeconds, 0.01f, 0.1f, 1.5f);
        ImGui::DragFloat("Lock acquire range", &m_lockSettings.acquireDistance, 0.1f, 1.0f, 50.0f);
        ImGui::DragFloat("Lock release range", &m_lockSettings.releaseDistance, 0.1f, 1.0f, 60.0f);
        ImGui::DragFloat("Lock min distance", &m_lockSettings.minDistance, 0.05f, 1.0f, 15.0f);
        ImGui::DragFloat("Lock max distance", &m_lockSettings.maxDistance, 0.05f, 1.0f, 30.0f);
        ImGui::DragFloat("Lock pitch", &m_lockSettings.pitchDegrees, 0.5f, -45.0f, 30.0f);
        ImGui::DragFloat("Lock target weight", &m_lockSettings.targetWeight, 0.01f, 0.1f, 0.8f);
        ImGui::DragFloat("Lock framing fill", &m_lockSettings.framingFill, 0.01f, 0.3f, 0.95f);
        ImGui::DragFloat("Lock turn sharpness", &m_lockSettings.yawSharpness, 0.2f, 1.0f, 30.0f);
        ImGui::DragFloat("Lock max turn speed", &m_lockSettings.maxYawDegreesPerSecond, 5.0f, 30.0f, 720.0f);
        if (ImGui::Button("Unlock camera")) SetLockOn(false);
        if (ImGui::Button("Reset camera")) Initialize();
        ImGui::TreePop();
    }
    if (ImGui::TreeNode("executionCamera"))
    {
        ImGui::DragFloat("sideOffset", &executionCamera.sideOffset, 0.05f, 0.1f, 5.0f);
        ImGui::DragFloat("backOffset", &executionCamera.backOffset, 0.05f, 0.1f, 5.0f);
        ImGui::DragFloat("heightOffset", &executionCamera.heightOffset, 0.05f, 0.1f, 5.0f);
        ImGui::TreePop();
    }
}