#include "InkStory.h"

namespace InkRun
{
	Mood Lerp(const Mood& A, const Mood& B, float T)
	{
		return { Lerp(A.SunTo, B.SunTo, T), Lerp(A.Sun, B.Sun, T), Lerp(A.SunPower, B.SunPower, T), Lerp(A.Ambient, B.Ambient, T), Lerp(A.AmbientPower, B.AmbientPower, T),
			Lerp(A.Haze, B.Haze, T), Lerp(A.Sky, B.Sky, T), Lerp(A.Lift, B.Lift, T), Lerp(A.Lamps, B.Lamps, T), Lerp(A.Windows, B.Windows, T) };
	}

	namespace Story
	{
		const char* const Build = "new look, build 1";   // bump on every push so screenshots show which code is running

		const std::array<Area, 3> Areas = { {
			{ "CHAPTER 1", "DOWNTOWN",    Colour(.93f, .16f, .25f) },
			{ "CHAPTER 2", "THE HARBOR",  Colour(.98f, .52f, .10f) },
			{ "CHAPTER 3", "NIGHT ALLEY", Colour(.45f, .24f, .95f) },
		} };

		const std::array<Mood, 3> Moods = { {
			{ { .34f, -1.05f, .52f }, Colour(1.f, .98f, .94f), 4.6f, Colour(.706f, .831f, .957f), 1.35f, Colour(.749f, .863f, .949f), Colour(1.f, 1.f, 1.f), .34f, 1.f, 0.f },            // noon
			{ { -.80f, -.62f, .70f }, Colour(1.f, .74f, .47f), 5.4f, Colour(.86f, .74f, .88f), 1.05f, Colour(.98f, .76f, .60f), Colour(1.f, .80f, .66f), .30f, 1.6f, .35f },             // sundown
			{ { .55f, -1.00f, .60f }, Colour(.66f, .74f, 1.f), 2.3f, Colour(.50f, .48f, .90f), 1.05f, Colour(.27f, .22f, .52f), Colour(.34f, .33f, .68f), .10f, 1.8f, 1.f },             // night, under neon
		} };

		const std::array<Outfit, 3> Outfits = { {
			{ "default",  "Street",   "The red jacket he always wears", 0,   Colour(.86f, .12f, .16f) },
			{ "delivery", "Courier",  "Bright yellow, hard to miss",    300, Colour(1.f, .72f, .08f) },
			{ "ronin",    "Midnight", "Electric blue for the night",    800, Colour(.10f, .30f, 1.f) },
		} };

		const std::array<const char*, 3> ColdOpen = { { "The city never sleeps. Neither does the Smudge Crew.", "Nozomi has something of theirs.", "Run." } };

		const std::array<const char*, 2> RevivePanels = { {
			"Nozomi never saw it coming. The city doesn't wait for anyone.",
			"Somewhere behind him, the gang is laughing. Above them, the shadow gets closer...",
		} };

		std::array<const char*, 3> DeathPanels(ItemKind Kind)
		{
			switch (Kind)
			{
			case ItemKind::Barrier: return { { "The sneaker catches the top rail.", "WHAM!", "Flat on the road. The barrier was higher than it looked." } };
			case ItemKind::Sign:    return { { "The board fills the frame.", "BONK!", "He read the sign. Too late." } };
			case ItemKind::Wall:    return { { "Headlights. The horn.", "CRASH!", "The tram doesn't stop for anyone." } };
			default:                return { { "Toes over the edge. Nothing below.", "WHOOPS!", "Straight into the roadworks. Lucky it wasn't deeper." } };
			}
		}

		std::array<const char*, 3> TransitionPanels(int ToArea)
		{
			switch (ToArea)
			{
			case 1:  return { { "Downtown runs out of road.", "The Crew is still there. Closer now.", "Down to the docks. Don't look at the water." } };
			case 2:  return { { "Something moved under the ships. Something big.", "The Crew saw it too. Even they look scared.", "Into the alleys. The lanterns are the only light." } };
			default: return { { "Dawn again. The city looks the same.", "It isn't. The Shadow is behind the skyline now.", "Keep running, Nozomi. This isn't over." } };
			}
		}

		const Outfit* FindOutfit(const std::string& Id)
		{
			for (const Outfit& O : Outfits) if (Id == O.Id) return &O;
			return nullptr;
		}
	}
}
