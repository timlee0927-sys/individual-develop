#pragma once
#include "BossAI.h"
#include "Animation/AnimationController.h"
#include "Character/EventDispatcher.h"


struct BossAnimationInput
{
    BossIntent intent = BossIntent::Idle;
    bool moving = false;
};

class BossAnimation
{
public:
    void Configure(CharacterAnimationController& animation);
    void Update(const BossAnimationInput& input);
    bool IsAttacking() const;
    bool IsBusyAttack() const;
    void ProcessAnimationEvent();

    void PlayAdditiveAction(float force = 1.0f);

    void DrawDebugGUI();
    EventDispatcher& GetEventDispatcher() { return m_eventDispatcher; }

private:
    CharacterAnimationController* m_animation = nullptr;
    EventDispatcher m_eventDispatcher;

};