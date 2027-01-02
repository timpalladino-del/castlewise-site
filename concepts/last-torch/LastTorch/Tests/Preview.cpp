// Plays the game by itself and writes what is on screen at chosen moments, so Blender can draw the same picture without Unreal.
//   preview <out folder> <ocean|underworld> <seconds> [<seconds> ...]
#include "Sim/TorchAutoPilot.h"
#include "Sim/TorchFx.h"
#include "Sim/TorchHud.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
using namespace Torch;
int main(int N, char** V)
{
	Game G; G.Begin(); AutoPilot A(!std::strcmp(V[2], "ocean") ? Road::Ocean : Road::Underworld); float T = 0.f; Effects Fx; Hud Pages; std::array<std::array<float, 128>, 2> Wide{};
	if (const char* W = std::getenv("ADVANCES")) if (FILE* F = std::fopen(W, "r")) { int f, c; float w; while (std::fscanf(F, "%d %d %f", &f, &c, &w) == 3) Wide[static_cast<size_t>(f)][static_cast<size_t>(c)] = w; std::fclose(F); }
	Pages.Measure = [&Wide](const std::string& S, Font F, float Size) { float X = 0.f; for (char c : S) X += Wide[static_cast<size_t>(F)][static_cast<size_t>(c) & 127u]; return X * Size; };
	auto Step = [&]() { A.Drive(G, 1 / 60.f); G.Tick(1 / 60.f); const std::vector<Event> E = G.TakeEvents(); Fx.Tick(G, E, 1 / 60.f); Pages.Tick(G, E, 1 / 60.f); T += 1 / 60.f; };
	const std::string Mode = V[2]; Pages.bKeys = std::getenv("TOUCH") == nullptr; Pages.bDesktop = Pages.bKeys; if (Mode == "title") { G.ToTitle(); }
	if (Mode == "learn") G.Begin(0.f, true);
	if (Mode == "pages")
	{	// one picture of every page, straight onto a plain background
		auto Save = [&](const char* Name) { for (int i = 0; i < 3; ++i) { DrawList D0; Pages.Draw(G, Canvas{}, D0); } Canvas C0; DrawList D; Pages.Draw(G, C0, D); char P[300]; std::snprintf(P, sizeof P, "%s/%s.hud", V[1], Name); FILE* F = std::fopen(P, "w"); for (const DrawCmd& K : D) { if (K.bText) std::fprintf(F, "T %f %f %d %f %f %f %f %f %f %f %f %f %s\n", K.x, K.y, static_cast<int>(K.Style.Face), K.Style.Size, K.Style.Fill.r, K.Style.Fill.g, K.Style.Fill.b, K.Style.Fill.a, K.Style.Outline, K.Style.Edge.r, K.Style.Edge.g, K.Style.Edge.b, K.Text.c_str()); else for (size_t v = 0; v + 2 < K.Verts.size(); v += 3) { std::fprintf(F, "V"); for (size_t k = 0; k < 3; ++k) { const Vertex& W = K.Verts[v + k]; std::fprintf(F, " %.1f %.1f %.3f %.3f %.3f %.3f", W.x, W.y, W.C.r, W.C.g, W.C.b, W.C.a); } std::fprintf(F, "\n"); } } std::fclose(F); };
		auto Wait = [&](float S) { const float To = T + S; while (T < To) { if (G.Now == State::Running) A.Drive(G, 1 / 60.f); G.Tick(1 / 60.f); const std::vector<Event> E = G.TakeEvents(); Pages.Tick(G, E, 1 / 60.f); T += 1 / 60.f; } };
		G.ToTitle(); Wait(2.f); Save("01_title_first"); Pages.Show(Page::Story); Wait(8.f); Save("02_story"); Pages.Show(Page::Moves); Wait(1.f); Save("03_moves"); Pages.Show(Page::HowTo); Wait(1.f); Save("04_howto"); Pages.Show(Page::Settings); Wait(1.f); Save("05_settings"); Pages.Show(Page::None); Pages.Chosen.BestEmbers = 212; Pages.Chosen.BestFlames = 2; Pages.Chosen.bLearned = true; Save("06_title_later");
		G.Begin(0.f, true); while (!G.IsAsking()) Wait(.02f); Wait(.8f); Save("07_lesson_left"); while (G.AskBig != "YOUR TORCH IS YOUR LIFE") Wait(.1f); Wait(.8f); Save("08_lesson_torch"); while (G.AskBig != "JUMP!") Wait(.1f); Wait(.8f); Save("09_lesson_jump"); G.Pause(); Wait(.5f); Save("10_pause"); G.Resume(); G.Ready = 1.3f; Save("11_ready"); G.Ready = 0.f; while (G.AskBig != "CHOOSE YOUR ROAD" || !G.IsAsking()) Wait(.1f); Wait(.8f); Save("12_fork"); while (G.Now != State::Won || G.Dawn < 1.f || !G.IsHome()) Wait(.1f); Wait(9.f); Save("13_won");
		G.Begin(20.f); G.Hurt(2.f, false); Wait(2.5f); Save("14_fallen"); return 0;
	}
	for (int i = 3; i < N; ++i)
	{
		const float To = static_cast<float>(std::atof(V[i])); while (T < To) Step();
		char Name[300]; std::snprintf(Name, sizeof Name, "%s/f%06.2f.txt", V[1], static_cast<double>(To)); FILE* F = std::fopen(Name, "w"); if (!F) return 1;
		auto P = [F](const char* K, const Vec3& P_) { std::fprintf(F, "%s %f %f %f\n", K, P_.x, P_.y, P_.z); };
		auto Q = [F](const Quat& q, const Vec3& p) { std::fprintf(F, " %f %f %f %f %f %f %f", q.x, q.y, q.z, q.w, p.x, p.y, p.z); };
		const CameraView& C = G.Camera(); P("cam", C.Pos); P("look", C.LookAt); std::fprintf(F, "fov %f\nroll %f\nnote %.1fs S=%.0f phase=%d %s\n", C.FovY, C.Roll, T, G.S, static_cast<int>(G.Boss.Now), G.Told.IsOn() ? G.Told.Big.c_str() : "");
		const Mood M = G.Light(); P("sun", M.SunTo); std::fprintf(F, "suncol %f %f %f %f\nhaze %f %f %f %f\nstorm %f\nwake %f\n", M.Sun.r, M.Sun.g, M.Sun.b, M.SunPower, M.Haze.r, M.Haze.g, M.Haze.b, M.HazeThick, M.Storm, M.Wake); P("heroat", G.Hero().Frame.Local(G.X.x, G.Y));
		const Quat H = G.Hero().Frame.Turn(); std::fprintf(F, "hero"); for (size_t j = 0; j < JointCount; ++j) Q(H * G.Hero().Body.Turn[j], G.Hero().Frame.Pos + H.Rotate(G.Hero().Body.At[j])); std::fprintf(F, "\n");
		std::fprintf(F, "torch"); Q(H * Quat::FromTo(Vec3(0.f, 1.f, 0.f), G.Hero().Hold.Up), G.Hero().Frame.Pos + H.Rotate(G.Hero().Hold.Grip)); std::fprintf(F, "\n");
		std::fprintf(F, "griffin"); for (size_t j = 0; j < GriffinJoints; ++j) Q(G.Griffin().Bone[j], G.Griffin().At[j]); std::fprintf(F, "\n");
		for (const HydraHead& D : G.Boss.Heads) if (D.bShown) { std::fprintf(F, "hydra"); for (size_t j = 0; j < HydraJoints; ++j) { Q(D.Turn[j], D.At[j]); std::fprintf(F, " %f", D.Size[j]); } std::fprintf(F, "\n"); }
		for (const Item& I : G.Items) if (G.IsShown(I) && !I.bBroken) { const Spot S = G.SpotOf(I); std::fprintf(F, "item %d %d %d", static_cast<int>(I.What), static_cast<int>(I.On), I.Lanes); Q(S.Turn(), S.Local(I.X, I.Y)); std::fprintf(F, "\n"); }
		if (G.Boss.Fire.bOn) { const Spot S = Course::Where(G.Boss.Fire.S, G.Branch); std::fprintf(F, "fire %d", G.Boss.Fire.bHigh); Q(S.Turn(), S.Pos); std::fprintf(F, "\n"); }
		for (float s = G.S - 12.f; s < G.S + 200.f; s += 3.f) { const Spot S = Course::Where(s, G.Branch); std::fprintf(F, "road"); Q(S.Turn(), S.Pos); std::fprintf(F, "\n"); }
		FxLayer L; Fx.Build(G, L); for (const auto* Set : { &L.Glow, &L.Dust, &L.Flame }) { std::fprintf(F, "%s %zu", Set == &L.Glow ? "glow" : Set == &L.Dust ? "dust" : "flame", Set->size()); for (const FxVertex& W : *Set) std::fprintf(F, " %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f", W.P.x, W.P.y, W.P.z, W.C.r, W.C.g, W.C.b, W.C.a, W.U, W.V); std::fprintf(F, "\n"); }
		for (const Brazier& B : G.Braziers) if (std::fabs(B.S - G.S) < 200.f && (B.On == Course::At(B.S, G.Branch))) { const Spot S = Course::On(B.On, B.S - Course::StartOf(B.On)); std::fprintf(F, "brazier"); Q(S.Turn(), S.Local(B.X, 0.f)); std::fprintf(F, "\n"); }
		std::fclose(F);
		Canvas C0; C0.H = 1920.f; DrawList D; Pages.Draw(G, C0, D); std::snprintf(Name, sizeof Name, "%s/f%06.2f.hud", V[1], static_cast<double>(To)); F = std::fopen(Name, "w");
		for (const DrawCmd& K : D) { if (K.bText) std::fprintf(F, "T %f %f %d %f %f %f %f %f %f %f %f %f %s\n", K.x, K.y, static_cast<int>(K.Style.Face), K.Style.Size, K.Style.Fill.r, K.Style.Fill.g, K.Style.Fill.b, K.Style.Fill.a, K.Style.Outline, K.Style.Edge.r, K.Style.Edge.g, K.Style.Edge.b, K.Text.c_str()); else for (size_t v = 0; v + 2 < K.Verts.size(); v += 3) { std::fprintf(F, "V"); for (size_t k = 0; k < 3; ++k) { const Vertex& W = K.Verts[v + k]; std::fprintf(F, " %.1f %.1f %.3f %.3f %.3f %.3f", W.x, W.y, W.C.r, W.C.g, W.C.b, W.C.a); } std::fprintf(F, "\n"); } }
		std::fclose(F);
	}
}
