#include "Camera.h"
#include "IntroCamera.h"
#include <algorithm>
#include <cmath>

CameraIntro::CameraIntro()
{
    keyFrames =
    {
        // 第一個鏡頭
        {
            0.0f,
            {-82.444f,22.78f,-14.728f},
            {-82.406f,22.50f,-15.686f}
        },

        // 第一段結束
        {
            3.0f,
            {-82.444f,22.78f,-14.728f},
            {-81.487f,22.50f,-14.700f}
        },

        // 第二個鏡頭開始
        {
            3.1f,
            {32.705f,3.00f,-8.833f},
            {32.728f,2.783f,-9.807f}
        },

        // 第二段結束
        {
            6.0f,
            {32.705f,3.00f,-8.833f},
            {-31.750f,2.735f,-8.956f}
        }
    };
}

void CameraIntro::Reset()
{
    timer = 0.0f;
    
}

DirectX::XMFLOAT3 CameraIntro::Lerp(
    const DirectX::XMFLOAT3& a,
    const DirectX::XMFLOAT3& b,
    float t)
{
    return
    {
        a.x + (b.x - a.x) * t,
        a.y + (b.y - a.y) * t,
        a.z + (b.z - a.z) * t
    };
}

void CameraIntro::Update(float elapsedTime)
{
    
    timer += elapsedTime;

    if (timer >= keyFrames.back().time)
    {
        Camera::Instance().SetLookAt(
            keyFrames.back().eye,
            keyFrames.back().target,
            { 0,1,0 });

    }

    for (size_t i = 0; i < keyFrames.size() - 1; i++)
    {
        const CameraKeyFrame& a = keyFrames[i];
        const CameraKeyFrame& b = keyFrames[i + 1];

        if (timer >= a.time && timer <= b.time)
        {
            float t =
                (timer - a.time) /
                (b.time - a.time);

            t = std::clamp(t, 0.0f, 1.0f);

            // Ease In Out
            float smoothT =
                (1.0f - cosf(t * DirectX::XM_PI)) * 0.5f;

            //移動鏡頭
            /*XMFLOAT3 eye =
                Lerp(a.eye, b.eye, smoothT);*/ 

            
            DirectX::XMFLOAT3 eye = a.eye;

            DirectX::XMFLOAT3 target =
                Lerp(a.target, b.target, smoothT);

            Camera::Instance().SetLookAt(
                eye,
                target,
                { 0,1,0 });

            break;
        }
    }
    if (timer >= keyFrames.back().time)
    {
        timer = 0.0f;
        return;
    }
}