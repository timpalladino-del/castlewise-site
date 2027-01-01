#include "TorchAutoPilot.h"

namespace Torch
{
	void AutoPilot::Steer(Game& G, int To) { if (Wait <= 0.f && To != G.Lane) { G.OnSwipe(To < G.Lane ? Swipe::Left : Swipe::Right); Wait = .16f; } }

	void AutoPilot::Drive(Game& G, float Dt)
	{
		Wait -= Dt; if (G.Now != State::Running || bIdle) return;
		const Hydra& B = G.Boss;
		if (B.IsOn())
		{
			if (B.Now == Hydra::Phase::Prompt && B.T > .05f) { G.OnSwipe(Swipe::Up); return; }
			if (!B.Fire.bOn) bFireDone = false; else if (!bFireDone && !B.Fire.bJudged && B.Fire.S - G.S < (B.Fire.bHigh ? 6.f : 7.5f)) { bFireDone = true; G.OnSwipe(B.Fire.bHigh ? Swipe::Down : Swipe::Up); }
			if (B.Warn.bOn && B.Warn.Heat > .42f && B.Warn.Lane[G.Lane + 1]) { int Best = G.Lane; for (int d = 1; d <= 2 && Best == G.Lane; ++d) for (int s = -1; s <= 1; s += 2) { const int L = G.Lane + s * d; if (L >= -1 && L <= 1 && !B.Warn.Lane[L + 1]) { Best = L; break; } } Steer(G, Best); }
			return;
		}
		if (!G.bChosen && G.S > Course::ForkAt - 66.f) { Steer(G, Want == Road::Ocean ? -1 : 1); return; }
		const float V = std::max(8.f, G.Speed()); bool bFree[3] = { true, true, true }; float Row = -1.f, Draw[3] = { 0.f, .1f, 0.f };
		for (const Item& I : G.Items)
		{
			if (I.bGone || I.bPassed || I.S < G.S || I.On != Course::At(I.S, G.Branch)) continue; const float In = (I.S - G.S) / V; if (In > 1.5f) break;
			if (I.What == Kind::Block && !G.IsDashing()) { if (Row < 0.f || std::fabs(I.S - Row) < 2.f) { Row = I.S; for (int l = -1; l <= 1; ++l) if (std::fabs(static_cast<float>(l) * Course::LaneWidth - I.X) < 1.2f) bFree[l + 1] = false; } }
			else if (I.What == Kind::Ember && Row < 0.f) Draw[static_cast<int>(std::round(I.X / Course::LaneWidth)) + 1] += 1.f;
			else if (I.What == Kind::Low && I.Id != Did && In < .36f && !G.IsDashing()) { Did = I.Id; G.OnSwipe(Swipe::Up); }
			else if (I.What == Kind::High && I.Id != Did && In < .24f && !G.IsDashing()) { Did = I.Id; G.OnSwipe(Swipe::Down); }
		}
		int Best = G.Lane; float Score_ = -99.f; for (int l = -1; l <= 1; ++l) { const float P = (bFree[l + 1] ? 0.f : -50.f) + Draw[l + 1] - .6f * static_cast<float>(std::abs(l - G.Lane)); if (P > Score_ + .01f) { Score_ = P; Best = l; } }
		if (Best != G.Lane) Steer(G, G.Lane + (Best > G.Lane ? 1 : -1));
	}
}
