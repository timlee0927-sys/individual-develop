#pragma once
#include <filesystem>
#include <string>
#include "Player/playerAnimation.h"
#include "Boss/bossAnimation.h"
#include"Camera/cameracontroller.h"

class CharacterAnimationController;

class AnimationEditor
{
public:
    void StopPreview();

    enum class Target
    {
        Player = 0,
        Enemy
    };

    explicit AnimationEditor(Target target = Target::Player) : m_target(target) {}
    void Draw(CharacterAnimationController& animation,
        const std::filesystem::path& profilePath, bool* open = nullptr);
    bool PreviewAction(CharacterAnimationController& animation, const std::string& actionName);

    bool IsPreviewing(const CharacterAnimationController& animation) const
    {return m_previewMode && m_previewAnimation == &animation;}

private:
    void DrawSequenceEditor(CharacterAnimationController& animation);
    bool StartSequencePreview(CharacterAnimationController& animation,
        float startSeconds = 0.0f, float stopSeconds = -1.0f, bool paused = false);

    bool m_testGameplayConditions = false;
    std::unordered_map<std::string, float> m_previewGameplayFloats;
    bool m_editSequences = false;
    std::string m_selectedSequence;
    std::string m_segmentSource;
    std::string m_sequenceStatus;
    char m_newSequenceName[128] = {};
    int m_selectedSegment = 0;
    float m_sequenceRate = 1.0f;
    float m_sequenceFPS = 30.0f;
    float m_previewStopTime = -1.0f;

    Target m_target = Target::Player;
    CharacterAnimationController* m_previewAnimation = nullptr;
    PlayerAnimation m_playerAnim;
    BossAnimation m_bossAnim;

    std::string m_selectedAction;
    char m_newActionName[128] = {};

    bool m_previewMode = false;
    bool m_autoPreview = true;
    std::string m_result;
    float m_additiveWeight = 1.0f;
    bool  m_isScrubbing = false;
    bool needSort = false;
    float m_timelinePreviewT = 0.0f;
    
};