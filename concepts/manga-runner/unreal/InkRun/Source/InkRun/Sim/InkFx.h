// The effects drawn over the scene as coloured triangles in world space: neon sprint streaks, dust, bursts.
#pragma once
#include "InkGame.h"

namespace InkRun
{
	/// Alpha is brightness for Glow (added to the picture) and cover for Dust (laid over it). U runs across a streak or
	/// puff and V along it, both 0..1, so the material can soften the edges.
	struct FxVertex { Vec3 P; Colour C; float U = 0.f, V = 0.f; };
	struct FxLayer { std::vector<FxVertex> Glow, Dust; };                     // three vertices a triangle

	class Effects
	{
	public:
		Effects() { Reset(); }
		void Reset();
		/// Call after Game::Tick with the same seconds.
		void Tick(const Game& G, const std::vector<Event>& Events, float RealSeconds);
		void Build(const Game& G, FxLayer& Out) const;

	private:
		struct Past { float Time, X, Y, Dash; };
		struct Puff { Vec3 P, V; float Age, Life, Size, Grow, Cover; };
		struct Streak { float Age, Life, X, Side, Length, Height; int Hue; bool bBolt; };
		struct Spark { Vec3 P, V; float Age, Life, Size, Fall; Colour C; };
		void Kick(const Vec3& At, int Count, float Big, float Back);
		void Burst(const Vec3& At, int Count, float Speed, float Size, float Life, bool bGold, float Fall);
		Past PathAt(float SecondsAgo) const;
		void Ribbon(std::vector<FxVertex>& O, const Vec3& Eye, const std::vector<Vec3>& P, const std::vector<float>& Width, const std::vector<float>& Bright, const Colour& C) const;
		static void Sprite(std::vector<FxVertex>& O, const Vec3& X, const Vec3& Y, const Vec3& P, float Size, const Colour& C);

		std::vector<Past> Path; std::vector<Puff> Puffs; std::vector<Streak> Streaks; std::vector<Spark> Sparks;
		float Clock = 0.f, StreakDebt = 0.f, SlideDebt = 0.f, WasHigh = 0.f; Random Rng{ 5 };
	};
}
