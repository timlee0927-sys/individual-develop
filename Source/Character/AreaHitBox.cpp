#include "AreaHitbox.h"

bool AreaHitbox::Start(const DirectX::XMFLOAT3& center, const AreaHitboxParams& params)
{
    if (params.StartRadius < 0.0f || params.EndRadius < 0.0f)
        return false;

    if (params.Duration <= 0.0f)
        return false;

    if (params.Shape == AreaHitboxShape::GroundCircle &&
        params.MinHeight >= params.MaxHeight)
        return false;

    m_params = params;
    m_center = center;
    m_radius = params.StartRadius;
    m_time = 0.0f;

    m_active = true;
    m_justStarted = true;
    m_expireNextUpdate = false;

    return true;
}

void AreaHitbox::Stop() 
{ 
    m_active = false; 
    m_justStarted = false; 
    m_expireNextUpdate = false; 
}

void AreaHitbox::Update(float elapsedTime)
{
    if (!m_active) return;

    if (m_justStarted)
    {
        m_justStarted = false;
        return;
    }

    if (m_expireNextUpdate)
    {
        Stop();
        return;
    }

    if (elapsedTime <= 0.0f) return;

    m_time += elapsedTime;

    const float t = std::clamp(m_time / m_params.Duration, 0.0f, 1.0f);

    m_radius = m_params.StartRadius + (m_params.EndRadius - m_params.StartRadius) *
        std::sin(t * DirectX::XM_PIDIV2);

    m_expireNextUpdate = t >= 1.0f;
}

bool AreaHitbox::Intersects(const DirectX::XMFLOAT3& hurtStart, const DirectX::XMFLOAT3& hurtEnd,
    float hurtRadius, const DirectX::XMFLOAT3& targetFeet,
    DirectX::XMFLOAT3& hitPosition) const
{
    if (!m_active) return false;

    const bool ground = m_params.Shape == AreaHitboxShape::GroundCircle;

    if (ground)
    {
        const float height = targetFeet.y - m_center.y;

        if (height < m_params.MinHeight || height > m_params.MaxHeight)
            return false;
    }

    // Hurtbox Capsule の方向
    const float vx = hurtEnd.x - hurtStart.x;
    const float vy = ground ? 0.0f : hurtEnd.y - hurtStart.y;
    const float vz = hurtEnd.z - hurtStart.z;

    // Hitbox の中心から Capsule の始点まで
    const float dx = m_center.x - hurtStart.x;
    const float dy = ground ? 0.0f : m_center.y - hurtStart.y;
    const float dz = m_center.z - hurtStart.z;

    // Capsule 線分上で Hitbox の中心に最も近い点を求める
    const float lengthSq = vx * vx + vy * vy + vz * vz;

    const float t = lengthSq > 0.000001f ?
        std::clamp((dx * vx + dy * vy + dz * vz) / lengthSq, 0.0f, 1.0f) : 0.0f;

    DirectX::XMFLOAT3 closest =
    {
        hurtStart.x + vx * t,
        ground ? targetFeet.y : hurtStart.y + vy * t,
        hurtStart.z + vz * t
    };

    // 距離を計算
    const float ex = closest.x - m_center.x;
    const float ey = ground ? 0.0f : closest.y - m_center.y;
    const float ez = closest.z - m_center.z;

    const float distanceSq = ex * ex + ey * ey + ez * ez;
    const float reach = m_radius + hurtRadius;

    if (distanceSq > reach * reach)
        return false;

    // 命中位置を計算
    const float distance = std::sqrt(distanceSq);
    const float pull = distance > 0.00001f ? 
        (std::min)(hurtRadius, distance) / distance : 0.0f;

    hitPosition =
    {
        closest.x - ex * pull,
        closest.y - ey * pull,
        closest.z - ez * pull
    };

    return true;
}