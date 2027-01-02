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
		struct Step { Attack What; float Warn; };                                 // a Warn below .8 follows straight on the one before it
		constexpr int Most = 7; const int Count[3] = { 3, 5, 7 };
		const Step Plan[3][Most] = {
			{ { Attack::Bite, 1.35f }, { Attack::Bite, 1.10f }, { Attack::Twin, 1.25f }, { Attack::Bite, 1.f }, { Attack::Bite, 1.f }, { Attack::Bite, 1.f }, { Attack::Bite, 1.f } },
			{ { Attack::LowFire, 1.20f }, { Attack::Sweep, 1.25f }, { Attack::Twin, 1.05f }, { Attack::HighFire, 1.10f }, { Attack::Twin, .95f }, { Attack::Bite, 1.f }, { Attack::Bite, 1.f } },
			{ { Attack::Sweep, 1.10f }, { Attack::Bite, .95f }, { Attack::Bite, .70f }, { Attack::LowFire, 1.f }, { Attack::Sweep, .95f }, { Attack::Bite, .90f }, { Attack::Bite, .66f } } };
		constexpr float Strike = .20f, Stay = .16f, Recover = .42f, FireFlight = .95f, Mouthful = .78f;      // Mouthful: how large a head is at arm's length, so that the lane beside it is really free
		constexpr float Water = -6.f;                                            // the causeway stands this high above the sea
		Vec3 Surface(const Game& G, float Across, float Along) { Vec3 P = G.World(Across, 0.f, Along); P.y = 0.f; return P; }
		void Shatter(Game& G, float Along, float Across, float Size) { G.Burst("shatter", G.World(Across, .1f, Along), Size); }      // slabs of the road thrown up
		Vec3 Arc(const Vec3& A, const Vec3& B, float K, float High) { return A + (B - A) * K + Vec3(0.f, 4.f * High * K * (1.f - K), 0.f); }
	}

	void Hydra::Reset() { *this = Hydra(); for (HydraHead& H : Heads) H.Size.fill(1.f); }

	void Hydra::Start(Game& G, int FromRound)
	{
		Reset(); HeroS = G.S; Round = FromRound; for (size_t i = 0; i < 3; ++i) { Heads[i].Base = Vec3(Side[i] * 15.f, -7.f, HeroS + 26.f); Heads[i].Tip = Heads[i].Base; }
		for (int i = 0; i < FromRound; ++i) Heads[static_cast<size_t>(i)].bOut = true;
		if (!FromRound) { Go(Phase::Intro); G.Say("rumble"); G.Line("vo_hydra"); return; }
		for (size_t i = static_cast<size_t>(FromRound); i < 3; ++i) { HydraHead& H = Heads[i]; H.bShown = true; H.Base = Vec3(Side[i] * 11.f, -5.f, HeroS + 30.f); H.Tip = Vec3(Side[i] * 7.f, 8.f, HeroS + 24.f); H.bWet = false; }
		G.Say("roar"); Go(Phase::Breather); --Round;                       // the breather leads into the round she fell in
	}

	const char* Hydra::Label() const
	{
		if (Now != Phase::Fight || Move_ >= Count[Round]) return "";
		switch (Plan[Round][Move_].What) { case Attack::LowFire: return "JUMP!"; case Attack::HighFire: case Attack::Sweep: return "SLIDE!"; default: return "DODGE!"; }
	}

	void Hydra::Seek(HydraHead& H, const Vec3& Tip, const Vec3& Face, float Q, float Dt, float Firm)
	{
		const int N = std::max(1, static_cast<int>(std::ceil(Dt * Q / .12f))); const float D = Dt / static_cast<float>(N);
		for (int i = 0; i < N; ++i) { H.Vel = H.Vel + ((Tip - H.Tip) * (Q * Q) - H.Vel * (2.f * Firm * Q)) * D; H.Tip = H.Tip + H.Vel * D; }
		H.Face = Unit(H.Face + (Unit(Face) - H.Face) * (1.f - std::exp(-Q * 1.1f * Dt)), Face);
		const Vec3 Body(H.Base.x < 0.f ? -11.f : 11.f, Water - 1.5f, H.Tip.z + 9.f); H.Base = H.Base + (Body - H.Base) * (1.f - std::exp(-5.f * Dt));
	}

	/// Everything the heads do that is not an attack: swimming along, swaying, watching her, snapping at the air to unsettle her.
	void Hydra::Swim(Game& G, float Dt)
	{
		const float Ahead = G.S - HeroS; HeroS = G.S; const Vec3 Her(G.X.x, G.Y + 1.f, G.S);
		for (size_t i = 0; i < 3; ++i)
		{
			HydraHead& H = Heads[i]; if (!H.bShown || H.Bind > 0.f) continue; const int n = static_cast<int>(i);
			const bool bFree = !(H.bLimp || (n == Round && Now >= Phase::Stuck && Now <= Phase::Kicks));
			if (bFree) { H.Tip.z += Ahead; H.Base.z += Ahead; }
			const bool bMine = (n == Round && Now >= Phase::Fight && Now <= Phase::Kicks) || (n == Helper && Now == Phase::Fight) || Now == Phase::Intro;
			if (H.bLimp)
			{
				H.Vel.y -= 26.f * Dt; H.Tip = H.Tip + H.Vel * Dt; H.Vel = H.Vel * std::exp(-.5f * Dt); H.Roll += 2.6f * Side[i] * Dt; H.Base = H.Base + (Vec3(Side[i] * 17.f, Water - 4.f, H.Tip.z + 6.f) - H.Base) * (1.f - std::exp(-2.5f * Dt)); H.Jaw = Lerp(H.Jaw, 1.f, 6.f * Dt); H.Coil = MoveTowards(H.Coil, 1.1f, Dt);
				if (H.Tip.y < Water - 5.f) { H.bShown = false; H.bOut = true; }
			}
			else if (!bMine)
			{
				const bool bAway = Now >= Phase::Stuck && Now <= Phase::Land; const float W = Clock * 1.3f + static_cast<float>(i) * 2.1f; float& F = Feint[i]; F -= Dt; if (F < -.55f) F = 2.2f + 1.7f * static_cast<float>((n * 7 + static_cast<int>(Clock * 3.f)) % 5) / 4.f; if (bAway && F < .3f) F = .6f;
				const float Snap = F < 0.f ? std::sin(Pi * Clamp01(-F / .55f)) : 0.f; if (F < 0.f && F + Dt >= 0.f) G.Say("roar", .28f);
				const Vec3 Idle(i == 2 ? 2.6f * std::sin(W * .7f) : Side[i] * ((bAway ? 11.f : 6.2f) + 1.2f * std::sin(W) - 1.4f * Snap), (i == 2 ? 11.5f : 8.4f) + 1.3f * std::sin(W * 1.4f) - 2.2f * Snap, G.S + (i == 2 ? 29.f : 21.f) + 1.5f * std::cos(W * .8f) - 6.f * Snap);
				Seek(H, Idle, Her - Idle, Snap > 0.f ? 9.f : 4.2f, Dt, .6f); H.Jaw = Lerp(H.Jaw, Snap > 0.f ? (F > -.3f ? 1.f : 0.f) : .22f + .2f * std::sin(W * 2.f), (Snap > 0.f ? 16.f : 4.f) * Dt); H.Glow = MoveTowards(H.Glow, .12f, 2.f * Dt); H.Roll = MoveTowards(H.Roll, .22f * std::sin(W) + .25f * Snap * Side[i], 2.f * Dt); H.Coil = MoveTowards(H.Coil, .45f - .3f * Snap, 2.f * Dt); H.Big = MoveTowards(H.Big, 1.f, Dt);
			}
			const bool bWet = H.Tip.y < Water + .4f; if (bWet != H.bWet) { G.Burst(H.bLimp ? "geyser" : "splash", Surface(G, H.Tip.x, H.Tip.z), H.bLimp ? 2.2f : 1.4f); G.Say("splash"); if (H.bLimp) { G.Kick(.6f); G.Say("rumble", .7f); } H.bWet = bWet; }
		}
	}

	/// The entrance. Something long runs beside her under the water, then the sea goes quiet, then all three heads break it open at once.
	void Hydra::Enter(Game& G, float Dt)
	{
		const Vec3 Her(G.X.x, G.Y + 1.2f, G.S); auto At = [&](float When) { return T >= When && T - Dt < When; };
		if (T < Burst_)
			for (size_t i = 0; i < 3; ++i)
			{	// humps of wet scales that overtake her, one long neck on her left and two on her right, and dive
				HydraHead& H = Heads[i]; const float Late = .35f * static_cast<float>(i), K = (T - .25f - Late) / 1.95f; H.bShown = K > 0.f && K < 1.f; H.Bind = H.bShown ? 1.f : 0.f; if (!H.bShown) continue;
				const float Xs = (i == 0 ? -10.5f : i == 1 ? 10.5f : -15.f), Z = G.S + Lerp(16.f, 66.f, K), Up_ = std::sin(Pi * Clamp01(K * 1.05f));
				for (size_t j = 0; j <= Skull; ++j) { const float Back = 2.3f * static_cast<float>(Skull - j), W = Back * .30f - T * 4.4f + static_cast<float>(i); H.Trail[j] = Vec3(Xs + .9f * std::sin(Back * .3f + T * 2.4f), Water - 1.5f + (10.5f * std::max(-.35f, std::sin(W))) * Up_ - 2.6f * (1.f - Up_) - 4.f * Smooth01(1.f - Back / 3.5f) - 9.f * Smooth01(1.f - static_cast<float>(j) / 2.6f), Z - Back); H.Size[j] = 2.5f * Clamp(.55f + .09f * static_cast<float>(j), 0.f, 1.f); }
				H.Size[Jaw] = 1.f; H.Jaw = 0.f; if (T - Dt <= .25f + Late) { G.Burst("geyser", Surface(G, Xs, G.S + 12.f), 1.1f); G.Say("splash", .8f); G.Kick(.2f); }
			}
		if (At(Burst_ - .75f)) G.Say("rumble");
		if (T > Burst_ - .75f && T < Burst_) { G.Kick(Dt * 2.2f); Menace = MoveTowards(Menace, 1.f, 1.6f * Dt); }
		if (At(Burst_))
		{
			G.Hold(.22f, .85f); G.Kick(1.f); G.Say("smash"); G.Say("splash"); G.Say("roar");
			for (size_t i = 0; i < 3; ++i)
			{
				HydraHead& H = Heads[i]; H.Bind = 0.f; H.bShown = true; H.bWet = false; H.Size.fill(1.f); H.Big = 1.12f; H.Coil = 1.f; H.Jaw = 1.f; H.Base = Vec3(Side[i] * 11.f, Water - 1.5f, G.S + (i == 2 ? 33.f : 27.f)); H.Tip = Vec3(Side[i] * (i == 2 ? 6.4f : 9.5f), -5.f, G.S + (i == 2 ? 27.f : 21.f)); H.Vel = Vec3(0.f, i == 2 ? 62.f : 52.f, 0.f); H.Face = Vec3(0.f, 1.f, -.4f);
				G.Burst("geyser", Surface(G, H.Tip.x, H.Tip.z), i == 2 ? 3.4f : 3.f); Shatter(G, G.S + 15.f + 4.f * static_cast<float>(i), Side[i] * 4.2f, 1.2f);
			}
		}
		if (T < Burst_) return;
		for (size_t i = 0; i < 3; ++i)
		{
			HydraHead& H = Heads[i]; const float Late = .16f * static_cast<float>(i == 2 ? 0 : i + 1), R = T - Roar_ - Late, Wide = i == 2 ? .5f * std::sin(Clock * 1.1f) : Side[i] * 7.4f; const bool bTall = i == 2;
			if (R < -.42f) { const Vec3 Up_(Wide * 1.05f, bTall ? 17.5f : 13.f, G.S + (bTall ? 27.f : 21.f)); Seek(H, Up_, Vec3(Wide * -.05f, .55f, -1.f), 5.2f, Dt, .62f); H.Jaw = Lerp(H.Jaw, .35f, 3.f * Dt); H.Roll = MoveTowards(H.Roll, .3f * std::sin(Clock * 2.f + static_cast<float>(i)), 2.f * Dt); H.Coil = .9f; }
			else if (R < 0.f) { const Vec3 Back(Wide * 1.2f, bTall ? 19.f : 14.5f, G.S + (bTall ? 32.f : 26.f)); Seek(H, Back, Vec3(0.f, 1.3f, -.7f), 9.f, Dt); H.Jaw = Lerp(H.Jaw, .1f, 9.f * Dt); H.Glow = MoveTowards(H.Glow, .8f, 2.f * Dt); H.Coil = 1.2f; }      // heads thrown back, drawing breath
			else
			{
				const float Out = Clamp01(1.f - (R - 1.1f) / .6f); const Vec3 To(Wide * .82f + .22f * std::sin(Clock * 43.f + Wide) * Out, (bTall ? 9.6f : 6.6f) + .18f * std::sin(Clock * 51.f) * Out, G.S + (bTall ? 18.f : 14.f) + 5.f * (1.f - Out)); Seek(H, To, Her - To, 11.f, Dt, .7f); H.Jaw = Lerp(H.Jaw, Out > 0.f ? 1.f : .25f, 14.f * Dt); H.Glow = MoveTowards(H.Glow, .7f * Out, 2.f * Dt); H.Coil = MoveTowards(H.Coil, .35f, 3.f * Dt); H.Roll = MoveTowards(H.Roll, 0.f, 2.f * Dt); H.Big = MoveTowards(H.Big, 1.f, .2f * Dt);
				if (R - Dt < 0.f) { G.Say("roar", bTall ? 1.f : .7f); G.Kick(bTall ? .9f : .5f); G.Burst("roar", G.World(To.x, To.y, To.z), bTall ? 2.2f : 1.5f); }
			}
		}
		if (At(Roar_ + .05f)) { G.Tell("THE HYDRA", "Three heads. Knock out every one.", 2.2f, Swipe::None, 1); G.Hold(.45f, .5f); }
		Menace = MoveTowards(Menace, 0.f, .6f * Dt);
		if (T > Ready_) { Go(Phase::Fight); Move_ = 0; AttackT = 0.f; bHitThisRound = false; }
	}

	void Hydra::Judge(Game& G, bool bHit, float Across)
	{
		if (bHit) { G.Hurt(bHitThisRound ? .25f : .14f, !bHitThisRound); bHitThisRound = true; return; }
		++G.Tally.Dodged; G.Say("whoosh"); const bool bClose = G.Moved() < .55f; G.Gain(bClose ? 400 : 200, bClose ? "CLOSE!" : "DODGED"); if (bClose) { G.Hold(.30f, .17f); G.Kick(.3f); }
		const float L = Across; for (int i = 0; i < 4; ++i) G.Drop(Kind::Ember, G.S + 13.f + 2.6f * static_cast<float>(i), L);
	}

	/// One head strikes along one lane like a snake: it comes down in front of her, coils back with its mouth open, holds still for a breath, and then it is past her.
	void Hydra::Lunge(Game& G, HydraHead& H, int i, float Goal, float K, float Wind, bool bHard, float Dt)
	{
		const size_t n = static_cast<size_t>(i); const float Hit = Wind + Strike, Out = Goal == 0.f ? Side[n] : std::copysign(1.f, Goal);
		if (K < Wind)
		{
			const float W = K / Wind, Draw = Smooth01((W - .38f) / .40f), Hold = W > .84f ? 1.f : 0.f; const Vec3 At(Goal + (1.f - Smooth01(W / .4f)) * Side[n] * 4.f, 6.0f + 2.2f * Draw - .9f * Hold, G.S + 13.5f + 6.f * Draw - 1.2f * Hold);
			Seek(H, At + Vec3(.10f * std::sin(Clock * 47.f) * Hold, .08f * std::sin(Clock * 53.f) * Hold, 0.f), Vec3(Goal - At.x, 1.4f - At.y, -10.f), 8.5f, Dt, .72f); H.Jaw = Lerp(H.Jaw, .25f + .75f * Draw, 10.f * Dt); H.Glow = MoveTowards(H.Glow, .20f + .33f * Draw, 3.f * Dt); H.Coil = MoveTowards(H.Coil, .5f + .9f * Draw, 4.f * Dt); H.Roll = MoveTowards(H.Roll, .5f * Side[n] * Draw, 3.f * Dt); H.Big = MoveTowards(H.Big, 1.f, 2.f * Dt); From[n] = H.Tip;
			return;
		}
		if (K < Hit + Stay)
		{	// down to her height first, then level along the lane; the jaws close in the moment that counts
			const float U = Clamp01((K - Wind) / Strike), Past = Clamp01((K - Hit) / Stay); Vec3 P = From[n]; P.x = Lerp(From[n].x - 0.f, Goal, Smooth01(U * 1.7f)); P.y = Lerp(From[n].y, 2.25f, Smooth01(U * 1.45f)) + .5f * Past; P.z = Lerp(From[n].z, G.S + 2.3f, U * U) - 1.5f * Past; const Vec3 Was = H.Tip; H.Tip = P; H.Vel = (P - Was) * (1.f / std::max(Dt, 1e-3f)); H.Vel = H.Vel * std::min(1.f, 60.f / std::max(1.f, H.Vel.Length()));
			H.Face = Unit(H.Face + (Vec3(0.f, .02f, -1.f) - H.Face) * (1.f - std::exp(-24.f * Dt))); H.Jaw = Lerp(H.Jaw, K < Hit - .03f ? 1.15f : 0.f, 34.f * Dt); H.Coil = MoveTowards(H.Coil, .05f, 9.f * Dt); H.Big = Lerp(1.f, Mouthful, Smooth01(U * 1.3f)); H.Roll = Lerp(H.Roll, 0.f, 14.f * Dt); H.Base = H.Base + (Vec3(H.Base.x < 0.f ? -9.f : 9.f, Water - 1.5f, H.Tip.z + 10.f) - H.Base) * (1.f - std::exp(-7.f * Dt));
			if (K >= Hit && K - Dt < Hit) { G.Say("smash"); G.Say("hit", .5f); G.Kick(bHard ? .8f : .6f); G.Burst("crash", G.World(Goal, .3f, G.S + 3.4f), 1.2f); Shatter(G, G.S + 4.2f, Goal, 1.f); }
			return;
		}
		// it tears itself out of the road and away over the side
		const float R = K - Hit - Stay; const Vec3 At(Goal + Out * (1.5f + 9.f * R), 5.2f + 8.f * R, G.S + 6.f + 26.f * R); Seek(H, At, Vec3(-Out * .5f, .25f, -1.f), 10.f, Dt, .8f); H.Glow = MoveTowards(H.Glow, .1f, 3.f * Dt); H.Jaw = Lerp(H.Jaw, .55f, 9.f * Dt); H.Roll = MoveTowards(H.Roll, -.6f * Out, 5.f * Dt); H.Coil = MoveTowards(H.Coil, .6f, 3.f * Dt); H.Big = MoveTowards(H.Big, 1.f, 1.1f * Dt);
	}

	void Hydra::Fight(Game& G, float Dt)
	{
		HydraHead& H = Heads[static_cast<size_t>(Round)]; Step P = Plan[Round][Move_]; const bool bChained = P.Warn < .8f; P.Warn *= G.Gentle() * (bChained && G.bLearning ? 1.25f : 1.f); AttackT += Dt; const float K = AttackT; const bool bFire = P.What == Attack::LowFire || P.What == Attack::HighFire; const float Hit = P.Warn + Strike;
		if (bNarrow && K - Dt > 0.f) P.What = Attack::Bite;                // two heads at once only when the lane between them is hers with one step
		if (K - Dt <= 0.f)
		{
			bStruck = bLanded = bSnarled = false; Target = G.Lane; Warn = Warning(); SlideIn = 99.f; Helper = -1; bNarrow = P.What == Attack::Twin && (Target == 0 || Partner() < 0); if (bNarrow) P.What = Attack::Bite; if (P.What == Attack::Twin) Helper = Partner(); Safe = 0;
			const Swipe Show = P.What == Attack::LowFire ? Swipe::Up : P.What == Attack::HighFire || P.What == Attack::Sweep ? Swipe::Down : Target > 0 ? Swipe::Left : Target < 0 ? Swipe::Right : Swipe::Left;
			G.Tell(P.What == Attack::LowFire ? "FIRE! JUMP!" : P.What == Attack::HighFire ? "FIRE! SLIDE!" : P.What == Attack::Sweep ? "JAWS! SLIDE!" : P.What == Attack::Twin ? "TWO AT ONCE! GET BETWEEN!" : bChained ? "AGAIN! MOVE!" : "LEAVE THE RED LANE!", P.What == Attack::Twin ? "Gold is safe" : "", P.Warn + .1f, Show, 1); G.Say("warn", .8f);
		}
		if (!bSnarled && K > P.Warn * .45f) { bSnarled = true; G.Say("roar", P.What == Attack::Twin ? .6f : .42f); }
		Menace = K < Hit ? Clamp01(K / P.Warn) : MoveTowards(Menace, 0.f, 3.f * Dt);
		if (G.bLearning && !G.IsAsking() && !bFire && !bStruck && K > P.Warn * .55f && Learned[static_cast<size_t>(P.What)] < 1)
		{	// the first of each kind waits for her
			if (P.What == Attack::Sweep) { if (K > Hit - .30f) { Learned[static_cast<size_t>(P.What)]++; if (!G.IsSliding()) G.AskMove("SLIDE UNDER ITS JAWS!", "It rakes right across the road", AskDown); } }
			else { const bool bTwin = P.What == Attack::Twin, bIn = bTwin ? G.Lane != Safe : G.Lane == Target; Learned[static_cast<size_t>(P.What)]++; if (bIn) G.AskMove(bTwin ? "GET BETWEEN THEM!" : "LEAVE THE RED LANE!", bTwin ? "Gold is safe" : "That is where it will bite", Target > 0 ? AskLeft : Target < 0 ? AskRight : AskLeft | AskRight); }
		}
		if (bFire)
		{
			const bool bHigh = P.What == Attack::HighFire; const float Draw = Clamp01(K / P.Warn), Blow = K > P.Warn ? 1.f : 0.f, Since = K - P.Warn, Throw = Blow * std::exp(-5.f * std::max(0.f, Since));
			const Vec3 At((1.f - Smooth01(Draw * 2.f)) * Side[Round] * 5.f + std::sin(K * 9.f) * 1.3f * Blow, (bHigh ? 7.4f : 5.8f) + 3.4f * Smooth01((Draw - .3f) / .5f) * (1.f - Blow) - 1.4f * Throw, G.S + 20.f + 5.f * Smooth01((Draw - .3f) / .5f) * (1.f - Blow) - 5.f * Throw); Seek(H, At, Vec3(G.X.x * .5f - At.x, Blow > 0.f ? (bHigh ? 1.6f : .2f) - At.y : 4.f * Draw, -15.f), Blow > 0.f ? 15.f : 7.f, Dt, .7f);
			H.Jaw = Lerp(H.Jaw, Blow > 0.f ? 1.1f : .10f + .25f * Draw, (Blow > 0.f ? 20.f : 9.f) * Dt); H.Glow = MoveTowards(H.Glow, K < P.Warn + .7f ? .35f + .65f * Draw : 0.f, 4.f * Dt); H.Roll = MoveTowards(H.Roll, 0.f, Dt); H.Coil = MoveTowards(H.Coil, Blow > 0.f ? .2f : .4f + .8f * Draw, 4.f * Dt);
			if (K >= P.Warn && !Fire.bOn && !bStruck) { bStruck = true; Fire = FireWall(); Fire.bOn = true; Fire.bHigh = bHigh; Fire.S = G.S + 24.f; G.Say("fire"); G.Say("roar", .6f); G.Kick(.45f); }
			if (K > P.Warn + FireFlight + .40f) { ++Move_; AttackT = 0.f; }
			return;
		}
		if (P.What == Attack::Sweep)
		{	// in from the side at the height of her shoulders, right across all three lanes
			constexpr float Rake = .46f; const float Way = -Side[Round], Cross_ = P.Warn + Rake * .5f; SlideIn = bStruck ? 99.f : Cross_ - K; Warn.bOn = K < Cross_; Warn.Heat = Clamp01(K / P.Warn); for (bool& l : Warn.Lane) l = false;
			if (K < P.Warn) { const float Draw = Smooth01((K / P.Warn - .3f) / .5f); const Vec3 At(-Way * (4.6f + 1.9f * Draw), 4.9f + .9f * Draw, G.S + 15.5f - 3.5f * Draw); Seek(H, At, Vec3(Way * (.6f + Draw), -.1f, -1.f + .5f * Draw), 8.f, Dt, .72f); H.Jaw = Lerp(H.Jaw, .2f + .8f * Draw, 9.f * Dt); H.Glow = MoveTowards(H.Glow, .7f * Draw, 3.f * Dt); H.Coil = MoveTowards(H.Coil, .4f + .8f * Draw, 4.f * Dt); H.Big = MoveTowards(H.Big, .86f, Dt); H.Roll = MoveTowards(H.Roll, -.35f * Way * Draw, 2.f * Dt); From[static_cast<size_t>(Round)] = H.Tip; }
			else if (K < P.Warn + Rake)
			{
				const float U = (K - P.Warn) / Rake, E = Smooth01(U); const Vec3 F0 = From[static_cast<size_t>(Round)], Was = H.Tip; H.Tip = Vec3(Lerp(F0.x, Way * 9.f, E), Lerp(Lerp(F0.y, 3.75f, Clamp01(U * 3.f)), 5.f, Clamp01(U * 2.f - 1.f)), G.S + Lerp(F0.z - G.S, 3.4f, Smooth01(U * 2.f)) + 3.f * Clamp01(U * 2.f - 1.f)); H.Vel = (H.Tip - Was) * (1.f / std::max(Dt, 1e-3f)); H.Vel = H.Vel * std::min(1.f, 45.f / std::max(1.f, H.Vel.Length()));
				H.Face = Unit(H.Face + (Vec3(Way * 1.1f, -.12f, -.8f) - H.Face) * (1.f - std::exp(-16.f * Dt))); H.Jaw = Lerp(H.Jaw, U < .55f ? 1.15f : 0.f, 24.f * Dt); H.Coil = MoveTowards(H.Coil, .1f, 6.f * Dt); H.Big = Mouthful; H.Base = H.Base + (Vec3(H.Base.x < 0.f ? -9.f : 9.f, Water - 1.5f, G.S + 15.f) - H.Base) * (1.f - std::exp(-5.f * Dt));
				if (K >= Cross_ && !bStruck) { bStruck = true; Warn.bOn = false; G.Say("hit", .5f); G.Kick(.6f); Judge(G, !G.IsSliding(), static_cast<float>(G.Lane) * Course::LaneWidth); }
			}
			else { const Vec3 At(Side[Round] * 5.6f, 9.5f, G.S + 20.f); Seek(H, At, Vec3(-At.x, 1.f - At.y, -16.f), 6.f, Dt, .7f); H.Jaw = Lerp(H.Jaw, .4f, 6.f * Dt); H.Glow = MoveTowards(H.Glow, 0.f, 2.f * Dt); H.Coil = MoveTowards(H.Coil, .5f, 2.f * Dt); H.Big = MoveTowards(H.Big, 1.f, Dt); if (K > P.Warn + Rake + Recover) { ++Move_; AttackT = 0.f; SlideIn = 99.f; } }
			return;
		}
		const bool bTwin = P.What == Attack::Twin; Warn.bOn = K < Hit + .05f; Warn.Heat = Clamp01(K / P.Warn); for (int l = -1; l <= 1; ++l) Warn.Lane[l + 1] = bTwin ? l != Safe : l == Target;
		const float Goal = static_cast<float>(Target) * Course::LaneWidth; Lunge(G, H, Round, Goal, K, P.Warn, bTwin, Dt); if (bTwin && Helper >= 0) Lunge(G, Heads[static_cast<size_t>(Helper)], Helper, -Goal, K, P.Warn, false, Dt);
		if (K >= Hit && !bStruck) { bStruck = true; Judge(G, bTwin ? std::fabs(G.X.x) > 1.05f : std::fabs(G.X.x - Goal) < 1.2f, static_cast<float>(G.Lane) * Course::LaneWidth); }
		const bool bNext = Move_ + 1 < Count[Round] && Plan[Round][Move_ + 1].Warn < .8f; if (K > Hit + Stay + (bNext ? .22f : Recover)) { ++Move_; AttackT = 0.f; Helper = -1; }
	}

	bool Hydra::OnSwipe(Game& G, Swipe W)
	{
		if (Now == Phase::Prompt && W == Swipe::Up) { G.Tally.Perfect++; G.Gain(1000, "PERFECT!"); Go(Phase::Leap); G.Hold(1.f, 0.f); G.Say("jump"); G.Tell("PERFECT!", "", .9f, Swipe::None, 2); G.Say("effort", .8f); FromS = G.S; FromX = G.X.x; FromY = G.Y; return true; }
		return Now == Phase::Prompt || IsFinishing();
	}

	void Hydra::Tick(Game& G, float Dt)
	{
		if (Now == Phase::Away) return;
		T += Dt; Clock += Dt;
		if (Fire.bOn)
		{
			Fire.Age += Dt; Fire.S += (G.Speed() - 24.f / FireFlight) * Dt;
			if (!Fire.bJudged && Fire.S < G.S + .3f) { Fire.bJudged = true; if (Fire.bHigh ? !G.IsSliding() : G.Y < .55f) { G.Hurt(bHitThisRound ? .25f : .14f, !bHitThisRound); bHitThisRound = true; } else { G.Tally.Dodged++; G.Say("whoosh"); G.Gain(250, "THROUGH THE FIRE!"); } }
			if (G.bLearning && !G.IsAsking() && !Fire.bJudged && Fire.S - G.S < 11.5f && Learned[Fire.bHigh ? 3 : 2] < 1) { Learned[Fire.bHigh ? 3 : 2]++; if (Fire.bHigh ? !G.IsSliding() : G.Y <= 0.f) G.AskMove(Fire.bHigh ? "SLIDE UNDER IT!" : "JUMP OVER IT!", Fire.bHigh ? "The fire is high" : "The fire is low", Fire.bHigh ? AskDown : AskUp); }
			if (Fire.S < G.S - 9.f) Fire.bOn = false;
		}
		HydraHead& H = Heads[static_cast<size_t>(Round)];
		switch (Now)
		{
		case Phase::Intro: Enter(G, Dt); break;
		case Phase::Fight:
			if (Move_ >= Count[Round]) { if (!Fire.bOn) { Warn = Warning(); Menace = 0.f; Helper = -1; StuckS = G.S + 64.f; bLanded = bSnarled = false; Go(Phase::Stuck); } }
			else Fight(G, Dt);
			break;
		case Phase::Stuck: case Phase::Prompt:
		{
			// the griffin flies at its eyes; it throws its head about, and comes down on the road on its chin, dazed
			if (Now == Phase::Stuck && T < .95f)
			{
				if (!bSnarled) { bSnarled = true; G.Tell("PIP GOES FOR ITS EYES!", "", 1.1f, Swipe::None, 2); G.Say("screech"); } if (T > .30f && T - Dt <= .30f) G.Say("roar", .9f);
				const float W = Clamp01((T - .25f) / .7f); const Vec3 At(2.6f * std::sin(T * 13.f) * (1.f - W), 9.5f + 2.2f * std::sin(T * 9.f), Lerp(G.S + 21.f, StuckS, W * W)); Seek(H, At, Vec3(1.1f * std::sin(T * 15.f), .5f * std::cos(T * 11.f), -1.f), 11.f, Dt, .55f); H.Jaw = .6f + .4f * std::sin(T * 22.f); H.Roll = .8f * std::sin(T * 14.f); H.Coil = 1.f; H.Glow = MoveTowards(H.Glow, 0.f, 2.f * Dt);
			}
			else { const float Beat = std::max(0.f, std::sin(Clock * 3.1f)); const Vec3 At(.12f * std::sin(Clock * 2.3f), 2.5f + .22f * Beat, StuckS); Seek(H, At, Vec3(.16f * std::sin(Clock * 2.3f), .02f + .10f * Beat, -1.f), 17.f, Dt); H.Jaw = Lerp(H.Jaw, .22f + .18f * Beat, 7.f * Dt); H.Roll = Lerp(H.Roll, .16f * std::sin(Clock * 1.9f), 8.f * Dt); H.Coil = MoveTowards(H.Coil, .25f, 3.f * Dt); }
			if (Now == Phase::Stuck)
			{
				if (!bLanded && T > 1.12f) { bLanded = true; G.Say("smash"); G.Say("rumble", .6f); G.Kick(.9f); G.Burst("crash", G.World(0.f, .3f, StuckS - 2.f), 2.6f); for (int i = -1; i <= 1; ++i) Shatter(G, StuckS - 3.f, 2.4f * static_cast<float>(i), 1.1f); G.Tell("IT IS DOWN!", "Grab the lightning", 1.7f, Swipe::None, 2); G.Drop(Kind::Bolt, G.S + 20.f, G.X.x); }
				if (bLanded && !G.IsDashing() && StuckS - G.S < 27.f) G.StartDash(6.f);           // the griffin makes sure she gets it
				Reach = Clamp01(1.f - (StuckS - G.S - 13.5f) / 30.f); if (StuckS - G.S < 13.5f) { Go(Phase::Prompt); if (G.bLearning && Round == 0) G.AskMove("JUMP ON ITS HEAD!", "Run up its neck and kick it", AskUp); else { G.Hold(.22f, 2.f); G.Tell("JUMP!", "Run up its neck", 2.f, Swipe::Up, 2); } }
			}
			else if (T > .30f || StuckS - G.S < 6.5f) { Go(Phase::Leap); G.Hold(1.f, 0.f); G.Say("jump"); FromS = G.S; FromX = G.X.x; FromY = G.Y; }
			break;
		}
		case Phase::Leap:
		{
			Seek(H, Vec3(0.f, 2.5f, StuckS), Vec3(0.f, .03f, -1.f), 16.f, Dt); H.Roll = Lerp(H.Roll, 0.f, 10.f * Dt); H.Coil = MoveTowards(H.Coil, .1f, 2.f * Dt); Vec3 Back; const Vec3 Crown = NeckPoint(H, .95f, Back) + Back * 1.05f; const float K = Clamp01(T / .46f); const Vec3 P = Arc(Vec3(FromX, FromY, FromS), Crown, K, 1.5f); G.Carry(Move::Jump, K, P.z, P.x, P.y);
			if (K >= 1.f) { Go(Phase::Climb); G.Say("land"); G.Burst("spark", G.World(P.x, P.y, P.z), .8f); } break;
		}
		case Phase::Climb:
		{
			Seek(H, Vec3(0.f, 2.5f, StuckS), Vec3(0.f, .03f, -1.f), 16.f, Dt); H.Roll = Lerp(H.Roll, 0.f, 10.f * Dt); H.Coil = MoveTowards(H.Coil, .1f, 2.f * Dt); const float K = Clamp01(T / .78f); Vec3 Back; const Vec3 P = NeckPoint(H, Lerp(.95f, .52f, K), Back) + Back * 1.05f; G.Carry(Move::Run, 0.f, P.z, P.x, P.y); Apex = P;
			if (K >= 1.f) { Go(Phase::Spring); Kick = 0; bLanded = false; G.Say("jump"); G.Say("roar", .8f); G.Kick(.3f); } break;
		}
		case Phase::Spring: case Phase::Kicks: case Phase::Land:
		{
			const Vec3 Hang(0.f, Apex.y + 2.6f, Apex.z + 5.f);
			if (Now != Phase::Land && !H.bLimp) { const float Shove = Now == Phase::Kicks && T > .24f ? 2.3f * (1.f - Clamp01((T - .24f) / .24f)) : 0.f; Seek(H, Hang + Vec3(Shove * .5f * (Kick % 2 ? 1.f : -1.f), 1.25f + Shove * .5f, 4.5f + Shove), Vec3(Shove * (Kick % 2 ? .7f : -.7f), -.1f + Shove * .35f, -1.f), Now == Phase::Spring ? 9.f : 20.f, Dt); H.Jaw = Lerp(H.Jaw, Shove > 0.f ? 1.f : .6f, 12.f * Dt); H.Roll = Shove * .55f * (Kick % 2 ? -1.f : 1.f); H.Coil = MoveTowards(H.Coil, Shove > 0.f ? 1.3f : .4f, 9.f * Dt); }
			if (Now == Phase::Spring) { const float K = Clamp01(T / .56f); const Vec3 P = Arc(Apex, Hang, K, 1.9f); G.Carry(Move::Flip, K, P.z, P.x, P.y); if (K >= 1.f) { Go(Phase::Kicks); bLanded = false; } break; }
			if (Now == Phase::Kicks)
			{
				const int N = Round == 2 ? 3 : 1; const bool bLast = Kick == N - 1; constexpr float Long = .50f; const Move M = bLast ? (Round == 0 ? Move::SpinKick : Move::Smash) : Kick == 0 ? Move::Uppercut : Move::SpinKick; const float K = Clamp01(T / Long);
				G.Carry(M, K, Hang.z + .7f * std::sin(Pi * K), 0.f, Hang.y + (M == Move::Uppercut ? 1.1f : .4f) * std::sin(Pi * K));
				if (!bLanded && K >= .5f)
				{
					bLanded = true; G.Hold(.06f, .11f); G.Kick(bLast ? 1.f : .6f); G.Say("hit"); G.Say(bLast ? "yell" : "effort", .9f); G.Gain(bLast ? 2500 : 500, bLast ? "KNOCKOUT!" : ""); G.Burst(bLast ? "blow" : "hit", G.World(.2f, Hang.y + .9f, Hang.z + 1.7f), bLast ? 2.f : 1.2f); G.Tell(bLast ? "KNOCKOUT!" : Kick == 0 ? "ONE!" : "TWO!", "", bLast ? 1.2f : .5f, Swipe::None, 2);
					if (bLast) { H.bLimp = true; H.Vel = Vec3(Side[Round] * 10.f, 15.f, 24.f); G.Say("roar", .8f); G.Hold(.16f, .42f); }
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
			for (int i = 0; i <= N; ++i) { const size_t k = static_cast<size_t>(i); const float U = static_cast<float>(i) / N; Vec3 R = NeckPoint(H, U, B); const float Bend = H.Coil * std::sin(Pi * U) * (1.f - .35f * U), Turn_ = U * 8.2f - Clock * 2.1f; R.x += 2.1f * Bend * std::sin(Turn_); R.z += 1.2f * Bend * std::cos(Turn_ * .9f); R.y += .8f * Bend * std::sin(Turn_ * 1.3f + 1.f) * U; C[k] = G.World(R.x, R.y, R.z); if (i) L[k] = L[k - 1] + (C[k] - C[k - 1]).Length(); }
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
		if (!bTrail) for (size_t i = 0; i <= Skull; ++i) H.Size[i] = Lerp(1.f, H.Big, Clamp01(static_cast<float>(i) / static_cast<float>(Skull) * 2.f - 1.f)); H.Size[Jaw] = H.Size[Skull];
		H.Turn[Jaw] = H.Turn[Skull] * Quat::Axis(Vec3(1.f, 0.f, 0.f), Lerp(-30.f, 12.f, H.Jaw) * Pi / 180.f); H.At[Jaw] = P[Skull] + H.Turn[Skull].Rotate(HydraRest[Jaw] - HydraRest[Skull]) * H.Size[Skull];
	}
}
