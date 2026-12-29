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
	struct Swipe { float At; int Lane; }; const std::vector<Swipe> Lanes = { { 7.85f, -1 }, { 10.95f, 0 }, { 11.15f, 1 }, { 17.45f, 0 }, { 19.72f, 1 } };
	constexpr float SlideAt = 14.46f, BoltAt = 18.98f, StepAt = 20.55f, LeapAt = 21.30f, HitAt = 21.95f, FallAt = 22.17f, LandAt = 23.30f, End = 25.4f;
	Glide X; size_t Next = 0; float Lane = 0.f, Time = 0.f, Dist = 0.f, Push = 0.f; bool L0 = false, L1 = false; int Step = 0;
	while (Time < End)
	{
		const float Slow = 1.f - .72f * Bump(21.55f, 21.80f, 22.05f, 22.35f, Time) - .25f * Bump(22.05f, 22.30f, 22.55f, 22.95f, Time), Dt = Slow / (Fps * static_cast<float>(Sub));
		while (Next < Lanes.size() && Time >= Lanes[Next].At) Lane = static_cast<float>(Lanes[Next++].Lane) * 2.f;
		if (Time > StepAt) Lane = Time < LeapAt ? 3.25f : 0.f;                               // up the arm, then across to the head
		const float WantDash = Time >= BoltAt && Time < LandAt + .15f ? 1.f : 0.f; In.Dash = MoveTowards(In.Dash, WantDash, Dt * 3.2f); In.Speed = 14.f * (1.f + .5f * In.Dash);
		In.LaneTo = Lane; X.To(Lane, Time > StepAt && Time < LandAt - .55f ? (Time < LeapAt ? 11.f : 4.6f) : 13.f, Dt); In.LaneX = X.x; In.LaneV = Time > StepAt ? 0.f : X.v; if (Time > StepAt) In.LaneTo = X.x;
		In.Now = Move::Run; In.Height = 0.f; In.T = 0.f;
		if (Time >= SlideAt && Time < SlideAt + .72f) { In.Now = Move::Slide; In.T = (Time - SlideAt) / .72f; }
		if (Time >= StepAt - .22f && Time < LeapAt) { const float U = Clamp01((Time - StepAt + .22f) / .22f), V = Clamp01((Time - StepAt) / (LeapAt - StepAt)); In.Height = U < 1.f ? 2.3f * std::sin(U * 1.5708f) : 2.3f + 5.9f * V; }
		if (Time >= LeapAt) { const float U = Clamp01((Time - LeapAt) / (HitAt - LeapAt)); In.Height = 12.f - 3.8f * (1.f - U) * (1.f - U); if (Time < HitAt - .24f) { In.Now = Move::Flip; In.T = (Time - LeapAt) / .41f; } else { In.Now = Move::Strike; In.T = Clamp01((Time - HitAt + .24f) / .30f); } }
		if (Time >= FallAt - .12f) { const float U = Clamp01((Time - FallAt + .12f) / (LandAt - FallAt + .12f)); In.Height = 12.f * (1.f - U * U); if (Time > FallAt) { In.Now = Move::Flip; In.T = Clamp01((Time - FallAt) / (LandAt - FallAt)); } }
		if (Time >= LandAt) { In.Height = 0.f; In.Now = Move::Run; In.T = 0.f; }
		const BodyPose& P = B.Tick(In, Dt); int Side = 0; if (B.PushedOff(Side) && Time < StepAt) Push = static_cast<float>(Side); Time += Dt; 
		// the ground he covers: slower up the arm, almost none in the air in front of its face, then back to a run
		const float Ground = Time < StepAt ? In.Speed : Time < LeapAt ? 4.0f / (LeapAt - StepAt) : Time < HitAt ? .5f : 14.f * Rise(HitAt + .55f, LandAt, Time); Dist += Ground * Dt; L0 = L0 || B.FootLanded(0); L1 = L1 || B.FootLanded(1);
		if (++Step % Sub) continue;
		std::vector<float> Row = { Time, Dist, In.Speed * Slow, In.Dash, In.LaneX, In.Height, static_cast<float>(In.Now), B.Phase(), L0 ? 1.f : 0.f, (L1 ? 1.f : 0.f) + 4.f * Push }; L0 = L1 = false; Push = 0.f;
		for (size_t j = 0; j < JointCount; ++j) { const Quat& q = P.Turn[j]; const Vec3& a = P.At[j]; for (float v : { q.x, q.y, q.z, q.w, a.x, a.y, a.z }) Row.push_back(v); }
		std::fwrite(Row.data(), sizeof(float), Row.size(), F);
	}
	std::fclose(F); return 0;
}
