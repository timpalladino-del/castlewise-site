#include "InkTour.h"

namespace InkRun
{
	static bool Near(const Game& G, ItemKind K, float Lo, float Hi)
	{
		for (const Item& I : G.Items()) if (I.Kind == K && I.bVisible && I.Pos.z > Lo && I.Pos.z < Hi) return true;
		return false;
	}

	Tour::Tour()
	{
		using S = GameState;
		// Then runs after the picture has been taken, and sets up the next one.
		Stops = {
			{ "01-title", [](const Game& G) { return G.StateSeconds() > 1.f; }, [](Game& G, Hud& H) { H.PointerDown(G, 300.f, 1770.f); H.PointerUp(G, 300.f, 1770.f); } },
			{ "02-wardrobe", [](const Game& G) { return G.StateSeconds() > 1.4f; }, [](Game& G, Hud& H) { H.Back(G); G.StartRun(); } },
			{ "03-start", [](const Game& G) { return G.Run().Seconds > 1.1f; }, nullptr },
			{ "04-lane", [](const Game& G) { return G.Run().Seconds > 4.f && std::fabs(G.Hero().Pos.x - static_cast<float>(G.Lane() - 1) * 2.f) > .8f; }, nullptr },
			{ "05-jump", [](const Game& G) { return G.IsAirborne() && G.Height() > 1.2f && Near(G, ItemKind::Barrier, -1.f, 4.f); }, nullptr },
			{ "06-slide", [](const Game& G) { return G.IsSliding() && Near(G, ItemKind::Sign, 0.2f, 3.f); }, nullptr },
			{ "07-tram", [](const Game& G) { return Near(G, ItemKind::Wall, 10.f, 20.f) && Near(G, ItemKind::Coin, 3.f, 30.f) && !G.IsAirborne(); }, nullptr },
			{ "08-dash", [](const Game& G) { return G.DashLeft() > 1.f && G.DashLeft() < 3.f; }, nullptr },
			{ "09-harbor", [](const Game& G) { return G.AreaIndex() == 1 && std::fmod(G.Run().Distance, 1200.f) > 200.f && !G.IsDashing(); }, nullptr },
			{ "10-alley", [](const Game& G) { return G.AreaIndex() == 2 && std::fmod(G.Run().Distance, 1200.f) > 240.f; }, [this](Game&, Hud&) { Pilot.MistakeChance = 1.f; Pilot.bChaseCoins = false; } },
			{ "11-crash", [](const Game& G) { return G.State() == S::Crashed && G.StateSeconds() > 0.42f; }, nullptr },
			{ "12-revive", [](const Game& G) { return G.State() == S::Revive && G.StateSeconds() > 1.6f; }, [](Game& G, Hud&) { G.GiveUp(); } },
			{ "13-results", [](const Game& G) { return G.State() == S::Results && G.StateSeconds() > 0.6f; }, nullptr },
		};
	}

	void Tour::Begin(Game& G)
	{
		G.Save = SaveData(); G.Save.BestDistance = 1510; G.Save.Bank = 1240; G.Save.Sessions = 8; G.Save.bStarterBought = true; G.Save.Owned.push_back("delivery");
		G.Today = [] { return std::string("2026-01-01"); };
		Pilot.bDriveMenus = false; Index = 0; Steps = 0; MissedCount = 0;
		G.Boot(21);
	}

	const char* Tour::Tick(Game& G, Hud& H)
	{
		if (IsDone()) return nullptr;
		if (Steps > 0 && Mark > 0.f) { Mark = 0.f; const Stop& Done = Stops[Index - 1]; if (Done.Then) Done.Then(G, H); }      // the picture of the last stop is taken by now
		if (G.State() == GameState::Running) Pilot.Tick(G, Step);
		G.Tick(Step); const std::vector<Event> E = G.TakeEvents(); H.Tick(G, E, Step); Fx.Tick(G, E, Step); Steps++;
		const Stop& S = Stops[Index];
		const bool bHere = S.When(G);
		if (!bHere && Steps < 60 * 60 * 10) return nullptr;      // ten minutes of play without the moment: note it and move on
		if (!bHere) MissedCount++;
		Index++; Steps = 1; Mark = 1.f;
		return bHere ? S.Name : nullptr;
	}
}
