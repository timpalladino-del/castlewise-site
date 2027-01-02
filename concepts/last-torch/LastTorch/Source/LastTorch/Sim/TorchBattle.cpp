#include "TorchBattle.h"
#include "TorchGame.h"

namespace Torch
{
	bool Battle::OnSwipe(Game& G, Swipe W)
	{
		if (Now == Phase::Prompt && W == Swipe::Up) { G.Tally.Perfect++; G.Gain(1000, "PERFECT!"); Go(Phase::Leap); G.Hold(1.f, 0.f); G.Say("jump"); G.Tell("PERFECT!", "", .9f, Swipe::None, 2); G.Say("effort", .8f); FromS = G.S; FromX = G.X.x; FromY = G.Y; return true; }
		return Now == Phase::Prompt || IsFinishing();
	}

	void Battle::Judge(Game& G, bool bHit, float Across)
	{
		if (bHit) { G.Hurt(bHitThisRound ? .25f : .14f, !bHitThisRound); bHitThisRound = true; return; }
		++G.Tally.Dodged; G.Say("whoosh"); const bool bClose = G.Moved() < .55f; G.Gain(bClose ? 400 : 200, bClose ? "CLOSE!" : "DODGED"); if (bClose) { G.Hold(.30f, .17f); G.Kick(.3f); }
		for (int i = 0; i < 4; ++i) G.Drop(Kind::Ember, G.S + 13.f + 2.6f * static_cast<float>(i), Across);
	}

	void Battle::TickWall(Game& G, float Dt, float Flight)
	{
		if (!Fire.bOn) return;
		Fire.Age += Dt; Fire.S += (G.Speed() - 24.f / Flight) * Dt;
		if (!Fire.bJudged && Fire.S < G.S + .3f) { Fire.bJudged = true; if (Fire.bHigh ? !G.IsSliding() : G.Y < .55f) { G.Hurt(bHitThisRound ? .25f : .14f, !bHitThisRound); bHitThisRound = true; } else { G.Tally.Dodged++; G.Say("whoosh"); G.Gain(250, Fire.bStone ? "OVER THE WAVE!" : "THROUGH THE FIRE!"); } }
		int& L = LearnedWall[Fire.bHigh];
		if (G.bLearning && !G.IsAsking() && !Fire.bJudged && Fire.S - G.S < 11.5f && L < 1) { ++L; if (Fire.bHigh ? !G.IsSliding() : G.Y <= 0.f) G.AskMove(Fire.bHigh ? "SLIDE UNDER IT!" : "JUMP OVER IT!", Fire.bHigh ? "The fire is high" : Fire.bStone ? "The whole road is moving" : "The fire is low", Fire.bHigh ? AskDown : AskUp); }
		if (Fire.S < G.S - 9.f) Fire.bOn = false;
	}
}
