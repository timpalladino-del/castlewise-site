#include "InkAutoPilot.h"
#include <algorithm>

namespace InkRun
{
	void AutoPilot::Tick(Game& G, float Real)
	{
		if (G.State() != Last) { Last = G.State(); if (Last == GameState::Crashed) { Crashes++; Rolled.clear(); Ignored.clear(); } }
		switch (G.State())
		{
		case GameState::Idle: if (bDriveMenus && G.StateSeconds() > 0.8f) { G.StartRun(); Runs++; } break;
		case GameState::Revive: if (bDriveMenus && G.StateSeconds() > 1.f) { if (bRevive) G.RequestRevive(); else G.GiveUp(); } break;
		case GameState::Results: if (bDriveMenus && G.StateSeconds() > 1.2f) G.BackToStart(); break;
		case GameState::Running: Drive(G, Real); break;
		default: break;
		}
	}

	void AutoPilot::Scan(const Game& G)
	{
		Threats.clear(); Coins.clear();
		for (const Item& I : G.Items())
		{
			if (!I.bVisible || I.bSmashed) continue;
			if (IsObstacle(I.Kind)) Threats.push_back({ I.Id, I.Kind, I.Pos.z, I.Pos.z + (I.Kind == ItemKind::Wall ? 6.5f : I.Kind == ItemKind::Gap ? 3.f : 0.6f), I.Lane });
			else if (I.Kind == ItemKind::Coin && !I.bCollected) Coins.push_back({ I.Id, I.Kind, I.Pos.z, I.Pos.z, I.Lane });
		}
	}

	void AutoPilot::Drive(Game& G, float Dt)
	{
		const float LaneW = G.T.LaneWidth, Speed = std::max(1.f, G.Speed());
		LaneCooldown -= Dt;
		Scan(G);
		const int Lane = G.Lane();
		const int Body = std::max(0, std::min(2, static_cast<int>(std::lround(G.HeroPos().x / LaneW)) + 1));      // the lane the body is still in mid-change

		const Threat* Near = nullptr;
		for (const Threat& T : Threats) if ((T.Lane == Lane || T.Lane == Body) && T.ZEnd > -0.6f && (!Near || T.Z < Near->Z)) Near = &T;
		if (Near)
		{
			if (Rolled.insert(Near->Id).second && Rng.Value() < MistakeChance) Ignored.insert(Near->Id);
			if (Ignored.count(Near->Id)) Near = nullptr;
		}
		if (Near && G.IsDashing()) Near = nullptr;               // dashing: run straight through and let WHAM! happen

		if (Near)
		{
			switch (Near->Kind)
			{
			case ItemKind::Barrier:
				if (!G.IsAirborne() && Near->Z < BarrierJumpPoint(*Near, Near->Lane, Speed, G.T.JumpDuration)) G.OnSwipe(Swipe::Up);
				return;
			case ItemKind::Gap:
				if (!G.IsAirborne() && Near->Z < std::min(Speed * 0.3f + 1.f, Speed * G.T.JumpDuration - 3.6f)) G.OnSwipe(Swipe::Up);
				return;
			case ItemKind::Sign:
				if (Near->Z < Speed * ReactionSeconds + 1.5f && !G.IsSliding()) G.OnSwipe(Swipe::Down);
				return;
			case ItemKind::Wall:
				if (Near->Z < Speed * 0.55f + 2.5f && LaneCooldown <= 0.f)
				{
					const int To = FreeLane(Lane, Speed);
					if (To != Lane) { G.OnSwipe(To < Lane ? Swipe::Left : Swipe::Right); LaneCooldown = 0.35f; }
				}
				return;
			default: break;
			}
		}
		if (!bChaseCoins || LaneCooldown > 0.f) return;
		int Best = Lane, BestCount = CoinCount(Lane, 12.f);
		for (int C : { Lane - 1, Lane + 1 })
		{
			if (C < 0 || C > 2 || !LaneClear(C, Speed * 0.9f + 3.f, false)) continue;
			const int N = CoinCount(C, 12.f);
			if (N > BestCount + 1) { Best = C; BestCount = N; }
		}
		if (Best != Lane) { G.OnSwipe(Best < Lane ? Swipe::Left : Swipe::Right); LaneCooldown = 0.5f; }
	}

	/// The hero is above the clear height for about 9% to 91% of the jump, so a second barrier inside that window is
	/// cleared by the same jump if the takeoff is late enough; one further away needs a landing with room to jump again.
	float AutoPilot::BarrierJumpPoint(const Threat& First, int Lane, float Speed, float JumpSeconds) const
	{
		const float L = Speed * JumpSeconds, SafeStart = 0.09f * L, SafeEnd = 0.91f * L, Half = 0.55f, Comfortable = Speed * 0.3f + 1.f;
		float Gap = -1.f;
		for (const Threat& T : Threats)
			if (T.Lane == Lane && T.Kind == ItemKind::Barrier && T.Z > First.Z + 0.5f && T.Z < First.Z + 2.f * L && (Gap < 0.f || T.Z - First.Z < Gap)) Gap = T.Z - First.Z;
		if (Gap < 0.f) return Comfortable;
		const float LatestForBoth = SafeEnd - Half - Gap;
		if (LatestForBoth >= SafeStart + Half + 0.3f) return std::min(Comfortable, LatestForBoth);
		return std::min(Comfortable, SafeEnd - Half);
	}

	int AutoPilot::FreeLane(int Lane, float Speed) const
	{
		const float Window = Speed * 0.9f + 4.f;
		int Best = Lane; float BestScore = 0.f;
		for (int C : { Lane - 1, Lane + 1 })
		{
			if (C < 0 || C > 2) continue;
			const float S = LaneClear(C, Window, false) ? 2.f : LaneClear(C, Window, true) ? 1.f : 0.f;
			if (S > BestScore) { BestScore = S; Best = C; }
		}
		return Best;
	}

	bool AutoPilot::LaneClear(int Lane, float Window, bool bWallsOnly) const
	{
		for (const Threat& T : Threats) if (T.Lane == Lane && T.ZEnd > -0.6f && T.Z < Window && (!bWallsOnly || T.Kind == ItemKind::Wall)) return false;
		return true;
	}

	int AutoPilot::CoinCount(int Lane, float Window) const
	{
		int N = 0; for (const Threat& C : Coins) if (C.Lane == Lane && C.Z > -0.5f && C.Z < Window) N++; return N;
	}
}
