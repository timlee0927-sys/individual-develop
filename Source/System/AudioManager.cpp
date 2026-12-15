#include "AudioManager.h"
#include <algorithm>
#include<imgui.h>

void AudioManager::Initialize()
{
    Finalize();
    auto load = [this](SoundID id, const char* filename)
        {
            const size_t index = static_cast<size_t>(id);

            sounds[index].reset(Audio::Instance().LoadAudioSource(filename));
        };

    // BGM
    load(SoundID::TitleBGM, "Data/Sound/titleBGM2.wav");
    load(SoundID::GameBGM, "Data/Sound/GameBGM2.wav");
    load(SoundID::Phase2BGM, "Data/Sound/phase2.wav");

    //Start button
    load(SoundID::StartSound, "Data/Sound/select.wav");

    // Player SE
    load(SoundID::PlayerAttack, "Data/Sound/playerAttack.wav");
    load(SoundID::PlayerExecution, "Data/Sound/PlayerExecution.wav");
    
    load(SoundID::PlayerHit, "Data/Sound/playerHit.wav");
    //load(SoundID::PlayerDodge, "Data/Sound/player_dodge.wav");
    load(SoundID::PlayerHurt, "Data/Sound/PlayerHurt.wav");

    //// Boss SE
    load(SoundID::BossWalk, "Data/Sound/BossWalk.wav");
    load(SoundID::BossAttack, "Data/Sound/BossAttack.wav");
    load(SoundID::BossBigExplosion, "Data/Sound/BossBigExplosion.wav");
    load(SoundID::BossShock, "Data/Sound/BossShock.wav");
    load(SoundID::BossGroundSlam, "Data/Sound/BossGroundSlam.wav");
    load(SoundID::BossCharge, "Data/Sound/BossCharge2.wav");

    load(SoundID::BossHit, "Data/Sound/BossHit.wav");
    load(SoundID::BossRoar, "Data/Sound/BossRoar.wav");
    load(SoundID::BossDeath, "Data/Sound/BossDeath.wav");
    load(SoundID::EnergyPillar, "Data/Sound/EnergyPillar.wav");
    for (auto& voice : funnelVoices)
    {
        voice.reset(Audio::Instance().LoadAudioSource("Data/Sound/FunnelShoot.wav"));
    }
    funnelVoiceIndex = 0;
}

void AudioManager::Finalize()
{
    StopAll();
    for (auto& sound : sounds)
    {
        sound.reset();
    }
    for (auto& voice : funnelVoices)
    {
        voice.reset();
    }

    funnelVoiceIndex = 0;
}

void AudioManager::Update()
{
    SetVolume(SoundID::TitleBGM, 0.5f);
    SetVolume(SoundID::GameBGM, 0.6f);
    SetVolume(SoundID::Phase2BGM, 0.6f);

    SetVolume(SoundID::PlayerAttack, 0.3f);
    SetVolume(SoundID::PlayerHurt, 0.4f);

    
    SetVolume(SoundID::BossBigExplosion, 0.2);
    SetVolume(SoundID::BossCharge, 0.7);
    SetVolume(SoundID::BossHit, 0.9f);
    //SetVolume(SoundID::BossCharge, debugVolume);
    //SetPlayBack(SoundID::BossCharge, debugPackBack);
}

AudioSource* AudioManager::Get(SoundID id) const
{
    const size_t index = static_cast<size_t>(id);

    if (index >= sounds.size())
        return nullptr;

    return sounds[index].get();
}

void AudioManager::Play(SoundID id, bool loop, bool restart)
{
    AudioSource* sound = Get(id);

    if (!sound)
        return;

    if (!restart && IsPlaying(id))
        return;

    sound->Play(loop);
}

void AudioManager::Stop(SoundID id)
{
    if (AudioSource* sound = Get(id))
    {
        sound->Stop();
    }

    if (currentBGM == id)
        currentBGM = SoundID::Count;
}

void AudioManager::StopAll()
{
    for (auto& sound : sounds)
    {
        if (sound)
            sound->Stop();
    }
    for (auto& voice : funnelVoices)
    {
        if (voice)
            voice->Stop();
    }
    currentBGM = SoundID::Count;
}

// 音量設定
void AudioManager::SetVolume(SoundID id, float volume)
{
    if (AudioSource* sound = Get(id))
    {
        volume = std::clamp(volume, 0.0f, 1.0f);
        sound->SetVolume(volume);
    }
}

void AudioManager::SetPlayBack(SoundID id, float PlaybackRate)
{
    if (AudioSource* sound = Get(id))
    {
        PlaybackRate = std::clamp(PlaybackRate, 0.0f, 1.0f);
        sound->SetSoundPlaybackRate(PlaybackRate);
    }
}

// 再生状態
bool AudioManager::IsPlaying(SoundID id) const
{
    AudioSource* sound = Get(id);
    return sound ? sound->IsPlaying() : false;
}

// BGM 再生
void AudioManager::PlayBGM(SoundID id)
{
    if (!Get(id))
        return;

    if (currentBGM == id && IsPlaying(id))
        return;

    StopBGM();

    Play(id, true, true);

    currentBGM = id;
}

// BGM 停止
void AudioManager::StopBGM()
{
    if (currentBGM == SoundID::Count)
        return;

    Stop(currentBGM);
}

void AudioManager::PlayFunnelShot(bool lastShot)
{
    AudioSource* sound = funnelVoices[funnelVoiceIndex].get();

    funnelVoiceIndex =
        (funnelVoiceIndex + 1) % funnelVoices.size();

    if (!sound)
        return;

    if (lastShot)
    {
        // 最後の 1 発: 低い音、長い音
        sound->SetSoundPlaybackRate(0.8f);
        sound->SetVolume(1.0f);
    }
    else
    {
        // 通常の連射: 通常の速度
        sound->SetSoundPlaybackRate(1.0f);
        sound->SetVolume(0.7f);
    }

    sound->Play(false);
}

void AudioManager::SetWalkVolume(float distance)
{
    float volume = (std::max)(0.0f, 1.0f - (distance / 10.0f));
    SetVolume(SoundID::BossWalk, volume);
}

void AudioManager::DrawDebugGUI()
{
    if (ImGui::Button("play"))
    {
        Play(SoundID::BossCharge);
    }
    ImGui::DragFloat("Volume", &debugVolume, 0.01f, 0.0f, 1.0f);
    ImGui::DragFloat("Packback", &debugPackBack, 0.01f, 0.0f, 1.0f);
}