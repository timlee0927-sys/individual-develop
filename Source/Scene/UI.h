#pragma once
#include"system/ModelRenderer.h"
#include "System/Sprite.h"
#include <vector>
#include "System/DrawString.h"
#include "System/AudioSource.h"
#include "System/Audio.h"

class UI
{
public:
    UI() {};
    
    static UI& Instance()
    {
        static UI instance;
        return instance;
    }

    void Initialize();
    void Finalize();
    void Update(float elapsedTime);
    void Render(const RenderContext& rc);
    void GameClear(const RenderContext& rc, float elapsedTime, bool player);
    void UpdateBar(float elapsedTime);
    void RenderHP(const RenderContext& rc);
    void RenderSP(const RenderContext& rc);
    void RenderEntrance(const RenderContext& rc);
    void RenderController(const RenderContext& rc);

    float GetClearTimer() { return cleartimer; }
    void SetfilmBarUpdate(float enable) { filmBar.TimerUpdate = enable; }
    void DrawDebugGUI();

private:

private:
    
    
    float cleartimer = 0;

    struct filmBarSetting
    {
        float Timer = 0.0f;
        float Pos = 540.0f;
        bool TimerUpdate = false;
    }filmBar;
   

    DrawString drawString;
    std::unique_ptr<Sprite> ui;
    std::unique_ptr<Sprite> HP;
    std::unique_ptr<Sprite> Control2;
    std::unique_ptr<Sprite> Control1;
    std::unique_ptr<Sprite> BossDead;
    std::unique_ptr<Sprite> PlayerDead;
    std::unique_ptr<Sprite> Entrance;

   
   
    struct DelayBar
    {
        float delayedHP = 100.0f;    // 黃色 HP
        float hpDelayTimer = 0.0f;  // 延遲計時器
        int lastHP = 100;           // 上一幀 HP
        bool hpInitialized = false;

        bool isDecreaseSequence = false; // 是否處於連續消耗
        float decreaseGapTimer = 0.0f;   // 距離上次消耗的時間
    };

    DelayBar playerHPBar;
    DelayBar bossHPBar;
    DelayBar playerSPBar;

    float m_Delay = 0.8f;      // 延遲 0.3 秒
    float m_FollowSpeed = 0.4f; // 每秒減少 多少HP
    float m_DecreaseGapSpeed = 1.0f; 

    struct Debug
    {
        DirectX::XMFLOAT2 pos = {};
        DirectX::XMFLOAT2 scale = { 1,1 };
        float alpha = 1.0f;
    }debug;

};