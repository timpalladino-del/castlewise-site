// What every battle has in common, whoever stands in the road: the same phases, the same warnings and the same finishing run. The camera,
// the pages, the music and the effects only ever look at this.
#pragma once
#include "TorchCourse.h"

namespace Torch
{
	class Game;
	struct FireWall { bool bOn = false, bHigh = false; float S = 0.f, Age = 0.f; bool bJudged = false, bStone = false; };      // bStone: not fire but the road itself, thrown up in a wave
	struct Warning { bool bOn = false; bool Lane[3] = { false, false, false }; float Heat = 0.f; };   // lanes about to be hit

	class Battle
	{
	public:
		enum class Phase : uint8_t { Away, Intro, Fight, Stuck, Prompt, Leap, Climb, Spring, Kicks, Land, Breather, Over };
		Battle() = default; Battle(const Battle&) = default; Battle& operator=(const Battle&) = default; virtual ~Battle() = default;
		virtual void Start(Game& G, int FromRound = 0) = 0;                // FromRound: how many rounds she has already won
		virtual void Tick(Game& G, float Dt) = 0;
		virtual bool OnSwipe(Game& G, Swipe W);                            // true if the battle used it
		virtual const char* Label() const = 0;                             // what to do about the coming attack
		bool IsOn() const { return Now != Phase::Away && Now != Phase::Over; }
		bool IsFinishing() const { return Now >= Phase::Leap && Now <= Phase::Land; }

		Phase Now = Phase::Away; float T = 0.f; int Round = 0;
		FireWall Fire; Warning Warn; float Reach = 0.f;                    // Reach 0..1: how near the finishing move is
		float HeroS = 0.f, Menace = 0.f;                                   // Menace 0..1: how close a strike is, for the camera
		float SlideIn = 99.f;                                              // seconds until something rakes right across the road

	protected:
		void Go(Phase P) { Now = P; T = 0.f; }
		/// She was hit, or she was not: what it costs, or what it earns.
		void Judge(Game& G, bool bHit, float Across);
		/// Moves the wall along the road and sees whether she cleared it. Flight: the seconds it takes to reach her.
		void TickWall(Game& G, float Dt, float Flight);
		bool bHitThisRound = false; int LearnedWall[2] = { 0, 0 }; float Clock = 0.f, FromS = 0.f, FromX = 0.f, FromY = 0.f;
	};
}
