#include "System/Input.h"
#include <SDL3/SDL.h>

// ‰Šú‰»
void Input::Initialize(HWND hWnd)
{
	gamePad = std::make_unique<GamePad>();
	mouse = std::make_unique<Mouse>(hWnd);
	//switch controller
	if (SDL_Init(SDL_INIT_GAMEPAD))
	{
		int count = 0;
		SDL_JoystickID* gamepads = SDL_GetGamepads(&count);
		SDL_free(gamepads);
	}
}

// XVˆ—
void Input::Update()
{
	gamePad->Update();
	mouse->Update();
}

void Input::Finalize()
{
	gamePad.reset();
	mouse.reset();
	SDL_Quit();
}