#include "TorchAnim.h"

#include <algorithm>

namespace Torch
{
#include "TorchRigs.inl"
	Rig Heroine() { return HeroRig(); }

	namespace
	{
		constexpr float Pi = 3.14159265f, Deg = Pi / 180.f;
		const Vec3 AxisX(1.f, 0.f, 0.f), AxisY(0.f, 1.f, 0.f), AxisZ(0.f, 0.f, 1.f), Down(0.f, -1.f, 0.f);
		float Frac(float v) { return v - std::floor(v); }
		float Ease(float a, float b, float x) { const float t = Clamp01((x - a) / (b - a)); return t * t * (3.f - 2.f * t); }
		float Bump(float a, float b, float c, float d, float x) { return Ease(a, b, x) * (1.f - Ease(c, d, x)); }
		Quat RX(float a) { return Quat::Axis(AxisX, a); }
		Quat RY(float a) { return Quat::Axis(AxisY, a); }
		Quat RZ(float a) { return Quat::Axis(AxisZ, a); }

		struct Key { float T, V; };
		/// Smooth curve through keys, with chosen slopes at both ends.
		template <size_t N> float Curve(const std::array<Key, N>& K, float t, float SlopeIn, float SlopeOut)
		{
			t = Clamp(t, K[0].T, K[N - 1].T);
			size_t i = 0; while (i + 2 < N && t > K[i + 1].T) ++i;
			auto Slope = [&](size_t k) { return k == 0 ? SlopeIn : k == N - 1 ? SlopeOut : (K[k + 1].V - K[k - 1].V) / (K[k + 1].T - K[k - 1].T); };
			const float h = K[i + 1].T - K[i].T, s = (t - K[i].T) / h, s2 = s * s, s3 = s2 * s;
			return (2 * s3 - 3 * s2 + 1) * K[i].V + (s3 - 2 * s2 + s) * h * Slope(i) + (3 * s2 - 2 * s3) * K[i + 1].V + (s3 - s2) * h * Slope(i + 1);
		}
	}

	Quat Quat::operator*(const Quat& o) const
	{
		return { w * o.x + x * o.w + y * o.z - z * o.y, w * o.y - x * o.z + y * o.w + z * o.x, w * o.z + x * o.y - y * o.x + z * o.w, w * o.w - x * o.x - y * o.y - z * o.z };
	}
	Vec3 Quat::Rotate(const Vec3& v) const { const Vec3 q(x, y, z), t = Cross(q, v) * 2.f; return v + t * w + Cross(q, t); }
	Quat Quat::Axis(const Vec3& A, float a) { const float s = std::sin(a * .5f); return { A.x * s, A.y * s, A.z * s, std::cos(a * .5f) }; }
	Quat Quat::FromTo(const Vec3& A, const Vec3& B)
	{
		const Vec3 a = Unit(A, Down), b = Unit(B, Down), c = Cross(a, b); const float d = Dot(a, b);
		if (d < -.9999f) return Axis(Unit(Cross(a, std::fabs(a.x) < .9f ? AxisX : AxisY), AxisZ), Pi);
		const float n = std::sqrt(c.x * c.x + c.y * c.y + c.z * c.z + (1.f + d) * (1.f + d)); return { c.x / n, c.y / n, c.z / n, (1.f + d) / n };
	}
	Quat Quat::Basis(const Vec3& X, const Vec3& Y, const Vec3& Z)
	{
		const float t = X.x + Y.y + Z.z; Quat q;
		if (t > 0.f) { const float s = std::sqrt(t + 1.f) * 2.f; q = { (Y.z - Z.y) / s, (Z.x - X.z) / s, (X.y - Y.x) / s, s * .25f }; }
		else if (X.x > Y.y && X.x > Z.z) { const float s = std::sqrt(1.f + X.x - Y.y - Z.z) * 2.f; q = { s * .25f, (Y.x + X.y) / s, (Z.x + X.z) / s, (Y.z - Z.y) / s }; }
		else if (Y.y > Z.z) { const float s = std::sqrt(1.f + Y.y - X.x - Z.z) * 2.f; q = { (Y.x + X.y) / s, s * .25f, (Z.y + Y.z) / s, (Z.x - X.z) / s }; }
		else { const float s = std::sqrt(1.f + Z.z - X.x - Y.y) * 2.f; q = { (Z.x + X.z) / s, (Z.y + Y.z) / s, s * .25f, (X.y - Y.x) / s }; }
		return q;
	}

	const std::array<int, JointCount> JointParent = { { -1, Hips, Spine, Chest, Neck, Head, Chest, Chest, Chest, ClavL, ArmL, ForeL, Chest, ClavR, ArmR, ForeR, Hips, ThighL, ShinL, FootL, Hips, ThighR, ShinR, FootR } };
	const std::array<const char*, JointCount> JointName = { { "Hips", "Spine", "Chest", "Neck", "Head", "Hair", "Hood", "Bag", "ClavL", "ArmL", "ForeL", "HandL", "ClavR", "ArmR", "ForeR", "HandR", "ThighL", "ShinL", "FootL", "ToeL", "ThighR", "ShinR", "FootR", "ToeR" } };

	BodyAnimator::BodyAnimator(const Rig& In) : R(In)
	{
		LegLength = (R.At[ThighL] - R.At[ShinL]).Length() + (R.At[ShinL] - R.At[FootL]).Length(); AnkleY = R.At[FootL].y;
		Loosely = {
			{ Hair, Vec3(0.f, .06f, -.17f), 190.f, 11.f, .0034f, .62f, {}, {}, {} },
			{ Hood, Vec3(0.f, -.10f, -.14f), 170.f, 11.f, .0030f, .6f, {}, {}, {} },
			{ Bag, Vec3(0.f, -.22f, -.08f), 150.f, 9.f, .0024f, .5f, {}, {}, {} } };
		for (int i = 0; i < JointCount; ++i) Out.At[static_cast<size_t>(i)] = R.At[static_cast<size_t>(i)];
	}

	float BodyAnimator::Period(float V, float Dash) const { return Lerp(.56f, .42f, (V - 11.f) / 22.f) - .02f * Dash; }
	float BodyAnimator::Contact(float V) const { return Clamp(1.22f * LegLength / (std::max(V, 4.f) * Period(V, 0.f)), .06f, .34f); }

	/// One leg through one full cycle. U is 0 when this foot lands.
	void BodyAnimator::Leg(float U, const AnimInput& In, float& Y, float& Z, float& Turn, float& Bend) const
	{
		const float D = Contact(In.Speed), Length = In.Speed * Period(In.Speed, In.Dash) * D, L = LegLength, Front = Length * .40f, Back = Front - Length;
		if (U < D)
		{
			const float s = U / D; Z = Front - Length * s;                      // exactly ground speed
			Y = AnkleY + L * .135f * Ease(.45f, 1.f, s); Turn = Lerp(-6.f, 0.f, s * 4.f) * Deg + 48.f * Deg * Ease(.45f, 1.f, s); Bend = -40.f * Deg * Ease(.45f, 1.f, s);
			return;
		}
		const float s = (U - D) / (1.f - D), Pull = -In.Speed * Period(In.Speed, In.Dash) * (1.f - D) * .22f, Lift = 1.f + .10f * In.Dash;
		const std::array<Key, 7> KZ = { { { 0.f, Back }, { .16f, Back - .10f * L }, { .36f, -.38f * L }, { .56f, .34f * L }, { .74f, .74f * L }, { .90f, .66f * L }, { 1.f, Front } } };
		const std::array<Key, 7> KY = { { { 0.f, AnkleY + .135f * L }, { .16f, AnkleY + .52f * L }, { .36f, AnkleY + .74f * L * Lift }, { .56f, AnkleY + .56f * L * Lift }, { .74f, AnkleY + .36f * L }, { .90f, AnkleY + .13f * L }, { 1.f, AnkleY } } };
		const std::array<Key, 7> KT = { { { 0.f, 48.f }, { .16f, 88.f }, { .36f, 78.f }, { .56f, 26.f }, { .74f, -12.f }, { .90f, -16.f }, { 1.f, -6.f } } };
		Z = Curve(KZ, s, Pull, Pull); Y = Curve(KY, s, 2.6f * L, -.9f * L); Turn = Curve(KT, s, 300.f, 60.f) * Deg; Bend = -40.f * Deg * (1.f - Ease(0.f, .14f, s));
	}

	void BodyAnimator::Running(Controls& C, const AnimInput& In) const
	{
		const float D = Contact(In.Speed), P = Cycle, Hard = Clamp01((In.Speed - 12.f) / 14.f), Dash = In.Dash;
		Leg(Frac(P), In, C[FootLY], C[FootLZ], C[FootLTurn], C[ToeLBend]); Leg(Frac(P + .5f), In, C[FootRY], C[FootRZ], C[FootRTurn], C[ToeRBend]);
		C[FootLX] = -.055f; C[FootRX] = .055f;
		const float Beat = std::cos(4.f * Pi * (P - D * .5f)), Lead = std::cos(2.f * Pi * (P - .86f));   // Lead is +1 with the left knee forward
		C[HipY] = -.030f * LegLength - .035f * LegLength * Beat - .05f * Dash * LegLength; C[HipZ] = 0.f;
		C[Pitch] = (9.f + 5.f * Hard + 11.f * Dash + 1.5f * Beat) * Deg; C[Yaw] = 9.f * Lead * Deg; C[Roll] = 3.5f * std::sin(2.f * Pi * (P - D * .5f)) * Deg;
		C[SpinePitch] = (7.f + 3.f * Hard + 7.f * Dash - 2.f * Beat) * Deg; C[SpineYaw] = -25.f * Lead * Deg; C[SpineRoll] = -1.2f * C[Roll];
		C[HeadPitch] = -.80f * (C[Pitch] + C[SpinePitch]); C[HeadYaw] = -.9f * (C[Yaw] + C[SpineYaw]);
		// each arm drives against the leg on its own side; the elbow opens behind and closes in front
		const float Big = 1.f + .16f * Hard + .14f * Dash;
		auto Arm = [&](float F, Control Swing) { C[Swing] = (-12.f + 56.f * Big * F) * Deg; C[Swing + 1] = (15.f - 5.f * F) * Deg; C[Swing + 2] = (93.f + 20.f * F) * Deg; C[Swing + 3] = (10.f + 16.f * F) * Deg; };
		const float LagLead = std::cos(2.f * Pi * (P - .89f)); Arm(-LagLead, ArmLSwing); Arm(LagLead, ArmRSwing);
	}

	/// A lane change is a leap, not a drift. The planted foot stays where it is on the road while the hips move away from it,
	/// the free foot reaches for the new lane, and the body leans into the push and then back against it to stop.
	void BodyAnimator::Sidestep(const AnimInput& In, float Dt)
	{
		const bool bRun = In.Now == Move::Run || In.Now == Move::Stumble;
		const float Left = In.LaneTo - In.LaneX, D = Contact(In.Speed), Fast = Clamp01(std::fabs(In.LaneV) / 7.f);
		bPushed = !bFirst && std::fabs(In.LaneTo - OldTo) > .1f; if (bPushed) PushSide = In.LaneTo > OldTo ? 1 : -1; OldTo = In.LaneTo;
		const float V = Clamp(In.LaneV / 8.f, -1.f, 1.f), Brake = V * Clamp01(1.f - std::fabs(Left) / 1.1f) * 1.9f;       // tip into the leap, then back against it to stop
		Lean.To(V * .85f + Clamp(Left, -1.f, 1.f) * .4f - Brake, 24.f, Dt); Twist.To(Clamp(In.LaneV / 6.f, -1.f, 1.f), 26.f, Dt); Gaze.To(Clamp(Left / 1.2f, -1.f, 1.f), 24.f, Dt);
		Hop.To(bRun ? Fast * .11f : 0.f, 26.f, Dt);
		float Wide = 0.f;
		for (size_t s = 0; s < 2; ++s)
		{
			const float U = Frac(Cycle + (s ? .5f : 0.f)), Own = s ? .055f : -.055f; const bool bOnRoad = bRun && U < D;
			if (bOnRoad) { if (!bPlanted[s]) FootAt[s] += Clamp(In.LaneX + Own * .4f + Stride[s].x - FootAt[s], -.10f, .10f); bPlanted[s] = true; FootFrom[s] = FootAt[s]; }
			else
			{
				bPlanted[s] = false; const float Swing = Clamp01((U - D) / (1.f - D)), Time = (1.f - Swing) * (1.f - D) * Period(In.Speed, In.Dash);
				Glide Then; Then.x = In.LaneX; Then.v = In.LaneV; Then.To(In.LaneTo, 13.f, Time * .8f + .05f);                      // where the hips will be when it lands
				FootAt[s] = bRun ? FootFrom[s] + (Then.x - FootFrom[s]) * Ease(0.f, .78f, Swing) : In.LaneX; if (!bRun) FootFrom[s] = In.LaneX;
			}
			const float Most = .34f * LegLength / .75f;
			Stride[s].To(Clamp(FootAt[s] - In.LaneX, -Most, Most), bOnRoad ? 90.f : 28.f, Dt);
			if (bOnRoad) Wide = std::max(Wide, std::fabs(Stride[s].x));
		}
		Sink.To(LegLength - std::sqrt(std::max(.01f, LegLength * LegLength - Wide * Wide)), 34.f, Dt);          // a wide stance is a low stance
	}

	const BodyPose& BodyAnimator::Tick(const AnimInput& In, float Dt)
	{
		const bool bRun = In.Now == Move::Run || In.Now == Move::Stumble;
		const float L = LegLength, T = In.T;
		const float Before = Cycle; if (bRun) {
			// hang in the air a little longer while crossing, so the stride is a leap
			const float D0 = Contact(In.Speed); const bool bAirborne = Frac(Cycle) > D0 && Frac(Cycle + .5f) > D0; Cycle = Frac(Cycle + Dt / Period(In.Speed, In.Dash) * (bAirborne ? 1.f - .38f * Clamp01(std::fabs(In.LaneV) / 8.f) : 1.f));
		}
		bLanded = { { bRun && Cycle < Before, bRun && Before < .5f && Cycle >= .5f } };
		if (In.Now != Last && Last != Move::Run && Last != Move::Stumble && bRun) Cycle = Last == Move::Slide ? .30f : .97f;    // pick the stride up on a foot that is already there

		Sidestep(In, Dt);
		Controls C{}; Running(C, In);
		auto Feet = [&](float LY, float LZ, float LT, float RY_, float RZ_, float RT) { C[FootLY] = AnkleY + LY * L; C[FootLZ] = LZ * L; C[FootLTurn] = LT * Deg; C[FootRY] = AnkleY + RY_ * L; C[FootRZ] = RZ_ * L; C[FootRTurn] = RT * Deg; C[ToeLBend] = C[ToeRBend] = 0.f; };
		auto Arms = [&](float LS, float LO, float LE, float RS, float RO, float RE) { C[ArmLSwing] = LS * Deg; C[ArmLOut] = LO * Deg; C[ElbowL] = LE * Deg; C[ArmLIn] = 8.f * Deg; C[ArmRSwing] = RS * Deg; C[ArmROut] = RO * Deg; C[ElbowR] = RE * Deg; C[ArmRIn] = 8.f * Deg; };
		auto Trunk = [&](float P, float Y, float Ro, float SP, float SY, float HP, float HY) { C[Pitch] = P * Deg; C[Yaw] = Y * Deg; C[Roll] = Ro * Deg; C[SpinePitch] = SP * Deg; C[SpineYaw] = SY * Deg; C[SpineRoll] = 0.f; C[HeadPitch] = HP * Deg; C[HeadYaw] = HY * Deg; };
		const float Up = Ease(0.f, .32f, T), Reach = Ease(.60f, .96f, T);                        // jumps: open, then reach for the road
		switch (In.Now)
		{
		case Move::Run: break;
		case Move::Jump:                                                                         // a hurdle: right knee leads, left leg folds behind
			C[HipY] = (-.01f + .05f * Up * (1.f - Reach)) * L; C[HipZ] = 0.f;
			Trunk(12.f + 12.f * Bump(.1f, .4f, .6f, .95f, T), -10.f * (1.f - Reach), 0.f, 8.f + 8.f * Bump(.1f, .4f, .6f, .95f, T), 16.f * (1.f - Reach), -20.f, -5.f);
			Feet(Lerp(.12f, .62f, Up) - .52f * Reach, Lerp(-.70f, -.62f, Up) + .34f * Reach, Lerp(55.f, 95.f, Up) - 70.f * Reach, Lerp(.38f, .52f, Up) - .42f * Reach, Lerp(.40f, .66f, Up) - .30f * Reach, Lerp(10.f, -14.f, Up) + 10.f * Reach);
			Arms(Lerp(40.f, 78.f, Up) - 50.f * Reach, 20.f + 22.f * Up, 62.f, Lerp(-40.f, -52.f, Up) + 30.f * Reach, 24.f + 30.f * Up, 58.f); break;
		case Move::Flip:                                                                         // front somersault: tuck tight, open to land
		{
			const float Tuck = Bump(.05f, .30f, .62f, .90f, T);
			C[HipY] = .06f * Tuck * L; Trunk(12.f + 360.f * Ease(.04f, .90f, T), 0.f, 0.f, 10.f + 34.f * Tuck, 0.f, -8.f + 22.f * Tuck, 0.f);
			Feet(Lerp(.10f, .56f, Tuck), Lerp(-.18f, .20f, Tuck), 20.f, Lerp(.12f, .60f, Tuck), Lerp(.18f, .26f, Tuck), 10.f); Arms(Lerp(30.f, 58.f, Tuck), 16.f, Lerp(50.f, 98.f, Tuck), Lerp(20.f, 58.f, Tuck), 16.f, Lerp(50.f, 98.f, Tuck)); break;
		}
		case Move::Slide:                                                                        // feet first, left hand skimming the road
			C[HipY] = -.70f * L; C[HipZ] = -.10f * L; Trunk(-46.f, 16.f, 5.f, 22.f, -10.f, 18.f, -6.f);
			Feet(.10f, .22f, -4.f, .03f, .93f, -26.f); C[FootLX] = -.13f; Arms(-52.f, 38.f, 26.f, 46.f, 26.f, 62.f); break;
		case Move::Uppercut:                                                                     // drops the right fist, then the whole body unwinds upwards behind it
		{
			const float K = Ease(.24f, .50f, T), Load = Ease(0.f, .22f, T) * (1.f - K); C[HipY] = -.16f * Load * L; C[HipZ] = 0.f;
			Trunk(Lerp(14.f, -12.f, K) + 14.f * Load, 30.f * Load - 24.f * K, 0.f, Lerp(12.f, -16.f, K) + 14.f * Load, 34.f * Load - 26.f * K, Lerp(-18.f, -14.f, K), 20.f * K - 30.f * Load);
			Feet(Lerp(.16f, -.06f, K), Lerp(-.20f, -.34f, K), Lerp(30.f, 62.f, K), Lerp(.20f, .58f, K), Lerp(.16f, .34f, K), Lerp(10.f, 24.f, K));
			Arms(Lerp(58.f, -34.f, K), 18.f, Lerp(112.f, 88.f, K), Lerp(-46.f * Load, 154.f, K), Lerp(16.f, 4.f, K), Lerp(96.f, 14.f, Ease(.34f, .52f, T))); break;
		}
		case Move::SpinKick:                                                                     // turns his back, then the right heel whips round flat across the target
		{
			const float K = Bump(.20f, .46f, .60f, .86f, T); C[Spin] = 270.f * Deg * std::pow(Clamp01(T / .5f), 1.5f) + (T > .5f ? 90.f * Deg * (1.f - (1.f - Clamp01((T - .5f) / .42f)) * (1.f - Clamp01((T - .5f) / .42f))) : 0.f);
			C[HipY] = 0.f; C[HipZ] = 0.f; Trunk(6.f * (1.f - K), 0.f, 40.f * K, 14.f * (1.f - K), Lerp(26.f, -8.f, K), 0.f, Lerp(40.f, 46.f, K)); C[SpineRoll] = 10.f * Deg * K;
			Feet(Lerp(.34f, .22f, K), Lerp(.10f, -.10f, K), 30.f, Lerp(.42f, .86f, K), Lerp(.26f, .02f, K), 0.f); C[FootRX] = Lerp(.055f, 1.75f, K); C[FootLX] = -.06f;
			Arms(Lerp(60.f, 30.f, K), Lerp(24.f, 74.f, K), Lerp(100.f, 50.f, K), Lerp(60.f, -20.f, K), Lerp(20.f, 52.f, K), Lerp(100.f, 42.f, K)); break;
		}
		case Move::Smash:                                                                        // hangs with the knee at his chest, then drives the heel down with everything behind it
		{
			const float K = Ease(.26f, .46f, T); C[HipY] = 0.f; C[HipZ] = 0.f; Trunk(Lerp(-10.f, -56.f, K), Lerp(0.f, -26.f, K), 0.f, Lerp(-16.f, 12.f, K), Lerp(-20.f, -14.f, K), Lerp(30.f, 34.f, K), 22.f * K);
			Feet(Lerp(.22f, .60f, K), Lerp(-.46f, .20f, K), Lerp(70.f, 40.f, K), Lerp(.92f, .13f, K), Lerp(.40f, .66f, K), Lerp(-10.f, 12.f, K)); C[FootLX] = Lerp(-.06f, -.30f, K); C[FootRX] = .02f; Arms(Lerp(158.f, 24.f, K), Lerp(26.f, 62.f, K), 30.f, Lerp(166.f, -70.f, K), Lerp(26.f, 34.f, K), 22.f); break;
		}
		case Move::Crouch:                                                                       // lands on one knee with a fist on the road, then rises into the run
		{
			const float K = Ease(0.f, .10f, T) * (1.f - Ease(.62f, 1.f, T)); C[HipY] = -.50f * K * L; C[HipZ] = -.06f * L * K; Trunk(10.f + 30.f * K, -14.f * K, 0.f, 8.f + 20.f * K, -16.f * K, -20.f - 14.f * K, 14.f * K);
			Feet(0.f, .34f, 0.f, .10f, -.52f, 62.f); C[ToeRBend] = -40.f * Deg; C[FootLX] = -.14f; C[FootRX] = .14f; Arms(Lerp(20.f, -62.f, K), 20.f + 28.f * K, 30.f, 34.f + 26.f * K, 12.f, 60.f - 48.f * K); break;
		}
		case Move::Stumble:                                                                      // knocked forward, arms out, three quick catching steps
		{
			const float K = Bump(0.f, .16f, .42f, 1.f, T), Shake = std::sin(T * 19.f) * (1.f - T); C[Pitch] += 30.f * Deg * K; C[SpinePitch] += 16.f * Deg * K; C[Roll] += 11.f * Deg * Shake; C[SpineYaw] += 20.f * Deg * Shake; C[HeadPitch] += 10.f * Deg * K; C[HipY] -= .13f * L * K;
			C[ArmLSwing] = Lerp(C[ArmLSwing], (30.f + 40.f * Shake) * Deg, K); C[ArmLOut] = Lerp(C[ArmLOut], 74.f * Deg, K); C[ElbowL] = Lerp(C[ElbowL], 34.f * Deg, K); break;
		}
		case Move::Cheer:                                                                        // the torch goes up as high as it will go
		{
			const float B = std::sin(T * 5.f), K = Ease(0.f, .35f, T); C[HipY] = (-.03f + .02f * B) * L; C[HipZ] = 0.f; Trunk(-4.f * K, -14.f * K, 0.f, -7.f * K + 2.f * B, -8.f * K, -12.f * K, 6.f); Feet(0.f, .12f, 0.f, 0.f, -.16f, 0.f); C[FootLX] = -.10f; C[FootRX] = .12f;
			Arms(-18.f, 30.f, 96.f, 160.f * K, 12.f - 34.f * K, 14.f); break;
		}
		case Move::Fly:                                                                          // stretched out along the air, one hand reaching ahead, the legs trailing and kicking gently
		{
			const float B = std::sin(T * 3.1f), Flat = Ease(0.f, .45f, T), K = .05f * std::sin(T * 6.2f); C[HipY] = (-.10f + .03f * B) * L; C[HipZ] = 0.f; Trunk(Lerp(14.f, 52.f + 3.f * B, Flat), 0.f, 0.f, 10.f, 0.f, Lerp(-14.f, -40.f, Flat), 0.f);
			Feet(Lerp(.30f, .50f + K, Flat), Lerp(-.40f, -.74f, Flat), Lerp(50.f, 88.f, Flat), Lerp(.40f, .66f - K, Flat), Lerp(-.10f, -.56f, Flat), Lerp(40.f, 96.f, Flat)); C[FootLX] = -.09f; C[FootRX] = .09f; C[ToeLBend] = C[ToeRBend] = 12.f * Deg; Arms(Lerp(60.f, 148.f, Flat) + 4.f * B, 22.f, 14.f, 60.f, 20.f, 60.f); break;
		}
		case Move::Surf:                                                                         // side on and low, the front arm feeling for the balance
		{
			const float B = std::sin(T * 5.3f), S = std::sin(T * 2.3f); C[HipY] = (-.30f + .035f * B) * L; C[HipZ] = -.02f * L; Trunk(10.f + 3.f * B, 52.f, 4.f * S, 14.f, -18.f, -10.f, -30.f); C[SpineRoll] = 6.f * S * Deg;
			Feet(0.f, .46f, 0.f, 0.f, -.42f, 0.f); C[FootLX] = -.10f; C[FootRX] = .12f; Arms(28.f + 10.f * S, 78.f + 8.f * B, 22.f, 40.f, 30.f, 60.f); break;
		}
		case Move::Crash:
		{
			const float F = Ease(0.f, .42f, T), Bounce = .10f * std::sin(Pi * Clamp01((T - .40f) / .28f)); C[HipY] = (-.80f * F + Bounce) * L; C[HipZ] = -.75f * F * L; Trunk(-82.f * F, 12.f * F, 0.f, 24.f * F, 0.f, 20.f * F, 14.f * F);
			Feet(.30f * std::sin(Pi * F) + .04f, .45f * F, -50.f * F, .52f * std::sin(Pi * F) + .10f, .16f + .06f * F, -20.f * F); C[FootLX] = -.12f; C[FootRX] = .16f; Arms(-30.f * F, 62.f * F, 30.f, -20.f * F, 70.f * F, 40.f); break;
		}
		case Move::Idle:
		{
			const float B = std::sin(T * 2.1f), S = std::sin(T * .9f); C[HipY] = (-.035f + .006f * B) * L; C[HipZ] = 0.f; Trunk(2.f, 6.f + 2.f * S, 1.5f * S, 1.f + 1.6f * B, -6.f, -2.f - B, -8.f * S); Feet(0.f, .10f, 0.f, 0.f, -.10f, 0.f); C[FootLX] = -.07f; C[FootRX] = .09f;
			Arms(4.f + 2.f * B, 15.f, 24.f, -4.f + 2.f * B, 17.f, 28.f); break;
		}
		}

		// the right arm holds the torch up beside her head; the stride only rocks it
		Held += (In.Torch - Held) * (1.f - std::exp(-12.f * Dt));
		if (In.Now != Move::Cheer && Held > .001f)
		{
			const float Rock = bRun ? std::cos(2.f * Pi * (Cycle - .89f)) : 0.f, Lower = In.Now == Move::Slide ? 34.f : 0.f;
			const float To[4] = { (24.f + 8.f * Rock + Lower) * Deg, (80.f - 5.f * Rock) * Deg, (62.f - 7.f * Rock) * Deg, -72.f * Deg };
			for (size_t i = 0; i < 4; ++i) C[ArmRSwing + i] += (To[i] - C[ArmRSwing + i]) * Held;
			C[SpineYaw] *= 1.f - .35f * Held;
		}

		// the left forearm carries the shield across her side
		if (In.Guard > .001f && In.Now != Move::Surf) { const float K = Smooth01(In.Guard), To[4] = { 42.f * Deg, 34.f * Deg, 88.f * Deg, 20.f * Deg }; for (size_t i = 0; i < 4; ++i) C[ArmLSwing + i] += (To[i] - C[ArmLSwing + i]) * K; }

		// carry the old motion into the new one and let it die away, keeping its speed
		if (In.Now != Last && !bFirst)
		{
			for (size_t i = 0; i < ControlCount; ++i) { float d = Shown[i] - C[i]; if (i == Pitch || i == Spin) d -= 2.f * Pi * std::round(d / (2.f * Pi)); Carry[i] = d; CarrySpeed[i] = Clamp(Speed[i], -9.f, 9.f); }
			CarryT = 0.f;
		}
		Last = In.Now; CarryT += Dt;
		const float W = In.Now == Move::Crash ? 26.f : bRun ? 17.f : 21.f; Controls Now{};
		for (size_t i = 0; i < ControlCount; ++i) Now[i] = C[i] + (CarryT < 1.f ? (Carry[i] + (CarrySpeed[i] + W * Carry[i]) * CarryT) * std::exp(-W * CarryT) : 0.f);
		if (!bFirst && Dt > 1e-5f && CarryT > Dt * .5f) for (size_t i = 0; i < ControlCount; ++i) { Speed[i] = (Now[i] - Shown[i]) / Dt; if ((i == Pitch || i == Spin) && std::fabs(Now[i] - Shown[i]) > Pi) Speed[i] = 0.f; }
		Shown = Now;
		Solve(Now, In, Dt); bFirst = false; return Out;
	}

	void BodyAnimator::Solve(const Controls& C, const AnimInput& In, float Dt)
	{
		const bool bRun = In.Now == Move::Run || In.Now == Move::Stumble;
		auto& Q = Out.Turn; auto& A = Out.At;
		// knees give on landing
		const bool bNowAir = In.Height > .02f; if (bAir && !bNowAir) LandSpeed = -1.5f; bAir = bNowAir;
		LandSpeed += (-420.f * LandDip - 30.f * LandSpeed) * std::min(Dt, .033f); LandDip += LandSpeed * std::min(Dt, .033f);
		// a lane change: head first, then shoulders, then hips, with the whole body tipping into the push
		const Vec3 Root(In.LaneX, In.Height, 0.f); const float Tip = -25.f * Deg * Lean.x, Turn = 24.f * Deg * Twist.x; const Quat Way = RY(Turn + C[Spin]);
		Q[Hips] = Way * RZ(Tip) * RY(C[Yaw]) * RX(C[Pitch]) * RZ(C[Roll]);
		A[Hips] = Root + Way.Rotate(Vec3(0.f, 0.f, C[HipZ])) + Vec3(0.f, R.At[Hips].y + C[HipY] + LandDip * LegLength + Hop.x - Sink.x, 0.f);
		auto Follow = [&](int j, const Quat& World) { const size_t c = static_cast<size_t>(j), p = static_cast<size_t>(JointParent[c]); A[c] = A[p] + Q[p].Rotate(R.At[c] - R.At[p]); Q[c] = World; };
		const Quat Bendy = RY(C[SpineYaw] * .5f + 11.f * Deg * Gaze.x) * RX(C[SpinePitch] * .5f) * RZ(C[SpineRoll] * .5f - Tip * .20f);
		Follow(Spine, Q[Hips] * Bendy); Follow(Chest, Q[Spine] * Bendy);
		const Quat Look = RY(C[HeadYaw] * .5f + 10.f * Deg * Gaze.x - Turn * .3f) * RX(C[HeadPitch] * .5f) * RZ(-Tip * .24f);
		Follow(Neck, Q[Chest] * Look); Follow(Head, Q[Neck] * Look);

		for (int s = 0; s < 2; ++s)
		{
			const float Sign = s ? 1.f : -1.f;
			// arm: hang it straight down first, then swing, spread and bend it
			const size_t Cl = s ? ClavR : ClavL, Up = Cl + 1, Fo = Cl + 2, Ha = Cl + 3, Sw = s ? ArmRSwing : ArmLSwing; const float Swing = C[Sw], Spread = C[Sw + 1] + 26.f * Deg * std::fabs(Lean.x) * (Sign * Lean.x < 0.f ? 1.f : .45f), Elbow = C[Sw + 2] - 16.f * Deg * std::fabs(Lean.x), Inward = C[Sw + 3];
			Follow(static_cast<int>(Cl), Q[Chest] * RY(-Sign * Swing * .16f) * RZ(Sign * std::max(0.f, Spread - 20.f * Deg) * .3f));
			const Quat Upper = Q[Chest] * RZ(Sign * Spread) * RX(-Swing) * RY(-Sign * Inward), Lower = Upper * RX(-Elbow);
			Follow(static_cast<int>(Up), Upper * Quat::FromTo(R.At[Fo] - R.At[Up], Down)); Follow(static_cast<int>(Fo), Lower * Quat::FromTo(R.At[Ha] - R.At[Fo], Down)); Follow(static_cast<int>(Ha), Lower * RX(-8.f * Deg) * Quat::FromTo(R.At[Ha] - R.At[Fo], Down));

			// leg: put the ankle where the motion wants it, and let hip and knee follow
			const size_t Th = s ? ThighR : ThighL, Sh = Th + 1, Ft = Th + 2, To = Th + 3, F0 = s ? FootRX : FootLX;
			A[Th] = A[Hips] + Q[Hips].Rotate(R.At[Th] - R.At[Hips]);
			const Quat Tumble = In.Now == Move::Flip || std::fabs(C[Pitch]) > 100.f * Deg ? RX(C[Pitch] - 12.f * Deg) : Quat();
			Vec3 Goal(R.At[Ft].x * .55f + C[F0] * .45f, C[F0 + 1], C[F0 + 2]);
			if (In.Now == Move::Flip) { const Vec3 Pivot(0.f, R.At[Hips].y, 0.f); Goal = Tumble.Rotate(Goal - Pivot) + Pivot; }
			if (bRun) Goal.y += Hop.x * (bPlanted[static_cast<size_t>(s)] ? 0.f : 1.f);
			if (bRun) Goal.y -= std::max(0.f, Goal.y - R.At[Ft].y) * std::min(.6f, std::fabs(Stride[static_cast<size_t>(s)].x) * 1.9f);      // reach across with a long leg, not a folded one
			Goal = Root + Way.Rotate(Goal) + Vec3(bRun ? Stride[static_cast<size_t>(s)].x : 0.f, 0.f, 0.f);
			const float a = (R.At[Sh] - R.At[Th]).Length(), b = (R.At[Ft] - R.At[Sh]).Length(); Vec3 To_ = Tumble.Inverse().Rotate(Goal - A[Th]);
			// a heel kicked right up to the hip would flip the knee over: keep it on a curve that passes underneath
			const float Room = .48f * LegLength; To_.y = std::min(To_.y, -std::sqrt(std::max(0.f, Room * Room - To_.x * To_.x - To_.z * To_.z))); To_ = Tumble.Rotate(To_);
			const float d = Clamp(To_.Length(), std::fabs(a - b) + .12f, (a + b) * .995f);
			const Vec3 Dir = Unit(To_, Down), HipX = (Way * RY(C[Yaw] * .4f) * RZ(Tip * .4f)).Rotate(AxisX), Hinge = Unit(HipX - Dir * Dot(HipX, Dir), AxisX), Fwd = Cross(Dir, Hinge);
			const float Along = (a * a - b * b + d * d) / (2.f * d), Off = std::sqrt(std::max(0.f, a * a - Along * Along));
			A[Sh] = A[Th] + Dir * Along + Fwd * Off; A[Ft] = A[Th] + Dir * d;
			auto Frame = [](const Vec3& Bone, const Vec3& X) { const Vec3 Y = Unit(Bone, Down) * -1.f, Xo = Unit(X - Y * Dot(X, Y), AxisX); return Quat::Basis(Xo, Y, Cross(Xo, Y)); };
			Q[Th] = Frame(A[Sh] - A[Th], Hinge) * Frame(R.At[Sh] - R.At[Th], AxisX).Inverse(); Q[Sh] = Frame(A[Ft] - A[Sh], Hinge) * Frame(R.At[Ft] - R.At[Sh], AxisX).Inverse();
			Q[Ft] = Way * (In.Now == Move::Flip ? Tumble : Quat()) * RX(C[F0 + 3]); A[To] = A[Ft] + Q[Ft].Rotate(R.At[To] - R.At[Ft]); Q[To] = Q[Ft] * RX(C[F0 + 4]);
		}

		// hair, hood and bag hang on springs: they trail behind speed and overshoot when the body stops short
		for (Loose& S : Loosely)
		{
			const size_t j = S.Which, p = static_cast<size_t>(JointParent[j]); A[j] = A[p] + Q[p].Rotate(R.At[j] - R.At[p]);
			const float h = std::min(Dt, .033f); const Vec3 Moved = bFirst || Dt < 1e-5f ? Vec3() : A[j] - S.LastAt; S.LastAt = A[j];
			const Vec3 Wind(0.f, .15f * S.Drag * In.Speed, -S.Drag * In.Speed); S.Off = S.Off - Moved * .55f;
			S.Vel = S.Vel + ((Wind - S.Off) * S.Stiff - S.Vel * S.Damp) * h; S.Off = S.Off + S.Vel * h;
			const float Len = S.Tip.Length(), O = S.Off.Length(); if (O > Len * S.Most) S.Off = S.Off * (Len * S.Most / O);
			const Vec3 Rest = Q[p].Rotate(S.Tip); Q[j] = Quat::FromTo(Rest, Rest + S.Off) * Q[p];
		}
	}

	TorchHold BodyAnimator::Hold() const
	{
		// mostly upright whatever the wrist does, leaning back a little the faster she goes
		const Vec3 Across = Out.Turn[HandR].Rotate(HeroGripAxis); return { Out.At[HandR] + Out.Turn[HandR].Rotate(HeroGrip - R.At[HandR]), Unit(Across * .28f + Vec3(.22f, .90f, -.05f)) };
	}
}
