#pragma once
#include <DirectXMath.h>
#include <vector>
#include <functional>
#include <optional>

enum class CameraKeyMode
{
    Blend,
    Cut,
    Orbit
};

struct CutsceneCameraKey
{
    float time = 0.0f;

    DirectX::XMFLOAT3 eye{};
    DirectX::XMFLOAT3 focus{};

    float fov = 60.0f; // Degrees

    CameraKeyMode mode = CameraKeyMode::Blend;

    DirectX::XMFLOAT3 orbitCenter{};
    float orbitDegrees = 0.0f;
};

struct CutsceneActorKey
{
    float time = 0.0f;

    DirectX::XMFLOAT3 position{};
    float yaw = 0.0f; // Radians
};

struct CutsceneActorTrack
{
    std::vector<CutsceneActorKey> keys;

    // ›’ŒvŽZŒã“I Transform “…—p“žŽw’è Actor
    std::function<void(const DirectX::XMFLOAT3&, float)> apply;
};

struct CutsceneEvent
{
    float time = 0.0f;
    std::function<void()> callback;
};

struct CutsceneData
{
    float duration = 0.0f;

    std::vector<CutsceneCameraKey> cameraKeys;
    std::vector<CutsceneActorTrack> actorTracks;
    std::vector<CutsceneEvent> events;
};

class CutsceneDirector
{
public:
    void Start(CutsceneData data);
    void Stop();

    // –{›ê”d•úŠ®•LŽž•Ô‰ñ true
    bool Update(float elapsedTime);

    bool IsPlaying() const { return m_playing; }

    float GetTime() const { return m_time; }
    float GetDuration() const { return m_data.duration; }

    const std::vector<CutsceneCameraKey>& GetCameraKeys() const { return m_data.cameraKeys; }
    std::optional<CutsceneCameraKey> SampleCamera(float time) const;
    static void ApplyCamera(const CutsceneCameraKey& pose);
    CutsceneCameraKey SetCameraKey(CutsceneCameraKey key);
    DirectX::XMFLOAT3 GetOrbitEndEye(const CutsceneCameraKey& key) const;

private:
    void ApplyTracks();
    void ProcessEvents();

    CutsceneData m_data;

    float m_time = 0.0f;
    size_t m_nextEvent = 0;

    bool m_playing = false;
};