// Where the road goes. Distance along the whole run is S: cliffs first, then one of two roads, then the causeway.
#pragma once
#include "TorchAnim.h"

namespace Torch
{
	enum class Road : uint8_t { Cliffs, Ocean, Underworld, Causeway, Harbour, Count };

	struct Spot
	{
		Vec3 Pos, Right, Ahead; float Heading = 0.f;
		Vec3 Local(float X, float Y, float Z = 0.f) const { return Pos + Right * X + Ahead * Z + Vec3(0.f, Y, 0.f); }
		Quat Turn() const { return Quat::Axis(Vec3(0.f, 1.f, 0.f), Heading); }
	};

	namespace Course
	{
		constexpr float LaneWidth = 2.2f, HalfRoad = 4.3f, ForkAt = 1800.f, MergeAt = 3500.f, EndAt = 5000.f, BeaconAt = EndAt - 16.f;
		constexpr float HarbourAt = 5600.f, HarbourEnd = HarbourAt + 1800.f;      // the long night lies apart from the other roads
		constexpr float HydraAt = MergeAt + 548.f, TalosAt = HarbourAt + 606.f;   // where the fights begin: a run of half a kilometre comes first
		float Length(Road R);
		float StartOf(Road R);
		/// A point on one road; before its start and after its end the road simply carries on straight.
		Spot On(Road R, float Along);
		/// Which road a distance lies on once the traveller has chosen Branch.
		Road At(float S, Road Branch);
		Spot Where(float S, Road Branch);
	}
}
