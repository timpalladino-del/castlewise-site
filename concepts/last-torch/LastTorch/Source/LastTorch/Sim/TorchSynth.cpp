#include "TorchSynth.h"

namespace Torch
{
	enum class Wave { Sine, Square, Saw };

	static float Shape(Wave W, float P) { return W == Wave::Sine ? std::sin(P * 6.2831853f) : W == Wave::Square ? (P < 0.5f ? 1.f : -1.f) : 2.f * P - 1.f; }
	static int16_t Pack(float V) { return static_cast<int16_t>(Clamp(V, -1.f, 1.f) * 32767.f); }

	static SoundClip Sweep(const char* Id, float Seconds, float F0, float F1, Wave W, float Volume)
	{
		SoundClip C{ Id, {} }; const int N = static_cast<int>(Seconds * SoundRate); C.Samples.reserve(static_cast<size_t>(N)); double Phase = 0.;
		for (int i = 0; i < N; ++i)
		{
			const float T = static_cast<float>(i) / static_cast<float>(N);
			Phase += F0 * std::pow(F1 / F0, T) / SoundRate;
			C.Samples.push_back(Pack(Shape(W, static_cast<float>(Phase - std::floor(Phase))) * std::exp(-4.5f * T) * (1.f - T) * Volume * 0.5f));
		}
		return C;
	}

	static SoundClip Arpeggio(const char* Id, std::initializer_list<float> Notes, float NoteSeconds, Wave W, float Volume)
	{
		SoundClip C{ Id, {} }; const int N = static_cast<int>(NoteSeconds * SoundRate);
		for (float F : Notes)
		{
			double Phase = 0.;
			for (int i = 0; i < N; ++i) { const float T = static_cast<float>(i) / static_cast<float>(N); Phase += F / SoundRate; C.Samples.push_back(Pack(Shape(W, static_cast<float>(Phase - std::floor(Phase))) * std::exp(-3.f * T) * (1.f - T * T * T) * Volume * 0.5f)); }
		}
		return C;
	}

	std::vector<SoundClip> MakeSounds()
	{
		std::vector<SoundClip> S;
		S.push_back(Sweep("jump", 0.16f, 300.f, 640.f, Wave::Square, 0.5f));
		S.push_back(Sweep("slide", 0.14f, 220.f, 110.f, Wave::Saw, 0.35f));
		S.push_back(Sweep("coin", 0.09f, 1100.f, 1700.f, Wave::Sine, 0.5f));
		S.push_back(Sweep("power", 0.28f, 400.f, 1400.f, Wave::Square, 0.45f));
		S.push_back(Sweep("smash", 0.22f, 180.f, 60.f, Wave::Saw, 0.7f));
		S.push_back(Sweep("crash", 0.5f, 140.f, 35.f, Wave::Saw, 0.9f));
		S.push_back(Sweep("revive", 0.35f, 330.f, 990.f, Wave::Square, 0.45f));
		S.push_back(Arpeggio("clear", { 660.f, 880.f, 1320.f }, 0.13f, Wave::Square, 0.45f));
		S.push_back(Sweep("ui", 0.06f, 900.f, 1200.f, Wave::Sine, 0.3f));
		S.push_back(Sweep("land", 0.07f, 160.f, 90.f, Wave::Saw, 0.35f));
		S.push_back(Sweep("whoosh", 0.14f, 1400.f, 350.f, Wave::Saw, 0.22f));
		S.push_back(Sweep("rumble", 0.9f, 70.f, 28.f, Wave::Saw, 0.6f));                 // the Shadow passing overhead
		return S;
	}
}
