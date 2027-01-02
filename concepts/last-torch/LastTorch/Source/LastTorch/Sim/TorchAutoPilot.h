// Plays the game by itself, for tests and for filming. It only ever swipes, like a person.
#pragma once
#include "TorchGame.h"
#include <functional>

namespace Torch
{
	class AutoPilot
	{
	public:
		explicit AutoPilot(Road Choose = Road::Ocean, bool bSleepy = false) : Want(Choose), bIdle(bSleepy) {}
		void Drive(Game& G, float Dt);
		std::function<void(Swipe)> Press;                                  // how it makes a move; straight into the game unless the host gives it a keyboard
	private:
		void Make(Game& G, Swipe W) { if (Press) Press(W); else G.OnSwipe(W); }
		void Steer(Game& G, int To);
		Road Want; bool bIdle; float Wait = 0.f; uint32_t Did = 0; bool bFireDone = false;
	};
}
