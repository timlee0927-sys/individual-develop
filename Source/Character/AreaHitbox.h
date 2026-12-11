#pragma once
#include <DirectXMath.h>
#include <algorithm>
#include <cmath>

enum class AreaHitboxShape 
{ 
    Sphere, 
    GroundCircle 
};

struct AreaHitboxParams
{
    AreaHitboxShape Shape = AreaHitboxShape::Sphere;
    float StartRadius = 0.9f;
    float EndRadius = 3.0f;
    float Duration = 1.0f;
    float MinHeight = -0.15f;
    float MaxHeight = 0.35f;
    bool ShareNormalHit = false;
};

class AreaHitbox
{
public:
    bool Start(const DirectX::XMFLOAT3& center, const AreaHitboxParams& params);
    void Stop();
    void Update(float elapsedTime);
    bool Intersects(const DirectX::XMFLOAT3& hurtStart, const DirectX::XMFLOAT3& hurtEnd,
        float hurtRadius, const DirectX::XMFLOAT3& targetFeet,
        DirectX::XMFLOAT3& hitPosition) const;
    
    bool IsActive() const { return m_active; }
    float Radius() const { return m_radius; }
    const DirectX::XMFLOAT3& Center() const { return m_center; }
    const AreaHitboxParams& Params() const { return m_params; }

private:
    AreaHitboxParams m_params{};
    DirectX::XMFLOAT3 m_center{};
    float m_radius = 0.0f;
    float m_time = 0.0f;
    bool m_active = false;
    bool m_justStarted = false;
    bool m_expireNextUpdate = false;
};
