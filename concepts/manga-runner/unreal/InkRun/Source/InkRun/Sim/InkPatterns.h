// The spawn patterns as data. A pattern is a list of entries placed relative to its start; keep one survivable lane.
#pragma once
#include "InkTypes.h"
#include <functional>

namespace InkRun
{
	struct PatternEntry { ItemKind Kind; int Lane; float ZOffset; float Height; };

	struct Pattern
	{
		std::string Name;
		float Weight = 1.f;             // relative chance of being picked
		float MinDistance = 0.f;        // only once the run is at least this far
		float Length = 12.f;            // metres the pattern occupies
		std::vector<PatternEntry> Entries;

		Pattern& Add(ItemKind Kind, int Lane, float Z, float Height = 0.f) { Entries.push_back({ Kind, Lane, Z, Height }); return *this; }
		Pattern& Row(ItemKind Kind, float Z) { for (int l = 0; l < 3; ++l) Add(Kind, l, Z); return *this; }
		Pattern& Coins(int Lane, float Z, int Count, float Spacing = 1.6f, const std::function<float(int)>& Height = nullptr)
		{
			for (int i = 0; i < Count; ++i) Add(ItemKind::Coin, Lane, Z + i * Spacing, Height ? Height(i) : 0.f);
			return *this;
		}
	};

	const std::vector<Pattern>& DefaultPatterns();
}
