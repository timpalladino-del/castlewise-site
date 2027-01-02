// Ember Thief: the rules of one run. Knows nothing about Unreal. Everything is placed along the road (X to the side, Y up,
// S ahead) and turned into world metres through Course.
#pragma once
#include "TorchCourse.h"
#include "TorchHydra.h"
#include "TorchTalos.h"

namespace Torch
{
	enum class State : uint8_t { Title, Running, Fallen, Won, Paused };
	enum class Kind : uint8_t { Low, High, Block, Ember, Bolt, Relic, Sandals, Trident, Shield };     // jump it, slide under it, go round it; feeds the flame, the dash, fills the flame; then the three other gifts: fly, ride a wave, turn what hits her to stone
	inline bool IsObstacle(Kind K) { return K <= Kind::Block; }

	enum class Magic : uint8_t { None, Zeus, Poseidon, Hades };            // lightning on a lane, a wave across the road, shades at head height

	/// The levels, in the order of the story. The crossroads at the end of the first decides which road is the second.
	enum LevelId : int { LevelTheft, LevelSea, LevelDead, LevelHydra, LevelNight, LevelCount };
	struct LevelInfo { const char *Number, *Name, *Tale, *Goal; float From, To; Road On; const char* Voice; int Target; };       // Target: the score that earns the third flame
	const LevelInfo& Level(int Id);

	/// The stretches a level is made of. At the start of each (but the first) a shrine keeps what she has done: after a fall she begins there.
	struct StageInfo { int Level; float At; const char *Name, *Small; };
	const std::vector<StageInfo>& Stages();
	int StagesIn(int Level);

	/// Everything anyone says: what it reads as on the screen, and how long it takes.
	struct VoiceLine { const char *Id, *Who, *Text; float Seconds; };
	const std::vector<VoiceLine>& Voices();
	const VoiceLine* FindVoice(const std::string& Id);

	struct Item
	{
		uint32_t Id = 0; Kind What = Kind::Ember; Road On = Road::Cliffs; float S = 0.f, X = 0.f, Y = 0.f; int Lanes = 1;    // Lanes: how many it covers, centred on X
		Magic By = Magic::None; float Heat = 0.f; bool bStruck = false;                                                    // sent by a god: marked on the road first, then it falls
		bool bGone = false, bBroken = false, bPassed = false; float Broken = 0.f, Spin = 0.f; Vec3 Fly; float Roll = 0.f, Rolled = 0.f;      // Roll: a stone that comes down the road, metres a second; Rolled: how far it has come. Broken, Fly: knocked over: seconds since, and where it goes
	};

	struct Brazier { Road On; float S, X; float Lit = 0.f, Flare = 0.f; };      // Flare: 1 the moment the light runs past, then fading
	/// A temple on the hills: dark until she comes by with the flame.
	struct Temple { Vec3 P; float Yaw, Size; float Lit = 0.f, Flare = 0.f; Vec3 Local(float Rx, float Uy, float Az) const { const float C = std::cos(Yaw), N = std::sin(Yaw); return P + Vec3(C * Rx + N * Az, Uy, C * Az - N * Rx) * Size; } };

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

	struct Mood { Vec3 SunTo; Colour Sun, Ambient, Haze, SkyTint, Sea, SeaShallow; float SunPower = 1.f, AmbientPower = 1.f, HazeThick = 1.f, Storm = 0.f, Rain = 0.f, Wake = 40.f; bool bStars = false; };

	struct Figure { BodyPose Body; Spot Frame; TorchHold Hold; };          // Body is relative to the frame
	struct GriffinPose { float Size = 1.f; Vec3 Pos; Quat Turn; float Flap = 0.f; std::array<Quat, GriffinJoints> Bone; std::array<Vec3, GriffinJoints> At; };

	struct Score
	{
		int Embers = 0, Smashed = 0, Dodged = 0, Perfect = 0, Hits = 0, Close = 0, TopTimes = 1; float Seconds = 0.f, Heat = 0.f; double Points = 0.;
		int FlameBonus = 0, CleanBonus = 0;                                // added when the level is done
		int Times() const { return 1 + static_cast<int>(std::min(7.f, Heat / 4.f)); }      // what every point is multiplied by. Grows while nothing hits her
		float ToNext() const { return Heat >= 28.f ? 1.f : Heat / 4.f - std::floor(Heat / 4.f); }
		long long Total() const { return static_cast<long long>(Points); }
	};
	/// Something she wears or rides, for the host to draw: which mesh, where, and how big.
	struct Prop { int Key; const char* Mesh; Vec3 P; Quat Turn; float Size; };

	struct Popup { std::string Text; int Points = 0; float Age = 9.f; };     // the last thing that scored

	class Game
	{
	public:
		Game();
		/// Starts a level. bLearn: the tutorial (first level) or the gentle first meeting with the Hydra. FromS: start part-way, for films and tests.
		void Begin(int Id = LevelTheft, bool bLearn = false, float FromS = -1.f);
		/// The whole road in one go without stopping between levels, for films and tests.
		void Journey(bool bLearn, float FromS = 0.f) { Begin(FromS >= Course::MergeAt ? LevelHydra : FromS >= Course::ForkAt ? (Branch == Road::Underworld ? LevelDead : LevelSea) : LevelTheft, bLearn, FromS); bJourney = true; }
		void ToTitle();
		void OnSwipe(Swipe W);
		void Pause() { if (Now == State::Running) { Now = State::Paused; } }
		void Resume() { if (Now == State::Paused) { Now = State::Running; if (Asked == AskNone) Ready = ReadyFor; } }
		void Retry();                                                      // the level again; the Hydra keeps the heads she has already knocked out, at half the points
		int Next() const { return bTutorial ? LevelTheft : Id == LevelTheft ? (Branch == Road::Underworld ? LevelDead : LevelSea) : Id < LevelHydra ? LevelHydra : Id == LevelHydra ? LevelNight : -1; }
		void Tick(float RealSeconds);
		std::vector<Event> TakeEvents() { std::vector<Event> E; E.swap(Events); return E; }

		State Now = State::Title; float StateFor = 0.f;
		// Opening: seconds left of the level's first sweep of the camera
		float S = 0.f, Flame = .85f, Clock = 0.f, Dash = 0.f, DashLeft = 0.f, Dawn = 0.f;
		float FlyLeft = 0.f, Fly = 0.f, Surf = 0.f, StoneLeft = 0.f, Guard = 0.f, Stoned = 9.f; int Stones = 0; bool bSurf = false;      // winged sandals, the wave, the shield: seconds left, 0..1 how far into it, blows the shield can still take and how long ago it took one
		Glide X; int Lane = 0; float Y = 0.f; Road Branch = Road::Ocean; bool bChosen = false;
		Score Tally; Notice Told, Caption; Popup Last; int Id = LevelTheft; bool bTutorial = false, bJourney = false; float Opening = 0.f, Checkpoint = 0.f; std::vector<Item> Items; std::vector<Brazier> Braziers; std::vector<Temple> Temples; Hydra Boss; Talos Giant;
		/// Whoever stands in the road in this chapter.
		Battle& Foe() { return Id == LevelNight ? static_cast<Battle&>(Giant) : Boss; } const Battle& Foe() const { return Id == LevelNight ? static_cast<const Battle&>(Giant) : Boss; }
		/// A chapter that ends with the flame set down where everyone can see it: the beacon on the causeway, or the giant's hand at the end of the mole.
		bool IsLast() const { return !bTutorial && (Id == LevelHydra || Id == LevelNight); }
		/// Where the fight begins.
		float BossS() const { return Id == LevelNight ? Course::TalosAt : Course::HydraAt; }
		/// Which stretch of the level she is on, from 0.
		int Stage() const;
		float GoalS() const { return Id == LevelNight ? Course::HarbourEnd + 15.6f : Course::BeaconAt; }
		float StopS() const { return Id == LevelNight ? Course::HarbourEnd + 7.5f : Course::BeaconAt - 4.5f; }
		Vec3 Bowl() const { return Id == LevelNight ? Giant.Palm() : World(0.f, 7.3f, Course::BeaconAt); }

		/// 0: the road as the story first tells it. Anything else: a road of its own, the same every time for the same number.
		uint64_t Seed = 0;
		struct Surprise { Road On; float S; const char *Big, *Small; int Tone; bool bDone = false; }; std::vector<Surprise> Surprises;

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
		bool IsFlying() const { return Doing == Move::Fly; }
		bool HasShield() const { return Stones > 0; }
		float Lift() const { return Surf * (1.02f + .07f * std::sin(Clock * 5.3f)); }       // how high the wave carries her
		static constexpr float DashFor = 4.6f, FlyFor = 5.6f, StoneFor = 16.f, FlyHigh = 3.15f; static constexpr int StonesMost = 3;
		std::vector<Prop> Props() const;
		bool IsSafe() const { return Safe > 0.f; }
		float ForkShown() const;                                           // 0..1 while the two roads are on offer
		int ForkLean() const { return X.x < -.8f ? -1 : X.x > .8f ? 1 : 0; }
		Road Here() const { return Course::At(S, Branch); }
		Spot Under() const { Spot P = Course::Where(S, Branch); P.Pos.y += Stand; return P; }
		bool IsHome() const { return bArrived; }                            // she has reached the beacon
		/// The end of the story, in seconds after she reaches the beacon: the bowl catches; her face, with the light running away down the road behind her;
		/// the whole coast from above; and the village at home, which the host's pages paint.
		static constexpr float ToHer = 3.3f, ToSky = 6.7f, ToVillage = 10.2f, EndingFor = 15.6f;
		bool IsEnding() const { return bArrived && StateFor < EndingFor; }
		float EndingLeft() const { return EndingFor - StateFor; }
		void SkipEnding() { if (IsEnding() && StateFor > 1.2f) { StateFor = EndingFor; Dawn = 1.f; Told = Caption = Notice(); bCamSet = false; if (Told_ < 90) Told_ = 90; } }
		/// How far down the road, in metres from the beacon, the light has run.
		float LightRun() const { return !bAblaze ? 0.f : std::max(0.f, StateFor - ToHer + .3f) * 120.f; }
		bool IsDone() const { return Now == State::Won && (!IsLast() || bArrived); }
		Vec3 World(float Across, float Up, float Along) const { return Course::Where(Along, Branch).Local(Across, Up); }
		Spot SpotOf(const Item& I) const { return Course::On(I.On, I.S - Course::StartOf(I.On)); }
		bool IsShown(const Item& I) const;
		const Figure& Hero() const { return Shown; }
		const BodyAnimator& Motion() const { return Body; }
		int PipStage = 0;                                  // how far Pip has grown, 0 to 4: bigger, and quicker to fetch embers
		static float PipSize(int Stage) { const float K[5] = { 1.f, 1.16f, 1.34f, 1.54f, 1.76f }; return K[Stage < 0 ? 0 : Stage > 4 ? 4 : Stage]; }
		const GriffinPose& Griffin() const { return Pet; }
		const CameraView& Camera() const { return View; }
		Mood Light() const;
		float Flash = 0.f;                                                  // how much of the last lightning is still in the sky, 0..1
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
		void StartDash(float Seconds, bool bWave = false);
		void StartFlying();
		void StartShield();
		/// Points for something she did, times the multiplier. With a word, it also warms the multiplier and shows beside the score.
		void Gain(int Points, const char* Word = "", float Warm = 1.f);
		/// Someone speaks: the sound, and the words on the screen.
		void Line(const char* VoiceId);
		float Moved() const { return SinceMove; }                          // seconds since she last changed lanes
		static constexpr float OpeningFor = 4.6f;
		Random Rng{ 3 };

	private:
		void Place();
		void Weave(Road R, float A, float B, Random& Dice, int Event);
		void TickRun(float Dt);
		void TickItems(float Dt);
		void TickMoves(float Dt);
		void Coach();
		void Teach();
		void Pose(float Dt, float Real);
		void TickLights(float Dt);
		void TickGriffin(float Dt, float Going = 1.f);
		void TickCamera(float Dt, float Real);
		void Act(Move M, float Seconds);
		void Finish();
		void TickStorm(float Dt);
		void Tale();

		BodyAnimator Body{ Heroine() }; Figure Shown; GriffinPose Pet; CameraView View; std::vector<Event> Events;
		Move Doing = Move::Run; float Did = 0.f, Takes = 1.f, Pace = 0.f, Slow = 1.f, SlowTo = 1.f, SlowFor = 0.f, Trauma = 0.f, Safe = 0.f, Staggered = 0.f, TorchUp = 1.f; bool bCarried = false; Swipe Queued = Swipe::None; float QueuedFor = 0.f;
		int Taught[3] = { 0, 0, 0 }, Lesson = 0, Praised = 0; bool bToldEmber = false, bToldFork = false, bToldRoad = false, bArrived = false, bAblaze = false; float Stand = 0.f; uint32_t NextId = 1; float SinceMove = 9.f, Quiet = 0.f; int Told_ = 0, Falls = 0, Leaps = 0, Ladder = 0; uint32_t Heard = 0; float LastEmber = -9.f, NextBolt = 6.f; float Chatter = 4.f;
		Vec3 PetV; Glide CamX, CamY, CamBack, CamUp, CamFov, CamTurn, LookY, LookAhead; bool bCamSet = false, bDive = false, bTrail = false, bLanding = false; Glide FlyY;
	};
}
