// The Hydra: three heads on long necks, swimming beside the causeway. They coil, hold their breath and strike along a lane at her own
// height, two at a time while there are two. Each round ends when the griffin goes for the eyes of one of them: it crashes onto the road,
// dazed, and she runs up its neck and knocks it out. The player keeps running and keeps the same four swipes.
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

	enum class Attack : uint8_t { Bite, Twin, LowFire, HighFire, Sweep };   // one lane; two heads, one on each side; jump it; slide under it; jaws right across the road, slide

	struct HydraHead
	{
		// along the road: x to the side, y up, z the distance S
		Vec3 Base, Tip, Vel, Face = Vec3(0.f, -.2f, -1.f); float Jaw = .3f, Glow = 0.f, Roll = 0.f, Coil = .35f, Big = 1.f;      // Coil: how deep the neck bends like a snake about to strike
		bool bShown = false, bOut = false, bLimp = false, bWet = true;
		float Bind = 0.f;                                                  // > 0: the whole neck follows Trail instead (humps in the water)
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
		void Start(Game& G, int FromRound = 0);                            // FromRound: how many heads she has already knocked out
		void Tick(Game& G, float Dt);
		bool OnSwipe(Game& G, Swipe W);                                    // true if the battle used it
		bool IsOn() const { return Now != Phase::Away && Now != Phase::Over; }
		bool IsFinishing() const { return Now >= Phase::Leap && Now <= Phase::Land; }
		int HeadsLeft() const { int N = 0; for (const HydraHead& H : Heads) N += H.bOut ? 0 : 1; return N; }
		const char* Label() const;                                         // what to do about the coming attack

		Phase Now = Phase::Away; float T = 0.f; int Round = 0;
		std::array<HydraHead, 3> Heads; FireWall Fire; Warning Warn; float Reach = 0.f;      // Reach 0..1: how near the finishing move is
		float HeroS = 0.f, Menace = 0.f;                                   // Menace 0..1: how close a strike is, for the camera
		float SlideIn = 99.f;                                              // seconds until the jaws rake across the road
		static constexpr float Burst_ = 2.9f, Roar_ = 4.25f, Ready_ = 6.3f;    // the entrance: they break the surface, they roar, the fight begins
		/// A point on a head's neck, 0 at the water and 1 at the skull, along the road, and the side away from its belly.
		static Vec3 NeckPoint(const HydraHead& H, float U, Vec3& Back);

	private:
		void Go(Phase P) { Now = P; T = 0.f; }
		void Swim(Game& G, float Dt);
		void Fight(Game& G, float Dt);
		/// A spring: Firm 1 arrives without overshoot, less swings past and comes back, which is what gives the necks their weight.
		void Seek(HydraHead& H, const Vec3& Tip, const Vec3& Face, float Quick, float Dt, float Firm = 1.f);
		void Enter(Game& G, float Dt);
		void Lunge(Game& G, HydraHead& H, int i, float Goal, float K, float Wind, bool bHard, float Dt);
		void Judge(Game& G, bool bHit, float Across);
		int Partner() const { for (int i = 0; i < 3; ++i) if (i != Round && !Heads[static_cast<size_t>(i)].bOut && !Heads[static_cast<size_t>(i)].bLimp) return i; return -1; }
		void Build(Game& G, HydraHead& H);

		int Move_ = 0, Kick = 0, Helper = -1, Learned[5] = { 0, 0, 0, 0, 0 }; float AttackT = 0.f; int Target = 0, Safe = 0; bool bStruck = false, bHitThisRound = false, bLanded = false, bNarrow = false, bSnarled = false; Vec3 From[3], Aim[3]; float Feint[3] = { 1.5f, 2.6f, 3.4f }; float StuckS = 0.f, FromS = 0.f, FromX = 0.f, FromY = 0.f, Clock = 0.f; Vec3 Apex;
	};
}
