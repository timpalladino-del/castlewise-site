#include "TorchSynth.h"
#include <algorithm>

namespace Torch
{
	namespace
	{
		using Track = std::vector<float>;
		constexpr float Tau = 6.2831853f, Rate = static_cast<float>(SoundRate);
		size_t At(float Seconds) { return static_cast<size_t>(std::max(0.f, Seconds) * Rate); }
		float Bell(float T, float Up, float Down) { return (1.f - std::exp(-T / Up)) * std::exp(-T / Down); }

		/// Adds a sound to a track. A looping track wraps round, so tails carry over the seam.
		void Mix(Track& To, const Track& From, float Seconds, float Volume, bool bWrap = false)
		{
			const size_t S = At(Seconds), N = To.size();
			for (size_t i = 0; i < From.size(); ++i) { size_t k = S + i; if (k >= N) { if (!bWrap) break; k %= N; } To[k] += From[i] * Volume; }
		}

		/// Noise through a filter whose centre slides from A to B: wind, water, fire, breath.
		Track Hiss(float Seconds, float A, float B, float Narrow, float Up, float Down, uint64_t Seed)
		{
			Track O(At(Seconds)); Random R(Seed); float Low = 0.f, Band = 0.f;
			for (size_t i = 0; i < O.size(); ++i)
			{
				const float T = static_cast<float>(i) / Rate, K = T / Seconds, F = 2.f * std::sin(3.14159f * std::min(9000.f, A * std::pow(B / A, K)) / Rate);
				Low += F * Band; const float High = R.Range(-1.f, 1.f) - Low - Narrow * Band; Band += F * High;
				O[i] = Band * Bell(T, Up, Down) * std::min(1.f, (1.f - K) * 12.f);
			}
			return O;
		}

		/// A tone that slides, with a chosen amount of overtones.
		Track Tone(float Seconds, float A, float B, float Up, float Down, float Rich = 0.f, float Shake = 0.f)
		{
			Track O(At(Seconds)); double P = 0.;
			for (size_t i = 0; i < O.size(); ++i)
			{
				const float T = static_cast<float>(i) / Rate, K = T / Seconds; P += static_cast<double>(A * std::pow(B / A, K) * (1.f + Shake * std::sin(T * Tau * 27.f) + Shake * .6f * std::sin(T * Tau * 41.f))) / SoundRate;
				const float X = static_cast<float>(P - std::floor(P)) * Tau; O[i] = (std::sin(X) + Rich * (.5f * std::sin(2.f * X) + .33f * std::sin(3.f * X) + .25f * std::sin(4.f * X) + .2f * std::sin(5.f * X))) * Bell(T, Up, Down) * std::min(1.f, (1.f - K) * 12.f);
			}
			return O;
		}

		/// A plucked string (Karplus and Strong): noise going round a loop as long as one wave, losing its edge each time.
		Track Pluck(float Hz, float Seconds, float Bright, uint64_t Seed)
		{
			Track O(At(Seconds)); Random R(Seed); const float Len = Rate / Hz - .5f; const size_t N = static_cast<size_t>(Len); const float Part = Len - static_cast<float>(N); Track Loop(N + 2); float Soft = 0.f;
			for (float& V : Loop) { Soft += Bright * (R.Range(-1.f, 1.f) - Soft); V = Soft; }
			size_t k = 0; const size_t M = Loop.size(); float Old = 0.f;
			for (float& V : O) { const float X = Loop[k] * (1.f - Part) + Loop[(k + 1) % M] * Part; V = X; Loop[k] = .5f * (X + Old) * .9975f; Old = X; k = (k + 1) % M; }
			for (size_t i = 0; i < O.size(); ++i) O[i] *= std::min(1.f, static_cast<float>(O.size() - i) / 2000.f) * 1.6f;
			return O;
		}

		Track Drum(float Hz, float Down, float Slap, uint64_t Seed) { Track O = Tone(Down * 5.f, Hz * 1.7f, Hz * .8f, .001f, Down); Mix(O, Hiss(.09f, 2600.f, 900.f, .9f, .0005f, .018f, Seed), 0.f, Slap); return O; }
		float Note(int Semitones) { return 146.83f * std::pow(2.f, static_cast<float>(Semitones) / 12.f); }       // from D

		SoundClip Done(const char* Id, Track T, float Peak, bool bLoop = false)
		{
			float Top = 1e-6f; for (float V : T) Top = std::max(Top, std::fabs(V)); SoundClip C{ Id, {}, bLoop }; C.Samples.reserve(T.size());
			for (float V : T) { const float X = std::tanh(V / Top * 1.25f) / std::tanh(1.25f); C.Samples.push_back(static_cast<int16_t>(Clamp(X * Peak, -1.f, 1.f) * 32767.f)); }
			return C;
		}
		Track Layers(float Seconds, std::initializer_list<std::pair<Track, std::pair<float, float>>> L) { Track O(At(Seconds)); for (const auto& P : L) Mix(O, P.first, P.second.first, P.second.second); return O; }
		Track Chime(std::initializer_list<int> Notes, float Gap, float Ring, float Bright) { Track O(At(Gap * static_cast<float>(Notes.size()) + Ring)); float T = 0.f; uint64_t S = 3; for (int N : Notes) { Mix(O, Pluck(Note(N), Ring, Bright, S++), T, .8f); Mix(O, Tone(Ring, Note(N + 12), Note(N + 12), .002f, Ring * .25f), T, .25f); T += Gap; } return O; }

		/// Lyre, frame drums and a low drone. Eight bars of four, in the old mode on D that has the flat second.
		Track Music(bool bBoss)
		{
			const float Beat = 60.f / (bBoss ? 148.f : 126.f), Bar = Beat * 4.f; Track O(At(Bar * 16.f));
			static const int Roots[2][8] = { { 0, 0, -2, -4, 0, 3, -2, 0 }, { 0, 0, 1, 0, -4, -2, 1, 0 } };
			static const int Shape[2][5] = { { 0, 7, 12, 15, 19 }, { 0, 7, 12, 13, 19 } }; static const int Walk[2][8] = { { 0, 2, 1, 2, 3, 2, 4, 2 }, { 0, 2, 3, 2, 1, 2, 3, 4 } };
			static const int Tune[2][16] = { { 12, 99, 15, 17, 19, 99, 17, 15, 14, 99, 10, 12, 12, 99, 99, 99 }, { 12, 13, 12, 99, 16, 13, 12, 99, 19, 17, 16, 13, 12, 99, 99, 99 } };
			const size_t M = bBoss ? 1 : 0; uint64_t Seed = 11;
			const Track Deep = Drum(bBoss ? 52.f : 62.f, .16f, .25f, 5), Mid = Drum(118.f, .07f, .5f, 6), Tick = Hiss(.07f, 6200.f, 5200.f, .7f, .0005f, .016f, 7);
			for (int B = 0; B < 16; ++B)
			{
				const float T0 = Bar * static_cast<float>(B); const int Root = Roots[M][B % 8];
				for (int i = 0; i < 8; ++i) Mix(O, Pluck(Note(Root + Shape[M][Walk[M][i]] - (bBoss ? 12 : 0)), 1.4f, i % 4 == 0 ? .55f : .32f, Seed++), T0 + Beat * .5f * static_cast<float>(i), i % 4 == 0 ? .50f : .34f, true);
				if (B >= 4) for (int i = 0; i < 8; ++i) { const int N = Tune[M][static_cast<size_t>((B % 2) * 8 + i)]; if (N != 99) { Mix(O, Pluck(Note(N + (B % 8 >= 6 ? 12 : 0) + (B % 4 >= 2 && !bBoss ? 2 : 0) * 0), 2.f, .7f, Seed++), T0 + Beat * .5f * static_cast<float>(i), .62f, true); Mix(O, Tone(Beat * .8f, Note(N), Note(N), .03f, .22f, .25f), T0 + Beat * .5f * static_cast<float>(i), .12f, true); } }
				static const float Low[2][4] = { { 0.f, 1.5f, 2.f, 3.5f }, { 0.f, .75f, 2.f, 2.75f } }; for (float L : Low[M]) Mix(O, Deep, T0 + Beat * L, bBoss ? 1.05f : .72f, true);
				for (float L : { 1.f, 3.f }) Mix(O, Mid, T0 + Beat * L, bBoss ? .62f : .40f, true); if (B % 4 == 3) for (int i = 0; i < 4; ++i) Mix(O, Mid, T0 + Beat * (3.f + .25f * static_cast<float>(i)), .3f + .1f * static_cast<float>(i), true);
				for (int i = 0; i < 16; ++i) Mix(O, Tick, T0 + Beat * .25f * static_cast<float>(i), (i % 4 == 2 ? .16f : .07f), true);
				Mix(O, Tone(Bar * 1.05f, Note(Root - 24), Note(Root - 24), .25f, 30.f, .55f), T0, bBoss ? .20f : .12f, true); Mix(O, Tone(Bar * 1.05f, Note(Root - 17), Note(Root - 17), .3f, 30.f, .3f), T0, .07f, true);
			}
			return O;
		}
	}

	std::vector<SoundClip> MakeSounds()
	{
		std::vector<SoundClip> S; auto Add = [&S](const char* Id, Track T, float Peak) { S.push_back(Done(Id, std::move(T), Peak)); };
		Add("step", Layers(.10f, { { Hiss(.08f, 900.f, 500.f, .8f, .001f, .016f, 1), { 0.f, 1.f } }, { Tone(.07f, 130.f, 80.f, .001f, .018f), { 0.f, .6f } } }), .16f);
		Add("jump", Layers(.3f, { { Hiss(.28f, 500.f, 1900.f, .7f, .03f, .09f, 2), { 0.f, 1.f } }, { Tone(.2f, 240.f, 420.f, .01f, .06f), { 0.f, .35f } } }), .38f);
		Add("land", Layers(.24f, { { Hiss(.14f, 700.f, 260.f, .8f, .001f, .035f, 3), { 0.f, 1.f } }, { Tone(.18f, 110.f, 56.f, .001f, .045f), { 0.f, 1.f } } }), .42f);
		Add("slide", Hiss(.55f, 1500.f, 700.f, .6f, .02f, .20f, 4), .36f);
		Add("swish", Hiss(.22f, 800.f, 2600.f, .5f, .03f, .06f, 5), .28f);
		Add("whoosh", Hiss(.42f, 400.f, 1500.f, .4f, .09f, .11f, 6), .42f);
		Add("ember", Chime({ 24, 31 }, .05f, .35f, .6f), .30f);
		Add("relic", Chime({ 12, 16, 19, 24, 28, 31 }, .07f, 1.1f, .7f), .6f);
		Add("chosen", Chime({ 12, 19, 24 }, .08f, .8f, .6f), .5f);
		Add("fork", Layers(1.1f, { { Chime({ 7, 12 }, .16f, .9f, .6f), { 0.f, 1.f } }, { Tone(1.f, Note(-12), Note(-12), .05f, .4f, .6f), { 0.f, .4f } } }), .5f);
		Add("start", Layers(1.3f, { { Chime({ 0, 7, 12, 19 }, .09f, .9f, .6f), { 0.f, 1.f } }, { Hiss(.9f, 300.f, 2200.f, .6f, .1f, .25f, 7), { 0.f, .7f } } }), .6f);
		Add("clear", Layers(2.2f, { { Chime({ 0, 7, 12, 16, 19, 24 }, .10f, 1.4f, .7f), { 0.f, 1.f } }, { Drum(60.f, .2f, .3f, 8), { 0.f, .8f } } }), .7f);
		Add("dash", Layers(1.2f, { { Hiss(1.f, 300.f, 5200.f, .35f, .06f, .30f, 8), { 0.f, 1.f } }, { Tone(.9f, 90.f, 900.f, .02f, .3f, 1.f, .05f), { 0.f, .35f } }, { Hiss(.16f, 7000.f, 3000.f, .8f, .0005f, .05f, 9), { 0.f, 1.4f } }, { Drum(48.f, .2f, .6f, 10), { 0.f, 1.2f } } }), .75f);
		Add("smash", Layers(.8f, { { Hiss(.6f, 2400.f, 260.f, .8f, .001f, .10f, 11), { 0.f, 1.2f } }, { Drum(56.f, .13f, .8f, 12), { 0.f, 1.3f } }, { Hiss(.3f, 1200.f, 500.f, .5f, .002f, .05f, 13), { .09f, .7f } }, { Hiss(.3f, 900.f, 400.f, .5f, .002f, .05f, 14), { .19f, .5f } } }), .8f);
		Add("hit", Layers(.9f, { { Drum(44.f, .17f, 1.2f, 15), { 0.f, 1.5f } }, { Hiss(.25f, 3800.f, 500.f, .7f, .0005f, .045f, 16), { 0.f, 1.2f } }, { Tone(.5f, 320.f, 60.f, .001f, .09f, .8f), { 0.f, .5f } } }), .95f);
		Add("hurt", Layers(.6f, { { Drum(80.f, .08f, .9f, 17), { 0.f, 1.f } }, { Hiss(.5f, 2200.f, 500.f, .6f, .002f, .13f, 18), { 0.f, .8f } }, { Tone(.3f, 300.f, 140.f, .004f, .08f, .6f), { 0.f, .35f } } }), .65f);
		Add("out", Layers(1.8f, { { Hiss(1.2f, 4200.f, 500.f, .5f, .01f, .35f, 19), { 0.f, 1.f } }, { Chime({ 7, 3, 0, -12 }, .22f, 1.f, .4f), { .1f, .6f } } }), .6f);
		Add("light", Layers(.7f, { { Hiss(.6f, 250.f, 1600.f, .6f, .03f, .15f, 20), { 0.f, 1.f } }, { Tone(.4f, 70.f, 120.f, .02f, .12f), { 0.f, .6f } } }), .34f);
		Add("fire", Layers(1.7f, { { Hiss(1.6f, 260.f, 900.f, .45f, .12f, .55f, 21), { 0.f, 1.2f } }, { Hiss(1.5f, 1800.f, 2600.f, .8f, .2f, .4f, 22), { 0.f, .4f } }, { Tone(1.4f, 60.f, 44.f, .1f, .5f, .8f, .2f), { 0.f, .6f } } }), .75f);
		Add("splash", Layers(1.5f, { { Hiss(1.3f, 1500.f, 420.f, .7f, .01f, .28f, 23), { 0.f, 1.2f } }, { Hiss(1.1f, 4200.f, 2400.f, .9f, .05f, .30f, 24), { .08f, .5f } }, { Drum(40.f, .18f, .2f, 25), { 0.f, .9f } } }), .7f);
		Add("rumble", Layers(2.4f, { { Hiss(2.3f, 90.f, 60.f, .4f, .4f, .9f, 26), { 0.f, 2.f } }, { Tone(2.2f, 46.f, 34.f, .3f, .8f, .6f, .1f), { 0.f, 1.f } } }), .7f);
		Add("roar", Layers(1.9f, { { Tone(1.7f, 170.f, 62.f, .09f, .55f, 1.5f, .30f), { 0.f, 1.f } }, { Tone(1.6f, 121.f, 47.f, .12f, .5f, 1.5f, .24f), { .03f, .9f } }, { Hiss(1.6f, 900.f, 320.f, .5f, .1f, .45f, 27), { 0.f, 1.1f } } }), .9f);
		Add("warn", Layers(.5f, { { Tone(.2f, 620.f, 620.f, .004f, .06f, .7f), { 0.f, 1.f } }, { Tone(.25f, 620.f, 620.f, .004f, .07f, .7f), { .16f, 1.f } } }), .38f);
		// the gods, the chain of points and the two of them: recordings take the place of most of these (ArtSource/Sound)
		Add("chain", Chime({ 19, 24, 31 }, .05f, .6f, .7f), .42f); Add("charge", Layers(1.2f, { { Tone(1.1f, 110.f, 760.f, .3f, 1.f, .7f, .04f), { 0.f, .6f } }, { Hiss(1.1f, 900.f, 5200.f, .6f, .4f, .8f, 31), { 0.f, .5f } } }), .42f);
		Add("thunder", Layers(2.2f, { { Hiss(.3f, 7000.f, 1200.f, .7f, .0005f, .06f, 32), { 0.f, 1.3f } }, { Hiss(2.1f, 260.f, 70.f, .4f, .01f, .6f, 33), { .03f, 1.8f } } }), .85f); Add("wave", Hiss(1.9f, 300.f, 1700.f, .5f, .5f, .6f, 34), .6f);
		Add("effort", Hiss(.2f, 1100.f, 800.f, .3f, .01f, .05f, 35), .2f); Add("ouch", Tone(.25f, 520.f, 330.f, .01f, .08f, .7f), .3f); Add("yell", Tone(.45f, 420.f, 640.f, .03f, .2f, .9f, .01f), .4f); Add("screech", Tone(.8f, 2100.f, 1500.f, .02f, .3f, .8f, .08f), .4f); Add("chirp", Tone(.2f, 2300.f, 3100.f, .01f, .05f, .2f), .25f);
		S.push_back(Done("music_run", Music(false), .62f, true)); S.push_back(Done("music_boss", Music(true), .66f, true));
		return S;
	}
}
