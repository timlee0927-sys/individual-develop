#include "SceneManager.h"
#include "SceneGame.h"

void SceneManager::Update(float elaspedTime)
{
	if (nextScene != nullptr)
	{

		Clear();

		currentScene = nextScene;
		nextScene = nullptr;

		if (currentScene->IsReady() == false)
		{
			currentScene->Initialize();
		}


	}

	if (currentScene != nullptr)
	{
		currentScene->Update(elaspedTime);
	}
}

void SceneManager::Render(float elapsedTime)
{
	if (currentScene != nullptr)
	{
		currentScene->Render(elapsedTime);
	}

}

void SceneManager::RenderDebug(const RenderContext& rc, ShapeRenderer* shapeRenderer)
{
	if (currentScene != nullptr)
	{
		currentScene->RenderDebug(rc,shapeRenderer);
	}
}

void SceneManager::DrawGUI()
{
	if (currentScene != nullptr)
	{
		currentScene->DrawGUI();
	}
}

void SceneManager::Clear()
{
	if (currentScene != nullptr)
	{
		currentScene->Finalize();
		delete currentScene;
		currentScene = nullptr;
	}
}

void SceneManager::ChangeScene(Scene* scene)
{
	nextScene = scene;
}