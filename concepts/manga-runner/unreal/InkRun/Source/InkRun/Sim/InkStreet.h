// Lays the endless street: which piece stands where. The engine only has to put a mesh at each one.
#pragma once
#include "InkTypes.h"
#include <vector>

namespace InkRun
{
	enum class StreetKind : uint8_t { Tile, Building };

	struct StreetPiece
	{
		uint32_t Id = 0;
		StreetKind Kind = StreetKind::Tile;
		int Which = 0;             // furniture set of a tile (0..2), or index into BuildingNames
		int Side = 0;              // -1 left, 1 right; 0 for tiles
		float Along = 0.f;         // metres from the start of the run: the near edge of a tile, the middle of a building
	};

	struct BuildingInfo { const char* Name; float Width; };
	/// Widths as Tools/build_world.py writes them to ArtSource/World/manifest.json; Tools/check.sh compares the two.
	extern const std::vector<BuildingInfo> Buildings;

	class Street
	{
	public:
		static constexpr float TileLength = 60.f, WallX = 7.55f, PavementY = 0.15f, Behind = 24.f, AheadOf = 235.f;
		void Reset(uint64_t Seed);
		void Update(float Distance);
		const std::vector<StreetPiece>& Pieces() const { return Live; }
	private:
		void AddBuilding(int Side);
		std::vector<StreetPiece> Live;
		Random Rng{ 1 };
		uint32_t NextId = 1;
		float NextTile = 0.f, NextWall[2] = { 0.f, 0.f };
		std::vector<int> Order[2]; size_t At[2] = { 0, 0 };
	};
}
