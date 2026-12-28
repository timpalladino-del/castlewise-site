#include "InkStory.h"

namespace InkRun
{
	namespace Story
	{
		const char* const Build = "unreal build 1";   // bump on every push so screenshots show which code is running

		const std::array<Area, 3> Areas = { {
			{ "CHAPTER 1", "CITY ROOFTOPS", Colour(0.878f, 0.125f, 0.165f), Colour(1.f, 1.f, 1.f),       false, 5.5f },
			{ "CHAPTER 2", "THE HARBOR",    Colour(0.118f, 0.435f, 0.878f), Colour(1.f, 1.f, 1.f),       false, 4.5f },
			{ "CHAPTER 3", "NIGHT ALLEY",   Colour(0.482f, 0.184f, 0.878f), Colour(0.11f, 0.10f, 0.15f), true,  9.0f },
		} };

		const std::array<Outfit, 3> Outfits = { {
			{ "default",  "Default",  "Hoodie and goggles",     0 },
			{ "delivery", "Delivery", "Cap and a delivery box", 300 },
			{ "ronin",    "Ronin",    "Headband and a bokken",  800 },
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
			case ItemKind::Barrier: return { { "The sneaker catches the top rail.", "WHAM!", "Flat on the roof. The rail was higher than it looked." } };
			case ItemKind::Sign:    return { { "The board fills the frame.", "GAN!", "He read the sign. Too late." } };
			case ItemKind::Wall:    return { { "Headlights. The horn.", "DON!", "The Nozomi doesn't stop for anyone." } };
			default:                return { { "Toes over the edge. Nothing below.", "HYUUU", "Caught on a laundry line two floors down. Lucky. This time." } };
			}
		}

		std::array<const char*, 3> TransitionPanels(int ToArea)
		{
			switch (ToArea)
			{
			case 1:  return { { "The rooftops run out.", "The Crew is still there. Four of them now.", "Down to the docks. Don't look at the water." } };
			case 2:  return { { "Something moved under the ships. Something big.", "The Crew saw it too. Even they look scared.", "Into the alleys. The lanterns are the only light." } };
			default: return { { "Dawn again. The city looks the same.", "It isn't. The Shadow is behind the skyline now.", "Keep running, Nozomi. Volume 1 isn't over." } };
			}
		}

		const Outfit* FindOutfit(const std::string& Id)
		{
			for (const Outfit& O : Outfits) if (Id == O.Id) return &O;
			return nullptr;
		}
	}
}
