#pragma once
#include <vector>
#include <DirectXMath.h>

struct CameraKeyFrame
{
    float time;

    DirectX::XMFLOAT3 eye;
    DirectX::XMFLOAT3 target;
};

class CameraIntro
{
public:

    CameraIntro();

    void Update(float elapsedTime);

    void Reset();


private:

    DirectX::XMFLOAT3 Lerp(
        const DirectX::XMFLOAT3& a,
        const DirectX::XMFLOAT3& b,
        float t);

private:

    std::vector<CameraKeyFrame> keyFrames;

    float timer = 0.0f;

};