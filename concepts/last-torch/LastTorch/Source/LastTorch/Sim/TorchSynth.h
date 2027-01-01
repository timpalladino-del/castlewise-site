// The game's sound effects as formulas. Tools/make_audio.cpp writes them to WAV files for the import step.
#pragma once
#include "TorchTypes.h"

namespace Torch
{
	struct SoundClip { const char* Id; std::vector<int16_t> Samples; };
	constexpr int SoundRate = 44100;
	std::vector<SoundClip> MakeSounds();
}
