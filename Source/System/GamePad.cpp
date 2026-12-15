#include <windows.h>
#include <math.h>
#include <Xinput.h>
#include "System/GamePad.h"
#include <mmsystem.h>
#include <cstdio>
#include <SDL3/SDL.h>
#include <algorithm>

#pragma comment(lib, "winmm.lib")

GamePad::~GamePad()
{
	if (sdlPad)
	{
		SDL_CloseGamepad(sdlPad);
		sdlPad = nullptr;
	}
}

void GamePad::Update()
{
	axisLx = axisLy = 0.0f;
	axisRx = axisRy = 0.0f;
	triggerL = triggerR = 0.0f;

	GamePadButton newButtonState = 0;

	// ボタン情報取得
	XINPUT_STATE xinputState;
	if (XInputGetState(slot, &xinputState) == ERROR_SUCCESS)
	{
		//XINPUT_CAPABILITIES caps;
		//XInputGetCapabilities(m_slot, XINPUT_FLAG_GAMEPAD, &caps);
		XINPUT_GAMEPAD& pad = xinputState.Gamepad;

		if (pad.wButtons & XINPUT_GAMEPAD_DPAD_UP)					newButtonState |= BTN_UP;
		if (pad.wButtons & XINPUT_GAMEPAD_DPAD_RIGHT)				newButtonState |= BTN_RIGHT;
		if (pad.wButtons & XINPUT_GAMEPAD_DPAD_DOWN)				newButtonState |= BTN_DOWN;
		if (pad.wButtons & XINPUT_GAMEPAD_DPAD_LEFT)				newButtonState |= BTN_LEFT;
		if (pad.wButtons & XINPUT_GAMEPAD_A)						newButtonState |= BTN_A;
		if (pad.wButtons & XINPUT_GAMEPAD_B)						newButtonState |= BTN_B;
		if (pad.wButtons & XINPUT_GAMEPAD_X)						newButtonState |= BTN_X;
		if (pad.wButtons & XINPUT_GAMEPAD_Y)						newButtonState |= BTN_Y;
		if (pad.wButtons & XINPUT_GAMEPAD_START)					newButtonState |= BTN_START;
		if (pad.wButtons & XINPUT_GAMEPAD_BACK)						newButtonState |= BTN_BACK;
		if (pad.wButtons & XINPUT_GAMEPAD_LEFT_THUMB)				newButtonState |= BTN_LEFT_THUMB;
		if (pad.wButtons & XINPUT_GAMEPAD_RIGHT_THUMB)				newButtonState |= BTN_RIGHT_THUMB;
		if (pad.wButtons & XINPUT_GAMEPAD_LEFT_SHOULDER)			newButtonState |= BTN_LEFT_L1;
		if (pad.wButtons & XINPUT_GAMEPAD_RIGHT_SHOULDER)			newButtonState |= BTN_RIGHT_R1;
		if (pad.bLeftTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD)	newButtonState |= BTN_LEFT_TRIGGER;
		if (pad.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD)	newButtonState |= BTN_RIGHT_TRIGGER;

		if ((pad.sThumbLX <  XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE && pad.sThumbLX > -XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE) &&
			(pad.sThumbLY <  XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE && pad.sThumbLY > -XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE))
		{
			pad.sThumbLX = 0;
			pad.sThumbLY = 0;
		}

		if ((pad.sThumbRX <  XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE && pad.sThumbRX > -XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE) &&
			(pad.sThumbRY <  XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE && pad.sThumbRY > -XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE))
		{
			pad.sThumbRX = 0;
			pad.sThumbRY = 0;
		}

		triggerL = static_cast<float>(pad.bLeftTrigger) / 255.0f;
		triggerR = static_cast<float>(pad.bRightTrigger) / 255.0f;
		axisLx = static_cast<float>(pad.sThumbLX) / static_cast<float>(0x8000);
		axisLy = static_cast<float>(pad.sThumbLY) / static_cast<float>(0x8000);
		axisRx = static_cast<float>(pad.sThumbRX) / static_cast<float>(0x8000);
		axisRy = static_cast<float>(pad.sThumbRY) / static_cast<float>(0x8000);
	}
	else
	{
		// DirectX XInput で読み取れない場合は、SDL3 を使って Switch コントローラーを扱う
		SDL_UpdateGamepads();

		// コントローラーが切断されていないか確認
		if (sdlPad && !SDL_GamepadConnected(sdlPad))
		{
			SDL_CloseGamepad(sdlPad);
			sdlPad = nullptr;
		}

		// コントローラーを検索して開く
		if (!sdlPad)
		{
			int count = 0;
			SDL_JoystickID* ids = SDL_GetGamepads(&count);

			if (ids)
			{
				if (static_cast<int>(slot) < count)
				{
					sdlPad = SDL_OpenGamepad(ids[slot]);

					if (sdlPad)
					{
						const char* name = SDL_GetGamepadName(sdlPad);
						OutputDebugStringA("SDL Gamepad Connected: ");
						OutputDebugStringA(name ? name : "Unknown");
						OutputDebugStringA("\n");
					}
				}

				SDL_free(ids);
			}
		}

		if (sdlPad)
		{
			auto pressed = [this](SDL_GamepadButton b)
				{
					return SDL_GetGamepadButton(sdlPad, b);
				};

			// ABXY
			if (pressed(SDL_GAMEPAD_BUTTON_EAST))				newButtonState |= BTN_A;
			if (pressed(SDL_GAMEPAD_BUTTON_SOUTH))				newButtonState |= BTN_B;
			if (pressed(SDL_GAMEPAD_BUTTON_NORTH))				newButtonState |= BTN_X;
			if (pressed(SDL_GAMEPAD_BUTTON_WEST))				newButtonState |= BTN_Y;
			// 十字キー / JoyCon
			if (pressed(SDL_GAMEPAD_BUTTON_DPAD_UP))			newButtonState |= BTN_UP;
			if (pressed(SDL_GAMEPAD_BUTTON_DPAD_DOWN))			newButtonState |= BTN_DOWN;
			if (pressed(SDL_GAMEPAD_BUTTON_DPAD_LEFT))			newButtonState |= BTN_LEFT;
			if (pressed(SDL_GAMEPAD_BUTTON_DPAD_RIGHT))			newButtonState |= BTN_RIGHT;
			//  L / R 
			if (pressed(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER))		newButtonState |= BTN_LEFT_L1;
			if (pressed(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER))		newButtonState |= BTN_RIGHT_R1;
			//  + / - 
			if (pressed(SDL_GAMEPAD_BUTTON_START))				newButtonState |= BTN_START;
			if (pressed(SDL_GAMEPAD_BUTTON_BACK))				newButtonState |= BTN_BACK;
			// L3/R3 
			if (pressed(SDL_GAMEPAD_BUTTON_LEFT_STICK))			newButtonState |= BTN_LEFT_THUMB;
			if (pressed(SDL_GAMEPAD_BUTTON_RIGHT_STICK))		newButtonState |= BTN_RIGHT_THUMB;

			// ===== ZL / ZR =====

			triggerL = std::clamp(SDL_GetGamepadAxis(sdlPad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER)
				/ 32767.0f, 0.0f, 1.0f);
			triggerR = std::clamp(SDL_GetGamepadAxis(sdlPad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)
				/ 32767.0f, 0.0f, 1.0f);
			if (triggerL > 0.12f) newButtonState |= BTN_LEFT_TRIGGER;
			if (triggerR > 0.12f) newButtonState |= BTN_RIGHT_TRIGGER;

			// ===== スティック入力 =====
			// SDL3 は Y 軸の下方向が正なので、符号を反転
			axisLx = SDL_GetGamepadAxis(sdlPad, SDL_GAMEPAD_AXIS_LEFTX) / 32768.0f;
			axisLy = -SDL_GetGamepadAxis(sdlPad, SDL_GAMEPAD_AXIS_LEFTY) / 32768.0f;
			axisRx = SDL_GetGamepadAxis(sdlPad, SDL_GAMEPAD_AXIS_RIGHTX) / 32768.0f;
			axisRy = -SDL_GetGamepadAxis(sdlPad, SDL_GAMEPAD_AXIS_RIGHTY) / 32768.0f;

			// left joyCon Deadzone 
			constexpr float deadzone = 0.20f;
			constexpr float deadzoneSq = deadzone * deadzone;

			if (axisLx * axisLx + axisLy * axisLy < deadzoneSq)
			{
				axisLx = 0.0f;
				axisLy = 0.0f;
			}

			//  right joyCon Deadzone 
			if (axisRx * axisRx + axisRy * axisRy < deadzoneSq)
			{
				axisRx = 0.0f;
				axisRy = 0.0f;
			}
		}
#if 0
		// XInputで入力情報が取得出来なかった場合はWindowsAPIで取得する
		JOYINFOEX joyInfo;
		joyInfo.dwSize = sizeof(JOYINFOEX);
		joyInfo.dwFlags = JOY_RETURNALL;	// 全ての情報を取得

		if (joyGetPosEx(slot, &joyInfo) == JOYERR_NOERROR)
		{
			// 製品IDをチェックしてPS4コントローラーだけ対応する
			static const WORD PS4_PID = 1476;

			JOYCAPS joy_caps;
			if (joyGetDevCaps(slot, &joy_caps, sizeof(JOYCAPS)) == JOYERR_NOERROR)
			{
				// 十字キー
				if (joyInfo.dwPOV != 0xFFFF)
				{
					static const int povBit[8] =
					{
						BTN_UP,					// 上
						BTN_RIGHT | BTN_UP,		// 右上
						BTN_RIGHT,				// 右
						BTN_RIGHT | BTN_DOWN,	// 右下
						BTN_DOWN,				// 下
						BTN_LEFT | BTN_DOWN,	// 左下
						BTN_LEFT,				// 左
						BTN_LEFT | BTN_UP		// 左上
					};
					int angle = joyInfo.dwPOV / 4500;
					newButtonState |= povBit[angle];
				}
				if (joy_caps.wPid == PS4_PID)
				{
					// ボタン情報
					if (joyInfo.dwButtons & JOY_BUTTON1)  newButtonState |= BTN_Y;
					if (joyInfo.dwButtons & JOY_BUTTON2)  newButtonState |= BTN_B;
					if (joyInfo.dwButtons & JOY_BUTTON3)  newButtonState |= BTN_A;
					if (joyInfo.dwButtons & JOY_BUTTON4)  newButtonState |= BTN_X;
					if (joyInfo.dwButtons & JOY_BUTTON5)  newButtonState |= BTN_LEFT_SHOULDER;
					if (joyInfo.dwButtons & JOY_BUTTON6)  newButtonState |= BTN_RIGHT_SHOULDER;
					if (joyInfo.dwButtons & JOY_BUTTON7)  newButtonState |= BTN_LEFT_TRIGGER;
					if (joyInfo.dwButtons & JOY_BUTTON8)  newButtonState |= BTN_RIGHT_TRIGGER;
					if (joyInfo.dwButtons & JOY_BUTTON9)  newButtonState |= BTN_BACK;
					if (joyInfo.dwButtons & JOY_BUTTON10) newButtonState |= BTN_START;
					if (joyInfo.dwButtons & JOY_BUTTON11) newButtonState |= BTN_LEFT_THUMB;
					if (joyInfo.dwButtons & JOY_BUTTON12) newButtonState |= BTN_RIGHT_THUMB;
					//if (joyInfo.dwButtons & JOY_BUTTON13) newButtonState |= BTN_?;	// PS
					//if (joyInfo.dwButtons & JOY_BUTTON14) newButtonState |= BTN_?;	// Touch

					// 左スティック
					axisLx = static_cast<int>(joyInfo.dwXpos - 0x7FFF) / static_cast<float>(0x8000);
					axisLy = -static_cast<int>(joyInfo.dwYpos - 0x7FFF) / static_cast<float>(0x8000);

					// 右スティック
					axisRx = static_cast<int>(joyInfo.dwZpos - 0x7FFF) / static_cast<float>(0x8000);
					axisRy = -static_cast<int>(joyInfo.dwRpos - 0x7FFF) / static_cast<float>(0x8000);

					// LRトリガー
					triggerL = static_cast<float>(joyInfo.dwVpos) / static_cast<float>(0xFFFF);
					triggerR = static_cast<float>(joyInfo.dwUpos) / static_cast<float>(0xFFFF);

					if (axisLx > -0.25f && axisLx < 0.25f) axisLx = 0.0f;
					if (axisRx > -0.25f && axisRx < 0.25f) axisRx = 0.0f;
				}
			}
		}
#endif
	}

	// キーボードでエミュレーション
	{
		float lx = 0.0f;
		float ly = 0.0f;
		float rx = 0.0f;
		float ry = 0.0f;
		if (GetAsyncKeyState('W') & 0x8000) ly = 1.0f;
		if (GetAsyncKeyState('A') & 0x8000) lx = -1.0f;
		if (GetAsyncKeyState('S') & 0x8000) ly = -1.0f;
		if (GetAsyncKeyState('D') & 0x8000) lx = 1.0f;
		if (GetAsyncKeyState('I') & 0x8000) ry = 1.0f;
		if (GetAsyncKeyState('J') & 0x8000) rx = -1.0f;
		if (GetAsyncKeyState('K') & 0x8000) ry = -1.0f;
		if (GetAsyncKeyState('L') & 0x8000) rx = 1.0f;
		if (GetAsyncKeyState('Z') & 0x8000) newButtonState |= BTN_A;
		if (GetAsyncKeyState('X') & 0x8000) newButtonState |= BTN_B;
		if (GetAsyncKeyState('C') & 0x8000) newButtonState |= BTN_X;
		if (GetAsyncKeyState('V') & 0x8000) newButtonState |= BTN_Y;
		if (GetAsyncKeyState(VK_UP) & 0x8000)	newButtonState |= BTN_UP;
		if (GetAsyncKeyState(VK_RIGHT) & 0x8000)	newButtonState |= BTN_RIGHT;
		if (GetAsyncKeyState(VK_DOWN) & 0x8000)	newButtonState |= BTN_DOWN;
		if (GetAsyncKeyState(VK_LEFT) & 0x8000)	newButtonState |= BTN_LEFT;
		if (GetAsyncKeyState(VK_RETURN) & 0x8000)	newButtonState |= BTN_START;

#if 1
		if (newButtonState & BTN_UP)    ly = 1.0f;
		if (newButtonState & BTN_RIGHT) lx = 1.0f;
		if (newButtonState & BTN_DOWN)  ly = -1.0f;
		if (newButtonState & BTN_LEFT)  lx = -1.0f;
		if (GetAsyncKeyState(VK_SPACE) & 0x8000) newButtonState |= BTN_space;
        UpdateButton(newButtonState);
#endif

		if (lx >= 1.0f || lx <= -1.0f || ly >= 1.0f || ly <= -1.0)
		{
			float power = ::sqrtf(lx * lx + ly * ly);
			axisLx = lx / power;
			axisLy = ly / power;
		}

		if (rx >= 1.0f || rx <= -1.0f || ry >= 1.0f || ry <= -1.0)
		{
			float power = ::sqrtf(rx * rx + ry * ry);
			axisRx = rx / power;
			axisRy = ry / power;
		}
	}



	// ボタン情報の更新
	{
		buttonState[1] = buttonState[0];	// スイッチ履歴
		buttonState[0] = newButtonState;

		buttonDown = ~buttonState[1] & newButtonState;	// 押した瞬間
		buttonUp = ~newButtonState & buttonState[1];	// 離した瞬間
	}
}

void GamePad::UpdateButton(GamePadButton& newButtonState)
{
	for (int i = 0; i < 26; i++) {
		if (GetAsyncKeyState('A' + i) & 0x8000) {
			newButtonState |= (1ULL << (17 + i));
		}
	}
}