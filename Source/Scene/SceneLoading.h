#pragma once
#include "Scene.h"
#include "System/Sprite.h"
#include <thread>

class SceneLoading : public Scene
{
public:
    SceneLoading(Scene* nextScene) :nextScene(nextScene) {}
    ~SceneLoading() {};

    void Initialize() override;
    void Finalize() override;
    void Update(float elapsedTime) override;
    void Render(float elapsedTime) override;
    void DrawGUI() override;

private:
    std::unique_ptr<Sprite> loadingIcon;
    std::unique_ptr<Sprite> BG;
    std::unique_ptr<Sprite> load;
    float angle = 0.0f;

    static void LoadingThread(SceneLoading* scene);

    Scene* nextScene = nullptr;
    std::thread* thread = nullptr;
};