// Plays the hero's side of the staged Shadow fight through the animation core, for Tools/render_boss.py.
//   BossDump <file> <frames per second>      Rows as in SliceDump.cpp, except that speed is per second of film: the clock slows for the kick.
#include "../Source/InkRun/Sim/InkAnim.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
namespace InkRun {
#include "../Source/InkRun/Sim/InkRigs.inl"
}
using namespace InkRun;
static float Rise(float a, float b, float x) { const float t = Clamp01((x - a) / (b - a)); return t * t * (3.f - 2.f * t); }
static float Bump(float a, float b, float c, float d, float x) { return Rise(a, b, x) * (1.f - Rise(c, d, x)); }

int main(int argc, char** argv)
{
	if (argc < 3) return 1;
	std::FILE* F = std::fopen(argv[1], "wb"); if (!F) return 1;
	const float Fps = static_cast<float>(std::atof(argv[2])); const int Sub = static_cast<int>(120.f / Fps + .5f); const Rig R = HeroRig(); BodyAnimator B(R); AnimInput In;
	struct Swipe { float At; int Lane; }; const std::vector<Swipe> Lanes = { { 4.72f, -1 }, { 6.08f, 0 }, { 6.26f, 1 }, { 9.92f, 0 }, { 11.45f, 1 } };
	constexpr float SlideAt = 7.80f, BoltAt = 10.90f, StepAt = 12.30f, LeapAt = 13.05f, HitAt = 13.70f, FallAt = 13.92f, LandAt = 15.05f, End = 16.9f;
	Glide X; size_t Next = 0; float Lane = 0.f, Time = 0.f, Dist = 0.f, Push = 0.f; bool L0 = false, L1 = false; int Step = 0;
	while (Time < End)
	{
		const float Slow = 1.f - .72f * Bump(13.30f, 13.60f, 13.80f, 14.10f, Time) - .25f * Bump(13.8f, 14.05f, 14.3f, 14.7f, Time), Dt = Slow / (Fps * static_cast<float>(Sub));
		while (Next < Lanes.size() && Time >= Lanes[Next].At) Lane = static_cast<float>(Lanes[Next++].Lane) * 2.f;
		if (Time > StepAt) Lane = Time < LeapAt ? 3.0f : Time < 14.3f ? 0.f : 0.f;                               // up the arm, then across to the head
		const float WantDash = Time >= BoltAt && Time < 15.2f ? 1.f : 0.f; In.Dash = MoveTowards(In.Dash, WantDash, Dt * 3.2f); In.Speed = 14.f * (1.f + .5f * In.Dash);
		In.LaneTo = Lane; X.To(Lane, Time > StepAt && Time < 14.5f ? 4.2f : 13.f, Dt); In.LaneX = X.x; In.LaneV = Time > StepAt ? 0.f : X.v; if (Time > StepAt) In.LaneTo = X.x;
		In.Now = Move::Run; In.Height = 0.f; In.T = 0.f;
		if (Time >= SlideAt && Time < SlideAt + .72f) { In.Now = Move::Slide; In.T = (Time - SlideAt) / .72f; }
		if (Time >= StepAt - .22f && Time < LeapAt) { const float U = Clamp01((Time - StepAt + .22f) / .22f), V = Clamp01((Time - StepAt) / (LeapAt - StepAt)); In.Height = U < 1.f ? 1.5f * std::sin(U * 1.5708f) : 1.5f + 5.0f * V; }
		if (Time >= LeapAt) { const float U = Clamp01((Time - LeapAt) / (HitAt - LeapAt)); In.Height = 12.f - 5.5f * (1.f - U) * (1.f - U); if (Time < 13.46f) { In.Now = Move::Flip; In.T = (Time - LeapAt) / .41f; } else { In.Now = Move::Strike; In.T = Clamp01((Time - 13.46f) / .30f); } }
		if (Time >= FallAt - .12f) { const float U = Clamp01((Time - FallAt + .12f) / (LandAt - FallAt + .12f)); In.Height = 12.f * (1.f - U * U); if (Time > FallAt) { In.Now = Move::Flip; In.T = Clamp01((Time - FallAt) / (LandAt - FallAt)); } }
		if (Time >= LandAt) { In.Height = 0.f; In.Now = Move::Run; In.T = 0.f; }
		const BodyPose& P = B.Tick(In, Dt); int Side = 0; if (B.PushedOff(Side) && Time < StepAt) Push = static_cast<float>(Side); Time += Dt; Dist += In.Speed * Dt; L0 = L0 || B.FootLanded(0); L1 = L1 || B.FootLanded(1);
		if (++Step % Sub) continue;
		std::vector<float> Row = { Time, Dist, In.Speed * Slow, In.Dash, In.LaneX, In.Height, static_cast<float>(In.Now), B.Phase(), L0 ? 1.f : 0.f, (L1 ? 1.f : 0.f) + 4.f * Push }; L0 = L1 = false; Push = 0.f;
		for (size_t j = 0; j < JointCount; ++j) { const Quat& q = P.Turn[j]; const Vec3& a = P.At[j]; for (float v : { q.x, q.y, q.z, q.w, a.x, a.y, a.z }) Row.push_back(v); }
		std::fwrite(Row.data(), sizeof(float), Row.size(), F);
	}
	std::fclose(F); return 0;
}
