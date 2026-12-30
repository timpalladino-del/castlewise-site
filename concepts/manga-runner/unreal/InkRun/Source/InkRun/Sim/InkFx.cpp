#include "InkFx.h"
#include <algorithm>

namespace InkRun
{
	constexpr float Pi = 3.14159265f, Trail = .34f;
	static const Colour Cyan(.157f, .922f, 1.f), Pink(1.f, .176f, .686f), Yellow(1.f, .886f, .157f), Sand(.84f, .785f, .705f);
	static const Colour& Hue(int i) { return i % 3 == 0 ? Cyan : i % 3 == 1 ? Pink : Yellow; }
	static Vec3 Cross(const Vec3& a, const Vec3& b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
	static Vec3 Unit(const Vec3& v) { return v * (1.f / std::max(1e-5f, v.Length())); }

	void Effects::Reset() { Path.clear(); Puffs.clear(); Streaks.clear(); Sparks.clear(); StreakDebt = SlideDebt = WasHigh = 0.f; }

	void Effects::Kick(const Vec3& At, int Count, float Big, float Back)
	{
		for (int i = 0; i < Count; ++i)
		{
			Puff P; P.P = At + Vec3(Rng.Range(-.12f, .12f), .06f, Rng.Range(-.15f, .05f)); P.V = Vec3(Rng.Range(-1.6f, 1.6f) * Big, Rng.Range(.25f, 1.3f) * Big, -Back - Rng.Range(1.f, 5.f));
			P.Age = 0.f; P.Life = Rng.Range(.34f, .52f); P.Size = Rng.Range(.05f, .09f) * std::sqrt(Big); P.Grow = Rng.Range(.35f, .75f) * std::sqrt(Big); P.Cover = Rng.Range(.22f, .42f); Puffs.push_back(P);
		}
	}

	void Effects::Burst(const Vec3& At, int Count, float Speed, float Size, float Life, bool bGold, float Fall)
	{
		for (int i = 0; i < Count; ++i)
		{
			const float A = 2.f * Pi * (static_cast<float>(i) + Rng.Value()) / static_cast<float>(Count), S = Speed * Rng.Range(.55f, 1.15f);
			Spark K; K.P = At; K.V = Vec3(std::cos(A) * S, std::sin(A) * S, Rng.Range(-.25f, .25f) * S); K.Age = 0.f; K.Life = Life * Rng.Range(.7f, 1.1f); K.Size = Size; K.Fall = Fall; K.C = bGold ? Colour(1.f, .80f, .25f) : Hue(i); Sparks.push_back(K);
		}
	}

	void Effects::Tick(const Game& G, const std::vector<Event>& Events, float Real)
	{
		if (G.State() == GameState::Idle && G.StateSeconds() < .1f) Reset();
		const bool bDown = G.State() != GameState::Running;
		const float Dt = G.State() == GameState::Paused ? 0.f : std::min(.1f, Real) * (bDown ? 1.f : G.TimeScale()); if (Dt <= 0.f) return;
		Clock += Dt; const Vec3 Hero = G.HeroPos(); const float Roll = bDown ? 0.f : G.Speed(), Dash = G.DashBlend();
		Path.push_back({ Clock, Hero.x, Hero.y, Dash }); while (Path.size() > 2 && Path[1].Time < Clock - Trail - .1f) Path.erase(Path.begin());

		for (Puff& P : Puffs) { P.Age += Dt; P.P = P.P + P.V * Dt; P.P.z -= Roll * .55f * Dt; P.V = P.V * std::exp(-3.2f * Dt); }
		for (Streak& S : Streaks) S.Age += Dt;
		for (Spark& S : Sparks) { S.Age += Dt; S.V.y -= S.Fall * Dt; S.V = S.V * std::exp(-2.6f * Dt); S.P = S.P + S.V * Dt; }
		const auto Old = [](const auto& P) { return P.Age >= P.Life; };
		Puffs.erase(std::remove_if(Puffs.begin(), Puffs.end(), Old), Puffs.end()); Streaks.erase(std::remove_if(Streaks.begin(), Streaks.end(), Old), Streaks.end()); Sparks.erase(std::remove_if(Sparks.begin(), Sparks.end(), Old), Sparks.end());

		for (const Event& E : Events)
			if (E.Type == EventType::Burst)
			{
				if (E.Text == "coin") Burst(E.Pos, 9, 3.4f, .055f, .30f, true, 0.f);
				else if (E.Text == "power") Burst(Hero + Vec3(0.f, 1.1f, 0.f), 30, 8.5f, .10f, .5f, false, 0.f);
				else { Burst(E.Pos, 26, 11.f * std::sqrt(E.Value), .12f, .45f, false, 6.f); Kick(E.Pos + Vec3(0.f, -.6f, 0.f), 12, 2.2f * E.Value, 0.f); }
			}

		if (!bDown)
		{
			const BodyAnimator& M = G.HeroMotion(); const BodyPose& B = G.Hero().Body; int Side = 0;
			for (int s = 0; s < 2; ++s) if (M.FootLanded(s)) { const Vec3& F = B.At[s ? ToeR : ToeL]; Kick({ F.x, 0.f, F.z - .1f }, 3 + static_cast<int>(3.f * Dash), .55f + .5f * Dash, 0.f); }
			if (M.PushedOff(Side) && Hero.y < .05f) Kick({ Hero.x - static_cast<float>(Side) * .22f, 0.f, 0.f }, 12, 1.25f, 0.f);
			if (WasHigh > .02f && Hero.y <= .02f) Kick({ Hero.x, 0.f, .1f }, 14, 1.5f, 0.f);
			if (G.IsSliding()) for (SlideDebt += 60.f * Dt; SlideDebt >= 1.f; SlideDebt -= 1.f) Kick({ Hero.x, 0.f, .5f }, 1, .9f, 0.f);
			WasHigh = Hero.y;
			// streaks on the road, born at his feet and fanning out past the camera
			for (StreakDebt += 95.f * .72f * Dash * Dt; StreakDebt >= 1.f; StreakDebt -= 1.f)
			{
				const float R = Rng.Range(-1.f, 1.f), H = Rng.Value(); Streak S; S.Age = 0.f; S.Life = .46f; S.Side = std::copysign(.35f + .65f * std::fabs(R), R); S.X = Hero.x + S.Side * .38f; S.Length = Rng.Range(.4f, 1.2f);
				S.Height = .03f + .05f * Rng.Value() + (H > .8f ? .5f * Rng.Value() : 0.f); S.Hue = Rng.Index(3); S.bBolt = H < .34f; Streaks.push_back(S);
			}
		}
		else if (G.State() == GameState::Crashed && G.StateSeconds() < .05f + Real) { Kick({ Hero.x, .1f, .2f }, 22, 2.f, 0.f); if (G.LastCrashKind() != ItemKind::Gap) Burst(Hero + Vec3(0.f, 1.1f, .3f), 22, 9.f, .11f, .4f, false, 4.f); }
	}

	Effects::Past Effects::PathAt(float Ago) const
	{
		const float T = Clock - Ago; if (Path.empty()) return { T, 0.f, 0.f, 0.f };
		for (size_t i = Path.size(); i-- > 1;)
			if (Path[i - 1].Time <= T) { const Past &A = Path[i - 1], &B = Path[i]; const float K = Clamp01((T - A.Time) / std::max(1e-5f, B.Time - A.Time)); return { T, Lerp(A.X, B.X, K), Lerp(A.Y, B.Y, K), Lerp(A.Dash, B.Dash, K) }; }
		return Path.front();
	}

	/// A strip through the points that always turns its flat side to the eye.
	void Effects::Ribbon(std::vector<FxVertex>& O, const Vec3& Eye, const std::vector<Vec3>& P, const std::vector<float>& W, const std::vector<float>& B, const Colour& C) const
	{
		const size_t N = P.size(); Vec3 Last;
		for (size_t i = 0; i < N; ++i)
		{
			const Vec3 Along = P[std::min(N - 1, i + 1)] - P[i ? i - 1 : 0], Out = Unit(Cross(Along, Eye - P[i])) * W[i];
			if (i)
			{
				const float V0 = static_cast<float>(i - 1) / static_cast<float>(N - 1), V1 = static_cast<float>(i) / static_cast<float>(N - 1);
				const FxVertex A{ P[i - 1] - Last, C.WithAlpha(B[i - 1]), 0.f, V0 }, D{ P[i - 1] + Last, C.WithAlpha(B[i - 1]), 1.f, V0 }, E{ P[i] - Out, C.WithAlpha(B[i]), 0.f, V1 }, F{ P[i] + Out, C.WithAlpha(B[i]), 1.f, V1 };
				for (const FxVertex& X : { A, D, F, A, F, E }) O.push_back(X);
			}
			Last = Out;
		}
	}

	void Effects::Sprite(std::vector<FxVertex>& O, const Vec3& X, const Vec3& Y, const Vec3& P, float S, const Colour& C)
	{
		const FxVertex A{ P - X * S - Y * S, C, 0.f, 0.f }, B{ P + X * S - Y * S, C, 1.f, 0.f }, D{ P + X * S + Y * S, C, 1.f, 1.f }, E{ P - X * S + Y * S, C, 0.f, 1.f };
		for (const FxVertex& V : { A, B, D, A, D, E }) O.push_back(V);
	}

	void Effects::Build(const Game& G, FxLayer& Out) const
	{
		Out.Glow.clear(); Out.Dust.clear();
		const CameraView& Cam = G.Camera(); Vec3 X, Y, Z; Cam.Axes(X, Y, Z); const Vec3 Eye = Cam.Pos;
		const Mood Now = G.Light(); const float Lit = Now.Shine(); const Colour Sand2(Sand.r * Lerp(Now.Sun.r, 1.f, Lit) * Lit, Sand.g * Lerp(Now.Sun.g, 1.f, Lit) * Lit, Sand.b * Lerp(Now.Sun.b, 1.f, Lit) * Lit);
		for (const Puff& P : Puffs) { const float K = P.Age / P.Life; /* thins out before it reaches the camera */ Sprite(Out.Dust, X, Y, P.P, P.Size + P.Grow * std::sqrt(K) * .5f, Sand2.WithAlpha(P.Cover * std::pow(1.f - K, 1.4f) * Clamp01(((P.P - Eye).Length() - 2.f) / 2.2f))); }
		for (const Spark& S : Sparks)
		{
			const float K = S.Age / S.Life; const Vec3 Tail = S.P - Unit(S.V) * std::min(.55f, S.V.Length() * .06f);
			Ribbon(Out.Glow, Eye, { Tail, Lerp(Tail, S.P, .6f), S.P }, { S.Size * .15f, S.Size * .5f, S.Size * .3f * (1.f - K) }, { 0.f, 1.f - K, 1.f - K }, S.C);
		}
		constexpr int N = 7;
		for (const Streak& S : Streaks)
		{
			const float A = S.Age / S.Life, Fade = std::min(1.f, A * 6.f) * std::sqrt(1.f - A); std::vector<Vec3> P; std::vector<float> W, B;
			for (int i = 0; i < N; ++i)
			{
				const float K = static_cast<float>(i) / (N - 1), Q = A + K * S.Length * (S.bBolt ? .26f : .24f); Vec3 At(S.X + S.Side * 1.9f * Q, S.Height, -.35f - 4.3f * Q);
				if (S.bBolt && i > 0 && i < N - 1) At.x += i % 2 ? .11f : -.11f;
				P.push_back(At); W.push_back(S.bBolt ? .0175f * (1.f - std::fabs(K * 2.f - 1.f) * .7f) + .004f : .0275f * std::sin(Pi * std::min(1.f, K * .85f + .1f)) + .002f); B.push_back(Fade);
			}
			Ribbon(Out.Glow, Eye, P, W, B, Hue(S.Hue));
		}
		// ribbons that follow the path his body took
		const float Dash = G.DashBlend(); if (Dash <= .02f) return;
		const struct { float X, Y, Wide; const Colour& C; } Lines[4] = { { -.42f, .55f, .021f, Cyan }, { .44f, .62f, .021f, Pink }, { -.30f, .12f, .017f, Yellow }, { .32f, .10f, .017f, Cyan } };
		for (int j = 0; j < 4; ++j)
		{
			std::vector<Vec3> P; std::vector<float> W, B;
			for (int i = 0; i < 26; ++i)
			{
				const float K = static_cast<float>(i) / 25.f, Q = 1.f - K, Lag = Q * .30f; const Past H = PathAt(Lag); const float When = Clock - Lag;
				P.push_back({ H.X + Lines[j].X * (1.f + .9f * Q) + .05f * std::sin(When * 19.f + static_cast<float>(j) * 2.1f) * Q, H.Y + Lines[j].Y * (1.f - .35f * Q) + .04f * std::sin(When * 23.f + static_cast<float>(j)), -.45f - 3.6f * Q });
				W.push_back(Lines[j].Wide * std::sin(Pi * std::min(1.f, .06f + K * .80f)) + .001f); B.push_back(.95f * K * std::min(1.f, Dash * 1.4f));
			}
			Ribbon(Out.Glow, Eye, P, W, B, Lines[j].C);
		}
	}
}
