// Plays the game by itself through the real swipe path, for soak tests, screenshots and tuning.
#pragma once
#include "InkGame.h"
#include <unordered_set>

namespace InkRun
{
	class AutoPilot
	{
	public:
		bool bDriveMenus = true;              // taps through the title, revive and results pages
		bool bRevive = true;
		bool bChaseCoins = true;
		float ReactionSeconds = 0.30f;
		float MistakeChance = 0.f;            // misses on purpose, so crash and revive get exercised
		int Runs = 0, Crashes = 0;

		explicit AutoPilot(uint64_t Seed = 7) : Rng(Seed) {}
		void Tick(Game& G, float RealSeconds);

	private:
		struct Threat { uint32_t Id; ItemKind Kind; float Z, ZEnd; int Lane; };
		void Drive(Game& G, float Dt);
		void Scan(const Game& G);
		float BarrierJumpPoint(const Threat& First, int Lane, float Speed, float JumpSeconds) const;
		int FreeLane(int Lane, float Speed) const;
		bool LaneClear(int Lane, float Window, bool bWallsOnly) const;
		int CoinCount(int Lane, float Window) const;

		Random Rng;
		GameState Last = GameState::Idle;
		float LaneCooldown = 0.f;
		std::vector<Threat> Threats, Coins;
		std::unordered_set<uint32_t> Rolled, Ignored;
	};
}
