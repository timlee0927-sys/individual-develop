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
        float acquireDistance = 15.0f; // ロック可能な最大距離
        float releaseDistance = 20.0f; // ロック解除距離
        float minDistance = 1.0f;
        float maxDistance = 10.0f; // カメラ距離の上限
        float pitchDegrees = -10.0f; // ロック中の固定俯角

        float targetWeight = 0.1f; // 値が大きいほど Boss のロック位置に近づく
        float framingFill = 0.7f; // 値が小さいほど遠くなる
        float yawSharpness = 2.0f; // 追跡方向への反応
        float maxYawDegreesPerSecond = 540.0f; // 回転速度の上限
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
        float distance = 2.6f;         // カメラとキャラクターの距離。値が小さいほど近い
        float currentDistance = 2.6f;
        float sideOffset = 0.0f;      // 角度オフセット。0.0f は真後ろ
        float upOffset = -2.0f;       // 上下角度
        float height = 1.0f;           // カメラの高さ（頭部に近い位置）
        float rotateSpeed = DirectX::XMConvertToRadians(2.0f);
        float smoothFactor = 100.0f;  // カメラ角度の平滑化。小さいほど回転がぎこちなくなる？
        float targetOffset = 0.0f;   // キャラクターの画面位置。0 は中央、負数は左側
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

        // 処刑開始時の向きを記録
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

