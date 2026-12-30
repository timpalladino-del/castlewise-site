// Plays the short test stretch through the animation core and writes every frame for Tools/render_slice.py.
//   SliceDump <file> <frames per second> [lanes]      Row: time, distance, speed, dash, laneX, height, move, phase, landedL, landedR + 4 x push side, then 24 x (turn xyzw, at xyz)
#include "../Source/InkRun/Sim/InkAnim.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
namespace InkRun {
#include "../Source/InkRun/Sim/InkRigs.inl"
}
using namespace InkRun;
#ifndef RIG
#define RIG HeroRig                                              // -DRIG=CrewRig plays the chaser instead
#endif

int main(int argc, char** argv)
{
	if (argc < 3) return 1;
	std::FILE* F = std::fopen(argv[1], "wb"); if (!F) return 1;
	const float Fps = static_cast<float>(std::atof(argv[2])); const int Sub = static_cast<int>(120.f / Fps + .5f); const float Dt = 1.f / (Fps * static_cast<float>(Sub));
	const Rig R = RIG(); BodyAnimator B(R); AnimInput In; In.Speed = 13.f;
	struct Act { float At; char Do; };                       // l r = lanes, j = hurdle, f = flip, s = slide, d = dash on, x = dash off
	const bool bLanes = argc > 3;                            // a second plan that is all lane changes
	const std::vector<Act> Plan = bLanes ? std::vector<Act>{ { .9f, 'l' }, { 1.9f, 'r' }, { 2.8f, 'r' }, { 3.8f, 'l' }, { 3.98f, 'l' }, { 4.7f, 'd' }, { 5.2f, 'r' }, { 6.1f, 'r' }, { 6.9f, 'l' } }
		: std::vector<Act>{ { 1.6f, 'l' }, { 2.9f, 'j' }, { 4.1f, 'r' }, { 5.0f, 's' }, { 6.5f, 'd' }, { 7.6f, 'r' }, { 8.6f, 'f' }, { 9.9f, 'l' }, { 11.0f, 'x' } };
	Glide X; float Push = 0.f;
	size_t Next = 0; int Lane = 1; float Time = 0.f, Dist = 0.f, Jump = -1.f, Slide = -1.f; bool bFlip = false, bDash = false; bool L0 = false, L1 = false;
	for (int i = 0; Time < (bLanes ? 7.7f : 12.f); ++i)
	{
		while (Next < Plan.size() && Time >= Plan[Next].At)
		{
			switch (Plan[Next++].Do) { case 'l': --Lane; break; case 'r': ++Lane; break; case 'j': Jump = 0.f; bFlip = false; break; case 'f': Jump = 0.f; bFlip = true; break; case 's': Slide = 0.f; break; case 'd': bDash = true; break; default: bDash = false; }
		}
		if (Jump >= 0.f) { Jump += Dt / .66f; if (Jump >= 1.f) Jump = -1.f; }
		if (Slide >= 0.f) { Slide += Dt / .72f; if (Slide >= 1.f) Slide = -1.f; }
		In.Dash = MoveTowards(In.Dash, bDash ? 1.f : 0.f, Dt * 3.2f); In.Speed = 13.f * (1.f + .7f * In.Dash); In.LaneTo = static_cast<float>(Lane - 1) * 2.f; X.To(In.LaneTo, 13.f, Dt); In.LaneX = X.x; In.LaneV = X.v;
		In.Height = Jump >= 0.f ? 1.6f * 4.f * Jump * (1.f - Jump) : 0.f; In.Now = Jump >= 0.f ? (bFlip ? Move::Flip : Move::Jump) : Slide >= 0.f ? Move::Slide : Move::Run; In.T = Jump >= 0.f ? Jump : std::max(Slide, 0.f);
		const BodyPose& P = B.Tick(In, Dt); int Side = 0; if (B.PushedOff(Side)) Push = static_cast<float>(Side); Time += Dt; Dist += In.Speed * Dt; L0 = L0 || B.FootLanded(0); L1 = L1 || B.FootLanded(1);
		if ((i + 1) % Sub) continue;
		std::vector<float> Row = { Time, Dist, In.Speed, In.Dash, In.LaneX, In.Height, static_cast<float>(In.Now), B.Phase(), L0 ? 1.f : 0.f, (L1 ? 1.f : 0.f) + 4.f * Push }; L0 = L1 = false; Push = 0.f;
		for (size_t j = 0; j < JointCount; ++j) { const Quat& q = P.Turn[j]; const Vec3& a = P.At[j]; for (float v : { q.x, q.y, q.z, q.w, a.x, a.y, a.z }) Row.push_back(v); }
		std::fwrite(Row.data(), sizeof(float), Row.size(), F);
	}
	std::fclose(F); return 0;
}
