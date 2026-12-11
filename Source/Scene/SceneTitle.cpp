#include "SceneTitle.h"
#include "System/Graphics.h"
#include "SceneGame.h"
#include "SceneManager.h"
#include "SceneLoading.h"
#include<imgui.h>
#include"UI.h"
#include "Player/player.h"
#include "System/Input.h"

void SceneTitle::Initialize()
{
	sprite = std::make_unique<Sprite>("Data/Sprite/start.png");
	BG = std::make_unique<Sprite>("Data/Sprite/title1.png");
	titlename = std::make_unique<Sprite>("Data/Sprite/titlename.png");
	
	Easy = std::make_unique<Sprite>("Data/Sprite/easy.png");
	Hard = std::make_unique<Sprite>("Data/Sprite/hard.png");
	Mark = std::make_unique<Sprite>("Data/Sprite/mark.png");
	time = 0;
	m_selectedMode = GameMode::Easy;
    MarkY = 550.0f;

	AudioManager::Instance().PlayBGM(SoundID::TitleBGM);
}

void SceneTitle::Finalize()
{
	
}

void SceneTitle::Update(float elapsedTime)
{
	GamePad& gamePad = Input::Instance().GetGamePad();
	float ay = gamePad.GetAxisLY();
	const float deadzone = 0.5f;
	if (ay < -deadzone)
	{
        m_selectedMode = GameMode::Hard;
		
	}
	else if (ay > deadzone)
	{
		m_selectedMode = GameMode::Easy;
	}
	MarkY = m_selectedMode == GameMode::Easy ? 550.0f : 750.0f;

	if (gamePad.GetButtonDown() & GamePad::BTN_space || gamePad.GetButtonDown()& GamePad::BTN_A)
	{
		
		SceneManager::Instance().ChangeScene(new SceneLoading(new SceneGame(m_selectedMode)));
		AudioManager::Instance().Play(SoundID::StartSound);
		
	}


	time += elapsedTime;
	if (time > 1) time -= 1;

}

void SceneTitle::Render(float elapsedTime)
{
	ID3D11DeviceContext* dc = Graphics::Instance().GetDeviceContext();
	RenderState* renderState = Graphics::Instance().GetRenderState();
	ModelRenderer* modelRenderer = Graphics::Instance().GetModelRenderer();
	RenderContext rc;
	rc.deviceContext = dc;
	rc.renderState = renderState;

	Camera& camera = Camera::Instance();
	rc.camera = &camera;
	rc.view = camera.GetView();
	rc.projection = camera.GetProjection();
	{
		// Background
		BG->Render(rc, 0, 0, 0, Graphics::Instance().GetScreenWidth(), Graphics::Instance().GetScreenHeight(), 
			0, 1, 1, 1, 1);

		//title
		titlename->Render(rc,
			430, 60, 0, 2172, 724,
			0.5, 0.5,
			0, 0, 2172, 724,
			0, 1, 1, 1, 1);

			
		Easy->Render(rc,
			1280, 500, 0, 1916, 821,
			0.2, 0.2,
			0, 0, 1916, 821,
			0, 1, 1, 1, 1);

		Hard->Render(rc,
			1280, 700, 0, 1916, 821,
			0.2, 0.2,
			0, 0, 1916, 821,
			0, 1, 1, 1, 1);
		if (time < 0.5)
		{
			Mark->Render(rc,
				1250, MarkY, 0, 1448, 1086,
				0.05, 0.05,
				0, 0, 1448, 1086,
				0, 1, 1, 1, 1);
		}
	}
}

void SceneTitle::DrawGUI()
{
}