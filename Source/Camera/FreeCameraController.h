#pragma once

#include "Camera.h"

class FreeCameraController
{
public:

	// XVˆ—
    void Update(float elapsedTime);
    void UpdateCamera();

    void FreeController(float elapsedTime);
    void GetCamera();

    void SetFocus(const DirectX::XMFLOAT3& focus) { this->focus = focus; }
    void SetAngle(float x, float y) { this->angleX = x; this->angleY = y; };
    void SetRange(float distance) { this->distance = distance; }
    void Reset();

    void DrawDebugGUI();

private:
    float maxAngleX = DirectX::XMConvertToRadians(85);
    float minAngleX = DirectX::XMConvertToRadians(-85);

    DirectX::XMFLOAT3        eye;
    DirectX::XMFLOAT3        focus;
    DirectX::XMFLOAT3        front;
    DirectX::XMFLOAT3        up;
    DirectX::XMFLOAT3        right;
    float                    distance;

    float    angleX;
    float   angleY;
    float   moveSpeed = 1.0f;
    float   upSpeed = 1.0f;


    float rollSpeed = DirectX::XMConvertToRadians(45);

    static constexpr float maxRange = 8.0f;
    static constexpr float minRange = 1.0f;

};
