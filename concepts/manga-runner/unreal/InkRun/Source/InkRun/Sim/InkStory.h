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
		Colour Sky;
		bool bCrescentMoon;
		float RoofHeight;        // walkable roof line of the chapter's side building; the rival gang stands here
	};

	struct Outfit { const char* Id; const char* Name; const char* Description; int Price; };

	namespace Story
	{
		extern const char* const Build;
		extern const std::array<Area, 3> Areas;
		extern const std::array<Outfit, 3> Outfits;
		extern const std::array<const char*, 3> ColdOpen;
		extern const std::array<const char*, 2> RevivePanels;
		std::array<const char*, 3> DeathPanels(ItemKind Kind);          // approach, impact word, aftermath
		std::array<const char*, 3> TransitionPanels(int ToArea);
		const Outfit* FindOutfit(const std::string& Id);
	}
}
