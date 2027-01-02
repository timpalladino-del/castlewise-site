// The Hydra: three heads on long necks, swimming beside the causeway. They coil, hold their breath and strike along a lane at her own
// height, two at a time while there are two. Each round ends when the griffin goes for the eyes of one of them: it crashes onto the road,
// dazed, and she runs up its neck and knocks it out. The player keeps running and keeps the same four swipes.
#pragma once
#include "TorchBattle.h"

namespace Torch
{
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

	class Hydra final : public Battle
	{
	public:
		void Reset();
		void Start(Game& G, int FromRound = 0) override; void Tick(Game& G, float Dt) override; const char* Label() const override;
		int HeadsLeft() const { int N = 0; for (const HydraHead& H : Heads) N += H.bOut ? 0 : 1; return N; }

		std::array<HydraHead, 3> Heads;
		static constexpr float Burst_ = 2.9f, Roar_ = 4.25f, Ready_ = 6.3f;    // the entrance: they break the surface, they roar, the fight begins
		/// A point on a head's neck, 0 at the water and 1 at the skull, along the road, and the side away from its belly.
		static Vec3 NeckPoint(const HydraHead& H, float U, Vec3& Back);

	private:
		void Swim(Game& G, float Dt);
		void Fight(Game& G, float Dt);
		/// A spring: Firm 1 arrives without overshoot, less swings past and comes back, which is what gives the necks their weight.
		void Seek(HydraHead& H, const Vec3& Tip, const Vec3& Face, float Quick, float Dt, float Firm = 1.f);
		void Enter(Game& G, float Dt);
		void Lunge(Game& G, HydraHead& H, int i, float Goal, float K, float Wind, bool bHard, float Dt);
		int Partner() const { for (int i = 0; i < 3; ++i) if (i != Round && !Heads[static_cast<size_t>(i)].bOut && !Heads[static_cast<size_t>(i)].bLimp) return i; return -1; }
		void Build(Game& G, HydraHead& H);

		int Move_ = 0, Kick = 0, Helper = -1, Learned[5] = { 0, 0, 0, 0, 0 }; float AttackT = 0.f; int Target = 0, Safe = 0; bool bStruck = false, bLanded = false, bNarrow = false, bSnarled = false; Vec3 From[3], Aim[3]; float Feint[3] = { 1.5f, 2.6f, 3.4f }; float StuckS = 0.f; Vec3 Apex;
	};
}
