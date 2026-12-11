#pragma once
#include "System/Sprite.h"
#include "Scene.h"
#include "memory.h"
#include "GameMode.h"

class SceneTitle : public Scene
{
public:
    SceneTitle() {};
    ~SceneTitle() override {}

    void Initialize() override;
    void Finalize() override;
    void Update(float elapsedTime) override;
    void Render(float elapsedTime) override;
    void DrawGUI() override;

private:
    std::unique_ptr<Sprite> sprite;
    std::unique_ptr<Sprite> titlename;
    std::unique_ptr<Sprite> BG;

    std::unique_ptr<Sprite> Easy;
    std::unique_ptr<Sprite> Hard;
    std::unique_ptr<Sprite> Mark;

    GameMode m_selectedMode = GameMode::Easy;

    float time;
    float MarkY = 550.0f;
  
};
