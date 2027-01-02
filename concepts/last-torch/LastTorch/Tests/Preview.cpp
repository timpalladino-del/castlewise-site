// Plays the game by itself and writes what is on screen at chosen moments, so Blender can draw the same picture without Unreal.
//   preview <out folder> <ocean|underworld> <seconds> [<seconds> ...]
#include "Sim/TorchAutoPilot.h"
#include "Sim/TorchFx.h"
#include "Sim/TorchHud.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
using namespace Torch;
static void Write(FILE* F, const DrawList& D)
{
	for (const DrawCmd& K : D) { if (K.bText) std::fprintf(F, "T %f %f %d %f %f %f %f %f %f %f %f %f %s\n", K.x, K.y, static_cast<int>(K.Style.Face), K.Style.Size, K.Style.Fill.r, K.Style.Fill.g, K.Style.Fill.b, K.Style.Fill.a, K.Style.Outline, K.Style.Edge.r, K.Style.Edge.g, K.Style.Edge.b, K.Text.c_str()); else if (!K.Pic.empty()) for (size_t v = 0; v + 5 < K.Verts.size(); v += 6) { const Vertex &a = K.Verts[v], &b = K.Verts[v + 1], &d = K.Verts[v + 2], &e = K.Verts[v + 5]; std::fprintf(F, "P %s %.1f %.1f %.1f %.1f %.5f %.5f %.5f %.5f", K.Pic.c_str(), a.x, a.y, d.x, d.y, a.u, a.v, d.u, d.v); for (const Vertex* W : { &a, &b, &d, &e }) std::fprintf(F, " %.3f %.3f %.3f %.3f", W->C.r, W->C.g, W->C.b, W->C.a); std::fprintf(F, "\n"); }
		else for (size_t v = 0; v + 2 < K.Verts.size(); v += 3) { std::fprintf(F, "V"); for (size_t k = 0; k < 3; ++k) { const Vertex& W = K.Verts[v + k]; std::fprintf(F, " %.1f %.1f %.3f %.3f %.3f %.3f", W.x, W.y, W.C.r, W.C.g, W.C.b, W.C.a); } std::fprintf(F, "\n"); } }
}
int main(int N, char** V)
{
	Game G; const float FromS = std::getenv("FROM") ? static_cast<float>(std::atof(std::getenv("FROM"))) : 0.f; AutoPilot A(!std::strcmp(V[2], "ocean") ? Road::Ocean : Road::Underworld); if (std::strcmp(V[2], "ocean")) G.Branch = Road::Underworld; if (std::getenv("LEVEL")) G.Begin(std::atoi(std::getenv("LEVEL"))); else G.Journey(false, FromS); float T = 0.f; Effects Fx; Hud Pages; std::array<std::array<float, 128>, 2> Wide{};
	if (const char* W = std::getenv("ADVANCES")) if (FILE* F = std::fopen(W, "r")) { int f, c; float w; while (std::fscanf(F, "%d %d %f", &f, &c, &w) == 3) Wide[static_cast<size_t>(f)][static_cast<size_t>(c)] = w; std::fclose(F); }
	Pages.Measure = [&Wide](const std::string& S, Font F, float Size) { float X = 0.f; for (char c : S) X += Wide[static_cast<size_t>(F)][static_cast<size_t>(c) & 127u]; return X * Size; };
	auto Step = [&]() { A.Drive(G, 1 / 60.f); G.Tick(1 / 60.f); const std::vector<Event> E = G.TakeEvents(); Fx.Tick(G, E, 1 / 60.f); Pages.Tick(G, E, 1 / 60.f); T += 1 / 60.f; };
	const std::string Mode = V[2]; Pages.bKeys = std::getenv("TOUCH") == nullptr; Pages.bDesktop = Pages.bKeys; if (Mode == "title") { G.ToTitle(); }
	if (Mode == "learn") G.Begin(LevelTheft, true);
	if (Mode == "pages")
	{	// one picture of every page, straight onto a plain background
		auto Save = [&](const char* Name) { for (int i = 0; i < 3; ++i) { DrawList D0; Pages.Draw(G, Canvas{}, D0); } Canvas C0; DrawList D; Pages.Draw(G, C0, D); char P[300]; std::snprintf(P, sizeof P, "%s/%s.hud", V[1], Name); FILE* F = std::fopen(P, "w"); Write(F, D); std::fclose(F); };
		auto Wait = [&](float S) { const float To = T + S; while (T < To) { if (G.Now == State::Running) A.Drive(G, 1 / 60.f); G.Tick(1 / 60.f); const std::vector<Event> E = G.TakeEvents(); Pages.Tick(G, E, 1 / 60.f); T += 1 / 60.f; } };
		auto Do = [&](const char* Id) { for (const Hud::Button& B : Pages.Laid()) if (B.Id == Id) { const float X = B.X + B.W * .5f, Y = B.Y + B.H * .5f; Pages.PointerDown(G, X, Y); Pages.PointerUp(G, X, Y); return; } std::printf("no button %s\n", Id); };
		auto Look = [&]() { DrawList D0; Pages.Draw(G, Canvas{}, D0); };
		G.ToTitle(); Wait(2.f); Save("01_title"); Pages.Show(Page::Story); Wait(12.f); Save("02_story"); Pages.Show(Page::Lesson); Wait(1.f); Save("03_lesson"); Pages.Show(Page::Moves); Wait(1.f); Save("04_moves"); Pages.Show(Page::HowTo); Wait(1.f); Save("05_howto"); Pages.Show(Page::Map); Wait(1.f); Save("06_map_first");
		Pages.Show(Page::None); G.Begin(LevelTheft, true); while (!G.IsAsking()) Wait(.02f); Wait(.8f); Save("07_lesson_left"); while (G.Now == State::Running) Wait(.1f); Wait(3.f); Save("08_ready"); Do("next"); Wait(2.2f); Save("09_chapter"); while (G.S < 300.f) Wait(.1f); Save("10_run"); while (G.ForkShown() < 1.f) Wait(.1f); Wait(.6f); Save("11_fork"); while (G.Now == State::Running) Wait(.1f); Wait(4.5f); Save("12_done"); Do("next"); while (G.Now == State::Running) Wait(.1f); Wait(4.5f); Look(); Do("next"); while (G.Foe().Now != Battle::Phase::Fight) Wait(.05f); Wait(1.f); Save("13_hydra"); G.Pause(); Wait(.5f); Save("14_pause"); G.Resume(); G.Ready = 0.f; while (G.Now != State::Won || G.Dawn < 1.f || !G.IsHome()) Wait(.1f); Wait(6.f); Save("15_won"); G.ToTitle(); Pages.Show(Page::Scores); Wait(.5f); Save("16_scores"); Do("back"); Pages.Show(Page::Map); Wait(.5f); Save("17_map");
		Pages.Show(Page::None); G.Begin(LevelTheft, false, 20.f); G.Hurt(2.f, false); Wait(2.5f); Save("18_fallen"); Pages.Today = 20270103; Pages.Chosen.Day = 20270102; Pages.Chosen.Streak = 4; G.ToTitle(); Pages.Show(Page::None); Wait(2.f); Save("19_today"); Do("daily"); Wait(.5f); while (G.Now == State::Running) Wait(.1f); Wait(4.5f); Save("20_today_done"); G.ToTitle(); Pages.Show(Page::None); Wait(.5f); Pages.Chosen.Seen = 0; Pages.Chosen.Carried = 125; Pages.Chosen.BestFlames = 0; Pages.Show(Page::Village); Wait(1.6f); Save("21_village_new"); Pages.Chosen.Carried = 700; Pages.Show(Page::None); Pages.Show(Page::Village); Wait(3.f); Save("22_village"); Pages.Chosen.Carried = 900; Pages.Chosen.BestFlames = 3; Pages.Show(Page::None); Pages.Show(Page::Village); Wait(14.f); Save("23_village_full"); Pages.Chosen.Carried = 0; Pages.Chosen.BestFlames = 0; for (auto& L : Pages.Chosen.Board) L = {}; Pages.Show(Page::None); Pages.Show(Page::Village); Wait(3.f); Save("24_village_dark"); return 0;
	}
	for (int i = 3; i < N; ++i)
	{
		const float To = static_cast<float>(std::atof(V[i])); while (T < To) Step();
		char Name[300]; std::snprintf(Name, sizeof Name, "%s/f%06.2f.txt", V[1], static_cast<double>(To)); FILE* F = std::fopen(Name, "w"); if (!F) return 1;
		auto P = [F](const char* K, const Vec3& P_) { std::fprintf(F, "%s %f %f %f\n", K, P_.x, P_.y, P_.z); };
		auto Q = [F](const Quat& q, const Vec3& p) { std::fprintf(F, " %f %f %f %f %f %f %f", q.x, q.y, q.z, q.w, p.x, p.y, p.z); };
		const CameraView& C = G.Camera(); P("cam", C.Pos); P("look", C.LookAt); std::fprintf(F, "fov %f\nroll %f\nnote %.1fs S=%.0f phase=%d %s\n", C.FovY, C.Roll, T, G.S, static_cast<int>(G.Foe().Now), G.Told.IsOn() ? G.Told.Big.c_str() : "");
		const Mood M = G.Light(); P("sun", M.SunTo); std::fprintf(F, "suncol %f %f %f %f\nhaze %f %f %f %f\nstorm %f\nwake %f\n", M.Sun.r, M.Sun.g, M.Sun.b, M.SunPower, M.Haze.r, M.Haze.g, M.Haze.b, M.HazeThick, M.Storm, M.Wake); P("heroat", G.Hero().Frame.Local(G.X.x, G.Y));
		const Quat H = G.Hero().Frame.Turn(); std::fprintf(F, "hero"); for (size_t j = 0; j < JointCount; ++j) Q(H * G.Hero().Body.Turn[j], G.Hero().Frame.Pos + H.Rotate(G.Hero().Body.At[j])); std::fprintf(F, "\n");
		std::fprintf(F, "torch"); Q(H * Quat::FromTo(Vec3(0.f, 1.f, 0.f), G.Hero().Hold.Up), G.Hero().Frame.Pos + H.Rotate(G.Hero().Hold.Grip)); std::fprintf(F, "\n");
		std::vector<Prop> Loose = G.Props(); Fx.Props(Loose); for (const Prop& W : Loose) { std::fprintf(F, "prop %s %f", W.Mesh, W.Size); Q(W.Turn, W.P); std::fprintf(F, "\n"); }
		std::fprintf(F, "griffin %f", G.Griffin().Size); for (size_t j = 0; j < GriffinJoints; ++j) Q(G.Griffin().Bone[j], G.Griffin().At[j]); std::fprintf(F, "\n");
		if (G.Id == LevelNight && G.Giant.bShown) { std::fprintf(F, "heat %f %f\ntalos", G.Giant.Heat, G.Giant.Kind_); for (size_t j = 0; j < GiantJoints; ++j) Q(G.Giant.Turn[j], G.Giant.At[j]); std::fprintf(F, "\n"); }
		for (const HydraHead& D : G.Boss.Heads) if (D.bShown) { std::fprintf(F, "hydra"); for (size_t j = 0; j < HydraJoints; ++j) { Q(D.Turn[j], D.At[j]); std::fprintf(F, " %f", D.Size[j]); } std::fprintf(F, "\n"); }
		for (const Item& I : G.Items) if (G.IsShown(I) && !I.bBroken && I.By == Magic::None) { const Spot S = G.SpotOf(I); if (I.Roll > 0.f) { std::fprintf(F, "prop SM_Roller 1"); Q(S.Turn() * Quat::Axis(Vec3(1.f, 0.f, 0.f), -I.Rolled / 1.03f), S.Local(I.X, 1.02f)); std::fprintf(F, "\n"); continue; } std::fprintf(F, "item %d %d %d", static_cast<int>(I.What), static_cast<int>(I.On), I.Lanes); Q(S.Turn(), S.Local(I.X, I.Y)); std::fprintf(F, "\n"); }
		if (G.Foe().Fire.bOn) { const Spot S = Course::Where(G.Foe().Fire.S, G.Branch); std::fprintf(F, "fire %d", G.Foe().Fire.bHigh); Q(S.Turn(), S.Pos); std::fprintf(F, "\n"); }
		for (float s = G.S - 12.f; s < G.S + 200.f; s += 3.f) { const Spot S = Course::Where(s, G.Branch); std::fprintf(F, "road"); Q(S.Turn(), S.Pos); std::fprintf(F, "\n"); }
		FxLayer L; Fx.Build(G, L); for (const auto* Set : { &L.Glow, &L.Dust, &L.Flame }) { std::fprintf(F, "%s %zu", Set == &L.Glow ? "glow" : Set == &L.Dust ? "dust" : "flame", Set->size()); for (const FxVertex& W : *Set) std::fprintf(F, " %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f", W.P.x, W.P.y, W.P.z, W.C.r, W.C.g, W.C.b, W.C.a, W.U, W.V); std::fprintf(F, "\n"); }
		for (const Brazier& B : G.Braziers) if (std::fabs(B.S - G.S) < (G.IsHome() ? 600.f : 200.f) && (B.On == Course::At(B.S, G.Branch))) { const Spot S = Course::On(B.On, B.S - Course::StartOf(B.On)); std::fprintf(F, "brazier"); Q(S.Turn(), S.Local(B.X, 0.f)); std::fprintf(F, "\n"); }
		std::fclose(F);
		Canvas C0; C0.H = 1920.f; DrawList D; Pages.Draw(G, C0, D); std::snprintf(Name, sizeof Name, "%s/f%06.2f.hud", V[1], static_cast<double>(To)); F = std::fopen(Name, "w");
		Write(F, D);
		std::fclose(F);
	}
}
