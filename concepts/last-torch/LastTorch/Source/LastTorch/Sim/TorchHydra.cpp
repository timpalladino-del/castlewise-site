#include "TorchHydra.h"
#include "TorchGame.h"

namespace Torch
{
#include "TorchBeasts.inl"
	const std::array<const char*, HydraJoints> HydraJointName = { { "Neck0", "Neck1", "Neck2", "Neck3", "Neck4", "Neck5", "Neck6", "Neck7", "Neck8", "Neck9", "Neck10", "Neck11", "Head", "Jaw" } };
	const std::array<const char*, GriffinJoints> GriffinJointName = { { "Body", "WingL", "TipL", "WingR", "TipR" } };

	const std::array<Vec3, HydraJoints>& HydraBind() { return HydraRest; }
	const std::array<Vec3, GriffinJoints>& GriffinBind() { return GriffinRest; }

	namespace
	{
		constexpr float Pi = 3.14159265f; constexpr size_t Skull = HydraJoints - 2, Jaw = HydraJoints - 1;
		const Vec3 Up(0.f, 1.f, 0.f); const float Side[3] = { -1.f, 1.f, -1.f };
		struct Step { Attack What; float Warn; };
		constexpr int Most = 5; const int Count[3] = { 3, 4, 5 };
		const Step Plan[3][Most] = {
			{ { Attack::Bite, 1.35f }, { Attack::Bite, 1.25f }, { Attack::Bite, 1.10f }, { Attack::Bite, 1.f }, { Attack::Bite, 1.f } },
			{ { Attack::LowFire, 1.30f }, { Attack::HighFire, 1.20f }, { Attack::Bite, 1.05f }, { Attack::LowFire, 1.f }, { Attack::Bite, 1.f } },
			{ { Attack::Wide, 1.20f }, { Attack::LowFire, 1.05f }, { Attack::Wide, 1.05f }, { Attack::HighFire, 1.f }, { Attack::Wide, .95f } } };
		constexpr float Strike = .26f, Stay = .34f, Recover = .55f, FireFlight = .95f;
		Vec3 Arc(const Vec3& A, const Vec3& B, float K, float High) { return A + (B - A) * K + Vec3(0.f, 4.f * High * K * (1.f - K), 0.f); }
	}

	void Hydra::Reset() { *this = Hydra(); for (HydraHead& H : Heads) H.Size.fill(1.f); }

	void Hydra::Start(Game& G)
	{
		Reset(); HeroS = G.S; Go(Phase::Intro); G.Tell("THE SEA IS MOVING", "Something is swimming beside you", 2.3f); G.Say("rumble");
		for (size_t i = 0; i < 3; ++i) { Heads[i].Base = Vec3(Side[i] * 15.f, -7.f, HeroS + 26.f); Heads[i].Tip = Heads[i].Base; }
	}

	const char* Hydra::Label() const
	{
		if (Now != Phase::Fight || Move_ >= Count[Round]) return "";
		switch (Plan[Round][Move_].What) { case Attack::LowFire: return "JUMP!"; case Attack::HighFire: return "SLIDE!"; default: return "DODGE!"; }
	}

	void Hydra::Seek(HydraHead& H, const Vec3& Tip, const Vec3& Face, float Q, float Dt)
	{
		float* P[3] = { &H.Tip.x, &H.Tip.y, &H.Tip.z }; float* V[3] = { &H.Vel.x, &H.Vel.y, &H.Vel.z }; const float To[3] = { Tip.x, Tip.y, Tip.z };
		for (int i = 0; i < 3; ++i) { Glide L; L.x = *P[i]; L.v = *V[i]; L.To(To[i], Q, Dt); *P[i] = L.x; *V[i] = L.v; }
		H.Face = Unit(H.Face + (Unit(Face) - H.Face) * (1.f - std::exp(-Q * 1.1f * Dt)), Face);
		const Vec3 Body(Lerp(H.Base.x, (H.Base.x < 0.f ? -11.f : 11.f), 1.f), -4.5f, H.Tip.z + 9.f); H.Base = H.Base + (Body - H.Base) * (1.f - std::exp(-5.f * Dt));
	}

	/// Everything the heads do that is not an attack: swimming along, swaying, watching her.
	void Hydra::Swim(Game& G, float Dt)
	{
		const float Ahead = G.S - HeroS; HeroS = G.S; const Vec3 Her(G.X.x, G.Y + 1.f, G.S);
		for (size_t i = 0; i < 3; ++i)
		{
			HydraHead& H = Heads[i]; if (!H.bShown || H.Bind > 0.f) continue;
			const bool bFree = !(H.bLimp || (static_cast<int>(i) == Round && Now >= Phase::Stuck && Now <= Phase::Kicks));
			if (bFree) { H.Tip.z += Ahead; H.Base.z += Ahead; }
			const bool bMine = static_cast<int>(i) == Round && Now >= Phase::Fight && Now <= Phase::Kicks;
			if (H.bLimp)
			{
				H.Vel.y -= 26.f * Dt; H.Tip = H.Tip + H.Vel * Dt; H.Vel = H.Vel * std::exp(-.5f * Dt); H.Roll += 2.2f * Side[i] * Dt; H.Base = H.Base + (Vec3(Side[i] * 17.f, -9.f, H.Tip.z + 6.f) - H.Base) * (1.f - std::exp(-2.5f * Dt)); H.Jaw = Lerp(H.Jaw, 1.f, 6.f * Dt);
				if (H.Tip.y < -7.f) { H.bShown = false; H.bOut = true; }
			}
			else if (!bMine)
			{
				const bool bAway = Now >= Phase::Stuck && Now <= Phase::Land; const float W = Clock * 1.3f + static_cast<float>(i) * 2.1f;
				const Vec3 Idle(i == 2 ? 2.2f * std::sin(W * .7f) : Side[i] * ((bAway ? 11.f : 5.6f) + .9f * std::sin(W)), (i == 2 ? 11.5f : 8.f) + 1.1f * std::sin(W * 1.4f), G.S + (i == 2 ? 29.f : 21.f) + 1.5f * std::cos(W * .8f));
				Seek(H, Idle, Her - Idle, 4.2f, Dt); H.Jaw = Lerp(H.Jaw, .25f + .2f * std::sin(W * 2.f), 4.f * Dt); H.Glow = MoveTowards(H.Glow, 0.f, 2.f * Dt); H.Roll = MoveTowards(H.Roll, .12f * std::sin(W), Dt);
			}
			const bool bWet = H.Tip.y < .4f; if (bWet != H.bWet) { G.Burst("splash", G.World(H.Tip.x, 0.f, H.Tip.z), 1.4f); G.Say("splash"); H.bWet = bWet; }
		}
	}

	void Hydra::Fight(Game& G, float Dt)
	{
		HydraHead& H = Heads[static_cast<size_t>(Round)]; Step P = Plan[Round][Move_]; P.Warn *= G.Gentle(); AttackT += Dt; const float K = AttackT, Hit = P.Warn + Strike; const Vec3 Her(G.X.x, G.Y + 1.f, G.S); const bool bFire = P.What == Attack::LowFire || P.What == Attack::HighFire;
		if (bNarrow && K - Dt > 0.f) P.What = Attack::Bite;                // two lanes at once only when she can step clear to one side: a head must never fall where it said she was safe
		if (K - Dt <= 0.f)
		{
			bStruck = false; bLanded = false; Target = G.Lane; Warn = Warning(); bNarrow = P.What == Attack::Wide && Target != 0; if (bNarrow) P.What = Attack::Bite;
			if (P.What == Attack::Wide) Safe = G.Rng.Value() < .5f ? -1 : 1;
			const Swipe Show = P.What == Attack::LowFire ? Swipe::Up : P.What == Attack::HighFire ? Swipe::Down : P.What == Attack::Wide ? (Safe < Target ? Swipe::Left : Swipe::Right) : (Target > 0 ? Swipe::Left : Target < 0 ? Swipe::Right : Swipe::Left);
			G.Tell(P.What == Attack::LowFire ? "FIRE! JUMP!" : P.What == Attack::HighFire ? "FIRE! SLIDE!" : P.What == Attack::Wide ? "GET TO THE SAFE LANE!" : "LEAVE THE RED LANE!", P.What == Attack::Wide ? "Gold is safe" : "", P.Warn + .1f, Show, 1); G.Say("warn", .8f);
		}
		if (G.bLearning && !G.IsAsking() && !bFire && !bStruck && K > P.Warn * .55f && Learned[static_cast<size_t>(P.What)] < 1)
		{	// the first of each kind waits for her
			const bool bWide = P.What == Attack::Wide, bIn = bWide ? G.Lane != Safe : G.Lane == Target; Learned[static_cast<size_t>(P.What)]++;
			if (bIn) G.AskMove(bWide ? "GET TO THE GOLD LANE!" : "LEAVE THE RED LANE!", bWide ? "Red is where it bites" : "That is where it will bite", bWide ? (Safe < G.Lane ? AskLeft : AskRight) : Target > 0 ? AskLeft : Target < 0 ? AskRight : AskLeft | AskRight);
			if (bWide && std::abs(Safe - G.Lane) > 1) Learned[static_cast<size_t>(P.What)]--;
		}
		if (!bFire) { Warn.bOn = K < Hit + .1f; Warn.Heat = Clamp01(K / P.Warn); for (int l = -1; l <= 1; ++l) Warn.Lane[l + 1] = P.What == Attack::Wide ? l != Safe : l == Target; }

		if (bFire)
		{
			const bool bHigh = P.What == Attack::HighFire; const float Draw = Clamp01(K / P.Warn), Blow = K > P.Warn ? 1.f : 0.f;
			const Vec3 At((1.f - Draw) * Side[Round] * 5.f + std::sin(K * 9.f) * 1.6f * Blow, bHigh ? 7.f : 5.2f, G.S + 21.f); Seek(H, At, Vec3(G.X.x * .5f - At.x, (bHigh ? 1.6f : .2f) - At.y, -15.f), 7.f, Dt); H.Jaw = Lerp(H.Jaw, Blow > 0.f ? 1.f : .15f + .25f * Draw, 9.f * Dt); H.Glow = MoveTowards(H.Glow, K < P.Warn + .7f ? .35f + .65f * Draw : 0.f, 4.f * Dt); H.Roll = MoveTowards(H.Roll, 0.f, Dt);
			if (K >= P.Warn && !Fire.bOn && !bStruck) { bStruck = true; Fire = FireWall(); Fire.bOn = true; Fire.bHigh = bHigh; Fire.S = G.S + 24.f; G.Say("fire"); G.Kick(.25f); }
			if (K > P.Warn + FireFlight + .55f) { ++Move_; AttackT = 0.f; }
			return;
		}
		const float Goal = P.What == Attack::Wide ? -static_cast<float>(Safe) * 1.1f : static_cast<float>(Target) * Course::LaneWidth;
		if (K < P.Warn)
		{	// rears up over the lane, mouth opening, and holds still just before it falls
			const float W = Clamp01(K / P.Warn), Hold = W > .75f ? 1.f : 0.f; const Vec3 At(Lerp(Side[Round] * 5.5f, Goal * 1.1f, W * 1.3f), 8.6f + 1.8f * W, G.S + 15.f - 2.f * W + Hold * .8f); Seek(H, At, Vec3(Goal, .8f, G.S + 1.f) - At, 7.f, Dt); H.Jaw = Lerp(H.Jaw, .35f + .65f * W, 8.f * Dt); H.Glow = W * .5f; H.Roll = MoveTowards(H.Roll, 0.f, 2.f * Dt);
		}
		else if (K < Hit + Stay)
		{
			const Vec3 At(Goal, 1.5f, G.S + 3.4f); Seek(H, At, Vec3(0.f, -.55f, -1.f), K < Hit ? 19.f : 26.f, Dt); H.Jaw = Lerp(H.Jaw, K < Hit ? 1.f : .05f, 22.f * Dt);
			if (K >= Hit && !bStruck)
			{
				bStruck = true; G.Say("smash"); G.Kick(.5f); G.Burst("crash", G.World(Goal, .2f, G.S + 4.5f), 1.3f);
				const bool bHit = P.What == Attack::Wide ? std::fabs(G.X.x - static_cast<float>(Safe) * Course::LaneWidth) > 1.15f : std::fabs(G.X.x - Goal) < 1.2f;
				if (bHit) { G.Hurt(bHitThisRound ? .22f : .12f, !bHitThisRound); bHitThisRound = true; } else { G.Tally.Dodged++; G.Say("whoosh"); for (int i = 0; i < 4; ++i) G.Drop(Kind::Ember, G.S + 13.f + 2.6f * static_cast<float>(i), static_cast<float>(G.Lane) * Course::LaneWidth); }
			}
		}
		else { const Vec3 At(Side[Round] * 5.6f, 8.2f, G.S + 20.f); Seek(H, At, Her - At, 7.f, Dt); H.Glow = MoveTowards(H.Glow, 0.f, 2.f * Dt); H.Jaw = Lerp(H.Jaw, .4f, 6.f * Dt); if (K > Hit + Stay + Recover) { ++Move_; AttackT = 0.f; } }
	}

	bool Hydra::OnSwipe(Game& G, Swipe W)
	{
		if (Now == Phase::Prompt && W == Swipe::Up) { G.Tally.Perfect++; Go(Phase::Leap); G.Hold(1.f, 0.f); G.Say("jump"); G.Tell("PERFECT!", "", .9f, Swipe::None, 2); FromS = G.S; FromX = G.X.x; FromY = G.Y; return true; }
		return Now == Phase::Prompt || IsFinishing();
	}

	void Hydra::Tick(Game& G, float Dt)
	{
		if (Now == Phase::Away) return;
		T += Dt; Clock += Dt;
		if (Fire.bOn)
		{
			Fire.Age += Dt; Fire.S += (G.Speed() - 24.f / FireFlight) * Dt;
			if (!Fire.bJudged && Fire.S < G.S + .3f) { Fire.bJudged = true; if (Fire.bHigh ? !G.IsSliding() : G.Y < .55f) { G.Hurt(bHitThisRound ? .22f : .12f, !bHitThisRound); bHitThisRound = true; } else { G.Tally.Dodged++; G.Say("whoosh"); } }
			if (G.bLearning && !G.IsAsking() && !Fire.bJudged && Fire.S - G.S < 11.5f && Learned[Fire.bHigh ? 3 : 2] < 1) { Learned[Fire.bHigh ? 3 : 2]++; if (Fire.bHigh ? !G.IsSliding() : G.Y <= 0.f) G.AskMove(Fire.bHigh ? "SLIDE UNDER IT!" : "JUMP OVER IT!", Fire.bHigh ? "The fire is high" : "The fire is low", Fire.bHigh ? AskDown : AskUp); }
			if (Fire.S < G.S - 9.f) Fire.bOn = false;
		}
		HydraHead& H = Heads[static_cast<size_t>(Round)];
		switch (Now)
		{
		case Phase::Intro:
		{
			// one of them leaps right over the road, sea to sea, before all three come up
			HydraHead& A = Heads[0]; const float K = (T - .9f) / 1.75f;
			if (K > 0.f && K < 1.f)
			{
				if (!A.bShown) { A.bShown = true; A.Bind = 1.f; G.Burst("splash", G.World(-15.f, 0.f, G.S + 30.f), 2.f); G.Say("splash"); G.Say("roar", .7f); }
				for (size_t i = 0; i <= Skull; ++i) { const float U = K * 1.42f - .42f * (1.f - static_cast<float>(i) / static_cast<float>(Skull)), An = Pi * (1.f - Clamp(U, -.15f, 1.15f)); A.Trail[i] = Vec3(16.f * std::cos(An), -4.f + 17.f * std::sin(An), G.S + 30.f); A.Size[i] = Clamp(.12f + static_cast<float>(i) * .16f, 0.f, 1.f); }
				A.Size[Jaw] = 1.f; A.Jaw = .7f; if (!bLanded && K > .74f) { bLanded = true; G.Burst("splash", G.World(15.f, 0.f, G.S + 30.f), 2.2f); G.Say("splash"); G.Kick(.35f); }
			}
			else if (K >= 1.f && A.Bind > 0.f) { A.Bind = 0.f; A.bShown = false; A.Size.fill(1.f); A.Base = Vec3(-12.f, -6.f, G.S + 30.f); A.Tip = Vec3(-8.f, -6.f, G.S + 22.f); A.Vel = {}; }
			if (T > 3.1f && !Heads[1].bShown) for (size_t i = 0; i < 3; ++i) { HydraHead& N = Heads[i]; N.bShown = true; N.bWet = true; N.Base = Vec3(Side[i] * 11.f, -6.f, G.S + (i == 2 ? 36.f : 29.f)); N.Tip = Vec3(Side[i] * 9.f, -5.f, G.S + (i == 2 ? 31.f : 23.f)); N.Vel = Vec3(0.f, 34.f, 0.f); }
			if (T > 3.55f && T - Dt <= 3.55f) { G.Tell("THE HYDRA!", "Three heads. Knock out every one.", 2.5f, Swipe::None, 1); G.Say("roar"); G.Kick(.8f); }
			if (T > 3.55f && T < 5.f) for (HydraHead& N : Heads) N.Jaw = Lerp(N.Jaw, 1.f, .3f);
			if (T > 6.f) { Go(Phase::Fight); Move_ = 0; AttackT = 0.f; bHitThisRound = false; }
			break;
		}
		case Phase::Fight:
			if (Move_ >= Count[Round]) { if (!Fire.bOn) { Warn = Warning(); StuckS = G.S + 62.f; bLanded = false; Go(Phase::Stuck); } }
			else Fight(G, Dt);
			break;
		case Phase::Stuck: case Phase::Prompt:
		{
			const Vec3 At = T < .45f && Now == Phase::Stuck ? Vec3(0.f, 11.f, StuckS - 1.f) : Vec3(0.f, .95f, StuckS + .12f * std::sin(Clock * 31.f)); Seek(H, At, Vec3(.1f * std::sin(Clock * 17.f), -1.15f, -1.f), 16.f, Dt); H.Jaw = Lerp(H.Jaw, .35f, 10.f * Dt); H.Roll = .10f * std::sin(Clock * 23.f); H.Glow = .3f;
			if (Now == Phase::Stuck)
			{
				if (!bLanded && T > .72f) { bLanded = true; G.Say("smash"); G.Kick(.7f); G.Burst("crash", G.World(0.f, .3f, StuckS), 2.4f); G.Tell("ITS HEAD IS STUCK!", "Grab the lightning", 1.9f, Swipe::None, 2); G.Drop(Kind::Bolt, G.S + 21.f, G.X.x); }
				if (bLanded && !G.IsDashing() && StuckS - G.S < 26.f) G.StartDash(6.f);           // the griffin makes sure she gets it
				Reach = Clamp01(1.f - (StuckS - G.S - 12.5f) / 30.f); if (StuckS - G.S < 12.5f) { Go(Phase::Prompt); if (G.bLearning && Round == 0) G.AskMove("JUMP ON ITS HEAD!", "Run up its neck and kick it", AskUp); else { G.Hold(.22f, 2.f); G.Tell("JUMP!", "Run up its neck", 2.f, Swipe::Up, 2); } }
			}
			else if (T > .30f || StuckS - G.S < 5.f) { Go(Phase::Leap); G.Hold(1.f, 0.f); G.Say("jump"); FromS = G.S; FromX = G.X.x; FromY = G.Y; }
			break;
		}
		case Phase::Leap:
		{
			Seek(H, Vec3(0.f, .95f, StuckS), Vec3(0.f, -1.15f, -1.f), 16.f, Dt); Vec3 Back; const Vec3 Crown = NeckPoint(H, .95f, Back) + Back * 1.05f; const float K = Clamp01(T / .46f); const Vec3 P = Arc(Vec3(FromX, FromY, FromS), Crown, K, 1.5f); G.Carry(Move::Jump, K, P.z, P.x, P.y);
			if (K >= 1.f) { Go(Phase::Climb); G.Say("land"); G.Burst("spark", G.World(P.x, P.y, P.z), .8f); } break;
		}
		case Phase::Climb:
		{
			Seek(H, Vec3(0.f, .95f, StuckS), Vec3(0.f, -1.15f, -1.f), 16.f, Dt); const float K = Clamp01(T / .78f); Vec3 Back; const Vec3 P = NeckPoint(H, Lerp(.95f, .52f, K), Back) + Back * 1.05f; G.Carry(Move::Run, 0.f, P.z, P.x, P.y); Apex = P;
			if (K >= 1.f) { Go(Phase::Spring); Kick = 0; bLanded = false; G.Say("jump"); G.Say("roar", .8f); G.Kick(.3f); } break;
		}
		case Phase::Spring: case Phase::Kicks: case Phase::Land:
		{
			const Vec3 Hang(0.f, Apex.y + 2.6f, Apex.z + 5.f);
			if (Now != Phase::Land && !H.bLimp) { const float Shove = Now == Phase::Kicks && T > .24f ? 1.3f * (1.f - Clamp01((T - .24f) / .24f)) : 0.f; Seek(H, Hang + Vec3(Shove * .5f * (Kick % 2 ? 1.f : -1.f), 1.25f + Shove * .5f, 4.5f + Shove), Vec3(Shove * (Kick % 2 ? .7f : -.7f), -.1f + Shove * .35f, -1.f), Now == Phase::Spring ? 9.f : 20.f, Dt); H.Jaw = Lerp(H.Jaw, Shove > 0.f ? 1.f : .6f, 12.f * Dt); H.Roll = Shove * .4f; }
			if (Now == Phase::Spring) { const float K = Clamp01(T / .56f); const Vec3 P = Arc(Apex, Hang, K, 1.9f); G.Carry(Move::Flip, K, P.z, P.x, P.y); if (K >= 1.f) { Go(Phase::Kicks); bLanded = false; } break; }
			if (Now == Phase::Kicks)
			{
				const int N = Round == 2 ? 3 : 1; const bool bLast = Kick == N - 1; constexpr float Long = .50f; const Move M = bLast ? (Round == 0 ? Move::SpinKick : Move::Smash) : Kick == 0 ? Move::Uppercut : Move::SpinKick; const float K = Clamp01(T / Long);
				G.Carry(M, K, Hang.z + .7f * std::sin(Pi * K), 0.f, Hang.y + (M == Move::Uppercut ? 1.1f : .4f) * std::sin(Pi * K));
				if (!bLanded && K >= .5f)
				{
					bLanded = true; G.Hold(.06f, .11f); G.Kick(bLast ? 1.f : .6f); G.Say("hit"); G.Burst(bLast ? "blow" : "hit", G.World(.2f, Hang.y + .9f, Hang.z + 1.7f), bLast ? 2.f : 1.2f); G.Tell(bLast ? "KNOCKOUT!" : Kick == 0 ? "ONE!" : "TWO!", "", bLast ? 1.2f : .5f, Swipe::None, 2);
					if (bLast) { H.bLimp = true; H.Vel = Vec3(Side[Round] * 9.f, 9.f, 25.f); }
				}
				if (K >= 1.f) { bLanded = false; if (bLast) { Go(Phase::Land); } else { ++Kick; T = 0.f; } }
				break;
			}
			const float K = Clamp01(T / .95f), Fall = Clamp01(T / .62f); const Vec3 P = Vec3(0.f, Hang.y * (1.f - Fall * Fall), Hang.z + 11.f * K); G.Carry(Fall < 1.f ? Move::Flip : Move::Crouch, Fall < 1.f ? Fall : (T - .62f) / .5f, P.z, 0.f, P.y);
			if (!bLanded && Fall >= 1.f) { bLanded = true; G.Say("land"); G.Kick(.35f); G.Burst("land", G.World(0.f, .05f, P.z), 1.3f); }
			if (K >= 1.f) { Go(Phase::Breather); Reach = 0.f; const int Left = 2 - Round; G.Tell(Left == 2 ? "TWO HEADS LEFT" : Left == 1 ? "ONE HEAD LEFT" : "THE HYDRA FALLS!", Left == 2 ? "Now it breathes fire" : Left == 1 ? "This is the big one. It is angry." : "Carry the flame to the beacon", 2.2f, Swipe::None, Left ? 1 : 2); if (Left) G.Say("roar"); else G.Say("clear"); }
			break;
		}
		case Phase::Breather:
			if (T > (Round == 2 ? 1.4f : 2.1f)) { if (Round == 2) { Go(Phase::Over); G.StartDash(30.f); } else { ++Round; Move_ = 0; AttackT = 0.f; bHitThisRound = false; Go(Phase::Fight); } } break;
		default: break;
		}
		Swim(G, Dt);
		for (HydraHead& N : Heads) if (N.bShown) Build(G, N);
	}

	Vec3 Hydra::NeckPoint(const HydraHead& H, float U, Vec3& Back)
	{
		const Vec3 F = Unit(H.Face, Vec3(0.f, 0.f, -1.f)), P0 = H.Base, P3 = H.Tip, P1 = P0 + Vec3(0.f, std::max(6.f, (P3.y - P0.y) * .75f + 6.f), 0.f), P2 = P3 - F * 4.2f + Vec3(0.f, 3.6f, 0.f); const float V = 1.f - U;
		const Vec3 D = (P1 - P0) * (3.f * V * V) + (P2 - P1) * (6.f * V * U) + (P3 - P2) * (3.f * U * U), T_ = Unit(D), X = Unit(Cross(Up, Vec3(F.x, 0.f, F.z)), Vec3(1.f, 0.f, 0.f)); Back = Unit(Cross(T_, X)); if (Back.y < 0.f && T_.y * T_.y < .8f) Back = Back * -1.f;
		return P0 * (V * V * V) + P1 * (3.f * V * V * U) + P2 * (3.f * V * U * U) + P3 * (U * U * U);
	}

	/// Lays the bones along the neck in world space. The frames are carried along without twisting, and whatever twist the head needs is shared out.
	void Hydra::Build(Game& G, HydraHead& H)
	{
		std::array<Vec3, Skull + 1> P, T_, X; const bool bTrail = H.Bind > 0.f;
		if (bTrail) for (size_t i = 0; i <= Skull; ++i) P[i] = G.World(H.Trail[i].x, H.Trail[i].y, H.Trail[i].z);
		else
		{	// even spacing along the curve
			constexpr int N = 48; std::array<Vec3, N + 1> C; std::array<float, N + 1> L; L[0] = 0.f; Vec3 B;
			for (int i = 0; i <= N; ++i) { const size_t k = static_cast<size_t>(i); const Vec3 R = NeckPoint(H, static_cast<float>(i) / N, B); C[k] = G.World(R.x, R.y, R.z); if (i) L[k] = L[k - 1] + (C[k] - C[k - 1]).Length(); }
			size_t k = 1; for (size_t i = 0; i <= Skull; ++i) { const float W = L[N] * static_cast<float>(i) / static_cast<float>(Skull); while (k < N && L[k] < W) ++k; P[i] = Lerp(C[k - 1], C[k], (W - L[k - 1]) / std::max(1e-4f, L[k] - L[k - 1])); }
		}
		for (size_t i = 0; i <= Skull; ++i) T_[i] = Unit(P[std::min(Skull, i + 1)] - P[i ? i - 1 : 0]);
		const Spot Here = G.Under(); Vec3 Look = bTrail ? T_[Skull] : Here.Right * H.Face.x + Here.Ahead * H.Face.z + Vec3(0.f, H.Face.y, 0.f); Look = Unit(Look);
		const Vec3 Hx0 = Unit(Cross(Up, Look), Here.Right), Hy0 = Cross(Look, Hx0), Hx = Hx0 * std::cos(H.Roll) + Hy0 * std::sin(H.Roll), Hy = Cross(Look, Hx);
		const Vec3 Flat = bTrail ? Here.Ahead * -1.f : Unit(Cross(Up, Vec3(Look.x, 0.f, Look.z)), Here.Right); X[0] = Unit(Flat - T_[0] * Dot(Flat, T_[0]), Hx);
		for (size_t i = 1; i <= Skull; ++i) { const Vec3 V = Quat::FromTo(T_[i - 1], T_[i]).Rotate(X[i - 1]); X[i] = Unit(V - T_[i] * Dot(V, T_[i]), Hx); }
		const Vec3 Want = Unit(Hx - T_[Skull] * Dot(Hx, T_[Skull]), X[Skull]); const float Twist = bTrail ? 0.f : std::atan2(Dot(Cross(X[Skull], Want), T_[Skull]), Dot(X[Skull], Want));
		for (size_t i = 0; i < Skull; ++i)
		{
			const Vec3 Xt = Quat::Axis(T_[i], Twist * static_cast<float>(i) / static_cast<float>(Skull)).Rotate(X[i]), Rt = Unit(HydraRest[i + 1] - HydraRest[i ? i - 1 : 0]), Rx(1.f, 0.f, 0.f);
			H.Turn[i] = Quat::Basis(Xt, T_[i], Cross(Xt, T_[i])) * Quat::Basis(Rx, Rt, Cross(Rx, Rt)).Inverse(); H.At[i] = P[i];
		}
		H.Turn[Skull] = Quat::Basis(Hx, Hy, Look); H.At[Skull] = P[Skull];
		H.Turn[Jaw] = H.Turn[Skull] * Quat::Axis(Vec3(1.f, 0.f, 0.f), Lerp(-30.f, 12.f, H.Jaw) * Pi / 180.f); H.At[Jaw] = P[Skull] + H.Turn[Skull].Rotate(HydraRest[Jaw] - HydraRest[Skull]);
	}
}
