#pragma once
#include "Scene.h"

class SceneManager
{
private:
    SceneManager() {};
    ~SceneManager() {};

public:
    static SceneManager& Instance()
    {
        static SceneManager instance;
        return instance;
    }
    void Update(float elaspedTime);
    void Render(float elapsedTime);

    void RenderDebug(const RenderContext& rc, ShapeRenderer* shapeRenderer);
    void DrawGUI();
    void Clear();
    void ChangeScene(Scene* scene);

private:
    Scene* currentScene = nullptr;
    Scene* nextScene = nullptr;

};
