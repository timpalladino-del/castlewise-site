#include "TorchTalos.h"
#include "TorchGame.h"

namespace Torch
{
	namespace
	{
		constexpr float Pi = 3.14159265f, Floor = -7.f, Out_ = 15.f, WallFlight = .8f, Wide_ = Course::LaneWidth; constexpr size_t L = 0, R = 1;
		const Vec3 Up(0.f, 1.f, 0.f), XAxis(1.f, 0.f, 0.f), ZAxis(0.f, 0.f, 1.f);
		constexpr size_t Clav[2] = { GClavL, GClavR }, Pad[2] = { GPadL, GPadR }, Upper[2] = { GArmL, GArmR }, Fore[2] = { GForeL, GForeR }, Wrist[2] = { GHandL, GHandR }, Fing[2] = { GFingL, GFingR }, Tip[2] = { GTipL, GTipR }, Thumb[2] = { GThumbL, GThumbR }, Thigh[2] = { GThighL, GThighR }, Shin[2] = { GShinL, GShinR }, Foot[2] = { GFootL, GFootR }, Toe[2] = { GToeL, GToeR };
		const Vec3 NailRest[3] = { Vec3(-1.75f, 21.5f, 2.46f), Vec3(1.75f, 21.5f, 2.46f), Vec3(0.f, 20.2f, 2.60f) };
		constexpr int Passes[3] = { 2, 2, 3 };
		const Blow Plans[3][3][3] = {
			{ { Blow::Wave, Blow::Rock, Blow::Slam }, { Blow::Wave, Blow::Rock, Blow::Last }, { Blow::Wave, Blow::Rock, Blow::Last } },
			{ { Blow::Breath, Blow::Rocks, Blow::Sweep }, { Blow::Wave, Blow::Rocks, Blow::Last }, { Blow::Wave, Blow::Rocks, Blow::Last } },
			{ { Blow::Wave, Blow::Rocks, Blow::Slams }, { Blow::Breath, Blow::Rock, Blow::Sweep }, { Blow::Wave, Blow::Rocks, Blow::Last } } };
		Vec3 Arc(const Vec3& A, const Vec3& B, float K, float High) { return A + (B - A) * K + Vec3(0.f, 4.f * High * K * (1.f - K), 0.f); }
		/// Turns a bone from where it lies at rest to the way it should point, with its joint bending towards Pole.
		Quat Bone(const Vec3& RestWay, const Vec3& RestPole, const Vec3& Way, const Vec3& Pole)
		{
			auto Frame = [](const Vec3& D, const Vec3& P) { const Vec3 Y = Unit(D), X = Unit(Cross(Y, P), XAxis); return Quat::Basis(X, Y, Cross(X, Y)); };
			return Frame(Way, Pole) * Frame(RestWay, RestPole).Inverse();
		}
		/// The elbow or the knee of a limb that reaches from A for C.
		Vec3 Bend(const Vec3& A, Vec3& C, float La, float Lb, const Vec3& Pole)
		{
			const Vec3 D = C - A; const float Far = D.Length(), Most = (La + Lb) * .998f, Len = Clamp(Far, std::fabs(La - Lb) + .2f, Most); const Vec3 Way = Unit(D); if (Far != Len) C = A + Way * Len;
			const float X = (La * La - Lb * Lb + Len * Len) / (2.f * Len), H = std::sqrt(std::max(0.f, La * La - X * X)); const Vec3 P = Unit(Pole - Way * Dot(Pole, Way), XAxis); return A + Way * X + P * H;
		}
		const Vec3 Hang[2] = { Vec3(-6.3f, 14.6f, 2.0f), Vec3(6.3f, 14.6f, 2.0f) };      // the arms at his sides
		float Nearest(float A, float To) { while (A - To > Pi) A -= 2.f * Pi; while (To - A > Pi) A += 2.f * Pi; return A; }
	}

	// ---- where he is ----

	Vec3 Talos::Origin(Game& G) const { Vec3 P = G.World(Root.x, 0.f, Root.z); P.y = Floor + Root.y; return P; }
	Quat Talos::Facing(Game& G) const { return Quat::Axis(Up, Course::Where(Root.z, G.Branch).Heading + Yaw); }
	Vec3 Talos::ToBody(Game& G, const Vec3& W) const { return Facing(G).Inverse().Rotate(W - Origin(G)); }
	Vec3 Talos::ToRoad(Game& G, const Vec3& W) const { Vec3 P(Root.x, 0.f, Root.z); for (int i = 0; i < 4; ++i) { const Spot F = Course::Where(P.z, G.Branch); const Vec3 D = W - F.Pos; P.x = Dot(D, F.Right); P.y = D.y; P.z += Dot(D, F.Ahead); } return P; }
	Vec3 Talos::Nail(int i, Vec3& Out) const { const Vec3& N = NailRest[i]; Out = Turn[GChest].Rotate(Unit(Vec3(N.x * .10f, .06f, 1.f))); return At[GChest] + Turn[GChest].Rotate(N - GiantRest[GChest]); }
	Vec3 Talos::Eye(int i) const { return At[GHead] + Turn[GHead].Rotate(Vec3(i ? .62f : -.62f, 26.75f, 2.05f) - GiantRest[GHead]); }
	Vec3 Talos::Mouth() const { return At[GHead] + Turn[GHead].Rotate(Vec3(0.f, 25.6f, 2.5f) - GiantRest[GHead]); }
	Vec3 Talos::Palm() const { return At[GHandR] + Turn[GHandR].Rotate(Vec3(1.15f, -.95f, .45f)); }
	/// A point on top of his right arm, 0 at the wrist and 1 at the shoulder.
	Vec3 Talos::Crown(float U) const { const Vec3 A = At[GHandR], B = At[GForeR], C = At[GArmR]; const float K = U * 2.f; const Vec3 P = K < 1.f ? Lerp(A, B, K) : Lerp(B, C, K - 1.f), Way = Unit(C - A), Side = Unit(Cross(Up, Way), XAxis); return P + Unit(Cross(Way, Side)) * (1.25f + .25f * U); }
	float Talos::In(const Game& G, float Along) const { return (Along - G.S) / std::max(7.f, G.Speed()); }
	const Blow* Talos::Plan(int& Count) const { Count = Passes[Round]; return Plans[Round][std::min(Pass, 2)]; }

	void Talos::Reset()
	{
		*this = Talos(); bShown = true; Root = Vec3(Out_ + 2.f, 0.f, Course::HarbourAt + 232.f); gRoot.Reset(Root.x); Yaw = Pi; Turn.fill(Quat()); At = GiantRest; for (size_t s = 0; s < 2; ++s) Hand[s].P = Hang[s]; Hand[R].P = Vec3(5.3f, 29.9f, 2.f); Hand[R].Palm = 1.f; Relax();
	}

	const char* Talos::Label() const
	{
		if (Now != Phase::Fight || Doing != Beat::Ground) return ""; int N; const Blow B = Plan(N)[std::min(Step_, 2)]; return B == Blow::Wave ? "JUMP!" : B == Blow::Breath || B == Blow::Sweep ? "SLIDE!" : B == Blow::Last ? "" : "DODGE!";
	}

	void Talos::Start(Game& G, int FromRound)
	{
		Warn = Warning(); Fire = FireWall(); HeroS = G.S; Round = FromRound; Pass = 0;
		if (!FromRound) { Go(Phase::Intro); G.Say("rumble", .8f); return; }
		for (int i = 0; i < FromRound; ++i) bNail[i] = false; Heat = .33f * static_cast<float>(FromRound); Awake = 1.f; Root = Vec3(Out_, 0.f, G.S - 24.f); gRoot.Reset(Out_); Yaw = 0.f; Hand[R].Palm = 0.f; Hand[R].P = Hang[R]; Go(Phase::Fight); G.Say("giant"); Launch(G, Vec3(Out_, 0.f, G.S + 90.f), 2.1f, 22.f, Passes[Round] == 1 ? 112.f : 82.f);
	}

	// ---- moving him about ----

	void Talos::Relax()
	{
		const float B = std::sin(Clock * 1.5f); Aim = Trunk(); Aim.Bend = .10f + .02f * B; Aim.Crouch = .35f; QuickB = 5.f; LiftFeet = 0.f; Spread = 0.f;
		for (size_t s = 0; s < 2; ++s) { Hand[s].To = Hang[s] + Vec3(0.f, .15f * B, .2f * std::sin(Clock * .9f + static_cast<float>(s))); Hand[s].CurlTo = .55f; Hand[s].Quick = 5.f; Hand[s].PalmTo = 0.f; Hand[s].bExact = Hand[s].bLean = false; }
	}
	void Talos::FaceYaw(float To, float Quick, float Dt) { Yaw = Nearest(Yaw, To); Yaw += (To - Yaw) * (1.f - std::exp(-Quick * Dt)); }
	void Talos::Face(float Across, float Along, float Quick, float Dt) { FaceYaw(std::atan2(Across - Root.x, Along - Root.z), Quick, Dt); }

	void Talos::Launch(Game& G, const Vec3& To, float Long, float High, float Lead)
	{
		Doing = Beat::Air; AirFrom = Root; AirTo = To; AirT = 0.f; AirLong = Long; AirHigh = High; AirLead = Lead; YawFrom = Yaw; G.Say("splash", .9f); G.Say("whoosh"); G.Kick(.5f); Vec3 W = Origin(G); W.y = 0.f; G.Burst("geyser", W, 2.6f);
	}

	/// Up, over her and down again in front, turning in the air so that he comes down facing her.
	void Talos::TickAir(Game& G, float Dt)
	{
		AirT += Dt; const float K = Clamp01(AirT / AirLong), Left = AirLong - AirT; if (AirLead > 0.f && K < .8f) { const float Want = G.S + G.Speed() * Left + AirLead; AirTo.z += (Want - AirTo.z) * (1.f - std::exp(-6.f * Dt)); }
		const float Bow = AirFrom.z < G.S ? -7.5f * std::sin(Pi * K) : 0.f; Root = Vec3(Lerp(AirFrom.x, AirTo.x, K) + Bow, 4.f * AirHigh * K * (1.f - K), Lerp(AirFrom.z, AirTo.z, K)); gRoot.Reset(Root.x);
		const float Spin = Smooth01((K - .30f) / .48f), From = Nearest(YawFrom, Pi), Way = From > Pi ? -1.f : 1.f; (void)Way; Yaw = Lerp(From, Pi, Spin);
		const float Tuck = std::sin(Pi * Clamp01(K * 1.1f)), Drop = Smooth01((K - .62f) / .3f); QuickB = 9.f; Aim.Crouch = 0.f; Aim.Bend = .55f * Tuck - .15f * Drop; LiftFeet = 5.5f * Tuck * (1.f - .6f * Drop); Spread = .8f * Drop;
		for (size_t s = 0; s < 2; ++s) { const float Sg = s ? 1.f : -1.f; Hand[s].Quick = 9.f; Hand[s].CurlTo = 1.f; Hand[s].To = K < .30f ? Vec3(Sg * 5.5f, 29.f, 2.5f) : Drop > 0.f ? Vec3(Sg * 9.6f, 27.f, 1.f) : Vec3(Sg * 8.5f, 22.5f, 5.f); }
		if (K >= 1.f) Land(G);
	}

	void Talos::Land(Game& G)
	{
		Root = Vec3(AirTo.x, 0.f, AirTo.z); gRoot.Reset(Root.x); Yaw = Pi; Doing = Beat::Ground; GroundT = 0.f; StandS = Root.z; Step_ = 0; bAimed = bStruck = bToldWall = bHeld = bSecond = bGrabbed = false; gCrouch.x = 3.f; gCrouch.v = 24.f; gBend.v = 4.f; G.Say("smash"); G.Say("splash"); G.Say("rumble", .8f);
		for (float s : { -1.f, 1.f }) { Vec3 W = Origin(G) + Facing(G).Rotate(Vec3(3.6f * s, 0.f, 0.f)); W.y = 0.f; G.Burst("geyser", W, 3.2f); }
		if (Now == Phase::Over || Now == Phase::Breather) { Doing = Beat::Kneel; G.Kick(.45f); return; }
		G.Kick(1.f); G.Hold(.35f, .18f); G.Burst("crash", G.World(4.6f, .3f, StandS - 2.f), 2.2f); int N; const Blow* B = Plan(N); if (B[0] == Blow::Wave) { Fire = FireWall(); Fire.bOn = Fire.bStone = true; Fire.S = StandS - (B[2] == Blow::Last ? 42.f : 3.f); if (B[2] == Blow::Last) for (float k : { 10.f, 21.f, 32.f, 41.f }) G.Burst("crash", G.World(k > 40.f ? 0.f : 3.f, .2f, StandS - k), 1.2f); }
	}

	// ---- the fight ----

	void Talos::Push(Game& G, const char* Big, const char* Small, float Life, Swipe Show) { G.Tell(Big, Small, Life, Show, 1); G.Say("warn", .8f); }

	void Talos::Hit(Game& G, size_t s, float Across, float Along)
	{
		(void)s; G.Say("smash"); G.Say("hit", .6f); G.Kick(.85f); G.Burst("crash", G.World(Across, .3f, Along), 1.7f); for (int i = -1; i <= 1; ++i) G.Burst("shatter", G.World(Across + .8f * static_cast<float>(i), .1f, Along + .5f), .9f);
	}

	/// He dips a hand in the sea, comes up with a rock, and throws it at the lane she is in, or at two of them.
	void Talos::Throw(Game& G, float I, bool bTwo, float Dt)
	{
		const float W = 1.45f * G.Gentle(), Along = G.S + I * std::max(7.f, G.Speed()); Arm& H = Hand[L];
		if (!bStruck && I > W) { if (GroundT > .45f) { H.To = Vec3(-7.2f, 7.4f, 4.5f); H.Quick = 6.5f; H.CurlTo = .15f; Aim.Crouch = 4.2f; Aim.Bend = .62f; Aim.Lean = -.20f; Aim.Twist = .25f; QuickB = 6.f; } if (!bGrabbed && GroundT > 1.05f) { bGrabbed = true; Vec3 P = At[GHandL]; P.y = 0.f; G.Burst("splash", P, 2.f); G.Say("splash", .6f); } }
		else if (!bStruck)
		{
			if (!bAimed)
			{
				bAimed = true; Target = G.Lane; Safe = bTwo ? (Target ? 0 : (G.Rng.Index(2) ? 1 : -1)) : 0; int n = 0; for (Stone& S : Rocks) S = Stone(); for (int l = -1; l <= 1; ++l) { const bool bHere = bTwo ? l != Safe : l == Target; Warn.Lane[l + 1] = bHere; if (bHere && n < 2) { Rocks[static_cast<size_t>(n)].Lane = l; Rocks[static_cast<size_t>(n)].Size = bTwo ? .92f : 1.15f; ++n; } }
				Push(G, bTwo ? "ROCKS! FIND THE GAP!" : "ROCK! LEAVE THE RED LANE!", bTwo ? "Gold is safe" : "", W - .1f, bTwo ? (Safe < Target ? Swipe::Left : Swipe::Right) : Target > 0 ? Swipe::Left : Target < 0 ? Swipe::Right : Swipe::Left); G.Say("giant", .45f);
			}
			bGrabbed = true; Warn.bOn = I > -.02f; Warn.Heat = Clamp01(1.f - I / W); Menace = Clamp01(1.f - I / W); constexpr float Free = .74f;
			if (G.bLearning && !G.IsAsking() && I < W * .5f && LearnedB[static_cast<int>(bTwo ? Blow::Rocks : Blow::Rock)] < 1) { ++LearnedB[static_cast<int>(bTwo ? Blow::Rocks : Blow::Rock)]; if (Warn.Lane[G.Lane + 1]) G.AskMove(bTwo ? "FIND THE GAP!" : "LEAVE THE RED LANE!", bTwo ? "Gold is safe" : "That is where it will land", bTwo ? (Safe < G.Lane ? AskLeft : AskRight) : G.Lane > 0 ? AskLeft : G.Lane < 0 ? AskRight : AskLeft | AskRight); }
			if (I > Free + .16f) { H.To = Vec3(-6.2f, 27.3f, -4.6f); H.Quick = 9.f; H.CurlTo = .5f; Aim.Twist = -.55f; Aim.Bend = -.16f; Aim.Crouch = 1.f; QuickB = 8.f; Hand[R].To = Vec3(5.2f, 21.5f, 7.4f); Hand[R].Quick = 7.f; }
			else { H.To = Vec3(-2.6f, 23.5f, 8.2f); H.Quick = 24.f; H.CurlTo = .1f; Aim.Twist = .60f; Aim.Bend = .46f; Aim.Crouch = 1.4f; QuickB = 13.f; }
			const Vec3 Held = At[GHandL] + Turn[GHandL].Rotate(Vec3(-1.6f, -1.1f, .6f)); int n = 0;
			for (Stone& S : Rocks) if (S.Lane != 0 || S.Size > 0.f)
			{
				if (bTwo ? n > 1 : n > 0) break; ++n; if (I > Free) { S.bOn = true; S.P = S.From = Held + Vec3(0.f, bTwo ? 1.1f * static_cast<float>(n - 1) : 0.f, 0.f); S.Turn = Turn[GHandL]; continue; }
				if (!S.bFree) { S.bFree = true; if (n == 1) { G.Say("whoosh"); G.Say("giant", .35f); } } const float K = Clamp01(1.f - I / Free); S.To = G.World(static_cast<float>(S.Lane) * Wide_, .8f, Along); S.P = Arc(S.From, S.To, K, 2.6f); S.Turn = Quat::Axis(Unit(Vec3(1.f, .3f, static_cast<float>(n) - 1.5f)), K * 7.f);
			}
			if (I <= 0.f) { bStruck = true; Warn.bOn = false; for (Stone& S : Rocks) if (S.bOn) { S.bOn = false; Hit(G, L, static_cast<float>(S.Lane) * Wide_, Along + .6f); } bool bHit = false; for (int l = -1; l <= 1; ++l) bHit |= Warn.Lane[l + 1] && std::fabs(G.X.x - static_cast<float>(l) * Wide_) < 1.15f; Judge(G, bHit, static_cast<float>(G.Lane) * Wide_); }
		}
		else { Aim.Bend = .3f; H.Quick = 5.f; } (void)Dt;
	}

	/// A fist, raised behind his head and brought down on one lane.
	void Talos::Strike(Game& G, size_t s, float I, int Lane, float Along, float Dt)
	{
		Arm& H = Hand[s]; const float Sg = s ? 1.f : -1.f, W = 1.05f * G.Gentle(); constexpr float Fall = .20f; (void)Dt;
		const Vec3 Mark = G.World(static_cast<float>(Lane) * Wide_, .75f, Along), Wr = Mark - Unit(Mark - At[Upper[s]]) * 1.75f; Face(static_cast<float>(Lane) * Wide_, Along, 6.f, Dt); Aim.Twist = Sg * -.25f;
		if (I > Fall) { const float K = Clamp01(1.f - (I - Fall) / W); H.To = Vec3(Sg * (5.6f - 1.5f * K), 28.6f + .8f * K, -1.5f - 2.5f * K); H.Quick = 8.f; H.CurlTo = 1.f; Aim.Bend = -.22f * K; Aim.Crouch = .5f; QuickB = 7.f; StrikeFrom = At[Wrist[s]]; return; }
		const float K = Clamp01(1.f - I / Fall); H.bExact = I > -.34f; H.CurlTo = 1.f; if (H.bExact) { const Vec3 P = Lerp(StrikeFrom, Wr, K * K) + Vec3(0.f, 2.2f * std::sin(Pi * K), 0.f); H.To = ToBody(G, P); gReach.To(1.f, 20.f, Dt); } else { H.To = Hang[s] + Vec3(0.f, 4.f, 4.f); H.Quick = 6.f; } Aim.Bend = .5f; Aim.Twist = Sg * .35f; QuickB = 15.f;
	}

	/// His whole forearm, low across all three lanes.
	void Talos::Rake(Game& G, float I, float Along, float Dt)
	{
		Arm& H = Hand[R]; const float W = 1.2f * G.Gentle(); Face(0.f, Along, 6.f, Dt);
		if (I > .34f) { const float K = Clamp01(1.f - (I - .34f) / W); H.bExact = false; H.To = ToBody(G, G.World(1.5f, 6.5f + 2.f * K, Along + 9.f + 4.f * K)); H.Quick = 7.f; H.CurlTo = .3f; Aim.Twist = .45f * K; Aim.Crouch = 3.f * K; QuickB = 7.f; StrikeFrom = At[GHandR]; return; }
		const float K = Clamp01((.34f - I) / .62f), E = Smooth01(K); const Vec3 To = G.World(-2.6f - 1.2f * std::sin(Pi * K), 2.75f + 5.f * Clamp01(K * 2.4f - 1.5f), Along + Lerp(9.f, -11.f, E)); H.bExact = K < .8f; H.To = ToBody(G, Lerp(StrikeFrom, To, Clamp01(K * 5.f))); H.Quick = 12.f; H.CurlTo = .4f; gReach.To(1.f, 16.f, Dt); Aim.Twist = Lerp(.4f, -.6f, E); Aim.Crouch = 3.5f; QuickB = 12.f;
	}

	void Talos::Ground(Game& G, float Dt)
	{
		GroundT += Dt; int N; const Blow* P = Plan(N); const bool bLast = P[2] == Blow::Last; const float RockAt = StandS - (bLast ? 57.f : 28.f), NearAt = StandS - 6.5f; Face(G.X.x, G.S, 2.6f, Dt);
		if (GroundT < .7f) { Aim.Crouch = 4.8f * (1.f - GroundT / .7f); Aim.Bend = .5f * (1.f - GroundT / .7f); for (size_t s = 0; s < 2; ++s) { Hand[s].To = Vec3(s ? 8.3f : -8.3f, 15.5f, 3.5f); Hand[s].CurlTo = 1.f; Hand[s].Quick = 8.f; } }
		if (P[0] == Blow::Breath && !bHeld)
		{	// he draws breath, and the furnace in him comes out
			const float K = Clamp01((GroundT - .35f) / .6f); if (GroundT > .35f) { Aim.Bend = -.34f * K; Aim.Crouch = 1.f; for (size_t s = 0; s < 2; ++s) Hand[s].To = Vec3(s ? 8.f : -8.f, 18.f, -2.5f); Breathing = std::max(Breathing, .6f * K); } if (K >= 1.f) { bHeld = true; Breathing = 1.f; Fire = FireWall(); Fire.bOn = Fire.bHigh = true; Fire.S = StandS - 9.f; G.Say("fire"); G.Say("giant", .8f); G.Kick(.5f); Root.y = 0.f; }
		}
		if (Fire.bOn && !bToldWall && Fire.S - G.S < 34.f) { bToldWall = true; Push(G, Fire.bHigh ? "FIRE! SLIDE!" : "THE ROAD! JUMP!", "", 1.1f, Fire.bHigh ? Swipe::Down : Swipe::Up); }
		if (Breathing > .4f && bHeld && GroundT < 1.9f) { Aim.Bend = .42f; QuickB = 9.f; }
		if (Step_ == 0) { Step_ = 1; }
		if (Step_ == 1) { const float I = In(G, RockAt); if (!Fire.bOn || Fire.bJudged || I > 1.45f * G.Gentle() || bAimed) { if (P[0] != Blow::Breath || GroundT > 1.5f) Throw(G, I, P[1] == Blow::Rocks, Dt); } if (bStruck && I < -.32f) { Step_ = 2; bAimed = bStruck = bSnarled = false; Menace = 0.f; if (bLast) { StuckS = StandS - 7.f; bLanded = false; Go(Phase::Stuck); return; } } }
		if (Step_ == 2)
		{
			const float I = In(G, NearAt), W = 1.25f * G.Gentle();
			if (P[2] == Blow::Sweep)
			{
				SlideIn = bStruck ? 99.f : I; Warn.bOn = false; if (!bAimed && I < W) { bAimed = true; Push(G, "HIS ARM! SLIDE!", "", W, Swipe::Down); G.Say("giant", .5f); } if (!bStruck) { Menace = Clamp01(1.f - I / W); Warn.bOn = I < W; Warn.Heat = Menace; for (bool& l : Warn.Lane) l = false; }
				if (G.bLearning && !G.IsAsking() && I < .30f && LearnedB[static_cast<int>(Blow::Sweep)] < 1) { ++LearnedB[static_cast<int>(Blow::Sweep)]; if (!G.IsSliding()) G.AskMove("SLIDE UNDER HIS ARM!", "It sweeps the whole road", AskDown); }
				Rake(G, I, NearAt, Dt); if (I <= 0.f && !bStruck) { bStruck = true; Warn.bOn = false; G.Say("whoosh"); G.Say("hit", .5f); G.Kick(.6f); G.Burst("crash", G.World(-4.7f, .5f, NearAt), 1.2f); Judge(G, !G.IsSliding(), static_cast<float>(G.Lane) * Wide_); }
			}
			else
			{
				const bool bTwo = P[2] == Blow::Slams; const float At_ = NearAt + (bSecond ? 10.f : 0.f), J = In(G, At_), Wn = bSecond ? .62f : W; const size_t s = bSecond ? L : R;
				if (!bAimed && J < Wn) { bAimed = true; Target = G.Lane; for (int l = -1; l <= 1; ++l) Warn.Lane[l + 1] = l == Target; Push(G, bSecond ? "AGAIN! MOVE!" : "HIS FIST! MOVE!", "", Wn, Target > 0 ? Swipe::Left : Target < 0 ? Swipe::Right : Swipe::Left); }
				if (bAimed && !bStruck) { Warn.bOn = true; Warn.Heat = Menace = Clamp01(1.f - J / Wn); if (G.bLearning && !G.IsAsking() && J < Wn * .45f && LearnedB[static_cast<int>(Blow::Slam)] < 1) { ++LearnedB[static_cast<int>(Blow::Slam)]; if (G.Lane == Target) G.AskMove("LEAVE THE RED LANE!", "That is where his fist comes down", Target > 0 ? AskLeft : Target < 0 ? AskRight : AskLeft | AskRight); } }
				Strike(G, s, J, bAimed ? Target : G.Lane, At_ + .9f, Dt);
				if (J <= 0.f && !bStruck) { bStruck = true; Warn.bOn = false; Hit(G, s, static_cast<float>(Target) * Wide_, At_ + .9f); Judge(G, std::fabs(G.X.x - static_cast<float>(Target) * Wide_) < 1.2f, static_cast<float>(G.Lane) * Wide_); }
				if (bTwo && !bSecond && bStruck && J < -.10f) { bSecond = true; bAimed = bStruck = false; }
			}
			if (bStruck && I < (P[2] == Blow::Slams ? -1.05f : -.42f)) { Doing = Beat::Crouch; GroundT = 0.f; SlideIn = 99.f; Warn = Warning(); }
		}
		if (bStruck) Menace = MoveTowards(Menace, 0.f, 3.f * Dt);
	}

	/// The end of a round: his fist goes through the road and stays there, and she runs up his arm to the next nail.
	void Talos::Finisher(Game& G, float Dt)
	{
		const Vec3 Mark = G.World(0.f, .25f, StuckS); const float Struggle = .10f * std::sin(Clock * 23.f) + .07f * std::sin(Clock * 37.f); const float NearX = 12.2f; gRoot.To(Now <= Phase::Kicks ? NearX : gRoot.x, 5.f, Dt); Root.x = gRoot.x;
		auto Pinned = [&]() { Arm& H = Hand[R]; H.bExact = true; H.CurlTo = 1.f; H.To = ToBody(G, StuckAt); gReach.To(1.f, 14.f, Dt); Hand[L].To = ToBody(G, Lerp(At[GHandR], At[GForeR], .55f) + Vec3(0.f, .9f, 0.f)) + Vec3(Struggle, 0.f, 0.f); Hand[L].Quick = 7.f; Hand[L].CurlTo = .6f; Aim.Lean = .6f * Struggle; Aim.Crouch = 1.5f + 2.f * Struggle; Aim.Bend = .25f + .5f * Struggle; Face(0.f, StuckS, 5.f, Dt); };
		switch (Now)
		{
		case Phase::Stuck: case Phase::Prompt:
		{
			if (Now == Phase::Stuck && T < .95f)
			{	// Pip is at his eyes: he swings with everything he has, and misses
				if (!bSnarled) { bSnarled = true; G.Tell("PIP GOES FOR HIS EYES!", "", 1.1f, Swipe::None, 2); G.Say("screech"); G.Say("giant", .9f); } Arm& H = Hand[R]; H.CurlTo = 1.f; Face(0.f, StuckS, 5.f, Dt); gLookY.v += 26.f * std::sin(T * 21.f) * Dt * 6.f;
				if (T < .72f) { H.To = Vec3(3.6f, 29.6f, -3.6f); H.Quick = 9.f; Aim.Bend = -.30f; Aim.Crouch = .2f; QuickB = 8.f; StrikeFrom = At[GHandR]; Hand[L].To = Vec3(-3.f, 25.5f, 4.5f); Hand[L].Quick = 9.f; } else { const float K = Clamp01((T - .72f) / .23f); StuckAt = Mark - Unit(Mark - At[GArmR]) * 1.6f; H.bExact = true; H.To = ToBody(G, Lerp(StrikeFrom, StuckAt, K * K) + Vec3(0.f, 2.5f * std::sin(Pi * K), 0.f)); Aim.Bend = .6f; QuickB = 15.f; gReach.To(1.f, 20.f, Dt); }
			}
			else { if (!bLanded) StuckAt = Mark - Unit(Mark - At[GArmR]) * 1.5f; Pinned(); }
			if (Now == Phase::Stuck)
			{
				if (!bLanded && T > .95f) { bLanded = true; G.Hold(.30f, .45f); Hit(G, R, 0.f, StuckS); G.Burst("crash", G.World(0.f, .4f, StuckS - .5f), 2.8f); G.Say("rumble", .7f); G.Kick(1.f); G.Tell("HIS FIST IS STUCK!", "Grab the lightning", 1.7f, Swipe::None, 2); G.Drop(Kind::Bolt, G.S + 13.f, G.X.x); }
				if (bLanded && !G.IsDashing() && StuckS - G.S < 22.f) G.StartDash(6.f);
				Reach = Clamp01(1.f - (StuckS - G.S - 13.5f) / 30.f); if (bLanded && StuckS - G.S < 13.5f) { Go(Phase::Prompt); if (G.bLearning && Round == 0) G.AskMove("JUMP ON HIS FIST!", "Run up his arm and kick out the nail", AskUp); else { G.Hold(.22f, 2.f); G.Tell("JUMP!", "Run up his arm", 2.f, Swipe::Up, 2); } }
			}
			else if (T > .30f || StuckS - G.S < 6.f) { Go(Phase::Leap); G.Hold(1.f, 0.f); G.Say("jump"); FromS = G.S; FromX = G.X.x; FromY = G.Y; }
			break;
		}
		case Phase::Leap: { Pinned(); const float K = Clamp01(T / .46f); const Vec3 P = Arc(Vec3(FromX, FromY, FromS), ToRoad(G, Crown(.06f)), K, 1.9f); G.Carry(Move::Jump, K, P.z, P.x, P.y); if (K >= 1.f) { Go(Phase::Climb); G.Say("land"); G.Burst("spark", G.World(P.x, P.y, P.z), .8f); } break; }
		case Phase::Climb: { Pinned(); const float K = Clamp01(T / .80f); const Vec3 P = ToRoad(G, Crown(Lerp(.06f, .93f, K))); G.Carry(Move::Run, 0.f, P.z, P.x, P.y); Apex = P; if (K >= 1.f) { Go(Phase::Spring); Kick = 0; bLanded = false; G.Say("jump"); G.Say("giant"); G.Kick(.5f); G.Burst("crash", G.World(0.f, .3f, StuckS), 1.6f); } break; }
		case Phase::Spring: case Phase::Kicks:
		{	// he tears his fist out of the road and rears up, and there in front of her is the nail
			const float Shove = Now == Phase::Kicks && T > .25f ? 1.f - Clamp01((T - .25f) / .26f) : 0.f; FaceYaw(Pi + .10f, 9.f, Dt); QuickB = 11.f; Aim.Bend = -.16f - .34f * Shove; Aim.Crouch = .4f; Aim.Z = -1.6f * Shove; Aim.Twist = (Kick % 2 ? .28f : -.28f) * Shove; for (size_t s = 0; s < 2; ++s) { Hand[s].To = Vec3(s ? 9.2f : -9.2f, 22.f + 2.5f * Shove, -1.f - Shove); Hand[s].Quick = 9.f; Hand[s].CurlTo = .15f; }
			Vec3 Way; const Vec3 N = Nail(Round, Way), Hang_ = ToRoad(G, N) + Vec3(0.f, -1.02f, -1.75f);
			if (Now == Phase::Spring) { const float K = Clamp01(T / .62f); const Vec3 P = Arc(Apex, Hang_, K, 2.2f); G.Carry(Move::Flip, K, P.z, P.x, P.y); if (K >= 1.f) { Go(Phase::Kicks); bLanded = false; } break; }
			const int Many = Round == 2 ? 3 : 1; const bool bLast = Kick == Many - 1; constexpr float Long = .50f; const Move M = bLast ? (Round == 0 ? Move::SpinKick : Move::Smash) : Kick == 0 ? Move::Uppercut : Move::SpinKick; const float K = Clamp01(T / Long), Recoil = std::sin(Pi * Clamp01((K - .5f) * 2.f)); G.Carry(M, K, Hang_.z - 1.1f * Recoil + .55f * std::sin(Pi * K), Hang_.x, Hang_.y + (M == Move::Uppercut ? .7f : .2f) * std::sin(Pi * K)); Apex = Vec3(Hang_.x, Hang_.y, Hang_.z);
			if (!bLanded && K >= .5f)
			{
				bLanded = true; G.Hold(.06f, .11f); G.Kick(bLast ? 1.f : .6f); G.Say("hit"); G.Say("gong", bLast ? 1.f : .6f); G.Say(bLast ? "yell" : "effort", .9f); G.Gain(bLast ? 2500 : 500, bLast ? "NAIL OUT!" : ""); G.Burst(bLast ? "blow" : "hit", N, bLast ? 2.f : 1.2f); G.Tell(bLast ? "NAIL OUT!" : Kick == 0 ? "ONE!" : "TWO!", "", bLast ? 1.2f : .5f, Swipe::None, 2);
				if (bLast) { bNail[Round] = false; Stone& F = Loose[static_cast<size_t>(Round)]; F = Stone(); F.bOn = F.bFree = true; F.P = N; F.V = Way * 13.f + Vec3(-6.f, 9.f, 0.f); F.Turn = Turn[GChest]; G.Burst("molten", N, 1.5f); G.Say("giant"); G.Hold(.16f, .42f); }
			}
			if (K >= 1.f) { bLanded = false; if (bLast) { Go(Phase::Land); } else { ++Kick; T = 0.f; } }
			break;
		}
		case Phase::Land:
		{	// she kicks herself off his chest and comes down on the road again; he staggers back through the water
			FaceYaw(Pi, 4.f, Dt); gRoot.To(20.f, 2.6f, Dt); Root.x = gRoot.x; Aim.Bend = -.30f + .5f * Clamp01(T); Aim.Lean = -.16f; Aim.Crouch = 1.5f; if (T > .55f) { Hand[R].To = ToBody(G, At[GChest]) + Vec3(.9f, 1.6f, 4.0f); Hand[R].CurlTo = .3f; } else { Hand[R].To = Vec3(9.8f, 24.f, -3.f); Hand[R].CurlTo = .1f; } Hand[L].To = Vec3(-9.5f, 21.f, -3.f); QuickB = 7.f;
			const float K = Clamp01(T / .95f), Fall = Clamp01(T / .66f); const Vec3 P(Lerp(Apex.x, 0.f, Smooth01(Fall)), Apex.y + 5.5f * Fall * (1.f - Fall) - Apex.y * Fall * Fall, Apex.z + 11.f * K); G.Carry(Fall < 1.f ? Move::Flip : Move::Crouch, Fall < 1.f ? Fall : (T - .66f) / .5f, P.z, P.x, std::max(0.f, P.y));
			if (!bLanded && Fall >= 1.f) { bLanded = true; G.Say("land"); G.Kick(.35f); G.Burst("land", G.World(0.f, .05f, P.z), 1.3f); Vec3 W = Origin(G); W.y = 0.f; G.Burst("geyser", W, 2.2f); }
			if (K >= 1.f) { Go(Phase::Breather); Reach = 0.f; const int Left = 2 - Round; G.Tell(Left == 2 ? "TWO NAILS LEFT" : Left == 1 ? "ONE NAIL LEFT" : "TALOS IS FREE!", Left == 2 ? "Now the furnace is open" : Left == 1 ? "The one over his heart" : "Zeus cannot make him do anything now", 2.2f, Swipe::None, Left ? 1 : 2); G.Say(Left ? "giant" : "clear"); }
			break;
		}
		default: break;
		}
	}

	/// Nobody gives him orders any more. He goes ahead of her to the end of the mole, kneels down and holds out his hand.
	void Talos::Home(Game& G, float Dt)
	{
		Kind_ = MoveTowards(Kind_, 1.f, .5f * Dt); Heat = MoveTowards(Heat, .35f, .2f * Dt); const float Lit = G.IsHome() ? G.StateFor - .9f : -1.f;
		if (Lit < 0.f)
		{	// down on one knee, his palm open on the stones in front of her
			FaceYaw(Pi, 5.f, Dt); Kneel_ = MoveTowards(Kneel_, 1.f, .9f * Dt); QuickB = 3.4f; Aim.Crouch = 6.2f; Aim.Bend = .34f; Arm& H = Hand[R]; H.bLean = true; gReach.To(1.f, 2.2f, Dt); H.To = ToBody(G, G.World(.8f, 1.35f + .05f * std::sin(Clock * 1.3f), Course::HarbourEnd + 15.6f)); H.Quick = 3.6f; H.CurlTo = .10f; H.PalmTo = 1.f; Hand[L].To = Vec3(-6.5f, 11.f, 6.f); Hand[L].Quick = 3.6f; Hand[L].CurlTo = .4f; return;
		}
		Doing = Beat::Tower; Kneel_ = MoveTowards(Kneel_, 0.f, .45f * Dt); const float K = Smooth01((Lit - .5f) / 2.6f); QuickB = 2.4f; Aim.Crouch = 6.2f * (1.f - K); Aim.Bend = .34f * (1.f - K) - .05f * K; Arm& H = Hand[R]; H.bLean = true; gReach.To(1.f - K, 4.f, Dt); H.Quick = 3.2f; H.CurlTo = .12f; H.PalmTo = 1.f; const Vec3 Low = ToBody(G, G.World(.8f, 1.6f, Course::HarbourEnd + 15.6f)); H.To = Lerp(Low, Vec3(5.3f, 29.9f, 2.f), K) + Vec3(0.f, 0.f, 5.f * std::sin(Pi * K)); if (Lit > 3.f) Hand[L].To = Hang[L];
	}

	void Talos::Tick(Game& G, float Dt)
	{
		if (!bShown) return; T += Dt; Clock += Dt; HeroS = G.S; TickWall(G, Dt, WallFlight); Relax(); Breathing = MoveTowards(Breathing, 0.f, .9f * Dt); const Vec3 Her = G.World(G.X.x, G.Y + 1.2f, G.S); Look = Her;
		for (Stone& N : Loose) if (N.bOn) { N.Age += Dt; N.V.y -= 24.f * Dt; N.P = N.P + N.V * Dt; N.Turn = Quat::Axis(Unit(Vec3(1.f, .4f, .2f)), 9.f * Dt) * N.Turn; if (N.P.y < -2.f) { N.bOn = false; G.Burst("splash", Vec3(N.P.x, 0.f, N.P.z), 1.f); } }
		auto At_ = [&](float When) { return T >= When && T - Dt < When; };
		switch (Now)
		{
		case Phase::Away: break;
		case Phase::Intro:
			Awake = MoveTowards(Awake, T > Wakes_ ? 1.f : 0.f, 5.f * Dt); if (At_(Wakes_)) { G.Say("gong"); G.Say("charge", .8f); G.Kick(.25f); G.Hold(.55f, .5f); }
			Menace = MoveTowards(Menace, T > Wakes_ && T < Roar_ ? 1.f : 0.f, 1.2f * Dt); if (T > .8f && T < Roar_) G.Kick(Dt * 1.7f); if (At_(1.f)) G.Say("rumble");
			if (At_(Tears_)) { Doing = Beat::Ground; G.Say("smash", .7f); for (size_t j : { static_cast<size_t>(GArmR), static_cast<size_t>(GHips), static_cast<size_t>(GNeck) }) G.Burst("crash", At[j], 1.6f); Vec3 W = Origin(G); W.y = 0.f; G.Burst("geyser", W, 2.f); }
			if (At_(Roar_)) { G.Say("giant"); G.Say("roar", .5f); G.Kick(.9f); G.Burst("roar", Mouth(), 3.f); G.Tell("TALOS", "Three nails hold Zeus's will inside him", 2.4f, Swipe::None, 1); G.Hold(.45f, .5f); }
			if (T > Roar_ - .35f && T < Roar_) { Aim.Bend = -.30f; Aim.Crouch = 1.f; for (size_t s = 0; s < 2; ++s) Hand[s].To = Vec3(s ? 5.f : -5.f, 17.f, 4.f); }
			else if (T >= Roar_ && T < Crouch_) { QuickB = 9.f; Aim.Bend = .22f + .04f * std::sin(Clock * 47.f); for (size_t s = 0; s < 2; ++s) { Hand[s].To = Vec3(s ? 10.2f : -10.2f, 20.5f, 2.5f); Hand[s].CurlTo = 1.f; Hand[s].Quick = 10.f; } Breathing = std::max(Breathing, .7f); }
			else if (T >= Crouch_ && T < Leap_) { Aim.Crouch = 6.f; Aim.Bend = .7f; QuickB = 7.f; for (size_t s = 0; s < 2; ++s) { Hand[s].To = Vec3(s ? 7.f : -7.f, 14.f, -4.5f); Hand[s].CurlTo = 1.f; Hand[s].Quick = 8.f; } }
			if (T > Roar_) Face(G.X.x, G.S, 2.f, Dt); if (At_(Leap_)) { Go(Phase::Fight); bHitThisRound = false; Launch(G, Vec3(Out_, 0.f, G.S + 104.f), 1.9f, 15.f, 82.f); } break;
		case Phase::Fight:
			if (Doing == Beat::Ground) Ground(G, Dt);
			else if (Doing == Beat::Crouch) { GroundT += Dt; FaceYaw(0.f, 7.f, Dt); Aim.Crouch = 6.f; Aim.Bend = .6f; QuickB = 9.f; for (size_t s = 0; s < 2; ++s) { Hand[s].To = Vec3(s ? 7.f : -7.f, 13.5f, -4.5f); Hand[s].CurlTo = 1.f; Hand[s].Quick = 9.f; } if (GroundT > .46f) { ++Pass; const bool bLast = Pass >= Passes[Round] - 1; Launch(G, Vec3(Out_, 0.f, G.S + 110.f), 2.1f, 22.f, bLast ? 112.f : 82.f); } }
			break;
		case Phase::Breather:
			if (Round < 2)
			{
				if (Doing != Beat::Air) { Doing = Beat::Crouch; gRoot.To(T < .7f ? 20.f : 17.f, 3.f, Dt); Root.x = gRoot.x; if (T < .7f) { Aim.Bend = .3f; Aim.Crouch = 2.f; Hand[R].To = ToBody(G, At[GChest]) + Vec3(.9f, 1.6f, 4.f); } else { FaceYaw(0.f, 7.f, Dt); Aim.Crouch = 6.f; Aim.Bend = .6f; QuickB = 9.f; for (size_t s = 0; s < 2; ++s) { Hand[s].To = Vec3(s ? 7.f : -7.f, 13.5f, -4.5f); Hand[s].CurlTo = 1.f; } } }
				if (T > 1.2f) { ++Round; Pass = 0; bHitThisRound = false; Go(Phase::Fight); Launch(G, Vec3(Out_, 0.f, G.S + 110.f), 2.1f, 22.f, 82.f); }
			}
			else
			{	// the red goes out of his eyes. He looks at his hands, and then at her
				if (Doing != Beat::Air) { Doing = Beat::Crouch; Awake = T < .9f ? MoveTowards(Awake, 0.f, 3.f * Dt) : MoveTowards(Awake, 1.f, 1.6f * Dt); if (T > .9f) Kind_ = 1.f; gRoot.To(17.f, 2.f, Dt); Root.x = gRoot.x; Face(G.X.x, G.S, 3.f, Dt); Aim.Crouch = 5.f; Aim.Bend = .55f; for (size_t s = 0; s < 2; ++s) { Hand[s].To = Vec3(s ? 3.4f : -3.4f, 17.f, 8.f); Hand[s].CurlTo = .2f; } if (T < 1.1f) Look = Lerp(At[GHandL], At[GHandR], .5f); }
				if (T > 1.5f) { Go(Phase::Over); G.Line("vo_free"); G.StartDash(30.f); Launch(G, Vec3(0.f, 0.f, Course::HarbourEnd + 32.f), 3.2f, 30.f, -1.f); }
			}
			break;
		case Phase::Over: if (Doing == Beat::Kneel || Doing == Beat::Tower) Home(G, Dt); break;
		default: Finisher(G, Dt); break;
		}
		if (Doing == Beat::Statue) { Aim = Trunk(); Hand[R].To = Vec3(5.3f, 29.9f, 2.f); Hand[R].CurlTo = .12f; Hand[R].PalmTo = 1.f; Hand[L].To = Hang[L]; if (T < .7f || Now == Phase::Away) Look = Origin(G) + Facing(G).Rotate(Vec3(0.f, 27.f, 60.f)); }
		if (Doing == Beat::Tower && G.StateFor > Game::ToHer) Look = Origin(G) + Facing(G).Rotate(Vec3(0.f, 22.f, 60.f));
		if (Doing == Beat::Air && Dt > 0.f) TickAir(G, Dt);
		const float Want = .33f * static_cast<float>(3 - NailsLeft()); if (Now != Phase::Over) Heat = MoveTowards(Heat, Want, 1.4f * Dt);
		Settle(G, Dt); Pose(G);
	}

	/// Everything he does passes through springs here, so that thirty metres of bronze never jump from one pose to the next.
	void Talos::Settle(Game& G, float Dt)
	{
		gCrouch.To(Aim.Crouch, QuickB, Dt); gX.To(Aim.X, QuickB, Dt); gZ.To(Aim.Z, QuickB, Dt); gBend.To(Aim.Bend, QuickB, Dt); gTwist.To(Aim.Twist, QuickB, Dt); gLean.To(Aim.Lean, QuickB, Dt); if (!Hand[L].bExact && !Hand[R].bExact && !Hand[R].bLean) gReach.To(0.f, 5.f, Dt);
		for (Arm& H : Hand)
		{
			const int N = std::max(1, static_cast<int>(std::ceil(Dt * H.Quick / .12f))); const float D = Dt / static_cast<float>(N), Q = H.Quick; const Vec3 Was = H.P;
			if (H.bExact) { H.P = H.To; if (Dt > 1e-5f) { H.V = (H.P - Was) * (1.f / Dt); H.V = H.V * std::min(1.f, 30.f / std::max(1.f, H.V.Length())); } } else for (int i = 0; i < N; ++i) { H.V = H.V + ((H.To - H.P) * (Q * Q) - H.V * (1.7f * Q)) * D; H.P = H.P + H.V * D; }
			H.Curl += (H.CurlTo - H.Curl) * (1.f - std::exp(-9.f * Dt)); H.Palm += (H.PalmTo - H.Palm) * (1.f - std::exp(-4.f * Dt));
		}
		const Vec3 D = Facing(G).Inverse().Rotate(Look - At[GHead]); const float Flat = std::sqrt(D.x * D.x + D.z * D.z), Ly = D.z < 0.f && std::fabs(D.x) < .35f * Flat ? 0.f : Clamp(std::atan2(D.x, D.z), -1.25f, 1.25f); gLookY.To(Ly, 4.f, Dt); gLookP.To(Clamp(std::atan2(-D.y, Flat), -.7f, 1.05f), 4.f, Dt);
	}

	/// The hips, the back and the two shoulders.
	void Talos::Lay(const Trunk& B, std::array<Quat, GiantJoints>& Q, std::array<Vec3, GiantJoints>& P) const
	{
		auto Roll = [&](float Y, float X, float Z) { return Quat::Axis(Up, B.Twist * Y) * Quat::Axis(XAxis, B.Bend * X) * Quat::Axis(ZAxis, B.Lean * Z); }; auto Hook = [&](size_t j) { const size_t p = static_cast<size_t>(GiantParent[j]); P[j] = P[p] + Q[p].Rotate(GiantRest[j] - GiantRest[p]); };
		Q[GHips] = Q0 * Roll(.22f, .26f, .40f); P[GHips] = O0 + Q0.Rotate(Vec3(B.X, GiantRest[GHips].y - B.Crouch, B.Z)); Hook(GSpine); Q[GSpine] = Q[GHips] * Roll(.33f, .38f, .35f); Hook(GChest); Q[GChest] = Q[GSpine] * Roll(.45f, .36f, .25f);
		for (size_t s = 0; s < 2; ++s) { Hook(Clav[s]); Q[Clav[s]] = Q[GChest]; Hook(Upper[s]); }
	}

	void Talos::Pose(Game& G)
	{
		Q0 = Facing(G); O0 = Origin(G); Trunk B; B.Crouch = gCrouch.x; B.X = gX.x; B.Z = gZ.x; B.Bend = gBend.x; B.Twist = gTwist.x; B.Lean = gLean.x; std::array<Quat, GiantJoints>& Q = Turn; std::array<Vec3, GiantJoints>& P = At;
		auto Long = [](size_t a, size_t b) { return (GiantRest[b] - GiantRest[a]).Length(); }; const float La = Long(GArmR, GForeR), Lb = Long(GForeR, GHandR), Ta = Long(GThighR, GShinR), Tb = Long(GShinR, GFootR); Lay(B, Q, P);
		if (gReach.x > .01f)
		{	// he leans, lunges and turns just as far as the hand needs to get there
			for (size_t s = 0; s < 2; ++s) if (Hand[s].bExact || Hand[s].bLean || gReach.x < .99f)
			{
				const Vec3 To = O0 + Q0.Rotate(Hand[s].P); const float Sg = s ? 1.f : -1.f; auto At_ = [&](float K) { Trunk N = B; N.Crouch += 3.6f * K; N.Z += 4.6f * K; N.Bend += (1.30f - std::max(0.f, B.Bend) * .6f) * K; N.Twist += -Sg * .55f * K; return N; };
				float Lo = 0.f, Hi = 1.f; const float Arm_ = (La + Lb) * .965f; Lay(At_(0.f), Q, P); if (!Hand[s].bExact && !Hand[s].bLean && s == L) continue; if ((P[Upper[s]] - To).Length() > Arm_) { for (int i = 0; i < 9; ++i) { const float M = .5f * (Lo + Hi); Lay(At_(M), Q, P); ((P[Upper[s]] - To).Length() > Arm_ ? Lo : Hi) = M; } B = At_(Hi * gReach.x); } Lay(B, Q, P); if (Hand[s].bExact || Hand[s].bLean) break;
			}
		}
		const float Hy = gLookY.x - .75f * B.Twist, Hp = gLookP.x - .85f * B.Bend; auto Hook = [&](size_t j) { const size_t p = static_cast<size_t>(GiantParent[j]); P[j] = P[p] + Q[p].Rotate(GiantRest[j] - GiantRest[p]); };
		Hook(GNeck); Q[GNeck] = Q[GChest] * Quat::Axis(Up, Hy * .45f) * Quat::Axis(XAxis, Hp * .4f); Hook(GHead); Q[GHead] = Q[GNeck] * Quat::Axis(Up, Hy * .55f) * Quat::Axis(XAxis, Hp * .6f);
		for (size_t s = 0; s < 2; ++s)
		{
			const Arm& H = Hand[s]; const float Sg = s ? 1.f : -1.f; Vec3 To = O0 + Q0.Rotate(H.P); const Vec3 Sh = P[Upper[s]], Pole = Q[GChest].Rotate(Vec3(Sg * .75f, -.35f, -.8f)) + Up * (H.Palm * -.6f), El = Bend(Sh, To, La, Lb, Pole), Hinge = El - (Sh + (To - Sh) * (Dot(El - Sh, To - Sh) / std::max(1e-3f, Dot(To - Sh, To - Sh)))), Pl = Unit(Hinge, Unit(Pole));
			const Vec3 RestPole(0.f, 0.f, -1.f); Q[Upper[s]] = Bone(GiantRest[Fore[s]] - GiantRest[Upper[s]], RestPole, El - Sh, Pl); P[Fore[s]] = El; Q[Fore[s]] = Bone(GiantRest[Wrist[s]] - GiantRest[Fore[s]], RestPole, To - El, Pl); P[Wrist[s]] = To;
			const Vec3 Lie = Q[GChest].Inverse().Rotate(Unit(El - Sh)); const float Rise = std::asin(Clamp(Lie.y, -1.f, 1.f)); Q[Pad[s]] = Q[GChest] * Quat::Axis(ZAxis, Sg * .48f * Rise) * Quat::Axis(Up, Clamp(-Sg * .35f * std::asin(Clamp(Lie.z, -1.f, 1.f)), -.4f, .4f)); Hook(Pad[s]);
			Quat Hn = Q[Fore[s]]; if (H.Palm > .01f) { const Vec3 F = Unit(Vec3((To - Sh).x, 0.f, (To - Sh).z) + Q0.Rotate(Vec3(Sg * .6f, 0.f, 1.4f))), Yh = Up * -1.f; const Quat Open = Quat::Basis(F, Yh, Cross(F, Yh)) * Quat::Basis(Vec3(Sg, 0.f, 0.f), Up, Vec3(0.f, 0.f, Sg)).Inverse(); const float K = Smooth01(H.Palm), D = Hn.x * Open.x + Hn.y * Open.y + Hn.z * Open.z + Hn.w * Open.w < 0.f ? -1.f : 1.f; Quat M{ Hn.x + (Open.x * D - Hn.x) * K, Hn.y + (Open.y * D - Hn.y) * K, Hn.z + (Open.z * D - Hn.z) * K, Hn.w + (Open.w * D - Hn.w) * K }; const float Ln = 1.f / std::max(1e-4f, std::sqrt(M.x * M.x + M.y * M.y + M.z * M.z + M.w * M.w)); Hn = { M.x * Ln, M.y * Ln, M.z * Ln, M.w * Ln }; }
			Q[Wrist[s]] = Hn; Hook(Fing[s]); Q[Fing[s]] = Hn * Quat::Axis(ZAxis, -Sg * 1.4f * H.Curl); Hook(Tip[s]); Q[Tip[s]] = Q[Fing[s]] * Quat::Axis(ZAxis, -Sg * 1.65f * H.Curl); Hook(Thumb[s]); Q[Thumb[s]] = Hn * Quat::Axis(Up, Sg * .87f * H.Curl);
			// the legs: his feet stay where he put them, or are drawn up when he leaps; on his knee, one goes back
			Hook(Thigh[s]); const float Back = Kneel_ * (s ? -1.f : .35f); Vec3 An = O0 + Q0.Rotate(GiantRest[Foot[s]] + Vec3(Sg * Spread, LiftFeet + (s ? 0.f : .6f * LiftFeet), 1.5f * LiftFeet * .3f + 4.5f * Back)); const Vec3 Hp_ = P[Thigh[s]], Front = Q0.Rotate(Vec3(Sg * .22f, 0.f, 1.f)), Kn = Bend(Hp_, An, Ta, Tb, Front); const Vec3 RestKnee(0.f, 0.f, 1.f), Hk = Unit(Kn - (Hp_ + (An - Hp_) * (Dot(Kn - Hp_, An - Hp_) / std::max(1e-3f, Dot(An - Hp_, An - Hp_)))), Front);
			Q[Thigh[s]] = Bone(GiantRest[Shin[s]] - GiantRest[Thigh[s]], RestKnee, Kn - Hp_, Hk); P[Shin[s]] = Kn; Q[Shin[s]] = Bone(GiantRest[Foot[s]] - GiantRest[Shin[s]], RestKnee, An - Kn, Hk); P[Foot[s]] = An; Q[Foot[s]] = Q0 * Quat::Axis(XAxis, .07f * LiftFeet); Hook(Toe[s]); Q[Toe[s]] = Q[Foot[s]];
		}
	}

	void Talos::Props(std::vector<Prop>& Out) const
	{
		int Key = 10; for (const Stone& S : Rocks) { if (S.bOn) Out.push_back({ Key, "SM_Boulder", S.P - Vec3(0.f, .55f * S.Size, 0.f), S.Turn, S.Size }); ++Key; }
		for (int i = 0; i < 3; ++i, ++Key) { const Stone& N = Loose[static_cast<size_t>(i)]; if (bNail[i]) { Vec3 W; const Vec3 P = Nail(i, W); Out.push_back({ Key, "SM_Nail", P, Turn[GChest], 1.f }); } else if (N.bOn) Out.push_back({ Key, "SM_Nail", N.P, N.Turn, 1.f }); }
	}
}
