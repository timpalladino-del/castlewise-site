#include "TorchAutoPilot.h"

namespace Torch
{
	void AutoPilot::Steer(Game& G, int To) { if (Wait <= 0.f && To != G.Lane) { Make(G, To < G.Lane ? Swipe::Left : Swipe::Right); Wait = .16f; } }

	void AutoPilot::Drive(Game& G, float Dt)
	{
		Wait -= Dt; if (G.Now != State::Running || bIdle) return;
		if (G.IsAsking())
		{	// take a moment to read, then do as told
			if (G.AskedFor < 1.5f || Wait > 0.f) return;
			const int M = G.Asked; Make(G, M & AskAny || M & AskUp ? Swipe::Up : M & AskDown ? Swipe::Down : (M & AskLeft) && (M & AskRight) && !G.bChosen && G.S > Course::ForkAt - 70.f ? (Want == Road::Ocean ? Swipe::Left : Swipe::Right) : M & AskLeft ? Swipe::Left : Swipe::Right); Wait = .2f; bFireDone = true; return;
		}
		const Battle& B = G.Foe();
		if (B.IsOn())
		{
			if (B.Now == Battle::Phase::Prompt && B.T > .05f) { if (Wait <= 0.f) { Make(G, Swipe::Up); Wait = .2f; } return; }
			if (!B.Fire.bOn) bFireDone = false; else if (!bFireDone && !B.Fire.bJudged && B.Fire.S - G.S < (B.Fire.bHigh ? 6.f : 7.5f)) { bFireDone = true; Make(G, B.Fire.bHigh ? Swipe::Down : Swipe::Up); }
			if (B.SlideIn < .34f && !G.IsSliding() && Wait <= 0.f) { Make(G, Swipe::Down); Wait = .3f; }
			if (B.Warn.bOn && B.Warn.Heat > (G.bLearning ? .66f : .42f) && B.Warn.Lane[G.Lane + 1]) { int Best = G.Lane; for (int d = 1; d <= 2 && Best == G.Lane; ++d) for (int s = -1; s <= 1; s += 2) { const int L = G.Lane + s * d; if (L >= -1 && L <= 1 && !B.Warn.Lane[L + 1]) { Best = L; break; } } Steer(G, Best); }
			return;
		}
		if (!G.bChosen && G.S > Course::ForkAt - 66.f) { Steer(G, Want == Road::Ocean ? -1 : 1); return; }
		if (G.bTutorial && G.S < 100.f) { if (G.Told.IsOn() && G.Told.Age > .5f && G.Told.Show == Swipe::Right) Steer(G, G.Lane + 1); return; }      // a beginner does nothing until told
		const float V = std::max(8.f, G.Speed()); bool bFree[3] = { true, true, true }; float Row = -1.f, Draw[3] = { 0.f, .1f, 0.f };
		for (const Item& I : G.Items)
		{
			if (I.bGone || I.bPassed || I.S < G.S || I.On != Course::At(I.S, G.Branch)) continue; const float In = (I.S - G.S) / V; if (In > 1.5f) break;
			if (I.What == Kind::Block && !G.IsDashing() && !G.IsFlying()) { if (Row < 0.f || std::fabs(I.S - Row) < 2.f) { Row = I.S; for (int l = -1; l <= 1; ++l) if (std::fabs(static_cast<float>(l) * Course::LaneWidth - I.X) < 1.2f) bFree[l + 1] = false; } }
			else if (I.What == Kind::Ember && Row < 0.f && std::fabs(I.Y - G.Y - 1.f) < 2.3f) Draw[static_cast<int>(std::round(I.X / Course::LaneWidth)) + 1] += 1.f;
			else if (I.What == Kind::Low && I.Id != Did && In < .36f && !G.IsDashing() && !G.IsFlying()) { Did = I.Id; Make(G, Swipe::Up); }
			else if (I.What == Kind::High && I.Id != Did && In < .24f && !G.IsDashing() && !G.IsFlying()) { Did = I.Id; Make(G, Swipe::Down); }
		}
		int Best = G.Lane; float Score_ = -99.f; for (int l = -1; l <= 1; ++l) { const float P = (bFree[l + 1] ? 0.f : -50.f) + Draw[l + 1] - .6f * static_cast<float>(std::abs(l - G.Lane)); if (P > Score_ + .01f) { Score_ = P; Best = l; } }
		if (Best != G.Lane) Steer(G, G.Lane + (Best > G.Lane ? 1 : -1));
	}
}
