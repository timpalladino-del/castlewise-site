// The Last Torch: the rules of one run. Knows nothing about Unreal. Everything is placed along the road (X to the side, Y up,
// S ahead) and turned into world metres through Course.
#pragma once
#include "TorchCourse.h"
#include "TorchHydra.h"

namespace Torch
{
	enum class State : uint8_t { Title, Running, Fallen, Won, Paused };
	enum class Kind : uint8_t { Low, High, Block, Ember, Bolt, Relic };     // jump it, slide under it, go round it; feeds the flame, gives the dash, fills the flame
	inline bool IsObstacle(Kind K) { return K <= Kind::Block; }

	struct Item
	{
		uint32_t Id = 0; Kind What = Kind::Ember; Road On = Road::Cliffs; float S = 0.f, X = 0.f, Y = 0.f; int Lanes = 1;    // Lanes: how many it covers, centred on X
		bool bGone = false, bBroken = false, bPassed = false; float Broken = 0.f, Spin = 0.f; Vec3 Fly;                      // knocked over: seconds since, and where it goes
	};

	struct Brazier { Road On; float S, X; float Lit = 0.f; };

	/// Something to tell the player: one big line, one small line and perhaps a swipe to show.
	struct Notice { std::string Big, Small; Swipe Show = Swipe::None; float Age = 0.f, Life = 0.f; int Tone = 0; bool IsOn() const { return Age < Life; } };

	/// Moves the game can wait for, as bits: a lesson holds time still until one of them is made.
	enum Ask : int { AskNone = 0, AskLeft = 1, AskRight = 2, AskUp = 4, AskDown = 8, AskAny = 16 };
	inline int AskFor(Swipe W) { return W == Swipe::Left ? AskLeft : W == Swipe::Right ? AskRight : W == Swipe::Up ? AskUp : W == Swipe::Down ? AskDown : AskNone; }

	enum class EventType : uint8_t { Sound, Burst, Save };
	struct Event { EventType Type; std::string Text; Vec3 Pos; float Value = 1.f; };

	struct CameraView
	{
		Vec3 Pos, LookAt; float FovY = 60.f, Roll = 0.f;
		void Axes(Vec3& Right, Vec3& Up, Vec3& Ahead) const;
		float HalfWidthTan(float Aspect) const;                            // portrait keeps the height, a wide window keeps the picture from going narrow
	};

	struct Mood { Vec3 SunTo; Colour Sun, Ambient, Haze, SkyTint, Sea, SeaShallow; float SunPower = 1.f, AmbientPower = 1.f, HazeThick = 1.f, Storm = 0.f, Wake = 40.f; };

	struct Figure { BodyPose Body; Spot Frame; TorchHold Hold; };          // Body is relative to the frame
	struct GriffinPose { Vec3 Pos; Quat Turn; float Flap = 0.f; std::array<Quat, GriffinJoints> Bone; std::array<Vec3, GriffinJoints> At; };

	struct Score { int Embers = 0, Smashed = 0, Dodged = 0, Perfect = 0, Hits = 0; float Seconds = 0.f; };

	class Game
	{
	public:
		Game();
		void Begin(float FromS = 0.f, bool bLearn = false);                // starts a run, or carries on from a checkpoint. bLearn: the first run, which teaches as it goes
		void ToTitle();
		void OnSwipe(Swipe W);
		void Pause() { if (Now == State::Running) { Now = State::Paused; } }
		void Resume() { if (Now == State::Paused) { Now = State::Running; if (Asked == AskNone) Ready = ReadyFor; } }
		void Retry() { const Score Keep = Tally; Begin(Checkpoint, bLearning); Tally = Keep; Ready = ReadyFor; }
		void Tick(float RealSeconds);
		std::vector<Event> TakeEvents() { std::vector<Event> E; E.swap(Events); return E; }

		State Now = State::Title; float StateFor = 0.f;
		float S = 0.f, Flame = .85f, Clock = 0.f, Dash = 0.f, DashLeft = 0.f, Dawn = 0.f;
		Glide X; int Lane = 0; float Y = 0.f; Road Branch = Road::Ocean; bool bChosen = false;
		Score Tally; Notice Told; float Checkpoint = 0.f; std::vector<Item> Items; std::vector<Brazier> Braziers; Hydra Boss;

		// settings and lessons
		bool bEasy = false, bLearning = false;
		static constexpr float ReadyFor = 2.4f; float Ready = 0.f;         // counting 3, 2, 1 before the run goes on
		int Asked = AskNone; float AskedFor = 0.f; std::string AskBig, AskSmall; bool bPointAtFlame = false;
		bool IsAsking() const { return Asked != AskNone; }
		/// Time slows to a stop until the player makes one of these moves.
		void AskMove(const char* Big, const char* Small, int Moves);
		/// Enter, Space or a tap: enough for a page that only has to be read.
		bool Answer() { if (!(Asked & AskAny)) return false; Asked = AskNone; bPointAtFlame = false; Slow = .35f; Say("light"); return true; }
		float Gentle() const { return bEasy || bLearning ? 1.35f : 1.f; }    // how much more warning the Hydra gives

		float Speed() const { return Pace; }
		float TimeScale() const { return Slow; }
		bool IsSliding() const { return Doing == Move::Slide; }
		bool IsDashing() const { return DashLeft > 0.f; }
		bool IsSafe() const { return Safe > 0.f; }
		float ForkShown() const;                                           // 0..1 while the two roads are on offer
		int ForkLean() const { return X.x < -.8f ? -1 : X.x > .8f ? 1 : 0; }
		Road Here() const { return Course::At(S, Branch); }
		Spot Under() const { Spot P = Course::Where(S, Branch); P.Pos.y += Stand; return P; }
		bool IsHome() const { return bArrived; }                            // she has reached the beacon
		Vec3 World(float Across, float Up, float Along) const { return Course::Where(Along, Branch).Local(Across, Up); }
		Spot SpotOf(const Item& I) const { return Course::On(I.On, I.S - Course::StartOf(I.On)); }
		bool IsShown(const Item& I) const;
		const Figure& Hero() const { return Shown; }
		const BodyAnimator& Motion() const { return Body; }
		const GriffinPose& Griffin() const { return Pet; }
		const CameraView& Camera() const { return View; }
		Mood Light() const;
		float Shake() const { return Trauma; }

		// used by the battle
		void Tell(const char* Big, const char* Small, float Life, Swipe Show = Swipe::None, int Tone = 0);
		void Say(const char* Sound, float Volume = 1.f) { Events.push_back({ EventType::Sound, Sound, {}, Volume }); }
		void Burst(const char* What, const Vec3& At, float Size = 1.f) { Events.push_back({ EventType::Burst, What, At, Size }); }
		void Kick(float Amount) { Trauma = Clamp01(Trauma + Amount); }
		void Hurt(float Cost, bool bGentle);
		void Feed(float Amount) { Flame = std::min(1.f, Flame + Amount); }
		void Drop(Kind What, float Along, float Across, float Up = 0.f);
		void Hold(float Scale, float Real) { SlowTo = Scale; SlowFor = Real; }
		/// The battle moves her itself during a finishing attack.
		void Carry(Move M, float T, float Along, float Across, float Up);
		void StartDash(float Seconds);
		Random Rng{ 3 };

	private:
		void Place();
		void TickRun(float Dt);
		void TickItems(float Dt);
		void TickMoves(float Dt);
		void Coach();
		void Teach();
		void Pose(float Dt, float Real);
		void TickGriffin(float Dt, float Going = 1.f);
		void TickCamera(float Dt, float Real);
		void Act(Move M, float Seconds);

		BodyAnimator Body{ Heroine() }; Figure Shown; GriffinPose Pet; CameraView View; std::vector<Event> Events;
		Move Doing = Move::Run; float Did = 0.f, Takes = 1.f, Pace = 0.f, Slow = 1.f, SlowTo = 1.f, SlowFor = 0.f, Trauma = 0.f, Safe = 0.f, Staggered = 0.f, TorchUp = 1.f; bool bCarried = false; Swipe Queued = Swipe::None; float QueuedFor = 0.f;
		int Taught[3] = { 0, 0, 0 }, Lesson = 0, Praised = 0; bool bToldEmber = false, bToldFork = false, bToldRoad = false, bArrived = false, bAblaze = false; float Stand = 0.f; uint32_t NextId = 1;
		Vec3 PetV; Glide CamX, CamY, CamBack, CamUp, CamFov, CamTurn, LookY, LookAhead; bool bCamSet = false, bDive = false;
	};
}
