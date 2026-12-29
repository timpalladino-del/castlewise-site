// Plays the hero's side of the staged Shadow fight through the animation core, for Tools/render_boss.py.
//   BossDump <file> <frames per second>      Rows as in SliceDump.cpp, except that speed is per second of film: the clock slows for the kick.
#include "../Source/InkRun/Sim/InkAnim.h"
#include <cstdio>
#include <algorithm>
#include <cstdlib>
#include <vector>
namespace InkRun {
#include "../Source/InkRun/Sim/InkRigs.inl"
}
using namespace InkRun;
static float Rise(float a, float b, float x) { const float t = Clamp01((x - a) / (b - a)); return t * t * (3.f - 2.f * t); }
static float Bump(float a, float b, float c, float d, float x) { return Rise(a, b, x) * (1.f - Rise(c, d, x)); }

struct Mark { float T, X, Y, Z; };
/// A smooth path through the marks: each is passed at the average speed of its two neighbours.
static Vec3 Along(const std::vector<Mark>& P, float t)
{
	size_t i = 0; while (i + 2 < P.size() && t > P[i + 1].T) ++i;
	const auto At = [&](size_t k) { return Vec3(P[k].X, P[k].Y, P[k].Z); };
	const auto Speed = [&](size_t k) { const size_t a = k ? k - 1 : 0, b = std::min(k + 1, P.size() - 1); return (At(b) - At(a)) * (1.f / (P[b].T - P[a].T)); };
	const float h = P[i + 1].T - P[i].T, s = Clamp01((t - P[i].T) / h), s2 = s * s, s3 = s2 * s;
	return At(i) * (2 * s3 - 3 * s2 + 1) + Speed(i) * ((s3 - 2 * s2 + s) * h) + At(i + 1) * (3 * s2 - 2 * s3) + Speed(i + 1) * ((s3 - s2) * h);
}

int main(int argc, char** argv)
{
	if (argc < 3) return 1;
	std::FILE* F = std::fopen(argv[1], "wb"); if (!F) return 1;
	const float Fps = static_cast<float>(std::atof(argv[2])); const int Sub = static_cast<int>(120.f / Fps + .5f); const Rig R = HeroRig(); BodyAnimator B(R); AnimInput In;
	struct Swipe { float At; int Lane; }; const std::vector<Swipe> Lanes = { { 7.85f, -1 }, { 10.95f, 0 }, { 11.15f, 1 }, { 17.45f, 0 }, { 19.72f, 1 } };
	constexpr float SlideAt = 14.46f, BoltAt = 18.98f, StepAt = 20.55f, LeapAt = 21.35f, Hit1 = 21.80f, Hit2 = 22.28f, Apex = 23.02f, Hit3 = 23.45f, LandAt = 24.34f, RunAt = 24.76f, End = 27.2f;
	// his path through the finish: time, across, height, and how far past the place where he stepped onto the arm
	const std::vector<Mark> Path = {
#include "BossPath.inl"
	};
	Glide X; size_t Next = 0; float Lane = 0.f, Time = 0.f, Dist = 0.f, Mark0 = 0.f, Push = 0.f; bool L0 = false, L1 = false; int Step = 0;
	while (Time < End)
	{
		// the clock almost stops as each blow lands, and slows while he hangs above it
		const float Stop = Bump(Hit1 - .002f, Hit1 + .002f, Hit1 + .016f, Hit1 + .03f, Time) + Bump(Hit2 - .002f, Hit2 + .002f, Hit2 + .018f, Hit2 + .034f, Time) + Bump(Hit3 - .002f, Hit3 + .002f, Hit3 + .024f, Hit3 + .04f, Time);
		const float Slow = 1.f - .88f * Stop - .34f * Bump(LeapAt, Hit1 - .10f, Hit2 + .20f, Hit2 + .40f, Time) * (1.f - Stop) - .68f * Bump(Apex - .22f, Apex - .06f, Apex + .10f, Apex + .24f, Time) - .30f * Bump(Hit3 + .05f, Hit3 + .12f, LandAt, LandAt + .4f, Time), Dt = Slow / (Fps * static_cast<float>(Sub));
		while (Next < Lanes.size() && Time >= Lanes[Next].At) Lane = static_cast<float>(Lanes[Next++].Lane) * 2.f;
		const float WantDash = Time >= BoltAt && Time < LandAt ? 1.f : 0.f; In.Dash = MoveTowards(In.Dash, WantDash, Dt * 3.2f); In.Speed = 14.f * (1.f + .5f * In.Dash);
		const bool bFight = Time >= StepAt - .22f && Time < LandAt; const Vec3 Spot = Along(Path, Time);
		if (bFight) { In.LaneX = Spot.x; X.x = Spot.x; X.v = 0.f; Lane = 0.f; In.LaneTo = Spot.x; In.LaneV = 0.f; }
		else { In.LaneTo = Lane; X.To(Lane, 13.f, Dt); In.LaneX = X.x; In.LaneV = X.v; }
		In.Now = Move::Run; In.Height = 0.f; In.T = 0.f;
		if (Time >= SlideAt && Time < SlideAt + .72f) { In.Now = Move::Slide; In.T = (Time - SlideAt) / .72f; }
		if (bFight)
		{
			In.Height = std::max(0.f, Spot.y); const auto Part = [&](Move M, float From, float Blow, float To) { In.Now = M; In.T = Time < Blow ? .5f * (Time - From) / (Blow - From) : .5f + .5f * (Time - Blow) / (To - Blow); };
			if (Time > LeapAt) Part(Move::Uppercut, LeapAt, Hit1, Hit1 + .4f);
			if (Time > Hit1 + .11f) Part(Move::SpinKick, Hit1 + .11f, Hit2, Hit2 + .30f);
			if (Time > Hit2 + .20f) { In.Now = Move::Flip; In.T = Clamp01((Time - Hit2 - .20f) / (Apex - .10f - Hit2 - .20f)); }
			if (Time > Apex - .14f) Part(Move::Smash, Apex - .14f, Hit3, Hit3 + .4f);
			if (Time > Hit3 + .20f) { In.Now = Move::Flip; In.T = 1.f - Clamp01((Time - Hit3 - .20f) / (LandAt - Hit3 - .22f)); }                  // rebounds into a back flip
		}
		if (Time >= LandAt && Time < RunAt) { In.Now = Move::Crouch; In.T = (Time - LandAt) / (RunAt - LandAt); In.Height = 0.f; }
		const BodyPose& P = B.Tick(In, Dt); int Side = 0; if (B.PushedOff(Side) && Time < StepAt) Push = static_cast<float>(Side); Time += Dt; 
		if (Time < StepAt - .22f) { Dist += In.Speed * Dt; Mark0 = Dist + .22f * In.Speed; } else if (Time < LandAt) Dist = Mark0 + Along(Path, Time).z; else Dist += 14.f * Rise(LandAt + .22f, RunAt + .25f, Time) * Dt;
		L0 = L0 || B.FootLanded(0); L1 = L1 || B.FootLanded(1);
		if (++Step % Sub) continue;
		std::vector<float> Row = { Time, Dist, In.Speed * Slow, In.Dash, In.LaneX, In.Height, static_cast<float>(In.Now), B.Phase(), L0 ? 1.f : 0.f, (L1 ? 1.f : 0.f) + 4.f * Push }; L0 = L1 = false; Push = 0.f;
		for (size_t j = 0; j < JointCount; ++j) { const Quat& q = P.Turn[j]; const Vec3& a = P.At[j]; for (float v : { q.x, q.y, q.z, q.w, a.x, a.y, a.z }) Row.push_back(v); }
		std::fwrite(Row.data(), sizeof(float), Row.size(), F);
	}
	std::fclose(F); return 0;
}
