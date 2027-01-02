// Talos, the bronze giant. He stood in the harbour like a statue until Zeus woke him. Three nails in his chest hold the god's will inside him;
// she kicks them out, one a round. He stands in the sea beside the road and she runs beneath him; then he leaps over her and is ahead again.
#pragma once
#include "TorchBattle.h"

namespace Torch
{
	struct Prop;
#include "TorchGiant.inl"

	/// What he does to the road. Wave: the landing throws the road up, jump it. Breath: fire at head height, slide. Rock, Rocks: one lane, two lanes.
	/// Slam: a fist on one lane. Slams: and the other fist straight after. Sweep: his whole arm across the road, slide.
	enum class Blow : uint8_t { Wave, Breath, Rock, Rocks, Slam, Slams, Sweep, Last };

	class Talos final : public Battle
	{
	public:
		enum class Beat : uint8_t { Statue, Ground, Crouch, Air, Kneel, Tower };
		void Reset(); void Start(Game& G, int FromRound = 0) override; void Tick(Game& G, float Dt) override; const char* Label() const override;
		int NailsLeft() const { return (bNail[0] ? 1 : 0) + (bNail[1] ? 1 : 0) + (bNail[2] ? 1 : 0); }
		/// A nail in his chest, and the way it points.
		Vec3 Nail(int i, Vec3& Out) const;
		Vec3 Eye(int i) const;
		Vec3 Mouth() const;
		/// Where the fire burns once it lies in his hand.
		Vec3 Palm() const;
		void Props(std::vector<Prop>& Out) const;

		// ready to draw, in world metres
		std::array<Quat, GiantJoints> Turn; std::array<Vec3, GiantJoints> At;
		bool bShown = false, bNail[3] = { true, true, true }; float Awake = 0.f, Kind_ = 0.f, Heat = 0.f, Breathing = 0.f;      // eyes lit; 0 Zeus's red to 1 his own gold; how much of the fire inside shows
		Beat Doing = Beat::Statue; Vec3 Root; float Yaw = 0.f;             // across, height above the sea bed, along; and which way he faces: 0 is the way she runs
		static constexpr float Wakes_ = .5f, Tears_ = 1.5f, Roar_ = 2.5f, Crouch_ = 3.75f, Leap_ = 4.2f;      // his entrance

		struct Stone { bool bOn = false, bFree = false; Vec3 From, To, P, V; Quat Turn; float Size = 1.f, Age = 0.f; int Lane = 0; };
		std::array<Stone, 2> Rocks; std::array<Stone, 3> Loose;            // what he throws; the nails once they are out
		float Flight() const { return Doing == Beat::Air ? Clamp01(AirT / AirLong) : 0.f; }

	private:
		struct Arm { Vec3 P, V, To; float Curl = .5f, CurlTo = .5f, Quick = 6.f, Palm = 0.f, PalmTo = 0.f; bool bExact = false, bLean = false; };
		struct Trunk { float Crouch = 0.f, X = 0.f, Z = 0.f, Bend = 0.f, Twist = 0.f, Lean = 0.f; };
		Vec3 Origin(Game& G) const; Quat Facing(Game& G) const; Vec3 ToBody(Game& G, const Vec3& World) const; Vec3 ToRoad(Game& G, const Vec3& World) const;
		void Relax(); void Face(float Across, float Along, float Quick, float Dt); void FaceYaw(float To, float Quick, float Dt);
		void Lay(const Trunk& B, std::array<Quat, GiantJoints>& Q, std::array<Vec3, GiantJoints>& P) const;
		void Settle(Game& G, float Dt); void Pose(Game& G);
		void Launch(Game& G, const Vec3& To, float Long, float High, float Lead); void Land(Game& G); void TickAir(Game& G, float Dt);
		void Ground(Game& G, float Dt); void Throw(Game& G, float In, bool bTwo, float Dt); void Strike(Game& G, size_t s, float In, int Lane, float Along, float Dt); void Rake(Game& G, float In, float Along, float Dt);
		void Finisher(Game& G, float Dt); void Home(Game& G, float Dt); void Hit(Game& G, size_t s, float Across, float Along); void Push(Game& G, const char* Big, const char* Small, float Life, Swipe Show);
		float In(const Game& G, float Along) const; Vec3 Crown(float U) const;
		const Blow* Plan(int& Count) const;

		Arm Hand[2]; Trunk Aim; Glide gCrouch, gX, gZ, gBend, gTwist, gLean, gReach, gRoot, gLookY, gLookP; float QuickB = 5.f, LiftFeet = 0.f, Spread = 0.f, Kneel_ = 0.f; Vec3 Look; Quat Q0; Vec3 O0;
		Vec3 AirFrom, AirTo; float AirT = 0.f, AirLong = 1.f, AirHigh = 0.f, AirLead = -1.f, YawFrom = 0.f;
		int Pass = 0, Step_ = 0, Kick = 0, Target = 0, Safe = 0, LearnedB[8] = { 0, 0, 0, 0, 0, 0, 0, 0 }; float StandS = 0.f, GroundT = 0.f, StuckS = 0.f; bool bAimed = false, bStruck = false, bLanded = false, bSnarled = false, bToldWall = false, bHeld = false, bSecond = false, bGrabbed = false; Vec3 Apex, StuckAt; Vec3 StrikeFrom;
	};
}
