#pragma once
#include <array>
#include <memory>
#include "Audio.h"

enum class SoundID
{
    // BGM
    StartSound,
    TitleBGM,
    GameBGM,
    Phase2BGM,

    // Player SE
    PlayerAttack,
    PlayerHit,
    PlayerExecution,
    PlayerHurt,

    // Boss SE
    BossWalk,
    BossAttack,
    BossBigExplosion,
    BossShock,
    BossGroundSlam,

    BossCharge,
    BossRoar,
    BossHit,

    BossDeath,

    FunnelShoot,
    EnergyPillar,
    Count
};

class AudioManager
{
public:
    void Initialize();
    void Update();
    void Finalize();

    void Play(SoundID id, bool loop = false, bool restart = false);
    void Stop(SoundID id);
    void StopAll();
    void SetVolume(SoundID id, float volume);
    void SetPlayBack(SoundID id, float volume);
    bool IsPlaying(SoundID id) const;

    void PlayBGM(SoundID id);
    void StopBGM();

    void PlayFunnelShot(bool lastShot = false);
    void SetWalkVolume(float distance);

    void DrawDebugGUI();

private:
    AudioManager() {};
    ~AudioManager() {};

    AudioManager(const AudioManager&) = delete;
    AudioManager& operator=(const AudioManager&) = delete;
    AudioSource* Get(SoundID id) const;
    static constexpr size_t SoundCount = static_cast<size_t>(SoundID::Count);

    std::array<std::unique_ptr<AudioSource>, SoundCount> sounds;
    SoundID currentBGM = SoundID::Count;

    static constexpr size_t FunnelVoiceCount = 10;
    std::array<std::unique_ptr<AudioSource>, FunnelVoiceCount> funnelVoices;
    size_t funnelVoiceIndex = 0;

    float debugVolume = 1.0f;
    float debugPackBack = 1.0f;
public:
    static AudioManager& Instance()
    {
        static AudioManager instance;
        return instance;
    }

};