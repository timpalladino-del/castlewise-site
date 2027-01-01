// Plays the game by itself and writes what is on screen at chosen moments, so Blender can draw the same picture without Unreal.
//   preview <out folder> <ocean|underworld> <seconds> [<seconds> ...]
#include "Sim/TorchAutoPilot.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
using namespace Torch;
int main(int N, char** V)
{
	Game G; G.Begin(); AutoPilot A(!std::strcmp(V[2], "ocean") ? Road::Ocean : Road::Underworld); float T = 0.f;
	for (int i = 3; i < N; ++i)
	{
		const float To = static_cast<float>(std::atof(V[i])); while (T < To) { A.Drive(G, 1 / 60.f); G.Tick(1 / 60.f); T += 1 / 60.f; }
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
		std::fclose(F);
	}
}
