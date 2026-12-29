#include "Sound.h"
#include <algorithm>
#include <cmath>
#include <cstring>

static constexpr DWORD MixRate = 48000;

Sound::~Sound()
{
	for (const Channel& Slot : Voices)
	{
		if (Slot.Voice)
		{
			Slot.Voice->DestroyVoice();
		}
	}

	if (Master)
	{
		Master->DestroyVoice();
	}
}

void Sound::Initialize()
{
	if (Master || FAILED(XAudio2Create(Engine.put())) || FAILED(Engine->CreateMasteringVoice(&Master)))
	{
		return;
	}

	XAUDIO2_VOICE_DETAILS Details{};
	Master->GetVoiceDetails(&Details);
	Channels = Details.InputChannels;
	const WAVEFORMATEX Format{WAVE_FORMAT_PCM, 1, MixRate, MixRate * 2, 2, 16, 0};

	for (Channel& Slot : Voices)
	{
		if (FAILED(Engine->CreateSourceVoice(&Slot.Voice, &Format)))
		{
			break;
		}
	}

	for (int Id = 951; Id <= 992; ++Id)
	{
		Sample& Clip = Clips[Id - 951];
		ReadClip(Id, Clip.Buffer, Clip.Ratio);
	}
}

void Sound::Play(int Id, const PlayerSettings& Settings, double X)
{
	if (!Master || !Settings.Sound || Settings.SoundVolume <= 0 || Id < 951 || Id > 992 || !std::isfinite(X))
	{
		return;
	}

	// Variants share one budget. Only audio uses wall time, including when the game is accelerated.
	const int Group = Id >= 961 && Id <= 963 ? 961 : Id == 976 ? 975 : Id == 989 ? 988 : Id;
	const bool Alert = (Id >= 952 && Id <= 954) || Id == 960 || Id == 968 || Id == 977;
	const bool Heavy = Group == 961 || Group >= 987;
	const ULONGLONG Interval = Alert ? 120 : Heavy ? 75 : Group == 971 ? 45 : 30;
	const ULONGLONG Now = GetTickCount64();
	Sample& Budget = Clips[Group - 951];
	const Sample& Clip = Clips[Id - 951];

	if (!Clip.Buffer.AudioBytes || (Budget.LastStart && Now - Budget.LastStart < Interval))
	{
		return;
	}

	Channel* Free = nullptr;
	int Active = 0;
	int Playing = 0;

	for (Channel& Slot : Voices)
	{
		if (!Slot.Voice)
		{
			break;
		}

		XAUDIO2_VOICE_STATE State{};
		Slot.Voice->GetState(&State, XAUDIO2_VOICE_NOSAMPLESPLAYED);

		if (State.BuffersQueued)
		{
			++Active;
			Playing += Slot.Group == Group;
		}
		else if (!Free)
		{
			Free = &Slot;
		}
	}

	// Leave headroom and reserve voices for base damage, wave and life warnings.
	if (!Free || (!Alert && Active >= 24) || Playing >= (Alert ? 1 : Heavy ? 3 : 4))
	{
		return;
	}

	IXAudio2SourceVoice* Voice = Free->Voice;
	const float Gain = Alert ? 0.005f : 0.0045f / std::sqrt(1.0f + Active * 0.18f);

	if (FAILED(Voice->SetFrequencyRatio(Clip.Ratio)) ||
		FAILED(Voice->SetVolume(std::clamp(Settings.SoundVolume, 0, 100) * Gain)))
	{
		return;
	}

	if (Channels == 2)
	{
		const float Pan = static_cast<float>(std::clamp((X - 360) * Settings.SoundPan / 720, -1.0, 1.0));
		const float Matrix[] = {std::sqrt(0.5f * (1 - Pan)), std::sqrt(0.5f * (1 + Pan))};

		if (FAILED(Voice->SetOutputMatrix(Master, 1, 2, Matrix)))
		{
			return;
		}
	}

	if (FAILED(Voice->SubmitSourceBuffer(&Clip.Buffer)))
	{
		return;
	}

	if (FAILED(Voice->Start()))
	{
		Voice->FlushSourceBuffers();
		return;
	}

	Free->Group = Group;
	Budget.LastStart = Now;
}

bool Sound::ReadClip(int Id, XAUDIO2_BUFFER& Buffer, float& Ratio)
{
	const HRSRC Asset = FindResourceW(nullptr, MAKEINTRESOURCEW(Id), RT_RCDATA);

	if (!Asset)
	{
		return false;
	}

	const BYTE* Bytes = static_cast<const BYTE*>(LockResource(LoadResource(nullptr, Asset)));
	const std::size_t End = SizeofResource(nullptr, Asset);

	if (!Bytes || End < 12 || std::memcmp(Bytes, "RIFF", 4) || std::memcmp(Bytes + 8, "WAVE", 4))
	{
		return false;
	}

	bool Ready = false;
	std::size_t Offset = 12;

	while (Offset + 8 <= End)
	{
		DWORD Length = 0;
		std::memcpy(&Length, Bytes + Offset + 4, 4);

		if (Length > End - Offset - 8)
		{
			return false;
		}

		const BYTE* Data = Bytes + Offset + 8;

		if (!std::memcmp(Bytes + Offset, "fmt ", 4) && Length >= 16)
		{
			WAVEFORMATEX Format{};
			std::memcpy(&Format, Data, 16);

			if (Format.wFormatTag != WAVE_FORMAT_PCM || Format.nChannels != 1 || Format.wBitsPerSample != 16 ||
				Format.nBlockAlign != 2 || (Format.nSamplesPerSec != MixRate && Format.nSamplesPerSec != 22050))
			{
				return false;
			}

			Ratio = static_cast<float>(Format.nSamplesPerSec) / MixRate;
			Ready = true;
		}
		else if (Ready && !std::memcmp(Bytes + Offset, "data", 4) && Length && Length % 2 == 0)
		{
			Buffer.AudioBytes = Length;
			Buffer.pAudioData = Data;
			Buffer.Flags = XAUDIO2_END_OF_STREAM;
			return true;
		}

		Offset += 8 + Length + Length % 2;
	}

	return false;
}
