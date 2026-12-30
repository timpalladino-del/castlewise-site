#include "InkGame.h"
#include <algorithm>

namespace InkRun
{
#include "InkRigs.inl"

	Game::Game() : HeroAnim(HeroRig()), CrewAnim(CrewRig()) {}

	static Vec3 Cross(const Vec3& a, const Vec3& b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }

	void CameraView::Axes(Vec3& Right, Vec3& Up, Vec3& Ahead) const
	{
		Ahead = LookAt - Pos; Ahead = Ahead * (1.f / std::max(1e-4f, Ahead.Length()));
		Vec3 X = Cross({ 0.f, 1.f, 0.f }, Ahead); X = X * (1.f / std::max(1e-4f, X.Length())); const Vec3 Y = Cross(Ahead, X);
		const float A = Roll * 3.14159265f / 180.f, C = std::cos(A), S = std::sin(A);
		Right = X * C - Y * S; Up = X * S + Y * C;
	}

	// ---- trigger shapes, metres, relative to the item's origin ----

	struct Trigger { Vec3 Centre, Half; float Radius; };        // Radius > 0 means a sphere

	static Trigger TriggerFor(ItemKind K)
	{
		switch (K)
		{
		case ItemKind::Barrier: return { { 0.f, 0.5f, 0.f },  { 0.8f, 0.4f, 0.2f },     0.f };
		case ItemKind::Sign:    return { { 0.f, 1.78f, 0.f }, { 0.875f, 0.475f, 0.15f }, 0.f };
		case ItemKind::Wall:    return { { 0.f, 1.3f, 3.f },  { 0.95f, 1.3f, 3.f },     0.f };
		case ItemKind::Gap:     return { { 0.f, 0.5f, 1.2f }, { 0.9f, 0.6f, 1.5f },     0.f };
		case ItemKind::Coin:    return { { 0.f, 0.6f, 0.f },  {},                       0.45f };
		default:                return { { 0.f, 0.8f, 0.f },  {},                       0.6f };
		}
	}

	constexpr float HeroRadius = 0.35f, HeroTall = 1.8f, HeroLow = 0.9f;
	constexpr float MaxStepMetres = 0.2f;                       // the world moves at most this far between collision checks
	constexpr float CrashFreezeSeconds = 0.9f, FakeRewardedSeconds = 3.f;
	constexpr float Pi = 3.14159265f;

	// ---- boot and flow ----

	void Game::Boot(uint64_t Seed)
	{
		Rng.Reset(Seed);
		Save.Sessions++;
		Missions::EnsureDay(Save, Today());
		Emit(EventType::SaveNeeded, "");
		StartArea(0, true);
		ResetTrack(); ResetFigures(); OnStage = 1.f;
		Current = GameState::Idle; StateClock = 0.f;
		Tick(0.f);
	}

	void Game::SetState(GameState S)
	{
		const GameState From = Current;
		Current = S; StateClock = 0.f;
		if (S == GameState::Running && From != GameState::Paused) { CrewDist = 2.6f; CrewSince = 0.f; }
		static const char* Names[] = { "Idle", "Running", "Crashed", "Revive", "Results", "Paused" };
		Emit(EventType::State, Names[static_cast<int>(S)]);
	}

	void Game::StartRun()
	{
		if (Current != GameState::Idle && Current != GameState::Results) return;
		if (bAdPending) return;
		if (Current == GameState::Results) { ResetFigures(); OnStage = 0.f; }
		Stats = RunStats(); Stats.bAssist = Save.ShouldAssist(T);
		RevivesUsed = 0; DashTime = MagnetTime = SafeTime = 0.f;
		bNearRecordShown = bHaulDoubled = false; CloseCallReadyAt = 0.f; RunClock = 0.f;
		LaneIndex = 1; LaneMove.Reset(0.f); LaneX = 0.f; JumpT = SlideT = -1.f; HeroY = 0.f; Scale = 1.f;
		ResetTrack();
		SetState(GameState::Running);
		StartArea(0, true);
		Emit(EventType::Analytics, std::string("run_start assist=") + (Stats.bAssist ? "1" : "0"));
	}

	void Game::Pause() { if (Current == GameState::Running) { Scale = 0.f; SetState(GameState::Paused); } }
	void Game::Resume() { if (Current == GameState::Paused) { Scale = 1.f; SetState(GameState::Running); } }

	void Game::Tick(float Real)
	{
		Real = Clamp(Real, 0.f, 0.1f);                          // a hitch slows the game down instead of skipping obstacles
		StateClock += Real;

		if (FakeAdTimer >= 0.f)
		{
			FakeAdTimer -= Real;
			if (FakeAdTimer < 0.f) { auto Done = std::move(FakeAdDone); FakeAdDone = nullptr; if (Done) Done(true); }
		}
		if (Current == GameState::Crashed && StateClock >= CrashFreezeSeconds) { Scale = 1.f; AfterCrash(); }
		if (Current == GameState::Revive && !bAdPending) { ReviveLeft -= Real; if (ReviveLeft <= 0.f) GiveUp(); }

		const float Dt = Real * Scale;
		if (Current == GameState::Running && Dt > 0.f)
		{
			const float Ahead = T.SpeedAt(Stats.Distance, Stats.bAssist, IsDashing()) * Dt;
			const int Steps = std::max(1, static_cast<int>(std::ceil(Ahead / MaxStepMetres)));
			for (int i = 0; i < Steps && Current == GameState::Running; ++i) Step(Dt / Steps);
		}
		for (Item& I : Live)
		{
			if (IsPickup(I.Kind)) I.SpinDegrees = std::fmod(I.SpinDegrees + 240.f * Dt, 360.f);
			if (I.bSmashed && I.bVisible) { I.SmashAge += Dt; I.Fly.y -= 22.f * Dt; I.Pos = I.Pos + I.Fly * Dt; I.Tumble += 420.f * Dt; if (I.SmashAge > 1.4f) I.bVisible = false; }
			if (I.Pop >= 0.f && I.bVisible) { I.Pop += Dt; I.Scale = 1.f + 2.5f * I.Pop; I.Pos.y += 6.f * Dt; if (I.Pop > 0.12f) I.bVisible = false; }
		}
		AnimClock += Dt;
		AnimateHero(Dt, Real); AnimateCrew(Dt, Real); AnimateCamera(Dt, Real);
	}

	void Game::Step(float Dt)
	{
		Stats.Seconds += Dt; RunClock += Dt;
		DashTime = std::max(0.f, DashTime - Dt); MagnetTime = std::max(0.f, MagnetTime - Dt); SafeTime = std::max(0.f, SafeTime - Dt);

		SpeedNow = T.SpeedAt(Stats.Distance, Stats.bAssist, IsDashing()) * std::min(1.f, .35f + Stats.Seconds);      // the first steps build up
		const float Moved = SpeedNow * Dt;
		const int Before = static_cast<int>(Stats.Distance) / T.MilestoneMeters;
		Stats.Distance += Moved;
		const int After = static_cast<int>(Stats.Distance) / T.MilestoneMeters;
		if (After > Before) { Word(Thousands(static_cast<long long>(After) * T.MilestoneMeters) + "m!", HeroPos() + Vec3(1.3f, 2.8f, 1.f), 0.8f); Sound("ui", 0.7f); }

		// lanes, jump, slide
		LaneMove.To((LaneIndex - 1) * T.LaneWidth, T.LaneChangeSpeed, Dt); LaneX = LaneMove.x;
		if (SlideT >= 0.f) { SlideT += Dt / T.SlideDuration; if (SlideT >= 1.f) SlideT = -1.f; }
		if (JumpT >= 0.f) { JumpT += Dt / T.JumpDuration; if (JumpT >= 1.f) { JumpT = -1.f; Sound("land", 0.5f); } }
		HeroY = JumpT >= 0.f ? T.JumpHeight * 4.f * JumpT * (1.f - JumpT) : 0.f;

		// the world comes to the hero
		for (Item& I : Live) I.Pos.z -= Moved;
		UntilNextPattern -= Moved;
		FillTrack();
		Live.erase(std::remove_if(Live.begin(), Live.end(), [this](const Item& I) { return I.Pos.z < -T.DespawnBehind; }), Live.end());

		// chapters
		const int Index = static_cast<int>(Stats.Distance / T.AreaLength) % static_cast<int>(Story::Areas.size());
		if (Index != AreaNow) StartArea(Index, false);
		if (AreaNow == 1) Stats.bReachedHarbor = true;
		if (FadeT < 1.f)
		{
			FadeT = std::min(1.f, FadeT + Dt / T.AccentFadeSeconds);
			AccentNow = Lerp(AccentFrom, CurrentArea().Accent, FadeT); SkyNow = Lerp(SkyFrom, CurrentArea().Sky, FadeT);
		}

		// magnet
		if (MagnetTime > 0.f)
			for (Item& I : Live)
			{
				if (I.Kind != ItemKind::Coin || I.bCollected || I.Pos.z <= -1.f || I.Pos.z >= T.MagnetRange) continue;
				Vec3 To(LaneX - I.Pos.x, HeroY + 0.3f - I.Pos.y, 0.f);
				const float D = To.Length(), S = T.MagnetPullSpeed * Dt;
				I.Pos = D <= S ? Vec3(LaneX, HeroY + 0.3f, I.Pos.z) : I.Pos + To * (S / D);
			}

		TouchItems();
		if (Current != GameState::Running) return;
		PassItems();

		const float Left = Save.BestDistance - Stats.Distance;
		if (!bNearRecordShown && Save.BestDistance > T.NearRecordMeters && Left <= T.NearRecordMeters && Left > 0.f)
		{
			bNearRecordShown = true;
			Emit(EventType::NearRecord, std::to_string(static_cast<int>(std::ceil(Left / 50.f)) * 50) + "m to your record!");
		}
	}

	// ---- input ----

	void Game::OnSwipe(Swipe S)
	{
		if (Current != GameState::Running) return;
		switch (S)
		{
		case Swipe::Left: if (LaneIndex > 0) LaneIndex--; break;
		case Swipe::Right: if (LaneIndex < 2) LaneIndex++; break;
		case Swipe::Up:
			if (JumpT < 0.f) { JumpT = 0.f; SlideT = -1.f; bFlip = Sprint > .5f; Stats.Jumps++; Sound("jump"); Word("HUP!", HeroPos() + Vec3(0.8f, 2.6f, 0.f), 0.6f); }
			break;
		case Swipe::Down:
			if (JumpT >= 0.f) JumpT = std::max(JumpT, 0.8f);     // fast fall
			else if (SlideT < 0.f) { SlideT = 0.f; Stats.Slides++; Sound("slide"); Word("SHHK!", HeroPos() + Vec3(-0.9f, 0.8f, 0.f), 0.55f); }
			break;
		default: break;
		}
	}

	// ---- track ----

	Item& Game::Spawn(ItemKind Kind, int Lane, float Z, float Height)
	{
		Item I; I.Id = NextId++; I.Kind = Kind; I.Lane = Lane; I.Pos = { (Lane - 1) * T.LaneWidth, Height, Z };
		if (IsPickup(Kind)) I.SpinDegrees = std::fmod(Z * 24.f + 7200.f, 360.f);        // a line of coins turns as a wave
		Live.push_back(I);
		return Live.back();
	}

	void Game::ResetTrack()
	{
		Live.clear();
		UntilNextPattern = T.FirstPatternAt - T.SpawnDistance;
		FillTrack();
	}

	void Game::FillTrack()
	{
		while (UntilNextPattern <= 0.f)
		{
			const float Z = T.SpawnDistance + UntilNextPattern, Met = Stats.Distance + Z - 70.f; const Pattern* P = Pick(std::max(0.f, Met));
			if (P) SpawnPattern(*P, Z);
			// measured from the end of this pattern, so long patterns never overlap the next one
			UntilNextPattern += (P ? P->Length : 0.f) + T.PatternGapAt(Met, Stats.bAssist) + Rng.Range(0.f, 4.f);
		}
	}

	const Pattern* Game::Pick(float Distance)
	{
		float Total = 0.f;
		for (const Pattern& P : *Patterns) if (Distance >= P.MinDistance) Total += P.Weight;
		float R = Rng.Value() * Total;
		const Pattern* Last = nullptr;
		for (const Pattern& P : *Patterns)
		{
			if (Distance < P.MinDistance) continue;
			Last = &P; R -= P.Weight;
			if (R <= 0.f) return &P;
		}
		return Last;
	}

	void Game::SpawnPattern(const Pattern& P, float Z)
	{
		for (const PatternEntry& E : P.Entries) Spawn(E.Kind, E.Lane, Z + E.ZOffset, E.Height);
	}

	void Game::StartArea(int Index, bool bInstant)
	{
		AreaBefore = bInstant ? Index : AreaNow; AreaNow = Index;
		if (bInstant) { FadeT = 1.f; AccentNow = AccentFrom = CurrentArea().Accent; SkyNow = SkyFrom = CurrentArea().Sky; }
		else { FadeT = 0.f; AccentFrom = AccentNow; SkyFrom = SkyNow; }
		if (Current != GameState::Running) return;
		Emit(EventType::Chapter, CurrentArea().DisplayName, {}, static_cast<float>(Index));
	}

	// ---- touching things ----

	bool Game::Overlaps(const Item& I) const
	{
		const Trigger Tr = TriggerFor(I.Kind);
		const Vec3 C = I.Pos + Tr.Centre;
		const float Low = HeroY + HeroRadius, High = HeroY + (IsSliding() ? HeroLow : HeroTall) - HeroRadius;   // the capsule's inner segment
		if (Tr.Radius > 0.f)
		{
			const float Y = Clamp(C.y, Low, std::max(Low, High));
			return (Vec3(LaneX, Y, 0.f) - C).Length() <= HeroRadius + Tr.Radius;
		}
		const float Dx = std::max(0.f, std::fabs(LaneX - C.x) - Tr.Half.x), Dz = std::max(0.f, std::fabs(C.z) - Tr.Half.z);
		const float Dy = std::max(0.f, std::max((C.y - Tr.Half.y) - std::max(Low, High), Low - (C.y + Tr.Half.y)));
		return Dx * Dx + Dy * Dy + Dz * Dz <= HeroRadius * HeroRadius;
	}

	/// Barrier needs height, Sign needs a slide, Gap needs to be airborne, Wall can only be dodged.
	bool Game::IsSafe(const Item& I) const
	{
		switch (I.Kind)
		{
		case ItemKind::Barrier: return HeroY > T.BarrierClearHeight;
		case ItemKind::Sign: return IsSliding();
		case ItemKind::Gap: return IsAirborne();
		default: return false;
		}
	}

	void Game::TouchItems()
	{
		for (Item& I : Live)
		{
			if (!I.bVisible || I.bSmashed || I.bCollected || I.Pos.z > 3.f) continue;
			const bool bNow = Overlaps(I), bEntered = bNow && !I.bTouching;
			I.bTouching = bNow;
			if (!bEntered) continue;
			if (IsPickup(I.Kind)) { Collect(I); continue; }
			if (IsSafe(I)) continue;
			if (IsInvulnerable())
			{
				if (IsDashing()) Stats.Smashes++;
				Knock(I);
				Sound("smash"); Word("WHAM!", I.Pos + Vec3(0.f, 1.5f, 0.f), 1.f);
				Shake = std::max(Shake, 0.14f);
				continue;
			}
			Crash(I);
			return;
		}
	}

	/// Knocked aside at full sprint. A hole in the road cannot be, so he runs across it.
	void Game::Knock(Item& I)
	{
		if (I.Kind == ItemKind::Gap) return;
		const float Side = I.Pos.x > LaneX + .3f ? 1.f : I.Pos.x < LaneX - .3f ? -1.f : I.Lane == 0 ? -1.f : I.Lane == 2 ? 1.f : (I.Id % 2 ? 1.f : -1.f);
		I.bSmashed = true; I.SmashAge = 0.f; I.Fly = I.Kind == ItemKind::Wall ? Vec3(Side * 13.f, 9.f, SpeedNow * .9f + 6.f) : Vec3(Side * 6.f, 8.5f, SpeedNow * .8f + 9.f);
		Emit(EventType::Burst, "smash", I.Pos + Vec3(0.f, 1.f, 0.f), I.Kind == ItemKind::Wall ? 2.f : 1.f);
	}

	void Game::PassItems()
	{
		static const char* Words[] = { "NICE!", "WHOOSH!", "CLOSE!", "ZIP!" };
		for (Item& I : Live)
		{
			if (!IsObstacle(I.Kind) || I.bPassed || I.Pos.z > -0.4f) continue;
			I.bPassed = true;
			if (I.Kind == ItemKind::Wall || !I.bVisible || I.bSmashed || I.Lane != LaneIndex || !IsSafe(I) || IsDashing()) continue;
			Stats.CloseCalls++;
			if (RunClock < CloseCallReadyAt) continue;
			CloseCallReadyAt = RunClock + 0.7f;
			Sound("whoosh", 0.6f); Word(Words[Rng.Index(4)], HeroPos() + Vec3(-1.1f, 2.3f, 0.5f), 0.55f);
		}
	}

	void Game::Collect(Item& I)
	{
		I.bCollected = true; I.Pop = 0.f; Emit(EventType::Burst, I.Kind == ItemKind::Coin ? "coin" : "power", I.Pos, 1.f);
		switch (I.Kind)
		{
		case ItemKind::Coin: Stats.Coins++; Sound("coin", 0.8f); break;
		case ItemKind::Magnet: MagnetTime = T.MagnetDuration; Sound("power"); Word("MAGNET!", HeroPos() + Vec3(0.f, 2.5f, 0.f), 1.f); break;
		case ItemKind::Dash: DashTime = T.DashDuration; Sound("power"); Word("DASH!", HeroPos() + Vec3(0.f, 2.5f, 0.f), 1.4f); break;
		default: break;
		}
	}

	void Game::Word(const std::string& Text, Vec3 Pos, float Size) { Emit(EventType::Word, Text, Pos, Size); }

	// ---- crash, revive, results ----

	void Game::Crash(Item& O)
	{
		CrashKind = O.Kind;
		Word("WHAM!", HeroPos() + Vec3(0.f, 2.f, 0.f), 1.8f);
		Word("DON!", HeroPos() + Vec3(1.2f, 1.f, 0.f), 0.9f);
		CrashT = 0.f; SetState(GameState::Crashed);
		Shake = 0.35f; Scale = 0.3f;                            // a slow-motion beat
		Sound("crash");
		Emit(EventType::Analytics, "crash distance=" + std::to_string(static_cast<int>(Stats.Distance)) + " kind=" + KindName(O.Kind));
	}

	void Game::AfterCrash()
	{
		if (RevivesUsed < T.RevivesPerRun && RewardedReady()) { ReviveLeft = T.ReviveCountdownSeconds; SetState(GameState::Revive); }
		else EndRun();
	}

	void Game::ShowRewarded(const std::string& Placement, std::function<void(bool)> Done)
	{
		bAdPending = true;
		auto Finish = [this, Done](bool bRewarded)
		{
			if (!bAdPending) return;                            // an ad network may call back twice
			bAdPending = false;
			if (bRewarded) Save.RewardedWatched++;
			Done(bRewarded);
		};
		if (Ads) Ads->ShowRewarded(Placement, Finish);
		else { FakeAdTimer = FakeRewardedSeconds; FakeAdDone = Finish; }
	}

	void Game::RequestRevive()
	{
		if (Current != GameState::Revive || bAdPending) return;  // a second tap while the ad is up must not revive twice
		ShowRewarded("revive", [this](bool bRewarded) { if (Current != GameState::Revive) return; if (bRewarded) Revive(); else EndRun(); });
	}

	void Game::GiveUp() { if (Current == GameState::Revive && !bAdPending) EndRun(); }

	void Game::Revive()
	{
		RevivesUsed++; Stats.Revives++;
		SafeTime = T.ReviveInvulnerability; Scale = 1.f;
		JumpT = SlideT = -1.f; HeroY = 0.f; Stats.Seconds = std::max(Stats.Seconds, 1.f);
		for (Item& I : Live) if (IsObstacle(I.Kind) && I.Pos.z < 14.f) { if (I.Kind == ItemKind::Gap) I.bVisible = false; else Knock(I); }
		Sound("revive");
		SetState(GameState::Running);
		Word("AGAIN!", HeroPos() + Vec3(0.f, 3.f, 0.f), 1.4f);
		Emit(EventType::Analytics, "revive distance=" + std::to_string(static_cast<int>(Stats.Distance)));
	}

	void Game::EndRun()
	{
		Scale = 1.f;
		LastResult = RunResult();
		LastResult.bRecord = static_cast<int>(Stats.Distance) > Save.BestDistance;
		if (LastResult.bRecord) Save.BestDistance = static_cast<int>(Stats.Distance);
		Missions::EnsureDay(Save, Today());
		const MissionResult M = Missions::ApplyRun(Save, Stats);
		LastResult.MissionsCleared = M.Cleared; LastResult.MissionCoins = M.CoinsEarned;
		Save.Bank += Stats.Coins + M.CoinsEarned;
		Save.RecordRun(Stats.Seconds, T);
		if (!M.Cleared.empty()) Sound("clear");
		SetState(GameState::Results);
		Emit(EventType::SaveNeeded, "");
		Emit(EventType::Analytics, "run_end distance=" + std::to_string(static_cast<int>(Stats.Distance)) + " coins=" + std::to_string(Stats.Coins) + " record=" + (LastResult.bRecord ? "1" : "0"));
	}

	void Game::RequestDoubleCoins()
	{
		if (!CanDoubleCoins()) return;
		ShowRewarded("haul", [this](bool bRewarded)
		{
			if (!bRewarded || bHaulDoubled) return;
			bHaulDoubled = true; Save.Bank += Stats.Coins; Sound("clear"); Emit(EventType::SaveNeeded, "");
		});
	}

	void Game::MaybeInterstitial()
	{
		if (Ads && !Ads->IsInterstitialReady()) return;
		if (!AdPacing::CanShowInterstitial(Save, T, NowUnix())) return;
		AdPacing::RecordInterstitial(Save, NowUnix());
		Emit(EventType::SaveNeeded, ""); Emit(EventType::Analytics, "interstitial_shown");
		if (Ads) Ads->ShowInterstitial();
	}

	void Game::BackToStart()
	{
		if (Current != GameState::Results || bAdPending) return;
		MaybeInterstitial();
		Missions::EnsureDay(Save, Today());
		ResetFigures(); OnStage = 1.f; LaneMove.Reset(0.f); LaneX = 0.f; LaneIndex = 1; HeroY = 0.f;
		StartArea(0, true); ResetTrack();
		SetState(GameState::Idle);
	}

	void Game::ToggleSound() { Save.bSoundOn = !Save.bSoundOn; Sound("ui"); Emit(EventType::SaveNeeded, ""); }
	void Game::BuyStarterBundle() { if (!Save.bStarterBought) { Offers::GrantStarterBundle(Save); Sound("clear"); Emit(EventType::SaveNeeded, ""); Emit(EventType::Analytics, "starter_bought"); } }
	bool Game::BuyOrWear(const std::string& Id)
	{
		if (!Offers::BuyOrWear(Save, Id)) return false;
		Sound("ui"); Emit(EventType::SaveNeeded, ""); Emit(EventType::Analytics, "outfit " + Id);
		return true;
	}

	float Game::SpeedLineIntensity() const
	{
		if (Current != GameState::Running) return 0.f;
		const float Ramp = Clamp01((T.SpeedAt(Stats.Distance, false, false) - T.BaseSpeed) / T.MaxSpeedBonus);
		return Clamp01(0.04f + Ramp * 0.14f + (IsDashing() ? 0.75f : 0.f) + (IsAirborne() ? 0.1f : 0.f));
	}

	// ---- figures ----

	void Game::ResetFigures()
	{
		HeroAnim = BodyAnimator(HeroRig()); CrewAnim = BodyAnimator(CrewRig());
		CrewMove.Reset(0.f); CrewSide.Reset(1.f); Sprint = CrashT = Knockback = CamX = CamY = CamRoll = Shake = 0.f; CamFov = 60.f; bFlip = false;
	}

	/// Turns a whole figure about the vertical through its own spot, then moves it.
	static void Place(Figure& F, const BodyPose& From, float Turn, const Vec3& About, const Vec3& Move)
	{
		F.Body = From; F.Pos = About + Move;
		const Quat Q = Quat::Axis({ 0.f, 1.f, 0.f }, Turn);
		for (size_t i = 0; i < JointCount; ++i)
		{
			if (Turn != 0.f) { F.Body.Turn[i] = Q * From.Turn[i]; F.Body.At[i] = About + Q.Rotate(From.At[i] - About); }
			F.Body.At[i] = F.Body.At[i] + Move;
		}
	}

	void Game::AnimateHero(float Dt, float Real)
	{
		if (Current == GameState::Paused) return;
		const bool bDown = Current == GameState::Crashed || Current == GameState::Revive || Current == GameState::Results, bIdle = Current == GameState::Idle;
		AnimInput In; In.LaneX = LaneX; In.LaneV = LaneMove.v; In.LaneTo = static_cast<float>(LaneIndex - 1) * T.LaneWidth; In.Speed = std::max(5.f, SpeedNow);
		float Step = Dt;
		if (bDown)
		{
			// thrown back from what he hit, or down into the hole; he stays there until the next run or the revive
			const bool bHole = CrashKind == ItemKind::Gap;
			Step = Real * .8f; CrashT += Step; Sprint = MoveTowards(Sprint, 0.f, Real * 4.f);
			HeroY = MoveTowards(HeroY, bHole ? -1.05f : 0.f, Real * (bHole ? 3.2f : 4.f));
			Knockback += ((bHole ? .9f : -.85f) - Knockback) * (1.f - std::exp(-6.f * Step));
			In.Now = Move::Crash; In.T = CrashT; In.LaneTo = LaneX; In.LaneV = 0.f; In.Speed = 5.f;
		}
		else if (bIdle) { Step = Real; In.Now = Move::Idle; In.T = AnimClock; OnStage = 1.f; }
		else
		{
			Sprint = MoveTowards(Sprint, IsDashing() ? 1.f : 0.f, Dt * 3.2f); OnStage = MoveTowards(OnStage, 0.f, Dt / .85f); Knockback = MoveTowards(Knockback, 0.f, Dt * 3.f);
			In.Now = IsAirborne() ? (bFlip ? Move::Flip : Move::Jump) : IsSliding() ? Move::Slide : Move::Run; In.T = std::max(0.f, IsAirborne() ? JumpT : SlideT);
		}
		In.Dash = Sprint; In.Height = HeroY;
		if (Step > 0.f || bIdle) HeroAnim.Tick(In, Step);
		// revive grace: blink
		HeroFigure.bVisible = !(SafeTime > 0.f && !IsDashing() && Current == GameState::Running) || static_cast<int>(AnimClock * 12.f) % 2 == 0;
		Place(HeroFigure, HeroAnim.Pose(), Pi * .94f * Smooth01(1.f - (1.f - OnStage) * 1.7f), { LaneX, 0.f, 0.f }, { 0.f, 0.f, Knockback });
	}

	/// The chaser starts at the hero's shoulder, falls behind out of sight, and catches up the moment the hero goes down.
	void Game::AnimateCrew(float Dt, float Real)
	{
		if (Current == GameState::Paused) return;
		if (Current == GameState::Idle) { CrewFigure.bVisible = false; return; }
		const bool bRunning = Current == GameState::Running; const float Step = bRunning ? Dt : Real;
		if (bRunning)
		{
			CrewSince += Dt;
			CrewDist += ((CrewSince < 2.6f && !IsDashing() ? 1.35f : 7.f) - CrewDist) * (1.f - std::exp(-(CrewSince < 2.6f ? 2.2f : IsDashing() ? 2.5f : .8f) * Dt));
		}
		else CrewDist += (1.75f - CrewDist) * (1.f - std::exp(-3.2f * Real));
		const float To = static_cast<float>(LaneIndex - 1) * T.LaneWidth, Side = LaneIndex == 2 ? -1.f : LaneIndex == 0 ? 1.f : CrewSide.x < 0.f ? -1.f : 1.f;
		CrewSide.To(Side, 5.f, Step); CrewMove.To(To, 7.f, Step);                                // lags, so he visibly reacts to lane changes
		const float X = CrewMove.x + .92f * CrewSide.x;
		AnimInput In; In.LaneX = X; In.LaneV = CrewMove.v + .92f * CrewSide.v; In.LaneTo = To + .92f * Side; In.Speed = std::max(6.f, SpeedNow); In.Now = bRunning || CrewDist > 2.3f ? Move::Run : Move::Idle; In.T = AnimClock;
		if (Step > 0.f) CrewAnim.Tick(In, Step);
		CrewFigure.bVisible = CrewDist < 4.6f;
		Place(CrewFigure, CrewAnim.Pose(), 0.f, { X, 0.f, 0.f }, { 0.f, 0.f, -CrewDist });
	}

	void Game::AnimateCamera(float Dt, float Real)
	{
		const auto Near = [Dt](float Quickness) { return 1.f - std::exp(-Quickness * Dt); };       // springs: the camera arrives a little after the hero
		CamX += (LaneX * .78f - CamX) * Near(7.f); CamY += (std::max(0.f, HeroY) * .42f - CamY) * Near(9.f); CamFov += (60.f + 17.f * Sprint - CamFov) * Near(5.f); CamRoll += ((LaneX * .78f - CamX) * 1.6f - CamRoll) * Near(8.f);
		Vec3 Jolt; if (Shake > 0.f) { Jolt = Vec3(std::sin(AnimClock * 91.f), std::sin(AnimClock * 73.f + 1.f), std::sin(AnimClock * 57.f + 2.f)) * (Shake * .55f); Shake = std::max(0.f, Shake - std::max(Dt, Real * .5f) * .8f); }
		const float Tread = Current == GameState::Running ? .012f * Sprint * std::sin(AnimClock * 174.f) + (IsAirborne() || IsSliding() ? 0.f : .010f * std::sin(4.f * Pi * HeroAnim.Phase())) : 0.f;
		const Vec3 Chase(CamX, 2.95f + CamY - .45f * Sprint + Tread, -4.7f + .95f * Sprint), Ahead(CamX * .92f, 1.55f + CamY * .8f + .1f * Sprint, 4.2f);
		// the title page: standing in front of him at chest height, drifting a little
		const float K = Smooth01(OnStage), Drift = std::sin(AnimClock * .5f) * .10f;
		View.Pos = Lerp(Chase, { .28f + Drift, 1.28f, -3.75f }, K) + Jolt; View.LookAt = Lerp(Ahead, { 0.f, .98f, 0.f }, K); View.Roll = CamRoll; View.VerticalFov = Lerp(CamFov, 52.f, K);
	}
}
