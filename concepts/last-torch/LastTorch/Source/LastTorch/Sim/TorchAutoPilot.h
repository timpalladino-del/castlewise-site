// Plays the game by itself, for tests and for filming. It only ever swipes, like a person.
#pragma once
#include "TorchGame.h"

namespace Torch
{
	class AutoPilot
	{
	public:
		explicit AutoPilot(Road Choose = Road::Ocean, bool bSleepy = false) : Want(Choose), bIdle(bSleepy) {}
		void Drive(Game& G, float Dt);
	private:
		void Steer(Game& G, int To);
		Road Want; bool bIdle; float Wait = 0.f; uint32_t Did = 0; bool bFireDone = false;
	};
}
