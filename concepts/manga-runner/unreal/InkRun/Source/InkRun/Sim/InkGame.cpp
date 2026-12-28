#include "InkGame.h"
#include <algorithm>

namespace InkRun
{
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
		KaijuTimer = Rng.Range(8.f, 16.f);
		StartArea(0, true);
		ResetTrack();
		HeroPose = Pose(); CrewPose = Pose(); CrewPose.bVisible = false;
		for (Pose& P : GangPose) { P = Pose(); P.bVisible = false; }
		Current = GameState::Idle; StateClock = 0.f;
		Tick(0.f);
	}

	void Game::SetState(GameState S)
	{
		const GameState From = Current;
		Current = S; StateClock = 0.f;
		if (S == GameState::Running && From != GameState::Paused) { CrewDist = 2.4f; CrewSince = 0.f; }
		if (S != GameState::Running && S != GameState::Paused) { bGangPending = bGangLive = false; bKaiju = false; }
		static const char* Names[] = { "Idle", "Running", "Crashed", "Revive", "Results", "Paused" };
		Emit(EventType::State, Names[static_cast<int>(S)]);
	}

	void Game::StartRun()
	{
		if (Current != GameState::Idle && Current != GameState::Results) return;
		if (bAdPending) return;
		Stats = RunStats(); Stats.bAssist = Save.ShouldAssist(T);
		RevivesUsed = 0; DashTime = MagnetTime = SafeTime = 0.f;
		bNearRecordShown = bHaulDoubled = false; CloseCallReadyAt = 0.f; RunClock = 0.f;
		LaneIndex = 1; LaneMove.Reset(0.f); LaneX = 0.f; JumpT = SlideT = -1.f; HeroY = 0.f; Squash = 0.f; HeroFall = 0.f; HeroLastX = 0.f;
		CrewX = 0.f; Scale = 1.f;
		AreaNow = 0;                                            // before the track, so its buildings match chapter 1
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
			if (I.Pop >= 0.f && I.bVisible) { I.Pop += Dt; I.Scale = 1.f + 2.5f * I.Pop; I.Pos.y += 6.f * Dt; if (I.Pop > 0.12f) I.bVisible = false; }
		}
		AnimClock += Dt;
		AnimateHero(Dt, Real); AnimateCrew(Dt, Real); AnimateGang(Dt); AnimateKaiju(Dt); AnimateCamera(Dt);
	}

	void Game::Step(float Dt)
	{
		Stats.Seconds += Dt; RunClock += Dt;
		DashTime = std::max(0.f, DashTime - Dt); MagnetTime = std::max(0.f, MagnetTime - Dt); SafeTime = std::max(0.f, SafeTime - Dt);

		SpeedNow = T.SpeedAt(Stats.Distance, Stats.bAssist, IsDashing());
		const float Moved = SpeedNow * Dt;
		const int Before = static_cast<int>(Stats.Distance) / T.MilestoneMeters;
		Stats.Distance += Moved;
		const int After = static_cast<int>(Stats.Distance) / T.MilestoneMeters;
		if (After > Before) { Word(Thousands(static_cast<long long>(After) * T.MilestoneMeters) + "m!", HeroPos() + Vec3(1.3f, 2.8f, 1.f), 0.8f); Sound("ui", 0.7f); }

		// lanes, jump, slide
		LaneMove.To((LaneIndex - 1) * T.LaneWidth, T.LaneChangeSpeed, Dt); LaneX = LaneMove.x;
		if (SlideT >= 0.f) { SlideT += Dt / T.SlideDuration; if (SlideT >= 1.f) SlideT = -1.f; }
		if (JumpT >= 0.f) { JumpT += Dt / T.JumpDuration; if (JumpT >= 1.f) { JumpT = -1.f; Squash = 0.14f; Sound("land", 0.5f); } }
		HeroY = JumpT >= 0.f ? T.JumpHeight * 4.f * JumpT * (1.f - JumpT) : 0.f;

		// the world comes to the hero
		for (Item& I : Live) I.Pos.z -= Moved;
		GangPos.z -= Moved;
		UntilNextPattern -= Moved; NextTrackAhead -= Moved;
		if (UntilNextPattern <= 0.f)
		{
			const Pattern* P = Pick(Stats.Distance);
			if (P) SpawnPattern(*P);
			// measured from the end of this pattern, so long patterns never overlap the next one
			UntilNextPattern = (P ? P->Length : 0.f) + T.PatternGapAt(Stats.Distance, Stats.bAssist) + Rng.Range(0.f, 4.f);
		}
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
			if (JumpT < 0.f) { JumpT = 0.f; SlideT = -1.f; Stats.Jumps++; Sound("jump"); Word("HUP!", HeroPos() + Vec3(0.8f, 2.6f, 0.f), 0.6f); }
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
		UntilNextPattern = T.FirstPatternIn; NextTrackAhead = -T.TrackPieceLength * 2.f;
		FillTrack();
	}

	void Game::FillTrack()
	{
		while (NextTrackAhead < T.SpawnDistance + T.TrackPieceLength * 2.f)
		{
			Item& P = Spawn(ItemKind::TrackPiece, 1, NextTrackAhead, 0.f);
			P.AreaIndex = AreaNow;
			P.SideOffset[0] = Rng.Range(0.f, 4.f); P.SideOffset[1] = Rng.Range(0.f, 4.f);
			NextTrackAhead += T.TrackPieceLength;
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

	void Game::SpawnPattern(const Pattern& P)
	{
		for (const PatternEntry& E : P.Entries) Spawn(E.Kind, E.Lane, T.SpawnDistance + E.ZOffset, E.Height);
	}

	void Game::StartArea(int Index, bool bInstant)
	{
		AreaNow = Index;
		if (bInstant) { FadeT = 1.f; AccentNow = AccentFrom = CurrentArea().Accent; SkyNow = SkyFrom = CurrentArea().Sky; }
		else { FadeT = 0.f; AccentFrom = AccentNow; SkyFrom = SkyNow; }
		if (Current != GameState::Running) return;
		Emit(EventType::Chapter, CurrentArea().DisplayName, {}, static_cast<float>(Index));
		// the gang waits until the chapter card has cleared the roofline
		bGangPending = true; bGangLive = false; GangWait = 2.6f;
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
			if (I.Kind == ItemKind::TrackPiece || !I.bVisible || I.bCollected || I.Pos.z > 3.f) continue;
			const bool bNow = Overlaps(I), bEntered = bNow && !I.bTouching;
			I.bTouching = bNow;
			if (!bEntered) continue;
			if (IsPickup(I.Kind)) { Collect(I); continue; }
			if (IsSafe(I)) continue;
			if (IsInvulnerable())
			{
				if (IsDashing()) Stats.Smashes++;
				I.bVisible = false;
				Sound("smash"); Word("WHAM!", I.Pos + Vec3(0.f, 1.5f, 0.f), 1.f);
				Shake = std::max(Shake, 0.14f);
				continue;
			}
			Crash(I);
			return;
		}
	}

	void Game::PassItems()
	{
		static const char* Words[] = { "NICE!", "WHOOSH!", "CLOSE!", "ZIP!" };
		for (Item& I : Live)
		{
			if (!IsObstacle(I.Kind) || I.bPassed || I.Pos.z > -0.4f) continue;
			I.bPassed = true;
			if (I.Kind == ItemKind::Wall || !I.bVisible || I.Lane != LaneIndex || !IsSafe(I) || IsDashing()) continue;
			Stats.CloseCalls++;
			if (RunClock < CloseCallReadyAt) continue;
			CloseCallReadyAt = RunClock + 0.7f;
			Sound("whoosh", 0.6f); Word(Words[Rng.Index(4)], HeroPos() + Vec3(-1.1f, 2.3f, 0.5f), 0.55f);
		}
	}

	void Game::Collect(Item& I)
	{
		I.bCollected = true; I.Pop = 0.f;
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
		SetState(GameState::Crashed);
		Shake = 0.35f; Scale = 0.3f;                            // the manga freeze-frame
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
		JumpT = SlideT = -1.f; HeroY = 0.f; HeroFall = 0.f;
		for (Item& I : Live) if (IsObstacle(I.Kind) && I.Pos.z < 14.f) I.bVisible = false;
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
		HeroFall = 0.f; LaneMove.Reset(0.f); LaneX = 0.f; LaneIndex = 1; HeroY = 0.f;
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

	void Game::AnimateHero(float Dt, float Real)
	{
		Pose& P = HeroPose;
		if (Current == GameState::Paused) return;
		if (Current == GameState::Crashed || Current == GameState::Revive || Current == GameState::Results)
		{
			// tip over and stay down until the next run or the revive
			HeroFall = MoveTowards(HeroFall, 1.f, Real * 3.f);
			HeroY = MoveTowards(HeroY, 0.f, Real * 4.f);
			P.bVisible = true; P.Pos = HeroPos(); P.Scale = { 1.f, 1.f, 1.f };
			P.Pitch = -85.f * HeroFall; P.Roll = 25.f * HeroFall; P.Bob = 0.f;
			return;
		}
		HeroFall = 0.f;
		// revive grace: blink
		P.bVisible = !(SafeTime > 0.f && !IsDashing()) || static_cast<int>(AnimClock * 12.f) % 2 == 0;

		HeroPhase = std::fmod(HeroPhase + Dt * (Current == GameState::Running ? SpeedNow : 6.f) * 1.25f, 2.f * Pi);
		const float S = std::sin(HeroPhase), C = std::cos(HeroPhase);
		const bool bAir = IsAirborne(), bSlide = IsSliding();
		P.LegL = S * 42.f; P.LegR = -S * 42.f; P.ArmL = -S * 38.f; P.ArmR = S * 38.f;
		if (bAir) { P.LegL = 35.f; P.LegR = -15.f; P.ArmL = P.ArmR = -150.f; }
		if (bSlide) { P.LegL = P.LegR = 70.f; P.ArmL = P.ArmR = -60.f; }
		P.Bob = bAir || bSlide ? 0.f : std::fabs(C) * 0.06f;

		Squash = std::max(0.f, Squash - Dt);
		const float K = Squash / 0.14f;
		P.Scale = { 1.f + 0.18f * K, bSlide ? 0.55f : 1.f - 0.22f * K, 1.f };

		// lean into lane changes
		if (Dt > 0.f)
		{
			const float Vx = (LaneX - HeroLastX) / Dt; HeroLastX = LaneX;
			HeroLean = Lerp(HeroLean, Clamp(-Vx * 2.2f, -14.f, 14.f), Dt * 10.f);
		}
		P.Pos = HeroPos(); P.Pitch = bAir ? -8.f : 6.f; P.Roll = HeroLean;
	}

	void Game::AnimateCrew(float Dt, float Real)
	{
		Pose& P = CrewPose;
		if (Current == GameState::Paused) return;
		const bool bRunning = Current == GameState::Running;
		P.bVisible = Current != GameState::Idle;
		if (!P.bVisible) return;
		if (bRunning)
		{
			CrewSince += Dt;
			const float Target = IsDashing() ? 8.5f : Lerp(2.4f, 6.5f, CrewSince / 12.f);        // a dash leaves the Crew behind
			CrewDist = MoveTowards(CrewDist, Target, Dt * 2.5f);
		}
		else CrewDist = MoveTowards(CrewDist, 1.3f, Real * 4.f);
		CrewX = Lerp(CrewX, LaneX, std::min(1.f, Dt * 4.f));                                    // lags, so it visibly reacts to lane changes
		P.Pos = { CrewX, 0.f, -CrewDist };
		if (!bRunning) { P.LegL = P.LegR = 0.f; P.ArmL = P.ArmR = -60.f; P.Pitch = 12.f; P.Bob = 0.f; return; }   // gotcha
		CrewPhase = std::fmod(CrewPhase + Dt * SpeedNow * 1.2f, 2.f * Pi);
		const float S = std::sin(CrewPhase);
		P.LegL = -S * 46.f; P.LegR = S * 46.f; P.ArmL = S * 40.f; P.ArmR = -S * 40.f;
		P.Bob = std::fabs(std::cos(CrewPhase)) * 0.07f; P.Pitch = 10.f;
	}

	void Game::AnimateGang(float Dt)
	{
		if (Current == GameState::Running && bGangPending)
		{
			GangWait -= Dt;
			if (GangWait <= 0.f) { bGangPending = false; bGangLive = true; GangPos = { -(T.LaneWidth * 2.05f + 0.35f), CurrentArea().RoofHeight, 70.f }; }
		}
		if (bGangLive && GangPos.z < -9.f) bGangLive = false;
		GangPhase += Dt * 9.f;
		for (int i = 0; i < 3; ++i)
		{
			Pose& P = GangPose[static_cast<size_t>(i)];
			P.bVisible = bGangLive;
			const float Ph = GangPhase + i * 2.1f;
			P.Pos = GangPos + Vec3(i == 1 ? -0.5f : 0.f, std::max(0.f, std::sin(Ph)) * 0.18f, i * 1.1f);
			P.Yaw = 90.f;                                                                       // facing the track
			P.ArmRollL = 150.f + std::sin(Ph) * 20.f;                                           // fist in the air
			P.ArmRollR = -40.f + std::sin(Ph * 1.3f) * 25.f;                                    // pointing at the hero
		}
	}

	void Game::AnimateKaiju(float Dt)
	{
		if (Current != GameState::Running) return;
		if (!bKaiju)
		{
			KaijuTimer -= Dt;
			if (KaijuTimer > 0.f) return;
			bKaiju = true; KaijuDir = Rng.Value() < 0.5f ? 1 : -1; KaijuX = -KaijuDir * 16.f; KaijuSize = 9.f * Rng.Range(0.85f, 1.25f);
			Sound("rumble");
		}
		KaijuX += KaijuDir * 7.f * Dt;
		if (std::fabs(KaijuX) > 16.f) { bKaiju = false; KaijuTimer = Rng.Range(18.f, 40.f); }
	}

	void Game::AnimateCamera(float Dt)
	{
		const float Prev = CamX;
		CamX = Lerp(CamX, LaneX * 0.45f, Dt * 6.f);
		const bool bRunning = Current == GameState::Running && !IsAirborne() && !IsSliding();
		CamPhase = std::fmod(CamPhase + Dt * SpeedNow * 2.5f, 2.f * Pi);
		CamBob = Lerp(CamBob, bRunning ? std::sin(CamPhase) * 0.035f : 0.f, Dt * 12.f);
		if (Dt > 0.f) CamRoll = Lerp(CamRoll, Clamp(-(CamX - Prev) / Dt * 1.5f, -3.f, 3.f), Dt * 8.f);
		CamFov = Lerp(CamFov, IsDashing() ? 74.f : 60.f, Dt * 5.f);
		Vec3 Jolt;
		if (Shake > 0.f) { Jolt = Vec3(Rng.Range(-1.f, 1.f), Rng.Range(-1.f, 1.f), Rng.Range(-1.f, 1.f)) * (Shake * 0.6f); Shake = std::max(0.f, Shake - Dt * 0.8f); }
		View.Pos = Vec3(CamX, 3.4f + CamBob, -6.5f) + Jolt;
		View.PitchDown = std::atan2(3.4f - 1.2f, 16.5f) * 180.f / Pi;
		View.Roll = CamRoll; View.VerticalFov = CamFov;
	}
}
