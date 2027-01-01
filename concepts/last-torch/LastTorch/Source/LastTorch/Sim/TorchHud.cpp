#include "TorchHud.h"

namespace Torch
{
	static const Colour Ink(.070f, .055f, .130f), White(1.f, 1.f, 1.f), Cream(1.f, .95f, .84f), Gold(1.f, .78f, .25f), Orange(1.f, .48f, .12f), Red(.95f, .22f, .16f), Teal(.06f, .72f, .74f), Violet(.49f, .28f, .86f), Cyan(.36f, .88f, 1.f), Grey(.55f, .53f, .62f), Night(.11f, .09f, .20f);
	constexpr float Pi = 3.14159265f, SwipeUnits = 60.f, TapSlop = 40.f;

	static float Hash(uint32_t N) { N = (N ^ 61u) ^ (N >> 16); N *= 9u; N ^= N >> 4; N *= 0x27d4eb2du; N ^= N >> 15; return static_cast<float>(N & 0xFFFFFFu) / 16777216.f; }
	/// 0 to 1 with a little overshoot, for things that pop onto the page.
	static float Pop(float T) { T = Clamp01(T) - 1.f; return 1.f + 2.7f * T * T * T + 1.7f * T * T; }
	static Colour Shade(const Colour& C, float K) { return { C.r * K, C.g * K, C.b * K, C.a }; }
	static Colour Tint(const Colour& C, float K) { return Lerp(C, Colour(1.f, 1.f, 1.f, C.a), K); }
	static TextStyle Style(Font F, float Size, Colour Fill = Ink, float Outline = 0.f, float Degrees = 0.f) { TextStyle S; S.Face = F; S.Size = Size; S.Fill = Fill; S.Outline = Outline; S.Degrees = Degrees; return S; }
	static float Ease(float T) { return Smooth01(T); }

	// ---- primitives ----

	void Hud::Tri(const Vertex& A, const Vertex& B, const Vertex& D)
	{
		if (Out->empty() || Out->back().bText) Out->push_back(DrawCmd());
		auto& V = Out->back().Verts; V.push_back(A); V.push_back(B); V.push_back(D);
	}

	void Hud::Quad(float Cx, float Cy, float W, float H, Colour Col, float Degrees)
	{
		const float R = Degrees * Pi / 180.f, Co = std::cos(R), Si = std::sin(R), X = W * 0.5f, Y = H * 0.5f;
		auto P = [&](float Dx, float Dy) { return Vertex{ Cx + Dx * Co - Dy * Si, Cy + Dx * Si + Dy * Co, Col }; };
		const Vertex A = P(-X, -Y), B = P(X, -Y), D = P(X, Y), E = P(-X, Y);
		Tri(A, B, D); Tri(A, D, E);
	}

	void Hud::Line(const std::string& S, float X, float Y, TextStyle St)
	{
		if (S.empty()) return;
		DrawCmd D; D.bText = true; D.Text = S; D.x = X; D.y = Y; D.Style = St;
		Out->push_back(D);
	}

	void Hud::Wrapped(const std::string& S, float X, float Y, float MaxWidth, TextStyle St)
	{
		std::vector<std::string> Lines; std::string Cur, WordBuf;
		auto Fits = [&](const std::string& L) { return !Measure || Measure(L, St.Face, St.Size) <= MaxWidth; };
		auto Flush = [&]() { if (WordBuf.empty()) return; const std::string Try = Cur.empty() ? WordBuf : Cur + " " + WordBuf; if (Cur.empty() || Fits(Try)) Cur = Try; else { Lines.push_back(Cur); Cur = WordBuf; } WordBuf.clear(); };
		for (char Ch : S) { if (Ch == ' ') Flush(); else WordBuf += Ch; }
		Flush(); if (!Cur.empty()) Lines.push_back(Cur);
		const float Step = St.Size * 1.16f; float Ly = Y - Step * (static_cast<float>(Lines.size()) - 1.f) * 0.5f;
		for (const std::string& L : Lines) { Line(L, X, Ly, St); Ly += Step; }
	}

	/// Rounded rectangle. A thin see-through rim keeps its edge smooth on every screen.
	void Hud::Round(float Cx, float Cy, float W, float H, float R, Colour Fill, float Degrees)
	{
		constexpr int Arc = 7; R = std::min(R, std::min(W, H) * .5f); const float T = Degrees * Pi / 180.f, Co = std::cos(T), Si = std::sin(T), Soft = 1.6f;
		std::vector<Vertex> In, Rim; const Colour None = Fill.WithAlpha(0.f);
		for (int q = 0; q < 4; ++q)
			for (int i = 0; i <= Arc; ++i)
			{
				const float A = (static_cast<float>(q) + static_cast<float>(i) / Arc) * Pi * .5f, X = std::cos(A), Y = std::sin(A), Mx = (q == 0 || q == 3 ? 1.f : -1.f) * (W * .5f - R), My = (q < 2 ? 1.f : -1.f) * (H * .5f - R);
				auto P = [&](float Rr, Colour C0) { const float Px = Mx + X * Rr, Py = My + Y * Rr; return Vertex{ Cx + Px * Co - Py * Si, Cy + Px * Si + Py * Co, C0 }; };
				In.push_back(P(R, Fill)); Rim.push_back(P(R + Soft, None));
			}
		const Vertex Mid{ Cx, Cy, Fill }; const size_t N = In.size();
		for (size_t i = 0; i < N; ++i) Tri(Mid, In[i], In[(i + 1) % N]);
		for (size_t i = 0; i < N; ++i) { const size_t j = (i + 1) % N; Tri(In[i], Rim[i], Rim[j]); Tri(In[i], Rim[j], In[j]); }
	}

	void Hud::Card(float Cx, float Cy, float W, float H, float R, Colour Fill, float Rim, float Degrees)
	{
		const float A = Fill.a; Round(Cx, Cy + 10.f, W + Rim * 2.f + 6.f, H + Rim * 2.f + 6.f, R + Rim + 3.f, Ink.WithAlpha(.28f * A), Degrees);
		if (Rim > 0.f) Round(Cx, Cy, W + Rim * 2.f, H + Rim * 2.f, R + Rim, Ink.WithAlpha(A), Degrees);
		Round(Cx, Cy, W, H, R, Fill, Degrees);
	}

	/// Big lettering: white or bright with a navy outline and a drop shadow, narrowed until it fits.
	void Hud::Title(const std::string& S, float X, float Y, float Size, Colour Fill, float Degrees, float MaxWidth)
	{
		if (Measure && MaxWidth > 0.f) { const float Have = Measure(S, Font::Display, Size); if (Have > MaxWidth) Size *= MaxWidth / Have; }
		const float Edge = std::max(3.f, Size * .07f); TextStyle Under = Style(Font::Display, Size, Ink.WithAlpha(Fill.a), Edge, Degrees);
		Line(S, X, Y + Size * .06f, Under); Line(S, X, Y, Style(Font::Display, Size, Fill, Edge, Degrees));
	}

	void Hud::Arrow(float X, float Y, float Dx, float Dy, float S, Colour Fill, float Alpha)
	{
		auto Shape = [&](float Grow, Colour Col)
		{
			auto P = [&](float Along, float Across) { return Vertex{ X + (Dx * Along - Dy * Across), Y + (Dy * Along + Dx * Across), Col }; };
			const float H = S * .62f + Grow, W = S * .24f + Grow * .8f; Tri(P(S * .62f + Grow * 1.5f, 0.f), P(-S * .05f - Grow * .8f, H), P(-S * .05f - Grow * .8f, -H));
			Tri(P(-S * .04f, W), P(-S * .60f - Grow, W), P(-S * .60f - Grow, -W)); Tri(P(-S * .04f, W), P(-S * .60f - Grow, -W), P(-S * .04f, -W));
		};
		Shape(S * .12f, Ink.WithAlpha(Alpha)); Shape(0.f, Fill.WithAlpha(Alpha));
	}

	void Hud::Rays(float X, float Y, float R0, float R1, int N, Colour A, Colour B, float Turn)
	{
		for (int i = 0; i < N; ++i)
		{
			const float T = Turn + 2.f * Pi * (static_cast<float>(i) + .5f * Hash(static_cast<uint32_t>(i) * 7u)) / static_cast<float>(N), W = Pi / static_cast<float>(N) * (.5f + .7f * Hash(static_cast<uint32_t>(i) + 90u)), Out1 = R1 * (.75f + .25f * Hash(static_cast<uint32_t>(i) + 31u)); const Colour& Q = i % 2 ? A : B;
			Tri({ X + std::cos(T) * R0, Y + std::sin(T) * R0, Q }, { X + std::cos(T - W) * Out1, Y + std::sin(T - W) * Out1, Q }, { X + std::cos(T + W) * Out1, Y + std::sin(T + W) * Out1, Q });
		}
	}

	void Hud::PushButton(const std::string& Id, const std::string& Label, float Cx, float Cy, float W, float H, Colour Fill, float Size, bool bEnabled)
	{
		Buttons.push_back({ Id, Cx - W * 0.5f, Cy - H * 0.5f, W, H, bEnabled });
		const bool bDown = Pressed == Id && bEnabled; const float R = std::min(34.f, H * .38f), Lip = std::min(14.f, H * .13f), Y = Cy + (bDown ? Lip * .7f : 0.f); if (!bEnabled) Fill = Grey;
		Round(Cx, Cy + Lip + 9.f, W + 18.f, H + 14.f, R + 7.f, Ink.WithAlpha(.25f)); Round(Cx, Cy + Lip * .5f, W + 14.f, H + 14.f + Lip, R + 7.f, Ink);
		Round(Cx, Cy + Lip, W, H, R, Shade(Fill, .68f)); Round(Cx, Y, W, H, R, Fill); Round(Cx, Y - H * .24f, W - 22.f, H * .36f, R * .7f, White.WithAlpha(.16f));
		TextStyle S = Style(Font::Display, Size, White, std::max(3.f, Size * .06f));
		if (Measure) { const float Have = Measure(Label, S.Face, S.Size); if (Have > W - 44.f) S.Size *= (W - 44.f) / Have; }
		Line(Label, Cx, Y, S);
	}

	void Hud::Disc(float Cx, float Cy, float R, Colour Col)
	{
		constexpr int N = 24;
		for (int i = 1; i < N - 1; ++i) { const float A = 2.f * Pi * i / N, B = 2.f * Pi * (i + 1) / N; Tri({ Cx + R, Cy, Col }, { Cx + std::cos(A) * R, Cy + std::sin(A) * R, Col }, { Cx + std::cos(B) * R, Cy + std::sin(B) * R, Col }); }
	}

	// ---- pages ----

	/// A teardrop of fire.
	void Hud::FlameIcon(float X, float Y, float R, float Life)
	{
		auto Drop = [&](float S, float Lift, Colour A, Colour B) { constexpr int N = 20; const float Sway = std::sin(Clock * 7.f) * .10f * S; Vertex Mid{ X, Y - Lift, A }; Vertex Was{}; for (int i = 0; i <= N; ++i) { const float T = 2.f * Pi * static_cast<float>(i) / N, H = std::cos(T), W = std::sin(T) * (H > 0.f ? 1.f - .72f * H * H : 1.f); const Vertex V{ X + W * S * .78f + (H > 0.f ? Sway * H * H : 0.f), Y - Lift - (H > 0.f ? H * 1.5f : H * .85f) * S, B }; if (i) Tri(Mid, Was, V); Was = V; } };
		const float S = R * (.72f + .28f * Life) * (1.f + .05f * std::sin(Clock * 19.f)); Drop(S + 7.f, 0.f, Ink, Ink); Drop(S, 0.f, Gold, Orange); Drop(S * .55f, -S * .22f, White, Gold);
	}

	void Hud::Edges(Colour C0)
	{
		if (C0.a <= .004f) return; const float X = C.W * .24f, Y = C.H * .17f; const Colour N = C0.WithAlpha(0.f);
		const Vertex A{ 0.f, 0.f, C0 }, B{ C.W, 0.f, C0 }, D{ C.W, C.H, C0 }, E{ 0.f, C.H, C0 }, a{ X, Y, N }, b{ C.W - X, Y, N }, d{ C.W - X, C.H - Y, N }, e{ X, C.H - Y, N };
		for (const auto& Q : { std::array<Vertex, 4>{ { A, B, b, a } }, std::array<Vertex, 4>{ { B, D, d, b } }, std::array<Vertex, 4>{ { D, E, e, d } }, std::array<Vertex, 4>{ { E, A, a, e } } }) { Tri(Q[0], Q[1], Q[2]); Tri(Q[0], Q[2], Q[3]); }
	}

	void Hud::Tick(const Game& G, const std::vector<Event>& Events, float Real)
	{
		if (G.Now != State::Paused) Clock += Real;
		for (const Event& E : Events) { if (E.Type == EventType::Sound && E.Text == "ember") Punch = 1.f; if (E.Type == EventType::Sound && E.Text == "hurt") Flash = 1.f; }
		Punch = std::max(0.f, Punch - Real * 5.f); Flash = std::max(0.f, Flash - Real * 2.2f); Shown += (G.Flame - Shown) * (1.f - std::exp(-7.f * Real)); Veil = std::max(0.f, Veil - Real * 2.f);
		if (G.Now == State::Running && G.StateFor < .05f && G.Checkpoint > 0.f) Veil = 1.f;
	}

	void Hud::Draw(const Game& G, const Canvas& InC, DrawList& O)
	{
		C = InC; Out = &O; Buttons.clear();
		const float Low = G.Now == State::Running ? Clamp01((.32f - G.Flame) * 4.f) : 0.f; Edges(Colour(.03f, .01f, .10f, .18f + .55f * Low * (.8f + .2f * std::sin(Clock * 5.f)))); Edges(Red.WithAlpha(.55f * Flash)); Edges(Cyan.WithAlpha(.26f * G.Dash));
		switch (G.Now)
		{
		case State::Title: DrawTitle(G); break;
		case State::Running: DrawRun(G); DrawFork(G); DrawNotice(G); break;
		case State::Paused: DrawRun(G); DrawPause(); break;
		case State::Fallen: DrawFallen(G); break;
		case State::Won: if (G.Dawn < 1.f || G.StateFor < 4.2f) DrawNotice(G); else DrawWon(G); break;
		}
		if (Veil > 0.f) Quad(C.W * .5f, C.H * .5f, C.W, C.H, Ink.WithAlpha(Veil));
		Out = nullptr;
	}

	void Hud::DrawRun(const Game& G)
	{
		const float Y = C.SafeTop + 92.f, X = C.W * .5f - 30.f, W = 560.f, In = Ease(G.StateFor * 2.f - (G.Checkpoint > 0.f ? -1.f : .6f)), Up = (1.f - In) * -220.f; if (In <= 0.f) return;
		const float F = Clamp01(Shown); const bool bLow = F < .3f;
		Round(X + 20.f, Y + Up + 6.f, W + 22.f, 62.f, 31.f, Ink.WithAlpha(.35f)); Round(X + 20.f, Y + Up, W + 14.f, 56.f, 28.f, Ink); Round(X + 20.f, Y + Up, W, 42.f, 21.f, Night);
		const float L = std::max(42.f, W * F), Cx = X + 20.f - W * .5f + L * .5f; const Colour Hot = bLow ? Lerp(Red, Orange, .5f + .5f * std::sin(Clock * 9.f)) : Orange; Round(Cx, Y + Up, L, 42.f, 21.f, Hot); Round(Cx, Y + Up - 8.f, std::max(10.f, L - 26.f), 12.f, 6.f, Tint(Gold, .35f).WithAlpha(.75f));
		FlameIcon(X - W * .5f + 8.f, Y + Up + 2.f, 46.f + 8.f * Punch, F);
		const std::string N = Thousands(G.Tally.Embers); Disc(X - W * .5f + 20.f, Y + Up + 84.f, 17.f, Ink); Disc(X - W * .5f + 20.f, Y + Up + 84.f, 12.f, Orange); Disc(X - W * .5f + 20.f, Y + Up + 84.f, 6.f, Tint(Gold, .6f));
		const float Tw = Measure ? Measure(N, Font::Hand, 46.f) : 40.f; Line(N, X - W * .5f + 48.f + Tw * .5f, Y + Up + 82.f, Style(Font::Hand, 46.f + 8.f * Punch, White, 5.f));
		// how far there is to go: a thread of road with the fork, the Hydra and the beacon on it
		if (!G.Boss.IsOn())
		{
			const float Px = X + 90.f, Pw = 330.f, Py = Y + Up + 84.f, K = Clamp01(G.S / Course::EndAt * (G.S < Course::MergeAt ? 1.35f : 1.f)); Round(Px, Py, Pw + 8.f, 16.f, 8.f, Ink.WithAlpha(.8f)); Round(Px - Pw * .5f + std::max(8.f, Pw * K) * .5f, Py, std::max(8.f, Pw * K), 8.f, 4.f, Gold); Disc(Px + Pw * .5f, Py, 15.f, Ink); Disc(Px + Pw * .5f, Py, 10.f, K > .98f ? Gold : Cream); Disc(Px - Pw * .5f + Pw * K, Py, 13.f, Ink); Disc(Px - Pw * .5f + Pw * K, Py, 9.f, Orange);
		}
		else if (G.Boss.Now != Hydra::Phase::Intro || G.Boss.T > 3.6f)
		{
			for (int i = 0; i < 3; ++i)
			{
				const HydraHead& H = G.Boss.Heads[static_cast<size_t>(i)]; const bool bOut = H.bOut || H.bLimp, bNow = !bOut && i == G.Boss.Round; const float Hx = X + 20.f + 112.f * static_cast<float>(i - 1), Hy = Y + Up + 102.f, R = bNow ? 40.f + 3.f * std::sin(Clock * 8.f) : 33.f; Disc(Hx, Hy, R + 6.f, Ink); Disc(Hx, Hy, R, bOut ? Grey : bNow ? Red : Teal);
				const Colour Eye = bOut ? Ink : Gold; for (float s : { -1.f, 1.f }) { Tri({ Hx + s * R * .12f, Hy + R * .16f, Eye }, { Hx + s * R * .66f, Hy - R * .30f, Eye }, { Hx + s * R * .58f, Hy + R * .12f, Eye }); } for (float s : { -.3f, .3f }) Tri({ Hx + s * R - R * .13f, Hy + R * .38f, White }, { Hx + s * R + R * .13f, Hy + R * .38f, White }, { Hx + s * R, Hy + R * .72f, White });
				if (bOut) { Quad(Hx, Hy, R * 2.1f, 11.f, Red, 45.f); Quad(Hx, Hy, R * 2.1f, 11.f, Red, -45.f); }
			}
		}
		if (G.Now == State::Running && !G.Boss.IsFinishing()) { const float Bx = C.W - 84.f, By = Y; Buttons.push_back({ "pause", Bx - 54.f, By - 54.f, 108.f, 108.f, true }); Disc(Bx, By, 48.f, Ink); Disc(Bx, By, 41.f, Night); Quad(Bx - 12.f, By, 11.f, 36.f, Cream); Quad(Bx + 12.f, By, 11.f, 36.f, Cream); }
	}

	void Hud::DrawNotice(const Game& G)
	{
		const Notice& N = G.Told; if (!N.IsOn()) return;
		const float In = Pop(N.Age * 5.5f), Gone = Clamp01((N.Life - N.Age) * 5.f), A = Gone * Clamp01(N.Age * 9.f); const Colour Tone = N.Tone == 1 ? Tint(Red, .18f) : N.Tone == 2 ? Gold : White; const bool bFork = G.ForkShown() > 0.f; const float Y = C.SafeTop + (bFork ? 262.f : 385.f);
		const float Width = C.W - 90.f; float Size = 104.f * (.55f + .45f * In); if (Measure) { const float Have = Measure(N.Big, Font::Display, 104.f); if (Have > Width) Size *= Width / Have; }
		Title(N.Big, C.W * .5f, Y, Size, Tone.WithAlpha(A), 0.f, Width);
		if (!N.Small.empty()) { const float W = std::min(C.W - 80.f, (Measure ? Measure(N.Small, Font::Hand, 50.f) : 500.f) + 76.f); Round(C.W * .5f, Y + 102.f, W, 78.f, 39.f, Ink.WithAlpha(.80f * A)); Line(N.Small, C.W * .5f, Y + 100.f, Style(Font::Hand, 50.f, Cream.WithAlpha(A))); }
		if (N.Show != Swipe::None)
		{	// the swipe to make, drawn where the thumb is
			const float Dx = N.Show == Swipe::Left ? -1.f : N.Show == Swipe::Right ? 1.f : 0.f, Dy = N.Show == Swipe::Up ? -1.f : N.Show == Swipe::Down ? 1.f : 0.f, Cx = C.W * .5f, Cy = C.H * .80f;
			for (int i = 0; i < 3; ++i) { const float T = Clock * 1.7f + static_cast<float>(i) / 3.f, K = T - std::floor(T); Arrow(Cx + Dx * (K - .5f) * 330.f, Cy + Dy * (K - .5f) * 300.f, Dx, Dy, 88.f + 34.f * K, N.Tone == 1 ? Tint(Gold, .2f) : White, A * std::sin(Pi * K)); }
		}
	}

	void Hud::DrawFork(const Game& G)
	{
		const float K = G.ForkShown(); if (K <= 0.f) return; const int Lean = G.ForkLean(); const float Y = C.SafeTop + 452.f;
		for (int s = -1; s <= 1; s += 2)
		{
			const bool bOn = Lean == s; const float W = C.W * .5f - 62.f, X = C.W * .5f + static_cast<float>(s) * (C.W * .25f - 2.f + (1.f - Pop(K)) * 620.f), B = bOn ? 1.04f : .95f; const Colour Col = s < 0 ? Teal : Violet; Card(X, Y, W * B, 196.f * B, 36.f, (bOn ? Tint(Col, .08f) : Shade(Col, .62f)).WithAlpha(.94f), bOn ? 9.f : 6.f); if (bOn) Round(X, Y - 82.f * B, W * B - 40.f, 10.f, 5.f, White.WithAlpha(.6f));
			Title(s < 0 ? "OCEAN" : "UNDERWORLD", X, Y - 34.f, 66.f, White, 0.f, W - 60.f); Line(s < 0 ? "Calm, lots of embers" : "Risky, hides a relic", X, Y + 34.f, Style(Font::Hand, 44.f, Cream)); Arrow(X + static_cast<float>(s) * (8.f * std::sin(Clock * 7.f)), Y + 148.f, static_cast<float>(s), 0.f, 92.f, bOn ? Gold : White, 1.f);
		}
	}

	void Hud::DrawTitle(const Game& G)
	{
		const float In = Ease(G.StateFor * 1.2f), X = C.W * .5f, Y = C.SafeTop + 250.f; Title("THE LAST", X, Y, 104.f, Cream.WithAlpha(In), 0.f, C.W - 160.f); Title("TORCH", X, Y + 158.f, 214.f, Gold.WithAlpha(In), 0.f, C.W - 130.f);
		const float By = C.H - C.SafeBottom - 250.f; const std::string S = "Every fire in the world has gone out. You stole the last one."; Round(X, By - 212.f, 830.f, 150.f, 40.f, Ink.WithAlpha(.70f * In)); Wrapped(S, X, By - 214.f, 760.f, Style(Font::Hand, 50.f, Cream.WithAlpha(In)));
		PushButton("run", "RUN", X, By, 560.f + 14.f * std::sin(Clock * 3.f), 156.f, Orange, 92.f); Line("Carry it home", X, By + 130.f, Style(Font::Hand, 46.f, Cream.WithAlpha(In), 5.f));
	}

	void Hud::DrawPause()
	{
		Quad(C.W * .5f, C.H * .5f, C.W, C.H, Ink.WithAlpha(.55f)); const float X = C.W * .5f, Y = C.H * .44f; Title("PAUSED", X, Y - 190.f, 130.f, Cream, 0.f, C.W - 160.f); PushButton("resume", "KEEP RUNNING", X, Y + 10.f, 700.f, 150.f, Orange, 66.f); PushButton("title", "LEAVE", X, Y + 200.f, 480.f, 124.f, Violet, 56.f);
	}

	void Hud::DrawFallen(const Game& G)
	{
		const float In = Ease((G.StateFor - .7f) * 2.f); if (In <= 0.f) return; Quad(C.W * .5f, C.H * .5f, C.W, C.H, Ink.WithAlpha(.50f * In)); const float X = C.W * .5f, Y = C.H * .36f; Title("YOUR FLAME", X, Y - 76.f, 118.f, Cream.WithAlpha(In), 0.f, C.W - 130.f); Title("WENT OUT", X, Y + 60.f, 118.f, Orange.WithAlpha(In), 0.f, C.W - 130.f);
		Wrapped(G.Boss.IsOn() || G.Checkpoint >= Course::MergeAt ? "The Hydra is still waiting. Watch for the red lanes." : "Embers keep it burning. Dodge what you can.", X, Y + 196.f, 820.f, Style(Font::Hand, 52.f, Cream.WithAlpha(In)));
		if (G.StateFor > 1.1f) { PushButton("retry", "LIGHT IT AGAIN", X, Y + 400.f, 740.f, 156.f, Orange, 68.f); Line(G.Checkpoint > 0.f ? "From the last crossroads" : "From the start", X, Y + 520.f, Style(Font::Hand, 44.f, Cream.WithAlpha(.9f))); }
	}

	void Hud::DrawWon(const Game& G)
	{
		const float T = G.StateFor - 4.2f, X = C.W * .5f, In = Ease(T * 2.f), Y = C.SafeTop + 210.f; Title("THE LIGHT", X, Y, 112.f, Cream.WithAlpha(In), 0.f, C.W - 130.f); Title("COMES HOME", X, Y + 128.f, 112.f, Gold.WithAlpha(In), 0.f, C.W - 110.f);
		const struct { const char* What; std::string How; } Rows[4] = { { "Embers", Thousands(G.Tally.Embers) }, { "Smashed", Thousands(G.Tally.Smashed) }, { "Perfect leaps", Thousands(G.Tally.Perfect) + " of 3" }, { "Times hit", Thousands(G.Tally.Hits) } }; const float Cy = C.H - C.SafeBottom - 590.f; Card(X, Cy, 800.f, 380.f, 40.f, Night.WithAlpha(.90f * In));
		for (int i = 0; i < 4; ++i) { const float A = Ease(T * 2.5f - .5f - .35f * static_cast<float>(i)), Ry = Cy - 126.f + 84.f * static_cast<float>(i); const float Lw = Measure ? Measure(Rows[i].What, Font::Hand, 52.f) : 200.f, Rw = Measure ? Measure(Rows[i].How, Font::Hand, 58.f) : 90.f; Line(Rows[i].What, X - 340.f + Lw * .5f, Ry, Style(Font::Hand, 52.f, Cream.WithAlpha(A))); Line(Rows[i].How, X + 340.f - Rw * .5f, Ry, Style(Font::Hand, 58.f, Gold.WithAlpha(A))); }
		if (T > 1.2f) PushButton("again", "RUN AGAIN", X, C.H - C.SafeBottom - 250.f, 640.f, 150.f, Orange, 76.f);
	}

	// ---- pointer ----

	void Hud::PointerDown(Game& G, float X, float Y)
	{
		(void)G; Pressed.clear(); StartX = X; StartY = Y; bTracking = false;
		for (auto B = Buttons.rbegin(); B != Buttons.rend(); ++B) if (X >= B->X - 10.f && X <= B->X + B->W + 10.f && Y >= B->Y - 10.f && Y <= B->Y + B->H + 10.f) { if (B->bEnabled) Pressed = B->Id; return; }
		bTracking = true;
	}

	void Hud::PointerMove(Game& G, float X, float Y)
	{
		if (!bTracking || G.Now != State::Running) return; const float Dx = X - StartX, Dy = Y - StartY; if (Dx * Dx + Dy * Dy < SwipeUnits * SwipeUnits) return;
		bTracking = false;                                   // fires as soon as the finger moves far enough, not on release
		if (std::fabs(Dx) > std::fabs(Dy)) G.OnSwipe(Dx > 0.f ? Swipe::Right : Swipe::Left); else G.OnSwipe(Dy > 0.f ? Swipe::Down : Swipe::Up);
	}

	void Hud::PointerUp(Game& G, float X, float Y)
	{
		const std::string Id = Pressed; const bool bTap = bTracking && std::fabs(X - StartX) < TapSlop && std::fabs(Y - StartY) < TapSlop; PointerCancel();
		if (!Id.empty()) { for (const Button& B : Buttons) if (B.Id == Id && B.bEnabled && X >= B.X - 30.f && X <= B.X + B.W + 30.f && Y >= B.Y - 30.f && Y <= B.Y + B.H + 30.f) { Press(G, Id); return; } return; }
		if (bTap && G.Now == State::Title) G.Begin();
	}

	void Hud::Press(Game& G, const std::string& Id)
	{
		if (Id == "run") G.Begin(); else if (Id == "again") { G.ToTitle(); Veil = 1.f; } else if (Id == "pause") G.Pause(); else if (Id == "resume") G.Resume(); else if (Id == "title") { G.ToTitle(); Veil = 1.f; } else if (Id == "retry") { G.Retry(); Veil = 1.f; }
	}

	void Hud::Confirm(Game& G) { for (const char* Id : { "run", "resume", "retry", "again" }) for (const Button& B : Buttons) if (B.Id == Id) { const std::string Copy = Id; Press(G, Copy); return; } }
	bool Hud::Back(Game& G) { if (G.Now == State::Running) { G.Pause(); return true; } if (G.Now == State::Paused) { G.Resume(); return true; } if (G.Now != State::Title) { G.ToTitle(); return true; } return false; }
}
