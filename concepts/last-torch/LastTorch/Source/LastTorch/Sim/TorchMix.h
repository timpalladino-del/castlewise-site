// Which music and which air belong to this moment, and how loud. The host only plays what it is told.
#pragma once
#include "TorchHud.h"
#include <array>

namespace Torch
{
	enum Track { MusicHome, MusicRun, MusicUnder, MusicBoss, AirCliffs, AirOcean, AirUnder, AirStorm, AirTorch, AirNight, TrackCount };
	struct TrackInfo { const char* Id; float From; bool bMusic; };      // From: where it starts in the recording, so that a short level does not hear only the quiet beginning
	constexpr TrackInfo Tracks[TrackCount] = { { "music_home", 0.f, true }, { "music_run", 14.f, true }, { "music_under", 6.f, true }, { "music_boss", 0.f, true }, { "amb_cliffs", 0.f, false }, { "amb_ocean", 0.f, false }, { "amb_under", 0.f, false }, { "amb_storm", 0.f, false }, { "amb_torch", 0.f, false }, { "amb_night", 0.f, false } };
	using Levels = std::array<float, TrackCount>;

	/// How loud every track should be right now, 0..1. The host glides there. bTalking: someone speaks, so the music steps back.
	inline Levels Mix(const Game& G, Page Open, bool bTalking)
	{
		Levels V{}; const bool bTitle = G.Now == State::Title, bBoss = G.Foe().IsOn(); float Hush = 1.f;
		if (bTitle) { V[MusicHome] = Open == Page::Story ? .42f : .60f; if (Open == Page::Story) V[AirNight] = .34f; else V[AirCliffs] = .22f; V[AirTorch] = .10f; }
		else if (G.Now == State::Fallen) { V[AirNight] = .55f; V[MusicHome] = .22f; }
		else
		{
			const bool bHome = G.Now == State::Won && G.IsLast(); const Road R = G.Here(); if (G.Now == State::Paused) Hush = .28f;
			if (bHome) V[MusicHome] = .62f; else if (bBoss) V[MusicBoss] = .64f; else if (R == Road::Harbour) V[MusicHome] = G.Foe().Now == Battle::Phase::Over ? .55f : .30f; else if (G.Id == LevelHydra || R == Road::Causeway) V[MusicHome] = 0.f; else if (R == Road::Underworld) V[MusicUnder] = .56f; else V[MusicRun] = .56f;
			if (G.Now == State::Won && !bHome) V[MusicRun] *= .6f;
			const float Storm = R == Road::Causeway ? 1.f - G.Dawn : 0.f; V[AirStorm] = .42f * Storm; V[AirOcean] = R == Road::Ocean ? .42f : R == Road::Causeway ? .14f : 0.f; V[AirUnder] = R == Road::Underworld ? .42f : 0.f; V[AirCliffs] = R == Road::Cliffs ? .30f : 0.f; if (R == Road::Harbour) { V[AirNight] = .40f * (1.f - G.Dawn); V[AirOcean] = .26f; } V[AirTorch] = .05f + .09f * G.Flame;
		}
		if (bTalking) for (int i = MusicHome; i <= MusicBoss; ++i) V[static_cast<size_t>(i)] *= .45f;
		if (G.Flash > .25f) for (int i = MusicHome; i <= MusicBoss; ++i) V[static_cast<size_t>(i)] *= .6f;      // room for the thunder
		for (float& A : V) A *= Hush;
		return V;
	}

	/// Recordings that exist more than once, so that no two steps or roars in a row are the same.
	inline int TakesOf(const std::string& Id)
	{
		static const struct { const char* Id; int N; } Many[] = { { "step", 6 }, { "roar", 3 }, { "giant", 3 }, { "chirp", 4 }, { "squeak", 2 }, { "screech", 2 }, { "effort", 3 }, { "ouch", 2 }, { "thunder", 3 } };
		for (const auto& M : Many) if (Id == M.Id) return M.N;
		return 1;
	}
	constexpr const char* EffectIds[] = { "step", "jump", "land", "slide", "swish", "whoosh", "ember", "relic", "chosen", "fork", "start", "clear", "dash", "smash", "hit", "hurt", "out", "light", "fire", "splash", "rumble", "roar", "warn", "chain", "charge", "thunder", "wave", "effort", "ouch", "yell", "screech", "chirp", "squeak", "cheer", "fly", "shield", "stone", "giant", "gong", "ember1", "ember2", "ember3", "ember4", "ember5", "ember6", "ember7", "roll", "shrine" };
}
