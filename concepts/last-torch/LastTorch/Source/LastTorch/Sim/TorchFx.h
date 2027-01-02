// The effects drawn over the scene as coloured triangles in world space: fire, lightning, neon streaks, dust, splashes, and
// the glowing lanes that say where not to stand.
#pragma once
#include "TorchGame.h"

namespace Torch
{
	/// Alpha is brightness for Glow (added to the picture) and cover for Dust (laid over it). U runs across a streak or puff and
	/// V along it, both 0..1, so the material can soften the edges. Whole numbers added to U give a puff or a flame a shape of its own
	/// (a puff without one is just soft, like a shadow). Flame is fire with a body: V runs from its tip down to its foot.
	struct FxVertex { Vec3 P; Colour C; float U = 0.f, V = 0.f; };
	struct FxLayer { std::vector<FxVertex> Glow, Dust, Flame; };                     // three vertices a triangle

	class Effects
	{
	public:
		Effects() { Reset(); }
		void Reset();
		/// Call after Game::Tick with the same seconds.
		void Tick(const Game& G, const std::vector<Event>& Events, float RealSeconds);
		void Build(const Game& G, FxLayer& Out) const;
		/// The pieces of stone in the air: real meshes, so that the sun and her fire fall on them.
		void Props(std::vector<Prop>& Out) const;
		static constexpr int MostRocks = 56;

	private:
		struct Past { float Time, S, X, Y; };
		struct Bit { Vec3 P, V; float Age = 0.f, Life = .5f, Size = .1f, Grow = 0.f, Fall = 0.f, Drag = 2.f, Stretch = 0.f; Colour A, B; bool bGlow = true, bRide = false; };     // bRide: thrown forward with her, so it must wait when she waits
		struct Streak { float Age, Life, S, X, Side, Length, Height; int Hue; bool bBolt; };
		struct Rock { Vec3 P, V, Spin; float Age, Life, Size; int Key = -1; };        // a piece of stone, tumbling
		struct Strike { Vec3 From, To; float Age, Life; Colour C; uint32_t Seed; float Big = 1.f; bool bFar = false; Vec3 Right = Vec3(1.f, 0.f, 0.f), Ahead = Vec3(0.f, 0.f, 1.f); };      // Right and Ahead lie on the road it strikes   // a bolt out of the sky
		struct Ring { Vec3 P; float Age, Life, Size; Colour C; bool bFlat, bStar = true; };
		void Throw(const Vec3& At, int Count, const Vec3& Drift, float Wide, float High, float Big);
		void Dust(const Vec3& At, int Count, float Big, const Vec3& Drift, const Colour& C);
		void Sparks(const Vec3& At, int Count, float Speed, float Size, float Life, const Colour& A, const Colour& B, float Fall, const Vec3& Drift);
		void Splash(const Vec3& At, float Big);
		Past PathAt(float SecondsAgo) const;
		void Ribbon(std::vector<FxVertex>& O, const Vec3& Eye, const std::vector<Vec3>& P, const std::vector<float>& Width, const std::vector<float>& Bright, const Colour& C) const;
		void Arc(std::vector<FxVertex>& O, const Vec3& Eye, const Vec3& A, const Vec3& B, float Wild, float Width, float Bright, const Colour& C, uint32_t Seed) const;
		void Bolt(std::vector<FxVertex>& O, const Vec3& Eye, const Vec3& X, const Vec3& Y, const Strike& S) const;
		void Shrines(const Game& G, FxLayer& O, const Vec3& X, const Vec3& Y, const Vec3& Eye) const;
		void Tongue(std::vector<FxVertex>& O, const Vec3& X, const Vec3& Foot, const Vec3& Tip, float Wide, float Bright, int Seed, const Colour& C = Colour(1.f, 1.f, 1.f)) const;
		void Fire(FxLayer& O, const Vec3& X, const Vec3& Y, const Vec3& At, float Size, float Bright, float Seed) const;
		static void Sprite(std::vector<FxVertex>& O, const Vec3& X, const Vec3& Y, const Vec3& P, float Size, const Colour& C, int Seed = 0);
		void Hearths(const Game& G, FxLayer& O, const Vec3& X, const Vec3& Y, const Vec3& Z) const;
		void Life(const Game& G, FxLayer& O, const Vec3& X, const Vec3& Y, const Colour& Lit) const;
		void Gods(const Game& G, FxLayer& O, const Vec3& X, const Vec3& Y, const Colour& Lit) const;
		void Lane(const Game& G, std::vector<FxVertex>& O, float From, float To, float X, float Wide, const Colour& C) const;

		std::vector<Past> Path; std::vector<Bit> Bits; std::vector<Streak> Streaks; std::vector<Ring> Rings; std::vector<Rock> Rocks; std::vector<Strike> Strikes;
		float Clock = 0.f, StreakDebt = 0.f, SprayDebt = 0.f, FlameDebt = 0.f, SlideDebt = 0.f, WakeDebt = 0.f, BeaconDebt = 0.f; int NextRock = 0; Random Rng{ 5 };
	};
}
