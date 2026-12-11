#include "CutScene.h"

#include "Camera/camera.h"
#include "System/Graphics.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
    float SmoothStep(float t)
    {
        t = std::clamp(t, 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    }

    DirectX::XMFLOAT3 LerpPosition(const DirectX::XMFLOAT3& a,const DirectX::XMFLOAT3& b,float t)
    {
        return {
            a.x + (b.x - a.x) * t,
            a.y + (b.y - a.y) * t,
            a.z + (b.z - a.z) * t
        };
    }

    float OrbitAngle(const DirectX::XMFLOAT3& eye, const DirectX::XMFLOAT3& center)
    {
        return std::atan2(eye.x - center.x, eye.z - center.z);
    }

    DirectX::XMFLOAT3 OrbitEye(const CutsceneCameraKey& from, const CutsceneCameraKey& to, float t)
    {
        const auto& center = to.orbitCenter;
        const float fromX = from.eye.x - center.x;
        const float fromZ = from.eye.z - center.z;
        const float toX = to.eye.x - center.x;
        const float toZ = to.eye.z - center.z;
        const float startRadius = std::sqrt(fromX * fromX + fromZ * fromZ);
        const float endRadius = std::sqrt(toX * toX + toZ * toZ);
        const float radius = startRadius + (endRadius - startRadius) * t;
        const float angle = OrbitAngle(from.eye, center)
            + DirectX::XMConvertToRadians(to.orbitDegrees) * t;

        return {
            center.x + std::sin(angle) * radius,
            from.eye.y + (to.eye.y - from.eye.y) * t,
            center.z + std::cos(angle) * radius
        };
    }

    void FitOrbitAngleToEndEye(const CutsceneCameraKey& from, CutsceneCameraKey& to)
    {
        if (to.mode != CameraKeyMode::Orbit)
            return;

        const auto& center = to.orbitCenter;
        if (to.eye.x == center.x && to.eye.z == center.z)
            return;

        const float degrees = DirectX::XMConvertToDegrees(
            OrbitAngle(to.eye, center) - OrbitAngle(from.eye, center));

        // Keep the turn closest to the authored angle, including its full revolutions.
        to.orbitDegrees += std::remainder(degrees - to.orbitDegrees, 360.0f);
    }

    float LerpYaw(float a, float b, float t)
    {
        // ç≈íZäpìxê˘Áz
        const float delta = std::atan2(std::sin(b - a),std::cos(b - a));

        return a + delta * t;
    }
}

void CutsceneDirector::Start(CutsceneData data)
{
    m_data = std::move(data);

    // à¬éûä‘îrèò
    std::sort(m_data.cameraKeys.begin(),
        m_data.cameraKeys.end(),
        [](const auto& a, const auto& b)
        {
            return a.time < b.time;
        });

    for (auto& track : m_data.actorTracks)
    {
        std::sort(track.keys.begin(), track.keys.end(),
            [](const auto& a, const auto& b)
            {
                return a.time < b.time;
            });
    }

    std::stable_sort(m_data.events.begin(),
        m_data.events.end(),
        [](const auto& a, const auto& b)
        {
            return a.time < b.time;
        });

    m_time = 0.0f;
    m_nextEvent = 0;
    m_playing = m_data.duration > 0.0f;

    if (m_playing)
    {
        ProcessEvents();
        ApplyTracks();
    }
}

void CutsceneDirector::Stop()
{
    if (!m_playing)
        return;

    m_playing = false;

    // ñhé~ Event çƒîÌÊ\·¢
    m_nextEvent = m_data.events.size();
}

bool CutsceneDirector::Update(float elapsedTime)
{
    if (!m_playing)
        return false;

    m_time = (std::min)(m_time + (std::max)(0.0f, elapsedTime),m_data.duration);

    ProcessEvents();
    ApplyTracks();

    if (m_time >= m_data.duration)
    {
        m_playing = false;
        return true;
    }

    return false;
}

void CutsceneDirector::ProcessEvents()
{
    while (m_nextEvent < m_data.events.size() &&
        m_data.events[m_nextEvent].time <= m_time)
    {
        auto& event = m_data.events[m_nextEvent++];

        if (event.callback)
            event.callback();
    }
}

std::optional<CutsceneCameraKey> CutsceneDirector::SampleCamera(float time) const
{
    const auto& keys = m_data.cameraKeys;
    if (keys.empty())
        return std::nullopt;

    if (time >= keys.back().time)
        return keys.back();

    const auto next = std::lower_bound(keys.begin(), keys.end(), time,
        [](const CutsceneCameraKey& key, float value) { return key.time < value; });

    if (next == keys.begin() || next->time == time)
        return *next;

    const auto& from = *(next - 1);
    const auto& to = *next;
    if (to.mode == CameraKeyMode::Cut)
        return from;

    const float duration = (std::max)(0.0001f, to.time - from.time);
    const float linear = std::clamp((time - from.time) / duration, 0.0f, 1.0f);
    const bool orbit = to.mode == CameraKeyMode::Orbit;
    const float t = orbit ? linear : SmoothStep(linear);

    return CutsceneCameraKey{
        time,
        orbit ? OrbitEye(from, to, t) : LerpPosition(from.eye, to.eye, t),
        LerpPosition(from.focus, to.focus, t),
        from.fov + (to.fov - from.fov) * t
    };
}


void CutsceneDirector::ApplyCamera(const CutsceneCameraKey& pose)
{
    auto& camera = Camera::Instance();
    auto& graphics = Graphics::Instance();
    const float aspect =
        (std::max)(1.0f, static_cast<float>(graphics.GetScreenWidth())) /
        (std::max)(1.0f, static_cast<float>(graphics.GetScreenHeight()));

    auto focus = pose.focus;
    const auto eye = DirectX::XMLoadFloat3(&pose.eye);
    const auto direction = DirectX::XMVectorSubtract(DirectX::XMLoadFloat3(&focus), eye);
    const float lengthSquared = DirectX::XMVectorGetX(DirectX::XMVector3LengthSq(direction));

    DirectX::XMFLOAT3 up{ 0.0f, 1.0f, 0.0f };
    if (lengthSquared < 0.000001f)
    {
        // The editor can temporarily place both points at the same position.
        focus = { pose.eye.x, pose.eye.y, pose.eye.z + 1.0f };
    }
    else if (std::fabs(DirectX::XMVectorGetY(direction)) > 0.9999f * std::sqrt(lengthSquared))
    {
        up = { 0.0f, 0.0f, 1.0f };
    }

    const float fov = DirectX::XMConvertToRadians(std::clamp(pose.fov, 1.0f, 179.0f));
    camera.SetLookAt(pose.eye, focus, up);
    camera.SetPerspectiveFov(fov, aspect, 0.1f, 1000.0f);
}

DirectX::XMFLOAT3 CutsceneDirector::GetOrbitEndEye(const CutsceneCameraKey& key) const
{
    const auto& keys = m_data.cameraKeys;
    const auto at = std::lower_bound(keys.begin(), keys.end(), key.time,
        [](const CutsceneCameraKey& current, float time) { return current.time < time; });
    return at == keys.begin() ? key.eye : OrbitEye(*(at - 1), key, 1.0f);
}

CutsceneCameraKey CutsceneDirector::SetCameraKey(CutsceneCameraKey key)
{
    auto& keys = m_data.cameraKeys;
    key.time = std::clamp(key.time, 0.0f, (std::max)(0.0f, m_data.duration));
    auto at = std::lower_bound(keys.begin(), keys.end(), key.time,
        [](const CutsceneCameraKey& current, float time) { return current.time < time; });

    if (at != keys.begin())
        FitOrbitAngleToEndEye(*(at - 1), key);

    if (at != keys.end() && at->time == key.time)
        *at = key;
    else
        at = keys.insert(at, key);

    // Editing a key also changes the start of the next segment.
    const auto following = at + 1;
    if (following != keys.end())
        FitOrbitAngleToEndEye(*at, *following);

    return *at;
}

void CutsceneDirector::ApplyTracks()
{
    if (const auto camera = SampleCamera(m_time))
        ApplyCamera(*camera);

    // Actor Tracks
    for (const auto& track : m_data.actorTracks)
    {
        if (track.keys.empty() || !track.apply)
            continue;

        CutsceneActorKey result = track.keys.front();

        if (m_time >= track.keys.back().time)
        {
            result = track.keys.back();
        }
        else
        {
            for (size_t i = 1; i < track.keys.size(); ++i)
            {
                if (m_time > track.keys[i].time)
                    continue;

                const auto& a = track.keys[i - 1];
                const auto& b = track.keys[i];

                const float duration = (std::max)(0.0001f, b.time - a.time);

                const float t = SmoothStep((m_time - a.time) / duration);

                result.position = LerpPosition(a.position, b.position, t);
                result.yaw = LerpYaw(a.yaw, b.yaw, t);

                break;
            }
        }

        track.apply(result.position, result.yaw);
    }
}