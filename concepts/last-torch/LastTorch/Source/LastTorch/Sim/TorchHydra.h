// The Hydra: three heads on long necks, swimming beside the causeway. Each round one head attacks, bites too hard, gets stuck
// in the road and is knocked out. The player keeps running and keeps the same four swipes.
#pragma once
#include "TorchCourse.h"

namespace Torch
{
	class Game;
	constexpr size_t HydraJoints = 14, GriffinJoints = 5;
	extern const std::array<const char*, HydraJoints> HydraJointName;
	extern const std::array<const char*, GriffinJoints> GriffinJointName;
	const std::array<Vec3, HydraJoints>& HydraBind();
	const std::array<Vec3, GriffinJoints>& GriffinBind();

	enum class Attack : uint8_t { Bite, Wide, LowFire, HighFire };          // one lane; all but one lane; jump it; slide under it

	struct HydraHead
	{
		// along the road: x to the side, y up, z the distance S
		Vec3 Base, Tip, Vel, Face = Vec3(0.f, -.2f, -1.f); float Jaw = .3f, Glow = 0.f, Roll = 0.f;
		bool bShown = false, bOut = false, bLimp = false, bWet = true;
		float Bind = 0.f;                                                  // > 0: the whole neck follows Trail instead (the leap over the road)
		std::array<Vec3, HydraJoints - 1> Trail;
		// ready to draw, in world metres
		std::array<Quat, HydraJoints> Turn; std::array<Vec3, HydraJoints> At; std::array<float, HydraJoints> Size;
	};

	struct FireWall { bool bOn = false, bHigh = false; float S = 0.f, Age = 0.f; bool bJudged = false; };
	struct Warning { bool bOn = false; bool Lane[3] = { false, false, false }; float Heat = 0.f; };   // lanes about to be hit

	class Hydra
	{
	public:
		enum class Phase : uint8_t { Away, Intro, Fight, Stuck, Prompt, Leap, Climb, Spring, Kicks, Land, Breather, Over };
		void Reset();
		void Start(Game& G);
		void Tick(Game& G, float Dt);
		bool OnSwipe(Game& G, Swipe W);                                    // true if the battle used it
		bool IsOn() const { return Now != Phase::Away && Now != Phase::Over; }
		bool IsFinishing() const { return Now >= Phase::Leap && Now <= Phase::Land; }
		int HeadsLeft() const { int N = 0; for (const HydraHead& H : Heads) N += H.bOut ? 0 : 1; return N; }
		const char* Label() const;                                         // what to do about the coming attack

		Phase Now = Phase::Away; float T = 0.f; int Round = 0;
		std::array<HydraHead, 3> Heads; FireWall Fire; Warning Warn; float Reach = 0.f;      // Reach 0..1: how near the finishing move is
		float HeroS = 0.f;
		/// A point on a head's neck, 0 at the water and 1 at the skull, along the road, and the side away from its belly.
		static Vec3 NeckPoint(const HydraHead& H, float U, Vec3& Back);

	private:
		void Go(Phase P) { Now = P; T = 0.f; }
		void Swim(Game& G, float Dt);
		void Fight(Game& G, float Dt);
		void Seek(HydraHead& H, const Vec3& Tip, const Vec3& Face, float Quick, float Dt);
		void Build(Game& G, HydraHead& H);

		int Move_ = 0, Kick = 0, Learned[4] = { 0, 0, 0, 0 }; float AttackT = 0.f; int Target = 0, Safe = 0; bool bStruck = false, bHitThisRound = false, bLanded = false, bNarrow = false; float StuckS = 0.f, FromS = 0.f, FromX = 0.f, FromY = 0.f, Clock = 0.f; Vec3 Apex;
	};
}
