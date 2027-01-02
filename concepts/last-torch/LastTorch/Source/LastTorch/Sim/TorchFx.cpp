#include "TorchFx.h"
#include <algorithm>

namespace Torch
{
	namespace
	{
		constexpr float Pi = 3.14159265f; const Vec3 Up(0.f, 1.f, 0.f);
		const Colour Cyan(.22f, .86f, 1.f), Gold(1.f, .80f, .28f), Violet(.66f, .38f, 1.f), White(1.f, 1.f, 1.f), Orange(1.f, .46f, .10f), Red(1.f, .14f, .07f), Stone(.80f, .74f, .66f), Foam(.90f, .98f, 1.f), Teal(.10f, .95f, .85f);
		const Colour& Hue(int i) { return i % 4 == 0 ? Cyan : i % 4 == 1 ? Gold : i % 4 == 2 ? White : Violet; }
		float Hash(uint32_t N) { N = (N ^ 61u) ^ (N >> 16); N *= 9u; N ^= N >> 4; N *= 0x27d4eb2du; N ^= N >> 15; return static_cast<float>(N & 0xFFFFFFu) / 16777216.f; }
		Colour Mul(const Colour& A, const Colour& B) { return { A.r * B.r, A.g * B.g, A.b * B.b, A.a }; }
	}

	void Effects::Reset() { Path.clear(); Bits.clear(); Streaks.clear(); Rings.clear(); StreakDebt = FlameDebt = SlideDebt = WakeDebt = BeaconDebt = 0.f; }

	void Effects::Dust(const Vec3& At, int Count, float Big, const Vec3& Drift, const Colour& C)
	{
		for (int i = 0; i < Count; ++i)
		{
			Bit B; B.bGlow = false; B.P = At + Vec3(Rng.Range(-.15f, .15f), .05f, Rng.Range(-.15f, .15f)) * std::sqrt(Big); B.V = Drift + Vec3(Rng.Range(-1.8f, 1.8f), Rng.Range(.3f, 1.5f), Rng.Range(-1.8f, 1.8f)) * Big;
			B.Life = Rng.Range(.38f, .65f) * std::pow(Big, .35f); B.Size = Rng.Range(.05f, .10f) * Big; B.Grow = Rng.Range(.30f, .60f) * Big; B.Drag = 3.f; B.A = C.WithAlpha(Rng.Range(.12f, .26f)); B.B = C.WithAlpha(0.f); Bits.push_back(B);
		}
	}

	void Effects::Sparks(const Vec3& At, int Count, float Speed, float Size, float Life, const Colour& A, const Colour& C, float Fall, const Vec3& Drift)
	{
		for (int i = 0; i < Count; ++i)
		{
			const float An = Rng.Range(0.f, 2.f * Pi), H = Rng.Range(-1.f, 1.f), R = std::sqrt(1.f - H * H), S = Speed * Rng.Range(.45f, 1.15f);
			Bit B; B.P = At; B.V = Drift + Vec3(std::cos(An) * R, H * .8f + .2f, std::sin(An) * R) * S; B.Life = Life * Rng.Range(.6f, 1.15f); B.Size = Size * Rng.Range(.6f, 1.2f); B.Fall = Fall; B.Drag = 1.8f; B.Stretch = .05f; B.A = A; B.B = C.WithAlpha(0.f); Bits.push_back(B);
		}
	}

	void Effects::Splash(const Vec3& At, float Big)
	{
		for (int i = 0; i < static_cast<int>(46 * Big); ++i)
		{
			const float A = Rng.Range(0.f, 2.f * Pi), S = Rng.Range(1.5f, 6.5f) * std::sqrt(Big); Bit B; B.bGlow = false; B.P = At + Vec3(std::cos(A), 0.f, std::sin(A)) * Rng.Range(.2f, 1.5f); B.V = Vec3(std::cos(A) * S, Rng.Range(4.f, 15.f) * std::sqrt(Big), std::sin(A) * S);
			B.Life = Rng.Range(.7f, 1.35f); B.Size = Rng.Range(.10f, .34f) * Big; B.Grow = Rng.Range(.3f, 1.f) * Big; B.Fall = 17.f; B.Drag = .8f; B.A = Foam.WithAlpha(Rng.Range(.35f, .75f)); B.B = Foam.WithAlpha(0.f); Bits.push_back(B);
		}
		for (int i = 0; i < 3; ++i) Rings.push_back({ Vec3(At.x, .18f, At.z), -.12f * static_cast<float>(i), 1.1f, 7.f * Big, Foam.WithAlpha(.75f), true });
	}

	void Effects::Tick(const Game& G, const std::vector<Event>& Events, float Real)
	{
		if (G.Now == State::Running && G.StateFor < .05f) Reset();
		const float Dt = G.Now == State::Paused ? 0.f : std::min(.1f, Real) * (G.Now == State::Running && !G.IsAsking() ? G.TimeScale() : 1.f); const float Going = G.IsAsking() ? G.TimeScale() : G.Ready > 0.f ? 0.f : 1.f; if (Dt <= 0.f) return;
		Clock += Dt; const Spot F = G.Under(); const Vec3 Hero = F.Local(G.X.x, G.Y), Ride = F.Ahead * G.Speed(); const float Dash = G.Dash;
		Path.push_back({ Clock, G.S, G.X.x, G.Y }); while (Path.size() > 2 && Path[1].Time < Clock - .5f) Path.erase(Path.begin());
		for (Bit& B : Bits) { B.Age += Dt; B.V.y -= B.Fall * Dt; B.V = B.V * std::exp(-B.Drag * Dt); B.P = B.P + B.V * Dt; if (B.bRide) B.P = B.P - Ride * (.93f * (1.f - Going) * Dt); }
		for (Streak& S : Streaks) S.Age += Dt; for (Ring& R : Rings) R.Age += Dt;
		const auto Old = [](const auto& P) { return P.Age >= P.Life; };
		Bits.erase(std::remove_if(Bits.begin(), Bits.end(), Old), Bits.end()); Streaks.erase(std::remove_if(Streaks.begin(), Streaks.end(), Old), Streaks.end()); Rings.erase(std::remove_if(Rings.begin(), Rings.end(), Old), Rings.end());

		for (const Event& E : Events)
		{
			if (E.Type != EventType::Burst) continue; const std::string& N = E.Text; const float V = E.Value;
			if (N == "ember") { Sparks(E.Pos, 9, 3.2f, .05f, .38f, Gold, Orange, -2.f, Ride * .75f); }
			else if (N == "step") Dust(E.Pos, V > .8f ? 4 : 2, .5f * V + .2f, F.Ahead * -1.f, Stone);
			else if (N == "land") { Dust(E.Pos, static_cast<int>(16 * V), 1.3f * V, Ride * .2f, Stone); Rings.push_back({ E.Pos + Up * .05f, 0.f, .4f, 1.9f * V, Gold.WithAlpha(.4f), true }); }
			else if (N == "break") { Dust(E.Pos, G.IsDashing() ? 7 : 14, 1.7f * V, Ride * .5f, Stone); Sparks(E.Pos, 26, 10.f * V, .08f, .5f, G.IsDashing() ? White : Gold, G.IsDashing() ? Cyan : Orange, 9.f, Ride * .6f); if (G.IsDashing()) Rings.push_back({ E.Pos, 0.f, .35f, 3.2f, Cyan.WithAlpha(.9f), false }); }
			else if (N == "crash") { Dust(E.Pos, 34, 2.6f * V, Vec3(), Stone); Sparks(E.Pos, 30, 11.f, .09f, .6f, Gold, Orange, 14.f, Vec3()); Rings.push_back({ E.Pos + Up * .1f, 0.f, .6f, 5.f * V, Stone.WithAlpha(.55f), true }); }
			else if (N == "splash") Splash(E.Pos, V);
			else if (N == "bolt") { Sparks(E.Pos, 40, 11.f, .09f, .5f, White, Cyan, 0.f, Ride * .8f); Rings.push_back({ E.Pos, 0.f, .45f, 4.2f, Cyan, false }); Rings.push_back({ E.Pos, -.06f, .5f, 2.8f, Gold, false }); }
			else if (N == "hurt") { Sparks(E.Pos + Up * .6f, 34, 7.f, .07f, .7f, Gold, Red, 7.f, Ride * .5f); Dust(E.Pos, 10, 1.4f, Ride * .3f, Stone); }
			else if (N == "spark") Sparks(E.Pos, 16, 6.f, .06f, .35f, White, Gold, 6.f, Vec3());
			else if (N == "hit" || N == "blow") { Sparks(E.Pos, static_cast<int>(36 * V), 15.f, .12f * V, .55f, White, Gold, 3.f, Vec3()); Sparks(E.Pos, static_cast<int>(20 * V), 9.f, .10f * V, .7f, Cyan, Violet, 3.f, Vec3()); for (int i = 0; i < 3; ++i) Rings.push_back({ E.Pos, -.05f * static_cast<float>(i), .45f, (2.6f + 1.4f * static_cast<float>(i)) * V, i == 1 ? Cyan : i ? Orange : White, false }); }
			else if (N == "relic" || N == "beacon") { Sparks(E.Pos, static_cast<int>(40 * V), 6.f * V, .09f * V, 1.1f, Gold, Teal, -1.5f, N == "relic" ? Ride * .8f : Vec3()); for (int i = 0; i < 4; ++i) Rings.push_back({ E.Pos, -.12f * static_cast<float>(i), .9f, 4.f * V, i % 2 ? Teal : Gold, false }); }
		}

		// the torch: little tongues of fire that fall behind when she runs
		if (G.Now != State::Fallen || G.StateFor < .3f)
		{
			const Figure& H = G.Hero(); const Quat Q = H.Frame.Turn(); const Vec3 Head = H.Frame.Pos + Q.Rotate(H.Hold.Grip + H.Hold.Up * .44f), Way = Q.Rotate(H.Hold.Up); const float Big = .55f + .6f * G.Flame;
			for (FlameDebt += 30.f * Dt; FlameDebt >= 1.f; FlameDebt -= 1.f)
			{
				Bit B; B.P = Head + Vec3(Rng.Range(-.05f, .05f), Rng.Range(-.03f, .05f), Rng.Range(-.05f, .05f)) * Big; B.V = Ride * .93f + Way * 1.1f + Up * Rng.Range(.8f, 2.f) + Vec3(Rng.Range(-.3f, .3f), 0.f, Rng.Range(-.3f, .3f)); B.Life = Rng.Range(.16f, .36f) * (.7f + .5f * Big); B.Size = Rng.Range(.04f, .08f) * Big; B.Grow = -.05f * Big; B.Drag = .6f; B.bRide = true; B.A = Colour(1.f, .66f, .24f, .60f); B.B = Colour(1.f, .18f, .04f, 0.f); Bits.push_back(B);
				if (Rng.Value() < .34f) { Bit K; K.P = Head; K.bRide = true; K.V = Ride * .93f + Vec3(Rng.Range(-1.f, 1.f), Rng.Range(1.f, 2.6f), Rng.Range(-1.f, 1.f)); K.Life = Rng.Range(.5f, 1.1f); K.Size = .022f; K.Fall = -1.f; K.Drag = 1.4f; K.Stretch = .02f; K.A = Gold; K.B = Orange.WithAlpha(0.f); Bits.push_back(K); }
			}
		}
		// the last flame leaps from her torch into the beacon, and the beacon burns
		if (G.Now == State::Won && G.IsHome())
		{
			const Vec3 Bowl = G.World(0.f, 7.3f, Course::BeaconAt);
			if (G.StateFor < .62f)
			{
				const Figure& H = G.Hero(); const Vec3 From = H.Frame.Pos + H.Frame.Turn().Rotate(H.Hold.Grip + H.Hold.Up * .44f); const float K = Smooth01(G.StateFor / .6f);
				for (int i = 0; i < 7; ++i) { const float T = Clamp01(K - .02f * static_cast<float>(i)); Bit B; B.P = Lerp(From, Bowl, T) + Up * (4.f * 1.6f * T * (1.f - T)); B.V = Vec3(Rng.Range(-.5f, .5f), Rng.Range(0.f, 1.f), Rng.Range(-.5f, .5f)); B.Life = Rng.Range(.25f, .5f); B.Size = Rng.Range(.18f, .36f); B.Grow = -.2f; B.A = Colour(1.f, .78f, .36f, .8f); B.B = Colour(1.f, .2f, .04f, 0.f); Bits.push_back(B); }
			}
			else for (BeaconDebt += 120.f * Dt; BeaconDebt >= 1.f; BeaconDebt -= 1.f)
			{
				const float A = Rng.Range(0.f, 2.f * Pi), R = 2.7f * std::sqrt(Rng.Value()); Bit B; B.P = Bowl + Vec3(std::cos(A) * R, 0.f, std::sin(A) * R); B.V = Vec3(-std::cos(A) * R * .7f, Rng.Range(3.5f, 7.5f), -std::sin(A) * R * .7f); B.Life = Rng.Range(.55f, 1.05f); B.Size = Rng.Range(.8f, 1.5f); B.Grow = -.8f; B.Drag = .3f; B.A = Colour(1.f, .66f, .24f, .42f); B.B = Colour(1.f, .16f, .03f, 0.f); Bits.push_back(B);
				if (Rng.Value() < .3f) { Bit K; K.P = B.P + Up; K.V = Vec3(Rng.Range(-2.f, 2.f), Rng.Range(4.f, 9.f), Rng.Range(-2.f, 2.f)); K.Life = Rng.Range(1.2f, 2.4f); K.Size = .06f; K.Fall = -1.f; K.Drag = .6f; K.Stretch = .03f; K.A = Gold; K.B = Orange.WithAlpha(0.f); Bits.push_back(K); }
			}
		}
		if (G.IsSliding() && G.Now == State::Running) for (SlideDebt += 60.f * Dt; SlideDebt >= 1.f; SlideDebt -= 1.f) { Dust(Hero + F.Ahead * .4f, 1, .9f, Ride * .25f, Stone); if (Rng.Value() < .4f) Sparks(Hero + F.Ahead * .5f, 1, 3.f, .035f, .3f, Gold, Orange, 5.f, Ride * .4f); }
		int Side = 0; if (G.Now == State::Running && G.Motion().PushedOff(Side) && G.Y < .05f) Dust(Hero - F.Right * (.22f * static_cast<float>(Side)), 10, 1.15f, Ride * .15f, Stone);
		if (G.Now == State::Running) for (StreakDebt += 72.f * Dash * Dt; StreakDebt >= 1.f; StreakDebt -= 1.f)
		{	// streaks on the road, born at her feet and fanning out past the camera
			const float R = Rng.Range(-1.f, 1.f), H = Rng.Value(); Streak S; S.Age = 0.f; S.Life = .46f; S.S = G.S; S.Side = std::copysign(.35f + .65f * std::fabs(R), R); S.X = G.X.x + S.Side * .38f; S.Length = Rng.Range(.4f, 1.2f); S.Height = G.Y * .6f + .04f + .05f * Rng.Value() + (H > .7f ? .9f * Rng.Value() : 0.f); S.Hue = Rng.Index(4); S.bBolt = H < .40f; Streaks.push_back(S);
		}
		// white water where the necks break the surface
		for (const HydraHead& D : G.Boss.Heads) if (D.bShown && D.Bind <= 0.f) { WakeDebt += 24.f * Dt; while (WakeDebt >= 1.f) { WakeDebt -= 1.f; size_t i = 0; while (i + 2 < HydraJoints && D.At[i + 1].y < .2f) ++i; const Vec3 W = D.At[i]; Bit B; B.bGlow = false; const float A = Rng.Range(0.f, 2.f * Pi); B.P = Vec3(W.x + 1.5f * std::cos(A), .2f, W.z + 1.5f * std::sin(A)); B.V = Ride * .25f + Vec3(std::cos(A) * 1.2f, Rng.Range(.6f, 2.8f), std::sin(A) * 1.2f); B.Life = Rng.Range(.5f, .9f); B.Size = Rng.Range(.2f, .45f); B.Grow = .7f; B.Fall = 5.f; B.Drag = 1.2f; B.A = Foam.WithAlpha(.42f); B.B = Foam.WithAlpha(0.f); Bits.push_back(B); } }
		if (Bits.size() > 2600) Bits.erase(Bits.begin(), Bits.begin() + static_cast<std::ptrdiff_t>(Bits.size() - 2600));
	}

	Effects::Past Effects::PathAt(float Ago) const
	{
		const float T = Clock - Ago; if (Path.empty()) return { T, 0.f, 0.f, 0.f };
		for (size_t i = Path.size(); i-- > 1;) if (Path[i - 1].Time <= T) { const Past &A = Path[i - 1], &B = Path[i]; const float K = Clamp01((T - A.Time) / std::max(1e-5f, B.Time - A.Time)); return { T, Lerp(A.S, B.S, K), Lerp(A.X, B.X, K), Lerp(A.Y, B.Y, K) }; }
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

	/// A crackling bolt between two points: a wide soft glow with a thin white core, new shape many times a second.
	void Effects::Arc(std::vector<FxVertex>& O, const Vec3& Eye, const Vec3& A, const Vec3& B, float Wild, float Width, float Bright, const Colour& C, uint32_t Seed) const
	{
		constexpr int N = 8; std::vector<Vec3> P; std::vector<float> W, K, W2; Seed += static_cast<uint32_t>(Clock * 24.f) * 131u;
		for (int i = 0; i <= N; ++i) { const float T = static_cast<float>(i) / N, E = std::sin(Pi * T); const uint32_t H = Seed + static_cast<uint32_t>(i) * 7u; P.push_back(Lerp(A, B, T) + Vec3(Hash(H) - .5f, Hash(H + 1u) - .5f, Hash(H + 2u) - .5f) * (2.f * Wild * E)); W.push_back(Width); W2.push_back(Width * .3f); K.push_back(Bright * std::min(1.f, 4.f * std::min(T, 1.f - T) + .15f)); }
		Ribbon(O, Eye, P, W, K, C); Ribbon(O, Eye, P, W2, K, White);
	}

	void Effects::Sprite(std::vector<FxVertex>& O, const Vec3& X, const Vec3& Y, const Vec3& P, float S, const Colour& C, int Seed)
	{
		const float U0 = static_cast<float>(Seed) + .004f, U1 = static_cast<float>(Seed) + .996f; const FxVertex A{ P - X * S - Y * S, C, U0, 0.f }, B{ P + X * S - Y * S, C, U1, 0.f }, D{ P + X * S + Y * S, C, U1, 1.f }, E{ P - X * S + Y * S, C, U0, 1.f };
		for (const FxVertex& V : { A, B, D, A, D, E }) O.push_back(V);
	}

	/// One flame, standing on its foot and leaning to its tip. The material tears it into tongues.
	void Effects::Tongue(std::vector<FxVertex>& O, const Vec3& X, const Vec3& Foot, const Vec3& Tip, float Wide, float Bright, int Seed, const Colour& C) const
	{
		const float U0 = static_cast<float>(Seed) + .004f, U1 = static_cast<float>(Seed) + .996f; const Colour K = C.WithAlpha(Bright); const FxVertex A{ Foot - X * Wide, K, U0, 1.f }, B{ Foot + X * Wide, K, U1, 1.f }, D{ Tip + X * Wide, K, U1, 0.f }, E{ Tip - X * Wide, K, U0, 0.f };
		for (const FxVertex& V : { A, B, D, A, D, E }) O.push_back(V);
	}

	/// A standing fire: a tall flame between two lower ones, sparks that climb out of it, and the light round it. Needs no memory, so many braziers cost nothing between frames.
	void Effects::Fire(FxLayer& O, const Vec3& X, const Vec3& Y, const Vec3& At, float Size, float Bright, float Seed) const
	{
		const int N = static_cast<int>(Hash(static_cast<uint32_t>(Seed * 97.f) + 5u) * 5.f); const float Sway = .16f * std::sin(Clock * 2.3f + Seed) * Size; const float Show = std::min(1.f, Bright * 1.4f);
		Sprite(O.Glow, X, Y, At + Up * (Size * .9f), Size * 3.1f, Orange.WithAlpha(.17f * Bright));
		Tongue(O.Flame, X, At - X * (Size * .55f) - Up * (.10f * Size), At - X * (Size * .62f) + Up * (Size * 1.5f) + X * Sway, Size * .78f, Show, N + 1); Tongue(O.Flame, X, At + X * (Size * .55f) - Up * (.10f * Size), At + X * (Size * .66f) + Up * (Size * 1.7f) + X * Sway, Size * .78f, Show, N + 2);
		Tongue(O.Flame, X, At - Up * (.14f * Size), At + Up * (Size * 2.9f) + X * (Sway * 1.6f), Size * 1.25f, Show, N);
		for (int i = 0; i < 4; ++i) { const float T = Clock * .62f + Seed + static_cast<float>(i) * .25f, K = T - std::floor(T); const uint32_t H = static_cast<uint32_t>(i) * 31u + static_cast<uint32_t>(std::floor(T)) * 17u + static_cast<uint32_t>(Seed * 53.f); Sprite(O.Glow, X, Y, At + X * ((Hash(H) - .5f) * Size * 1.3f + .3f * Size * std::sin(T * 7.f)) + Up * (Size * (1.2f + 4.2f * K)), .035f * (1.f - .5f * K), Gold.WithAlpha(Bright * (1.f - K))); }
	}

	/// What makes the air alive: petals over the cliffs, spray and gulls by the sea, slow lights in the underworld, rain in the storm, mist on the water. Everything hangs in a box that travels with the eye, so nothing has to be remembered.
	void Effects::Life(const Game& G, FxLayer& O, const Vec3& X, const Vec3& Y, const Colour& Lit) const
	{
		const Vec3 Eye = G.Camera().Pos; const Mood M = G.Light(); const float S = G.S; const bool bDeep = G.bChosen && G.Branch == Road::Underworld; const float Deep = bDeep ? Smooth01((S - Course::ForkAt - 20.f) / 60.f) * (1.f - Smooth01((S - Course::MergeAt + 60.f) / 50.f)) : 0.f, Green = (1.f - Smooth01((S - Course::ForkAt) / 50.f)) + G.Dawn, Sea = (1.f - Deep) * Smooth01((S - Course::ForkAt - 20.f) / 60.f), Storm = M.Storm * (1.f - Deep) * (1.f - G.Dawn);
		auto Hang = [&](uint32_t i, const Vec3& Box, const Vec3& Drift, const Vec3& Mid) { auto W = [&](float H, float B, float D, float E) { const float Q = (H * B + D * Clock - E) / B; return (Q - std::floor(Q) - .5f) * B + E; }; return Vec3(W(Hash(i * 3u + 1u), Box.x, Drift.x, Mid.x), W(Hash(i * 3u + 2u), Box.y, Drift.y, Mid.y), W(Hash(i * 3u + 3u), Box.z, Drift.z, Mid.z)); };
		auto Soft = [&](const Vec3& P, float Half) { const float D = (P - Eye).Length(); return Clamp01((D - 1.5f) / 2.f) * Clamp01((Half - D) / (Half * .4f)); }; const Vec3 Mid = Eye + G.Under().Ahead * 13.f;
		if (Green > .02f) for (uint32_t i = 0; i < 70; ++i)
		{	// petals, turning over as they fall
			const float H = Hash(i + 900u), T = Clock * (1.6f + H * 2.f) + H * 40.f; const Vec3 P = Hang(i, { 34.f, 12.f, 34.f }, { -1.7f - H, -.55f - .5f * H, -.5f }, Mid) + Vec3(std::sin(T) * .35f, std::cos(T * .8f) * .15f, 0.f); const float A = Soft(P, 17.f) * std::min(1.f, Green); if (A < .02f) continue;
			const Colour C = Mul(i % 3 ? Colour(1.f, .62f, .74f) : Colour(1.f, .93f, .82f), Lit).WithAlpha(A); const Vec3 U = (X * std::cos(T) + Y * std::sin(T)) * (.05f + .03f * H), V = (Y * std::cos(T) - X * std::sin(T)) * ((.05f + .03f * H) * (.25f + .75f * std::fabs(std::sin(T * 1.3f))));
			const FxVertex a{ P - U, C, .5f, .5f }, b{ P + V * .6f, C, .5f, .5f }, c{ P + U, C, .5f, .5f }, d{ P - V * .6f, C, .5f, .5f }; for (const FxVertex& W : { a, b, c, a, c, d }) O.Dust.push_back(W);
		}
		if (Green + Sea > .02f && Storm < .6f) for (uint32_t i = 0; i < 46; ++i) { const float H = Hash(i + 1700u); const Vec3 P = Hang(i + 300u, { 30.f, 9.f, 30.f }, { -.4f, .12f, -.2f }, Mid); Sprite(O.Glow, X, Y, P, .016f + .016f * H, Colour(1.f, .90f, .62f, Soft(P, 15.f) * (.35f + .35f * std::sin(Clock * 2.f + H * 30.f)) * (1.f - Storm))); }       // pollen and salt with the sun in it
		if (Deep > .02f)
		{
			for (uint32_t i = 0; i < 90; ++i) { const float H = Hash(i + 2600u); const Vec3 P = Hang(i + 500u, { 30.f, 13.f, 36.f }, { .15f, .35f + .3f * H, 0.f }, Mid) + Vec3(std::sin(Clock * .7f + H * 50.f) * .6f, 0.f, 0.f); const float A = Soft(P, 17.f) * Deep * (.55f + .45f * std::sin(Clock * 1.7f + H * 60.f)); const Colour C = i % 4 ? Violet : Cyan; Sprite(O.Glow, X, Y, P, .025f + .03f * H, C.WithAlpha(A)); if (i % 5 == 0) Sprite(O.Glow, X, Y, P, .22f, C.WithAlpha(A * .22f)); }
			for (int i = 0; i < 9; ++i) { const float At = std::floor(S / 24.f) * 24.f + 24.f * static_cast<float>(i) - 4.f, Side = i % 2 ? 1.f : -1.f, A = Deep * Clamp01((At - S + 4.f) / 12.f) * Clamp01((190.f - (At - S)) / 60.f) * Clamp01((At - Course::ForkAt - 60.f) / 30.f) * Clamp01((Course::MergeAt - 50.f - At) / 30.f); if (A < .02f) continue; const Spot Q = Course::Where(At, G.Branch); const float K = Side * (3.f + 5.f * Hash(static_cast<uint32_t>(At)));
				Ribbon(O.Glow, Eye, { Q.Local(K, 0.f), Q.Local(K - 2.5f, 9.f), Q.Local(K - 6.f, 24.f) }, { 2.6f, 2.2f, 1.4f }, { 0.f, .050f * A, .11f * A }, Colour(.66f, .70f, 1.f)); }                                // pale light that falls through the cracks above
		}
		if (Sea + Green > .1f && Storm < .8f) for (uint32_t i = 0; i < 13; ++i)
		{	// gulls, far off, beating and gliding in turn
			const float H = Hash(i + 4000u), T = Clock * (.10f + .05f * H) + H * 20.f, R = 16.f + 26.f * H; const Spot Q = Course::Where(std::floor(S / 180.f) * 180.f + 90.f + 60.f * static_cast<float>(i % 4) + 30.f, G.Branch); const Vec3 P = Q.Local(-34.f - 20.f * H + R * std::cos(T), 15.f + 15.f * H + 2.f * std::sin(T * 3.f), R * std::sin(T)), Way = Q.Right * -std::sin(T) + Q.Ahead * std::cos(T), Out = Unit(Cross(Up, Way));
			const float Beat = std::sin(Clock * 7.f + H * 9.f) * Clamp01(.5f + std::sin(Clock * .6f + H * 12.f)) * .55f + .12f, D = (P - Eye).Length(), A = Clamp01((D - 14.f) / 10.f) * Clamp01((230.f - D) / 60.f) * (1.f - Storm); if (A < .02f) continue;
			for (float s : { -1.f, 1.f }) { const Vec3 El = P + Out * (.75f * s) + Up * (.75f * Beat + .12f), Ti = El + Out * (.85f * s) + Up * (.45f * Beat - .18f) - Way * .28f; const Colour C0 = Mul(Colour(.98f, .97f, .95f), Lit).WithAlpha(A), C1 = Mul(Colour(.42f, .44f, .50f), Lit).WithAlpha(A); const FxVertex a{ P + Way * .24f, C0, .5f, .5f }, b{ P - Way * .28f, C0, .5f, .5f }, c{ El - Way * .20f, C0, .5f, .5f }, d{ El + Way * .16f, C0, .5f, .5f }, e{ Ti, C1, .5f, .5f }; for (const FxVertex& W : { a, b, c, a, c, d, d, c, e }) O.Dust.push_back(W); }
			const Colour Cb = Mul(Colour(.95f, .94f, .92f), Lit).WithAlpha(A); const FxVertex h{ P + Way * .55f, Cb, .5f, .5f }, l{ P - Out * .10f, Cb, .5f, .5f }, r{ P + Out * .10f, Cb, .5f, .5f }, t{ P - Way * .55f, Cb, .5f, .5f }; for (const FxVertex& W : { h, l, r, l, r, t }) O.Dust.push_back(W);
		}
		if (Storm > .05f)
		{
			const Vec3 Fall(-2.4f, -24.f, -3.f); for (uint32_t i = 0; i < 150; ++i) { const Vec3 P = Hang(i + 7000u, { 22.f, 12.f, 26.f }, Fall * (.85f + .3f * Hash(i + 7700u)), Mid); const float A = Soft(P, 14.f) * Storm; if (A < .03f) continue; Ribbon(O.Glow, Eye, { P, P - Fall * .034f }, { .006f, .006f }, { .30f * A, .04f * A }, Colour(.70f, .86f, 1.f)); }
		}
		for (int i = 0; i < 16; ++i)
		{	// mist lying on the water on both sides
			const float At = std::floor(S / 26.f) * 26.f + 26.f * static_cast<float>(i / 2) + 30.f, Side = i % 2 ? 1.f : -1.f, D = At - S, A = Sea * Clamp01((D - 14.f) / 30.f) * Clamp01((220.f - D) / 70.f); if (A < .02f || At > Course::BeaconAt - 40.f) continue; const uint32_t H = static_cast<uint32_t>(At) * 7u + static_cast<uint32_t>(i % 2); const Spot Q = Course::Where(At, G.Branch); Vec3 P = Q.Local(Side * (26.f + 26.f * Hash(H)) + 3.f * std::sin(Clock * .2f + static_cast<float>(H)), 0.f); P.y = 1.6f; Sprite(O.Dust, X * 2.6f, Y * .5f, P, 8.f + 5.f * Hash(H + 1u), Mul(Lerp(White, M.Haze, .5f), Lit).WithAlpha(.20f * A));
		}
	}

	void Effects::Lane(const Game& G, std::vector<FxVertex>& O, float From, float To, float X, float Wide, const Colour& C) const
	{
		const float Step = 2.f; for (float s = From; s < To; s += Step)
		{
			auto A = [&](float q) { return C.a * Clamp01((q - From) / 4.f + .25f) * Clamp01((To - q) / 7.f); }; const Spot P = Course::Where(s, G.Branch), Q = Course::Where(std::min(To, s + Step), G.Branch); const Colour C0 = C.WithAlpha(A(s)), C1 = C.WithAlpha(A(s + Step));
			const FxVertex a{ P.Local(X - Wide, .07f), C0, 0.f, .5f }, b{ P.Local(X + Wide, .07f), C0, 1.f, .5f }, c{ Q.Local(X + Wide, .07f), C1, 1.f, .5f }, d{ Q.Local(X - Wide, .07f), C1, 0.f, .5f }; for (const FxVertex& V : { a, b, c, a, c, d }) O.push_back(V);
		}
	}

	void Effects::Build(const Game& G, FxLayer& Out) const
	{
		Out.Glow.clear(); Out.Dust.clear(); Out.Flame.clear();
		const CameraView& Cam = G.Camera(); Vec3 X, Y, Z; Cam.Axes(X, Y, Z); const Vec3 Eye = Cam.Pos; const Mood M = G.Light(); const Spot F = G.Under();
		const Colour Lit(Clamp01(M.Sun.r * M.SunPower * .62f + M.Ambient.r * .42f), Clamp01(M.Sun.g * M.SunPower * .62f + M.Ambient.g * .42f), Clamp01(M.Sun.b * M.SunPower * .62f + M.Ambient.b * .42f));
		// soft shade where things touch the ground
		const Vec3 Ex(1.f, 0.f, 0.f); auto Shade = [&](const Spot& At, float x, float y, float Wide, float Deep, float Dark) { if (Dark > .01f) Sprite(Out.Dust, At.Right * Wide, At.Ahead * Deep, At.Local(x, y + .085f), 1.f, Colour(.02f, .015f, .05f, Dark)); };
		{
			const float High = Clamp01(1.f - G.Y / 2.6f); Shade(F, G.X.x, 0.f, .62f * (1.3f - .3f * High), .50f * (1.3f - .3f * High), .62f * High * High); Shade(F, G.X.x, 0.f, .34f, .28f, .40f * High * High);
			const Vec3 Gr = G.Griffin().Pos, To = Gr - F.Pos; const float Gx = Dot(To, F.Right), Gz = Dot(To, F.Ahead), Gh = Gr.y - F.Pos.y; if (std::fabs(Gz) < 12.f && std::fabs(Gx) < 4.2f) Shade(Course::Where(G.S + Gz, G.Branch), Gx, 0.f, .62f, .45f, .34f * Clamp01(1.f - Gh / 4.5f));
			for (const Item& I : G.Items) { const float D = I.S - G.S; if (!G.IsShown(I) || I.bBroken || D < -6.f || D > 110.f) continue; const float Far = Clamp01((110.f - D) / 30.f); if (!IsObstacle(I.What)) { Shade(G.SpotOf(I), I.X, 0.f, .42f, .36f, .36f * Far); continue; } const float Wide = I.What == Kind::Block ? 1.35f : 4.5f; Shade(G.SpotOf(I), I.X, 0.f, Wide, I.What == Kind::Low ? .95f : 1.15f, (I.What == Kind::High ? .34f : .70f) * Far); }
		}
		for (const Bit& B : Bits)
		{
			const float K = B.Age / B.Life, Near = Clamp01(((B.P - Eye).Length() - 1.2f) / 2.f); Colour C = Lerp(B.A, B.B, K); C.a *= Near;
			if (B.Stretch > 0.f) { const Vec3 Tail = B.P - B.V * B.Stretch; Ribbon(Out.Glow, Eye, { Tail, Lerp(Tail, B.P, .6f), B.P }, { B.Size * .15f, B.Size * .6f, B.Size * .4f }, { 0.f, C.a, C.a }, C); }
			else Sprite(B.bGlow ? Out.Glow : Out.Dust, X, Y, B.P, std::max(.01f, B.Size + B.Grow * std::sqrt(K)), B.bGlow ? C : Mul(C.WithAlpha(std::min(1.f, C.a * 1.9f)), Lit), B.bGlow ? 0 : 1 + static_cast<int>(static_cast<uint32_t>(B.Life * 9973.f) % 7u));
		}
		Life(G, Out, X, Y, Lit);
		for (const Ring& R : Rings)
		{
			if (R.Age < 0.f) continue; const float K = R.Age / R.Life, Rad = R.Size * (1.f - (1.f - K) * (1.f - K)); const Vec3 A = R.bFlat ? Vec3(1.f, 0.f, 0.f) : X, B = R.bFlat ? Vec3(0.f, 0.f, 1.f) : Y; std::vector<Vec3> P; std::vector<float> W, Br;
			for (int i = 0; i <= 28; ++i) { const float An = 2.f * Pi * static_cast<float>(i) / 28.f; P.push_back(R.P + A * (std::cos(An) * Rad) + B * (std::sin(An) * Rad)); W.push_back(R.bFlat ? R.Size * .10f * (1.f - K) + .02f : R.Size * (1.f - K) * (.014f + .026f * std::pow(std::fabs(std::sin(An * 1.5f + R.Size * 2.3f)), 3.f)) + .008f); Br.push_back(R.C.a * (1.f - K)); }
			Ribbon(R.bFlat ? Out.Dust : Out.Glow, Eye, P, W, Br, R.bFlat ? Mul(R.C, Lit) : R.C); if (R.bFlat) continue;
			for (int i = 0; i < 18; ++i)
			{	// a star of brush strokes flying out of the blow, long and short, thick in the middle and sharp at both ends
				const float H0 = std::fabs(std::sin(static_cast<float>(i) * 12.9898f + R.Size * 7.1f)), H1 = std::fabs(std::sin(static_cast<float>(i) * 78.233f + R.Size * 3.3f)), An = 2.f * Pi * (static_cast<float>(i) + .7f * H0) / 18.f, In = Rad * (.62f + .5f * K), Far = In + R.Size * (.16f + .42f * H1 * H1) * (1.f - K); const Vec3 D = A * std::cos(An) + B * std::sin(An);
				Ribbon(Out.Glow, Eye, { R.P + D * In, R.P + D * Lerp(In, Far, .35f), R.P + D * Far }, { .004f, R.Size * (.010f + .016f * H0) * (1.f - K), .002f }, { R.C.a * (1.f - K), R.C.a * (1.f - K * K), 0.f }, R.C);
			}
		}

		// her torch: a steady heart inside the moving tongues, and a soft halo
		const Figure& H = G.Hero(); const Quat Q = H.Frame.Turn(); const Vec3 Head = H.Frame.Pos + Q.Rotate(H.Hold.Grip + H.Hold.Up * .46f); const float Big = (.5f + .65f * G.Flame) * (G.Now == State::Fallen ? Clamp01(1.f - G.StateFor * 2.5f) : G.Now == State::Title ? .62f : G.S < 12.f && G.Now == State::Running ? .62f + .38f * Smooth01(G.StateFor / 1.5f) : 1.f), Flick = 1.f + .08f * std::sin(Clock * 31.f) + .06f * std::sin(Clock * 47.f);
		if (Big > .01f)
		{	// three flames that share one foot; they lean back when she runs and away from where she leaps
			const float Fast = Clamp01(G.Speed() / 16.f) * (G.Now == State::Running ? 1.f : 0.f); const Vec3 Lean = Up * (.92f * Big) - F.Ahead * (.30f * Fast * Big) - X * Clamp(G.X.v * .030f, -.34f, .34f), Foot = Head - Up * (.075f * Big), L = X * (.085f * Big);
			Sprite(Out.Glow, X, Y, Head + Up * .16f, .78f * Big * Flick, Orange.WithAlpha(.15f)); Sprite(Out.Glow, X, Y, Head + Up * .16f, 2.3f * Big, Orange.WithAlpha(.075f));
			Tongue(Out.Flame, X, Foot - L, Foot - L * 1.9f + Lean * .58f, .17f * Big, 1.f, 3); Tongue(Out.Flame, X, Foot + L, Foot + L * 2.1f + Lean * .66f, .17f * Big, 1.f, 5); Tongue(Out.Flame, X, Foot, Foot + Lean * Flick, .30f * Big, 1.f, 1);
		}

		for (const Brazier& B : G.Braziers)
		{
			if (B.Lit <= 0.f || std::fabs(B.S - G.S) > 120.f || (B.On != G.Here() && B.On != Course::At(B.S, G.Branch))) continue; const Vec3 At = Course::On(B.On, B.S - Course::StartOf(B.On)).Local(B.X, 1.62f); if (Dot(At - Eye, Z) < .5f) continue; Shade(Course::On(B.On, B.S - Course::StartOf(B.On)), B.X, 0.f, .95f, .95f, .5f); Fire(Out, X, Y, At, .46f * Smooth01(B.Lit), 1.f, B.S * .37f + B.X);
		}
		for (const Item& I : G.Items)
		{
			if (!G.IsShown(I) || I.bBroken || IsObstacle(I.What)) continue; const float D = I.S - G.S; if (D < -4.f || D > 130.f) continue; const Vec3 P = G.SpotOf(I).Local(I.X, I.Y + .06f * std::sin(Clock * 3.f + I.S)); const float Pulse = .85f + .15f * std::sin(Clock * 6.f + I.S), Far = Clamp01((130.f - D) / 40.f);
			if (I.What == Kind::Ember)
			{	// a little flame of its own with a dark edge, so that it shows on pale stone as well as in the dark
				const int N = static_cast<int>(I.Id % 6u); const Vec3 Foot = P - Up * .30f; Sprite(Out.Dust, X, Y * 1.15f, P + Up * .04f, .50f, Colour(.26f, .03f, .02f, .55f * Far)); Sprite(Out.Glow, X, Y, P, .85f * Pulse, Orange.WithAlpha(.24f * Far));
				Tongue(Out.Flame, X, Foot, P + Up * (.62f + .05f * std::sin(Clock * 9.f + I.S)), .36f, Far, N); Sprite(Out.Glow, X, Y, P - Up * .14f, .13f * Pulse, Colour(1.f, .90f, .60f, .9f * Far)); for (int i = 0; i < 2; ++i) { const float A = Clock * 3.1f + I.S + static_cast<float>(i) * Pi; Sprite(Out.Glow, X, Y, P + X * (std::cos(A) * .36f) + Y * (std::sin(A * .7f) * .24f), .030f, Gold.WithAlpha(.9f * Far)); }
			}
			else
			{
				const bool bBolt = I.What == Kind::Bolt; const Colour C = bBolt ? Cyan : Teal; Sprite(Out.Glow, X, Y, P, 1.5f * Pulse, C.WithAlpha(.38f * Far)); Sprite(Out.Glow, X, Y, P, .6f, White.WithAlpha(.30f * Far));
				for (int i = 0; i < 4; ++i) { const float A = Clock * 2.1f + static_cast<float>(i) * Pi * .5f; const Vec3 E = P + X * (std::cos(A) * .95f) + Y * (std::sin(A) * .95f); if (bBolt) Arc(Out.Glow, Eye, P, E, .22f, .05f, .9f * Far, C, I.Id * 17u + static_cast<uint32_t>(i) * 101u); else Sprite(Out.Glow, X, Y, E, .10f, Gold.WithAlpha(.9f * Far)); }
				Ribbon(Out.Glow, Eye, { P + Up * -1.f, P + Up * 3.f, P + Up * 9.f }, { .5f, .45f, .2f }, { .32f * Far, .20f * Far, 0.f }, C);
			}
		}

		// two pillars of light that mark the two roads
		if (const float K = G.ForkShown(); K > 0.f) for (int s = 0; s < 2; ++s) { const Road R = s ? Road::Underworld : Road::Ocean; const Colour C = s ? Violet : Teal; const float On = (G.ForkLean() == (s ? 1 : -1) ? 1.f : .55f) * K; for (int i = 0; i < 3; ++i) { const Spot P = Course::On(R, 26.f + 13.f * static_cast<float>(i)); for (float e : { -4.9f, 4.9f }) { const Vec3 B = P.Local(e, 0.f); Ribbon(Out.Glow, Eye, { B, B + Up * 5.f, B + Up * 15.f }, { .5f, .42f, .2f }, { .75f * On, .45f * On, 0.f }, C); } } }

		// what the Hydra is about to do
		const Hydra& B = G.Boss;
		if (B.Warn.bOn) { const float Beat = .55f + .45f * std::sin(Clock * (9.f + 12.f * B.Warn.Heat)); for (int l = -1; l <= 1; ++l) { const bool bBad = B.Warn.Lane[l + 1]; if (!bBad && !(B.Warn.Lane[0] && B.Warn.Lane[2]) && !(B.Warn.Lane[1] && (B.Warn.Lane[0] || B.Warn.Lane[2]))) continue; const float Lx = static_cast<float>(l) * Course::LaneWidth; const Colour C = bBad ? Red.WithAlpha((.35f + .5f * B.Warn.Heat) * (.65f + .35f * Beat)) : Gold.WithAlpha(.55f); Lane(G, Out.Glow, G.S - 2.5f, G.S + 20.f, Lx, 1.28f, C); for (int i = 0; i < 4; ++i) { const float T = Clock * (bBad ? -.9f : .9f) + static_cast<float>(i) * .25f, K = T - std::floor(T); const Spot P = Course::Where(G.S + 2.f + 15.f * K, G.Branch); const float A = std::sin(Pi * K), D = bBad ? -1.f : 1.f; Ribbon(Out.Glow, Eye + Up * 60.f, { P.Local(Lx - .7f, .1f, -.5f * D), P.Local(Lx, .1f, .5f * D), P.Local(Lx + .7f, .1f, -.5f * D) }, { .12f, .15f, .12f }, { A, A, A }, bBad ? Orange : White); } } }
		if (B.Fire.bOn)
		{
			const Spot P = Course::Where(B.Fire.S, G.Branch); const float In = Smooth01(B.Fire.Age * 5.f), Base = B.Fire.bHigh ? 1.55f : .05f, S = B.Fire.bHigh ? .80f : .66f;
			for (int i = 0; i < 12; ++i) { const float U = static_cast<float>(i) / 11.f; Fire(Out, X, Y, P.Local((U * 2.f - 1.f) * 4.2f, Base + .1f * std::sin(Clock * 13.f + U * 9.f)), S, In, U * 5.3f); if (B.Fire.bHigh) Sprite(Out.Glow, X, Y, P.Local((U * 2.f - 1.f) * 4.2f, 2.5f), .7f, Orange.WithAlpha(.5f * In)); }
			Lane(G, Out.Glow, B.Fire.S - 7.f, B.Fire.S + 2.f, 0.f, 4.3f, Orange.WithAlpha(.5f * In));
		}
		for (const HydraHead& D : B.Heads) if (D.bShown && D.Glow > .03f) { const Quat T = D.Turn[HydraJoints - 2]; const Vec3 J = D.At[HydraJoints - 1], Mouth = J + T.Rotate(Vec3(0.f, -.1f, 1.3f)); Sprite(Out.Glow, X, Y, Mouth, .9f + 1.3f * D.Glow, Orange.WithAlpha(.6f * D.Glow)); if (D.Glow > .55f) for (int i = 0; i < 9; ++i) { const float A = Clock * 3.f + static_cast<float>(i) / 9.f, K = A - std::floor(A); Sprite(Out.Glow, X, Y, Mouth + T.Rotate(Vec3(.5f * std::sin(static_cast<float>(i) * 7.f + Clock * 9.f) * K, -.2f * K, 7.f * K)), .35f + 1.5f * K, Lerp(Colour(1.f, .8f, .4f), Red, K).WithAlpha(D.Glow * .8f * (1.f - K))); } }

		// ---- lightning dash ----
		const float Dash = G.Dash; constexpr int N = 7;
		for (const Streak& S : Streaks)
		{
			const float A = S.Age / S.Life, Fade = std::min(1.f, A * 6.f) * std::sqrt(1.f - A); std::vector<Vec3> P; std::vector<float> W, Br;
			for (int i = 0; i < N; ++i) { const float K = static_cast<float>(i) / (N - 1), D = A + K * S.Length * .25f; float Xa = S.X + S.Side * 2.1f * D; if (S.bBolt && i > 0 && i < N - 1) Xa += i % 2 ? .13f : -.13f; P.push_back(G.World(Xa, S.Height, G.S - .35f - 5.f * D)); W.push_back(S.bBolt ? .022f * (1.f - std::fabs(K * 2.f - 1.f) * .7f) + .005f : .034f * std::sin(Pi * std::min(1.f, K * .85f + .1f)) + .002f); Br.push_back(Fade); }
			Ribbon(Out.Glow, Eye, P, W, Br, Hue(S.Hue));
		}
		if (Dash <= .02f) return;
		const struct { float X, Y, Wide; const Colour& C; } Lines[6] = { { -.42f, 1.15f, .030f, Cyan }, { .44f, 1.2f, .030f, Gold }, { -.30f, .30f, .024f, White }, { .32f, .26f, .024f, Cyan }, { -.14f, .75f, .020f, Violet }, { .16f, .80f, .020f, Cyan } };
		for (int j = 0; j < 6; ++j)
		{	// ribbons that follow the way her body went
			std::vector<Vec3> P; std::vector<float> W, Br;
			for (int i = 0; i < 26; ++i) { const float K = static_cast<float>(i) / 25.f, R = 1.f - K, Lag = R * .34f; const Past T = PathAt(Lag); const float When = Clock - Lag, J = static_cast<float>(j); P.push_back(G.World(T.X + Lines[j].X * (1.f + .9f * R) + .07f * std::sin(When * 19.f + J * 2.1f) * R, T.Y + Lines[j].Y * (1.f - .25f * R) + .06f * std::sin(When * 23.f + J), std::min(T.S, G.S) - .3f)); W.push_back(Lines[j].Wide * std::sin(Pi * std::min(1.f, .06f + K * .80f)) + .001f); Br.push_back(.95f * K * std::min(1.f, Dash * 1.4f)); }
			Ribbon(Out.Glow, Eye, P, W, Br, Lines[j].C);
		}
		for (uint32_t i = 0; i < 6; ++i)
		{	// sparks jumping from her body to the road
			const uint32_t Tick_ = static_cast<uint32_t>(Clock * 11.f) + i * 977u; if (Hash(Tick_) > .62f) continue; const size_t J[6] = { HandL, FootL, FootR, Chest, HandR, ShinL }; const Vec3 From = H.Frame.Pos + Q.Rotate(H.Body.At[J[i]]); const float Sx = (Hash(Tick_ + 3u) - .5f) * 3.4f; Arc(Out.Glow, Eye, From, F.Local(G.X.x + Sx, i == 3 ? 2.2f : .05f, (Hash(Tick_ + 5u) - .6f) * 2.2f), .16f, .045f, .9f * Dash, Cyan, Tick_);
		}
		Sprite(Out.Glow, X, Y, F.Local(G.X.x, G.Y + 1.f), 1.5f, Cyan.WithAlpha(.16f * Dash));
	}
}
