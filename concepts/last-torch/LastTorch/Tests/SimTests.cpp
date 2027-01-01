// Tests of the game core. Run by Tools/check.sh:  tests            everything short
//                                                  tests soak A B   whole runs with random swipes, seeds A to B
#include "Sim/TorchAutoPilot.h"
#include "Sim/TorchFx.h"
#include "Sim/TorchHud.h"
#include "Sim/TorchSynth.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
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
	Game G; Effects Fx; Hud Pages; std::set<std::string> Sounds; std::vector<std::string> Told; float Time = 0.f, Fastest = 0.f; Vec3 LastEye, LastHer; bool bFirst = true; float EyeJump = 0.f, HerJump = 0.f; size_t MostFx = 0; int HitsBefore = 0, Strikes = 0;
	Player() { Pages.Measure = [](const std::string& S, Font F, float Size) { float X = 0.f; for (char c : S) X += Wide[static_cast<size_t>(F)][static_cast<size_t>(c) & 127u]; return X * Size; }; }
	void Step(float Dt, bool bDraw = true)
	{
		G.Tick(Dt); Time += Dt; const std::vector<Event> E = G.TakeEvents(); for (const Event& V : E) { if (V.Type == EventType::Sound) Sounds.insert(V.Text); if (V.Type == EventType::Burst && V.Text == "crash" && G.Boss.IsOn() && !G.Boss.IsFinishing() && G.Tally.Hits == HitsBefore && (V.Pos - G.Under().Pos).Length() < 7.f) { ++Strikes; CHECK(std::fabs(Dot(V.Pos - G.Under().Pos, G.Under().Right) - G.X.x) > 1.9f, "a head falls on her although she is in a safe lane (%.2f m)", static_cast<double>(std::fabs(Dot(V.Pos - G.Under().Pos, G.Under().Right) - G.X.x))); } }
		HitsBefore = G.Tally.Hits; Fx.Tick(G, E, Dt); Pages.Tick(G, E, Dt);
		if (G.Told.IsOn() && (Told.empty() || Told.back() != G.Told.Big)) Told.push_back(G.Told.Big);
		const Vec3 Eye = G.Camera().Pos, Her = G.Hero().Frame.Pos + G.Hero().Frame.Turn().Rotate(G.Hero().Body.At[0]); if (!bFirst) { EyeJump = std::max(EyeJump, (Eye - LastEye).Length() / Dt); HerJump = std::max(HerJump, (Her - LastHer).Length() / Dt); } LastEye = Eye; LastHer = Her; bFirst = false; Fastest = std::max(Fastest, G.Speed());
		if (!Sane(Eye) || !Sane(Her) || !(G.Camera().FovY > 20.f && G.Camera().FovY < 120.f)) { CHECK(false, "a number ran away at %.1f s", static_cast<double>(Time)); std::exit(1); }
		for (const HydraHead& H : G.Boss.Heads) if (H.bShown) for (const Vec3& P : H.At) if (!Sane(P)) { CHECK(false, "the Hydra ran away"); std::exit(1); }
		if (!bDraw) return; FxLayer L; Fx.Build(G, L); MostFx = std::max(MostFx, L.Glow.size() + L.Dust.size()); for (const auto* S : { &L.Glow, &L.Dust }) { if (S->size() % 3) CHECK(false, "half a triangle"); for (const FxVertex& V : *S) if (!Sane(V.P) || !std::isfinite(V.C.a)) { CHECK(false, "an effect ran away"); std::exit(1); } }
		DrawList D; for (const Canvas& C : { Canvas{}, Canvas{ 1080.f, 2340.f, 130.f, 90.f } }) { D.clear(); Pages.Draw(G, C, D); for (const DrawCmd& K : D) if (K.bText && K.Style.Fill.a > .9f && !(G.ForkShown() > 0.f && G.ForkShown() < 1.f)) { const float W = Pages.Measure(K.Text, K.Style.Face, K.Style.Size); if (K.x - W / 2 < -40.f || K.x + W / 2 > C.W + 40.f || K.y < -160.f || K.y > C.H + 160.f) { CHECK(false, "'%s' leaves the screen (%.0f, %.0f, %.0f wide)", K.Text.c_str(), static_cast<double>(K.x), static_cast<double>(K.y), static_cast<double>(W)); std::exit(1); } } }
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

static void WholeRun(Road B, float Dt)
{
	Player P; P.G.Begin(); AutoPilot A(B); int Frames = 0; while (P.G.Now != State::Won && P.G.Now != State::Fallen && P.Time < 220.f) { A.Drive(P.G, Dt); P.Step(Dt, ++Frames % 7 == 0); }
	const char* N = B == Road::Ocean ? "ocean" : "underworld"; std::printf("%s at %.0f fps: %.1f s, %d embers, %d hits, flame %.2f, camera up to %.0f m/s, hero up to %.0f m/s, %zu effect corners\n", N, static_cast<double>(1.f / Dt), static_cast<double>(P.Time), P.G.Tally.Embers, P.G.Tally.Hits, static_cast<double>(P.G.Flame), static_cast<double>(P.EyeJump), static_cast<double>(P.HerJump), P.MostFx);
	CHECK(P.G.Now == State::Won, "%s was not won", N); CHECK(P.G.Tally.Hits == 0, "%d hits", P.G.Tally.Hits); CHECK(P.G.Boss.HeadsLeft() == 0, "heads left"); CHECK(P.EyeJump < 75.f, "the camera jumps: %.0f m/s", static_cast<double>(P.EyeJump)); CHECK(P.HerJump < 75.f, "she jumps: %.0f m/s", static_cast<double>(P.HerJump)); CHECK(P.MostFx < 40000, "%zu", P.MostFx);
	CHECK(P.Strikes >= 5, "only %d strikes were watched", P.Strikes); CHECK(P.Told.size() > 12, "only %zu directions", P.Told.size());
	std::set<std::string> Have; for (const SoundClip& C : MakeSounds()) { Have.insert(C.Id); CHECK(C.Samples.size() > 1000, "%s is empty", C.Id); } for (const std::string& S : P.Sounds) CHECK(Have.count(S), "no sound called %s", S.c_str());
	for (int i = 0; i < 640; ++i)
	{
		P.Step(1 / 60.f); if (!P.G.IsHome() || P.G.StateFor < .5f) continue;      // she must be seen on the steps of the beacon, not in them or behind a column
		const Vec3 Feet = P.G.Under().Pos, Eye = P.G.Camera().Pos, Chest = Feet + Vec3(0.f, 1.1f, 0.f), Mid = P.G.World(0.f, 0.f, Course::BeaconAt) ; CHECK(Feet.y - Course::Where(P.G.S, B).Pos.y > 1.75f, "she stands in the steps");
		for (int c = 0; c < 8; ++c) { const float A = 6.2831853f * (static_cast<float>(c) + .5f) / 8.f; const Vec3 Col = Mid + Vec3(7.45f * std::sin(A), 0.f, 7.45f * std::cos(A)); float Near = 99.f; for (int k = 0; k <= 40; ++k) { const Vec3 Q = Lerp(Eye, Chest, static_cast<float>(k) / 40.f); Near = std::min(Near, std::hypot(Q.x - Col.x, Q.z - Col.z)); } CHECK(Near > .9f, "a column hides her in the last scene (%.2f m)", static_cast<double>(Near)); }
		const Vec3 Ahead = Unit(P.G.Camera().LookAt - Eye), To = Unit(Chest - Eye); CHECK(Dot(Ahead, To) > .88f, "she is out of the picture in the last scene");
	}
	CHECK(P.G.Dawn > .95f, "the colour did not come back: %.2f", static_cast<double>(P.G.Dawn));
}

static void Falls() { Player P; P.G.Begin(); while (P.G.Now == State::Running && P.Time < 120.f) P.Step(1 / 60.f, false); CHECK(P.G.Now == State::Fallen, "doing nothing should end the run"); CHECK(P.Time > 8.f, "it ended after %.1f s", static_cast<double>(P.Time)); for (int i = 0; i < 90; ++i) P.Step(1 / 60.f); P.G.Retry(); CHECK(P.G.Now == State::Running && P.G.Flame > .5f, "retry"); }

static void Pausing() { Player P; P.G.Begin(); for (int i = 0; i < 200; ++i) P.Step(1 / 60.f, false); P.G.Pause(); const float S = P.G.S; for (int i = 0; i < 60; ++i) P.Step(1 / 60.f); CHECK(std::fabs(P.G.S - S) < 1e-4f, "moved while paused"); P.G.Resume(); for (int i = 0; i < 10; ++i) P.Step(1 / 60.f); CHECK(P.G.S > S, "stuck after the pause"); }

static void Lanes()
{
	Player P; P.G.Begin(20.f); for (int i = 0; i < 30; ++i) P.Step(1 / 60.f, false); const float From = P.G.X.x; P.G.OnSwipe(Swipe::Right); float T = 0.f, High = 0.f, Fast = 0.f; while (std::fabs(P.G.X.x - From - Course::LaneWidth) > .12f && T < 1.f) { P.Step(1 / 60.f, false); T += 1 / 60.f; High = std::max(High, P.G.Hero().Body.At[0].y); Fast = std::max(Fast, std::fabs(P.G.X.v)); }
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
}

static void Soak(int From, int To)
{
	for (int Seed = From; Seed <= To; ++Seed)
	{
		Player P; Random R(static_cast<uint64_t>(Seed)); AutoPilot A(Seed % 2 ? Road::Ocean : Road::Underworld); P.G.Begin(); int Falls = 0, Frames = 0;
		while (P.G.Now != State::Won && P.Time < 260.f) { const float Dt = R.Value() < .02f ? R.Range(.02f, .1f) : 1 / 60.f; if (R.Value() < .985f) A.Drive(P.G, Dt); else P.G.OnSwipe(static_cast<Swipe>(1 + R.Index(4))); P.Step(Dt, ++Frames % 11 == 0); if (P.G.Now == State::Fallen && P.G.StateFor > 1.f) { ++Falls; P.G.Retry(); } }
		std::printf("soak %d: %s after %.0f s, %d falls, %d hits\n", Seed, P.G.Now == State::Won ? "won" : "not finished", static_cast<double>(P.Time), Falls, P.G.Tally.Hits); CHECK(P.G.Now == State::Won, "seed %d never finished", Seed);
	}
}

/// Where the eye and the runner go, for Tools/check_world.py
static void PrintPath(Road B)
{
	Game G; G.Begin(); AutoPilot A(B); for (int i = 0; i < 60 * 220 && !(G.Now == State::Won && G.StateFor > 6.f && G.IsHome()) && G.Now != State::Fallen; ++i) { A.Drive(G, 1 / 60.f); G.Tick(1 / 60.f); G.TakeEvents(); const Vec3 E = G.Camera().Pos; const Spot U = G.Under(); if (i % 3 == 0) std::printf("%.2f %.3f %.3f %.3f %.3f %.3f %.3f %.4f %.4f\n", static_cast<double>(G.S), static_cast<double>(E.x), static_cast<double>(E.y), static_cast<double>(E.z), static_cast<double>(U.Pos.x), static_cast<double>(U.Pos.y), static_cast<double>(U.Pos.z), static_cast<double>(U.Right.x), static_cast<double>(U.Right.z)); }
}

int main(int N, char** V)
{
	if (N == 3 && !std::strcmp(V[1], "path")) { PrintPath(std::strcmp(V[2], "ocean") ? Road::Underworld : Road::Ocean); return 0; }
	{ std::ifstream F("Tools/advances.txt"); int f, c, M = 0; float w; while (F >> f >> c >> w) { Wide[static_cast<size_t>(f)][static_cast<size_t>(c)] = w; ++M; } CHECK(M > 150, "letter widths are missing"); }
	if (N == 4 && !std::strcmp(V[1], "soak")) Soak(std::atoi(V[2]), std::atoi(V[3]));
	else if (N == 2 && !std::strcmp(V[1], "ocean")) { WholeRun(Road::Ocean, 1 / 60.f); WholeRun(Road::Ocean, 1 / 30.f); }
	else if (N == 2 && !std::strcmp(V[1], "underworld")) { WholeRun(Road::Underworld, 1 / 60.f); WholeRun(Road::Underworld, 1 / 120.f); }
	else { Roads(); Falls(); Pausing(); Lanes(); Scenery(); }
	std::printf("%d checks, %d failed\n", Ran, Failed); return Failed ? 1 : 0;
}
