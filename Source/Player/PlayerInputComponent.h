#pragma once

#include <DirectXMath.h>
#include "System/Input.h"
#include "Camera/Camera.h"

struct PlayerInputState
{
    DirectX::XMFLOAT3 moveVec = { 0.0f, 0.0f, 0.0f };
    bool jumpPressed = false;
    bool attackPressed = false;
    bool strongAttackPressed = false;
    bool dodgePressed = false;
    bool counterPressed = false;
    bool dashPressed = false;
};

class PlayerInputComponent
{
public:
    struct PlayerMoveParams
    {
        DirectX::XMFLOAT3 moveVec;
        float moveSpeed = 3.0f;
        float walkSpeed = 3.0f;
        float runSpeed = 4.0f;
        float turnSpeed = 720;
        float jumpSpeed = 6.0f;
        int jumpCount = 0;
        int jumpLimit = 1;
        float baking = 0.4f;
    }moveParams;

public:
    DirectX::XMFLOAT3 CalculateMoveVec() const;

    PlayerInputState ProcessInput();


};

