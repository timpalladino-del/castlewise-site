// Names and the short story copy the pages show.
#pragma once
#include "InkTypes.h"
#include <array>

namespace InkRun
{
	struct Area
	{
		const char* ChapterLabel;
		const char* DisplayName;
		Colour Accent;
	};

	/// How a chapter is lit. Colours are sRGB; the host turns them into its own lights.
	struct Mood
	{
		Vec3 SunTo;                                        // the way the light travels
		Colour Sun; float SunPower;
		Colour Ambient; float AmbientPower;
		Colour Haze, Sky;                                  // Sky multiplies the painted sky
		float Lift, Lamps, Windows;                        // how much the fronts glow by themselves, how bright lamps are, how far the windows are lit
		float Shine() const { return Clamp(SunPower / 4.6f, .42f, 1.f); }      // keeps gold and dust from outshining a dark street
	};
	Mood Lerp(const Mood& A, const Mood& B, float T);

	struct Outfit { const char* Id; const char* Name; const char* Description; int Price; Colour Jacket; };

	namespace Story
	{
		extern const char* const Build;
		extern const std::array<Area, 3> Areas;
		extern const std::array<Mood, 3> Moods;
		extern const std::array<Outfit, 3> Outfits;
		extern const std::array<const char*, 3> ColdOpen;
		extern const std::array<const char*, 2> RevivePanels;
		std::array<const char*, 3> DeathPanels(ItemKind Kind);          // approach, impact word, aftermath
		std::array<const char*, 3> TransitionPanels(int ToArea);
		const Outfit* FindOutfit(const std::string& Id);
	}
}
