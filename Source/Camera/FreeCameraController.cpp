#include <imgui.h>
#include "FreeCameraController.h"
#include "System/Input.h"
#include <algorithm>


void FreeCameraController::Update(float elapsedTime)
{
    GetCamera();
    FreeController(elapsedTime);
    UpdateCamera();
}

void FreeCameraController::GetCamera()
{
    Camera& camera = Camera::Instance();

    eye = camera.GetEye();
    focus = camera.GetFocus();
    front = camera.GetFront();
    up = camera.GetUp();
    right = camera.GetRight();

    DirectX::XMVECTOR Eye = DirectX::XMLoadFloat3(&eye);
    DirectX::XMVECTOR Focus = DirectX::XMLoadFloat3(&focus);
    DirectX::XMVECTOR Vec = DirectX::XMVectorSubtract(Focus, Eye);
    DirectX::XMStoreFloat(&distance, DirectX::XMVector3Length(Vec));

    angleX = ::asinf(-front.y);

    if (up.y < 0)
    {
        if (front.y > 0)
        {
            angleX = -DirectX::XM_PI - angleX;
        }
        else
        {
            angleX = DirectX::XM_PI - angleX;
        }

        angleY = ::atan2f(front.x, front.z);
    }
    else
    {
        angleY = ::atan2f(-front.x, -front.z);
    }
};

void FreeCameraController::UpdateCamera()
{
    Camera::Instance().SetLookAt(eye, focus, up);
}

void FreeCameraController::FreeController(float elapsedTime)
{
    GamePad& gamePad = Input::Instance().GetGamePad();
    Mouse& mouse = Input::Instance().GetMouse();
    float speed = rollSpeed * elapsedTime;
    float ax = (mouse.GetPositionX() - mouse.GetOldPositionX()) * speed * 5;
    float ay = (mouse.GetPositionY() - mouse.GetOldPositionY()) * speed * 5;

    if (mouse.GetButton() & Mouse::BTN_RIGHT)
    {
        float TurnSpeedOption = 3.0f;

        // Y-axis rotation
        angleY += ax * speed * TurnSpeedOption;
        if (angleY > DirectX::XM_PI)
        {
            angleY -= DirectX::XM_2PI;
        }
        else if (angleY < -DirectX::XM_PI)
        {
            angleY += DirectX::XM_2PI;
        }

        // X-axis rotation
        angleX += ay * speed * TurnSpeedOption;
        if (angleX > DirectX::XM_PI)
        {
            angleX -= DirectX::XM_2PI;
        }
        else if (angleX < -DirectX::XM_PI)
        {
            angleX += DirectX::XM_2PI;
        }

        angleX = (std::min)((std::max)(minAngleX, angleX), maxAngleX);
    }

    float sx = ::sinf(angleX);
    float cx = ::cosf(angleX);
    float sy = ::sinf(angleY);
    float cy = ::cosf(angleY);

    DirectX::XMVECTOR Front = DirectX::XMVectorSet(-cx * sy, -sx, -cx * cy, 0.0f);
    DirectX::XMVECTOR Right = DirectX::XMVectorSet(cy, 0.0f, -sy, 0.0f);
    DirectX::XMVECTOR Up = DirectX::XMVector3Cross(Right, Front);

    DirectX::XMVECTOR Eye = DirectX::XMLoadFloat3(&eye);

    // Camera Movement
    //if (mouse.GetButtonPress() & Mouse::BTN_RIGHT)
    {
        // Move forward
        if (gamePad.GetButton() & GamePad::Get26(BTN::i))
        {
            DirectX::XMVECTOR Move = DirectX::XMVectorScale(Front, moveSpeed * elapsedTime);
            Eye = DirectX::XMVectorAdd(Eye, Move);
        }

        // Move backward
        else if (gamePad.GetButton() & GamePad::Get26(BTN::k))
        {
            DirectX::XMVECTOR Move = DirectX::XMVectorScale(Front, moveSpeed * elapsedTime);
            Eye = DirectX::XMVectorSubtract(Eye, Move);
        }

        // Move left
        if (gamePad.GetButton() & GamePad::Get26(BTN::j))
        {
            DirectX::XMVECTOR Move = DirectX::XMVectorScale(Right, moveSpeed * elapsedTime);
            Eye = DirectX::XMVectorAdd(Eye, Move);
        }

        // Move right
        if (gamePad.GetButton() & GamePad::Get26(BTN::l))
        {
            DirectX::XMVECTOR Move = DirectX::XMVectorScale(Right, moveSpeed * elapsedTime);
            Eye = DirectX::XMVectorSubtract(Eye, Move);
        }

        // Move up
        if (gamePad.GetButton() & GamePad::Get26(BTN::u))
        {
            DirectX::XMVECTOR Move = DirectX::XMVectorScale(Up, upSpeed * elapsedTime);
            Eye = DirectX::XMVectorAdd(Eye, Move);
        }

        // Move down
        else if (gamePad.GetButton() & GamePad::Get26(BTN::o))
        {
            DirectX::XMVECTOR Move = DirectX::XMVectorScale(Up, upSpeed * elapsedTime);
            Eye = DirectX::XMVectorSubtract(Eye, Move);
        }
    }

    if (mouse.GetWheel() != 0)
    {
        float wheelMove = mouse.GetWheel() * 0.5f;
        Eye = DirectX::XMVectorAdd(Eye, DirectX::XMVectorScale(Front, wheelMove));
        mouse.SetWheel(0);
    }
    distance = (std::min)((std::max)(minRange, distance), maxRange);

    DirectX::XMVECTOR Distance = DirectX::XMVectorReplicate(distance);

    // Calculate Focus from Eye
    DirectX::XMVECTOR Focus = DirectX::XMVectorAdd(Eye, DirectX::XMVectorMultiply(Front, Distance));

    DirectX::XMStoreFloat3(&eye, Eye);
    DirectX::XMStoreFloat3(&focus, Focus);
    DirectX::XMStoreFloat3(&front, Front);
    DirectX::XMStoreFloat3(&up, Up);
    DirectX::XMStoreFloat3(&right, Right);
}

void FreeCameraController::DrawDebugGUI()
{
    {
        ImGui::SliderFloat(reinterpret_cast<const char*>(u8"ç∂âE"), &moveSpeed, 0.1f, 50.0f);
        ImGui::SliderFloat(reinterpret_cast<const char*>(u8"è„â∫"), &upSpeed, 0.1f, 50.0f);
        ImGui::SliderFloat(reinterpret_cast<const char*>(u8"rollë¨ìx"), &rollSpeed, 0.0f, 1.0f);
    }
}