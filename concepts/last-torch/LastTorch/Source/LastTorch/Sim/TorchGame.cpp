#include "TorchGame.h"
#include <algorithm>
#include <cstring>

namespace Torch
{
	namespace
	{
		constexpr float Pi = 3.14159265f, JumpHigh = 1.75f, JumpTime = .68f, SlideTime = .74f, Lane_ = Course::LaneWidth, RollFrom = 62.f, RadRoll = 1.05f;
		const Vec3 Up(0.f, 1.f, 0.f);
	}

	void CameraView::Axes(Vec3& Right, Vec3& U, Vec3& Ahead) const
	{
		Ahead = Unit(LookAt - Pos, Vec3(0.f, 0.f, 1.f)); const Vec3 R = Unit(Cross(Up, Ahead), Vec3(1.f, 0.f, 0.f)), V = Cross(Ahead, R);
		Right = R * std::cos(Roll) + V * std::sin(Roll); U = Cross(Ahead, Right);
	}
	float CameraView::HalfWidthTan(float Aspect) const { return std::tan(FovY * Pi / 360.f) * Aspect; }

	const LevelInfo& Level(int Id)
	{
		static const LevelInfo L[LevelCount] = {
			{ "CHAPTER ONE", "THE THEFT", "Elpis has stolen the last fire from the top of Olympus. Zeus has noticed.", "Reach the crossroads", 0.f, Course::ForkAt + 9.f, Road::Cliffs, "vo_theft", 200000 },
			{ "CHAPTER TWO", "POSEIDON'S ROAD", "The sea is beautiful, and it is not on her side.", "Reach the sea gate", Course::ForkAt + 4.f, Course::MergeAt - 5.f, Road::Ocean, "vo_sea", 200000 },
			{ "CHAPTER TWO", "ROAD OF THE DEAD", "The short way home goes straight through the Underworld.", "Reach the gate of the living", Course::ForkAt + 4.f, Course::MergeAt - 5.f, Road::Underworld, "vo_dead", 210000 },
			{ "CHAPTER THREE", "THE HYDRA", "Zeus has run out of patience. He has sent for something with teeth.", "Knock out all three heads", Course::MergeAt + 2.f, Course::BeaconAt, Road::Causeway, "vo_fetch", 200000 },
			{ "CHAPTER FOUR", "THE LONG NIGHT", "One night, said the gods. If the flame still burns at dawn, you may keep it. Then Zeus woke the statue in the harbour.", "Free the bronze giant", Course::HarbourAt + 6.f, Course::HarbourEnd, Road::Harbour, "vo_long", 220000 } };
		return L[std::max(0, std::min(static_cast<int>(LevelCount) - 1, Id))];
	}

	const std::vector<StageInfo>& Stages()
	{
		constexpr float F = Course::ForkAt; static const std::vector<StageInfo> L = {
			{ LevelTheft, 0.f, "THE STAIRS OF OLYMPUS", "" }, { LevelTheft, 620.f, "THE SKY BRIDGE", "Do not look down" }, { LevelTheft, 1140.f, "THE THUNDER FIELDS", "Watch for the rings of light" },
			{ LevelSea, F, "THE LONG BRIDGE", "" }, { LevelSea, F + 620.f, "THE SUNKEN CITY", "Plenty of embers here" }, { LevelSea, F + 1150.f, "THE STORM TIDE", "Jump the waves" },
			{ LevelDead, F, "THE WAY DOWN", "" }, { LevelDead, F + 620.f, "THE HALL OF HADES", "He is listening" }, { LevelDead, F + 1150.f, "THE CRYSTAL DEEP", "The gate is not far now" },
			{ LevelHydra, Course::MergeAt + 2.f, "THE LAST ROAD", "" }, { LevelNight, Course::HarbourAt + 6.f, "THE SLEEPING HARBOUR", "" } };
		return L;
	}
	int StagesIn(int Level) { int N = 0; for (const StageInfo& T : Stages()) N += T.Level == Level; return N; }
	int Game::Stage() const { int N = -1; for (const StageInfo& T : Stages()) if (T.Level == Id && T.At <= S + .01f) ++N; return std::max(0, N); }

	const std::vector<VoiceLine>& Voices()
	{
		static const std::vector<VoiceLine> V = {
			{ "vo_story1", "", "Every fire in the world went out on the same night.", 3.7f }, { "vo_story2", "", "The gods kept one last flame, and locked it away for themselves.", 4.8f }, { "vo_story3", "", "So a girl named Elpis climbed their mountain... and stole it.", 4.8f }, { "vo_story4", "", "Her little brother was waiting in the dark. Run, Elpis. Run home.", 5.1f },
			{ "vo_theft", "ZEUS", "THIEF! Bring back my fire!", 2.7f }, { "vo_mine", "ZEUS", "That is MY lightning!", 1.9f }, { "vo_girl", "ZEUS", "A mortal. A mortal... girl.", 3.6f }, { "vo_fetch", "ZEUS", "Hydra. Fetch.", 2.9f },
			{ "vo_roads", "", "Two roads. The sea... or the dead.", 3.9f }, { "vo_sea", "", "Poseidon looked the other way. Mostly.", 3.9f }, { "vo_dead", "", "Nobody hurries through the Underworld. She did.", 3.8f }, { "vo_list", "HADES", "You are not on my list, little flame.", 3.3f }, { "vo_night", "", "The night was right behind her.", 2.6f },
			{ "vo_hydra", "", "Then the sea opened. And it had three heads.", 4.9f }, { "vo_home", "", "And the light came home.", 2.2f }, { "vo_boy", "", "How do I know all this? I was the boy who waited.", 4.2f },
			{ "vo_long", "", "One night, said the gods. Keep it burning until dawn, and it is yours.", 6.3f }, { "vo_wake", "ZEUS", "Talos. Put it out.", 2.9f }, { "vo_statue", "", "He had stood in our harbour for a hundred years. That night, he turned his head.", 6.5f }, { "vo_free", "", "Nobody had ever asked him what he wanted.", 3.0f }, { "vo_tower", "", "And he held it up for all of us. He is holding it still.", 4.3f },
			{ "vo_bridge", "", "There is a bridge up there the birds are afraid of. She did not stop to look.", 5.1f }, { "vo_sky", "ZEUS", "You cannot outrun the SKY, thief!", 3.f }, { "vo_city", "", "Under that road sleeps a whole city.", 3.f }, { "vo_hall", "HADES", "Nobody has run in my hall before. I find... I like the sound.", 5.5f }, { "vo_quay", "", "The harbour was asleep. She ran past every door, and not one of them opened.", 5.7f },
			{ "vo_again1", "", "No, no. That is not how it went. Let me tell it again.", 4.9f }, { "vo_again2", "", "I am getting old. She never fell there. Once more.", 6.0f } };
		return V;
	}
	const VoiceLine* FindVoice(const std::string& Id) { for (const VoiceLine& V : Voices()) if (Id == V.Id) return &V; return nullptr; }

	Game::Game() { ToTitle(); }

	/// Lays a stretch of road out of small pieces. Three promises: every row leaves a way through, that way is at most one lane from the last one,
	/// and there is always time to land, stand up or change lanes before the next thing. Tests/SimTests.cpp plays hundreds of these.
	void Game::Weave(Road R, float A, float B, Random& Dice, int Event)
	{
		if (B - A < 24.f) return;
		auto Put = [&](Kind K, float At, int L, int Lanes, float High) { Item I; I.Id = NextId++; I.What = K; I.On = R; I.S = At; I.X = static_cast<float>(L) * Lane_; I.Lanes = Lanes; I.Y = High; Items.push_back(I); };
		auto Glow = [&](float At, int L, int N) { for (int i = 0; i < N; ++i) Put(Kind::Ember, At + 2.6f * static_cast<float>(i), L, 1, .95f); };
		auto Hop = [&](float At, int L) { for (int i = -2; i <= 2; ++i) { const float U = static_cast<float>(i) / 2.f; Put(Kind::Ember, At + 4.2f * U, L, 1, 1.f + 1.45f * (1.f - U * U)); } };
		auto Beside = [&](int L) { return L == 0 ? (Dice.Index(2) ? 1 : -1) : 0; };      // a lane next to this one
		const bool bBolts = R == Road::Cliffs || R == Road::Causeway, bStones = R == Road::Cliffs || R == Road::Underworld; const Magic God = bBolts ? Magic::Zeus : R == Road::Ocean ? Magic::Poseidon : Magic::Hades; const bool bHard = R == Road::Underworld; const float EventAt = A + (B - A) * Dice.Range(.38f, .58f);
		int Way = 0, Last_ = -1, Again = 0; float At = A; bool bEvent = false;
		while (At < B - 6.f)
		{
			if (Event && !bEvent && At > EventAt && At < B - 52.f)
			{
				bEvent = true; static const struct { const char *Big, *Small; int Tone; } Say_[4] = { { "", "", 0 }, { "EMBER RAIN!", "Sweep up all you can", 2 }, { "THE GODS ARE FURIOUS!", "Keep moving", 1 }, { "PIP FOUND SOMETHING!", "Grab it!", 2 } }; Surprises.push_back({ R, At - 14.f, Say_[Event].Big, Say_[Event].Small, Say_[Event].Tone }); At += 9.f;
				if (Event == 1) { for (int l = -1; l <= 1; ++l) Glow(At, l, 12); At += 40.f; }
				else if (Event == 2) { for (int i = 0; i < 5; ++i) { Put(Kind::Block, At, Way, 1, 0.f); Items.back().By = Magic::Zeus; Way = Beside(Way); At += 11.5f; } At += 5.f; }
				else { static const Kind Gifts[4] = { Kind::Bolt, Kind::Sandals, Kind::Trident, Kind::Shield }; Put(Gifts[Dice.Index(R == Road::Cliffs ? 2 : 4)], At, 0, 3, 1.2f); for (int i = 0; i < 4; ++i) { const float P = At + 14.f + 10.f * static_cast<float>(i); if (P > B - 8.f) break; Put(i % 2 ? Kind::High : Kind::Low, P, 0, 3, 0.f); Glow(P + 3.f, Dice.Index(3) - 1, 2); } At += 62.f; }
				Last_ = -1; continue;
			}
			static const int Mix[13] = { 0, 1, 1, 2, 3, 3, 4, 5, 6, 7, 8, 8, 2 }; int What = Mix[Dice.Index(bHard ? 13 : 12)]; if (What == 8 && (!bStones || At > B - 62.f)) What = bStones ? 1 : 6; if ((What == 6 || What == 7) && At > B - 54.f) What = 0; if (What == Last_ && ++Again > 1) continue; if (What != Last_) { Again = 0; Last_ = What; }
			const float Gap = Dice.Range(bHard ? 13.5f : 15.f, bHard ? 16.5f : 19.f);
			switch (What)
			{
			case 0: Glow(At - 4.f, Way, 5); break;                                              // a breath, and embers
			case 1: { const int To = Beside(Way); Put(Kind::Block, At, Way, 1, 0.f); if (Dice.Index(3) == 0 && bBolts) Items.back().By = God; Glow(At - 1.f, To, 3); Way = To; break; }
			case 2: { const int To = Dice.Index(3) ? Beside(Way) : Way; for (int l = -1; l <= 1; ++l) if (l != To) Put(Kind::Block, At, l, 1, 0.f); Glow(At + 2.f, To, 3); Way = To; break; }
			case 3: Put(Kind::Low, At, 0, 3, 0.f); if (R == Road::Ocean && Dice.Index(2)) Items.back().By = God; else if (R == Road::Causeway && Dice.Index(2)) Items.back().By = Magic::Poseidon; Hop(At, Way); break;
			case 4: Put(Kind::High, At, 0, 3, 0.f); if (R == Road::Underworld && Dice.Index(2)) Items.back().By = God; break;
			case 6: for (int i = 0; i < 3; ++i) { for (int l = -1; l <= 1; ++l) if (l != Way) Put(Kind::Block, At, l, 1, 0.f); Glow(At - 2.f, Way, 3); if (i < 2) { Way = Beside(Way); At += Gap; } } break;      // a slalom: the gap jumps from lane to lane
			case 7: for (int i = 0; i < 3; ++i) { Put(i % 2 ? Kind::High : Kind::Low, At, 0, 3, 0.f); if (i % 2) Glow(At + 3.f, Way, 2); else Hop(At, Way); if (i < 2) At += Gap; } break;      // over, under, over
			case 8:
			{	// stones come down the road: nothing else stands where they roll
				At += 28.f; const int N = 1 + Dice.Index(2); for (int i = 0; i < N; ++i) { Put(Kind::Block, At, Way, 1, 0.f); Items.back().Roll = 7.f; Way = Beside(Way); At += i + 1 < N ? 19.f : 0.f; } Glow(At + 3.f, Way, 4); break;
			}
			default: if (bBolts) { const int To = Beside(Way); Put(Kind::Block, At, Way, 1, 0.f); Items.back().By = God; Glow(At + 1.f, To, 3); Way = To; } else { Put(R == Road::Ocean ? Kind::Low : Kind::High, At, 0, 3, 0.f); Items.back().By = God; } break;
			}
			At += Gap;
		}
	}

	// ---- what stands on the road. The first stretch of every level is set by hand and the rest is woven, always the same way for the story. Lanes are -1, 0, 1. Every row leaves at least one way through.
	void Game::Place()
	{
		Items.clear(); Braziers.clear(); Surprises.clear();                                         // numbers are never used twice: the host keeps one picture per number
		auto Put = [this](Road R, Kind K, float At, float L, int Lanes = 1, float High = 0.f) { Item I; I.Id = NextId++; I.What = K; I.On = R; I.S = At; I.X = L * Lane_; I.Lanes = Lanes; I.Y = High; Items.push_back(I); };
		auto By = [this](Magic M) { Items.back().By = M; };                       // the last thing put down is sent by a god
		auto Line = [&](Road R, float At, int L, int N) { for (int i = 0; i < N; ++i) Put(R, Kind::Ember, At + 2.6f * static_cast<float>(i), static_cast<float>(L), 1, .95f); };
		auto Hop = [&](Road R, float At, int L) { for (int i = -2; i <= 2; ++i) { const float U = static_cast<float>(i) / 2.f; Put(R, Kind::Ember, At + 4.2f * U, static_cast<float>(L), 1, 1.f + 1.45f * (1.f - U * U)); } };
		auto Low = [&](Road R, float At) { Put(R, Kind::Low, At, 0.f, 3); }; auto High = [&](Road R, float At) { Put(R, Kind::High, At, 0.f, 3); };
		auto One = [&](Road R, float At, int L) { Put(R, Kind::Block, At, static_cast<float>(L)); };
		auto Two = [&](Road R, float At, int Free) { for (int l = -1; l <= 1; ++l) if (l != Free) One(R, At, l); };

		const Road C = Road::Cliffs, O = Road::Ocean, U = Road::Underworld, W = Road::Causeway;
		if (bLearning) { Line(C, 37.f, -1, 6); Line(C, 62.f, 0, 6); Line(C, 86.f, 1, 5); One(C, 118.f, 1); One(C, 118.f, 0); Line(C, 112.f, -1, 4); Low(C, 144.f); Hop(C, 144.f, -1); Hop(C, 144.f, 0); High(C, 168.f); Line(C, 176.f, 0, 4); Low(C, 194.f); High(C, 216.f); }     // one new thing at a time, with room to breathe
		else if (Seed) { Random Dice(Seed); Line(C, 26.f, 0, 6); Weave(C, 54.f, 214.f, Dice, Dice.Index(2)); }
		else
		{
		Line(C, 26.f, 0, 6); One(C, 62.f, 0); By(Magic::Zeus); Line(C, 58.f, -1, 4); One(C, 78.f, -1); By(Magic::Zeus); Low(C, 92.f); Hop(C, 92.f, 0); High(C, 122.f); Line(C, 132.f, 1, 5); Two(C, 154.f, 1); Line(C, 166.f, 0, 4); One(C, 170.f, 1); By(Magic::Zeus); Low(C, 184.f); One(C, 205.f, 0); By(Magic::Zeus); One(C, 212.f, 1); By(Magic::Zeus); Line(C, 210.f, 0, 4);
		}
		Put(C, Kind::Bolt, 232.f, 0.f, 3, 1.2f);
		for (int i = 0; i < 7; ++i) { const float At = 250.f + 11.f * static_cast<float>(i); if (i % 3 == 2) Low(C, At); else if (i % 3 == 0) Two(C, At, i % 2 ? 1 : 2); else High(C, At); Line(C, At + 3.f, (i % 3) - 1, 3); }
		if (!Seed || bLearning) { Line(C, 352.f, -1, 4); Line(C, 352.f, 1, 4); }
		if (!bLearning && !Seed) { One(C, 328.f, 0); By(Magic::Zeus); One(C, 336.f, -1); By(Magic::Zeus); One(C, 344.f, 0); By(Magic::Zeus); }

		const float F = Course::ForkAt, M = Course::MergeAt; Random Dice(Seed ? Seed * 97 + 3 : 20274); auto Ev = [&](int Tale_) { return Seed ? Dice.Index(4) : Tale_; }; auto River = [&](Road R, float At, int N) { for (int l = -1; l <= 1; ++l) Line(R, At, l, N); };
		auto Gift = [&](Road R, Kind K, float At) { static const Kind Any[4] = { Kind::Bolt, Kind::Sandals, Kind::Trident, Kind::Shield }; Put(R, Seed ? Any[Dice.Index(4)] : K, At, 0.f, 3, 1.2f); };
		auto Gauntlet = [&](Road R, float At, int N) { for (int i = 0; i < N; ++i) { const float P = At + 12.f * static_cast<float>(i); if (i % 3 == 0) Low(R, P); else if (i % 3 == 1) High(R, P); else Two(R, P, 0); Line(R, P + 3.f, i % 3 - 1, 3); } };      // things to smash, fly over or surf through

		// the cliffs, further on: the meadow, the bridge over the gorge, and the fields where his lightning lives
		Weave(C, 374.f, 600.f, Dice, Ev(1));
		Weave(C, 656.f, 782.f, Dice, 0); Gift(C, Kind::Sandals, 800.f); Gauntlet(C, 816.f, 6); Weave(C, 926.f, 1118.f, Dice, Ev(0));
		Weave(C, 1178.f, 1330.f, Dice, 0);
		Surprises.push_back({ C, 1330.f, "THE SKY IS FALLING!", "Stay off the rings of light", 1 }); { int L = 0; for (int i = 0; i < 9; ++i) { const float At = 1352.f + 12.f * static_cast<float>(i); One(C, At, L); By(Magic::Zeus); L = L ? 0 : Dice.Index(2) ? 1 : -1; Line(C, At + 2.f, L, 2); } }
		Gift(C, Kind::Bolt, 1484.f); Gauntlet(C, 1500.f, 9); Weave(C, 1640.f, F - 68.f, Dice, 0); Line(C, F - 58.f, -1, 6); Line(C, F - 58.f, 1, 6); One(C, F - 18.f, 0); By(Magic::Zeus);      // the last of his temper, just before the crossroads

		// the sea road: gentle, full of embers
		if (Seed) { Line(O, F + 36.f, 0, 4); Weave(O, F + 54.f, F + 376.f, Dice, 1 + Dice.Index(3)); Line(U, F + 36.f, 0, 3); Weave(U, F + 54.f, F + 370.f, Dice, 1 + Dice.Index(3)); }
		else
		{
		for (int i = 0; i < 6; ++i) { const float A = F + 50.f + 54.f * static_cast<float>(i); const int L = (i * 2) % 3 - 1; Line(O, A - 8.f, L, 6); One(O, A + 14.f, L); Hop(O, A + 30.f, 0); Low(O, A + 30.f); if (i % 2 == 0) By(Magic::Poseidon); if (i % 2) High(O, A + 44.f); else if (i) { Low(O, A + 45.f); By(Magic::Poseidon); } }
		// the underworld: fewer embers, more in the way, and a relic that fills the flame
		for (int i = 0; i < 7; ++i) { const float A = F + 48.f + 46.f * static_cast<float>(i); const int G = (i * 2 + 1) % 3 - 1; Two(U, A, G); Line(U, A - 3.f, G, 3); if (i % 2) { High(U, A + 18.f); By(Magic::Hades); Two(U, A + 32.f, -G); } else { Low(U, A + 17.f); Hop(U, A + 17.f, G); High(U, A + 32.f); if (i % 4) By(Magic::Hades); } }
		}
		if (!Seed) { Put(O, Kind::Trident, F + 93.f, 0.f, 3, 1.2f); Put(U, Kind::Shield, F + 165.f, 0.f, 3, 1.25f); }      // one new gift at a time, each on the road of the one it was taken from
		Weave(O, F + 396.f, F + 600.f, Dice, Ev(0)); Weave(O, F + 656.f, F + 776.f, Dice, 0); River(O, F + 800.f, 15); River(O, F + 856.f, 12); Gift(O, Kind::Sandals, F + 914.f); Gauntlet(O, F + 930.f, 7); Weave(O, F + 1030.f, F + 1128.f, Dice, 0);      // the garden island is a breath, with the richest embers on the whole road
		Surprises.push_back({ O, F + 1196.f, "THE SEA IS RISING!", "Jump every wave", 1 }); { int L = 1; for (int i = 0; i < 6; ++i) { const float At = F + 1214.f + 17.f * static_cast<float>(i); Low(O, At); By(Magic::Poseidon); Hop(O, At, L); if (i % 2) L = L ? 0 : -1; } }
		Weave(O, F + 1322.f, F + 1420.f, Dice, 0); Gift(O, Kind::Trident, F + 1432.f); Gauntlet(O, F + 1448.f, 9); Weave(O, F + 1590.f, M - 30.f, Dice, 0);
		Weave(U, F + 384.f, F + 600.f, Dice, Ev(3)); Weave(U, F + 656.f, F + 786.f, Dice, 0); River(U, F + 806.f, 14); Put(U, Kind::Relic, F + 850.f, 0.f, 3, 1.2f); Weave(U, F + 882.f, F + 1128.f, Dice, Ev(0));      // the relic lies in the middle of his hall
		Weave(U, F + 1188.f, F + 1384.f, Dice, 0); Gift(U, Kind::Bolt, F + 1398.f); Gauntlet(U, F + 1414.f, 9); Weave(U, F + 1556.f, M - 30.f, Dice, 0);
		// the causeway: one last run before the water opens
		Line(W, M + 22.f, 0, 5); Weave(W, M + 46.f, M + 230.f, Dice, 0); Gift(W, Kind::Bolt, M + 244.f); Gauntlet(W, M + 260.f, 8); Weave(W, M + 386.f, M + 512.f, Dice, 0); { const float B = M + 588.f; Line(W, B, 0, 8); Line(W, B + 24.f, -1, 4); Line(W, B + 24.f, 1, 4); }
		{	// the quay: a run between the nets and the crates, and after that embers to lean for while he is in the air
			const Road N = Road::Harbour; const float Q = Course::HarbourAt; Line(N, Q + 24.f, 0, 4); if (Seed) Weave(N, Q + 42.f, Q + 104.f, Dice, 0); else { One(N, Q + 43.f, 0); Line(N, Q + 42.f, -1, 3); Low(N, Q + 60.f); Hop(N, Q + 60.f, -1); High(N, Q + 79.f); Two(N, Q + 96.f, 0); Line(N, Q + 95.f, 0, 4); }
			Weave(N, Q + 120.f, Q + 284.f, Dice, 0); Gift(N, Kind::Sandals, Q + 300.f); Gauntlet(N, Q + 316.f, 7); Weave(N, Q + 424.f, Q + 572.f, Dice, 0);
			for (int i = 0; i < 17; ++i) Line(N, Q + 676.f + 62.f * static_cast<float>(i), (i * 2) % 3 - 1, 4);
		}

#include "Sim/TorchTemples.inl"
		Temples.clear(); for (const auto& T : TemplesAt) Temples.push_back({ { T[0], T[1], T[2] }, T[3], T[4] });
		auto Lamps = [this](Road R, float A, float B, float Gap) { for (float At = A; At < B; At += Gap) for (int s = -1; s <= 1; s += 2) Braziers.push_back({ R, At, static_cast<float>(s) * 5.3f }); };
		Lamps(C, 20.f, F - 2.f, 42.f); Lamps(O, F + 50.f, M - 40.f, 42.f); Lamps(U, F + 50.f, M - 40.f, 34.f); Lamps(W, M + 12.f, Course::EndAt - 20.f, 48.f); Lamps(Road::Harbour, Course::HarbourAt + 18.f, Course::HarbourEnd, 36.f);
		std::stable_sort(Items.begin(), Items.end(), [](const Item& A, const Item& B) { return A.S < B.S; });
	}

	void Game::ToTitle() { Begin(LevelTheft); Now = State::Title; Opening = 0.f; Pace = 0.f; Doing = Move::Idle; Did = 0.f; Told = Caption = Notice(); bCamSet = false; Pose(0.016f, 0.f); TickGriffin(1.f); TickCamera(0.016f, 0.016f); }

	void Game::Begin(int Which, bool bLearn, float FromS)
	{
		const bool bTitle = Now == State::Title; Id = Which; const LevelInfo& L = Level(Id); const bool bPart = FromS >= 0.f; const Road Keep = Branch; bTutorial = bLearn && Id == LevelTheft; bJourney = false; if (!bPart) FromS = L.From;
		Now = State::Running; StateFor = 0.f; S = FromS; Checkpoint = FromS; Flame = .85f; Dash = DashLeft = Dawn = 0.f; X.Reset(0.f); Lane = 0; Y = 0.f; bChosen = FromS >= Course::ForkAt; Branch = Id == LevelSea ? Road::Ocean : Id == LevelDead ? Road::Underworld : bChosen ? Keep : Road::Ocean;
		Tally = Score(); Told = Caption = Notice(); Last = Popup(); Boss.Reset(); Giant.Reset(); Doing = Move::Run; Did = 0.f; Takes = 1.f; Pace = FromS > 0.f ? 11.f : 8.f; Slow = SlowTo = 1.f; SlowFor = Trauma = Safe = Staggered = 0.f; TorchUp = 1.f; bCarried = bDive = bArrived = bAblaze = false; Stand = 0.f; FlyLeft = Fly = Surf = StoneLeft = Guard = 0.f; Stoned = 9.f; Stones = 0; bSurf = bTrail = bLanding = false; FlyY.Reset(0.f); Queued = Swipe::None; Rng.Reset(3); SinceMove = 9.f; Quiet = 0.f; Told_ = 0; Heard = 0; Ladder = 0; LastEmber = -9.f; Flash = 0.f; NextBolt = 6.f;
		bLearning = bLearn; Ready = 0.f; Asked = AskNone; AskedFor = 0.f; bPointAtFlame = false; Lesson = FromS > 0.f ? 99 : 0; Praised = 0; for (int& T : Taught) T = FromS > 0.f ? 1 : 0; bToldEmber = FromS > 0.f; bToldFork = bToldRoad = false; Place(); for (Item& I : Items) if (I.S < S + 12.f) I.bGone = true; for (Brazier& B : Braziers) if (B.S < S) B.Lit = 1.f; { const Vec3 Her = Under().Pos; for (Temple& T : Temples) if (T.P.z - Her.z < 40.f) T.Lit = 1.f; }
		PetV = {}; Pet.Pos = World(FromS <= 0.f ? 1.4f : -1.4f, 2.4f, S + 1.f); if (!bTitle) bCamSet = false; Opening = bPart || bTutorial ? 0.f : OpeningFor;
		if (bTutorial) Tell("LEARN TO RUN", "Nice and slow. I will show you every move.", 3.f, Swipe::None, 2); Say("start");
	}

	void Game::Retry()
	{
		const Score Keep = Tally; const int Heads = IsLast() ? std::min(2, Foe().Round) : 0; const bool bMet = IsLast() && Foe().Now != Battle::Phase::Away, bShrine = !bMet && !bTutorial && Checkpoint > Level(Id).From + 1.f; const Road R = Branch; const uint32_t Was = Heard; ++Falls;
		Begin(Id, bLearning, bShrine ? Checkpoint : -1.f); Branch = R; Opening = 0.f; Told_ = 1; Heard = Was; Ready = ReadyFor; Line(Falls % 2 ? "vo_again1" : "vo_again2");
		if (bMet || bShrine) { Tally.Points = Keep.Points * .5; Tally.Hits = Keep.Hits; Tally.Embers = Keep.Embers; Tally.Perfect = Keep.Perfect; Tally.Seconds = Keep.Seconds; }
		if (bMet) { S = BossS() - 18.f; if (Heads) Foe().Start(*this, Heads); bCamSet = false; }
	}

	void Game::Line(const char* VoiceId)
	{
		const VoiceLine* V = FindVoice(VoiceId); if (!V) return; Say(VoiceId); Caption = Notice(); Caption.Big = V->Text; Caption.Small = V->Who; Caption.Life = V->Seconds + .5f; Caption.Tone = V->Who[0] ? 1 : 0;
	}

	/// Nothing counts after the finish: what is on the board is what the last page shows.
	void Game::Gain(int Points, const char* Word, float Warm)
	{
		if (bTutorial || Now == State::Won) return; const int Was = Tally.Times(); if (Word[0]) Tally.Heat = std::min(31.f, Tally.Heat + Warm); Tally.Points += static_cast<double>(Points) * Was; Tally.TopTimes = std::max(Tally.TopTimes, Tally.Times()); if (std::strcmp(Word, "CLOSE!") == 0) ++Tally.Close;
		if (Word[0]) { Last.Text = Word; Last.Points = Points * Was; Last.Age = 0.f; } if (Tally.Times() > Was) Say("chain", .6f);
	}

	/// The end of a level: what is left of the flame and a clean run are worth something, then the host shows the page.
	void Game::Finish()
	{
		Now = State::Won; StateFor = 0.f; DashLeft = 0.f; Asked = AskNone; Told = Notice(); if (bTutorial) { Say("clear"); Events.push_back({ EventType::Save, "learned", {}, 1.f }); return; }
		Tally.FlameBonus = static_cast<int>(Flame * 100.f) * 100; Tally.CleanBonus = Tally.Hits == 0 ? 10000 : 0; Tally.Points += Tally.FlameBonus + Tally.CleanBonus; if (!IsLast()) { Say("clear"); Events.push_back({ EventType::Save, "won", {}, 1.f }); }
	}

	/// The story as it is told along the way: each line once, when she gets there.
	void Game::Tale()
	{
		if (bTutorial || Now != State::Running) return;
		if (!Told_) { if (Opening > 0.f && Opening < OpeningFor - .7f) { Told_ = 1; Line(Level(Id).Voice); } else if (Opening <= 0.f) Told_ = 1; return; }
		constexpr float F = Course::ForkAt, Q = Course::HarbourAt; static const struct { int L; float At; const char* Id; bool bDash; } All[] = {
			{ LevelTheft, 262.f, "vo_mine", true }, { LevelTheft, 318.f, "vo_girl", false }, { LevelTheft, 694.f, "vo_bridge", false }, { LevelTheft, 1236.f, "vo_sky", false }, { LevelTheft, F - 92.f, "vo_roads", false },
			{ LevelSea, F + 200.f, "vo_night", false }, { LevelSea, F + 690.f, "vo_city", false }, { LevelDead, F + 190.f, "vo_list", false }, { LevelDead, F + 796.f, "vo_hall", false },
			{ LevelNight, Q + 180.f, "vo_quay", false }, { LevelNight, Q + 540.f, "vo_wake", false }, { LevelNight, Q + 578.f, "vo_statue", false } };
		if (Caption.IsOn()) return; uint32_t Bit = 1; for (const auto& T : All) { if (T.L == Id && !(Heard & Bit) && S > T.At && S < T.At + 60.f && (!T.bDash || IsDashing())) { Heard |= Bit; Line(T.Id); return; } Bit <<= 1; }
	}

	bool Game::IsShown(const Item& I) const
	{
		if (I.bGone || I.S < S - 14.f || I.S > S + 210.f) return false;
		return I.On == Road::Cliffs || I.On == Road::Causeway || I.On == Road::Harbour || !bChosen || I.On == Branch;
	}

	void Game::Tell(const char* Big, const char* Small, float Life, Swipe Show, int Tone) { Told.Big = Big; Told.Small = Small; Told.Life = Life; Told.Age = 0.f; Told.Show = Show; Told.Tone = Tone; }

	void Game::AskMove(const char* Big, const char* Small, int Moves) { if (Asked != AskNone) return; Asked = Moves; AskedFor = 0.f; AskBig = Big; AskSmall = Small; Told = Notice(); Say("fork", .6f); }

	void Game::Drop(Kind What, float Along, float Across, float High) { Item I; I.Id = NextId++; I.What = What; I.On = Here(); I.S = Along; I.X = Across; I.Y = High > 0.f ? High : 1.f; if (Foe().IsOn()) I.On = Id == LevelNight ? Road::Harbour : Road::Causeway; Items.push_back(I); }

	void Game::StartDash(float Seconds, bool bWave)
	{
		if (DashLeft <= 0.f || bWave != bSurf) { Say(bWave ? "wave" : "dash"); Kick(.35f); Burst(bWave ? "surf" : "bolt", World(X.x, 1.f, S), 1.4f); } DashLeft = std::max(DashLeft, Seconds); bSurf = bWave;
		if (bWave && Doing != Move::Run) { if (Doing == Move::Fly) FlyLeft = 0.f; else { Act(Move::Run, 1.f); } }
	}

	void Game::StartFlying()
	{
		Say("fly"); Say("chirp", .9f); Burst("fly", World(X.x, .4f, S), 1.f); FlyLeft = FlyFor; bTrail = true; bLanding = false; if (Doing != Move::Fly) { FlyY.Reset(Y); Act(Move::Fly, 1.f); } QueuedFor = 0.f;
	}

	void Game::StartShield() { Say("shield"); Burst("shield", World(X.x, 1.2f, S), 1.f); Stones = StonesMost; StoneLeft = StoneFor; Stoned = 9.f; }

	std::vector<Prop> Game::Props() const
	{
		std::vector<Prop> Out; const Quat H = Shown.Frame.Turn(); auto At = [&](size_t J) { return Shown.Frame.Pos + H.Rotate(Shown.Body.At[J]); }; const Vec3 Z(0.f, 0.f, 1.f);
		if (Fly > .02f) for (int s = 0; s < 2; ++s)
		{	// a wing on the outside of each ankle, beating
			const int k = s;
			const float Sg = k ? 1.f : -1.f, Beat = -.12f + .48f * std::sin(Clock * 15.f + static_cast<float>(s) * .7f); Out.push_back({ 1 + s * 2 + k, k ? "SM_WingR" : "SM_WingL", At(s ? FootR : FootL) + Up * .05f, H * Quat::Axis(Z, Sg * Beat), 1.85f * Fly * (1.f + .15f * std::sin(Pi * Fly)) });
		}
		if (Guard > .02f)
		{	// on her left arm with the face turned out, where the player sees it; it swings round to meet a blow
			const float Ring = std::max(0.f, 1.f - Stoned * 2.6f); const Quat Face = H * Quat::Axis(Up, Lerp(-2.15f + .12f * std::sin(Clock * 2.3f), -.25f, Smooth01(Ring * 1.6f))) * Quat::Axis(Vec3(1.f, 0.f, 0.f), .10f); Out.push_back({ 0, "SM_Shield", Lerp(At(ForeL), At(HandL), .72f) + Face.Rotate(Z * .10f), Face, Guard * (1.f + .28f * Ring * std::sin(Stoned * 34.f) + .2f * Ring) });
		}
		if (Id == LevelNight) Giant.Props(Out);
		if (Surf > .02f) { const Spot F = Under(); Out.push_back({ 5, "SM_Wave", F.Local(X.x, -.55f * (1.f - Surf)), F.Turn() * Quat::Axis(Up, Clamp(X.v * .045f, -.4f, .4f)) * Quat::Axis(Z, Clamp(-X.v * .035f, -.3f, .3f)), .35f + .65f * Surf }); }
		return Out;
	}

	void Game::Hurt(float Cost, bool bGentle)
	{
		if (Safe > 0.f || IsDashing() || Foe().IsFinishing() || Now != State::Running) return;
		if (Stones > 0)
		{	// the shield looks at it, and it is a statue, and then it is gravel
			--Stones; Stoned = 0.f; Safe = .30f; Kick(.5f); Say("stone"); Hold(.35f, .10f); Burst("stone", World(X.x, 1.2f, S + 1.2f), 1.f); Gain(400, "STONE!", 1.f); if (Stones == 0) StoneLeft = 0.f; return;
		}
		if (bEasy || bLearning) Cost *= .65f; if (bLearning && S < Course::ForkAt) Cost = 0.f;             // nothing can go wrong in the first lesson
		Flame = bGentle ? std::max(.10f, Flame - Cost) : Flame - Cost; ++Tally.Hits; Tally.Heat = 0.f; Say("ouch", .9f); Say("squeak", .5f); Safe = 1.3f; Staggered = .75f; Pace *= .55f; Kick(.55f); Say("hurt"); Burst("hurt", World(X.x, 1.f, S));
		if (Flame <= 0.f) { Flame = 0.f; Now = State::Fallen; StateFor = 0.f; Doing = Move::Crash; Did = 0.f; bDive = false; Told = Notice(); Say("out"); return; }
		if (Doing == Move::Run || Doing == Move::Slide) { Act(Move::Stumble, .75f); }
	}

	void Game::Carry(Move M, float T, float Along, float Across, float Up_) { bCarried = true; Doing = M; Did = T; Takes = 1.f; S = Along; X.Reset(Across); Lane = 0; Y = Up_; }

	void Game::Act(Move M, float Seconds) { Doing = M; Did = 0.f; Takes = Seconds; bDive = false; }

	float Game::ForkShown() const { return bChosen || S < Course::ForkAt - 96.f ? 0.f : Smooth01((S - (Course::ForkAt - 96.f)) / 10.f); }

	void Game::OnSwipe(Swipe W)
	{
		if (Now != State::Running || W == Swipe::None || Ready > 0.f) return;
		if (Asked != AskNone)
		{	// time is standing still for a lesson: only the move it asks for sets it going again
			if (Answer()) return;
			if (!(Asked & AskFor(W))) { AskedFor = .25f; return; }
			Asked = AskNone; Slow = .35f; Say("light");
		}
		if (Foe().OnSwipe(*this, W)) return;
		if ((Doing == Move::Fly || (bSurf && DashLeft > 0.f)) && (W == Swipe::Up || W == Swipe::Down)) return;        // nothing to jump over up there
		if (W == Swipe::Left || W == Swipe::Right)
		{
			const int D = W == Swipe::Left ? -1 : 1; const bool bFork = !bChosen && S > Course::ForkAt - 70.f; const int To = bFork ? D : static_cast<int>(Clamp(static_cast<float>(Lane + D), -1.f, 1.f));
			if (To != Lane) { Lane = To; SinceMove = 0.f; Say("swish", .7f); }
		}
		else if (W == Swipe::Up) { if (Doing == Move::Jump) { Queued = W; QueuedFor = .22f; } else { Act(Move::Jump, JumpTime); Say("jump"); if (++Leaps % 3 == 1) Say("effort", .6f); } }
		else if (Doing == Move::Jump) bDive = true;
		else { Act(Move::Slide, SlideTime); Say("slide"); }
	}

	void Game::TickMoves(float Dt)
	{
		if (bCarried) { bCarried = false; if (!Foe().IsFinishing()) { Doing = Move::Run; Did = 0.f; Y = 0.f; } else return; }
		Did += Dt; QueuedFor = std::max(0.f, QueuedFor - Dt);
		if (Doing == Move::Fly)
		{	// up, along, and when the wings tire, down, with a gust that clears the road she lands on
			FlyLeft = std::max(0.f, FlyLeft - Dt); if (Foe().IsOn()) FlyLeft = 0.f;
			if (FlyLeft <= 0.f && !bLanding)
			{
				bLanding = true; Say("whoosh"); Burst("gust", World(X.x, .6f, S + 9.f), 1.f);
				for (Item& I : Items) if (IsObstacle(I.What) && I.On == Here() && !I.bGone && !I.bBroken && !I.bPassed && I.S > S - 1.f && I.S < S + 1.45f * (Pace + I.Roll)) { const Spot F = Under(); I.bPassed = I.bBroken = true; I.Broken = 0.f; I.Fly = F.Ahead * (Pace * 1.1f) + F.Right * (I.X > .1f ? 4.f : I.X < -.1f ? -4.f : 0.f) + Up * 4.f; Burst("break", World(I.X, .8f, I.S), .7f); ++Tally.Smashed; Gain(100, "GUST!", .2f); }
			}
			FlyY.To(FlyLeft > 0.f ? FlyHigh + .16f * std::sin(Clock * 2.6f) : -.45f, FlyLeft > 0.f ? 5.5f : 6.5f, Dt); Y = std::max(0.f, FlyY.x);
			if (bLanding && Y <= 0.f) { bLanding = false; Say("land"); Burst("land", World(X.x, .05f, S), 1.1f); Act(Move::Run, 1.f); }
			return;
		}
		if (Doing == Move::Jump)
		{
			const float K = Clamp01(Did / Takes);
			if (bDive) Y = std::max(0.f, Y - 17.f * Dt); else Y = 4.f * JumpHigh * K * (1.f - K);
			if (K >= 1.f || (bDive && Y <= 0.f)) { const bool bSlide = bDive; Y = 0.f; Say("land", .6f); Burst("land", World(X.x, .05f, S), .6f); if (bSlide) { Act(Move::Slide, SlideTime); Say("slide"); } else if (QueuedFor > 0.f) { Act(Move::Jump, JumpTime); Say("jump"); } else Act(Move::Run, 1.f); QueuedFor = 0.f; }
		}
		else if ((Doing == Move::Slide || Doing == Move::Stumble || Doing == Move::Crouch) && Did >= Takes) Act(Move::Run, 1.f);
	}

	void Game::TickRun(float Dt)
	{
		TickMoves(Dt); Safe = std::max(0.f, Safe - Dt); Staggered = std::max(0.f, Staggered - Dt); if (Foe().IsFinishing()) { DashLeft = 0.f; bSurf = false; Surf = Guard = Fly = 0.f; Stones = 0; Dash = MoveTowards(Dash, 0.f, Dt * 1.5f); return; }
		if (DashLeft > 0.f && DashLeft <= Dt && !Foe().IsOn() && std::any_of(Items.begin(), Items.end(), [this](const Item& I) { return IsObstacle(I.What) && !I.bPassed && !I.bGone && I.On == Here() && I.S > S - 1.f && I.S < S + .75f * (Pace + I.Roll); })) DashLeft = Dt * 1.01f;      // the power never runs out just before something hits her
		Fly = MoveTowards(Fly, Doing == Move::Fly && !bLanding ? 1.f : 0.f, Dt * 3.2f); Surf = MoveTowards(Surf, bSurf && DashLeft > 0.f ? 1.f : 0.f, Dt * 3.f); StoneLeft = std::max(0.f, StoneLeft - Dt); if (StoneLeft <= 0.f) Stones = 0; Stoned += Dt; Guard = MoveTowards(Guard, Stones > 0 || Stoned < .35f ? 1.f : 0.f, Dt * 4.f);
		DashLeft = std::max(0.f, DashLeft - Dt); Dash = MoveTowards(Dash, DashLeft > 0.f ? 1.f : 0.f, Dt * (DashLeft > 0.f ? 5.f : 1.8f));
		const bool bFight = Foe().Now == Battle::Phase::Fight || Foe().Now == Battle::Phase::Intro || Foe().Now == Battle::Phase::Breather; const float Easy = bLearning ? .84f : bEasy ? .88f : 1.f, Base = bFight ? 13.5f * Easy : bLearning && S < Course::ForkAt ? 8.5f + 1.8f * Clamp01(S / 380.f) : Easy * (11.f + 5.f * Clamp01((Id == LevelTheft ? S : 420.f) / 420.f) + .5f * static_cast<float>(Stage())), Top = Base * (1.f + .78f * Dash) * (Staggered > 0.f ? .72f : 1.f);
		Pace += (Top - Pace) * (1.f - std::exp(-(Dash > 0.f ? 6.f : 3.2f) * Dt)); S += Pace * Dt; X.To(static_cast<float>(Lane) * Lane_, 10.5f, Dt); Tally.Seconds += Dt; SinceMove += Dt; if (!bTutorial) Tally.Points += static_cast<double>(Pace * Dt * 10.f) * Tally.Times();
		if (!IsDashing() && Foe().Now == Battle::Phase::Away && Opening <= 0.f) { Flame -= .020f * Dt; if (Flame <= .02f) Flame = .02f; }

		if (!bChosen)
		{
			if (S > Course::ForkAt - 96.f && !bToldFork) { bToldFork = true; Say("chirp", .7f); Tell("CHOOSE YOUR ROAD", "", 3.f, Swipe::None, 2); Say("fork"); }
			if (S > Course::ForkAt - 26.f && Lane == 0) { Lane = X.x > 0.2f ? 1 : -1; Say("swish", .7f); }
			if (S >= Course::ForkAt) { bChosen = true; Branch = Lane > 0 ? Road::Underworld : Road::Ocean; Say("chosen"); if (Branch == Road::Ocean) Tell("POSEIDON'S ROAD", "Plenty of embers. Mind the waves.", 2.6f, Swipe::None, 2); else Tell("ROAD OF THE DEAD", "Dark and dangerous. A relic waits below.", 2.6f, Swipe::None, 1); }
		}
		for (Surprise& U : Surprises) if (!U.bDone && U.On == Here() && S > U.S) { U.bDone = true; if (S < U.S + 8.f) { Tell(U.Big, U.Small, 2.2f, Swipe::None, U.Tone); Say(U.Tone == 1 ? "rumble" : "chirp", .8f); } }
		if (bTutorial && S > 322.f) { Finish(); return; }
		if (bJourney) Id = S > Course::MergeAt ? LevelHydra : S < Course::ForkAt + 9.f ? LevelTheft : Branch == Road::Underworld ? LevelDead : LevelSea;      // one chapter flows into the next
		if (!bJourney && !IsLast() && S > Level(Id).To) { Finish(); return; }
		{	// a shrine: what she has done so far is kept, and the flame is fed
			int N = 0; for (const StageInfo& T : Stages()) { if (T.Level != Id) continue; if (++N < 2 || S < T.At || Checkpoint >= T.At) continue; Checkpoint = T.At; Flame = std::max(Flame, .80f); Tell(T.Name, T.Small, 3.f, Swipe::None, 2); Say("shrine"); Say("fire", .5f); Say("chirp", .7f); Burst("shrine", World(0.f, 1.2f, S + 2.f), 1.f); Gain(1000, "SHRINE!", 2.f); for (Brazier& B : Braziers) if (std::fabs(B.S - S) < 50.f) B.Flare = 1.f; }
		}
		if (S > BossS() && Foe().Now == Battle::Phase::Away) Foe().Start(*this);
	}

	void Game::TickItems(float Dt)
	{
		const float R = Course::HalfRoad; (void)R;
		for (Item& I : Items)
		{
			I.Spin += Dt; if (I.bBroken) { I.Broken += Dt; if (I.Broken > 1.4f) I.bGone = true; continue; }
			if (I.bGone || !IsShown(I) || Here() != I.On) continue;
			const float Ahead = I.S - S, Off = X.x - I.X;
			if (I.Roll > 0.f && Ahead < RollFrom && Now == State::Running) { if (I.Rolled <= 0.f) { Say("roll", .9f); Kick(.12f); } I.S -= I.Roll * Dt; I.Rolled += I.Roll * Dt; }
			if (I.By != Magic::None && !I.bPassed)
			{	// first the mark on the road, then the blow
				const float In = Ahead / std::max(7.f, Pace); I.Heat = Clamp01(1.f - (In - .50f) / 1.5f); if (I.Heat > 0.f && I.Heat < .3f && I.By == Magic::Zeus && static_cast<int>(I.Spin * 9.f) != static_cast<int>((I.Spin - Dt) * 9.f)) Say("charge", .5f);
				if (!I.bStruck && In < .50f) { I.bStruck = true; I.Spin = 0.f; const Vec3 At = World(I.X, .1f, I.S); if (I.By == Magic::Zeus) { Burst("strike", At, 1.f); Burst("shatter", At, .8f); Say("thunder", 1.f); Kick(.6f); Flash = 1.f; } else if (I.By == Magic::Poseidon) { Burst("surge", At, 1.f); Say("wave", .7f); } else { Burst("shade", At, 1.f); Say("whoosh", .8f); } }
			}
			if (IsObstacle(I.What))
			{
				if (I.bPassed || Ahead > .45f) continue; I.bPassed = true; if (Ahead < -4.f) continue;
				if (std::fabs(Off) > 1.02f * static_cast<float>(I.Lanes) + .12f) { if (I.What == Kind::Block && std::fabs(Off) < 3.f && !IsDashing()) { const bool bClose = SinceMove < .42f; ++Tally.Dodged; Gain(bClose ? 300 : 100, bClose ? "CLOSE!" : "DODGED"); if (bClose) { Say("whoosh", .8f); Hold(.45f, .12f); } } continue; }
				if (Doing == Move::Fly) { ++Tally.Dodged; Gain(150, "SOAR"); continue; }
				const bool bClear = I.What == Kind::Low ? Y > .62f : I.What == Kind::High && (IsSliding() || Foe().IsFinishing());
				if (bClear && !IsDashing()) { ++Tally.Dodged; Say("whoosh", .7f); const bool bFine = Did < (I.What == Kind::Low ? .30f : .22f); Gain(bFine ? 300 : 150, bFine ? "CLOSE!" : I.What == Kind::Low ? "LEAP" : "SLIDE"); if (I.What != Kind::Block && Taught[static_cast<int>(I.What)] < 9) ++Taught[static_cast<int>(I.What)]; if (bLearning && Praised < 6) { static const char* const Words[3] = { "NICE!", "GREAT!", "PERFECT!" }; Tell(Words[Praised++ % 3], "", .8f, Swipe::None, 2); } continue; }
				if (bClear && IsDashing() && I.What == Kind::Low && Y > 1.f) continue;
				const Vec3 At = World(I.X + (I.Lanes > 1 ? Off : 0.f), I.What == Kind::High ? 1.9f : .7f, I.S); const Spot F = Under();
				const bool bStone = Stones > 0 && !IsDashing(); I.bBroken = true; I.Fly = F.Ahead * (Pace * .75f) + F.Right * (Off < 0.f ? 3.f : -3.f) + Up * 5.f; Burst("break", At, IsDashing() ? 1.5f : 1.f); Say("smash", .9f);
				if (IsDashing()) { ++Tally.Smashed; Kick(.3f); Gain(250, "SMASH!", .8f); } else { Hurt(.28f, false); if (bLearning && !bStone && Now == State::Running) { Tell("NEARLY!", I.What == Kind::Low ? "Jump a little sooner" : I.What == Kind::High ? "Slide a little sooner" : "Move to a clear lane", 1.6f, Swipe::None, 1); int& T = Taught[static_cast<int>(I.What)]; T = std::min(T, 1); } }
				continue;
			}
			const float Reach = IsDashing() ? 2.9f : 1.25f;
			if (I.What == Kind::Ember && IsDashing() && Ahead < 9.f && Ahead > -2.f) { I.X += (X.x - I.X) * (1.f - std::exp(-9.f * Dt)); I.Y += (Y + 1.f - I.Y) * (1.f - std::exp(-9.f * Dt)); }
			else if (I.What == Kind::Ember && PipStage > 0 && Now == State::Running && !IsFlying() && Ahead < 7.f && Ahead > -1.f && std::fabs(Off) > 1.f && std::fabs(Off) < .95f + .42f * static_cast<float>(PipStage)) { const float K = 1.f - std::exp(-(5.f + static_cast<float>(PipStage)) * Dt); I.X += (X.x - I.X) * K; I.Y += (Y + 1.f - I.Y) * K; }      // Pip fetches it
			if (I.What == Kind::Bolt && Foe().IsOn()) I.X += (X.x - I.X) * (1.f - std::exp(-6.f * Dt));
			if (Ahead < .9f && Ahead > -2.2f && std::fabs(Off) < Reach + (I.Lanes > 1 ? 2.4f : 0.f) && (I.Lanes > 1 || Foe().IsOn() || std::fabs(Y + 1.f - I.Y) < 1.35f))
			{
				I.bGone = true; const Vec3 At = World(I.X, I.Y, I.S);
				if (I.What == Kind::Ember) { if (Now == State::Running) ++Tally.Embers; Gain(50); if (!bTutorial) Tally.Heat = std::min(31.f, Tally.Heat + .2f); Feed(.013f); if (Clock - LastEmber > .04f) { static const char* const Notes[8] = { "ember", "ember1", "ember2", "ember3", "ember4", "ember5", "ember6", "ember7" }; Ladder = Clock - LastEmber > .9f ? 0 : Ladder + 1; const int N = Ladder % 14; Say(Notes[N < 8 ? N : 14 - N], .7f); LastEmber = Clock; }      // a string of them climbs a scale and comes down again
				 Burst("ember", At); if (!bToldEmber && !bLearning) { bToldEmber = true; Tell("EMBERS FEED YOUR FLAME", "", 2.f, Swipe::None, 2); } }
				else if (I.What == Kind::Bolt) { Gain(500, "LIGHTNING!"); const bool bFight = Foe().IsOn(); StartDash(bFight ? 6.f : bLearning ? 5.4f : DashFor); Tell(bFight ? "LIGHTNING DASH!" : "ZEUS'S LIGHTNING!", bFight ? (Id == LevelNight ? "Get to his fist" : "Get to the head") : "Smash straight through everything", 1.7f, Swipe::None, 2); }
				else if (I.What == Kind::Sandals) { Gain(500, "WINGS!"); StartFlying(); Tell("HERMES' SANDALS!", "Steer through the sky", 1.9f, Swipe::None, 2); }
				else if (I.What == Kind::Trident) { Gain(500, "WAVE!"); StartDash(DashFor, true); Tell("POSEIDON'S WAVE!", "Ride it straight through", 1.9f, Swipe::None, 2); }
				else if (I.What == Kind::Shield) { Gain(500, "SHIELD!"); StartShield(); Tell("MEDUSA'S SHIELD!", "The next three hits turn to stone", 2.1f, Swipe::None, 2); }
				else { Feed(1.f); Gain(2500, "RELIC!", 4.f); Tell("RELIC OF THE DEEP", "Your flame is full", 2.2f, Swipe::None, 2); Say("relic"); Say("chirp", .9f); Burst("relic", At, 1.6f); }
			}
		}
		if (bTrail)
		{	// a winding road of embers in the sky, as long as the wings will carry her
			bTrail = false; const float Far = std::max(12.f, Pace) * (FlyFor - .6f); int Way = Lane, Side = Lane > 0 ? -1 : 1; int n = 0;
			for (float D = 11.f; D < Far; D += 2.7f, ++n) { if (n % 6 == 5) { if (Way + Side > 1 || Way + Side < -1) Side = -Side; Way += Side; continue; } Item I; I.Id = NextId++; I.What = Kind::Ember; I.On = Course::At(S + D, Branch); I.S = S + D; I.X = static_cast<float>(Way) * Lane_; I.Y = FlyHigh + 1.f; Items.push_back(I); }
			std::stable_sort(Items.begin(), Items.end(), [](const Item& A, const Item& B) { return A.S < B.S; });
		}
		if (Items.size() > 400) Items.erase(std::remove_if(Items.begin(), Items.end(), [this](const Item& I) { return I.bGone && I.S < S - 30.f; }), Items.end());
		TickLights(Dt);
	}

	/// Lightning far off over the sea wherever a storm hangs: nothing to dodge, only weather.
	void Game::TickStorm(float Dt)
	{
		if (Here() == Road::Underworld || Id == LevelNight || Light().Rain < .5f || (NextBolt -= Dt) > 0.f) return;
		NextBolt = 3.6f + 3.f * (1.f + std::sin(S * .37f)); const float Side = Here() == Road::Cliffs || std::sin(S * .11f) < 0.f ? -1.f : 1.f; const Spot P = Course::Where(S + 210.f + 60.f * std::sin(S * .53f), Branch); Vec3 At = P.Local(Side * (95.f + 55.f * std::sin(S * .29f)), 0.f); At.y = 0.f; Burst("far", At, 1.f); Flash = std::max(Flash, .5f); if (!Foe().IsOn()) Say("thunder", .30f);
	}

	/// The world was left dark. Bowls beside the road catch as she comes by, temples on the hills wake one after another, and at the very end
	/// the light runs back along the whole road she came.
	void Game::TickLights(float Dt)
	{
		const float Run = LightRun(); const Vec3 Her = Under().Pos;
		auto Burn = [&](auto& L, bool bNear, float FromHome, float Quick) { const bool bWas = L.Lit > 0.f; if (bNear || Dawn >= 1.f) L.Lit = Clamp01(L.Lit + Dt * Quick); L.Flare = std::max(0.f, L.Flare - Dt * 1.1f); if (Run > 0.f && FromHome <= Run && FromHome > Run - 120.f * Dt - .01f) { L.Flare = 1.f; L.Lit = std::max(L.Lit, .5f); } return !bWas && L.Lit > 0.f; };
		for (Brazier& B : Braziers) if (B.On == Here() || B.On == Course::At(S + 10.f, Branch) || bArrived) if (Burn(B, S > B.S - 9.f, GoalS() - B.S, 3.f) && Now == State::Running) Say("light", .35f);
		for (Temple& T : Temples)
		{
			const float Dx = T.P.x - Her.x, Dz = T.P.z - Her.z, Far = std::sqrt(Dx * Dx + Dz * Dz);
			if (Burn(T, Dz < 150.f || Far < 190.f, Far, .8f) && Now == State::Running && S > 30.f) { T.Flare = 1.f; Burst("temple", T.Local(0.f, 9.f, 0.f), T.Size); if (Far < 220.f) Say("fire", .22f); }
		}
	}

	/// The first run explains itself: each new thing is met once, slowly, and time waits for the right move.
	void Game::Teach()
	{
		if (Asked != AskNone || S >= Course::ForkAt) return;
		auto Next = [this](int N, float At) { if (Lesson != N || S < At) return false; ++Lesson; return true; };
		if (Next(0, 29.f)) { if (Lane >= 0) AskMove("MOVE LEFT", "Follow the glowing embers", AskLeft); }
		else if (Next(1, 45.f)) { bPointAtFlame = true; AskMove("YOUR TORCH IS YOUR LIFE", "Embers feed it. Getting hit dims it.", AskAny); }
		else if (Next(2, 54.f)) { if (Lane < 0) AskMove("MOVE RIGHT", "Back to the middle", AskRight); }
		else if (Next(3, 78.f)) { if (Lane < 1) Tell("ONE MORE TO THE RIGHT", "", 1.8f, Swipe::Right); }
		else if (Next(4, 224.f)) Tell("GRAB THE LIGHTNING", "It makes you unstoppable", 1.8f, Swipe::None, 2);
		else if (Lesson == 5 && S > 300.f && !IsDashing()) { Lesson = 6; Tell("YOU ARE READY!", "Now the real journey begins", 2.4f, Swipe::None, 2); }
	}

	void Game::Coach()
	{
		if (Foe().IsOn() || IsDashing() || IsFlying() || Asked != AskNone || Opening > 1.f) return;
		if (Flame < .3f && !(Told.IsOn()) && static_cast<int>(Clock * .2f) % 2 == 0) Tell("YOUR FLAME IS LOW", "Run through the glowing embers", 1.8f, Swipe::None, 1);
		for (const Item& I : Items)
		{
			if (I.On != Here() || I.bPassed || I.bGone || !IsObstacle(I.What) || I.S < S) continue;
			const float In = (I.S - S) / std::max(6.f, Pace + (I.S - S < RollFrom ? I.Roll : 0.f)); if (In > 1.15f) break; if (std::fabs(X.x - I.X) > 1.1f * static_cast<float>(I.Lanes)) continue;
			int& T = Taught[static_cast<int>(I.What)]; const bool bBusy = (I.What == Kind::Low && Doing == Move::Jump) || (I.What == Kind::High && Doing == Move::Slide); if (bBusy || T >= (bLearning ? 4 : 2)) break;
			// the nearest lane with nothing in it
			int Way = 0; if (I.What == Kind::Block) { bool bFree[3] = { true, true, true }; for (const Item& J : Items) if (J.What == Kind::Block && !J.bGone && J.On == I.On && std::fabs(J.S - I.S) < 2.f) bFree[static_cast<int>(std::round(J.X / Lane_)) + 1] = false; if (bFree[Lane + 1]) continue; for (int d = 1; d <= 2 && !Way; ++d) for (int s = -1; s <= 1; s += 2) if (Lane + s * d >= -1 && Lane + s * d <= 1 && bFree[Lane + s * d + 1]) { Way = s; break; } if (!Way) break; }
			if (bLearning && T < 2)
			{
				if (In > (I.What == Kind::Block ? .74f : .54f)) break;
				if (I.What == Kind::Low) AskMove("JUMP!", "Over the fallen column", AskUp); else if (I.What == Kind::High) AskMove("SLIDE!", "Under the beam", AskDown); else { AskMove(Way < 0 ? "GO LEFT!" : "GO RIGHT!", "Get to the clear lane", Way < 0 ? AskLeft : AskRight); ++T; }
				break;
			}
			if (Told.IsOn() && Told.Show != Swipe::None) break;
			if (I.What == Kind::Low) Tell(I.By == Magic::Poseidon ? "WAVE! JUMP!" : "JUMP!", "", 1.1f, Swipe::Up); else if (I.What == Kind::High) Tell(I.By == Magic::Hades ? "SHADES! SLIDE!" : "SLIDE!", "", 1.1f, Swipe::Down); else { Tell(Way < 0 ? "GO LEFT!" : "GO RIGHT!", I.Roll > 0.f ? "Rolling stone!" : I.By == Magic::Zeus ? "Lightning!" : "", 1.1f, Way < 0 ? Swipe::Left : Swipe::Right); ++T; }
			break;
		}
	}

	void Game::Tick(float Real)
	{
		Real = Clamp(Real, 0.f, .1f); if (Now == State::Paused) return;
		if (Ready > 0.f && Now == State::Running)
		{	// three, two, one
			const int Was = static_cast<int>(std::ceil(Ready / (ReadyFor / 3.f))); Ready = std::max(0.f, Ready - Real); const int Is = static_cast<int>(std::ceil(Ready / (ReadyFor / 3.f))); Caption.Age += Real; if (Is != Was || Ready + Real >= ReadyFor) Say(Is ? "light" : "start"); Clock += Real; Pose(0.f, Real); TickGriffin(Real, 0.f); TickCamera(bCamSet ? 0.f : Real, Real); return;
		}
		Clock += Real; Flash = std::max(0.f, Flash - Real * (Flash > .55f ? 3.4f : 1.1f)); StateFor += Real; Told.Age += Real; Caption.Age += Real; Last.Age += Real; AskedFor += Real; Opening = std::max(0.f, Opening - Real); Trauma = std::max(0.f, Trauma - Real * 1.5f);
		if (Asked != AskNone) { Slow = MoveTowards(Slow, 0.f, Real * 3.2f); SlowFor = 0.f; } else if (SlowFor > 0.f) { SlowFor -= Real; Slow = SlowTo; } else Slow = MoveTowards(Slow, 1.f, Real * 6.f);
		if (Opening > 0.f && Asked == AskNone) Slow = Lerp(1.f, .42f, Smooth01((Opening - .5f) / .9f));
		if (Now == State::Won && !bArrived && !IsLast()) Slow = Lerp(.9f, .035f, Smooth01(StateFor / 1.3f));      // time nearly stops around her while the page is up
		const float Dt = Real * Slow;
		switch (Now)
		{
		case State::Running:
			TickRun(Dt); Foe().Tick(*this, Dt); TickItems(Dt); TickStorm(Dt); Tale(); if (bLearning) Teach(); if (Now == State::Running) Coach();
			if (Now == State::Running && Foe().Now == Battle::Phase::Over && S > StopS() - 24.f) { Lane = 0; Finish(); }
			break;
		case State::Won:
		{
			if (!IsLast()) { S += Pace * Dt; X.To(static_cast<float>(Lane) * Lane_, 8.f, Dt); Dash = MoveTowards(Dash, 0.f, Real); TickMoves(Dt); TickItems(Dt); break; }
			const float Left = std::max(0.f, StopS() - S); Pace = std::min(Pace, Left * 2.2f + .4f); S += std::min(Left, Pace * Dt); X.To(0.f, 8.f, Dt); Dash = MoveTowards(Dash, 0.f, Dt * 1.5f); if (Doing != Move::Cheer) TickMoves(Dt); else Did += Dt;
			if (Id == LevelNight) Giant.Tick(*this, Dt); else Stand = 1.8f * Clamp01((10.5f - (Course::BeaconAt - S)) / 4.5f);                            // up the beacon's steps
			if (Left < .25f && !bArrived) { bArrived = true; StateFor = 0.f; Act(Move::Cheer, 99.f); Y = 0.f; Say("whoosh"); }
			if (bArrived && !bAblaze && StateFor > .6f)
			{	// the flame has leapt from her torch into the bowl
				bAblaze = true; Say("clear"); Say("fire"); Say("cheer", .7f); Burst("beacon", Bowl() + Up * .5f, Id == LevelNight ? 2.f : 3.f); Line("vo_home"); Tell(Id == LevelNight ? "THE NEW LIGHTHOUSE" : "THE LIGHT COMES HOME", "", 3.2f, Swipe::None, 2); Kick(.5f); Events.push_back({ EventType::Save, "won", {}, 1.f });
			}
			if (bAblaze && Told_ < 88 && StateFor > ToHer) { Told_ = 88; Say("whoosh"); Say("fire", .8f); } if (bAblaze && Told_ < 89 && StateFor > ToSky) { Told_ = 89; Say("relic", .7f); }
			if (bAblaze && StateFor > ToVillage + .9f && Told_ < 90) { Told_ = 90; Line(Id == LevelNight ? "vo_tower" : "vo_boy"); } if (bAblaze) Dawn = Clamp01(Dawn + Dt / 5.6f); TickItems(Dt); break;
		}
		case State::Fallen: Pace = MoveTowards(Pace, 0.f, 22.f * Dt); S += Pace * Dt; Y = std::max(0.f, Y - 9.f * Dt); Did += Dt; break;
		default: Did += Dt; break;
		}
		Pose(Dt, Real); if (Asked != AskNone) TickGriffin(Real, Slow); else TickGriffin(Dt); TickCamera(Dt, Real);
	}

	void Game::Pose(float Dt, float)
	{
		AnimInput In; In.Now = Doing; In.T = Doing == Move::Crash || Doing == Move::Idle || Doing == Move::Cheer ? Did : Clamp01(Did / Takes); In.Speed = Foe().IsFinishing() ? 11.f : Pace; In.Dash = Dash; In.LaneX = X.x; In.LaneV = X.v; In.LaneTo = static_cast<float>(Lane) * Lane_; In.Height = Y + Lift(); In.Guard = Guard; if (Surf > .35f && Doing == Move::Run) { In.Now = Move::Surf; In.T = Clock; } if (Doing == Move::Fly) In.T = Did;
		if (Now == State::Won && Doing == Move::Run && Pace < 1.2f) In.Now = Move::Idle;
		const bool bHands = Doing == Move::SpinKick || Doing == Move::Smash || Doing == Move::Uppercut || Doing == Move::Flip || Doing == Move::Crash; TorchUp = MoveTowards(TorchUp, bHands ? 0.f : 1.f, Dt * 7.f); In.Torch = TorchUp;
		Body.Tick(In, Dt); Shown.Body = Body.Pose(); Shown.Hold = Body.Hold(); Shown.Frame = Under();
		if (Now == State::Running && Doing == Move::Run && !bCarried && Surf < .35f) for (int s = 0; s < 2; ++s) if (Body.FootLanded(s)) { Say("step", .28f); Burst("step", World(X.x + (s ? .1f : -.1f), .03f, S), Dash > .3f ? 1.f : .5f); }
	}

	/// The baby griffin flies just off her shoulder, where he never hides the road, and is always a little late, which is what makes him feel alive.
	void Game::TickGriffin(float Dt, float Going)
	{
		const Spot F = Under(); const float Side = (S < 20.f || X.x < -1.f || (!bChosen && Lane < 0)) ? 1.f : -1.f;      // at the start the camera swings round her left
		if ((Now == State::Title || Now == State::Running) && !Foe().IsOn() && (Chatter -= Dt) <= 0.f) { Chatter = 8.5f + 4.f * std::sin(Clock * 1.3f); if (Clock > 2.f) Say("chirp", Now == State::Title ? .55f : .35f); }
		Pet.Size = PipSize(PipStage); const float Big = Pet.Size - 1.f;
		Vec3 To = F.Local(X.x + Side * (1.35f + .9f * Big) + .18f * std::sin(Clock * 1.7f), Y * .8f + 1.30f + .55f * Big + .16f * std::sin(Clock * 2.3f), .1f + .8f * Dash);
		if (Now == State::Title) To = F.Local(-.12f - .5f * Big, 1.80f + .35f * Big + .10f * std::sin(Clock * 2.3f), -.93f - .5f * Big); if (Now == State::Won) To = F.Local(-1.5f - .6f * Big, 1.7f + .4f * Big + .12f * std::sin(Clock * 2.3f), .2f); if (Now == State::Won && bArrived) To = F.Local(-.72f - .40f * Big, 1.72f + .30f * Big + .10f * std::sin(Clock * 2.3f), -.95f - .9f * Big);
		if (Foe().IsOn()) { To = F.Local(X.x - 1.9f, Y + 2.5f, .8f); for (const Item& I : Items) if (I.What == Kind::Bolt && !I.bGone && I.S > S) To = World(I.X, I.Y + 1.1f, I.S); }
		const Vec3 Ride = F.Ahead * (Pace * Going); const float K = 34.f, D = 9.5f; PetV = PetV + ((To - Pet.Pos) * K - (PetV - Ride) * D) * Dt; if (Dt > .5f) { Pet.Pos = To; PetV = Ride; } else Pet.Pos = Pet.Pos + PetV * Dt;
		if ((Pet.Pos - To).Length() > 30.f) { Pet.Pos = To; PetV = Ride; }
		const Vec3 V = PetV - Ride; const float Bank = Clamp(-Dot(V, F.Right) * .16f, -.7f, .7f), Nose = Clamp(-PetV.y * .05f - .08f - .25f * Dash, -.6f, .6f), Turned = F.Heading + Clamp(Dot(V, F.Right) * .06f, -.5f, .5f) + (Now == State::Title ? -.45f : 0.f);
		Pet.Turn = Quat::Axis(Up, Turned) * Quat::Axis(Vec3(1.f, 0.f, 0.f), Nose) * Quat::Axis(Vec3(0.f, 0.f, 1.f), Bank);
		Pet.Flap += Dt * (1.f - .32f * Big) * (Now == State::Title ? 8.f : 11.f + 5.f * Dash + Clamp(PetV.y, 0.f, 4.f)); const float A = .62f * std::sin(Pet.Flap) + .12f, B = .55f * std::sin(Pet.Flap - .9f) - .1f;
		const std::array<Vec3, GriffinJoints>& R = GriffinBind(); const Vec3 Z(0.f, 0.f, 1.f); Pet.Bone[0] = Pet.Turn; Pet.At[0] = Pet.Pos;
		for (size_t s = 0; s < 2; ++s) { const float Sg = s ? 1.f : -1.f; const size_t w = 1 + 2 * s; Pet.Bone[w] = Pet.Turn * Quat::Axis(Z, Sg * A); Pet.At[w] = Pet.Pos + Pet.Turn.Rotate((R[w] - R[0]) * Pet.Size); Pet.Bone[w + 1] = Pet.Bone[w] * Quat::Axis(Z, Sg * B); Pet.At[w + 1] = Pet.At[w] + Pet.Bone[w].Rotate((R[w + 1] - R[w]) * Pet.Size); }
	}

	void Game::TickCamera(float Dt, float Real)
	{
		float Back = 6.4f + .9f * Dash, High = 3.5f - .5f * Dash, Fov = 62.f + 11.f * Dash, Look = 10.f, LookHigh = 1.55f, Across = X.x * .72f, Rise = Y * .35f + Lift() * .6f, Turned = 0.f, Q = 5.f; const Battle::Phase P = Foe().Now;
		if (!bChosen && S > Course::ForkAt - 96.f) { const float K = Smooth01((S - (Course::ForkAt - 96.f)) / 34.f); High += 2.6f * K; Back += 1.8f * K; Look += 12.f * K; Fov += 5.f * K; }
		if (Fly > 0.f) { const float K = Smooth01(Fly); Rise = Y * .80f; Back += .9f * K; Fov += 7.f * K; LookHigh += 1.5f * K; High -= .2f * K; }
		if (Surf > 0.f) { Back += .9f * Surf; High += .5f * Surf; }
		if (Opening > 0.f)
		{	// the level's first look: from in front of her face, up over the place she is running into, and down behind her
			const float K = Smooth01(1.f - (Opening - .6f) / (OpeningFor - .6f)); Turned = -2.7f * (1.f - Smooth01(K * 1.15f)); Back = 4.2f + 7.f * std::sin(Pi * K) + 2.2f * K; High = 1.3f + 5.5f * std::sin(Pi * K) + 2.2f * K; LookHigh = 1.3f; Fov = 56.f + 12.f * std::sin(Pi * K) + 6.f * K; Q = 4.5f;
		}
		if (Id == LevelNight && Foe().Now != Battle::Phase::Away && Now != State::Won)
		{	// low behind her, and further up the nearer he is: he is always a giant
			const float Far = Giant.Root.z - S, Near = Smooth01((70.f - Far) / 55.f) * Smooth01((Far + 6.f) / 12.f), Lift_ = Giant.Doing == Talos::Beat::Air ? std::sin(Pi * Giant.Flight()) : 0.f; Back = 9.2f; High = 3.1f - .5f * Near; Fov = 72.f + 9.f * Near; Look = 22.f; LookHigh = 5.2f + 3.2f * Near; Across = X.x * .6f - .5f * Near; Rise = Y * .3f; Q = 4.f; if (Far > -30.f) LookHigh += 5.f * Lift_ * Smooth01((Far + 20.f) / 30.f);
			if (P == Battle::Phase::Intro) { const float T = Giant.T, K = Smooth01((T - .3f) / .7f) * (1.f - Smooth01((T - Talos::Crouch_) / .7f)); Back = 7.6f; High = 2.2f; Look = Lerp(22.f, Clamp(Far, 22.f, 110.f), K); LookHigh = Lerp(5.5f, 12.f, K); Fov = 70.f - 22.f * K; Across = -1.1f * K; Q = 3.6f; }
			if (P == Battle::Phase::Fight) { Back -= .8f * Giant.Menace; Fov += 3.f * Giant.Menace; }
			if (P == Battle::Phase::Stuck || P == Battle::Phase::Prompt) { Back = 8.f; High = 2.9f; LookHigh = 5.2f; Look = 16.f; Fov = 78.f; Across = -1.2f; }
			if (Foe().IsFinishing()) { Q = 7.f; Rise = Y * .88f; Look = 7.f; LookHigh = Y * .9f + 2.2f; Back = 10.5f; High = P == Battle::Phase::Climb ? 3.6f : 2.2f; Across = X.x; Fov = 70.f; Turned = P == Battle::Phase::Leap ? -.05f : P == Battle::Phase::Climb ? .12f : P == Battle::Phase::Land ? -.42f : -.62f; }
		}
		else if (Foe().IsOn())
		{
			Back = 8.2f; High = 4.4f; Fov = 70.f; Look = 19.f; LookHigh = 4.3f; Across = X.x * .6f; Rise = Y * .3f;
			if (P == Battle::Phase::Intro)
			{	// low over the water while it circles, then thrown back to take in all three, then pulled in under their jaws
				const float T = Foe().T; if (T < Hydra::Burst_) { Back = 8.2f; High = 4.9f - 2.6f * Foe().Menace; Fov = 78.f; Look = 24.f; LookHigh = 1.6f + 1.8f * Foe().Menace; } else if (T < Hydra::Roar_) { Back = 9.2f; High = 1.7f; Fov = 84.f; Look = 20.f; LookHigh = 9.6f; Q = 7.f; } else { const float K = Smooth01((T - Hydra::Roar_ - 1.f) / 1.f); Back = 7.2f + K; High = 2.f + 2.4f * K; Fov = 78.f - 8.f * K; LookHigh = 7.2f - 2.9f * K; Q = 6.f; }
			}
			if (P == Battle::Phase::Fight) { Back -= .8f * Foe().Menace; High -= .9f * Foe().Menace; Fov += 5.f * Foe().Menace; }
			if (P == Battle::Phase::Stuck || P == Battle::Phase::Prompt) { Back = 7.4f; High = 3.3f; LookHigh = 2.8f; Look = 15.f; Fov = 74.f; }
			if (Foe().IsFinishing()) { Q = 8.f; Rise = Y * .88f; Look = 7.f; LookHigh = Y * .9f + 1.4f; Back = 7.8f; High = 2.5f; Across = X.x; Fov = 66.f; Turned = P == Battle::Phase::Leap ? .25f : P == Battle::Phase::Climb ? .55f : P == Battle::Phase::Land ? .15f : .78f; }
		}
		if (Now == State::Title) { Turned = -2.55f + .10f * std::sin(Clock * .35f); Back = 4.7f; High = 1.25f; LookHigh = 1.72f; Fov = 50.f; Across = 0.f; Q = 3.f; }
		if (Now == State::Running && StateFor < 1.6f && S < 60.f) Q = 3.2f;
		if (Now == State::Won && !IsLast()) { Turned = 2.45f; Back = 5.2f; High = 1.7f; LookHigh = .2f; Fov = 58.f; Q = 2.6f; Across = X.x; }
		else if (Now == State::Won)
		{	// low behind her so that the bowl towers over both, then up and back while the colour floods out, then down to her for the results
			const float K = bArrived ? Smooth01((StateFor - .8f) / 3.f) : 0.f, Page = bArrived && StateFor > ToHer ? 1.f : 0.f; Rise = 0.f; Across = 0.f; Q = bArrived ? 2.6f : 2.2f;
			Back = 11.5f + 3.f * K; High = 2.3f + 1.6f * K + 2.4f * Page; Look = GoalS() - StopS(); LookHigh = 5.8f - 4.4f * Page; Fov = 64.f;
			if (Id == LevelNight) { const float U = bArrived ? Smooth01((StateFor - 1.2f) / 2.2f) : 0.f; Back = 10.f + 1.5f * U; High = 2.6f - .9f * U + 2.4f * Page; LookHigh = Lerp(4.6f, 9.5f, U) * (1.f - Page) + 1.4f * Page; Fov = 70.f + 4.f * U; }
		}
		if (Now == State::Fallen) { Turned = .5f; Back = 4.6f; High = 2.2f; LookHigh = .5f; Look = 1.f; Fov = 54.f; Q = 2.5f; }
		Glide* G[8] = { &CamX, &CamY, &CamBack, &CamUp, &CamFov, &CamTurn, &LookY, &LookAhead }; const float V[8] = { Across, Rise, Back, High, Fov, Turned, LookHigh, Look };
		for (int i = 0; i < 8; ++i) { if (!bCamSet) G[i]->Reset(V[i]); else G[i]->To(V[i], i == 0 ? std::max(Q, Foe().IsFinishing() ? 15.f : 7.5f) : Q, Dt + (Real - Dt) * .5f); } bCamSet = true;
		if (Now == State::Won && IsEnding() && StateFor >= ToHer)
		{	// two cuts, and from here on the glides above start afresh
			const Spot H = Under(); const bool bHer = StateFor < ToSky; const float U = bHer ? (StateFor - ToHer) / (ToSky - ToHer) : Clamp01((StateFor - ToSky) / (ToVillage + 1.f - ToSky)); bCamSet = false;
			if (bHer) { View.Pos = H.Local(-1.35f + .35f * U, 1.30f + .35f * U, 2.60f - .28f * U); View.LookAt = H.Local(-.16f, 1.62f, -.5f); View.FovY = 54.f; }
			else if (Id == LevelNight) { View.Pos = H.Local(46.f - 12.f * U, 17.f + 7.f * U, 92.f + 8.f * U); View.LookAt = H.Local(-7.f, 11.f, -4.f); View.FovY = 58.f; }
			else { View.Pos = H.Local(20.f - 7.f * U, 19.f + 9.f * U, 27.f + 9.f * U); View.LookAt = H.Local(-3.f, 6.f - 2.f * U, -60.f); View.FovY = 62.f; }
			View.Roll = 0.f; return;
		}
		// Behind her on the road when running; swung round her when a page or a finishing move asks for it.
		const Spot H = Under(); const float A = CamTurn.x, W = Smooth01(std::fabs(A) / .6f); const Vec3 Run = Course::Where(S - CamBack.x, Branch).Local(CamX.x, CamUp.x + CamY.x), Dir = (H.Ahead * -std::cos(A) + H.Right * std::sin(A)) * CamBack.x, Orbit = H.Local(CamX.x, CamUp.x + CamY.x) + Dir;
		const Vec3 LookRun = Course::Where(S + LookAhead.x, Branch).Local(CamX.x * .55f, LookY.x), LookOrbit = H.Local(CamX.x, LookY.x) + H.Ahead * (Foe().IsFinishing() ? 2.2f : 0.f);
		View.Pos = Lerp(Run, Orbit, W); View.LookAt = Lerp(LookRun, LookOrbit, W); View.FovY = CamFov.x;
		const float K = Trauma * Trauma, N = Clock * 31.f; View.Pos = View.Pos + H.Right * (.22f * K * std::sin(N)) + Up * (.18f * K * std::sin(N * 1.31f + 1.f)); View.Roll = .035f * K * std::sin(N * .87f) - Clamp(X.v * .0032f, -.035f, .035f);
	}

	Mood Game::Light() const
	{
		struct Look { Vec3 Sun; Colour SunC, Amb, Haze, Sky, Sea, Shallow; float P, A, H, Storm; };
		static const Look Gold = { { -.66f, .42f, .62f }, { 1.f, .83f, .62f }, { .68f, .72f, .90f }, { .97f, .77f, .64f }, { 1.f, 1.f, 1.f }, { .01f, .26f, .44f }, { .08f, .70f, .72f }, 1.30f, .84f, .62f, 0.f };
		static const Look Sea = { { -.62f, .52f, .58f }, { 1.f, .87f, .68f }, { .60f, .78f, .96f }, { .78f, .85f, .90f }, { .97f, 1.f, 1.04f }, { .00f, .28f, .47f }, { .07f, .80f, .78f }, 1.34f, .90f, .36f, .0f };
		static const Look Deep = { { -.42f, .80f, .43f }, { .70f, .76f, 1.f }, { .50f, .64f, .92f }, { .20f, .27f, .46f }, { .62f, .56f, .86f }, { .06f, .18f, .32f }, { .20f, .56f, .70f }, .80f, .80f, 1.9f, .7f };
		static const Look Night = { { .58f, .50f, .64f }, { .68f, .84f, 1.f }, { .40f, .56f, .88f }, { .24f, .36f, .50f }, { .84f, .92f, 1.f }, { .02f, .20f, .31f }, { .10f, .56f, .62f }, .86f, .86f, 1.05f, 1.f };
		static const Look Morning = { { -.40f, .20f, -.97f }, { 1.f, .84f, .58f }, { .80f, .84f, 1.f }, { 1.f, .80f, .64f }, { 1.05f, 1.02f, 1.f }, { .05f, .40f, .52f }, { .30f, .90f, .84f }, 1.02f, 1.0f, .7f, 0.f };
		static const Look Starry = { { -.22f, .35f, .91f }, { .62f, .76f, 1.f }, { .40f, .48f, .84f }, { .14f, .19f, .38f }, { .50f, .66f, 1.f }, { .01f, .09f, .20f }, { .05f, .30f, .44f }, 1.20f, .90f, .80f, 1.f };      // one night, with every star there is
		static const Look HighAir = { { -.56f, .58f, .60f }, { 1.f, .93f, .80f }, { .62f, .78f, 1.f }, { .80f, .86f, .96f }, { .94f, 1.f, 1.08f }, { .00f, .24f, .46f }, { .06f, .66f, .78f }, 1.36f, .92f, .44f, 0.f };      // the bridge: nothing up there but light
		static const Look Thunder = { { -.72f, .30f, .62f }, { 1.f, .70f, .52f }, { .50f, .52f, .86f }, { .44f, .38f, .56f }, { .74f, .68f, .96f }, { .02f, .18f, .32f }, { .08f, .48f, .58f }, 1.02f, .84f, .95f, .82f };
		static const Look City = { { -.48f, .70f, .52f }, { 1.f, .95f, .80f }, { .58f, .86f, 1.f }, { .70f, .90f, .94f }, { .94f, 1.04f, 1.06f }, { .00f, .34f, .50f }, { .14f, .94f, .86f }, 1.40f, .94f, .30f, 0.f };
		static const Look Tide = { { -.80f, .17f, .58f }, { 1.f, .58f, .30f }, { .66f, .56f, .88f }, { .98f, .56f, .42f }, { 1.08f, .84f, .84f }, { .04f, .20f, .40f }, { .40f, .60f, .66f }, 1.34f, .84f, .80f, .30f };      // sunset, with weather coming in
		static const Look Hall = { { -.30f, .86f, .42f }, { .62f, 1.f, .86f }, { .42f, .78f, .78f }, { .10f, .30f, .34f }, { .54f, .74f, .80f }, { .04f, .22f, .28f }, { .16f, .62f, .60f }, .90f, .84f, 1.2f, .7f };
		static const Look Crystal = { { -.46f, .74f, .48f }, { .92f, .72f, 1.f }, { .62f, .50f, .96f }, { .32f, .18f, .50f }, { .78f, .56f, .98f }, { .10f, .12f, .32f }, { .36f, .40f, .78f }, .88f, .86f, 1.7f, .7f };
		auto Mix = [](const Look& A, const Look& B, float K) { Look M; M.Sun = Lerp(A.Sun, B.Sun, K); M.SunC = Lerp(A.SunC, B.SunC, K); M.Amb = Lerp(A.Amb, B.Amb, K); M.Haze = Lerp(A.Haze, B.Haze, K); M.Sky = Lerp(A.Sky, B.Sky, K); M.Sea = Lerp(A.Sea, B.Sea, K); M.Shallow = Lerp(A.Shallow, B.Shallow, K); M.P = Lerp(A.P, B.P, K); M.A = Lerp(A.A, B.A, K); M.H = Lerp(A.H, B.H, K); M.Storm = Lerp(A.Storm, B.Storm, K); return M; };
		const bool bDown = bChosen && Branch == Road::Underworld; const float F_ = Course::ForkAt; auto Into = [this](float At, float Over) { return Smooth01((S - At) / Over); };
		Look L = Mix(Mix(Gold, HighAir, Into(590.f, 160.f)), Thunder, Into(1080.f, 190.f)); L = Mix(L, bDown ? Deep : Sea, Into(F_ + 6.f, 90.f)); L = Mix(L, bDown ? Hall : City, Into(F_ + 590.f, 150.f)); L = Mix(L, bDown ? Crystal : Tide, Into(F_ + 1100.f, 180.f)); L = Mix(L, Night, Smooth01((S - Course::MergeAt + 50.f) / 90.f)); if (Id == LevelNight) L = Mix(Starry, Morning, .06f * static_cast<float>(3 - Giant.NailsLeft())); L = Mix(L, Morning, Smooth01(Dawn)); if (Now == State::Title) L.SunC = { 1.f, .95f, .88f };
		Mood M; M.SunTo = Unit(L.Sun); M.Sun = L.SunC; M.Ambient = L.Amb; M.Haze = L.Haze; M.SkyTint = L.Sky; M.Sea = L.Sea; M.SeaShallow = L.Shallow; M.SunPower = L.P; M.AmbientPower = L.A; M.HazeThick = L.H; M.Storm = L.Storm; M.bStars = Id == LevelNight && Now != State::Title; M.Rain = M.bStars ? 0.f : L.Storm; if (Flash > 0.f) { const float K = Flash * Flash; M.AmbientPower *= 1.f + 1.5f * K; M.Ambient = Lerp(M.Ambient, Colour(.72f, .84f, 1.f), .7f * K); M.SkyTint = Lerp(M.SkyTint, Colour(.30f, .30f, .62f), .80f * K); M.Haze = Lerp(M.Haze, Colour(.46f, .50f, .80f), .55f * K); }      // the land goes white and the sky behind it dark: that is what makes a bolt look bright
		M.Wake = (44.f + 44.f * Flame + 30.f * Dash) * (Foe().Now == Battle::Phase::Intro ? 1.f - .5f * Foe().Menace : 1.f) * (Now == State::Fallen ? std::max(.15f, 1.f - StateFor) : 1.f) + 1600.f * Dawn * Dawn; return M;
	}
}
