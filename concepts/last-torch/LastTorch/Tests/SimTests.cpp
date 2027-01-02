// Tests of the game core. Run by Tools/check.sh:  tests            everything short
//                                                  tests soak A B   whole runs with random swipes, seeds A to B
#include "Sim/TorchAutoPilot.h"
#include "Sim/TorchFx.h"
#include "Sim/TorchHud.h"
#include "Sim/TorchSynth.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "Sim/TorchMix.h"
#include <fstream>
#include <set>
#include <sstream>
using namespace Torch;
static int Failed = 0, Ran = 0;
#define CHECK(x, ...) do { ++Ran; if (!(x)) { ++Failed; std::printf("FAILED %s:%d %s   ", __FILE__, __LINE__, #x); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)
static bool Sane(const Vec3& V) { return std::isfinite(V.x) && std::isfinite(V.y) && std::isfinite(V.z) && V.Length() < 2e4f; }

/// Real letter widths of the two fonts (Tools/advances.py), so that text is measured as it will be drawn.
static std::array<std::array<float, 128>, 2> Wide{};

struct Player
{
	std::set<std::string> Pictures; Game G; Effects Fx; Hud Pages; std::set<std::string> Sounds; std::vector<std::string> Told; float Time = 0.f, Fastest = 0.f; Vec3 LastEye, LastHer; bool bFirst = true; float EyeJump = 0.f, HerJump = 0.f; size_t MostFx = 0; int HitsBefore = 0, Strikes = 0;
	Player() { Pages.Measure = [](const std::string& S, Font F, float Size) { float X = 0.f; for (char c : S) X += Wide[static_cast<size_t>(F)][static_cast<size_t>(c) & 127u]; return X * Size; }; }
	void Step(float Dt, bool bDraw = true)
	{
		G.Tick(Dt); Time += Dt; const std::vector<Event> E = G.TakeEvents(); for (const Event& V : E) { if (V.Type == EventType::Sound) Sounds.insert(V.Text); if (V.Type == EventType::Burst && V.Text == "crash" && G.Foe().Now == Battle::Phase::Fight && G.Tally.Hits == HitsBefore && std::fabs(G.X.x - static_cast<float>(G.Lane) * Course::LaneWidth) < .2f && (V.Pos - G.Under().Pos).Length() < 7.f) { ++Strikes; CHECK(std::fabs(Dot(V.Pos - G.Under().Pos, G.Under().Right) - G.X.x) > 1.9f, "a head falls on her although she is in a safe lane (%.2f m)", static_cast<double>(std::fabs(Dot(V.Pos - G.Under().Pos, G.Under().Right) - G.X.x))); } }
		HitsBefore = G.Tally.Hits; Fx.Tick(G, E, Dt); Pages.Tick(G, E, Dt);
		if (G.Told.IsOn() && (Told.empty() || Told.back() != G.Told.Big)) Told.push_back(G.Told.Big);
		const Vec3 Eye = G.Camera().Pos, Her = G.Hero().Frame.Pos + G.Hero().Frame.Turn().Rotate(G.Hero().Body.At[0]); if (!bFirst) { EyeJump = std::max(EyeJump, (Eye - LastEye).Length() / Dt); HerJump = std::max(HerJump, (Her - LastHer).Length() / Dt); } LastEye = Eye; LastHer = Her; bFirst = false; Fastest = std::max(Fastest, G.Speed());
		if (!Sane(Eye) || !Sane(Her) || !(G.Camera().FovY > 20.f && G.Camera().FovY < 120.f)) { CHECK(false, "a number ran away at %.1f s", static_cast<double>(Time)); std::exit(1); }
		for (const HydraHead& H : G.Boss.Heads) if (H.bShown) for (const Vec3& P : H.At) if (!Sane(P)) { CHECK(false, "the Hydra ran away"); std::exit(1); }
		if (G.Giant.bShown && G.Id == LevelNight) for (const Vec3& Q : G.Giant.At) if (!Sane(Q)) { CHECK(false, "Talos ran away"); std::exit(1); }
		if (!bDraw) return; FxLayer L; Fx.Build(G, L); MostFx = std::max(MostFx, L.Glow.size() + L.Dust.size()); for (const auto* S : { &L.Glow, &L.Dust }) { if (S->size() % 3) CHECK(false, "half a triangle"); for (const FxVertex& V : *S) if (!Sane(V.P) || !std::isfinite(V.C.a)) { CHECK(false, "an effect ran away"); std::exit(1); } }
		DrawList D; for (const Canvas& C : { Canvas{}, Canvas{ 1080.f, 2340.f, 130.f, 90.f }, Canvas{ 3000.f, 1920.f } }) { D.clear(); Pages.Draw(G, C, D); for (const DrawCmd& K : D) if (!K.Pic.empty()) { if (!Pictures.count(K.Pic)) { Pictures.insert(K.Pic); CHECK(std::ifstream("ArtSource/UI/UI_" + K.Pic + ".png").good() || std::ifstream("ArtSource/UI/UI_" + K.Pic + ".jpg").good(), "there is no picture %s", K.Pic.c_str()); } for (const Vertex& V : K.Verts) if (!(V.u > -.001f && V.u < 1.001f && V.v > -.001f && V.v < 1.001f)) { CHECK(false, "%s is drawn past its edge (%.3f, %.3f)", K.Pic.c_str(), static_cast<double>(V.u), static_cast<double>(V.v)); std::exit(1); } } else if (K.bText && K.Style.Fill.a > .9f && !(G.ForkShown() > 0.f && G.ForkShown() < 1.f)) { const float W = Pages.Measure(K.Text, K.Style.Face, K.Style.Size); if (K.x - W / 2 < -40.f || K.x + W / 2 > C.W + 40.f || K.y < -160.f || K.y > C.H + 160.f) { CHECK(false, "'%s' leaves the screen (%.0f, %.0f, %.0f wide)", K.Text.c_str(), static_cast<double>(K.x), static_cast<double>(K.y), static_cast<double>(W)); std::exit(1); } } }
	}
};

static void Roads()
{
	for (Road B : { Road::Ocean, Road::Underworld })
	{
		Vec3 P = Course::Where(0.f, B).Pos; float Steep = 0.f, Jump = 0.f, Bend = 0.f; float H = Course::Where(0.f, B).Heading;
		for (float S = .5f; S < Course::EndAt; S += .5f) { const Spot Q = Course::Where(S, B); const Vec3 D = Q.Pos - P; Jump = std::max(Jump, std::fabs(D.Length() - .5f)); Steep = std::max(Steep, std::fabs(D.y) / .5f); Bend = std::max(Bend, std::fabs(Q.Heading - H) / .5f); P = Q.Pos; H = Q.Heading; }
		CHECK(Jump < .12f, "the road has a gap of %.2f m", static_cast<double>(Jump)); CHECK(Steep < .36f, "slope %.2f", static_cast<double>(Steep)); CHECK(Bend < .05f, "bend %.3f", static_cast<double>(Bend));
	}
}

/// After the Hydra: the steps of the beacon, the light down the road, the village.
static void HomeAgain(Player& P, Road B)
{
	int Flared = 0;
	for (int i = 0; i < 1200; ++i)
	{
		P.Step(1 / 60.f); if (!P.G.IsHome() || P.G.StateFor < .5f) continue; if (P.G.StateFor > 9.f && P.G.StateFor < 9.1f) for (const Brazier& Br : P.G.Braziers) Flared += Br.Flare > 0.f; if (P.G.IsEnding() && P.G.StateFor >= Game::ToSky) continue;      // she must be seen on the steps of the beacon, not in them or behind a column
		const Vec3 Feet = P.G.Under().Pos, Eye = P.G.Camera().Pos, Chest = Feet + Vec3(0.f, 1.1f, 0.f), Mid = P.G.World(0.f, 0.f, Course::BeaconAt) ; CHECK(Feet.y - Course::Where(P.G.S, B).Pos.y > 1.75f, "she stands in the steps");
		for (int c = 0; c < 8; ++c) { const float Q = 6.2831853f * (static_cast<float>(c) + .5f) / 8.f; const Vec3 Col = Mid + Vec3(7.45f * std::sin(Q), 0.f, 7.45f * std::cos(Q)); float Near = 99.f; for (int k = 0; k <= 40; ++k) { const Vec3 W = Lerp(Eye, Chest, static_cast<float>(k) / 40.f); Near = std::min(Near, std::hypot(W.x - Col.x, W.z - Col.z)); } CHECK(Near > .9f, "a column hides her in the last scene (%.2f m)", static_cast<double>(Near)); }
		const Vec3 Ahead = Unit(P.G.Camera().LookAt - Eye), To = Unit(Chest - Eye); CHECK(Dot(Ahead, To) > .88f, "she is out of the picture in the last scene");
	}
	CHECK(Flared > 0, "the light did not run down the road"); CHECK(!P.G.IsEnding(), "the ending does not end"); CHECK(P.Sounds.count("vo_boy"), "the boy never spoke"); for (const Temple& T : P.G.Temples) CHECK(T.Lit >= 1.f, "a temple is still dark"); CHECK(P.MostFx < 60000, "%zu effect corners in the ending", P.MostFx);
	CHECK(P.Pages.Chosen.Best(LevelHydra) == P.G.Tally.Total() && P.Pages.Chosen.Flames(LevelHydra) >= 2, "the last score is not on the board once the beacon burns");
	CHECK(P.G.Dawn > .95f, "the colour did not come back: %.2f", static_cast<double>(P.G.Dawn));
}

/// After Talos: he kneels, takes the flame out of her torch, and stands up with it.
static void LastNight(Player& P)
{
	float PalmLow = 99.f, PalmHigh = 0.f, Near = 99.f, Jump = 0.f; Vec3 Was; bool bHad = false; for (int i = 0; i < 1500; ++i)
	{
		P.Step(1 / 60.f); const Vec3 H = P.G.Giant.Palm(); if (bHad) Jump = std::max(Jump, (H - Was).Length() * 60.f); Was = H; bHad = true; if (!P.G.IsHome()) continue; if (P.G.StateFor < .9f) { PalmLow = std::min(PalmLow, H.y); Near = std::min(Near, (H - P.G.Hero().Frame.Pos).Length()); } if (P.G.StateFor > 6.f) PalmHigh = std::max(PalmHigh, H.y);
	}
	std::printf("  his hand: %.1f m high when he takes the flame, %.1f m from her, %.1f m when he stands; it moves at up to %.0f m/s\n", static_cast<double>(PalmLow), static_cast<double>(Near), static_cast<double>(PalmHigh), static_cast<double>(Jump));
	CHECK(Near < 10.f, "his hand is %.1f m away when the flame leaps", static_cast<double>(Near)); CHECK(PalmHigh > 18.f, "he does not stand up: %.1f m", static_cast<double>(PalmHigh)); CHECK(!P.G.IsEnding(), "the night does not end"); CHECK(P.Sounds.count("vo_tower") && P.Sounds.count("vo_free"), "the storyteller is silent"); CHECK(P.G.Dawn > .95f, "no morning"); CHECK(P.Pages.Chosen.Best(LevelNight) == P.G.Tally.Total() && P.Pages.Chosen.Flames(LevelNight) >= 2, "the night is not on the board"); CHECK(P.MostFx < 60000, "%zu effect corners", P.MostFx);
}

/// The whole story: the lesson if it is wanted, the theft, one of the two roads, and the Hydra, each from its own start.
static void WholeRun(Road B, float Dt, bool bLearn = false)
{
	Player P; P.Pages.bKeys = bLearn; AutoPilot A(B); int Frames = 0; const char* N = B == Road::Ocean ? "ocean" : "underworld"; std::set<std::string> Have; for (const SoundClip& C : MakeSounds()) { Have.insert(C.Id); CHECK(C.Samples.size() > 1000, "%s is empty", C.Id); }
	std::vector<std::pair<int, bool>> Plan; if (bLearn) Plan.push_back({ LevelTheft, true }); for (int L : { LevelTheft, B == Road::Ocean ? LevelSea : LevelDead, LevelHydra, LevelNight }) Plan.push_back({ L, false });
	for (const auto& Q : Plan)
	{
		const int L = Q.first; P.bFirst = true; P.EyeJump = P.HerJump = P.Time = 0.f; P.MostFx = 0; P.Strikes = 0; P.Told.clear(); P.G.Begin(L, Q.second || (bLearn && L >= LevelHydra)); float FoughtTo = 0.f; while (P.G.Now == State::Running && P.Time < 180.f) { A.Drive(P.G, Dt); P.Step(Dt, ++Frames % 7 == 0); if (P.G.Foe().IsOn()) FoughtTo = P.G.S; }
		std::printf("%s, %s%s at %.0f fps: %.1f s, %s points, x%d, %d embers, %d close, %d hits, flame %.2f, camera up to %.0f m/s, hero up to %.0f m/s, %zu effect corners\n", N, Q.second ? "tutorial" : Level(L).Name, bLearn && !Q.second ? " (first run)" : "", static_cast<double>(1.f / Dt), static_cast<double>(P.Time), std::to_string(P.G.Tally.Total()).c_str(), P.G.Tally.TopTimes, P.G.Tally.Embers, P.G.Tally.Close, P.G.Tally.Hits, static_cast<double>(P.G.Flame), static_cast<double>(P.EyeJump), static_cast<double>(P.HerJump), P.MostFx);
		CHECK(P.G.Now == State::Won, "%s was not finished", Level(L).Name); CHECK(P.G.Tally.Hits == 0, "%d hits in %s", P.G.Tally.Hits, Level(L).Name); CHECK(P.EyeJump < 75.f, "the camera jumps: %.0f m/s in %s", static_cast<double>(P.EyeJump), Level(L).Name); CHECK(P.HerJump < 75.f, "she jumps: %.0f m/s", static_cast<double>(P.HerJump)); CHECK(P.MostFx < 40000, "%zu", P.MostFx);
		if (Q.second) { CHECK(P.Pages.Chosen.bLearned, "the lesson was not kept"); CHECK(P.Pages.Chosen.Best(L) == 0, "a lesson is on the board"); }
		else if (P.G.Now == State::Won) { if (L < LevelHydra) CHECK(P.Pages.Chosen.Best(L) == P.G.Tally.Total() && P.Pages.Chosen.Flames(L) >= 2, "the score is not on the board"); CHECK(P.G.Tally.Total() > Level(L).Target / 2 && P.G.Tally.Total() < 10LL * Level(L).Target, "%s points for a target of %d", std::to_string(P.G.Tally.Total()).c_str(), static_cast<int>(Level(L).Target)); CHECK(L == LevelNight ? P.G.Next() < 0 : L == LevelHydra ? P.G.Next() == LevelNight : P.Pages.Chosen.IsOpen(P.G.Next()), "the story does not go on after %s", Level(L).Name); }
		if (L == LevelHydra) { CHECK(P.G.Boss.HeadsLeft() == 0, "heads left"); CHECK(P.Strikes >= 5, "only %d strikes were watched", P.Strikes); CHECK(P.Told.size() > 12, "only %zu directions", P.Told.size()); HomeAgain(P, B); }
		else if (L == LevelNight)
		{
			std::printf("  the night: %s, road used up to S %.0f of %.0f\n", N, static_cast<double>(FoughtTo), static_cast<double>(Course::HarbourEnd)); CHECK(P.G.Giant.NailsLeft() == 0, "nails left"); CHECK(P.Strikes >= 5, "only %d blows were watched", P.Strikes); CHECK(P.Told.size() > 12, "only %zu directions", P.Told.size()); CHECK(FoughtTo < Course::HarbourEnd - 45.f, "the fight runs out of road: S %.0f", static_cast<double>(FoughtTo)); LastNight(P);
		}
		else for (int i = 0; i < 300; ++i) P.Step(1 / 60.f, i % 9 == 0);
	}
	for (const std::string& S : P.Sounds) { if (S.rfind("vo_", 0) == 0) { CHECK(FindVoice(S.c_str()), "no words for %s", S.c_str()); CHECK(std::ifstream("ArtSource/Sound/S_" + S + ".wav").good(), "nobody says %s", S.c_str()); } else CHECK((Have.count(S) || std::ifstream("ArtSource/Sound/S_" + S + ".wav").good()) && std::any_of(std::begin(EffectIds), std::end(EffectIds), [&S](const char* E) { return S == E; }), "no sound called %s", S.c_str()); }
}

/// Every recording the game asks for is there, captions last as long as the voice, and the music changes with the place.
static void Mixing()
{
	for (const char* Id : EffectIds) for (int i = 1; i < TakesOf(Id); ++i) CHECK(std::ifstream("ArtSource/Sound/S_" + std::string(Id) + std::to_string(i) + ".wav").good(), "there is no take %d of %s", i, Id);
	for (const TrackInfo& T : Tracks) CHECK(std::ifstream("ArtSource/Sound/S_" + std::string(T.Id) + ".m4a").good(), "there is no track %s", T.Id);
	for (const VoiceLine& V : Voices()) { std::ifstream F("ArtSource/Sound/S_" + std::string(V.Id) + ".wav", std::ios::binary | std::ios::ate); const float Long = static_cast<float>(F.tellg()) / 88200.f; CHECK(V.Seconds > Long + .2f && V.Seconds < Long + 1.f, "%s lasts %.1f s and its words %.1f", V.Id, static_cast<double>(Long), static_cast<double>(V.Seconds)); }
	Game G; auto Loudest = [&G](Page P) { const Levels L = Mix(G, P, false); int B = 0; for (int i = 0; i <= MusicBoss; ++i) if (L[static_cast<size_t>(i)] > L[static_cast<size_t>(B)]) B = i; for (float V : L) CHECK(V >= 0.f && V <= 1.f, "%f", static_cast<double>(V)); return B; };
	CHECK(Loudest(Page::None) == MusicHome, "title"); G.Begin(LevelTheft); CHECK(Loudest(Page::None) == MusicRun, "theft"); G.Begin(LevelDead); CHECK(Loudest(Page::None) == MusicUnder, "the dead"); G.Begin(LevelHydra); CHECK(Mix(G, Page::None, false)[AirStorm] > .2f, "no storm");
}

static void Falls() { Player P; P.G.Begin(); while (P.G.Now == State::Running && P.Time < 300.f) P.Step(1 / 60.f, false); CHECK(P.G.Now == State::Fallen, "doing nothing should end the run"); CHECK(P.Time > 8.f, "it ended after %.1f s", static_cast<double>(P.Time)); for (int i = 0; i < 90; ++i) P.Step(1 / 60.f); P.G.Retry(); CHECK(P.G.Now == State::Running && P.G.Flame > .5f, "retry"); }

static void Pausing() { Player P; P.G.Begin(); for (int i = 0; i < 200; ++i) P.Step(1 / 60.f, false); P.G.Pause(); const float S = P.G.S; for (int i = 0; i < 60; ++i) P.Step(1 / 60.f); CHECK(std::fabs(P.G.S - S) < 1e-4f, "moved while paused"); P.G.Resume(); for (int i = 0; i < 60; ++i) P.Step(1 / 60.f); CHECK(std::fabs(P.G.S - S) < 1e-4f, "no time to get ready after the pause"); for (int i = 0; i < 100; ++i) P.Step(1 / 60.f); CHECK(P.G.S > S, "stuck after the pause"); }

/// The first run: it waits for the right move for as long as it takes, a wrong move does nothing, and nobody can lose before the fork.
static void Lessons()
{
	{ Game G; std::set<uint32_t> Had; for (const Item& I : G.Items) Had.insert(I.Id); G.Begin(LevelTheft, true); for (const Item& I : G.Items) CHECK(!Had.count(I.Id), "number %u is used again: the host would show the old picture", I.Id); }
	Player P; P.Pages.bKeys = true; P.G.Begin(LevelTheft, true); float Last = -1.f; int Asks = 0, Idle = 0; std::set<std::string> Said; bool bLearned = false;
	while (P.G.Now == State::Running && P.Time < 400.f)
	{
		P.Step(1 / 60.f, ++Idle % 9 == 0); if (!P.G.IsAsking()) continue; ++Asks; Said.insert(P.G.AskBig); const int M = P.G.Asked;
		for (int i = 0; i < 60; ++i) P.Step(1 / 60.f, false); const float S = P.G.S; for (Swipe W : { Swipe::Left, Swipe::Right, Swipe::Up, Swipe::Down }) if (!(M & AskFor(W)) && !(M & AskAny)) { P.G.OnSwipe(W); P.Step(1 / 60.f); }
		for (int i = 0; i < 240; ++i) P.Step(1 / 60.f, i % 20 == 0); CHECK(P.G.IsAsking() && std::fabs(P.G.S - S) < .02f, "'%s' did not wait (%.2f m)", P.G.AskBig.c_str(), static_cast<double>(P.G.S - S)); CHECK(S > Last, "asked twice in one place"); Last = S;
		if (M & AskAny) P.Pages.Confirm(P.G); else P.G.OnSwipe(M & AskLeft ? Swipe::Left : M & AskRight ? Swipe::Right : M & AskUp ? Swipe::Up : Swipe::Down); CHECK(!P.G.IsAsking(), "the right move did not go on");
	}
	bLearned = P.Pages.Chosen.bLearned; for (const std::string& Q : Said) std::printf("  lesson: %s\n", Q.c_str());
	CHECK(P.G.Now == State::Won, "the lesson was lost"); CHECK(bLearned, "never finished learning"); CHECK(Asks >= 7 && Asks < 16, "%d lessons", Asks); CHECK(P.G.Tally.Hits == 0, "%d hits although every lesson was followed", P.G.Tally.Hits); for (const char* W : { "MOVE LEFT", "MOVE RIGHT", "JUMP!", "SLIDE!", "YOUR TORCH IS YOUR LIFE" }) CHECK(Said.count(W), "never taught: %s", W);
}

/// From the first page to the run and back with nothing but the keyboard; every page keeps its buttons apart and on the screen.
static void Menus()
{
	Player P; std::vector<std::string> Calls; P.Pages.Host = [&Calls](const char* W) { Calls.push_back(W); };
	auto Tidy = [&P](const char* Where) { for (bool bKeys : { true, false }) for (bool bDesk : { true, false }) for (const Canvas& C : { Canvas{}, Canvas{ 1080.f, 2340.f, 130.f, 90.f } }) { P.Pages.bKeys = bKeys; P.Pages.bDesktop = bDesk; DrawList D; P.Pages.Draw(P.G, C, D); const auto& B = P.Pages.Laid(); CHECK(!B.empty(), "nothing to press on %s", Where); for (size_t i = 0; i < B.size(); ++i) { CHECK(B[i].X > -1.f && B[i].Y > C.SafeTop - 1.f && B[i].X + B[i].W < C.W + 1.f && B[i].Y + B[i].H < C.H - C.SafeBottom + 1.f, "%s on %s is off the screen", B[i].Id.c_str(), Where); for (size_t j = i + 1; j < B.size(); ++j) if (B[i].bStop == B[j].bStop) CHECK(B[i].X + B[i].W <= B[j].X || B[j].X + B[j].W <= B[i].X || B[i].Y + B[i].H <= B[j].Y || B[j].Y + B[j].H <= B[i].Y, "%s lies on %s on %s", B[i].Id.c_str(), B[j].Id.c_str(), Where); } } P.Pages.bKeys = P.Pages.bDesktop = true; DrawList D; P.Pages.Draw(P.G, Canvas{}, D); };
	auto Wait = [&P](float S) { while (S > 0.f) { P.Step(1 / 60.f); S -= 1 / 60.f; } };
	P.Pages.bKeys = P.Pages.bDesktop = true; Wait(1.f); Tidy("the title"); CHECK(P.Pages.Focused() == "play", "the title starts on %s", P.Pages.Focused().c_str());
	for (Swipe W : { Swipe::Down, Swipe::Down, Swipe::Right, Swipe::Left }) { P.Pages.Navigate(P.G, W); Wait(.1f); } CHECK(P.Pages.Focused() == "settings", "the arrows got to %s", P.Pages.Focused().c_str()); P.Pages.Confirm(P.G); Wait(.2f); CHECK(P.Pages.Open == Page::Settings, "settings did not open"); Tidy("settings");
	const int M = P.Pages.Chosen.Music; P.Pages.Navigate(P.G, Swipe::Left); Wait(.1f); CHECK(P.Pages.Chosen.Music == M - 1, "music did not go down"); P.Pages.Navigate(P.G, Swipe::Down); Wait(.1f); P.Pages.Navigate(P.G, Swipe::Down); Wait(.1f); P.Pages.Confirm(P.G); CHECK(P.Pages.Chosen.bEasy, "speed did not change (on %s)", P.Pages.Focused().c_str()); Wait(.1f); P.Pages.Back(P.G); Wait(.2f); CHECK(P.Pages.Open == Page::None, "back did not close settings");
	P.Pages.Show(Page::HowTo); Wait(.2f); Tidy("how to play"); P.Pages.Back(P.G); Wait(.2f); P.Pages.Confirm(P.G); CHECK(P.Pages.Open == Page::Story, "the first start tells the story"); Wait(7.f); Tidy("the story"); CHECK(std::count(Calls.begin(), Calls.end(), "say:vo_story1") == 1 && std::count(Calls.begin(), Calls.end(), "say:vo_story2") == 1, "the storyteller is silent"); P.Pages.Confirm(P.G); CHECK(P.Pages.Open == Page::Lesson, "then the question: tutorial or not"); Wait(.3f); Tidy("the question"); P.Pages.Confirm(P.G); CHECK(P.Pages.Open == Page::Moves, "then the moves"); Wait(.3f); Tidy("the moves"); P.Pages.Confirm(P.G); CHECK(P.G.Now == State::Running && P.G.bTutorial && P.G.bEasy, "then the first lesson"); Wait(1.5f); Tidy("the first lesson");
	P.Pages.Back(P.G); CHECK(P.G.Now == State::Paused, "Escape pauses"); Wait(.2f); Tidy("the pause page"); P.Pages.Show(Page::HowTo); Wait(.1f); Tidy("how to play, paused"); P.Pages.Back(P.G); Wait(.1f); CHECK(P.G.Now == State::Paused && P.Pages.Open == Page::None, "back to the pause page"); P.Pages.Back(P.G); CHECK(P.G.Now == State::Running && P.G.Ready > 2.f, "Escape goes on, with a count");
	P.G.Begin(LevelTheft, false, 20.f); P.G.Flame = .01f; P.G.Hurt(1.f, false); CHECK(P.G.Now == State::Fallen, "fell"); Wait(2.f); P.Pages.Chosen.bEasy = false; Wait(.1f); Tidy("the fallen page"); P.Pages.Confirm(P.G); CHECK(P.G.Now == State::Running, "try again"); CHECK(std::count(Calls.begin(), Calls.end(), "save") > 0, "nothing was kept");
	// the map: only the first level is open; skipping the lesson goes straight to it; scores and levels by keyboard
	{ Player Q; Q.Pages.bKeys = Q.Pages.bDesktop = true; auto Go = [&Q](float S) { while (S > 0.f) { Q.Step(1 / 60.f); S -= 1 / 60.f; } }; Go(.2f); Q.Pages.Show(Page::Lesson); Go(.2f); Q.Pages.Navigate(Q.G, Swipe::Down); CHECK(Q.Pages.Focused() == "nolesson", "no way to skip the tutorial"); Q.Pages.Confirm(Q.G); CHECK(Q.G.Now == State::Running && !Q.G.bTutorial && !Q.G.bLearning && Q.G.Id == LevelTheft, "skipping starts the story"); }
	P.G.ToTitle(); P.Pages.Show(Page::None); Wait(.1f); P.Pages.Confirm(P.G); CHECK(P.Pages.Open == Page::Map, "the second time there is a map"); Wait(.1f); Tidy("the map"); CHECK(P.Pages.Focused() == "level:0", "the map starts on %s", P.Pages.Focused().c_str()); int Shut = 0; for (const Hud::Button& K : P.Pages.Laid()) Shut += !K.bEnabled; CHECK(Shut == 2, "%d closed roads to be seen", Shut); P.Pages.Navigate(P.G, Swipe::Down); Wait(.1f); CHECK(P.Pages.Focused() == "go", "a closed level can be chosen: %s", P.Pages.Focused().c_str()); P.Pages.Navigate(P.G, Swipe::Up); Wait(.1f);
	P.Pages.Chosen.Enter(LevelTheft, 50000, 3); CHECK(P.Pages.Chosen.IsOpen(LevelSea) && P.Pages.Chosen.IsOpen(LevelDead) && !P.Pages.Chosen.IsOpen(LevelHydra), "the theft opens both roads"); Wait(.1f); P.Pages.Show(Page::Map); Wait(1.2f); Tidy("the map, further on"); CHECK(P.Pages.Focused() == "level:1", "the next level is not chosen: %s", P.Pages.Focused().c_str()); P.Pages.Navigate(P.G, Swipe::Up); Wait(1.2f); CHECK(P.Pages.Focused() == "level:0", "up from the sea is %s", P.Pages.Focused().c_str()); P.Pages.Navigate(P.G, Swipe::Down); Wait(1.2f); const std::string On = P.Pages.Focused(); CHECK(On == "level:1" || On == "level:2", "down from the theft is %s", On.c_str()); P.Pages.Confirm(P.G); CHECK(P.G.Now == State::Running && P.G.Id == On[6] - '0', "a level from the map"); Wait(6.f); Tidy("a level"); P.G.ToTitle();
	{	// with a finger: the first tap chooses a level, the button runs it, and the map can be pulled along
		Player Q; Q.Pages.Chosen.bStory = true; Q.Pages.Chosen.Enter(LevelTheft, 50000, 3); Q.Pages.Chosen.Enter(LevelSea, 50000, 2); auto Go = [&Q](float S) { while (S > 0.f) { Q.Step(1 / 60.f); S -= 1 / 60.f; } }; auto Tap = [&Q](const char* Id) { DrawList D; Q.Pages.Draw(Q.G, Canvas{}, D); for (const Hud::Button& B : Q.Pages.Laid()) if (B.Id == Id) { const float X = B.X + B.W / 2, Y = B.Y + B.H / 2; Q.Pages.PointerDown(Q.G, X, Y); Q.Pages.PointerUp(Q.G, X, Y); return true; } return false; };
		Go(.2f); CHECK(Tap("play") && Q.Pages.Open == Page::Map, "no map"); Go(1.5f); CHECK(Q.Pages.Focused() == "level:3", "chosen first: %s", Q.Pages.Focused().c_str()); auto Pull = [&Q](float By) { Q.Pages.PointerDown(Q.G, 500.f, 800.f); Q.Pages.PointerMove(Q.G, 505.f, 800.f + By); Q.Pages.PointerUp(Q.G, 505.f, 800.f + By); }; Pull(140.f); Go(1.5f); CHECK(Q.Pages.Focused() == "level:1" || Q.Pages.Focused() == "level:2", "pulling the map down went to %s", Q.Pages.Focused().c_str()); Pull(-140.f); Go(1.5f); CHECK(Q.Pages.Focused() == "level:3", "pulling it up went to %s", Q.Pages.Focused().c_str()); Pull(140.f); Go(1.5f); const std::string Other = Q.Pages.Focused() == "level:1" ? "level:2" : "level:1"; CHECK(Tap(Other.c_str()), "the other road is not on the map"); Go(.5f); CHECK(Q.G.Now == State::Title && Q.Pages.Focused() == Other, "one tap only chooses"); CHECK(Tap("go") && Q.G.Now == State::Running && Q.G.Id == (Other == "level:1" ? LevelSea : LevelDead), "the button does not run the chosen level");
	}
	{	// the village: embers light it, fires make Pip grow, and the great one waits for the Hydra
		Player Q; Q.Pages.bKeys = Q.Pages.bDesktop = true; Q.Pages.Chosen.bStory = true; auto Go = [&Q](float S) { while (S > 0.f) { Q.Step(1 / 60.f); S -= 1 / 60.f; } }; Prefs& C = Q.Pages.Chosen; CHECK(C.FiresLit() == 0 && C.PipStage() == 0, "it starts dark");
		AutoPilot A(Road::Ocean); Q.G.Begin(LevelTheft, false); while (Q.G.Now == State::Running && Q.Time < 400.f) { A.Drive(Q.G, 1 / 60.f); Q.Step(1 / 60.f, false); } CHECK(Q.G.Now == State::Won, "lost the theft"); const int Home = Q.G.Tally.Embers; CHECK(C.Carried == Home && Home > 20, "%d embers carried, %d caught", C.Carried, Home); CHECK(C.IsLit(0) == (Home >= Prefs::FireAt(0)), "Niko's window"); CHECK(!C.IsLit(Prefs::GreatFire), "the great fire burns too soon");
		Q.G.ToTitle(); C.Carried = 205; Q.Pages.Show(Page::Village); Go(5.f); CHECK(Q.Pages.Focused() == "onward", "the village starts on %s", Q.Pages.Focused().c_str()); Q.Pages.Navigate(Q.G, Swipe::Up); Go(.1f); Q.Pages.Navigate(Q.G, Swipe::Up); Go(.1f); CHECK(Q.Pages.Focused().rfind("fire:", 0) == 0, "no way to the fires (on %s)", Q.Pages.Focused().c_str()); Q.Pages.Confirm(Q.G); Go(.1f); CHECK(Q.G.PipStage == 2, "Pip is %d", Q.G.PipStage); Q.Pages.Back(Q.G); CHECK(Q.Pages.Open == Page::None && C.Seen == C.Fires() && C.FiresLit() == 3, "what was seen is not kept");
		for (const auto& W : { std::make_pair("again", LevelTheft), std::make_pair("onward", LevelSea) })
		{	// from the village: the same chapter once more, or on with the story
			Q.G.ToTitle(); Q.Pages.Show(Page::Village); Go(.3f); int Ways = 0; for (const Hud::Button& B : Q.Pages.Laid()) Ways += B.Id == "again" || B.Id == "onward" || B.Id == "back"; CHECK(Ways == 3, "%d ways out of the village", Ways); for (const Hud::Button& B : Q.Pages.Laid()) if (B.Id == W.first) { const float X = B.X + B.W / 2, Y = B.Y + B.H / 2; Q.Pages.PointerDown(Q.G, X, Y); Q.Pages.PointerUp(Q.G, X, Y); break; } CHECK(Q.G.Now == State::Running && Q.G.Id == W.second && C.Last == W.second && Q.Pages.Open == Page::None, "%s does not run chapter %d", W.first, W.second);
		}
		{ Prefs K; K.Read(C.Write()); CHECK(K.Last == C.Last, "the last chapter is not kept"); } C.Seen = 0;
		int Was = 0; for (int N = 0; N < 3000; N += 5) { C.Carried = N; CHECK(C.PipStage() >= Was && C.PipStage() <= 4, "Pip shrinks"); Was = C.PipStage(); } CHECK(Was == 4, "Pip never grows up"); C.Enter(LevelHydra, 130000, 3); CHECK(C.FiresLit() == Prefs::FireCount, "all lit"); Prefs Old; Old.Read(C.Write()); CHECK(Old.Carried == C.Carried && Old.Seen == C.Seen, "the village is not read back"); Prefs Before; Before.Read("p0_0 50000\nf0_0 3\np0_1 40000\n"); CHECK(Before.Carried == 90, "old runs count: %d", Before.Carried);
	}
	P.Pages.Show(Page::Village); Wait(2.f); Tidy("the village"); P.Pages.Show(Page::None); Wait(.1f);
	P.Pages.Chosen.Enter(LevelDead, 999999999, 3); P.Pages.Show(Page::Scores); Wait(.1f); Tidy("the scores"); for (int i = 0; i < LevelCount; ++i) { P.Pages.Navigate(P.G, Swipe::Right); Wait(.1f); CHECK(P.Pages.Focused() == "row:board", "the board lost the arrows to %s", P.Pages.Focused().c_str()); } P.Pages.Back(P.G); CHECK(P.Pages.Open == Page::None, "back from the scores");
	{ Prefs S; for (int i = 0; i < 14; ++i) S.Enter(LevelSea, 1000 + 137 * ((i * 5) % 14), i % 4); for (size_t i = 1; i < 10; ++i) CHECK(S.Board[1][i].Points < S.Board[1][i - 1].Points && S.Board[1][i].Points > 0, "the board is out of order"); CHECK(S.Enter(LevelSea, 5, 1) == -1 && S.Enter(LevelSea, 99999, 2) == 0, "places"); Prefs T; T.Read(S.Write()); for (size_t i = 0; i < 10; ++i) CHECK(T.Board[1][i].Points == S.Board[1][i].Points && T.Board[1][i].Flames == S.Board[1][i].Flames, "the board is not read back"); Prefs Old; Old.Read("music 7\nlearned 1\nembers 146\nflames 2\n"); CHECK(Old.BestEmbers == 146 && Old.IsOpen(LevelHydra), "someone who won before has lost the Hydra"); }
	Prefs A; A.Music = 3; A.bEasy = true; A.bLearned = true; A.BestEmbers = 1234; Prefs B; B.Read(A.Write()); CHECK(B.Music == 3 && B.bEasy && B.bLearned && B.BestEmbers == 1234 && B.Sound == A.Sound, "settings are not read back"); B.Read("music 99\nsound x\n"); CHECK(B.Music == 10 && B.Sound == A.Sound, "a damaged file");
}

static void Lanes()
{
	Player P; P.G.Begin(LevelTheft, false, 20.f); for (int i = 0; i < 30; ++i) P.Step(1 / 60.f, false); const float From = P.G.X.x; P.G.OnSwipe(Swipe::Right); float T = 0.f, High = 0.f, Fast = 0.f; while (std::fabs(P.G.X.x - From - Course::LaneWidth) > .12f && T < 1.f) { P.Step(1 / 60.f, false); T += 1 / 60.f; High = std::max(High, P.G.Hero().Body.At[0].y); Fast = std::max(Fast, std::fabs(P.G.X.v)); }
	std::printf("lane change: %.2f s, hips up to %.2f m\n", static_cast<double>(T), static_cast<double>(High)); CHECK(T > .12f && T < .5f, "%.2f s", static_cast<double>(T));
}

static void Scenery()
{
	std::ifstream F("Content/LastTorch/Data/Scenery.txt"); std::string L; int N = 0, Bad = 0; const std::set<std::string> Over = { "Bridge", "Coral", "GateOcean", "GateUnderworld", "Beacon", "Colossus" };
	while (std::getline(F, L))
	{
		std::istringstream I(L); std::string K; float V[7]; I >> K; for (float& X : V) I >> X; ++N; if (Over.count(K)) continue;
		for (Road R : { Road::Cliffs, Road::Ocean, Road::Underworld, Road::Causeway }) for (float S = 0.f; S < Course::Length(R); S += 2.f) { const Spot Q = Course::On(R, S); if (std::fabs(Q.Pos.x - V[0]) + std::fabs(Q.Pos.z - V[2]) > 12.f) continue; const Vec3 D = Vec3(V[0], V[1], V[2]) - Q.Pos; if (std::fabs(Dot(D, Q.Right)) < Course::HalfRoad && std::fabs(Dot(D, Q.Ahead)) < 1.5f && std::fabs(D.y) < 4.f) { if (Bad++ < 5) std::printf("  %s\n", L.c_str()); break; } }
	}
	CHECK(N > 5000, "%d pieces", N); CHECK(Bad == 0, "%d pieces stand in the road", Bad);
	{ std::ifstream T("Content/LastTorch/Data/Scenery.txt"); std::string W; size_t K = 0; Game G; while (T >> W) { float Q[7]; for (float& V : Q) T >> V; if (W != "Temple") continue; CHECK(K < G.Temples.size() && std::fabs(G.Temples[K].P.x - Q[0]) < .02f && std::fabs(G.Temples[K].P.z - Q[2]) < .02f && std::fabs(G.Temples[K].Size - Q[6]) < .002f, "temple %zu is not where the world has it: write TorchTemples.inl again", K); ++K; } CHECK(K == G.Temples.size() && K > 10, "%zu temples in the world, %zu in the game", K, G.Temples.size()); }
}

static void Soak(int From, int To)
{
	for (int Seed = From; Seed <= To; ++Seed)
	{
		Player P; Random R(static_cast<uint64_t>(Seed)); AutoPilot A(Seed % 2 ? Road::Ocean : Road::Underworld); int Falls = 0, Frames = 0, Hits = 0;
		for (int L = LevelTheft; L >= 0; L = P.G.Next())
		{
			P.G.Begin(L); P.Time = 0.f; while (P.G.Now != State::Won && P.Time < 520.f) { const float Dt = R.Value() < .02f ? R.Range(.02f, .1f) : 1 / 60.f; if (R.Value() < .985f) A.Drive(P.G, Dt); else P.G.OnSwipe(static_cast<Swipe>(1 + R.Index(4))); P.Step(Dt, ++Frames % 11 == 0); if (P.G.Now == State::Fallen && P.G.StateFor > 1.f) { ++Falls; P.G.Retry(); } }
			Hits += P.G.Tally.Hits; CHECK(P.G.Now == State::Won, "seed %d never finished %s", Seed, Level(L).Name); if (P.G.Now != State::Won) return;
		}
		std::printf("soak %d: %s after %.0f s, %d falls, %d hits\n", Seed, P.G.Now == State::Won ? "won" : "not finished", static_cast<double>(P.Time), Falls, Hits);
	}
}

/// Roads that change: the same number gives the same road, another number another road, and every one of them can be run without a scratch.
static void Woven(int From, int To)
{
	int Hits = 0, Events[3] = { 0, 0, 0 }; long long Least = 1LL << 60, Most = 0; for (int Seed = From; Seed <= To; ++Seed) for (int L : { LevelTheft, LevelSea, LevelDead })
	{
		Game G; G.Seed = static_cast<uint64_t>(Seed); AutoPilot A(Seed % 2 ? Road::Ocean : Road::Underworld); G.Begin(L); { Game H; H.Seed = G.Seed; H.Begin(L); bool bSame = H.Items.size() == G.Items.size(); for (size_t i = 0; bSame && i < H.Items.size(); ++i) bSame = H.Items[i].S == G.Items[i].S && H.Items[i].X == G.Items[i].X && H.Items[i].What == G.Items[i].What; CHECK(bSame, "seed %d gives two roads", Seed); H.Seed += 1; H.Begin(L); CHECK(H.Items.size() != G.Items.size() || !std::equal(H.Items.begin(), H.Items.end(), G.Items.begin(), [](const Item& X, const Item& Y) { return X.S == Y.S && X.X == Y.X; }), "seeds %d and %d give one road", Seed, Seed + 1); }
		for (const auto& U : G.Surprises) ++Events[U.Big[0] == 'E' ? 0 : U.Big[0] == 'T' ? 1 : 2]; float T = 0.f, HitAt = 0.f; while (G.Now == State::Running && T < 260.f) { A.Drive(G, 1 / 60.f); const int Was = G.Tally.Hits; G.Tick(1 / 60.f); G.TakeEvents(); if (G.Tally.Hits > Was) HitAt = G.S; T += 1 / 60.f; }
		CHECK(G.Now == State::Won, "seed %d: %s was not finished", Seed, Level(L).Name); CHECK(G.Tally.Hits == 0, "seed %d: %d hits in %s, the last at S %.0f", Seed, G.Tally.Hits, Level(L).Name, static_cast<double>(HitAt)); Hits += G.Tally.Hits; Least = std::min(Least, G.Tally.Total()); Most = std::max(Most, G.Tally.Total());
	}
	CHECK(Events[0] && Events[1] && Events[2], "surprises: %d %d %d", Events[0], Events[1], Events[2]); std::printf("woven %d to %d: %d hits, %s to %s points, surprises %d rain %d fury %d gift\n", From, To, Hits, std::to_string(Least).c_str(), std::to_string(Most).c_str(), Events[0], Events[1], Events[2]);
}

/// Today's run: offered once the first chapter is done, one road a day, and days in a row are counted right.
static void Daily()
{
	Player P; auto Go = [&P](float S) { for (int i = 0; i < static_cast<int>(S * 60.f); ++i) P.Step(1 / 60.f, true); }; auto Tap = [&P](const char* Id) { for (const Hud::Button& B : P.Pages.Laid()) if (B.Id == Id) { const float X = B.X + B.W * .5f, Y = B.Y + B.H * .5f; P.Pages.PointerDown(P.G, X, Y); P.Pages.PointerUp(P.G, X, Y); return true; } return false; };
	P.Pages.Today = 20270130; P.G.ToTitle(); Go(1.f); CHECK(!Tap("daily"), "today's run before the first chapter is done"); P.Pages.Chosen.Enter(LevelTheft, 1000, 1); size_t Road_ = 0; uint64_t Was = 0;
	const int Days[6][2] = { { 20270130, 1 }, { 20270130, 1 }, { 20270131, 2 }, { 20270201, 3 }, { 20270203, 1 }, { 20280101, 1 } };
	for (const auto& D : Days)
	{
		P.Pages.Today = D[0]; P.G.ToTitle(); Go(1.f); CHECK(Tap("daily") && P.G.Now == State::Running && P.Pages.bDaily, "today's run did not start"); CHECK(P.G.Seed == static_cast<uint64_t>(D[0]), "a road from another day"); if (Was == P.G.Seed) CHECK(Road_ == P.G.Items.size(), "one day, two roads"); Was = P.G.Seed; Road_ = P.G.Items.size();
		AutoPilot A(P.G.Branch); for (int i = 0; i < 60 * 260 && P.G.Now == State::Running; ++i) { A.Drive(P.G, 1 / 60.f); P.Step(1 / 60.f, i % 9 == 0); } Go(3.f); CHECK(P.G.Now == State::Won && P.Pages.Chosen.Streak == D[1] && P.Pages.Chosen.Day == D[0], "%d: %d days in a row, not %d", D[0], P.Pages.Chosen.Streak, D[1]); CHECK(P.Pages.Chosen.DayBest == P.G.Tally.Total(), "%d: best today %d, this run %d", D[0], P.Pages.Chosen.DayBest, static_cast<int>(P.G.Tally.Total()));
	}
	Prefs Q; Q.Read(P.Pages.Chosen.Write()); CHECK(Q.Streak == 1 && Q.Day == 20280101 && Q.DayBest == P.Pages.Chosen.DayBest, "today is not remembered"); CHECK(Tap("restart") && P.Pages.bDaily && P.G.Seed == 20280101u, "again is another road"); P.G.ToTitle(); P.Pages.Show(Page::Map); Go(1.f); CHECK(Tap("go") && !P.Pages.bDaily && P.G.Seed != 20280101u, "the map starts today's run"); std::printf("today's run: counted right\n");
}

/// Where the eye and the runner go, for Tools/check_world.py
static void PrintPath(Road B)
{
	Game G; G.Journey(false); AutoPilot A(B); for (int i = 0; i < 60 * 620 && !(G.Now == State::Won && G.StateFor > 10.6f && G.IsHome()) && G.Now != State::Fallen; ++i) { A.Drive(G, 1 / 60.f); G.Tick(1 / 60.f); G.TakeEvents(); const Vec3 E = G.Camera().Pos; const Spot U = G.Under(); if (i % 3 == 0) std::printf("%.2f %.3f %.3f %.3f %.3f %.3f %.3f %.4f %.4f\n", static_cast<double>(G.S), static_cast<double>(E.x), static_cast<double>(E.y), static_cast<double>(E.z), static_cast<double>(U.Pos.x), static_cast<double>(U.Pos.y), static_cast<double>(U.Pos.z), static_cast<double>(U.Right.x), static_cast<double>(U.Right.z)); }
}

int main(int N, char** V)
{
	if (N == 3 && !std::strcmp(V[1], "path")) { PrintPath(std::strcmp(V[2], "ocean") ? Road::Underworld : Road::Ocean); return 0; }
	{ std::ifstream F("Tools/advances.txt"); int f, c, M = 0; float w; while (F >> f >> c >> w) { Wide[static_cast<size_t>(f)][static_cast<size_t>(c)] = w; ++M; } CHECK(M > 150, "letter widths are missing"); }
	if (N == 4 && !std::strcmp(V[1], "soak")) Soak(std::atoi(V[2]), std::atoi(V[3]));
	else if (N == 2 && !std::strcmp(V[1], "daily")) Daily();
	else if (N == 4 && !std::strcmp(V[1], "woven")) Woven(std::atoi(V[2]), std::atoi(V[3]));
	else if (N == 2 && !std::strcmp(V[1], "ocean")) { WholeRun(Road::Ocean, 1 / 60.f); WholeRun(Road::Ocean, 1 / 30.f); WholeRun(Road::Ocean, 1 / 60.f, true); }
	else if (N == 2 && !std::strcmp(V[1], "underworld")) { WholeRun(Road::Underworld, 1 / 60.f); WholeRun(Road::Underworld, 1 / 120.f); WholeRun(Road::Underworld, 1 / 60.f, true); }
	else { Roads(); Mixing(); Falls(); Pausing(); Lessons(); Menus(); Lanes(); Scenery(); }
	std::printf("%d checks, %d failed\n", Ran, Failed); return Failed ? 1 : 0;
}
