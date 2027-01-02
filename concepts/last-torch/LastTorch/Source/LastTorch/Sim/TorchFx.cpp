#include "TorchFx.h"
#include <algorithm>

namespace Torch
{
	namespace
	{
		constexpr float Pi = 3.14159265f; const Vec3 Up(0.f, 1.f, 0.f);
		const Colour Cyan(.22f, .86f, 1.f), Gold(1.f, .80f, .28f), Violet(.66f, .38f, 1.f), White(1.f, 1.f, 1.f), Orange(1.f, .46f, .10f), Red(1.f, .14f, .07f), Stone(.80f, .74f, .66f), Foam(.90f, .98f, 1.f), Teal(.10f, .95f, .85f), Venom(.20f, 1.f, .42f);
		const Colour& Hue(int i) { return i % 4 == 0 ? Cyan : i % 4 == 1 ? Gold : i % 4 == 2 ? White : Violet; }
		float Hash(uint32_t N) { N = (N ^ 61u) ^ (N >> 16); N *= 9u; N ^= N >> 4; N *= 0x27d4eb2du; N ^= N >> 15; return static_cast<float>(N & 0xFFFFFFu) / 16777216.f; }
		Colour Mul(const Colour& A, const Colour& B) { return { A.r * B.r, A.g * B.g, A.b * B.b, A.a }; }
	}

	void Effects::Reset() { Path.clear(); Bits.clear(); Streaks.clear(); Rings.clear(); Rocks.clear(); Strikes.clear(); StreakDebt = FlameDebt = SlideDebt = WakeDebt = BeaconDebt = 0.f; }

	void Effects::Throw(const Vec3& At, int Count, const Vec3& Drift, float Wide, float High, float Big)
	{
		for (int i = 0; i < Count && static_cast<int>(Rocks.size()) < MostRocks; ++i)
		{
			const float A = Rng.Range(0.f, 2.f * Pi), Q = Rng.Range(1.5f, Wide); Rock R; R.P = At + Vec3(std::cos(A), .2f, std::sin(A)) * Rng.Range(.1f, .9f); R.V = Drift * Rng.Range(.35f, 1.f) + Vec3(std::cos(A) * Q, Rng.Range(High * .35f, High), std::sin(A) * Q);
			R.Spin = Vec3(Rng.Range(-9.f, 9.f), Rng.Range(-9.f, 9.f), Rng.Range(0.f, 6.f)); R.Age = 0.f; R.Life = Rng.Range(.8f, 1.5f); R.Size = Rng.Range(.07f, Big) * (i % 5 ? .7f : 1.35f);
			for (bool bUsed = true; bUsed;) { NextRock = (NextRock + 1) % (MostRocks * 3); R.Key = NextRock; bUsed = std::any_of(Rocks.begin(), Rocks.end(), [&R](const Rock& O) { return O.Key == R.Key; }); }
			Rocks.push_back(R);
		}
	}

	void Effects::Props(std::vector<Prop>& Out) const
	{
		static const char* const Kinds[] = { "SM_Chunk0", "SM_Chunk1", "SM_Chunk2" };
		for (const Rock& R : Rocks) Out.push_back({ 1000 + R.Key, Kinds[R.Key % 3], R.P, Quat::Axis(Vec3(1.f, 0.f, 0.f), R.Spin.x * R.Age) * Quat::Axis(Vec3(0.f, 0.f, 1.f), R.Spin.y * R.Age + R.Spin.z), std::max(.02f, R.Size * 4.6f * Clamp01((R.Life - R.Age) * 5.f)) });
	}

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
		for (int i = 0; i < 3; ++i) Rings.push_back({ Vec3(At.x, At.y + .18f, At.z), -.12f * static_cast<float>(i), 1.1f, 7.f * std::min(2.f, Big), Foam.WithAlpha(.75f), true });
	}

	void Effects::Tick(const Game& G, const std::vector<Event>& Events, float Real)
	{
		if (G.Now == State::Running && G.StateFor < .05f) Reset();
		const float Dt = G.Now == State::Paused ? 0.f : std::min(.1f, Real) * (G.Now == State::Running && !G.IsAsking() ? G.TimeScale() : 1.f); const float Going = G.IsAsking() ? G.TimeScale() : G.Ready > 0.f ? 0.f : 1.f; if (Dt <= 0.f) return;
		Clock += Dt; const Spot F = G.Under(); const Vec3 Hero = F.Local(G.X.x, G.Y), Ride = F.Ahead * G.Speed(); const float Dash = G.Dash;
		Path.push_back({ Clock, G.S, G.X.x, G.Y }); while (Path.size() > 2 && Path[1].Time < Clock - .5f) Path.erase(Path.begin());
		for (Bit& B : Bits) { B.Age += Dt; B.V.y -= B.Fall * Dt; B.V = B.V * std::exp(-B.Drag * Dt); B.P = B.P + B.V * Dt; if (B.bRide) B.P = B.P - Ride * (.93f * (1.f - Going) * Dt); }
		for (Streak& S : Streaks) S.Age += Dt; for (Ring& R : Rings) R.Age += Dt; for (Strike& S : Strikes) S.Age += Dt;
		for (Rock& R : Rocks) { R.Age += Dt; R.V.y -= 22.f * Dt; R.P = R.P + R.V * Dt; if (R.P.y < Hero.y - G.Y + .1f && R.V.y < 0.f && std::fabs(Dot(R.P - F.Pos, F.Right)) < Course::HalfRoad) { R.P.y = Hero.y - G.Y + .1f; R.V = Vec3(R.V.x * .6f, -R.V.y * .35f, R.V.z * .6f); } }
		const auto Old = [](const auto& P) { return P.Age >= P.Life; };
		Bits.erase(std::remove_if(Bits.begin(), Bits.end(), Old), Bits.end()); Streaks.erase(std::remove_if(Streaks.begin(), Streaks.end(), Old), Streaks.end()); Rings.erase(std::remove_if(Rings.begin(), Rings.end(), Old), Rings.end()); Rocks.erase(std::remove_if(Rocks.begin(), Rocks.end(), Old), Rocks.end()); Strikes.erase(std::remove_if(Strikes.begin(), Strikes.end(), Old), Strikes.end());

		for (const Event& E : Events)
		{
			if (E.Type != EventType::Burst) continue; const std::string& N = E.Text; const float V = E.Value;
			if (N == "ember") { Sparks(E.Pos, 12, 3.6f, .05f, .42f, White, Gold, -2.f, Ride * .80f); Sparks(E.Pos, 7, 2.f, .045f, .75f, Gold, Orange, -5.f, Ride * .9f + Up * 1.5f); Rings.push_back({ E.Pos, 0.f, .26f, .95f, Gold.WithAlpha(.75f), false, false }); Bits.push_back([&] { Bit B; B.P = E.Pos; B.V = Ride; B.bRide = true; B.Life = .16f; B.Size = .22f; B.Grow = .5f; B.A = Gold.WithAlpha(.9f); B.B = Orange.WithAlpha(0.f); return B; }()); }
			else if (N == "step") Dust(E.Pos, V > .8f ? 4 : 2, .5f * V + .2f, F.Ahead * -1.f, Stone);
			else if (N == "land") { Dust(E.Pos, static_cast<int>(16 * V), 1.3f * V, Ride * .2f, Stone); Rings.push_back({ E.Pos + Up * .05f, 0.f, .4f, 1.9f * V, Gold.WithAlpha(.4f), true }); }
			else if (N == "break") { Dust(E.Pos, G.IsDashing() ? 7 : 14, 1.7f * V, Ride * .5f, Stone); Sparks(E.Pos, 26, 10.f * V, .08f, .5f, G.IsDashing() ? White : Gold, G.IsDashing() ? Cyan : Orange, 9.f, Ride * .6f); if (G.IsDashing()) Rings.push_back({ E.Pos, 0.f, .35f, 3.2f, Cyan.WithAlpha(.9f), false }); }
			else if (N == "crash") { Dust(E.Pos, 34, 2.6f * V, Vec3(), Stone); Sparks(E.Pos, 30, 11.f, .09f, .6f, Gold, Orange, 14.f, Vec3()); Rings.push_back({ E.Pos + Up * .1f, 0.f, .6f, 5.f * V, Stone.WithAlpha(.55f), true }); }
			else if (N == "splash") Splash(E.Pos, V);
			else if (N == "geyser")
			{	// a wall of water going straight up, with the heavy drops falling out of it
				Splash(E.Pos, V); for (int i = 0; i < static_cast<int>(70 * V); ++i) { const float A = Rng.Range(0.f, 2.f * Pi), Q = Rng.Range(0.f, 1.7f) * std::sqrt(V); Bit B; B.bGlow = false; B.P = E.Pos + Vec3(std::cos(A) * Q, Rng.Range(0.f, 1.5f), std::sin(A) * Q); B.V = Vec3(std::cos(A) * 2.6f, Rng.Range(11.f, 27.f) * std::sqrt(V * .5f), std::sin(A) * 2.6f); B.Life = Rng.Range(.9f, 2.1f); B.Size = Rng.Range(.22f, .75f) * std::sqrt(V); B.Grow = Rng.Range(.8f, 2.2f); B.Fall = 16.f; B.Drag = .35f; B.A = Foam.WithAlpha(Rng.Range(.30f, .66f)); B.B = Foam.WithAlpha(0.f); Bits.push_back(B); }
				Sparks(E.Pos + Up * 2.f, static_cast<int>(26 * V), 15.f, .06f, 1.1f, White, Cyan, 15.f, Up * 9.f);
			}
			else if (N == "roar") { for (int i = 0; i < 2; ++i) Rings.push_back({ E.Pos, -.16f * static_cast<float>(i), .7f, 4.2f * V, White.WithAlpha(.28f), false, false }); Sparks(E.Pos, static_cast<int>(22 * V), 13.f, .05f, .7f, White, Foam, 12.f, F.Ahead * -12.f); }
			else if (N == "shatter" || N == "strike")
			{
				const bool bBolt = N == "strike"; Throw(E.Pos, static_cast<int>((bBolt ? 15 : 11) * V), Ride, bBolt ? 8.5f : 6.5f, bBolt ? 15.f : 11.5f, .30f * std::sqrt(V));
				if (bBolt) { const float Near = G.S + Dot(E.Pos - F.Pos, F.Ahead); Strikes.push_back({ E.Pos + Vec3(Rng.Range(-7.f, 7.f), 52.f, 0.f) + F.Ahead * Rng.Range(10.f, 26.f), E.Pos, 0.f, .85f, Cyan, static_cast<uint32_t>(Rng.Next()), 1.f, false, Course::Where(Near, G.Branch).Right, Unit(Course::Where(Near + 3.f, G.Branch).Pos - Course::Where(Near - 3.f, G.Branch).Pos) });
					Sparks(E.Pos + Up * .3f, 46, 15.f, .09f, .7f, White, Cyan, 11.f, Ride * .4f); Sparks(E.Pos + Up * .2f, 40, 9.f, .07f, 1.3f, Gold, Red, 12.f, Ride * .35f + Up * 5.f);                 // white fire first, then glowing stone that falls slowly
					Rings.push_back({ E.Pos + Up * .1f, 0.f, .55f, 8.5f, Foam.WithAlpha(.9f), true }); Rings.push_back({ E.Pos + Up * .1f, -.05f, .5f, 5.f, White.WithAlpha(.8f), true });
					Dust(E.Pos, 9, 1.8f, Vec3(), Colour(.20f, .18f, .25f)); Dust(E.Pos + Up * .6f, 9, 1.5f, Up * 4.5f, Colour(.12f, .11f, .17f)); }      // dark smoke: pale dust in this much light turns into one white ball and hides the bolt
			}
			else if (N == "far") Strikes.push_back({ E.Pos + Vec3(Rng.Range(-40.f, 40.f), 150.f, Rng.Range(-20.f, 20.f)), E.Pos, 0.f, .9f, Colour(.60f, .74f, 1.f), static_cast<uint32_t>(Rng.Next()), 3.4f, true });
			else if (N == "shrine")
			{	// the gate of light gives way, and its fire runs on with her
				for (int i = 0; i < 4; ++i) Rings.push_back({ E.Pos + Up * (.5f * static_cast<float>(i)), -.08f * static_cast<float>(i), .8f, 6.5f - .8f * static_cast<float>(i), i % 2 ? White.WithAlpha(.8f) : Gold, i < 2 }); Sparks(E.Pos + Up * 1.2f, 70, 9.f, .08f, 1.3f, White, Gold, -2.f, Ride * .9f);
				for (float s : { -1.f, 1.f }) Sparks(E.Pos + F.Right * (4.6f * s) + Up * 2.4f, 34, 6.f, .09f, 1.2f, Gold, Orange, -3.f, Ride * .6f);
			}
			else if (N == "surge") Splash(E.Pos, .9f);
			else if (N == "shade") Sparks(E.Pos + Up * 1.9f, 30, 6.f, .06f, .8f, Violet, Cyan, -1.f, Ride * .5f);
			else if (N == "bolt") { Sparks(E.Pos, 40, 11.f, .09f, .5f, White, Cyan, 0.f, Ride * .8f); Rings.push_back({ E.Pos, 0.f, .45f, 4.2f, Cyan, false }); Rings.push_back({ E.Pos, -.06f, .5f, 2.8f, Gold, false }); }
			else if (N == "fly") { for (int i = 0; i < 3; ++i) Rings.push_back({ E.Pos + Up * (.25f * static_cast<float>(i)), -.07f * static_cast<float>(i), .5f, 3.2f - .5f * static_cast<float>(i), i % 2 ? White.WithAlpha(.8f) : Gold, true }); Sparks(E.Pos, 46, 7.f, .06f, .9f, White, Gold, -1.f, Ride * .7f + Up * 3.f); Dust(E.Pos, 16, 1.5f, Ride * .3f, Foam); }
			else if (N == "gust") { for (int i = 0; i < 3; ++i) Rings.push_back({ E.Pos, -.08f * static_cast<float>(i), .55f, 6.5f - 1.3f * static_cast<float>(i), i % 2 ? White.WithAlpha(.6f) : Gold.WithAlpha(.7f), true }); Dust(E.Pos, 24, 2.2f, Ride * .9f, Foam); Sparks(E.Pos, 24, 9.f, .05f, .7f, White, Gold, 0.f, Ride * .9f); }
			else if (N == "surf") { Splash(E.Pos, 1.5f); Sparks(E.Pos, 40, 10.f, .08f, .7f, White, Teal, 8.f, Ride * .7f); for (int i = 0; i < 2; ++i) Rings.push_back({ E.Pos, -.07f * static_cast<float>(i), .5f, 4.4f - 1.4f * static_cast<float>(i), i ? Foam : Teal, false }); }
			else if (N == "shield") { for (int i = 0; i < 3; ++i) Rings.push_back({ E.Pos, -.07f * static_cast<float>(i), .55f, 3.4f - .7f * static_cast<float>(i), i % 2 ? Gold : Venom, false }); Sparks(E.Pos, 34, 6.f, .06f, .8f, Venom, Gold, -1.f, Ride * .8f); }
			else if (N == "stone")
			{	// a green flash from the face, and grey gravel
				for (int i = 0; i < 3; ++i) Rings.push_back({ E.Pos, -.05f * static_cast<float>(i), .5f, 5.2f - 1.2f * static_cast<float>(i), i % 2 ? White.WithAlpha(.8f) : Venom, false }); Sparks(E.Pos, 44, 13.f, .08f, .6f, White, Venom, 4.f, Ride * .6f); Dust(E.Pos, 18, 2.f, Ride * .5f, Stone);
				Throw(E.Pos, 14, Ride, 6.f, 9.f, .24f);
			}
			else if (N == "hurt") { Sparks(E.Pos + Up * .6f, 34, 7.f, .07f, .7f, Gold, Red, 7.f, Ride * .5f); Dust(E.Pos, 10, 1.4f, Ride * .3f, Stone); }
			else if (N == "spark") Sparks(E.Pos, 16, 6.f, .06f, .35f, White, Gold, 6.f, Vec3());
			else if (N == "hit" || N == "blow") { Sparks(E.Pos, static_cast<int>(36 * V), 15.f, .12f * V, .55f, White, Gold, 3.f, Vec3()); Sparks(E.Pos, static_cast<int>(20 * V), 9.f, .10f * V, .7f, Cyan, Violet, 3.f, Vec3()); for (int i = 0; i < 3; ++i) Rings.push_back({ E.Pos, -.05f * static_cast<float>(i), .45f, (2.6f + 1.4f * static_cast<float>(i)) * V, i == 1 ? Cyan : i ? Orange : White, false }); }
			else if (N == "molten") { Sparks(E.Pos, static_cast<int>(70 * V), 17.f, .15f, 1.2f, Gold, Red, 16.f, Vec3()); Rings.push_back({ E.Pos, 0.f, .6f, 7.f * V, Orange, false }); }
			else if (N == "temple") Sparks(E.Pos, 26, 7.f * V, .30f * V, 1.6f, Gold, Orange, -2.f, Vec3());
			else if (N == "relic" || N == "beacon") { Sparks(E.Pos, static_cast<int>(40 * V), 6.f * V, .09f * V, 1.1f, Gold, Teal, -1.5f, N == "relic" ? Ride * .8f : Vec3()); for (int i = 0; i < 4; ++i) Rings.push_back({ E.Pos, -.12f * static_cast<float>(i), .9f, 4.f * V, i % 2 ? Teal : Gold, false }); }
		}

		for (const Item& I : G.Items) if (I.Rolled > 0.f && !I.bBroken && !I.bGone && G.Now == State::Running && Rng.Value() < Dt * 24.f)
		{	// stone dust and grit off a rolling drum
			const Spot P = G.SpotOf(I); Dust(P.Local(I.X + Rng.Range(-.9f, .9f), .12f, .7f), 2, 1.5f, P.Ahead * -2.f, Stone); if (Rng.Value() < .5f) Sparks(P.Local(I.X + Rng.Range(-.8f, .8f), .08f, -.1f), 3, 3.5f, .035f, .35f, Gold, Orange, 9.f, P.Ahead * -5.f);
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
			const Vec3 Bowl = G.Bowl(); const float Wd = G.Id == LevelNight ? .62f : 1.f;
			if (G.StateFor < .62f)
			{
				const Figure& H = G.Hero(); const Vec3 From = H.Frame.Pos + H.Frame.Turn().Rotate(H.Hold.Grip + H.Hold.Up * .44f); const float K = Smooth01(G.StateFor / .6f);
				for (int i = 0; i < 7; ++i) { const float T = Clamp01(K - .02f * static_cast<float>(i)); Bit B; B.P = Lerp(From, Bowl, T) + Up * (4.f * 1.6f * T * (1.f - T)); B.V = Vec3(Rng.Range(-.5f, .5f), Rng.Range(0.f, 1.f), Rng.Range(-.5f, .5f)); B.Life = Rng.Range(.25f, .5f); B.Size = Rng.Range(.18f, .36f); B.Grow = -.2f; B.A = Colour(1.f, .78f, .36f, .8f); B.B = Colour(1.f, .2f, .04f, 0.f); Bits.push_back(B); }
			}
			else for (BeaconDebt += 120.f * Dt; BeaconDebt >= 1.f; BeaconDebt -= 1.f)
			{
				const float A = Rng.Range(0.f, 2.f * Pi), R = 2.7f * Wd * std::sqrt(Rng.Value()); Bit B; B.P = Bowl + Vec3(std::cos(A) * R, 0.f, std::sin(A) * R); B.V = Vec3(-std::cos(A) * R * .7f, Rng.Range(3.5f, 7.5f), -std::sin(A) * R * .7f); B.Life = Rng.Range(.55f, 1.05f); B.Size = Rng.Range(.8f, 1.5f); B.Grow = -.8f; B.Drag = .3f; B.A = Colour(1.f, .66f, .24f, .42f); B.B = Colour(1.f, .16f, .03f, 0.f); Bits.push_back(B);
				if (Rng.Value() < .3f) { Bit K; K.P = B.P + Up; K.V = Vec3(Rng.Range(-2.f, 2.f), Rng.Range(4.f, 9.f), Rng.Range(-2.f, 2.f)); K.Life = Rng.Range(1.2f, 2.4f); K.Size = .06f; K.Fall = -1.f; K.Drag = .6f; K.Stretch = .03f; K.A = Gold; K.B = Orange.WithAlpha(0.f); Bits.push_back(K); }
			}
		}
		if (G.IsSliding() && G.Now == State::Running) for (SlideDebt += 60.f * Dt; SlideDebt >= 1.f; SlideDebt -= 1.f) { Dust(Hero + F.Ahead * .4f, 1, .9f, Ride * .25f, Stone); if (Rng.Value() < .4f) Sparks(Hero + F.Ahead * .5f, 1, 3.f, .035f, .3f, Gold, Orange, 5.f, Ride * .4f); }
		int Side = 0; if (G.Now == State::Running && G.Motion().PushedOff(Side) && G.Y < .05f) Dust(Hero - F.Right * (.22f * static_cast<float>(Side)), 10, 1.15f, Ride * .15f, Stone);
		if (G.Now == State::Running) for (StreakDebt += 72.f * Dash * (1.f - G.Surf) * Dt; StreakDebt >= 1.f; StreakDebt -= 1.f)
		{	// streaks on the road, born at her feet and fanning out past the camera
			const float R = Rng.Range(-1.f, 1.f), H = Rng.Value(); Streak S; S.Age = 0.f; S.Life = .46f; S.S = G.S; S.Side = std::copysign(.35f + .65f * std::fabs(R), R); S.X = G.X.x + S.Side * .38f; S.Length = Rng.Range(.4f, 1.2f); S.Height = G.Y * .6f + .04f + .05f * Rng.Value() + (H > .7f ? .9f * Rng.Value() : 0.f); S.Hue = Rng.Index(4); S.bBolt = H < .40f; Streaks.push_back(S);
		}
		if (G.Surf > .1f) for (SprayDebt += 190.f * G.Surf * Dt; SprayDebt >= 1.f; SprayDebt -= 1.f)
		{	// water thrown off the two lips of the wave, and mist under its nose
			const float K = Rng.Value(), Sg = Rng.Value() < .5f ? -1.f : 1.f; Bit B; const bool bNose = K < .25f; B.bGlow = K > .86f; B.P = F.Local(G.X.x + Sg * (bNose ? Rng.Range(0.f, 1.5f) : Rng.Range(1.8f, 2.5f)), bNose ? Rng.Range(.1f, .5f) : Rng.Range(1.5f, 2.1f) * G.Surf, bNose ? Rng.Range(1.6f, 2.5f) : Rng.Range(-1.6f, .9f)); B.V = Ride * Rng.Range(.55f, .85f) + F.Right * (Sg * Rng.Range(1.f, 4.2f)) + Up * Rng.Range(1.f, bNose ? 2.6f : 4.4f); B.Life = Rng.Range(.35f, .8f); B.Size = B.bGlow ? Rng.Range(.03f, .06f) : Rng.Range(.10f, .30f); B.Grow = B.bGlow ? 0.f : .55f; B.Fall = 9.f; B.Drag = .8f; B.A = B.bGlow ? White : Foam.WithAlpha(.55f); B.B = Foam.WithAlpha(0.f); Bits.push_back(B);
		}
		if (G.Fly > .1f) for (SprayDebt += 46.f * G.Fly * Dt; SprayDebt >= 1.f; SprayDebt -= 1.f)
		{	// gold dust falling from the wings
			Bit B; B.P = F.Local(G.X.x + Rng.Range(-.55f, .55f), G.Y + Rng.Range(.2f, .9f), Rng.Range(-.9f, -.2f)); B.V = Ride * .45f + Vec3(Rng.Range(-.6f, .6f), Rng.Range(-.4f, .5f), Rng.Range(-.6f, .6f)); B.Life = Rng.Range(.6f, 1.4f); B.Size = Rng.Range(.02f, .045f); B.Fall = 1.4f; B.Drag = 1.2f; B.A = Rng.Value() < .4f ? White : Gold; B.B = Gold.WithAlpha(0.f); Bits.push_back(B);
		}
		// white water where the necks break the surface
		if (G.Id == LevelNight && G.Giant.bShown)
		{	// foam round his shins, water running off him when he rises out of it, and fire where the nails were
			const Talos& D = G.Giant; for (size_t j : { static_cast<size_t>(GShinL), static_cast<size_t>(GShinR) }) if (D.At[j + 1].y < 0.f) for (float Debt = Rng.Value() + 16.f * Dt; Debt >= 1.f; Debt -= 1.f) { const float K = Clamp01(D.At[j].y / std::max(.5f, D.At[j].y - D.At[j + 1].y)); const Vec3 W = Lerp(D.At[j], D.At[j + 1], K); Bit B; B.bGlow = false; const float A = Rng.Range(0.f, 2.f * Pi); B.P = Vec3(W.x + 1.9f * std::cos(A), .15f, W.z + 1.9f * std::sin(A)); B.V = Vec3(std::cos(A) * 1.4f, Rng.Range(.5f, 2.2f), std::sin(A) * 1.4f); B.Life = Rng.Range(.6f, 1.2f); B.Size = Rng.Range(.25f, .6f); B.Grow = .9f; B.Fall = 4.f; B.Drag = 1.2f; B.A = Foam.WithAlpha(.40f); B.B = Foam.WithAlpha(0.f); Bits.push_back(B); }
			if (D.Doing == Talos::Beat::Air) for (int i = 0; i < 5; ++i) { const size_t j = static_cast<size_t>(Rng.Index(static_cast<int>(GiantJoints))); Bit B; B.bGlow = false; B.P = D.At[j] + Vec3(Rng.Range(-1.f, 1.f), -1.f, Rng.Range(-1.f, 1.f)); B.V = Vec3(Rng.Range(-1.f, 1.f), Rng.Range(-3.f, 1.f), Rng.Range(-1.f, 1.f)); B.Life = Rng.Range(.6f, 1.2f); B.Size = Rng.Range(.12f, .32f); B.Grow = .3f; B.Fall = 18.f; B.Drag = .4f; B.A = Foam.WithAlpha(.55f); B.B = Foam.WithAlpha(0.f); Bits.push_back(B); }
			if (D.Now != Battle::Phase::Over) for (int i = 0; i < 3; ++i) if (!D.bNail[i] && Rng.Value() < 26.f * Dt) { Vec3 W; const Vec3 P = D.Nail(i, W); Bit B; B.P = P; B.V = W * Rng.Range(1.f, 4.f) + Vec3(Rng.Range(-1.f, 1.f), Rng.Range(-.5f, 1.5f), Rng.Range(-1.f, 1.f)); B.Life = Rng.Range(.6f, 1.3f); B.Size = Rng.Range(.06f, .16f); B.Fall = 12.f; B.Drag = .4f; B.Stretch = .05f; B.A = Gold; B.B = Red.WithAlpha(0.f); Bits.push_back(B); }
			if (D.Breathing > .75f && D.bShown && D.Fire.bOn && D.Fire.bHigh && D.Fire.Age < .7f) for (int i = 0; i < 6; ++i) { const Vec3 M = D.Mouth(), To = G.World(Rng.Range(-4.f, 4.f), 2.2f, D.Fire.S); Bit B; B.P = M; B.V = (To - M) * Rng.Range(1.6f, 2.4f) + Vec3(Rng.Range(-2.f, 2.f), Rng.Range(-1.f, 2.f), Rng.Range(-2.f, 2.f)); B.Life = Rng.Range(.35f, .6f); B.Size = Rng.Range(.7f, 1.3f); B.Grow = 2.4f; B.Drag = .3f; B.A = Colour(1.f, .62f, .2f, .5f); B.B = Colour(1.f, .14f, .03f, 0.f); Bits.push_back(B); }
		}
		for (const HydraHead& D : G.Boss.Heads) if (D.bShown && D.Bind <= 0.f) { WakeDebt += 24.f * Dt; while (WakeDebt >= 1.f) { WakeDebt -= 1.f; size_t i = 0; while (i + 2 < HydraJoints && D.At[i + 1].y < .2f) ++i; const Vec3 W = D.At[i]; Bit B; B.bGlow = false; const float A = Rng.Range(0.f, 2.f * Pi); B.P = Vec3(W.x + 1.5f * std::cos(A), .2f, W.z + 1.5f * std::sin(A)); B.V = Ride * .25f + Vec3(std::cos(A) * 1.2f, Rng.Range(.6f, 2.8f), std::sin(A) * 1.2f); B.Life = Rng.Range(.5f, .9f); B.Size = Rng.Range(.2f, .45f); B.Grow = .7f; B.Fall = 5.f; B.Drag = 1.2f; B.A = Foam.WithAlpha(.42f); B.B = Foam.WithAlpha(0.f); Bits.push_back(B); } }
		// and where its back rises and sinks as it circles
		for (const HydraHead& D : G.Boss.Heads) if (D.bShown && D.Bind > 0.f) for (size_t i = 1; i + 1 < HydraJoints; ++i) if ((D.At[i].y > .1f) != (D.At[i - 1].y > .1f) && Rng.Value() < 40.f * Dt) for (int k = 0; k < 3; ++k) { Bit B; B.bGlow = false; const float A = Rng.Range(0.f, 2.f * Pi); B.P = Vec3(D.At[i].x + std::cos(A) * .9f, .15f, D.At[i].z + std::sin(A) * .9f); B.V = Ride * .6f + Vec3(std::cos(A) * 1.6f, Rng.Range(1.5f, 5.f), std::sin(A) * 1.6f); B.Life = Rng.Range(.5f, 1.f); B.Size = Rng.Range(.25f, .5f); B.Grow = .9f; B.Fall = 8.f; B.Drag = 1.f; B.A = Foam.WithAlpha(.55f); B.B = Foam.WithAlpha(0.f); Bits.push_back(B); }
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

	/// Lightning: one crooked trunk with branches that fork again. It strikes three times down the same path, each time a little weaker, and what is left of the path glows violet.
	void Effects::Bolt(FxLayer& Out, const Vec3& Eye, const Vec3& X, const Vec3& Y, const Strike& S) const
	{
		std::vector<FxVertex>& O = Out.Glow;
		const float T = S.Age, K = T / S.Life, Pulse = std::max(std::min(1.f, 1.9f * std::exp(-T * 9.f)), std::max(T > .11f ? .80f * std::exp(-(T - .11f) * 12.f) : 0.f, T > .24f ? .55f * std::exp(-(T - .24f) * 8.f) : 0.f)), Left = .30f * (1.f - K) * (1.f - K), Big = S.Big; constexpr int N = 34;
		auto H = [&S](uint32_t n) { return Hash(S.Seed + n) - .5f; }; std::vector<Vec3> P; const Vec3 Along = S.To - S.From; const float Long = Along.Length();
		for (int i = 0; i <= N; ++i) { const float q = static_cast<float>(i) / N, E = std::min(1.f, 5.f * (1.f - q)) * std::min(1.f, 6.f * q + .2f); const uint32_t n = static_cast<uint32_t>(i) * 3u; P.push_back(S.From + Along * q + (X * (.75f * H(n) + 1.5f * H(900u + n / 9u * 9u)) + Y * (.35f * H(n + 1u))) * (Long * .075f * E)); }
		auto Draw = [&](const std::vector<Vec3>& Q, float Wide, float Power)
		{	// light in the air round it, its colour, and a white core
			const struct { float W, A; Colour C; } Coat[4] = { { 5.2f, .12f, S.C }, { 1.7f, .42f, S.C }, { .80f, 1.f, Lerp(S.C, White, .35f) }, { .48f, 1.f, White } };
			for (int c = 0; c < 4; ++c) { std::vector<float> W, B; for (size_t i = 0; i < Q.size(); ++i) { const float q = static_cast<float>(i) / static_cast<float>(Q.size() - 1); W.push_back(Wide * Coat[c].W * (1.f - .45f * q)); B.push_back(Power * Coat[c].A * std::min(1.f, 6.f * q + .25f)); } Ribbon(O, Eye, Q, W, B, Coat[c].C); }
			std::vector<float> W, B; for (size_t i = 0; i < Q.size(); ++i) { W.push_back(Wide * .5f); B.push_back(Left * Power / std::max(.05f, Pulse)); } Ribbon(O, Eye, Q, W, B, Violet);
		};
		const float Power = std::max(.05f, Pulse) * (S.bFar ? .85f : 1.f);
		{ std::vector<float> W, B; for (size_t i = 0; i < P.size(); ++i) { const float q = static_cast<float>(i) / static_cast<float>(N); W.push_back(3.4f * Big * (1.f - .5f * q)); B.push_back(std::min(.62f, 1.3f * Pulse) * std::min(1.f, 5.f * q) * std::min(1.f, 4.f * (1.f - q) + .2f)); } Ribbon(Out.Dust, Eye, P, W, B, Colour(.07f, .06f, .20f)); Sprite(Out.Dust, X, Y, S.From, 20.f * Big, Colour(.10f, .09f, .22f, .5f * std::min(1.f, 2.f * Pulse))); }      // the air goes dark round it: light only shows against the dark
		Draw(P, .62f * Big, Power);
		for (uint32_t b = 0; b < 6u; ++b)
		{
			const size_t At = 3 + static_cast<size_t>(Hash(S.Seed + 300u + b) * static_cast<float>(N - 8)); const float Side = b % 2u ? 1.f : -1.f, Len = Long * (.13f + .16f * Hash(S.Seed + 320u + b)); std::vector<Vec3> Q; const Vec3 Way = Unit(Unit(Along) * .75f + X * (Side * (.5f + .5f * Hash(S.Seed + 340u + b))));
			for (int i = 0; i <= 7; ++i) { const uint32_t n = 400u + b * 40u + static_cast<uint32_t>(i) * 2u; Q.push_back(P[At] + Way * (Len * static_cast<float>(i) / 7.f) + (X * H(n) + Y * H(n + 1u)) * (i ? Len * .16f : 0.f)); } Draw(Q, .27f * Big, Power * .75f);
			std::vector<Vec3> R; const Vec3 Off = Unit(Unit(Along) + X * (-Side * .7f)); for (int i = 0; i <= 4; ++i) { const uint32_t n = 700u + b * 20u + static_cast<uint32_t>(i) * 2u; R.push_back(Q[3] + Off * (Len * .45f * static_cast<float>(i) / 4.f) + (X * H(n) + Y * H(n + 1u)) * (i ? Len * .09f : 0.f)); } Draw(R, .15f * Big, Power * .55f);
		}
		Sprite(O, X, Y, S.From, 16.f * Big, S.C.WithAlpha(.42f * Pulse));                                // the cloud it came out of
		if (S.bFar) { Sprite(O, X, Y, S.To + Up * 14.f, 30.f, S.C.WithAlpha(.22f * Pulse)); return; }
		Sprite(O, X, Y, S.To + Up * 1.2f, 1.1f, White.WithAlpha(.75f * Pulse)); Sprite(O, X, Y, S.To + Up * 4.5f, 4.4f, S.C.WithAlpha(.13f * Pulse)); Sprite(O, S.Right, S.Ahead, S.To + Up * .10f, 6.f, S.C.WithAlpha(.38f * Pulse)); Sprite(O, S.Right, S.Ahead, S.To + Up * .12f, 1.6f, White.WithAlpha(.9f * Pulse));      // upright glows end above the ground, which would cut them off in a line; what falls on the road lies on it
		if (T < .34f) for (uint32_t i = 0; i < 13u; ++i)
		{	// spears of light thrown up and out of the stone, each leaving the ground behind it
			const float A = Pi * (.06f + .88f * (static_cast<float>(i) + Hash(S.Seed + 610u + i)) / 13.f), Go = 1.f - std::exp(-T * 15.f), Far = (2.4f + 4.2f * Hash(S.Seed + 640u + i)) * Go, Near = Far * Clamp01(T * 3.4f), D = .9f * (Hash(S.Seed + 670u + i) - .5f); const Vec3 Way = X * std::cos(A) + Up * std::sin(A) + S.Ahead * D, At = S.To + Up * .12f; const float B = 1.f - T / .34f;
			Ribbon(O, Eye, { At + Way * Near, At + Way * (Near + (Far - Near) * .6f), At + Way * Far }, { .03f, .15f, .01f }, { .5f * B, B, 0.f }, S.C); Ribbon(O, Eye, { At + Way * Near, At + Way * (Near + (Far - Near) * .6f), At + Way * Far }, { .01f, .05f, .004f }, { .6f * B, B, 0.f }, White);
		}
		for (int i = 0; i < 5 && T < .5f; ++i) { const float A = 2.f * Pi * Hash(S.Seed + 500u + static_cast<uint32_t>(i) + static_cast<uint32_t>(T * 18.f) * 11u), R = 2.2f + 2.6f * Hash(S.Seed + 520u + static_cast<uint32_t>(i)); Arc(O, Eye, S.To + Up * .2f, S.To + Vec3(std::cos(A) * R, .12f, std::sin(A) * R), .5f, .07f, 1.f - 2.f * T, S.C, S.Seed + static_cast<uint32_t>(i) * 41u); }      // it runs off along the stones
	}

	/// The gate of light at the start of every stretch: two fires, an arch between them and a veil that thins as she comes near.
	void Effects::Shrines(const Game& G, FxLayer& O, const Vec3& X, const Vec3& Y, const Vec3& Eye) const
	{
		if (G.bTutorial || G.Now == State::Title) return; int N = 0;
		for (const StageInfo& T : Stages())
		{
			if (T.Level != G.Id || ++N < 2) continue; const float D = T.At - G.S; if (D > 150.f || D < -8.f) continue; const Spot P = Course::Where(T.At, G.Branch); const float A = Clamp01((150.f - D) / 50.f) * (D < 0.f ? Clamp01(1.f + D / 8.f) : 1.f), Near = Clamp01((D - 2.f) / 22.f); constexpr int M = 28; std::vector<Vec3> Q; std::vector<float> W, W2, B;
			for (int i = 0; i <= M; ++i) { const float q = Pi * static_cast<float>(i) / M; Q.push_back(P.Local(-5.f * std::cos(q), 2.1f + 5.2f * std::sin(q))); W.push_back(.46f + .10f * std::sin(Clock * 5.f + 9.f * q)); W2.push_back(.13f); B.push_back(A * (.75f + .25f * std::sin(Clock * 3.f - 6.f * q))); }
			Ribbon(O.Glow, Eye, Q, W, B, Gold.WithAlpha(.8f)); Ribbon(O.Glow, Eye, Q, W2, B, White); for (float s : { -5.f, 5.f }) { Fire(O, X, Y, P.Local(s, 1.9f), 1.05f, A, T.At * .1f + s); Ribbon(O.Glow, Eye, { P.Local(s, .1f), P.Local(s, 2.2f) }, { .5f, .32f }, { .5f * A, .9f * A }, Gold); }
			for (int i = 0; i < 16; ++i) { const float q = Hash(static_cast<uint32_t>(i) + 60u), U = Hash(static_cast<uint32_t>(i) + 90u) + Clock * (.16f + .1f * q), V = U - std::floor(U), Xx = -4.4f + 8.8f * q, High = 2.1f + 5.f * std::sqrt(std::max(0.f, 1.f - Xx * Xx / 25.f)); Sprite(O.Glow, X, Y, P.Local(Xx + .3f * std::sin(Clock * 2.f + q * 20.f), V * High), .09f + .07f * q, Gold.WithAlpha(A * std::sin(Pi * V))); Ribbon(O.Glow, Eye, { P.Local(Xx, .1f), P.Local(Xx, High * .5f), P.Local(Xx, High) }, { .5f, .6f, .3f }, { .05f * A * Near, .13f * A * Near * (.6f + .4f * std::sin(Clock * 2.3f + q * 30.f)), 0.f }, Gold); }
		}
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

	/// Every fire she has woken: the bowls along the road, the temples on the hills, and at the end of the story the lanterns people send up.
	void Effects::Hearths(const Game& G, FxLayer& O, const Vec3& X, const Vec3& Y, const Vec3& Z) const
	{
		const Vec3 Eye = G.Camera().Pos; const bool bHome = G.Now == State::Won && G.IsHome(); const float Reach = bHome ? 760.f : 120.f;
		for (const Brazier& B : G.Braziers)
		{
			if (B.Lit <= 0.f || std::fabs(B.S - G.S) > Reach || (!(bHome && B.On == Course::At(B.S, G.Branch)) && B.On != G.Here() && B.On != Course::At(B.S, G.Branch))) continue;
			const Spot Here = Course::On(B.On, B.S - Course::StartOf(B.On)); const Vec3 At = Here.Local(B.X, 1.62f); const float D = Dot(At - Eye, Z); if (D < .5f) continue;
			const float Big = Smooth01(B.Lit) * (1.f + 1.5f * B.Flare); Fire(O, X, Y, At, .46f * Big, 1.f, B.S * .37f + B.X);
			if (B.Flare > .02f) Sprite(O.Glow, X, Y, At + Up * .8f, 3.2f * B.Flare + .6f, Gold.WithAlpha(.55f * B.Flare)); if (bHome && D > 60.f) Sprite(O.Glow, X, Y, At + Up * .6f, .9f + D * .006f, Orange.WithAlpha(.55f));       // far fires still show as points
		}
		for (const Temple& T : G.Temples)
		{
			if (T.Lit <= 0.f) continue; const Vec3 Mid = T.Local(0.f, 7.f, 0.f); const float D = Dot(Mid - Eye, Z); if (D < -20.f || D > 1400.f) continue;
			const float On = Smooth01(T.Lit), Beat = 1.f + .06f * std::sin(Clock * 7.f + T.P.x) + .04f * std::sin(Clock * 13.f + T.P.z);
			for (float a : { -9.f, 0.f, 9.f }) Sprite(O.Glow, X, Y, T.Local(0.f, 6.5f, a), 8.5f * T.Size * Beat, Colour(1.f, .56f, .17f, .52f * On));            // the light inside, behind the columns
			Sprite(O.Glow, X, Y, Mid + Up * (4.f * T.Size), (17.f + 16.f * T.Flare) * T.Size, Orange.WithAlpha((.07f + .30f * T.Flare) * On));
			for (float sx : { -1.f, 1.f }) for (float sz : { -1.f, 1.f }) { const Vec3 At = T.Local(11.4f * sx, 2.6f, 17.2f * sz); if (Dot(At - Eye, Z) > 2.f) Fire(O, X, Y, At, (1.05f + .8f * T.Flare) * T.Size * On, 1.f, T.P.x * .13f + sx + 2.3f * sz); }
		}
		if (!bHome || G.LightRun() <= 0.f) return;
		for (uint32_t i = 0; i < 190; ++i)
		{	// sky lanterns, from both sides of the road and out on the water
			const float A = Hash(i * 5u + 11u), B = Hash(i * 5u + 12u), C = Hash(i * 5u + 13u), Back = i < 26 ? 9.f + 30.f * A : 30.f + 520.f * A * A, Side = (i % 2 ? 1.f : -1.f) * (i < 26 ? 5.5f + 11.f * B : 7.f + (30.f + .22f * Back) * B * 1.6f);
			const float Age = G.StateFor - Game::ToHer - Back / 120.f - 2.2f * C; if (Age <= 0.f) continue; const float Climb = 1.5f + 1.3f * C;
			Vec3 P = G.World(Side + .9f * std::sin(Clock * .5f + 40.f * C), 0.f, G.GoalS() - Back); P.y = std::max(1.5f, P.y) + 1.f + Climb * Age * (1.f - .25f * std::exp(-Age)) + 9.f * B * Smooth01(Age * .3f); const float Dl = Dot(P - Eye, Z); if (Dl < 1.2f) continue;
			const float In = Clamp01(Age * 1.4f), Beat = .9f + .1f * std::sin(Clock * 5.f + 30.f * A), Size = (.34f + .16f * B) * (1.f + Clamp01((Dl - 40.f) / 160.f) * 1.5f);
			Sprite(O.Glow, X, Y, P, Size * 3.4f, Orange.WithAlpha(.20f * In * Beat)); Sprite(O.Dust, X * .74f, Y, P, Size, Colour(1.f, .50f, .16f, .85f * In)); Sprite(O.Glow, X * .62f, Y * .8f, P - Y * (.18f * Size), Size * .9f, Colour(1.f, .80f, .42f, .95f * In * Beat));
		}
	}

	/// What makes the air alive: petals over the cliffs, spray and gulls by the sea, slow lights in the underworld, rain in the storm, mist on the water. Everything hangs in a box that travels with the eye, so nothing has to be remembered.
	void Effects::Life(const Game& G, FxLayer& O, const Vec3& X, const Vec3& Y, const Colour& Lit) const
	{
		const Vec3 Eye = G.Camera().Pos; const Mood M = G.Light(); const float S = G.S; const bool bDeep = G.bChosen && G.Branch == Road::Underworld; const float Deep = bDeep ? Smooth01((S - Course::ForkAt - 20.f) / 60.f) * (1.f - Smooth01((S - Course::MergeAt + 60.f) / 50.f)) : 0.f, Green = (1.f - Smooth01((S - Course::ForkAt) / 50.f)) + G.Dawn, Sea = (1.f - Deep) * Smooth01((S - Course::ForkAt - 20.f) / 60.f), Storm = M.Rain * (1.f - Deep) * (1.f - G.Dawn), Stars = M.bStars ? 1.f - G.Dawn : 0.f;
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
		if (Sea + Green > .1f && Storm < .8f && Stars < .5f) for (uint32_t i = 0; i < 13; ++i)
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

	/// What the gods throw at her: a ring on the road and then lightning, a wave that runs up across the road, shades that come in at head height.
	void Effects::Gods(const Game& G, FxLayer& O, const Vec3& X, const Vec3& Y, const Colour& Lit) const
	{
		const Vec3 Eye = G.Camera().Pos;
		for (const Item& I : G.Items)
		{
			const float D = I.S - G.S; if (I.By == Magic::None || !G.IsShown(I) || I.bBroken || I.Heat <= 0.f || D < -9.f) continue; const Spot P = G.SpotOf(I); const float K = I.Heat, In = Smooth01(K * 4.f); const uint32_t Seed = I.Id * 53u;
			if (I.By == Magic::Zeus)
			{
				const Vec3 At = P.Local(I.X, .09f);
				if (!I.bStruck)
				{
					const float Beat = .6f + .4f * std::sin(Clock * (10.f + 22.f * K)), Rad = 1.15f; std::vector<Vec3> R, S; std::vector<float> W, B, W2; for (int i = 0; i <= 24; ++i) { const float A = 2.f * Pi * static_cast<float>(i) / 24.f + Clock * 1.5f; const Vec3 V = P.Right * std::cos(A) + P.Ahead * std::sin(A); R.push_back(At + V * Rad); S.push_back(At + V * (Rad * K)); W.push_back(.13f); W2.push_back(.07f); B.push_back(In * Beat); }
					Ribbon(O.Glow, At + Up * 50.f, R, W, B, Cyan); Ribbon(O.Glow, At + Up * 50.f, S, W2, B, White); Sprite(O.Glow, P.Right * 1.5f, P.Ahead * 1.5f, At, 1.f, Cyan.WithAlpha(.55f * In * (.3f + .7f * K)));
					Ribbon(O.Glow, Eye, { At, At + Up * 7.f, At + Up * 22.f }, { .55f, .40f, .25f }, { .34f * K, .22f * K, 0.f }, Cyan); if (K > .25f) for (int i = 0; i < 3; ++i) { const float A = Hash(Seed + static_cast<uint32_t>(Clock * 9.f) * 7u + static_cast<uint32_t>(i)) * 2.f * Pi; Arc(O.Glow, Eye, At + P.Right * (std::cos(A) * Rad) + P.Ahead * (std::sin(A) * Rad), At + Up * (1.f + 2.4f * K), .35f, .05f, K, Cyan, Seed + static_cast<uint32_t>(i) * 19u); }
				}
				else { const float A = Clamp01(1.3f - I.Spin * .25f); Sprite(O.Dust, P.Right * 1.25f, P.Ahead * 1.1f, At + Up * .02f, 1.f, Colour(.03f, .03f, .06f, .85f * A));
					for (int k = 0; k < 9; ++k)
					{	// the road is split: cracks that glow white, then gold, then red as they cool
						const float An = 2.f * Pi * (static_cast<float>(k) + .7f * Hash(Seed + 400u + static_cast<uint32_t>(k))) / 9.f, Long = 1.1f + 1.7f * Hash(Seed + 420u + static_cast<uint32_t>(k)), Cool = Clamp01(I.Spin * .8f); std::vector<Vec3> C; std::vector<float> Cw, Cb; for (int j = 0; j <= 6; ++j) { const float q = static_cast<float>(j) / 6.f, Aj = An + .55f * (Hash(Seed + 440u + static_cast<uint32_t>(k * 8 + j)) - .5f); C.push_back(At + P.Right * (std::cos(Aj) * Long * q) + P.Ahead * (std::sin(Aj) * Long * 1.3f * q) + Up * .03f); Cw.push_back(.11f * (1.f - q) + .012f); Cb.push_back(A * (1.f - .6f * q)); }
						Ribbon(O.Glow, At + Up * 50.f, C, Cw, Cb, Cool < .35f ? Lerp(White, Gold, Cool / .35f) : Lerp(Gold, Red, (Cool - .35f) / .65f));
					}
					for (int i = -1; i <= 1; ++i) Fire(O, X, Y, P.Local(I.X + .52f * static_cast<float>(i), .1f, .2f * static_cast<float>(i)), i ? .42f : .62f, A, static_cast<float>(I.Id % 17u) + static_cast<float>(i)); for (int i = 0; i < 3; ++i) { const float An = Hash(Seed + static_cast<uint32_t>(i)) * 2.f * Pi; Arc(O.Glow, Eye, At + P.Right * std::cos(An) + P.Ahead * std::sin(An), P.Local(I.X, 1.5f), .30f, .045f, .8f * A, Cyan, Seed + static_cast<uint32_t>(i) * 31u); } }
			}
			else if (I.By == Magic::Poseidon)
			{	// it climbs over the left edge, runs across and breaks on the right
				constexpr int N = 13; const float Front = -5.6f + 12.2f * Smooth01(K * 1.02f), Side = I.Id % 2u ? 1.f : -1.f;
				for (int i = 0; i < N; ++i)
				{
					const float A0 = -5.4f + 10.8f * static_cast<float>(i) / N, A1 = A0 + 10.8f / N; auto High = [&](float a) { return .95f * Clamp01((Front - a) / 2.2f) * (.82f + .18f * std::sin(a * 1.9f + Clock * 6.f)); }; const float H0 = High(A0), H1 = High(A1); if (H0 + H1 < .02f) continue;
					const Colour Deep = Mul(Colour(.02f, .42f, .52f), Lerp(Lit, White, .35f)).WithAlpha(.92f), Thin = Mul(Colour(.20f, .86f, .84f), Lerp(Lit, White, .45f)).WithAlpha(.90f); const float x0 = A0 * Side, x1 = A1 * Side;
					const FxVertex a{ P.Local(x0, .02f, -.95f), Deep, .5f, .5f }, b{ P.Local(x1, .02f, -.95f), Deep, .5f, .5f }, c{ P.Local(x1, H1, -.15f), Thin, .5f, .5f }, d{ P.Local(x0, H0, -.15f), Thin, .5f, .5f }, e{ P.Local(x1, .02f, 1.2f), Deep, .5f, .5f }, f{ P.Local(x0, .02f, 1.2f), Deep, .5f, .5f }; for (const FxVertex& V : { d, c, e, d, e, f, a, b, c, a, c, d }) O.Dust.push_back(V);
					for (int k = 0; k < 2; ++k) { const float a_ = Lerp(A0, A1, .25f + .5f * static_cast<float>(k)), Hk = High(a_); if (Hk < .05f) continue; const float Q = std::sin(Clock * 9.f + a_ * 5.f); Sprite(O.Dust, X, Y, P.Local(a_ * Side, Hk + .06f * Q, -.22f), .26f + .10f * Hk, Mul(Foam, Lerp(Lit, White, .5f)).WithAlpha(.95f), 1 + (i * 2 + k) % 6); if (k) Sprite(O.Dust, X, Y, P.Local(a_ * Side, .08f, -1.1f), .30f, Mul(Foam, Lerp(Lit, White, .5f)).WithAlpha(.7f), 1 + i % 6); }
				}
				if (K < 1.f) Sprite(O.Dust, X, Y, P.Local(Front * Side, .55f, -.1f), .9f, Foam.WithAlpha(.8f * In), 3); Lane(G, O.Glow, I.S - 6.f, I.S, 0.f, 4.3f, Teal.WithAlpha(.30f * In));
			}
			else for (int i = -1; i <= 1; ++i)
			{	// three of the dead, arms out, side by side between the two edges
				const float n = static_cast<float>(i), From = (I.Id + static_cast<uint32_t>(i + 1)) % 2u ? 1.f : -1.f, Xx = Lerp(From * 9.f, n * 2.3f, Smooth01(K * 1.25f)) + .18f * std::sin(Clock * 2.3f + n * 2.f), Yy = 2.05f + .13f * std::sin(Clock * 3.1f + n); const Vec3 C = P.Local(Xx, Yy); const float A = In;
				Sprite(O.Dust, X, Y, C, .78f, Colour(.05f, .02f, .12f, .92f * A)); Sprite(O.Glow, X, Y, C, 1.5f, Violet.WithAlpha(.42f * A)); Sprite(O.Dust, X, Y, C + Y * .42f, .42f, Colour(.03f, .01f, .08f, .95f * A));
				for (float s : { -1.f, 1.f }) { Sprite(O.Glow, X, Y, C + Y * .46f + X * (.13f * s), .085f, White.WithAlpha(A)); Sprite(O.Glow, X, Y, C + Y * .46f + X * (.13f * s), .22f, Cyan.WithAlpha(.9f * A)); std::vector<Vec3> T; std::vector<float> W, B; for (int k = 0; k < 7; ++k) { const float q = static_cast<float>(k) / 6.f; T.push_back(C + X * (s * (.25f + .85f * q)) + Y * (.10f + .30f * std::sin(q * 3.f) + .10f * std::sin(Clock * 6.f + q * 5.f + n))); W.push_back(.16f * (1.f - q) + .03f); B.push_back(.75f * A); } Ribbon(O.Glow, Eye, T, W, B, Violet); }
				for (int k = 0; k < 4; ++k) { std::vector<Vec3> T; std::vector<float> W, B; const float o = (static_cast<float>(k) - 1.5f) * .22f; for (int j = 0; j < 7; ++j) { const float q = static_cast<float>(j) / 6.f; T.push_back(C + X * (o * (1.f - .4f * q) + .22f * q * std::sin(Clock * 5.f + q * 6.f + o * 9.f)) - Y * (.25f + .62f * q) + P.Ahead * (q * 1.3f)); W.push_back(.13f * (1.f - q) + .01f); B.push_back(.65f * A * (1.f - q)); } Ribbon(O.Glow, Eye, T, W, B, k % 2 ? Violet : Cyan); }
				if (!i) Lane(G, O.Glow, I.S - 6.f, I.S, 0.f, 4.3f, Violet.WithAlpha(.32f * In));
			}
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
			for (const Item& I : G.Items) { const float D = I.S - G.S; if (!G.IsShown(I) || I.bBroken || I.By != Magic::None || D < -6.f || D > 110.f) continue; const float Far = Clamp01((110.f - D) / 30.f); if (!IsObstacle(I.What)) { Shade(G.SpotOf(I), I.X, 0.f, .42f, .36f, .36f * Far); continue; } const float Wide = I.What == Kind::Block ? 1.35f : 4.5f; Shade(G.SpotOf(I), I.X, 0.f, Wide, I.What == Kind::Low ? .95f : 1.15f, (I.What == Kind::High ? .34f : .70f) * Far); }
		}
		for (const Bit& B : Bits)
		{
			const float K = B.Age / B.Life, Near = B.bGlow ? Clamp01(((B.P - Eye).Length() - 1.2f) / 2.f) : Smooth01(((B.P - Eye).Length() - 2.2f) / 7.f); Colour C = Lerp(B.A, B.B, K); C.a *= Near;
			if (B.Stretch > 0.f) { const Vec3 Tail = B.P - B.V * B.Stretch; Ribbon(Out.Glow, Eye, { Tail, Lerp(Tail, B.P, .6f), B.P }, { B.Size * .15f, B.Size * .6f, B.Size * .4f }, { 0.f, C.a, C.a }, C); }
			else Sprite(B.bGlow ? Out.Glow : Out.Dust, X, Y, B.P, std::max(.01f, B.Size + B.Grow * std::sqrt(K)), B.bGlow ? C : Mul(C.WithAlpha(std::min(1.f, C.a * 1.9f)), Lit), B.bGlow ? 0 : 1 + static_cast<int>(static_cast<uint32_t>(B.Life * 9973.f) % 7u));
		}
		for (const Strike& S : Strikes) Bolt(Out, Eye, X, Y, S);
		Shrines(G, Out, X, Y, Eye);
		for (const Item& I : G.Items) if (I.Rolled > 0.f && !I.bBroken && !I.bPassed && I.S > G.S + 1.f) { const float K = Clamp01(1.f - (I.S - G.S) / 62.f); Lane(G, Out.Glow, std::max(G.S + 1.f, I.S - 30.f), I.S - .9f, I.X, 1.05f, Lerp(Orange, Red, K).WithAlpha((.30f + .30f * K) * (.75f + .25f * std::sin(Clock * 14.f)))); }      // stay out of its way
		Gods(G, Out, X, Y, Lit);
		Life(G, Out, X, Y, Lit);
		for (const Ring& R : Rings)
		{
			if (R.Age < 0.f) continue; const float K = R.Age / R.Life, Rad = R.Size * (1.f - (1.f - K) * (1.f - K)); const Vec3 A = R.bFlat ? Vec3(1.f, 0.f, 0.f) : X, B = R.bFlat ? Vec3(0.f, 0.f, 1.f) : Y; std::vector<Vec3> P; std::vector<float> W, Br;
			for (int i = 0; i <= 28; ++i) { const float An = 2.f * Pi * static_cast<float>(i) / 28.f; P.push_back(R.P + A * (std::cos(An) * Rad) + B * (std::sin(An) * Rad)); W.push_back(R.bFlat ? R.Size * .10f * (1.f - K) + .02f : R.Size * (1.f - K) * (.014f + .026f * std::pow(std::fabs(std::sin(An * 1.5f + R.Size * 2.3f)), 3.f)) + .008f); Br.push_back(R.C.a * (1.f - K)); }
			Ribbon(R.bFlat ? Out.Dust : Out.Glow, Eye, P, W, Br, R.bFlat ? Mul(R.C, Lit) : R.C); if (R.bFlat || !R.bStar) continue;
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

		for (const Brazier& B : G.Braziers) if (B.Lit > 0.f && std::fabs(B.S - G.S) < 90.f && B.On == Course::At(B.S, G.Branch)) { const Spot Here = Course::On(B.On, B.S - Course::StartOf(B.On)); if (Dot(Here.Pos - Eye, Z) > 1.f) Shade(Here, B.X, 0.f, .95f, .95f, .5f); }
		Hearths(G, Out, X, Y, Z);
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
				const bool bBolt = I.What == Kind::Bolt; const Colour C = bBolt ? Cyan : I.What == Kind::Sandals ? Gold : I.What == Kind::Shield ? Venom : Teal; Sprite(Out.Glow, X, Y, P, 1.5f * Pulse, C.WithAlpha(.38f * Far)); Sprite(Out.Glow, X, Y, P, .6f, White.WithAlpha(.30f * Far));
				for (int i = 0; i < 4; ++i) { const float A = Clock * 2.1f + static_cast<float>(i) * Pi * .5f; const Vec3 E = P + X * (std::cos(A) * .95f) + Y * (std::sin(A) * .95f); if (bBolt) Arc(Out.Glow, Eye, P, E, .22f, .05f, .9f * Far, C, I.Id * 17u + static_cast<uint32_t>(i) * 101u); else Sprite(Out.Glow, X, Y, E, .10f, Gold.WithAlpha(.9f * Far)); }
				Ribbon(Out.Glow, Eye, { P + Up * -1.f, P + Up * 3.f, P + Up * 9.f }, { .5f, .45f, .2f }, { .32f * Far, .20f * Far, 0.f }, C);
			}
		}

		// two pillars of light that mark the two roads
		if (const float K = G.ForkShown(); K > 0.f) for (int s = 0; s < 2; ++s) { const Road R = s ? Road::Underworld : Road::Ocean; const Colour C = s ? Violet : Teal; const float On = (G.ForkLean() == (s ? 1 : -1) ? 1.f : .55f) * K; for (int i = 0; i < 3; ++i) { const Spot P = Course::On(R, 26.f + 13.f * static_cast<float>(i)); for (float e : { -4.9f, 4.9f }) { const Vec3 B = P.Local(e, 0.f); Ribbon(Out.Glow, Eye, { B, B + Up * 5.f, B + Up * 15.f }, { .5f, .42f, .2f }, { .75f * On, .45f * On, 0.f }, C); } } }

		// what the Hydra is about to do
		const Battle& B = G.Foe();
		if (B.Warn.bOn) { const float Beat = .55f + .45f * std::sin(Clock * (9.f + 12.f * B.Warn.Heat)); for (int l = -1; l <= 1; ++l) { const bool bBad = B.Warn.Lane[l + 1]; if (!bBad && !(B.Warn.Lane[0] && B.Warn.Lane[2]) && !(B.Warn.Lane[1] && (B.Warn.Lane[0] || B.Warn.Lane[2]))) continue; const float Lx = static_cast<float>(l) * Course::LaneWidth; const Colour C = bBad ? Red.WithAlpha((.35f + .5f * B.Warn.Heat) * (.65f + .35f * Beat)) : Gold.WithAlpha(.55f); Lane(G, Out.Glow, G.S - 2.5f, G.S + 20.f, Lx, 1.28f, C); for (int i = 0; i < 4; ++i) { const float T = Clock * (bBad ? -.9f : .9f) + static_cast<float>(i) * .25f, K = T - std::floor(T); const Spot P = Course::Where(G.S + 2.f + 15.f * K, G.Branch); const float A = std::sin(Pi * K), D = bBad ? -1.f : 1.f; Ribbon(Out.Glow, Eye + Up * 60.f, { P.Local(Lx - .7f, .1f, -.5f * D), P.Local(Lx, .1f, .5f * D), P.Local(Lx + .7f, .1f, -.5f * D) }, { .12f, .15f, .12f }, { A, A, A }, bBad ? Orange : White); } } }
		if (B.SlideIn < 2.5f)
		{	// jaws right across the road: a red line at the height of her head, and arrows that point under it
			const Battle& Hy = B; const float Beat = .55f + .45f * std::sin(Clock * (9.f + 14.f * Hy.Warn.Heat)), A = (.3f + .6f * Hy.Warn.Heat) * (.6f + .4f * Beat); const Spot P = Course::Where(G.S + 3.4f, G.Branch); for (float y : { 1.55f, 2.05f }) Ribbon(Out.Glow, Eye, { P.Local(-5.f, y), P.Local(0.f, y), P.Local(5.f, y) }, { .05f, .12f, .05f }, { 0.f, A, 0.f }, Red); Sprite(Out.Glow, P.Right * 5.f, Up * .55f, P.Local(0.f, 1.8f), 1.f, Red.WithAlpha(.55f * A));
			for (int l = -1; l <= 1; ++l) { const float T = Clock * 1.6f + .2f * static_cast<float>(l), K = T - std::floor(T), y = 1.5f - .9f * K, x = static_cast<float>(l) * Course::LaneWidth, a = std::sin(Pi * K); Ribbon(Out.Glow, Eye, { P.Local(x - .45f, y + .34f), P.Local(x, y), P.Local(x + .45f, y + .34f) }, { .07f, .10f, .07f }, { a, a, a }, Gold); }
		}
		if (B.Fire.bOn && B.Fire.bStone)
		{	// the road itself coming at her: light along its edge, and slabs that jump as it passes under them
			const Spot P = Course::Where(B.Fire.S, G.Branch); std::vector<Vec3> Top, Low; std::vector<float> Wd, Lo; for (int i = 0; i < 13; ++i) { const float U = static_cast<float>(i) / 6.f - 1.f; Top.push_back(P.Local(U * 4.3f, .62f + .14f * std::sin(Clock * 21.f + U * 9.f))); Low.push_back(P.Local(U * 4.3f, .12f, .4f)); Wd.push_back(.16f); Lo.push_back(.85f); } Ribbon(Out.Glow, Eye, Top, Wd, Lo, Gold); for (float& W : Wd) W = .55f; for (float& A : Lo) A = .40f; Ribbon(Out.Glow, Eye, Low, Wd, Lo, Orange); Lane(G, Out.Glow, B.Fire.S - 9.f, B.Fire.S + 1.f, 0.f, 4.3f, Orange.WithAlpha(.50f));
			for (int i = 0; i < 16; ++i) { const float U = (static_cast<float>(i) + .5f) / 8.f - 1.f, Hp = Hash(static_cast<uint32_t>(i) + static_cast<uint32_t>(Clock * 9.f) * 31u); Sprite(Out.Dust, X, Y, P.Local(U * 4.3f, .3f + .5f * Hp, .8f * Hp), .55f + .35f * Hp, Stone.WithAlpha(.42f)); }
		}
		else if (B.Fire.bOn)
		{
			const Spot P = Course::Where(B.Fire.S, G.Branch); const float In = Smooth01(B.Fire.Age * 5.f), Base = B.Fire.bHigh ? 1.55f : .05f, S = B.Fire.bHigh ? .80f : .66f;
			for (int i = 0; i < 12; ++i) { const float U = static_cast<float>(i) / 11.f; Fire(Out, X, Y, P.Local((U * 2.f - 1.f) * 4.2f, Base + .1f * std::sin(Clock * 13.f + U * 9.f)), S, In, U * 5.3f); if (B.Fire.bHigh) Sprite(Out.Glow, X, Y, P.Local((U * 2.f - 1.f) * 4.2f, 2.5f), .7f, Orange.WithAlpha(.5f * In)); }
			Lane(G, Out.Glow, B.Fire.S - 7.f, B.Fire.S + 2.f, 0.f, 4.3f, Orange.WithAlpha(.5f * In));
		}
		if (G.Id == LevelNight && G.Giant.bShown)
		{
			const Talos& D = G.Giant; const Colour Iris = Lerp(Colour(1.f, .16f, .05f), Colour(1.f, .76f, .30f), D.Kind_);
			for (int i = 0; i < 2; ++i) { const Vec3 E = D.Eye(i), W = D.Turn[GHead].Rotate(Vec3(i ? .25f : -.25f, 0.f, 1.f)); const float Gap = (E - Eye).Length(), See = Clamp01(Dot(W, Unit(Eye - E)) * 2.f) * D.Awake * (.45f + .55f * Clamp01((Gap - 8.f) / 30.f)), Away_ = Gap * .0035f; if (See <= .01f) continue; Sprite(Out.Glow, X, Y, E, .34f + Away_, White.WithAlpha(.75f * See)); Sprite(Out.Glow, X, Y, E, .62f + 2.6f * Away_ + .35f * D.Menace, Iris.WithAlpha(.85f * See)); Sprite(Out.Glow, X * 2.6f, Y * .35f, E, .8f + 2.8f * Away_, Iris.WithAlpha(.34f * See)); }
			if (D.Breathing > .05f) { const Vec3 Lips = D.Mouth(); Sprite(Out.Glow, X, Y, Lips, 1.6f + 2.2f * D.Breathing, Orange.WithAlpha(.75f * D.Breathing)); Sprite(Out.Glow, X, Y, Lips, .8f, Colour(1.f, .9f, .6f, D.Breathing)); }
			for (int i = 0; i < 3; ++i) { Vec3 W; const Vec3 P = D.Nail(i, W); const float See = Clamp01(Dot(W, Unit(Eye - P)) * 1.8f); if (See <= .01f) continue; const float Beat = .75f + .25f * std::sin(Clock * 6.f + static_cast<float>(i)); if (D.bNail[i]) { if (D.Awake > .1f) { const bool bNext = i == D.Round; Sprite(Out.Glow, X, Y, P + W * .4f, bNext ? 2.0f * Beat : 1.1f, Cyan.WithAlpha((bNext ? .60f : .30f) * See * D.Awake)); Sprite(Out.Glow, X, Y, P + W * .5f, .45f, White.WithAlpha(.7f * See * D.Awake)); } } else { Sprite(Out.Glow, X, Y, P, 1.5f * Beat, Orange.WithAlpha(.70f * See)); Sprite(Out.Glow, X, Y, P, .55f, Colour(1.f, .9f, .5f, .9f * See)); } }
			for (const Talos::Stone& N : D.Rocks) if (N.bOn) Sprite(Out.Glow, X, Y, N.P, 1.6f * N.Size, Orange.WithAlpha(N.bFree ? .30f : .0f));
			if (G.Now == State::Won && G.IsHome() && G.StateFor > .6f) { const Vec3 P = D.Palm(); Fire(Out, X, Y, P, 1.9f, 1.f, 3.f); Sprite(Out.Glow, X, Y, P + Up * 2.f, 9.f, Orange.WithAlpha(.34f)); for (int i = 0; i < 2; ++i) { const float A = Clock * .5f + Pi * static_cast<float>(i); const Vec3 W(std::cos(A), .02f, std::sin(A)); Ribbon(Out.Glow, Eye, { P + Up * 2.f + W * 2.f, P + Up * 2.f + W * 40.f, P + Up * 2.f + W * 120.f }, { .7f, 3.f, 8.f }, { .42f, .20f, 0.f }, Gold); } }
		}
		for (const HydraHead& D : G.Boss.Heads) if (D.bShown && !D.bLimp && D.Bind <= 0.f) for (float s : { -1.f, 1.f })
		{	// its eyes burn, and burn brighter before it strikes
			const Vec3 E = D.At[HydraJoints - 2] + D.Turn[HydraJoints - 2].Rotate(Vec3(.68f * s, -.15f, 2.22f)) * D.Size[HydraJoints - 2], Out_ = D.Turn[HydraJoints - 2].Rotate(Vec3(s, .1f, .55f)); const float See = Clamp01(Dot(Unit(Out_), Unit(Eye - E)) * 2.2f); if (See <= 0.f) continue; Sprite(Out.Glow, X, Y, E, .16f + .10f * D.Glow, Colour(1.f, .92f, .55f, See)); Sprite(Out.Glow, X, Y, E, .55f + .8f * D.Glow, Orange.WithAlpha((.30f + .5f * D.Glow) * See));
		}
		for (const HydraHead& D : G.Boss.Heads) if (D.bShown && D.Glow > .03f) { const Quat T = D.Turn[HydraJoints - 2]; const Vec3 J = D.At[HydraJoints - 1], Mouth = J + T.Rotate(Vec3(0.f, -.1f, 1.3f)); Sprite(Out.Glow, X, Y, Mouth, .9f + 1.3f * D.Glow, Orange.WithAlpha(.6f * D.Glow)); if (D.Glow > .55f) for (int i = 0; i < 9; ++i) { const float A = Clock * 3.f + static_cast<float>(i) / 9.f, K = A - std::floor(A); Sprite(Out.Glow, X, Y, Mouth + T.Rotate(Vec3(.5f * std::sin(static_cast<float>(i) * 7.f + Clock * 9.f) * K, -.2f * K, 7.f * K)), .35f + 1.5f * K, Lerp(Colour(1.f, .8f, .4f), Red, K).WithAlpha(D.Glow * .8f * (1.f - K))); } }

		// ---- wings: two long ribbons of gold from her heels, and streaks of wind
		if (G.Fly > .02f || G.Surf > .02f)
		{
			const float Wind = std::max(G.Fly, G.Surf); const bool bSea = G.Surf > G.Fly; const struct { float X, Y, Wide; Colour C; } Trails[6] = { { -.34f, .30f, .060f, bSea ? Teal : Gold }, { .34f, .30f, .060f, bSea ? Teal : Gold }, { -.50f, .46f, .024f, White }, { .50f, .46f, .024f, White }, { -.15f, .18f, .030f, bSea ? Cyan : Orange }, { .15f, .18f, .030f, bSea ? Cyan : Orange } };
			for (int j = 0; j < 6; ++j)
			{
				std::vector<Vec3> P; std::vector<float> W, Br; const float J = static_cast<float>(j), Out_ = bSea ? 3.4f : 1.f;
				for (int i = 0; i < 26; ++i) { const float K = static_cast<float>(i) / 25.f, R = 1.f - K, Lag = R * .46f; const Past A = PathAt(Lag); const float When = Clock - Lag; P.push_back(G.World(A.X + Trails[j].X * Out_ * (1.f + .5f * R) + .10f * std::sin(When * 7.f + J * 2.1f) * R, A.Y + Trails[j].Y + (bSea ? 1.25f * G.Surf : 0.f) * (1.f - .6f * R) + .09f * std::sin(When * 9.f + J) * R, std::min(A.S, G.S) - .55f)); W.push_back(Trails[j].Wide * std::sin(Pi * std::min(1.f, .06f + K * .80f)) + .001f); Br.push_back(.85f * K * Wind); }
				Ribbon(Out.Glow, Eye, P, W, Br, Trails[j].C);
			}
			if (!bSea) for (int s = -1; s <= 1; s += 2) Sprite(Out.Glow, X, Y, F.Local(G.X.x + .22f * static_cast<float>(s), G.Y + .45f, -.7f), .75f, Gold.WithAlpha(.30f * Wind));
		}
		// ---- the shield: a green ring of light round it, one bead for each blow it can still take
		if (G.Guard > .02f) for (const Prop& T : G.Props()) if (T.Key == 0)
		{
			const float Hot = std::max(0.f, 1.f - G.Stoned * 1.8f); Sprite(Out.Glow, X, Y, T.P + Up * (.9f * Hot), 1.1f + .9f * Hot, Venom.WithAlpha((.13f + .6f * Hot) * G.Guard));
			for (int i = 0; i < G.Stones; ++i) { const float A = Clock * 2.6f + 2.f * Pi * static_cast<float>(i) / 3.f; const Vec3 E = T.P + T.Turn.Rotate(Vec3(std::cos(A) * .60f, std::sin(A) * .60f, .06f)); Sprite(Out.Glow, X, Y, E, .16f, Venom.WithAlpha(.95f * G.Guard)); Sprite(Out.Glow, X, Y, E, .06f, White.WithAlpha(.95f * G.Guard)); }
		}

		// ---- lightning dash ----
		const float Dash = G.Dash * (1.f - G.Surf); constexpr int N = 7;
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
