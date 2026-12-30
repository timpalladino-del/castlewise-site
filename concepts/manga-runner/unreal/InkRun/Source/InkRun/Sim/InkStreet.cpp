#include "InkStreet.h"
#include <algorithm>

namespace InkRun
{
	const std::vector<BuildingInfo> Buildings = { { "Timber", 5.474f }, { "Cream", 5.684f }, { "Brick", 6.053f }, { "Concrete", 5.724f }, { "Blue", 5.658f }, { "Ramen", 5.237f }, { "White", 5.329f }, { "Ochre", 5.553f } };

	void Street::Reset(uint64_t Seed)
	{
		Live.clear(); Rng.Reset(Seed); NextTile = -TileLength; NextWall[0] = NextWall[1] = -Behind - 6.f; At[0] = At[1] = 0;
		// the opening view is composed by hand; after that each side deals all eight fronts before repeating any
		Order[0] = { 1, 0, 3, 7, 0, 4, 2, 5, 6, 1, 7, 3 }; Order[1] = { 4, 1, 2, 6, 7, 5, 3, 6, 0, 2, 1, 4 };
		Update(0.f);
	}

	void Street::AddBuilding(int S)
	{
		std::vector<int>& O = Order[S];
		if (At[S] >= O.size())
		{
			const int Last = O.back(); O.resize(Buildings.size());
			for (size_t i = 0; i < O.size(); ++i) O[i] = static_cast<int>(i);
			for (size_t i = O.size() - 1; i > 0; --i) std::swap(O[i], O[static_cast<size_t>(Rng.Index(static_cast<int>(i) + 1))]);
			if (O[0] == Last) std::swap(O[0], O[3]);
			At[S] = 0;
		}
		const int Which = O[At[S]++]; const float W = Buildings[static_cast<size_t>(Which)].Width;
		StreetPiece P; P.Id = NextId++; P.Kind = StreetKind::Building; P.Which = Which; P.Side = S ? 1 : -1; P.Along = NextWall[S] + W * .5f; Live.push_back(P);
		static const float Gaps[3] = { .12f, .12f, .5f }; NextWall[S] += W + Gaps[Rng.Index(3)];
	}

	void Street::Update(float Distance)
	{
		Live.erase(std::remove_if(Live.begin(), Live.end(), [&](const StreetPiece& P) { return P.Along + (P.Kind == StreetKind::Tile ? TileLength + 12.f : 4.f) < Distance - Behind; }), Live.end());
		while (NextTile < Distance + AheadOf) { StreetPiece P; P.Id = NextId++; P.Which = Rng.Index(3); P.Along = NextTile; Live.push_back(P); NextTile += TileLength; }
		for (int S = 0; S < 2; ++S) while (NextWall[S] < Distance + AheadOf) AddBuilding(S);
	}
}
