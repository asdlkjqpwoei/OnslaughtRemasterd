#pragma once
#include <windows.h>
#include <xaudio2.h>
#include <winrt/base.h>
#include <array>
#include "Profile.h"

class Sound final
{
	public:
		Sound() = default;
		Sound(const Sound&) = delete;
		Sound& operator=(const Sound&) = delete;
		~Sound();

		void Initialize();
		void Play(int Id, const PlayerSettings& Settings, double X = 360);

	protected:
		static bool ReadClip(int Id, XAUDIO2_BUFFER& Buffer, float& Ratio);

	private:
		struct Channel
		{
			IXAudio2SourceVoice* Voice = nullptr;
			int Group = 0;
		};

		struct Sample
		{
			XAUDIO2_BUFFER Buffer{};
			float Ratio = 1;
			ULONGLONG LastStart = 0;
		};

		winrt::com_ptr<IXAudio2> Engine;
		IXAudio2MasteringVoice* Master = nullptr;
		std::array<Channel, 32> Voices{};
		std::array<Sample, 42> Clips{};
		UINT32 Channels = 0;
};
