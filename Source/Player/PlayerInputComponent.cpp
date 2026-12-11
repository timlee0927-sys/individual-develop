#include "PlayerInputComponent.h"
#include "System/input.h"

DirectX::XMFLOAT3 PlayerInputComponent::CalculateMoveVec() const
{
    GamePad& gamePad = Input::Instance().GetGamePad();
    float ax = gamePad.GetAxisLX();
    float ay = gamePad.GetAxisLY();

    //deadzone
    constexpr float deadzone = 0.2f;
    float magnitude = sqrtf(ax * ax + ay * ay);
    if (magnitude < deadzone)
    {
        return { 0.0f, 0.0f, 0.0f };
    }


    Camera* camera = &Camera::Instance();
    const DirectX::XMFLOAT3& camFront = camera->GetFront();
    const DirectX::XMFLOAT3& camRight = camera->GetRight();

    float cameraRightX = camRight.x;
    float cameraRightZ = camRight.z;
    float carmeraRightLength = sqrtf(cameraRightX * cameraRightX + cameraRightZ * cameraRightZ);
    if (carmeraRightLength > 0.0f)
    {
        cameraRightX /= carmeraRightLength;
        cameraRightZ /= carmeraRightLength;
    }

    float cameraFrontX = camFront.x;
    float cameraFrontZ = camFront.z;
    float carmeraFrontLength = sqrtf(cameraFrontX * cameraFrontX + cameraFrontZ * cameraFrontZ);
    if (carmeraFrontLength > 0.0f)
    {
        cameraFrontX /= carmeraFrontLength;
        cameraFrontZ /= carmeraFrontLength;
    }
    DirectX::XMFLOAT3 vec;

    vec.x = cameraRightX * ax + cameraFrontX * ay;
    vec.z = cameraRightZ * ax + cameraFrontZ * ay;
    vec.y = 0.0f;

    return vec;
}

PlayerInputState PlayerInputComponent::ProcessInput()
{
    GamePad& gamePad = Input::Instance().GetGamePad();
    const auto buttonDown = gamePad.GetButtonDown();
    const auto buttonHeld = gamePad.GetButton();

    PlayerInputState input;

    input.moveVec = CalculateMoveVec();

    input.jumpPressed = (buttonDown & GamePad::BTN_A) != 0;
    input.attackPressed = (buttonDown & GamePad::BTN_Y) != 0;
    input.strongAttackPressed = (buttonDown & GamePad::BTN_X) != 0;
    input.counterPressed = (buttonDown & GamePad::Get26(BTN::y) || buttonDown & GamePad::BTN_RIGHT_R1) != 0;
    input.dodgePressed = (buttonDown & GamePad::Get26(BTN::m) || buttonDown & GamePad::BTN_B) != 0;
    input.dashPressed = (buttonHeld & GamePad::Get26(BTN::n) || buttonHeld & GamePad::BTN_LEFT_L1) != 0;
    return input;
}