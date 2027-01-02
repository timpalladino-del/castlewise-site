#include "TorchGame.h"
#include <algorithm>

namespace Torch
{
	namespace
	{
		constexpr float Pi = 3.14159265f, JumpHigh = 1.75f, JumpTime = .68f, SlideTime = .74f, Lane_ = Course::LaneWidth, BossAt = Course::MergeAt + 48.f, StopAt = Course::BeaconAt - 4.5f;
		const Vec3 Up(0.f, 1.f, 0.f);
	}

	void CameraView::Axes(Vec3& Right, Vec3& U, Vec3& Ahead) const
	{
		Ahead = Unit(LookAt - Pos, Vec3(0.f, 0.f, 1.f)); const Vec3 R = Unit(Cross(Up, Ahead), Vec3(1.f, 0.f, 0.f)), V = Cross(Ahead, R);
		Right = R * std::cos(Roll) + V * std::sin(Roll); U = Cross(Ahead, Right);
	}
	float CameraView::HalfWidthTan(float Aspect) const { return std::tan(FovY * Pi / 360.f) * Aspect; }

	Game::Game() { ToTitle(); }

	// ---- what stands on the road. Lanes are -1, 0, 1. Every row leaves at least one way through.
	void Game::Place()
	{
		Items.clear(); Braziers.clear();                                         // numbers are never used twice: the host keeps one picture per number
		auto Put = [this](Road R, Kind K, float At, float L, int Lanes = 1, float High = 0.f) { Item I; I.Id = NextId++; I.What = K; I.On = R; I.S = At; I.X = L * Lane_; I.Lanes = Lanes; I.Y = High; Items.push_back(I); };
		auto Line = [&](Road R, float At, int L, int N) { for (int i = 0; i < N; ++i) Put(R, Kind::Ember, At + 2.6f * static_cast<float>(i), static_cast<float>(L), 1, .95f); };
		auto Hop = [&](Road R, float At, int L) { for (int i = -2; i <= 2; ++i) { const float U = static_cast<float>(i) / 2.f; Put(R, Kind::Ember, At + 4.2f * U, static_cast<float>(L), 1, 1.f + 1.45f * (1.f - U * U)); } };
		auto Low = [&](Road R, float At) { Put(R, Kind::Low, At, 0.f, 3); }; auto High = [&](Road R, float At) { Put(R, Kind::High, At, 0.f, 3); };
		auto One = [&](Road R, float At, int L) { Put(R, Kind::Block, At, static_cast<float>(L)); };
		auto Two = [&](Road R, float At, int Free) { for (int l = -1; l <= 1; ++l) if (l != Free) One(R, At, l); };

		const Road C = Road::Cliffs, O = Road::Ocean, U = Road::Underworld, W = Road::Causeway;
		if (bLearning) { Line(C, 37.f, -1, 6); Line(C, 62.f, 0, 6); Line(C, 86.f, 1, 5); One(C, 118.f, 1); One(C, 118.f, 0); Line(C, 112.f, -1, 4); Low(C, 144.f); Hop(C, 144.f, -1); Hop(C, 144.f, 0); High(C, 168.f); Line(C, 176.f, 0, 4); Low(C, 194.f); High(C, 216.f); }     // one new thing at a time, with room to breathe
		else
		{
		Line(C, 26.f, 0, 6); One(C, 62.f, 0); Line(C, 58.f, -1, 4); Low(C, 92.f); Hop(C, 92.f, 0); High(C, 122.f); Line(C, 132.f, 1, 5); Two(C, 154.f, 1); Line(C, 166.f, 0, 4); Low(C, 184.f); Two(C, 206.f, -1); Line(C, 210.f, 0, 4);
		}
		Put(C, Kind::Bolt, 232.f, 0.f, 3, 1.2f);
		for (int i = 0; i < 7; ++i) { const float At = 250.f + 11.f * static_cast<float>(i); if (i % 3 == 2) Low(C, At); else if (i % 3 == 0) Two(C, At, i % 2 ? 1 : 2); else High(C, At); Line(C, At + 3.f, (i % 3) - 1, 3); }
		Line(C, 352.f, -1, 4); Line(C, 352.f, 1, 4);

		// the sea road: gentle, full of embers
		for (int i = 0; i < 6; ++i) { const float A = 452.f + 54.f * static_cast<float>(i); const int L = (i * 2) % 3 - 1; Line(O, A - 8.f, L, 6); One(O, A + 14.f, L); Hop(O, A + 30.f, 0); Low(O, A + 30.f); if (i % 2) High(O, A + 44.f); }
		// the underworld: fewer embers, more in the way, and a relic that fills the flame
		for (int i = 0; i < 7; ++i) { const float A = 450.f + 46.f * static_cast<float>(i); const int F = (i * 2 + 1) % 3 - 1; Two(U, A, F); Line(U, A - 3.f, F, 3); if (i % 2) { High(U, A + 18.f); Two(U, A + 32.f, -F); } else { Low(U, A + 17.f); Hop(U, A + 17.f, F); High(U, A + 32.f); } }
		Put(U, Kind::Relic, 782.f, 0.f, 3, 1.2f);
		Line(W, 808.f, 0, 8); Line(W, 832.f, -1, 4); Line(W, 832.f, 1, 4);

		auto Lamps = [this](Road R, float A, float B, float Gap) { for (float At = A; At < B; At += Gap) for (int s = -1; s <= 1; s += 2) Braziers.push_back({ R, At, static_cast<float>(s) * 5.3f }); };
		Lamps(C, 20.f, 400.f, 42.f); Lamps(O, 452.f, 780.f, 42.f); Lamps(U, 452.f, 780.f, 34.f); Lamps(W, 820.f, Course::EndAt - 20.f, 48.f);
		std::stable_sort(Items.begin(), Items.end(), [](const Item& A, const Item& B) { return A.S < B.S; });
	}

	void Game::ToTitle() { Begin(0.f); Now = State::Title; Pace = 0.f; Doing = Move::Idle; Did = 0.f; Told = Notice(); bCamSet = false; Pose(0.016f, 0.f); TickGriffin(1.f); TickCamera(0.016f, 0.016f); }

	void Game::Begin(float FromS, bool bLearn)
	{
		const bool bTitle = Now == State::Title; const Road Keep = Branch;
		Now = State::Running; StateFor = 0.f; S = FromS; Checkpoint = FromS; Flame = .85f; Dash = DashLeft = Dawn = 0.f; X.Reset(0.f); Lane = 0; Y = 0.f; bChosen = FromS >= Course::ForkAt; Branch = bChosen ? Keep : Road::Ocean;
		Tally = Score(); Told = Notice(); Boss.Reset(); Doing = Move::Run; Did = 0.f; Takes = 1.f; Pace = 8.f; Slow = SlowTo = 1.f; SlowFor = Trauma = Safe = Staggered = 0.f; TorchUp = 1.f; bCarried = bDive = bArrived = bAblaze = false; Stand = 0.f; Queued = Swipe::None; Rng.Reset(3);
		bLearning = bLearn; Ready = 0.f; Asked = AskNone; AskedFor = 0.f; bPointAtFlame = false; Lesson = FromS > 0.f ? 99 : 0; Praised = 0; for (int& T : Taught) T = FromS > 0.f ? 2 : 0; bToldEmber = bToldFork = bToldRoad = false; Place(); for (Item& I : Items) if (I.S < S + 12.f) I.bGone = true; for (Brazier& B : Braziers) if (B.S < S) B.Lit = 1.f;
		PetV = {}; Pet.Pos = World(FromS <= 0.f ? 1.4f : -1.4f, 2.4f, S + 1.f); if (!bTitle) bCamSet = false;
		if (FromS <= 0.f) Tell("CARRY THE LAST FLAME HOME", bLearn ? "Nice and slow. I will show you every move." : "", bLearn ? 3.f : 2.4f, Swipe::None, 2); Say("start");
	}

	bool Game::IsShown(const Item& I) const
	{
		if (I.bGone || I.S < S - 14.f || I.S > S + 210.f) return false;
		return I.On == Road::Cliffs || I.On == Road::Causeway || !bChosen || I.On == Branch;
	}

	void Game::Tell(const char* Big, const char* Small, float Life, Swipe Show, int Tone) { Told.Big = Big; Told.Small = Small; Told.Life = Life; Told.Age = 0.f; Told.Show = Show; Told.Tone = Tone; }

	void Game::AskMove(const char* Big, const char* Small, int Moves) { if (Asked != AskNone) return; Asked = Moves; AskedFor = 0.f; AskBig = Big; AskSmall = Small; Told = Notice(); Say("fork", .6f); }

	void Game::Drop(Kind What, float Along, float Across, float High) { Item I; I.Id = NextId++; I.What = What; I.On = Here(); I.S = Along; I.X = Across; I.Y = High > 0.f ? High : 1.f; if (Boss.IsOn()) I.On = Road::Causeway; Items.push_back(I); }

	void Game::StartDash(float Seconds) { if (DashLeft <= 0.f) { Say("dash"); Kick(.35f); Burst("bolt", World(X.x, 1.f, S), 1.4f); } DashLeft = std::max(DashLeft, Seconds); }

	void Game::Hurt(float Cost, bool bGentle)
	{
		if (Safe > 0.f || IsDashing() || Boss.IsFinishing() || Now != State::Running) return;
		if (bEasy || bLearning) Cost *= .65f; if (bLearning && S < Course::ForkAt) Cost = 0.f;             // nothing can go wrong in the first lesson
		Flame = bGentle ? std::max(.10f, Flame - Cost) : Flame - Cost; ++Tally.Hits; Safe = 1.3f; Staggered = .75f; Pace *= .55f; Kick(.55f); Say("hurt"); Burst("hurt", World(X.x, 1.f, S));
		if (Flame <= 0.f) { Flame = 0.f; Now = State::Fallen; StateFor = 0.f; Doing = Move::Crash; Did = 0.f; bDive = false; Told = Notice(); Say("out"); return; }
		if (Doing == Move::Run || Doing == Move::Slide) { Act(Move::Stumble, .75f); }
	}

	void Game::Carry(Move M, float T, float Along, float Across, float Up_) { bCarried = true; Doing = M; Did = T; Takes = 1.f; S = Along; X.Reset(Across); Lane = 0; Y = Up_; }

	void Game::Act(Move M, float Seconds) { Doing = M; Did = 0.f; Takes = Seconds; bDive = false; }

	float Game::ForkShown() const { return bChosen || S < Course::ForkAt - 96.f ? 0.f : Smooth01((S - (Course::ForkAt - 96.f)) / 10.f); }

	void Game::OnSwipe(Swipe W)
	{
		if (Now != State::Running || W == Swipe::None || Ready > 0.f) return;
		if (Asked != AskNone)
		{	// time is standing still for a lesson: only the move it asks for sets it going again
			if (Answer()) return;
			if (!(Asked & AskFor(W))) { AskedFor = .25f; return; }
			Asked = AskNone; Slow = .35f; Say("light");
		}
		if (Boss.OnSwipe(*this, W)) return;
		if (W == Swipe::Left || W == Swipe::Right)
		{
			const int D = W == Swipe::Left ? -1 : 1; const bool bFork = !bChosen && S > Course::ForkAt - 70.f; const int To = bFork ? D : static_cast<int>(Clamp(static_cast<float>(Lane + D), -1.f, 1.f));
			if (To != Lane) { Lane = To; Say("swish", .7f); }
		}
		else if (W == Swipe::Up) { if (Doing == Move::Jump) { Queued = W; QueuedFor = .22f; } else { Act(Move::Jump, JumpTime); Say("jump"); } }
		else if (Doing == Move::Jump) bDive = true;
		else { Act(Move::Slide, SlideTime); Say("slide"); }
	}

	void Game::TickMoves(float Dt)
	{
		if (bCarried) { bCarried = false; if (!Boss.IsFinishing()) { Doing = Move::Run; Did = 0.f; Y = 0.f; } else return; }
		Did += Dt; QueuedFor = std::max(0.f, QueuedFor - Dt);
		if (Doing == Move::Jump)
		{
			const float K = Clamp01(Did / Takes);
			if (bDive) Y = std::max(0.f, Y - 17.f * Dt); else Y = 4.f * JumpHigh * K * (1.f - K);
			if (K >= 1.f || (bDive && Y <= 0.f)) { const bool bSlide = bDive; Y = 0.f; Say("land", .6f); Burst("land", World(X.x, .05f, S), .6f); if (bSlide) { Act(Move::Slide, SlideTime); Say("slide"); } else if (QueuedFor > 0.f) { Act(Move::Jump, JumpTime); Say("jump"); } else Act(Move::Run, 1.f); QueuedFor = 0.f; }
		}
		else if ((Doing == Move::Slide || Doing == Move::Stumble || Doing == Move::Crouch) && Did >= Takes) Act(Move::Run, 1.f);
	}

	void Game::TickRun(float Dt)
	{
		TickMoves(Dt); Safe = std::max(0.f, Safe - Dt); Staggered = std::max(0.f, Staggered - Dt); if (Boss.IsFinishing()) { DashLeft = 0.f; Dash = MoveTowards(Dash, 0.f, Dt * 1.5f); return; }
		DashLeft = std::max(0.f, DashLeft - Dt); Dash = MoveTowards(Dash, DashLeft > 0.f ? 1.f : 0.f, Dt * (DashLeft > 0.f ? 5.f : 1.8f));
		const bool bFight = Boss.Now == Hydra::Phase::Fight || Boss.Now == Hydra::Phase::Intro || Boss.Now == Hydra::Phase::Breather; const float Easy = bLearning ? .84f : bEasy ? .88f : 1.f, Base = bFight ? 13.5f * Easy : bLearning && S < Course::ForkAt ? 8.5f + 1.8f * Clamp01(S / 380.f) : Easy * (11.f + 5.f * Clamp01(S / 420.f)), Top = Base * (1.f + .78f * Dash) * (Staggered > 0.f ? .72f : 1.f);
		Pace += (Top - Pace) * (1.f - std::exp(-(Dash > 0.f ? 6.f : 3.2f) * Dt)); S += Pace * Dt; X.To(static_cast<float>(Lane) * Lane_, 10.5f, Dt); Tally.Seconds += Dt;
		if (!IsDashing() && Boss.Now == Hydra::Phase::Away) { Flame -= .020f * Dt; if (Flame <= .02f) Flame = .02f; }

		if (!bChosen)
		{
			if (S > Course::ForkAt - 96.f && !bToldFork) { bToldFork = true; Tell("CHOOSE YOUR ROAD", "", 3.f, Swipe::None, 2); Say("fork"); }
			if (bLearning && Lesson < 50 && S > Course::ForkAt - 52.f) { Lesson = 50; AskMove("CHOOSE YOUR ROAD", "Each road is a different run", AskLeft | AskRight); }
			if (S > Course::ForkAt - 26.f && Lane == 0) { Lane = X.x > 0.2f ? 1 : -1; Say("swish", .7f); }
			if (S >= Course::ForkAt) { bChosen = true; Branch = Lane > 0 ? Road::Underworld : Road::Ocean; Checkpoint = Course::ForkAt; Say("chosen"); if (Branch == Road::Ocean) Tell("THE OCEAN ROAD", "Poseidon lights the way. Plenty of embers.", 2.6f, Swipe::None, 2); else Tell("THE UNDERWORLD", "Dark and dangerous. A relic waits below.", 2.6f, Swipe::None, 1); }
		}
		if (S > Course::MergeAt && Checkpoint < Course::MergeAt) { Checkpoint = Course::MergeAt; Flame = std::max(Flame, .6f); Events.push_back({ EventType::Save, "checkpoint", {}, 1.f }); }
		if (S > BossAt && Boss.Now == Hydra::Phase::Away) Boss.Start(*this);
	}

	void Game::TickItems(float Dt)
	{
		const float R = Course::HalfRoad; (void)R;
		for (Item& I : Items)
		{
			I.Spin += Dt; if (I.bBroken) { I.Broken += Dt; if (I.Broken > 1.4f) I.bGone = true; continue; }
			if (I.bGone || !IsShown(I) || Here() != I.On) continue;
			const float Ahead = I.S - S, Off = X.x - I.X;
			if (IsObstacle(I.What))
			{
				if (I.bPassed || Ahead > .45f) continue; I.bPassed = true; if (Ahead < -4.f) continue;
				if (std::fabs(Off) > 1.02f * static_cast<float>(I.Lanes) + .12f) continue;
				const bool bClear = I.What == Kind::Low ? Y > .62f : I.What == Kind::High && (IsSliding() || Boss.IsFinishing());
				if (bClear && !IsDashing()) { ++Tally.Dodged; Say("whoosh", .7f); if (I.What != Kind::Block && Taught[static_cast<int>(I.What)] < 9) ++Taught[static_cast<int>(I.What)]; if (bLearning && Praised < 6) { static const char* const Words[3] = { "NICE!", "GREAT!", "PERFECT!" }; Tell(Words[Praised++ % 3], "", .8f, Swipe::None, 2); } continue; }
				if (bClear && IsDashing() && I.What == Kind::Low && Y > 1.f) continue;
				const Vec3 At = World(I.X + (I.Lanes > 1 ? Off : 0.f), I.What == Kind::High ? 1.9f : .7f, I.S); const Spot F = Under();
				I.bBroken = true; I.Fly = F.Ahead * (Pace * .75f) + F.Right * (Off < 0.f ? 3.f : -3.f) + Up * 5.f; Burst("break", At, IsDashing() ? 1.5f : 1.f); Say("smash", .9f);
				if (IsDashing()) { ++Tally.Smashed; Kick(.3f); } else { Hurt(.28f, false); if (bLearning && Now == State::Running) { Tell("NEARLY!", I.What == Kind::Low ? "Jump a little sooner" : I.What == Kind::High ? "Slide a little sooner" : "Move to a clear lane", 1.6f, Swipe::None, 1); int& T = Taught[static_cast<int>(I.What)]; T = std::min(T, 1); } }
				continue;
			}
			const float Reach = IsDashing() ? 2.9f : 1.25f;
			if (I.What == Kind::Ember && IsDashing() && Ahead < 9.f && Ahead > -2.f) { I.X += (X.x - I.X) * (1.f - std::exp(-9.f * Dt)); I.Y += (Y + 1.f - I.Y) * (1.f - std::exp(-9.f * Dt)); }
			if (I.What == Kind::Bolt && Boss.IsOn()) I.X += (X.x - I.X) * (1.f - std::exp(-6.f * Dt));
			if (Ahead < .9f && Ahead > -2.2f && std::fabs(Off) < Reach + (I.Lanes > 1 ? 2.4f : 0.f) && (I.Lanes > 1 || Boss.IsOn() || std::fabs(Y + 1.f - I.Y) < 1.35f))
			{
				I.bGone = true; const Vec3 At = World(I.X, I.Y, I.S);
				if (I.What == Kind::Ember) { ++Tally.Embers; Feed(.013f); Say("ember", .55f); Burst("ember", At); if (!bToldEmber && !bLearning) { bToldEmber = true; Tell("EMBERS FEED YOUR FLAME", "", 2.f, Swipe::None, 2); } }
				else if (I.What == Kind::Bolt) { const bool bFight = Boss.IsOn(); StartDash(bFight ? 6.f : bLearning ? 5.4f : 4.6f); Tell(bFight ? "LIGHTNING DASH!" : "ZEUS'S LIGHTNING!", bFight ? "Get to the head" : "Smash straight through everything", 1.7f, Swipe::None, 2); }
				else { Feed(1.f); Tell("RELIC OF THE DEEP", "Your flame is full", 2.2f, Swipe::None, 2); Say("relic"); Burst("relic", At, 1.6f); }
			}
		}
		if (Items.size() > 400) Items.erase(std::remove_if(Items.begin(), Items.end(), [this](const Item& I) { return I.bGone && I.S < S - 30.f; }), Items.end());
		for (Brazier& B : Braziers) if (B.On == Here() || B.On == Course::At(S + 10.f, Branch)) { const bool bWas = B.Lit > 0.f; if (S > B.S - 9.f || Dawn > 0.f) B.Lit = Clamp01(B.Lit + Dt * 3.f); if (!bWas && B.Lit > 0.f && Now == State::Running) Say("light", .35f); }
	}

	/// The first run explains itself: each new thing is met once, slowly, and time waits for the right move.
	void Game::Teach()
	{
		if (Asked != AskNone || S >= Course::ForkAt) return;
		auto Next = [this](int N, float At) { if (Lesson != N || S < At) return false; ++Lesson; return true; };
		if (Next(0, 29.f)) { if (Lane >= 0) AskMove("MOVE LEFT", "Follow the glowing embers", AskLeft); }
		else if (Next(1, 45.f)) { bPointAtFlame = true; AskMove("YOUR TORCH IS YOUR LIFE", "Embers feed it. Getting hit dims it.", AskAny); }
		else if (Next(2, 54.f)) { if (Lane < 0) AskMove("MOVE RIGHT", "Back to the middle", AskRight); }
		else if (Next(3, 78.f)) { if (Lane < 1) Tell("ONE MORE TO THE RIGHT", "", 1.8f, Swipe::Right); }
		else if (Next(4, 224.f)) Tell("GRAB THE LIGHTNING", "It makes you unstoppable", 1.8f, Swipe::None, 2);
		else if (Lesson == 5 && S > 300.f && !IsDashing()) { Lesson = 6; Tell("YOU ARE READY!", "Now the real journey begins", 2.4f, Swipe::None, 2); Say("clear"); Events.push_back({ EventType::Save, "learned", {}, 1.f }); }
	}

	void Game::Coach()
	{
		if (Boss.IsOn() || IsDashing() || Asked != AskNone) return;
		if (Flame < .3f && !(Told.IsOn()) && static_cast<int>(Clock * .2f) % 2 == 0) Tell("YOUR FLAME IS LOW", "Run through the glowing embers", 1.8f, Swipe::None, 1);
		for (const Item& I : Items)
		{
			if (I.On != Here() || I.bPassed || I.bGone || !IsObstacle(I.What) || I.S < S) continue;
			const float In = (I.S - S) / std::max(6.f, Pace); if (In > 1.15f) break; if (std::fabs(X.x - I.X) > 1.1f * static_cast<float>(I.Lanes)) continue;
			int& T = Taught[static_cast<int>(I.What)]; const bool bBusy = (I.What == Kind::Low && Doing == Move::Jump) || (I.What == Kind::High && Doing == Move::Slide); if (bBusy || T >= (bLearning ? 4 : 2)) break;
			// the nearest lane with nothing in it
			int Way = 0; if (I.What == Kind::Block) { bool bFree[3] = { true, true, true }; for (const Item& J : Items) if (J.What == Kind::Block && !J.bGone && J.On == I.On && std::fabs(J.S - I.S) < 2.f) bFree[static_cast<int>(std::round(J.X / Lane_)) + 1] = false; if (bFree[Lane + 1]) continue; for (int d = 1; d <= 2 && !Way; ++d) for (int s = -1; s <= 1; s += 2) if (Lane + s * d >= -1 && Lane + s * d <= 1 && bFree[Lane + s * d + 1]) { Way = s; break; } if (!Way) break; }
			if (bLearning && T < 2)
			{
				if (In > (I.What == Kind::Block ? .74f : .54f)) break;
				if (I.What == Kind::Low) AskMove("JUMP!", "Over the fallen column", AskUp); else if (I.What == Kind::High) AskMove("SLIDE!", "Under the beam", AskDown); else { AskMove(Way < 0 ? "GO LEFT!" : "GO RIGHT!", "Get to the clear lane", Way < 0 ? AskLeft : AskRight); ++T; }
				break;
			}
			if (Told.IsOn() && Told.Show != Swipe::None) break;
			if (I.What == Kind::Low) Tell("JUMP!", "", 1.1f, Swipe::Up); else if (I.What == Kind::High) Tell("SLIDE!", "", 1.1f, Swipe::Down); else { Tell(Way < 0 ? "GO LEFT!" : "GO RIGHT!", "", 1.1f, Way < 0 ? Swipe::Left : Swipe::Right); ++T; }
			break;
		}
	}

	void Game::Tick(float Real)
	{
		Real = Clamp(Real, 0.f, .1f); if (Now == State::Paused) return;
		if (Ready > 0.f && Now == State::Running)
		{	// three, two, one
			const int Was = static_cast<int>(std::ceil(Ready / (ReadyFor / 3.f))); Ready = std::max(0.f, Ready - Real); const int Is = static_cast<int>(std::ceil(Ready / (ReadyFor / 3.f))); if (Is != Was || Ready + Real >= ReadyFor) Say(Is ? "light" : "start"); Clock += Real; Pose(0.f, Real); TickGriffin(Real, 0.f); TickCamera(bCamSet ? 0.f : Real, Real); return;
		}
		Clock += Real; StateFor += Real; Told.Age += Real; AskedFor += Real; Trauma = std::max(0.f, Trauma - Real * 1.5f);
		if (Asked != AskNone) { Slow = MoveTowards(Slow, 0.f, Real * 3.2f); SlowFor = 0.f; } else if (SlowFor > 0.f) { SlowFor -= Real; Slow = SlowTo; } else Slow = MoveTowards(Slow, 1.f, Real * 6.f);
		const float Dt = Real * Slow;
		switch (Now)
		{
		case State::Running:
			TickRun(Dt); Boss.Tick(*this, Dt); TickItems(Dt); if (bLearning) Teach(); if (Now == State::Running) Coach();
			if (Now == State::Running && Boss.Now == Hydra::Phase::Over && S > StopAt - 24.f) { Now = State::Won; StateFor = 0.f; DashLeft = 0.f; Lane = 0; Told = Notice(); }
			break;
		case State::Won:
		{
			const float Left = std::max(0.f, StopAt - S); Pace = std::min(Pace, Left * 2.2f + .4f); S += std::min(Left, Pace * Dt); X.To(0.f, 8.f, Dt); Dash = MoveTowards(Dash, 0.f, Dt * 1.5f); if (Doing != Move::Cheer) TickMoves(Dt); else Did += Dt;
			Stand = 1.8f * Clamp01((10.5f - (Course::BeaconAt - S)) / 4.5f);                            // up the beacon's steps
			if (Left < .25f && !bArrived) { bArrived = true; StateFor = 0.f; Act(Move::Cheer, 99.f); Y = 0.f; Say("whoosh"); }
			if (bArrived && !bAblaze && StateFor > .6f)
			{	// the flame has leapt from her torch into the bowl
				bAblaze = true; Say("clear"); Say("fire"); Burst("beacon", World(0.f, 7.8f, Course::BeaconAt), 3.f); Tell("THE LIGHT COMES HOME", "", 3.2f, Swipe::None, 2); Kick(.5f); Events.push_back({ EventType::Save, "won", {}, 1.f });
			}
			if (bAblaze) Dawn = Clamp01(Dawn + Dt / 3.2f); TickItems(Dt); break;
		}
		case State::Fallen: Pace = MoveTowards(Pace, 0.f, 22.f * Dt); S += Pace * Dt; Y = std::max(0.f, Y - 9.f * Dt); Did += Dt; break;
		default: Did += Dt; break;
		}
		Pose(Dt, Real); if (Asked != AskNone) TickGriffin(Real, Slow); else TickGriffin(Dt); TickCamera(Dt, Real);
	}

	void Game::Pose(float Dt, float)
	{
		AnimInput In; In.Now = Doing; In.T = Doing == Move::Crash || Doing == Move::Idle || Doing == Move::Cheer ? Did : Clamp01(Did / Takes); In.Speed = Boss.IsFinishing() ? 11.f : Pace; In.Dash = Dash; In.LaneX = X.x; In.LaneV = X.v; In.LaneTo = static_cast<float>(Lane) * Lane_; In.Height = Y;
		if (Now == State::Won && Doing == Move::Run && Pace < 1.2f) In.Now = Move::Idle;
		const bool bHands = Doing == Move::SpinKick || Doing == Move::Smash || Doing == Move::Uppercut || Doing == Move::Flip || Doing == Move::Crash; TorchUp = MoveTowards(TorchUp, bHands ? 0.f : 1.f, Dt * 7.f); In.Torch = TorchUp;
		Body.Tick(In, Dt); Shown.Body = Body.Pose(); Shown.Hold = Body.Hold(); Shown.Frame = Under();
		if (Now == State::Running && Doing == Move::Run && !bCarried) for (int s = 0; s < 2; ++s) if (Body.FootLanded(s)) { Say("step", .28f); Burst("step", World(X.x + (s ? .1f : -.1f), .03f, S), Dash > .3f ? 1.f : .5f); }
	}

	/// The baby griffin flies just off her shoulder, where he never hides the road, and is always a little late, which is what makes him feel alive.
	void Game::TickGriffin(float Dt, float Going)
	{
		const Spot F = Under(); const float Side = (S < 20.f || X.x < -1.f || (!bChosen && Lane < 0)) ? 1.f : -1.f;      // at the start the camera swings round her left
		Vec3 To = F.Local(X.x + Side * 1.35f + .18f * std::sin(Clock * 1.7f), Y * .8f + 1.30f + .16f * std::sin(Clock * 2.3f), .1f + .8f * Dash);
		if (Now == State::Title) To = F.Local(-.12f, 1.80f + .10f * std::sin(Clock * 2.3f), -.93f); if (Now == State::Won) To = F.Local(-1.5f, 1.7f + .12f * std::sin(Clock * 2.3f), .2f);
		if (Boss.IsOn()) { To = F.Local(X.x - 1.9f, Y + 2.5f, .8f); for (const Item& I : Items) if (I.What == Kind::Bolt && !I.bGone && I.S > S) To = World(I.X, I.Y + 1.1f, I.S); }
		const Vec3 Ride = F.Ahead * (Pace * Going); const float K = 34.f, D = 9.5f; PetV = PetV + ((To - Pet.Pos) * K - (PetV - Ride) * D) * Dt; if (Dt > .5f) { Pet.Pos = To; PetV = Ride; } else Pet.Pos = Pet.Pos + PetV * Dt;
		if ((Pet.Pos - To).Length() > 30.f) { Pet.Pos = To; PetV = Ride; }
		const Vec3 V = PetV - Ride; const float Bank = Clamp(-Dot(V, F.Right) * .16f, -.7f, .7f), Nose = Clamp(-PetV.y * .05f - .08f - .25f * Dash, -.6f, .6f), Turned = F.Heading + Clamp(Dot(V, F.Right) * .06f, -.5f, .5f) + (Now == State::Title ? -.45f : 0.f);
		Pet.Turn = Quat::Axis(Up, Turned) * Quat::Axis(Vec3(1.f, 0.f, 0.f), Nose) * Quat::Axis(Vec3(0.f, 0.f, 1.f), Bank);
		Pet.Flap += Dt * (Now == State::Title ? 8.f : 11.f + 5.f * Dash + Clamp(PetV.y, 0.f, 4.f)); const float A = .62f * std::sin(Pet.Flap) + .12f, B = .55f * std::sin(Pet.Flap - .9f) - .1f;
		const std::array<Vec3, GriffinJoints>& R = GriffinBind(); const Vec3 Z(0.f, 0.f, 1.f); Pet.Bone[0] = Pet.Turn; Pet.At[0] = Pet.Pos;
		for (size_t s = 0; s < 2; ++s) { const float Sg = s ? 1.f : -1.f; const size_t w = 1 + 2 * s; Pet.Bone[w] = Pet.Turn * Quat::Axis(Z, Sg * A); Pet.At[w] = Pet.Pos + Pet.Turn.Rotate(R[w] - R[0]); Pet.Bone[w + 1] = Pet.Bone[w] * Quat::Axis(Z, Sg * B); Pet.At[w + 1] = Pet.At[w] + Pet.Bone[w].Rotate(R[w + 1] - R[w]); }
	}

	void Game::TickCamera(float Dt, float Real)
	{
		float Back = 6.4f + .9f * Dash, High = 3.5f - .5f * Dash, Fov = 62.f + 11.f * Dash, Look = 10.f, LookHigh = 1.55f, Across = X.x * .72f, Rise = Y * .35f, Turned = 0.f, Q = 5.f; const Hydra::Phase P = Boss.Now;
		if (!bChosen && S > Course::ForkAt - 96.f) { const float K = Smooth01((S - (Course::ForkAt - 96.f)) / 34.f); High += 2.6f * K; Back += 1.8f * K; Look += 12.f * K; Fov += 5.f * K; }
		if (Boss.IsOn())
		{
			Back = 8.2f; High = 4.4f; Fov = 70.f; Look = 19.f; LookHigh = 4.3f; Across = X.x * .6f; Rise = Y * .3f;
			if (P == Hydra::Phase::Stuck || P == Hydra::Phase::Prompt) { Back = 7.4f; High = 3.3f; LookHigh = 2.8f; Look = 15.f; Fov = 74.f; }
			if (Boss.IsFinishing()) { Q = 8.f; Rise = Y * .88f; Look = 7.f; LookHigh = Y * .9f + 1.4f; Back = 7.8f; High = 2.5f; Across = X.x; Fov = 66.f; Turned = P == Hydra::Phase::Leap ? .25f : P == Hydra::Phase::Climb ? .55f : P == Hydra::Phase::Land ? .15f : .78f; }
		}
		if (Now == State::Title) { Turned = -2.55f + .10f * std::sin(Clock * .35f); Back = 4.3f; High = 1.25f; LookHigh = 1.28f; Fov = 50.f; Across = 0.f; Q = 3.f; }
		if (Now == State::Running && StateFor < 1.6f && S < 60.f) Q = 3.2f;
		if (Now == State::Won)
		{	// low behind her so that the bowl towers over both, then up and back while the colour floods out, then down to her for the results
			const float K = bArrived ? Smooth01((StateFor - .8f) / 3.f) : 0.f, Page = bArrived ? Smooth01((StateFor - 3.9f) / 1.2f) : 0.f; Rise = 0.f; Across = 0.f; Q = bArrived ? 2.6f : 2.2f;
			Back = 11.5f + 3.f * K; High = 2.3f + 1.6f * K + 2.4f * Page; Look = Course::BeaconAt - StopAt; LookHigh = 5.8f - 4.4f * Page; Fov = 64.f;
		}
		if (Now == State::Fallen) { Turned = .5f; Back = 4.6f; High = 2.2f; LookHigh = .5f; Look = 1.f; Fov = 54.f; Q = 2.5f; }
		Glide* G[8] = { &CamX, &CamY, &CamBack, &CamUp, &CamFov, &CamTurn, &LookY, &LookAhead }; const float V[8] = { Across, Rise, Back, High, Fov, Turned, LookHigh, Look };
		for (int i = 0; i < 8; ++i) { if (!bCamSet) G[i]->Reset(V[i]); else G[i]->To(V[i], i == 0 ? std::max(Q, Boss.IsFinishing() ? 15.f : 7.5f) : Q, Dt + (Real - Dt) * .5f); } bCamSet = true;
		// Behind her on the road when running; swung round her when a page or a finishing move asks for it.
		const Spot H = Under(); const float A = CamTurn.x, W = Smooth01(std::fabs(A) / .6f); const Vec3 Run = Course::Where(S - CamBack.x, Branch).Local(CamX.x, CamUp.x + CamY.x), Dir = (H.Ahead * -std::cos(A) + H.Right * std::sin(A)) * CamBack.x, Orbit = H.Local(CamX.x, CamUp.x + CamY.x) + Dir;
		const Vec3 LookRun = Course::Where(S + LookAhead.x, Branch).Local(CamX.x * .55f, LookY.x), LookOrbit = H.Local(CamX.x, LookY.x) + H.Ahead * (Boss.IsFinishing() ? 2.2f : 0.f);
		View.Pos = Lerp(Run, Orbit, W); View.LookAt = Lerp(LookRun, LookOrbit, W); View.FovY = CamFov.x;
		const float K = Trauma * Trauma, N = Clock * 31.f; View.Pos = View.Pos + H.Right * (.22f * K * std::sin(N)) + Up * (.18f * K * std::sin(N * 1.31f + 1.f)); View.Roll = .035f * K * std::sin(N * .87f) - Clamp(X.v * .0032f, -.035f, .035f);
	}

	Mood Game::Light() const
	{
		struct Look { Vec3 Sun; Colour SunC, Amb, Haze, Sky, Sea, Shallow; float P, A, H, Storm; };
		static const Look Gold = { { -.66f, .42f, .62f }, { 1.f, .83f, .62f }, { .68f, .72f, .90f }, { .97f, .77f, .64f }, { 1.f, 1.f, 1.f }, { .01f, .26f, .44f }, { .08f, .70f, .72f }, 1.30f, .84f, .62f, 0.f };
		static const Look Sea = { { -.62f, .52f, .58f }, { 1.f, .87f, .68f }, { .60f, .78f, .96f }, { .78f, .85f, .90f }, { .97f, 1.f, 1.04f }, { .00f, .28f, .47f }, { .07f, .80f, .78f }, 1.34f, .90f, .36f, .0f };
		static const Look Deep = { { -.42f, .80f, .43f }, { .70f, .76f, 1.f }, { .50f, .64f, .92f }, { .20f, .27f, .46f }, { .62f, .56f, .86f }, { .06f, .18f, .32f }, { .20f, .56f, .70f }, .80f, .80f, 1.9f, .7f };
		static const Look Night = { { .58f, .50f, .64f }, { .68f, .84f, 1.f }, { .40f, .56f, .88f }, { .24f, .36f, .50f }, { .84f, .92f, 1.f }, { .02f, .20f, .31f }, { .10f, .56f, .62f }, .86f, .86f, 1.05f, 1.f };
		static const Look Morning = { { -.20f, .30f, -.93f }, { 1.f, .84f, .58f }, { .80f, .84f, 1.f }, { 1.f, .80f, .64f }, { 1.05f, 1.02f, 1.f }, { .05f, .40f, .52f }, { .30f, .90f, .84f }, .82f, 1.0f, .7f, 0.f };
		auto Mix = [](const Look& A, const Look& B, float K) { Look M; M.Sun = Lerp(A.Sun, B.Sun, K); M.SunC = Lerp(A.SunC, B.SunC, K); M.Amb = Lerp(A.Amb, B.Amb, K); M.Haze = Lerp(A.Haze, B.Haze, K); M.Sky = Lerp(A.Sky, B.Sky, K); M.Sea = Lerp(A.Sea, B.Sea, K); M.Shallow = Lerp(A.Shallow, B.Shallow, K); M.P = Lerp(A.P, B.P, K); M.A = Lerp(A.A, B.A, K); M.H = Lerp(A.H, B.H, K); M.Storm = Lerp(A.Storm, B.Storm, K); return M; };
		Look L = Mix(Gold, bChosen && Branch == Road::Underworld ? Deep : Sea, Smooth01((S - Course::ForkAt - 6.f) / 90.f)); L = Mix(L, Night, Smooth01((S - Course::MergeAt + 50.f) / 90.f)); L = Mix(L, Morning, Smooth01(Dawn)); if (Now == State::Title) L.SunC = { 1.f, .95f, .88f };
		Mood M; M.SunTo = Unit(L.Sun); M.Sun = L.SunC; M.Ambient = L.Amb; M.Haze = L.Haze; M.SkyTint = L.Sky; M.Sea = L.Sea; M.SeaShallow = L.Shallow; M.SunPower = L.P; M.AmbientPower = L.A; M.HazeThick = L.H; M.Storm = L.Storm;
		M.Wake = (44.f + 44.f * Flame + 30.f * Dash) * (Now == State::Fallen ? std::max(.15f, 1.f - StateFor) : 1.f) + 1600.f * Dawn * Dawn; return M;
	}
}
