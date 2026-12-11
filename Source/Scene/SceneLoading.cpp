#include "SceneLoading.h"
#include "System/Graphics.h"
#include "SceneManager.h"
#include<imgui.h>

void SceneLoading::Initialize()
{
	loadingIcon = std::make_unique<Sprite>("Data/Sprite/LoadingIcon.png");
	load = std::make_unique<Sprite>("Data/Sprite/load.png");
	BG = std::make_unique<Sprite>("Data/Sprite/loading1.png");
	thread = new std::thread(&SceneLoading::LoadingThread, this);
	/*thread->join();*/
}

void SceneLoading::Finalize()
{
	if (thread)
    {
        if (thread->joinable())
            thread->join();
        delete thread;
        thread = nullptr;
    }
    
}

void SceneLoading::Update(float elapsedTime)
{
	constexpr float speed = 180;
	angle += speed * elapsedTime;
	if (IsReady())
	{
		SceneManager::Instance().ChangeScene(nextScene);
		nextScene->SetReady();
	}
}

void SceneLoading::LoadingThread(SceneLoading* scene)
{
	CoInitialize(nullptr);
	scene->nextScene->Initialize();
	CoUninitialize();
	scene->SetReady();
}

void SceneLoading::Render(float elapsedTime)
{
	Graphics& graphics = Graphics::Instance();
	ID3D11DeviceContext* dc = graphics.GetDeviceContext();
	RenderState* renderState = graphics.GetRenderState();

	RenderContext rc;
	rc.deviceContext = dc;
	rc.renderState = graphics.GetRenderState();

	//Graphics::Instance().RenderPostEffect();
	{
		BG->Render(rc, 0, 0, 0, graphics.GetScreenWidth(), graphics.GetScreenHeight(), 0, 1, 1, 1, 0.7);

		float x = 1980 / 2 - 2172 * 0.5 / 2;
		load->Render(rc,
			x, 160, 0, 2172, 724,
			0.5, 0.5,
			0, 0, 2172, 724,
			0, 1.5, 1.5, 1.5, 1);

		loadingIcon->Render(rc,
			865, 450, 0, 1254, 1254,
			0.2, 0.2,
			0, 0, 1254, 1254,
			angle,
			1, 1, 1, 1);
	}
}

void SceneLoading::DrawGUI()
{
	

}