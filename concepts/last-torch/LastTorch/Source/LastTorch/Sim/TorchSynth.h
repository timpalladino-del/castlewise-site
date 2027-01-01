// Every sound and both pieces of music as formulas. Tools/make_audio.cpp writes them to WAV files for the import step.
#pragma once
#include "TorchTypes.h"

namespace Torch
{
	struct SoundClip { const char* Id; std::vector<int16_t> Samples; bool bLoop = false; };
	constexpr int SoundRate = 44100;
	std::vector<SoundClip> MakeSounds();
}
