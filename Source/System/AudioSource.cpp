#include "Misc.h"
#include "System/AudioSource.h"

// コンストラクタ
AudioSource::AudioSource(IXAudio2* xaudio, std::shared_ptr<AudioResource>& resource)
	: resource(resource)
{
	HRESULT hr;

	// ソースボイスを生成
	hr = xaudio->CreateSourceVoice(&sourceVoice, &resource->GetWaveFormat());
	_ASSERT_EXPR(SUCCEEDED(hr), HRTrace(hr));
}

// デストラクタ
AudioSource::~AudioSource()
{
	if (sourceVoice != nullptr)
	{
		sourceVoice->DestroyVoice();
		sourceVoice = nullptr;
	}
}

// 再生
void AudioSource::Play(bool loop)
{
	if (!sourceVoice)
		return;

   	Stop();

	// ソースボイスにデータを送信
	XAUDIO2_BUFFER buffer = { };
	buffer.AudioBytes = resource->GetAudioBytes();
	buffer.pAudioData = resource->GetAudioData();
	buffer.LoopCount = loop ? XAUDIO2_LOOP_INFINITE : 0;
	buffer.Flags = XAUDIO2_END_OF_STREAM;
	
	sourceVoice->SubmitSourceBuffer(&buffer);

	HRESULT hr = sourceVoice->Start();
	_ASSERT_EXPR(SUCCEEDED(hr), HRTrace(hr));
	//sourceVoice->SetVolume(1.0f);
}

bool AudioSource::IsPlaying() const
{
	if (!sourceVoice)
		return false;

	XAUDIO2_VOICE_STATE state = {};
	sourceVoice->GetState(&state);

	return state.BuffersQueued > 0;
}

// 停止
void AudioSource::Stop()
{
	if (!sourceVoice)
		return;
	sourceVoice->FlushSourceBuffers();
	sourceVoice->Stop();
}

// 音量設定
void AudioSource::SetVolume(float volume)
{
	if (sourceVoice)
		sourceVoice->SetVolume(volume);
}

void AudioSource::SetSoundPlaybackRate(float rate)
{
	if (sourceVoice)
	{
		sourceVoice->SetFrequencyRatio(rate);
	}
}