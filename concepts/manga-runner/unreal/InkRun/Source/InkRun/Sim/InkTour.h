// A scripted play-through that stops at the moments worth a picture. Tests/Preview.cpp and the game's -InkTour switch
// run the same one with the same seed and time step, so an engine screenshot can be laid next to its reference.
#pragma once
#include "InkAutoPilot.h"
#include "InkFx.h"
#include "InkHud.h"

namespace InkRun
{
	class Tour
	{
	public:
		static constexpr float Step = 1.f / 60.f;
		Tour();
		Tour(const Tour&) = delete;
		Tour& operator=(const Tour&) = delete;
		void Begin(Game& G);
		/// Advances the game one step. Returns the name of a picture to take of the state it leaves behind, or null.
		const char* Tick(Game& G, Hud& H);
		bool IsDone() const { return Index >= Stops.size(); }
		int Missed() const { return MissedCount; }
		Effects Fx;

	private:
		struct Stop { const char* Name; std::function<bool(const Game&)> When; std::function<void(Game&, Hud&)> Then; };
		std::vector<Stop> Stops;
		size_t Index = 0;
		int Steps = 0, MissedCount = 0;
		float Mark = 0.f;
		AutoPilot Pilot{ 3 };
	};
}
