// Tests for the engine-free core. Run with Tools/check.sh.
#include "../Source/InkRun/Sim/InkAnim.h"
#include "../Source/InkRun/Sim/InkAutoPilot.h"
#include "../Source/InkRun/Sim/InkFx.h"
#include "../Source/InkRun/Sim/InkGame.h"
#include "../Source/InkRun/Sim/InkHud.h"
#include "../Source/InkRun/Sim/InkStreet.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <set>

namespace InkRun {
#include "../Source/InkRun/Sim/InkRigs.inl"
}
using namespace InkRun;

static int Passed = 0, Failed = 0;
static const char* Name = "";
#define CHECK(X) do { if (X) Passed++; else { Failed++; std::printf("  FAIL %s: %s (line %d)\n", Name, #X, __LINE__); } } while (0)
#define TEST(N) Name = #N;

static void Boot(Game& G, uint64_t Seed = 5) { G.Boot(Seed); }
static void Run(Game& G, float Seconds, float Dt = 1.f / 60.f) { for (float t = 0.f; t < Seconds; t += Dt) G.Tick(Dt); }
static bool Near(float A, float B, float E = 0.01f) { return std::fabs(A - B) <= E; }

/// One pattern repeated forever, so a test can meet a known obstacle.
struct OnePattern { std::vector<Pattern> P; explicit OnePattern(ItemKind K, int Lane = 1, float H = 0.f) { P.resize(1); P[0].Length = 60.f; P[0].Add(K, Lane, 0.f, H); } };

static float DistanceTo(const Game& G, ItemKind K) { float Z = 1e9f; for (const Item& I : G.Items()) if (I.Kind == K && I.bVisible && I.Pos.z > -0.3f) Z = std::min(Z, I.Pos.z); return Z; }
/// Runs until the obstacle is this close, then acts.
static void Meet(Game& G, ItemKind K, float At, Swipe S) { for (int i = 0; i < 4000 && DistanceTo(G, K) > At && G.State() == GameState::Running; ++i) G.Tick(1.f / 120.f); if (S != Swipe::None) G.OnSwipe(S); }

static int Unit()
{
	const Tuning T;
	TEST(Tuning)
	CHECK(Near(T.SpeedAt(0, false, false), 13.f)); CHECK(T.SpeedAt(5000, false, false) > T.SpeedAt(500, false, false)); CHECK(T.SpeedAt(1e6f, false, false) <= 26.001f);
	CHECK(Near(T.SpeedAt(0, false, true), 13.f * 1.7f)); CHECK(T.SpeedAt(1000, true, false) < T.SpeedAt(1000, false, false));
	CHECK(Near(T.PatternGapAt(0, false), 12.f)); CHECK(T.PatternGapAt(1e6f, false) >= 5.999f); CHECK(T.PatternGapAt(0, true) > T.PatternGapAt(0, false));
	CHECK(Thousands(0) == "0"); CHECK(Thousands(999) == "999"); CHECK(Thousands(6484) == "6,484"); CHECK(Thousands(1234567) == "1,234,567"); CHECK(Thousands(-1000) == "-1,000");

	TEST(Patterns)
	CHECK(DefaultPatterns().size() == 17);
	for (const Pattern& P : DefaultPatterns())
	{
		CHECK(!P.Entries.empty()); CHECK(P.Weight > 0.f);
		// at every depth at least one lane is not a train
		for (float Z = -5.f; Z < P.Length + 6.f; Z += 0.5f)
		{
			bool Blocked[3] = {};
			for (const PatternEntry& E : P.Entries) if (E.Kind == ItemKind::Wall && Z >= E.ZOffset && Z <= E.ZOffset + 6.f) Blocked[E.Lane] = true;
			CHECK(!(Blocked[0] && Blocked[1] && Blocked[2]));
		}
		for (const PatternEntry& E : P.Entries) { CHECK(E.Lane >= 0 && E.Lane <= 2); CHECK(E.Height >= -0.001f); }
	}

	TEST(SaveRoundTrip)
	{
		SaveData A; A.BestDistance = 6484; A.Bank = 4120; A.bSoundOn = false; A.Owned.push_back("ronin"); A.Outfit = "ronin"; A.RecentRunSeconds = { 8.5f, 12.f }; A.Sessions = 26;
		A.bStarterBought = true; A.RewardedWatched = 4; A.LastInterstitialUnix = 1792879200; A.InterstitialTimes = { 1792879200, 1792879900 }; Missions::EnsureDay(A, "2026-10-25"); A.Missions[1].Progress = 1;
		const SaveData B = SaveData::FromText(A.ToText());
		CHECK(B.ToText() == A.ToText()); CHECK(B.BestDistance == 6484); CHECK(B.Outfit == "ronin"); CHECK(B.Missions.size() == 3); CHECK(B.Missions[1].Progress == 1);
		const SaveData Junk = SaveData::FromText("best=abc\nnonsense\noutfit=crown\nbank=999999999999999\nmission=x\n\n=\n");
		CHECK(Junk.BestDistance == 0); CHECK(Junk.Outfit == "default"); CHECK(Junk.Owns("default")); CHECK(Junk.Bank == 2000000000); CHECK(Junk.Missions.empty());
		CHECK(SaveData::FromText("").Owns("default"));
	}

	TEST(Assist)
	{
		SaveData S; CHECK(!S.ShouldAssist(T)); S.RecordRun(8, T); S.RecordRun(12, T); CHECK(!S.ShouldAssist(T)); S.RecordRun(5, T); CHECK(S.ShouldAssist(T)); S.RecordRun(45, T); CHECK(!S.ShouldAssist(T));
	}

	TEST(Missions)
	{
		SaveData S; CHECK(Missions::EnsureDay(S, "2026-10-25")); CHECK(!Missions::EnsureDay(S, "2026-10-25"));
		std::set<std::string> Ids; for (const auto& V : Missions::View(S)) { Ids.insert(V.Id); CHECK(V.Target > 0); CHECK(!V.Text.empty()); } CHECK(Ids.size() == 3);
		SaveData S2; Missions::EnsureDay(S2, "2026-10-25"); CHECK(S2.ToText() == S.ToText());
		RunStats Big; Big.Jumps = Big.Coins = Big.Slides = Big.Smashes = Big.Revives = Big.CloseCalls = 9999; Big.Distance = 99999; Big.bReachedHarbor = true;
		const MissionResult R = Missions::ApplyRun(S, Big); CHECK(R.Cleared.size() == 3); CHECK(R.CoinsEarned > 0); CHECK(Missions::ApplyRun(S, Big).CoinsEarned == 0);
		std::set<std::string> Days; for (int d = 1; d < 29; ++d) { SaveData D; Missions::EnsureDay(D, "2026-02-" + std::to_string(d)); Days.insert(D.Missions[0].Id + D.Missions[1].Id + D.Missions[2].Id); } CHECK(Days.size() > 10);
	}

	TEST(AdPacing)
	{
		SaveData S; const long long Now = 1000000; S.Sessions = 3; CHECK(!AdPacing::CanShowInterstitial(S, T, Now)); S.Sessions = 4; CHECK(AdPacing::CanShowInterstitial(S, T, Now));
		AdPacing::RecordInterstitial(S, Now); CHECK(!AdPacing::CanShowInterstitial(S, T, Now + 10)); CHECK(AdPacing::CanShowInterstitial(S, T, Now + 200));
		for (int i = 0; i < 3; ++i) AdPacing::RecordInterstitial(S, Now + 200 * (i + 1)); CHECK(!AdPacing::CanShowInterstitial(S, T, Now + 1000)); CHECK(AdPacing::CanShowInterstitial(S, T, Now + 5000));
		S.bAdFree = true; CHECK(!AdPacing::CanShowInterstitial(S, T, Now + 9000));
	}

	TEST(Wardrobe)
	{
		SaveData S; S.Bank = 299; CHECK(!Offers::BuyOrWear(S, "delivery")); CHECK(S.Bank == 299); S.Bank = 300; CHECK(Offers::BuyOrWear(S, "delivery")); CHECK(S.Bank == 0); CHECK(S.Outfit == "delivery");
		CHECK(Offers::BuyOrWear(S, "default")); CHECK(Offers::BuyOrWear(S, "delivery")); CHECK(S.Bank == 0); CHECK(!Offers::BuyOrWear(S, "crown"));
		SaveData N; N.Sessions = 1; CHECK(Offers::ShowStarterBundle(N)); Offers::GrantStarterBundle(N); Offers::GrantStarterBundle(N); CHECK(N.Bank == 1500); CHECK(N.Owns("delivery")); CHECK(!Offers::ShowStarterBundle(N));
	}

	TEST(TitleStandsStill)
	{ Game G; Boot(G); Run(G, 2.f); CHECK(G.State() == GameState::Idle); CHECK(G.Run().Distance == 0.f); CHECK(G.Hero().bVisible); CHECK(!G.Crew().bVisible); CHECK(!G.Items().empty()); const BodyPose& B = G.Hero().Body; CHECK(B.At[HandL].x > B.At[HandR].x); CHECK(B.At[Head].y > 1.4f); CHECK(G.Camera().Pos.y < 1.6f); }

	TEST(Barrier)
	{
		OnePattern O(ItemKind::Barrier);
		{ Game G; G.Patterns = &O.P; Boot(G); G.StartRun(); Meet(G, ItemKind::Barrier, 1.f, Swipe::None); Run(G, 0.3f); CHECK(G.State() == GameState::Crashed); CHECK(G.LastCrashKind() == ItemKind::Barrier); }
		{ Game G; G.Patterns = &O.P; Boot(G); G.StartRun(); Meet(G, ItemKind::Barrier, 4.f, Swipe::Up); Run(G, 0.8f); CHECK(G.State() == GameState::Running); CHECK(G.Run().CloseCalls == 1); CHECK(G.Run().Jumps == 1); }
		{ Game G; G.Patterns = &O.P; Boot(G); G.StartRun(); Meet(G, ItemKind::Barrier, 9.f, Swipe::Left); Run(G, 1.2f); CHECK(G.State() == GameState::Running); CHECK(G.Run().CloseCalls == 0); }
		{ Game G; G.Patterns = &O.P; Boot(G); G.StartRun(); Meet(G, ItemKind::Barrier, 3.f, Swipe::Down); Run(G, 0.5f); CHECK(G.State() == GameState::Crashed); }
	}
	TEST(Sign)
	{
		OnePattern O(ItemKind::Sign);
		{ Game G; G.Patterns = &O.P; Boot(G); G.StartRun(); Meet(G, ItemKind::Sign, 1.f, Swipe::None); Run(G, 0.3f); CHECK(G.State() == GameState::Crashed); }
		{ Game G; G.Patterns = &O.P; Boot(G); G.StartRun(); Meet(G, ItemKind::Sign, 4.f, Swipe::Down); Run(G, 0.8f); CHECK(G.State() == GameState::Running); CHECK(G.Run().Slides == 1); CHECK(G.Run().CloseCalls == 1); }
		{ Game G; G.Patterns = &O.P; Boot(G); G.StartRun(); Meet(G, ItemKind::Sign, 4.f, Swipe::Up); Run(G, 0.8f); CHECK(G.State() != GameState::Running); }
	}
	TEST(Gap)
	{
		OnePattern O(ItemKind::Gap);
		{ Game G; G.Patterns = &O.P; Boot(G); G.StartRun(); Meet(G, ItemKind::Gap, 1.f, Swipe::None); Run(G, 0.4f); CHECK(G.State() == GameState::Crashed); CHECK(G.LastCrashKind() == ItemKind::Gap); }
		{ Game G; G.Patterns = &O.P; Boot(G); G.StartRun(); Meet(G, ItemKind::Gap, 3.f, Swipe::Up); Run(G, 0.8f); CHECK(G.State() == GameState::Running); }
	}
	TEST(Wall)
	{
		OnePattern O(ItemKind::Wall);
		for (Swipe S : { Swipe::None, Swipe::Up, Swipe::Down }) { Game G; G.Patterns = &O.P; Boot(G); G.StartRun(); Meet(G, ItemKind::Wall, 3.f, S); Run(G, 0.8f); CHECK(G.State() != GameState::Running); }
		Game G; G.Patterns = &O.P; Boot(G); G.StartRun(); Meet(G, ItemKind::Wall, 8.f, Swipe::Right); Run(G, 1.2f); CHECK(G.State() == GameState::Running); CHECK(Near(G.HeroPos().x, 2.f, 0.05f));
	}
	TEST(SlowFramesStillCollide)
	for (float Fps : { 10.f, 15.f, 30.f, 60.f, 240.f })
	{ OnePattern O(ItemKind::Barrier); Game G; G.Patterns = &O.P; Boot(G); G.StartRun(); for (int i = 0; i < 6000 && G.State() == GameState::Running && G.Run().Distance < 120.f; ++i) G.Tick(1.f / Fps); CHECK(G.State() == GameState::Crashed); CHECK(Near(G.Run().Distance, 94.4f, 0.6f)); }

	TEST(PickupsAndDash)
	{
		OnePattern C(ItemKind::Coin); { Game G; G.Patterns = &C.P; Boot(G); G.StartRun(); Run(G, 9.f); CHECK(G.Run().Coins >= 1); }
		// off-lane coins only come with a magnet
		std::vector<Pattern> P(1); P[0].Length = 60.f; P[0].Add(ItemKind::Magnet, 1, 0.f, 0.6f).Add(ItemKind::Coin, 2, 12.f).Add(ItemKind::Coin, 0, 14.f);
		{ Game G; G.Patterns = &P; Boot(G); G.StartRun(); Run(G, 9.5f); CHECK(G.Run().Coins == 2); }
		std::vector<Pattern> D(1); D[0].Length = 60.f; D[0].Add(ItemKind::Dash, 1, 0.f, 0.6f).Add(ItemKind::Wall, 1, 20.f).Add(ItemKind::Barrier, 1, 40.f);
		{ Game G; G.Patterns = &D; Boot(G); G.StartRun(); Meet(G, ItemKind::Dash, 0.f, Swipe::None); CHECK(G.IsDashing()); const float Before = G.Run().Distance; Run(G, 2.6f); CHECK(G.State() == GameState::Running); CHECK(G.Run().Smashes == 2); CHECK(G.Run().Distance - Before > 50.f); }
	}

	TEST(ReviveOnce)
	{
		OnePattern O(ItemKind::Barrier); Game G; G.Patterns = &O.P; Boot(G); G.StartRun(); Meet(G, ItemKind::Barrier, 0.5f, Swipe::None); Run(G, 0.2f); CHECK(G.State() == GameState::Crashed); CHECK(G.TimeScale() < 1.f);
		Run(G, 1.f); CHECK(G.State() == GameState::Revive); G.RequestRevive(); G.RequestRevive(); CHECK(G.IsAdPlaying()); G.GiveUp(); CHECK(G.State() == GameState::Revive);
		Run(G, 3.2f); CHECK(G.State() == GameState::Running); CHECK(G.Run().Revives == 1); CHECK(G.InvulnerableLeft() > 1.f); CHECK(G.Save.RewardedWatched == 1);
		Meet(G, ItemKind::Barrier, 0.5f, Swipe::None); Run(G, 1.4f); CHECK(G.State() == GameState::Results); CHECK(G.Save.BestDistance > 100); CHECK(G.Result().bRecord);
	}
	TEST(CountdownGivesUp)
	{ OnePattern O(ItemKind::Barrier); Game G; G.Patterns = &O.P; Boot(G); G.StartRun(); Run(G, 9.f); CHECK(G.State() == GameState::Revive); Run(G, 5.2f); CHECK(G.State() == GameState::Results); }

	TEST(DoubleCoinsOnce)
	{
		std::vector<Pattern> P(1); P[0].Length = 60.f; P[0].Add(ItemKind::Coin, 1, -4.f).Add(ItemKind::Coin, 1, -2.f).Add(ItemKind::Barrier, 1, 4.f);
		Game G; G.Patterns = &P; Boot(G); G.T.RevivesPerRun = 0; G.StartRun(); for (int i = 0; i < 1200 && G.State() != GameState::Results; ++i) G.Tick(1.f / 60.f); CHECK(G.State() == GameState::Results); CHECK(G.Run().Coins == 2);
		const int Bank = G.Save.Bank; CHECK(G.CanDoubleCoins()); G.RequestDoubleCoins(); G.RequestDoubleCoins(); G.StartRun(); CHECK(G.State() == GameState::Results); Run(G, 3.2f); CHECK(G.Save.Bank == Bank + 2); CHECK(!G.CanDoubleCoins()); G.RequestDoubleCoins(); Run(G, 3.2f); CHECK(G.Save.Bank == Bank + 2);
		G.BackToStart(); CHECK(G.State() == GameState::Idle);
	}

	TEST(PauseFreezes)
	{ Game G; Boot(G); G.StartRun(); Run(G, 1.f); const float D = G.Run().Distance; G.Pause(); Run(G, 2.f); CHECK(G.Run().Distance == D); G.OnSwipe(Swipe::Left); CHECK(G.Lane() == 1); G.Resume(); Run(G, 0.5f); CHECK(G.Run().Distance > D); }

	TEST(Chapters)
	{
		std::vector<Pattern> P(1); P[0].Length = 500.f; P[0].Add(ItemKind::Coin, 0, 0.f);
		Game G; G.Patterns = &P; Boot(G); G.StartRun(); int Chapters = 0; std::set<int> Seen;
		for (int i = 0; i < 60 * 200; ++i) { G.Tick(1.f / 60.f); for (const Event& E : G.TakeEvents()) if (E.Type == EventType::Chapter) Chapters++; Seen.insert(G.AreaIndex()); }
		CHECK(Seen.size() == 3); CHECK(Chapters >= 4); CHECK(G.Run().bReachedHarbor);
	}

	TEST(DeterministicReplay)
	{
		auto Play = [](uint64_t Seed) { Game G; AutoPilot A(3); A.bDriveMenus = false; G.Boot(Seed); G.StartRun(); for (int i = 0; i < 60 * 60; ++i) { A.Tick(G, 1.f / 60.f); G.Tick(1.f / 60.f); } return std::to_string(G.Run().Distance) + "/" + std::to_string(G.Run().Coins) + "/" + std::to_string(G.Run().Jumps); };
		CHECK(Play(11) == Play(11)); CHECK(Play(11) != Play(12));
	}

	TEST(TramsDriveInAndArriveOnTime)
	{
		Item I; I.Kind = ItemKind::Wall; float Last = 1e9f;
		for (float Z = 90.f; Z > -6.f; Z -= .1f) { I.Pos.z = Z; const float Shown = Z + I.DriveOffset(); CHECK(Shown < Last - .099f); CHECK(Shown - Z <= 10.51f); if (Z <= 0.f) CHECK(Near(Shown, Z)); Last = Shown; }
		I.Kind = ItemKind::Barrier; I.Pos.z = 30.f; CHECK(I.DriveOffset() == 0.f);
	}

	TEST(FiguresAndCameraStayConnected)
	for (uint64_t Seed : { 3u, 4u, 9u })
	{
		// nothing may jump: hours of play cut no pose, no camera and no lane change, apart from a new run or a revive
		Game G; AutoPilot A(Seed); A.MistakeChance = .02f; Boot(G, Seed); BodyPose Old = G.Hero().Body; Vec3 Cam = G.Camera().Pos; GameState Was = G.State(); float Fast = 0.f, CamFast = 0.f; int Seen = 0, Smashed = 0; bool bFinite = true;
		for (int i = 0; i < 60 * 240; ++i)
		{
			A.Tick(G, 1.f / 60.f); G.Tick(1.f / 60.f); G.TakeEvents(); const BodyPose& P = G.Hero().Body; const bool bCut = G.State() != Was && (Was == GameState::Revive || Was == GameState::Results || Was == GameState::Idle);
			if (!bCut) { for (size_t j = 0; j < JointCount; ++j) Fast = std::max(Fast, (P.At[j] - Old.At[j]).Length()); CamFast = std::max(CamFast, (G.Camera().Pos - Cam).Length()); }
			for (const Vec3& V : P.At) bFinite = bFinite && std::isfinite(V.x + V.y + V.z); Old = P; Cam = G.Camera().Pos; Was = G.State(); Seen += G.Crew().bVisible;
			for (const Item& I : G.Items()) if (I.bSmashed) { Smashed++; bFinite = bFinite && std::isfinite(I.Pos.x + I.Pos.y + I.Pos.z); }
			Vec3 X, Y, Z; G.Camera().Axes(X, Y, Z); bFinite = bFinite && Near(X.Length(), 1.f) && Near(Y.Length(), 1.f) && Y.y > .5f;
		}
		CHECK(bFinite); CHECK(Fast < .80f); CHECK(CamFast < .45f); CHECK(Seen > 100); CHECK(Smashed > 0); if (Fast >= .80f || CamFast >= .45f) std::printf("  fastest joint %.2f m, camera %.2f m in one frame\n", Fast, CamFast);
	}

	TEST(StreetHasNoHolesOrOverlaps)
	{
		Street S; S.Reset(4); size_t Most = 0; bool bGood = true;
		for (float D = 0.f; D < 9000.f; D += 3.7f)
		{
			S.Update(D); Most = std::max(Most, S.Pieces().size());
			for (int Side : { -1, 0, 1 })
			{
				float End = 1e9f; int Last = -1; bool bFirst = true;
				for (const StreetPiece& P : S.Pieces())
				{
					if (P.Side != Side) continue;
					const float W = Side ? Buildings[static_cast<size_t>(P.Which)].Width : Street::TileLength, Lo = P.Along - (Side ? W * .5f : 0.f);
					if (bFirst) bGood = bGood && Lo < D - 14.f; else bGood = bGood && Lo > End - .01f && Lo < End + .51f && (!Side || P.Which != Last);
					bFirst = false; End = Lo + W; Last = P.Which;
				}
				bGood = bGood && End > D + 230.f;
			}
		}
		CHECK(bGood); CHECK(Most < 110);
	}

	TEST(Effects)
	{
		Game G; AutoPilot A(6); Boot(G, 6); Effects F; FxLayer L; bool bFinite = true, bWhole = true; size_t Glow = 0, Dust = 0, DashGlow = 0;
		for (int i = 0; i < 60 * 180; ++i)
		{
			A.Tick(G, 1.f / 60.f); G.Tick(1.f / 60.f); F.Tick(G, G.TakeEvents(), 1.f / 60.f); F.Build(G, L);
			for (const auto* V : { &L.Glow, &L.Dust }) { bWhole = bWhole && V->size() % 3 == 0; for (const FxVertex& X : *V) bFinite = bFinite && std::isfinite(X.P.x + X.P.y + X.P.z) && X.C.a >= 0.f && X.C.a <= 1.f; }
			Glow = std::max(Glow, L.Glow.size()); Dust = std::max(Dust, L.Dust.size()); if (G.DashBlend() > .9f) DashGlow = std::max(DashGlow, L.Glow.size());
		}
		CHECK(bFinite); CHECK(bWhole); CHECK(Dust > 60); CHECK(DashGlow > 1000); CHECK(Glow < 9000); CHECK(Dust < 3000);
	}

	std::printf("%d checks passed, %d failed\n", Passed, Failed);
	return Failed ? 1 : 0;
}

// hours of autopilot play over a range of seeds: no stalls, no runaway memory
static int Soak(uint64_t From, uint64_t To)
{
	TEST(Soak)
	{
		float Longest = 0.f, Total = 0.f; int Runs = 0, Crashes = 0; size_t MaxItems = 0;
		for (uint64_t Seed = From; Seed <= To; ++Seed)
		{
			Game G; AutoPilot A(Seed); A.MistakeChance = Seed % 3 == 0 ? 0.03f : 0.f; G.Boot(Seed); float LastD = -1.f; int Stuck = 0; const float Dt = Seed % 2 ? 1.f / 60.f : 1.f / 30.f;
			for (int i = 0; i < static_cast<int>(1800.f / Dt); ++i)
			{
				A.Tick(G, Dt); G.Tick(Dt); G.TakeEvents(); MaxItems = std::max(MaxItems, G.Items().size()); Longest = std::max(Longest, G.Run().Distance);
				if (G.State() == GameState::Running) { Stuck = G.Run().Distance <= LastD ? Stuck + 1 : 0; if (Stuck > 3) { CHECK(!"distance stalled"); break; } } LastD = G.State() == GameState::Running ? G.Run().Distance : -1.f;
			}
			Runs += A.Runs; Crashes += A.Crashes; Total += 1800.f;
		}
		std::printf("  soak: %.0f hours, %d runs, %d crashes, longest %.0f m, at most %zu items alive\n", Total / 3600.f, Runs, Crashes, Longest, MaxItems);
		CHECK(Longest > 3000.f); CHECK(MaxItems < 250);
	}

	std::printf("%d checks passed, %d failed\n", Passed, Failed);
	return Failed ? 1 : 0;
}

/// Draws a page the way the engine does and finds things on it by the words a player would read.
struct Screen
{
	Hud H; Canvas C; DrawList L;
	Screen() { H.Measure = [](const std::string& S, Font, float Size) { return static_cast<float>(S.size()) * Size * 0.45f; }; }
	void Draw(const Game& G) { L.clear(); H.Draw(G, C, L); }
	void Run(Game& G, float Seconds) { for (float t = 0.f; t < Seconds; t += 1.f / 60.f) { G.Tick(1.f / 60.f); H.Tick(G, G.TakeEvents(), 1.f / 60.f); } Draw(G); }
	const DrawCmd* Find(const std::string& Words) const { for (const DrawCmd& D : L) if (D.bText && D.Text.find(Words) != std::string::npos) return &D; return nullptr; }
	bool Press(Game& G, const std::string& Words) { Draw(G); const DrawCmd* D = Find(Words); if (!D) return false; const float X = D->x, Y = D->y; H.PointerDown(G, X, Y); H.PointerUp(G, X, Y); Draw(G); return true; }
	void Drag(Game& G, float Dx, float Dy) { Draw(G); H.PointerDown(G, 540.f, 1300.f); H.PointerMove(G, 540.f + Dx * 0.5f, 1300.f + Dy * 0.5f); H.PointerMove(G, 540.f + Dx, 1300.f + Dy); H.PointerUp(G, 540.f + Dx, 1300.f + Dy); }
	/// Every number finite, every triangle list whole, all words inside the page's width.
	bool Sound() const
	{
		for (const DrawCmd& D : L)
		{
			if (D.Verts.size() % 3 || (!D.bText && D.Verts.empty())) return false;
			for (const Vertex& V : D.Verts) if (!std::isfinite(V.x) || !std::isfinite(V.y) || !(V.C.a >= 0.f && V.C.a <= 1.f)) return false;
			if (D.bText && (!std::isfinite(D.x) || !std::isfinite(D.y) || !(D.Style.Size > 0.f) || D.Text.empty())) return false;
		}
		return true;
	}
};

static void Pages()
{
	TEST(Camera)
	{ CameraView V; const float Phone = V.HalfWidthTan(9.f / 16.f); CHECK(Near(V.HalfWidthTan(9.f / 21.f), Phone)); CHECK(Near(Phone, std::tan(30.f * 3.14159265f / 180.f) * 9.f / 16.f)); CHECK(Near(V.HalfWidthTan(16.f / 9.f), std::tan(30.f * 3.14159265f / 180.f) * 16.f / 9.f)); }
	TEST(PagesTitle)
	{ Game G; Screen S; Boot(G); S.Run(G, 1.f); CHECK(S.Find("TAP TO RUN")); CHECK(S.Find(Story::Build)); CHECK(S.Sound()); CHECK(S.Press(G, "SOUND: ON")); CHECK(!G.Save.bSoundOn); CHECK(S.Press(G, "SOUND: OFF")); CHECK(G.Save.bSoundOn); CHECK(S.Press(G, "TAP TO RUN")); CHECK(G.State() == GameState::Running); }
	TEST(PagesWardrobe)
	{
		Game G; Screen S; G.Save.Bank = 350; Boot(G); S.Run(G, 1.f); CHECK(S.Press(G, "WARDROBE")); CHECK(S.H.IsWardrobeOpen()); CHECK(S.Sound());
		CHECK(S.Press(G, "BUY 800")); CHECK(G.Save.Outfit == "default"); CHECK(G.Save.Bank == 350);                 // cannot afford it
		CHECK(S.Press(G, "BUY 300")); CHECK(G.Save.Outfit == "delivery"); CHECK(G.Save.Bank == 50);
		S.H.PointerDown(G, 540.f, 60.f); S.H.PointerUp(G, 540.f, 60.f); CHECK(G.State() == GameState::Idle);          // a stray tap here does not start a run
		CHECK(S.Press(G, "BACK")); CHECK(!S.H.IsWardrobeOpen()); CHECK(!S.H.Back(G));
	}
	TEST(PagesSwipe)
	{
		Game G; Screen S; Boot(G); G.StartRun(); S.Run(G, 0.2f);
		S.Drag(G, 200.f, 20.f); S.Run(G, 0.05f); CHECK(G.Lane() == 2); S.Drag(G, -200.f, 20.f); S.Run(G, 0.05f); CHECK(G.Lane() == 1);
		S.Drag(G, 10.f, 8.f); S.Run(G, 0.05f); CHECK(G.Lane() == 1); CHECK(!G.IsAirborne());                         // a small wobble is not a swipe
		S.Drag(G, 10.f, -200.f); S.Run(G, 0.05f); CHECK(G.IsAirborne());
		S.H.PointerDown(G, 540.f, 1300.f); S.H.PointerCancel(); S.H.PointerMove(G, 900.f, 1300.f); S.Run(G, 0.05f); CHECK(G.Lane() == 1);
	}
	TEST(PagesPause)
	{ Game G; Screen S; Boot(G); G.StartRun(); S.Run(G, 0.3f); CHECK(S.Press(G, "II")); CHECK(G.State() == GameState::Paused); S.Run(G, 0.3f); CHECK(S.Sound()); CHECK(S.H.Back(G)); CHECK(G.State() == GameState::Running); CHECK(S.H.Back(G)); S.H.Confirm(G); CHECK(G.State() == GameState::Running); }
	TEST(PagesAfterACrash)
	{
		const OnePattern Wall(ItemKind::Wall); Game G; Screen S; G.Patterns = &Wall.P; Boot(G); G.StartRun();
		for (int i = 0; i < 6000 && G.State() != GameState::Revive; ++i) { S.Run(G, 1.f / 60.f); if (!S.Sound()) { CHECK(!"broken page"); break; } }
		CHECK(G.State() == GameState::Revive); S.Run(G, 0.5f);
		const DrawCmd* K = S.Find("KEEP RUNNING"); CHECK(K);
		if (K) { S.H.PointerDown(G, K->x, K->y); S.H.PointerUp(G, 20.f, 20.f); CHECK(!G.IsAdPlaying()); }              // sliding off a button lets go of it
		CHECK(S.Press(G, "KEEP RUNNING")); CHECK(G.IsAdPlaying()); S.Run(G, 3.5f); CHECK(G.State() == GameState::Running);
		for (int i = 0; i < 6000 && G.State() != GameState::Revive && G.State() != GameState::Results; ++i) S.Run(G, 1.f / 60.f);
		if (G.State() == GameState::Revive) { S.Run(G, 0.5f); CHECK(S.Press(G, "Give up") || S.Press(G, "GIVE UP")); }
		S.Run(G, 0.6f); CHECK(G.State() == GameState::Results); CHECK(S.Sound()); CHECK(S.Press(G, "TITLE PAGE")); CHECK(G.State() == GameState::Idle);
	}
	TEST(PagesFit)
	for (const Canvas& C : { Canvas{ 1080.f, 1920.f, 0.f, 0.f }, Canvas{ 1080.f, 2340.f, 130.f, 90.f }, Canvas{ 1440.f, 1920.f, 60.f, 40.f }, Canvas{ 3413.f, 1920.f, 0.f, 0.f } })
	{
		Game G; Screen S; S.C = C; Boot(G); S.Run(G, 1.f);
		for (const char* W : { "TAP TO RUN", "WARDROBE", "SOUND", "INK RUN" }) { const DrawCmd* D = S.Find(W); CHECK(D && D->y > C.SafeTop + 20.f && D->y < C.H - C.SafeBottom - 20.f && D->x > 100.f && D->x < C.W - 100.f); }
		G.StartRun(); S.Run(G, 0.5f); const DrawCmd* P = S.Find("II"); CHECK(P && P->x < C.W - 40.f && P->y > C.SafeTop + 40.f); CHECK(S.Sound());
	}
}

/// The new body: lane changes must be quick and settle without overshoot, and no joint may jump from one frame to the next.
static void TestBody()
{
	{ Glide X; float Most = 0.f, Fast = 0.f; for (int i = 0; i < 60; ++i) { X.To(2.f, 13.f, 1.f / 60.f); Most = std::max(Most, X.x); Fast = std::max(Fast, X.v); if (i == 0) CHECK(X.x < .1f); if (i == 17) CHECK(X.x > 1.75f); } CHECK(Most <= 2.f); CHECK(X.x > 1.999f); CHECK(Fast < 12.f); }
	{ Glide A, B; A.To(2.f, 13.f, .1f); for (int i = 0; i < 10; ++i) B.To(2.f, 13.f, .01f); CHECK(std::fabs(A.x - B.x) < 1e-3f); }                       // same at any frame rate
	for (float Dash : { 0.f, 1.f }) for (float Rate : { 30.f, 60.f, 120.f }) for (int Start = 0; Start < 12; ++Start)
	{
		const Rig R = HeroRig(); BodyAnimator B(R); AnimInput In; In.Dash = Dash; In.Speed = 13.f * (1.f + .7f * Dash); Glide X; BodyPose Old = B.Pose(); int Pushes = 0; float Knee = 0.f, Up = 0.f; bool bFinite = true;
		const int N = static_cast<int>(3.f * Rate); const float Dt = 1.f / Rate, Go = 1.f + static_cast<float>(Start) * .03f;
		for (int i = 0; i < N; ++i)
		{
			const float T = static_cast<float>(i) * Dt; In.LaneTo = T < Go ? 0.f : T < Go + .5f ? 2.f : T < Go + .62f ? 0.f : -2.f; X.To(In.LaneTo, 13.f, Dt); In.LaneX = X.x; In.LaneV = X.v;
			const BodyPose& P = B.Tick(In, Dt); int Side = 0; if (B.PushedOff(Side)) { ++Pushes; CHECK(Side == (Pushes == 1 ? 1 : -1)); }
			for (int j : { static_cast<int>(ShinL), static_cast<int>(ShinR) }) { const size_t J = static_cast<size_t>(j); if (i > 5) Knee = std::max(Knee, (P.At[J] - Old.At[J]).Length() / Dt); Up = std::max(Up, P.At[J].y - P.At[Hips].y); }
			for (const Vec3& V : P.At) bFinite = bFinite && std::isfinite(V.x) && std::isfinite(V.y) && std::isfinite(V.z) && std::fabs(V.x) < 4.f && V.y > -.1f;
			Old = P;
		}
		CHECK(Pushes == 3); CHECK(bFinite); CHECK(Knee < 30.f); CHECK(Up < .15f);                       // a flat-out sprint already lifts the knee .12 above the hips
		CHECK(std::fabs(Old.At[Hips].x + 2.f) < .1f);
	}
}

/// The boss combo: each blow must be at full reach when it lands (T = .5), and nothing may jump on the way there.
static void TestCombo()
{
	for (float Rate : { 60.f, 120.f })
	{
		const Rig R = HeroRig(); BodyAnimator B(R); AnimInput In; const float Dt = 1.f / Rate; for (int i = 0; i < 30; ++i) B.Tick(In, Dt);
		BodyPose Old = B.Pose(); float Fast = 0.f; bool bFinite = true;
		for (Move M : { Move::Uppercut, Move::SpinKick, Move::Smash, Move::Crouch })
		{
			In.Now = M; In.Height = M == Move::Crouch ? 0.f : 3.f; bool bLanded = false; const int N = static_cast<int>(.6f * Rate);
			for (int i = 0; i <= N; ++i)
			{
				In.T = static_cast<float>(i) / static_cast<float>(N); const BodyPose& P = B.Tick(In, Dt); const Vec3 H = P.At[Hips];
				for (size_t j = 0; j < JointCount; ++j) { const Vec3 V = P.At[j]; bFinite = bFinite && std::isfinite(V.x) && std::isfinite(V.y) && std::isfinite(V.z) && (V - H).Length() < 1.6f; if (i > 1) Fast = std::max(Fast, (V - Old.At[j]).Length() / Dt); }
				if (!bLanded && In.T >= .5f)
				{
					bLanded = true;
					if (M == Move::Uppercut) CHECK(P.At[HandR].y > P.At[Head].y + .15f);
					if (M == Move::SpinKick) { CHECK(P.At[FootR].z > H.z + .55f); CHECK(std::fabs(P.At[FootR].y - H.y) < .35f); }
					if (M == Move::Smash) { CHECK(P.At[FootR].z > H.z + .35f); CHECK(P.At[FootR].y < H.y - .4f); CHECK(P.At[Head].z < H.z); }
					if (M == Move::Crouch) { CHECK(P.At[HandR].y < .35f); CHECK(H.y < .6f); }
				}
				Old = P;
			}
		}
		CHECK(bFinite); CHECK(Fast < 40.f);
	}
}

int main(int argc, char** argv)
{
	if (argc == 4 && !std::strcmp(argv[1], "soak")) return Soak(static_cast<uint64_t>(std::atoi(argv[2])), static_cast<uint64_t>(std::atoi(argv[3])));
	Pages(); TestBody(); TestCombo();
	return Unit();
}
