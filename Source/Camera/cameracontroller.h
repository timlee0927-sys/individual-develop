#pragma once
#include<DirectXMath.h>

class CameraController
{
public:
    struct LockOnSettings
    {
        bool preservePitchOnLock = false;
        bool autoFraming = true;
        float transitionSeconds = 1.0f;
        float acquireDistance = 15.0f; //鎖定最大距離
        float releaseDistance = 20.0f; //解除距離
        float minDistance = 1.0f;
        float maxDistance = 10.0f; //鏡頭距離上限
        float pitchDegrees = -10.0f; //固定鎖定俯角

        float targetWeight = 0.1f; //越大越靠近 Boss 鎖定點
        float framingFill = 0.7f; //越細越遠
        float yawSharpness = 2.0f; //追蹤方向反應
        float maxYawDegreesPerSecond = 540.0f; //轉速上限
        float playerRadius = 0.85f;
        float targetSharpness = 10.0f;
        float zoomOutSharpness = 12.0f;
        float zoomInSharpness = 4.0f;
    };

   
    void Initialize();
    void AddInput(float yaw, float pitch);
    void SetCharacter(const DirectX::XMFLOAT3& position) { normalSetting.charPos = position; }
    void SetCameraFactor(float centrePos, float distance, float height,
        float sideOffset = 0.0f, float upOffset = -20.0f);
    void Update(float elapsedTime);

    //lock on
    void SetLockTarget(const DirectX::XMFLOAT3& position, float framingRadius = 2.2f);
    void ClearLockTarget();
    void SetLockOn(bool enabled);
    bool IsLockOn() const { return lockOnParms.lockOn; }
    LockOnSettings& GetLockOnSettings() { return m_lockSettings; }

    void SyncFromCamera();

    void PlayCameraShake(float intensity = 0.2f, float duration = 0.15f);

    void PlayFovKick(float deltaDegrees, float seconds);

    void SetExternalControl(bool enabled) { m_externalControl = enabled; }

    void BeginExecutionCamera(const DirectX::XMFLOAT3& playerPos,const DirectX::XMFLOAT3& bossPos);
    void EndExecutionCamera();
    bool IsExecutionCameraActive() const{return executionCamera.active;}

    void ResumeFromCutscene(float playerYaw);

    void DrawDebugGUI();

private:
    CameraController() {};
    ~CameraController() {};

    void SyncFreeViewAngles();
    void CaptureTransition();
    void ApplyTransition(float elapsedTime, DirectX::XMFLOAT3& eye, DirectX::XMFLOAT3& focus);
    float TargetDistance() const;
    float CalculateFramingDistance(DirectX::FXMVECTOR focus,
        DirectX::FXMVECTOR forward, DirectX::FXMVECTOR playerPivot, float aspect) const;

    void CameraShakeUpdate(float elapsedTime,DirectX::XMFLOAT3& eye, DirectX::XMFLOAT3& focus);

    void CameraAntiClipping(float elapsedTime, DirectX::FXMVECTOR pivot,
        DirectX::XMFLOAT3& eye, DirectX::XMFLOAT3& focus, bool keepFocus);

    void UpdateExecutionCamera(float elapsedTime);

private:
    bool m_externalControl = false;

    struct NormalSetting
    {
        DirectX::XMFLOAT3 charPos = { 0, 0, 0 };
        float camYaw = 2.5f;
        float camPitch = 0.0f;
        float camYawSmoothed = 2.5f;
        float camPitchSmoothed = 0.0f;
        float distance = 2.6f;         // 鏡頭與角色距離,愈細愈近
        float currentDistance = 2.6f;
        float sideOffset = 0.0f;      // 角度偏移,0.0f在背後
        float upOffset = -2.0f;       // 上下角度
        float height = 1.0f;           // 鏡頭高度（接近頭部）
        float rotateSpeed = DirectX::XMConvertToRadians(2.0f);
        float smoothFactor = 100.0f;  // 鏡頭角度平滑,鏡頭轉動看起來更自然,愈小轉愈不平滑?
        float targetOffset = 0.0f;   //角色位置, 0在中間,負數左邊,
        bool hasRenderedView = false;
    }normalSetting;

    LockOnSettings m_lockSettings;

    struct LockOnParms
    {
        bool lockOn = false;
        bool hasLockTarget = false;
        bool targetUpdated = false;
        float lockPitchAtAcquire = 0.0f;
        float lockDistanceAtAcquire = 2.6f;
        float lockRadius = 2.2f;
        float requiredLockDistance = 3.5f;
        DirectX::XMFLOAT3 lockPoint = { 0, 0, 0 };
        DirectX::XMFLOAT3 smoothedLockPoint = { 0, 0, 0 };

    }lockOnParms;


    struct CameraTransition
    {
        bool active = false;
        bool primeGoal = false;
        float elapsed = 0.0f;
        float duration = 0.45f;
        DirectX::XMFLOAT3 fromEye = { 0, 0, 0 };
        DirectX::XMFLOAT3 fromFocus = { 0, 0, 0 };
        DirectX::XMFLOAT3 playerOrigin = { 0, 0, 0 };
       
    } transition;

    struct CameraShake
    {
        float shakeIntensity = 0.0f;
        float shakeTimer = 0.0f;
        float shakeTotalDuration = 0.0f;
    } cameraShake;

    struct CameraPenetration
    {
        float currentCameraDistance = 2.6f;
        float cameraRadius = 0.2f;
        float cameraRecoverSpeed = 8.0f;
        float cameraWallOffset = 0.03f;
    } cameraPenetration;

    struct Fovkick
    {
        float deltaRadians = 0.0f;
        float duration = 1.0f;
        float remaining = 0.0f;
    }fovKick;

    struct ExecutionCamera
    {
        bool active = false;

        float elapsed = 0.0f;
        float blendDuration = 0.30f;

        float sideOffset = -1.3f;
        float backOffset = 1.0f;
        float heightOffset = 0.8f;

        DirectX::XMFLOAT3 fromEye{};
        DirectX::XMFLOAT3 fromFocus{};

        // 處刑開始時記錄方向
        DirectX::XMFLOAT3 forward{};
        DirectX::XMFLOAT3 right{};
    } executionCamera;

public:
    static CameraController& Instance()
    {
        static CameraController cameraController;
        return cameraController;
    }

};

