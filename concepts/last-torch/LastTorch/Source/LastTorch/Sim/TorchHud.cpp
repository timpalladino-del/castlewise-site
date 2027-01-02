#include "TorchHud.h"
#include <cstdio>

namespace Torch
{
	static const Colour Ink(.070f, .055f, .130f), White(1.f, 1.f, 1.f), Cream(1.f, .95f, .84f), Gold(1.f, .78f, .25f), Orange(1.f, .48f, .12f), Red(.95f, .22f, .16f), Teal(.06f, .72f, .74f), Violet(.49f, .28f, .86f), Cyan(.36f, .88f, 1.f), Grey(.55f, .53f, .62f), Night(.11f, .09f, .20f), Deep(.15f, .22f, .50f), Honey(1.f, .90f, .62f);
	constexpr float PicWide = 1216.f / 2160.f;         // how wide the painted pages are for their height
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
		if (Out->empty() || Out->back().bText || !Out->back().Pic.empty()) Out->push_back(DrawCmd());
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
	void Hud::Round(float Cx, float Cy, float W, float H, float R, Colour Fill, float Degrees, float Soft)
	{
		constexpr int Arc = 7; R = std::min(R, std::min(W, H) * .5f); const float T = Degrees * Pi / 180.f, Co = std::cos(T), Si = std::sin(T);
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

	void Hud::Lit(float Cx, float Cy, float W, float H, float R, Colour Top, Colour Foot)
	{
		const size_t Start = Out->empty() || Out->back().bText || !Out->back().Pic.empty() ? 0 : Out->back().Verts.size(); Round(Cx, Cy, W, H, R, Top); auto& V = Out->back().Verts;
		for (size_t i = Start; i < V.size(); ++i) { const float K = Clamp01((V[i].y - Cy) / H + .5f), A = V[i].C.a; const Colour Q = Lerp(Top, Foot, K); V[i].C = A <= 0.f ? Q.WithAlpha(0.f) : Q; }
	}

	void Hud::Gilt(float Cx, float Cy, float W, float H, float R, float Wide, float A)
	{
		A = A * A * A;      // the layers underneath arrive last, so nothing shows through while a page fades in
		const Colour Bright(1.f, .90f, .58f, A), Old(.58f, .33f, .10f, A); Round(Cx, Cy + 7.f, W + Wide * 2.f + 12.f, H + Wide * 2.f + 12.f, R + Wide + 6.f, Ink.WithAlpha(.30f * A)); Round(Cx, Cy, W + Wide * 2.f + 8.f, H + Wide * 2.f + 8.f, R + Wide + 4.f, Ink.WithAlpha(A));
		Lit(Cx, Cy, W + Wide * 2.f, H + Wide * 2.f, R + Wide, Bright, Old); Lit(Cx, Cy, W + Wide, H + Wide, R + Wide * .5f, Shade(Gold, .80f).WithAlpha(A), Colour(.96f, .70f, .28f, A)); Round(Cx, Cy, W + 3.f, H + 3.f, R + 1.5f, Ink.WithAlpha(A));
	}

	/// Dark marble in a golden frame, with laurels and waves at the corners: nine pieces, so that only the plain middle stretches.
	void Hud::Panel(float Cx, float Cy, float W, float H, float R, float A, bool bWaves)
	{
		(void)R; (void)bWaves; const float K = std::max(44.f, std::min(112.f, std::min(W, H) * .30f)), X[4] = { Cx - W * .5f, Cx - W * .5f + K, Cx + W * .5f - K, Cx + W * .5f }, Y[4] = { Cy - H * .5f, Cy - H * .5f + K, Cy + H * .5f - K, Cy + H * .5f }, U[4] = { 0.f, .152f, .848f, 1.f };
		Round(Cx, Cy + 10.f, W - 10.f, H - 10.f, 30.f, Ink.WithAlpha(.5f * A * A), 0.f, 30.f); const Colour Up(.92f, .84f, 1.f, A), Dn(.74f, .64f, .86f, A);
		for (int j = 0; j < 3; ++j) for (int i = 0; i < 3; ++i) { const Colour T = Lerp(Up, Dn, (Y[j] - Y[0]) / H), F = Lerp(Up, Dn, (Y[j + 1] - Y[0]) / H); Image("panel", X[i], Y[j], X[i + 1], Y[j + 1], U[i], U[j], U[i + 1], U[j + 1], T, T, F, F); }
	}

	void Hud::Stroke(const std::vector<std::array<float, 2>>& P, float Wide, Colour C0, Colour C1)
	{
		const size_t N = P.size(); if (N < 2) return; Vertex L0{}, R0{};
		for (size_t i = 0; i < N; ++i)
		{
			const auto& A = P[i ? i - 1 : 0]; const auto& B = P[std::min(N - 1, i + 1)]; const float Dx = B[0] - A[0], Dy = B[1] - A[1], D = std::max(.001f, std::sqrt(Dx * Dx + Dy * Dy)), K = static_cast<float>(i) / static_cast<float>(N - 1), G = Wide * .5f * (1.f - .55f * K); const Colour Q = Lerp(C0, C1, K);
			const Vertex L1{ P[i][0] - Dy / D * G, P[i][1] + Dx / D * G, Q }, R1{ P[i][0] + Dy / D * G, P[i][1] - Dx / D * G, Q }; if (i) { Tri(L0, R0, R1); Tri(L0, R1, L1); } L0 = L1; R0 = R1;
		}
	}

	/// The running waves of the road's edge.
	void Hud::Waves(float Cx, float Cy, float W, float S, Colour Col)
	{
		const int N = std::max(1, static_cast<int>(W / (S * 2.1f))); const float Step = W / static_cast<float>(N);
		for (int i = 0; i < N; ++i) { const float X = Cx - W * .5f + Step * (static_cast<float>(i) + .5f); std::vector<std::array<float, 2>> P; P.push_back({ X - Step * .62f, Cy + S * .42f }); for (int k = 0; k <= 13; ++k) { const float T = static_cast<float>(k) / 13.f, A = -2.7f + T * 6.6f, R = S * .52f * (1.f - .78f * T); P.push_back({ X + std::cos(A) * R, Cy + std::sin(A) * R }); } Stroke(P, S * .22f, Col, Col); }
	}

	void Hud::Laurel(float X, float Y, float S, float Side, float A)
	{
		const Colour Bright(1.f, .88f, .52f, A), Old(.74f, .46f, .14f, A); std::vector<std::array<float, 2>> Stem; for (int i = 0; i <= 10; ++i) { const float K = static_cast<float>(i) / 10.f; Stem.push_back({ X + Side * S * K, Y - S * .22f * std::sin(K * 1.9f) + S * .10f * K }); }
		auto Leaf = [&](float Px, float Py, float Ang, float L, float Grow, Colour C0, Colour C1) { const float Co = std::cos(Ang), Si = std::sin(Ang); auto V = [&](float Al, float Ac, Colour Q) { return Vertex{ Px + Side * (Al * Co - Ac * Si), Py + Al * Si + Ac * Co, Q }; }; const float H = L * .19f + Grow; const Vertex a = V(-Grow, 0.f, C1), b = V(L * .42f, H, C0), c = V(L + Grow * 1.6f, 0.f, C1), d = V(L * .42f, -H, C0); Tri(a, b, c); Tri(a, c, d); };
		for (int Pass = 0; Pass < 2; ++Pass)
		{
			Stroke(Stem, Pass ? S * .030f : S * .030f + 6.f, Pass ? Old : Ink.WithAlpha(A), Pass ? Old : Ink.WithAlpha(A));
			for (int i = 1; i <= 9; ++i) { const auto& P = Stem[static_cast<size_t>(i)]; const float K = static_cast<float>(i) / 10.f, L = S * .30f * (1.f - .35f * K), Tilt = -.30f + .55f * K; for (float U : { -1.f, 1.f }) Leaf(P[0], P[1], Tilt + U * (.72f - .25f * K), L, Pass ? 0.f : 3.f, Pass ? (U < 0.f ? Bright : Lerp(Bright, Old, .55f)) : Ink.WithAlpha(A), Pass ? Old : Ink.WithAlpha(A)); if (i == 9) Leaf(Stem.back()[0], Stem.back()[1], Tilt, L, Pass ? 0.f : 3.f, Pass ? Bright : Ink.WithAlpha(A), Pass ? Old : Ink.WithAlpha(A)); }
		}
	}

	void Hud::Rule(float X, float Y, float W, float A)
	{
		for (float s : { -1.f, 1.f }) { Laurel(X + s * 46.f, Y + 6.f, 118.f, s, A); const float X0 = X + s * 196.f, X1 = X + s * W * .5f; if (W > 420.f) for (int k = 0; k < 2; ++k) { const float H = k ? 2.2f : 5.f; const Colour Q = k ? Gold : Ink; Tri({ X0, Y - H, Q.WithAlpha(A) }, { X1, Y, Q.WithAlpha(0.f) }, { X0, Y + H, Q.WithAlpha(A) }); } }
		if (A > .6f) FlameIcon(X, Y + 6.f, 24.f, A);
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
		const float Edge = std::max(3.f, Size * .07f); TextStyle Under = Style(Font::Display, Size, Ink.WithAlpha(Fill.a * Fill.a * Fill.a), Edge, Degrees);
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

	/// A golden plaque with laurels at its ends. The enamel in it takes the colour.
	void Hud::PushButton(const std::string& Id, const std::string& Label, float Cx, float Cy, float W, float H, Colour Fill, float Size, bool bEnabled)
	{
		Buttons.push_back({ Id, Cx - W * 0.5f, Cy - H * 0.5f, W, H, bEnabled }); const bool bDown = Pressed == Id && bEnabled, bOn = bKeys && Focus == Id, bMain = Fill.r > .9f; const float G = .5f + .5f * std::sin(Clock * 4.f), K = bDown ? .965f : bOn ? 1.025f : 1.f, w = W * K, h = H * K; if (!bEnabled) Fill = Grey;
		if (bOn) Round(Cx, Cy, w - 40.f, h - 24.f, h * .4f, Gold.WithAlpha(.55f + .30f * G), 0.f, 46.f); else if (bMain) Round(Cx, Cy, w - 40.f, h - 24.f, h * .4f, Orange.WithAlpha(.16f + .20f * G), 0.f, 54.f);
		Round(Cx, Cy + 12.f, w - h * .7f, h - 12.f, h * .35f, Ink.WithAlpha(.5f), 0.f, 18.f);
		const float Cap = h * .60f, X[4] = { Cx - w * .5f, Cx - w * .5f + Cap, Cx + w * .5f - Cap, Cx + w * .5f }, U[4] = { 0.f, Cap / h * 260.f / 1440.f, 1.f - Cap / h * 260.f / 1440.f, 1.f }; const float Lum = bDown ? .78f : 1.f; const Colour Top = Shade(Tint(Fill, .10f), Lum), Foot = Shade(bMain ? Lerp(Fill, Red, .45f) : Shade(Fill, .62f), Lum), Rim = Shade(White, Lum * (bEnabled ? 1.f : .6f));
		for (int i = 0; i < 3; ++i) Image("fill", X[i], Cy - h * .5f, X[i + 1], Cy + h * .5f, U[i], 0.f, U[i + 1], 1.f, Top, Top, Foot, Foot);
		for (int i = 0; i < 3; ++i) Image("rim", X[i], Cy - h * .5f, X[i + 1], Cy + h * .5f, U[i], 0.f, U[i + 1], 1.f, Rim, Rim, Rim, Rim);
		TextStyle S = Style(Font::Display, Size * K, bMain ? White : Honey, std::max(3.f, Size * .06f)); const float Room = w - h * 1.02f; if (Measure) { const float Have = Measure(Label, S.Face, S.Size); if (Have > Room) S.Size *= Room / Have; }
		Line(Label, Cx, Cy - h * .004f, S);
	}

	// ---- painted pictures ----

	void Hud::Image(const char* Pic, float X0, float Y0, float X1, float Y1, float U0, float V0, float U1, float V1, Colour A, Colour B, Colour D, Colour E)
	{
		if (Out->empty() || Out->back().bText || Out->back().Pic != Pic) { Out->push_back(DrawCmd()); Out->back().Pic = Pic; }
		const Vertex a{ X0, Y0, A, U0, V0 }, b{ X1, Y0, B, U1, V0 }, d{ X1, Y1, D, U1, V1 }, e{ X0, Y1, E, U0, V1 }; auto& V = Out->back().Verts; for (const Vertex& Q : { a, b, d, a, d, e }) V.push_back(Q);
	}

	void Hud::Backdrop(const char* Pic, float Zoom, float U, float V, float A)
	{
		const float Is = C.W / C.H; const bool bWide = Is > PicWide * 1.15f; const Colour Q = White.WithAlpha(A), N = White.WithAlpha(0.f);
		auto Crop = [&](float X0, float X1, float Du, float Dv, Colour L, Colour R) { const float u = std::max(Du * .5f, std::min(1.f - Du * .5f, U)), v = std::max(Dv * .5f, std::min(1.f - Dv * .5f, V)); Image(Pic, X0, 0.f, X1, C.H, u - Du * .5f, v - Dv * .5f, u + Du * .5f, v + Dv * .5f, L, R, R, L); };
		if (!bWide) { const float Du = std::min(1.f, Is / PicWide), Dv = std::min(1.f, PicWide / Is); Crop(0.f, C.W, Du / Zoom, Dv / Zoom, Q, Q); }
		else
		{	// a wide window: the whole picture in the middle, melting into a dark echo of itself
			const Colour Dk(.16f, .14f, .22f, A); Crop(0.f, C.W, 1.f / Zoom, PicWide / Is / Zoom, Dk, Dk); const float W = C.H * PicWide, X0 = (C.W - W) * .5f, E = W * .10f, Du = 1.f / Zoom, Dv = 1.f / Zoom, u = std::max(Du * .5f, std::min(1.f - Du * .5f, U)) - Du * .5f, v = std::max(Dv * .5f, std::min(1.f - Dv * .5f, V)) - Dv * .5f;
			const float Xs[4] = { 0.f, E, W - E, W }; for (int i = 0; i < 3; ++i) { const Colour L = i == 0 ? N : Q, R = i == 2 ? N : Q; Image(Pic, X0 + Xs[i], 0.f, X0 + Xs[i + 1], C.H, u + Du * Xs[i] / W, v, u + Du * Xs[i + 1] / W, v + Dv, L, R, R, L); }
		}
		Mark();
	}

	/// What a page holds rises into place, the top first.
	void Hud::Glide(float T)
	{
		if (T > 1.f) return; auto K = [&](float Y) { return Ease(T * 3.4f - .9f * Clamp01(Y / C.H)); };
		for (size_t i = From; i < Out->size(); ++i) { DrawCmd& D = (*Out)[i]; if (D.bText) { const float k = K(D.y); D.y += (1.f - k) * 54.f; D.Style.Fill.a *= k; } else for (Vertex& V : D.Verts) { const float k = K(V.y); V.y += (1.f - k) * 54.f; V.C.a *= k; } }
	}

	void Hud::Fade(float Y0, float Y1, float A0, float A1) { const Vertex a{ 0.f, Y0, Ink.WithAlpha(A0) }, b{ C.W, Y0, Ink.WithAlpha(A0) }, d{ C.W, Y1, Ink.WithAlpha(A1) }, e{ 0.f, Y1, Ink.WithAlpha(A1) }; Tri(a, b, d); Tri(a, d, e); }
	void Hud::Soft(float X, float Y, float R, Colour Q) { constexpr int N = 16; const Vertex M{ X, Y, Q }; const Colour Z = Q.WithAlpha(0.f); for (int i = 0; i < N; ++i) { const float a = 2.f * Pi * i / N, b = 2.f * Pi * (i + 1) / N; Tri(M, { X + std::cos(a) * R, Y + std::sin(a) * R, Z }, { X + std::cos(b) * R, Y + std::sin(b) * R, Z }); } }

	/// Sparks that rise through the page.
	void Hud::Embers(int N, float A)
	{
		for (int i = 0; i < N; ++i) { const uint32_t n = static_cast<uint32_t>(i) * 5u + 11u; const float Sp = .035f + .07f * Hash(n), P = Clock * Sp + Hash(n + 1u), K = P - std::floor(P), X = Hash(n + 2u) * C.W + std::sin(Clock * (.5f + Hash(n + 3u)) + 6.f * Hash(n + 4u)) * 46.f, Y = C.H * (1.05f - 1.1f * K), R = 3.f + 5.f * Hash(n + 3u), a = A * std::sin(Pi * K) * (.65f + .35f * std::sin(Clock * 7.f + 9.f * Hash(n))); Soft(X, Y, R * 4.5f, Orange.WithAlpha(.28f * a)); Soft(X, Y, R, Lerp(Gold, White, .4f).WithAlpha(a)); }
	}

	void Hud::Scene(int L, float X, float Y, float W, float H, bool bLit)
	{
		const float Cu[5] = { .58f, .25f, .77f, .50f, .62f }, Cv[5] = { .205f, .432f, .522f, .682f, .865f }, Wu[5] = { .80f, .48f, .46f, .74f, .62f }; const size_t i = static_cast<size_t>(std::max(0, std::min(4, L))); const float Du = Wu[i], Dv = Du * H / W * PicWide; const Colour A = bLit ? White : Colour(.42f, .40f, .50f), B = bLit ? Colour(.62f, .58f, .70f) : Colour(.24f, .22f, .30f);
		Gilt(X, Y, W, H, 10.f, 6.f); Image("map", X - W * .5f, Y - H * .5f, X + W * .5f, Y + H * .5f, Cu[i] - Du * .5f, Cv[i] - Dv * .5f, Cu[i] + Du * .5f, Cv[i] + Dv * .5f, A, A, B, B);
	}

	void Hud::Head(const std::string& S) { const float X = C.W * .5f; Title(S, X, C.SafeTop + 106.f, 108.f, Gold, 0.f, std::min(C.W, 1080.f) - 150.f); Rule(X, C.SafeTop + 192.f, 760.f, 1.f); }
	void Hud::Thread(float Y, float W, float A) { const float X = C.W * .5f; for (float s : { -1.f, 1.f }) { Tri({ X, Y - 1.5f, Gold.WithAlpha(A) }, { X + s * W * .5f, Y, Gold.WithAlpha(0.f) }, { X, Y + 1.5f, Gold.WithAlpha(A) }); } }

	void Hud::RoundButton(const char* Id, float X, float Y, float R, int Icon)
	{
		Buttons.push_back({ Id, X - R, Y - R, R * 2.f, R * 2.f, true }); const bool bDown = Pressed == Id, bOn = bKeys && Focus == Id; if (bOn) Soft(X, Y, R * 2.1f, Gold.WithAlpha(.8f)); const float K = bDown ? .93f : 1.f, D = R * 1.72f * K; Gilt(X, Y, D, D, D * .5f, 6.f); Lit(X, Y, D, D, D * .5f, Tint(Deep, .16f), Shade(Deep, .5f));
		if (Icon == 0) Arrow(X - 3.f, Y, -1.f, 0.f, R * .95f * K, Honey, 1.f); else if (Icon == 1) { const float B = R * .30f * K; const float H_[3] = { .62f, .95f, .42f }; for (int i = 0; i < 3; ++i) { const float h = R * H_[i] * K; Round(X + static_cast<float>(i - 1) * (B + 5.f), Y + R * .42f * K - h * .5f, B, h, 4.f, i == 1 ? Gold : Honey); } } else if (Icon == 3) { Quad(X, Y, R * .95f * K, R * .20f, Honey, 45.f); Quad(X, Y, R * .95f * K, R * .20f, Honey, -45.f); } else Line("?", X, Y - 1.f, Style(Font::Hand, R * 1.25f * K, Honey));
	}

	void Hud::Disc(float Cx, float Cy, float R, Colour Col)
	{
		constexpr int N = 24;
		for (int i = 1; i < N - 1; ++i) { const float A = 2.f * Pi * i / N, B = 2.f * Pi * (i + 1) / N; Tri({ Cx + R, Cy, Col }, { Cx + std::cos(A) * R, Cy + std::sin(A) * R, Col }, { Cx + std::cos(B) * R, Cy + std::sin(B) * R, Col }); }
	}

	void Hud::Ring(float Cx, float Cy, float W, float H, float R) { const float G = 5.f + 3.f * std::sin(Clock * 6.f); Round(Cx, Cy, W + G * 2.f + 8.f, H + G * 2.f + 8.f, R + G + 4.f, Ink.WithAlpha(.8f)); Round(Cx, Cy, W + G * 2.f, H + G * 2.f, R + G, Gold); }
	void Hud::Dim(float A) { Quad(C.W * .5f, C.H * .5f, C.W, C.H, Ink.WithAlpha(A)); }
	float Hud::Left(const std::string& S, float X, float Y, const TextStyle& St) { const float W = Measure ? Measure(S, St.Face, St.Size) : St.Size * .5f * static_cast<float>(S.size()); Line(S, X + W * .5f, Y, St); return W; }

	float Hud::KeyCap(float Cx, float Cy, float S, const char* Word, Swipe Way, float Down, float A)
	{
		const float Text = S * .42f, W = Word && *Word ? std::max(S, (Measure ? Measure(Word, Font::Hand, Text) : 60.f) + S * .56f) : S, Lip = S * .13f, R = S * .22f, Y = Cy + Lip * .8f * Down;
		Round(Cx, Cy + Lip * .6f, W + S * .12f, S + S * .12f + Lip, R * 1.2f, Ink.WithAlpha(A)); Round(Cx, Cy + Lip, W, S, R, Colour(.62f, .56f, .50f, A)); Round(Cx, Y, W, S, R, Lerp(Cream, Gold, Down).WithAlpha(A)); Round(Cx, Y - S * .05f, W - S * .16f, S * .80f, R * .8f, Lerp(White, Tint(Gold, .45f), Down).WithAlpha(A));
		if (Way == Swipe::None) { Line(Word, Cx, Y - S * .06f, Style(Font::Hand, Text, Ink.WithAlpha(A))); return W; }
		const float Dx = Way == Swipe::Left ? -1.f : Way == Swipe::Right ? 1.f : 0.f, Dy = Way == Swipe::Up ? -1.f : Way == Swipe::Down ? 1.f : 0.f, H = S * .24f, B = S * .085f, X0 = Cx, Y0 = Y - S * .05f; const Colour K = Ink.WithAlpha(A);
		auto P = [&](float Al, float Ac) { return Vertex{ X0 + Dx * Al - Dy * Ac, Y0 + Dy * Al + Dx * Ac, K }; };
		Tri(P(H * 1.15f, 0.f), P(-H * .05f, H), P(-H * .05f, -H)); Tri(P(0.f, B), P(-H * 1.1f, B), P(-H * 1.1f, -B)); Tri(P(0.f, B), P(-H * 1.1f, -B), P(0.f, -B)); return W;
	}

	void Hud::MoveIcon(float Cx, float Cy, float S, Swipe Way, float A, bool bMoving)
	{
		const float T = Clock * 1.25f, K = T - std::floor(T), Go = bMoving ? Smooth01(K * 1.7f) : .75f, Seen = bMoving ? std::min(1.f, std::min(K * 8.f, (1.f - K) * 5.f)) : 1.f;
		if (bKeys) { KeyCap(Cx, Cy, S, "", Way, bMoving ? Clamp01(std::sin(Clock * 6.f) * 1.6f) : 0.f, A); return; }
		const float Dx = Way == Swipe::Left ? -1.f : Way == Swipe::Right ? 1.f : 0.f, Dy = Way == Swipe::Up ? -1.f : Way == Swipe::Down ? 1.f : 0.f, D = (Go - .5f) * S * .95f, X = Cx + Dx * D, Y = Cy + Dy * D;
		Arrow(Cx + Dx * S * .12f, Cy + Dy * S * .12f, Dx, Dy, S * .78f, Gold, A); Disc(X, Y, S * .24f, Ink.WithAlpha(A * Seen * .9f)); Disc(X, Y, S * .19f, White.WithAlpha(A * Seen));
	}

	void Hud::BoltIcon(float X, float Y, float S)
	{
		for (int k = 0; k < 2; ++k) { const float G = k ? 1.f : 1.16f; const Colour Q = k ? Tint(Cyan, .35f) : Ink; auto P = [&](float Px, float Py) { return Vertex{ X + Px * S * G, Y + Py * S * G, Q }; }; Tri(P(.18f, -.60f), P(-.34f, .10f), P(.06f, .10f)); Tri(P(-.18f, .62f), P(.34f, -.10f), P(-.06f, -.10f)); Tri(P(-.06f, -.10f), P(.06f, .10f), P(-.34f, .10f)); Tri(P(-.06f, -.10f), P(.34f, -.10f), P(.06f, .10f)); }
	}

	// ---- what is kept ----

	/// Is B the day after A? Both written as 20270131.
	static bool IsDayAfter(int A, int B)
	{
		const int Y = A / 10000, M = A / 100 % 100, D = A % 100; if (M < 1 || M > 12) return false; static const int Days[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 }; const int Long = Days[M - 1] + (M == 2 && ((Y % 4 == 0 && Y % 100) || Y % 400 == 0) ? 1 : 0);
		return B == (D < Long ? A + 1 : M < 12 ? Y * 10000 + (M + 1) * 100 + 1 : (Y + 1) * 10000 + 101);
	}

	std::string Prefs::Write() const
	{
		char B[360]; std::snprintf(B, sizeof B, "last %d\nruns %d\nday %d\ndaybest %d\nstreak %d\nmusic %d\nsound %d\neasy %d\nhints %d\nlearned %d\nembers %d\nflames %d\ncarried %d\nseen %d\nstory %d\nguide %d\n", Last, Runs, Day, DayBest, Streak, Music, Sound, bEasy ? 1 : 0, bHints ? 1 : 0, bLearned ? 1 : 0, BestEmbers, BestFlames, Carried, Seen, bStory ? 1 : 0, bGuide ? 1 : 0); std::string S = B;
		for (size_t L = 0; L < Board.size(); ++L) for (size_t i = 0; i < Board[L].size(); ++i) if (Board[L][i].Points > 0) { std::snprintf(B, sizeof B, "p%zu_%zu %d\nf%zu_%zu %d\n", L, i, Board[L][i].Points, L, i, Board[L][i].Flames); S += B; }
		return S;
	}
	int Prefs::Enter(int L, int Points, int Flames_)
	{
		auto& B = Board[static_cast<size_t>(L)]; if (Points <= 0) return -1; for (size_t i = 0; i < B.size(); ++i) if (Points > B[i].Points) { for (size_t k = B.size() - 1; k > i; --k) B[k] = B[k - 1]; B[i] = { Points, Flames_ }; return static_cast<int>(i); } return -1;
	}
	void Prefs::Read(const std::string& From)
	{
		auto Get = [&From](const char* K, int Low, int High, int Was) { const std::string Key = std::string(K) + " "; const size_t At = From.find(Key); if (At == std::string::npos || (At && From[At - 1] != '\n')) return Was; int V = Was; if (std::sscanf(From.c_str() + At + Key.size(), "%d", &V) != 1) return Was; return std::max(Low, std::min(High, V)); };
		Last = Get("last", -1, LevelCount - 1, Last); Runs = Get("runs", 0, 999999999, Runs); Day = Get("day", 0, 99991231, Day); DayBest = Get("daybest", 0, 999999999, DayBest); Streak = Get("streak", 0, 99999, Streak);
		Music = Get("music", 0, 10, Music); Sound = Get("sound", 0, 10, Sound); bEasy = Get("easy", 0, 1, bEasy) != 0; bHints = Get("hints", 0, 1, bHints) != 0; bLearned = Get("learned", 0, 1, bLearned) != 0; BestEmbers = Get("embers", 0, 999999, BestEmbers); BestFlames = Get("flames", 0, 3, BestFlames); bStory = Get("story", 0, 1, bStory) != 0; bGuide = Get("guide", 0, 1, bGuide) != 0;
		for (size_t L = 0; L < Board.size(); ++L) for (size_t i = 0; i < Board[L].size(); ++i) { const std::string K = std::to_string(L) + "_" + std::to_string(i); Board[L][i] = { Get(("p" + K).c_str(), 0, 999999999, 0), Get(("f" + K).c_str(), 0, 3, 0) }; }
		Seen = Get("seen", 0, (1 << FireCount) - 1, 0); Carried = Get("carried", -1, 999999, -1); if (Carried < 0) { Carried = 0; for (const auto& L : Board) for (const Entry& E : L) Carried += E.Points > 0 ? 45 : 0; }      // kept before there was a village: about what those runs brought home
	}

	// ---- pages ----

	void Hud::Show(Page P)
	{
		if (Open == Page::Village && P != Page::Village && Chosen.Seen != Chosen.Fires()) { Chosen.Seen = Chosen.Fires(); if (Host) Host("save"); }
		Open = P; PageFor = SelFor = 0.f; Said = 0; Focus.clear();
		if (P == Page::Village) { Spot_ = -1; const int New = Chosen.Fires() & ~Chosen.Seen; for (int I = 0; I < Prefs::FireCount; ++I) if (Chosen.IsLit(I) && (!New || (New >> I & 1))) Spot_ = I; if (Spot_ < 0) Spot_ = 0; Onward = bDaily ? -1 : Chosen.Last < 0 ? -1 : Onward >= 0 && Chosen.IsOpen(Onward) ? Onward : Chosen.After(Chosen.Last); Focus = Onward >= 0 ? "onward" : "again"; }
		if (P != Page::Map) return;
		int To = LevelTheft; for (int L = 0; L < LevelCount; ++L) if (Chosen.IsOpen(L) && !Chosen.Best(L)) { To = L; break; } else if (Chosen.IsOpen(L)) To = L; if (To == LevelDead && !Chosen.Best(LevelHydra) && Chosen.IsOpen(LevelHydra)) To = LevelHydra; if (To == LevelDead && Chosen.Best(LevelHydra) && !Chosen.Best(LevelNight)) To = LevelNight; Sel = To; Focus = "level:" + std::to_string(To); MapU = .6f; MapV = .12f;
	}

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

	static float FireWait(int K) { return .9f + 1.3f * static_cast<float>(K); }      // when the K-th new fire of the village takes light

	void Hud::Tick(const Game& G, const std::vector<Event>& Events, float Real)
	{
		Clock += Real; PageFor += Real; SelFor += Real;
		{ static const float At[5][2] = { { .600f, .232f }, { .155f, .527f }, { .836f, .500f }, { .470f, .735f }, { .645f, .858f } }; const auto& P = At[std::max(0, std::min(4, Sel))]; const float K = 1.f - std::exp(-3.2f * Real); MapU += (P[0] - MapU) * K; MapV += (P[1] - MapV) * K; }
		if (Open == Page::Story && (G.Now == State::Title)) { float At = .5f; for (int i = 0; i < 4; ++i) { const VoiceLine& V = Voices()[static_cast<size_t>(i)]; if (Said == i && PageFor > At) { ++Said; if (Host) Host((std::string("say:") + V.Id).c_str()); } At += V.Seconds + .25f; } }
		if (Open == Page::Village) { int K = 0; const int New = Chosen.Fires() & ~Chosen.Seen; for (int I = 0; I < Prefs::FireCount; ++I) if (New >> I & 1) { if (Said == K && PageFor > FireWait(K)) { ++Said; if (Host) Host(I == Prefs::GreatFire ? "say:fire" : "say:light"); } ++K; } }
		for (const Event& E : Events)
		{
			if (E.Type == EventType::Sound && E.Text.rfind("ember", 0) == 0) Punch = 1.f;
			if (E.Type == EventType::Sound && E.Text == "hurt") Flash = 1.f;
			if (E.Type == EventType::Sound && E.Text == "out") ++Fell;
			if (E.Type == EventType::Save && E.Text == "learned") { Chosen.bLearned = true; if (Host) Host("save"); }
			if (E.Type == EventType::Save && E.Text == "won") { Chosen.Last = G.Id; const int Had = Chosen.Fires(); Brought = G.Tally.Embers; Chosen.Carried = std::min(999999, Chosen.Carried + Brought); Chosen.BestEmbers = std::max(Chosen.BestEmbers, G.Tally.Embers); if (bDaily) { if (Chosen.Day != Today) { Chosen.Streak = IsDayAfter(Chosen.Day, Today) ? Chosen.Streak + 1 : 1; Chosen.Day = Today; Chosen.DayBest = 0; } Chosen.DayBest = std::max(Chosen.DayBest, static_cast<int>(std::min(999999999LL, G.Tally.Total()))); } if (G.Id == LevelHydra) Chosen.BestFlames = std::max(Chosen.BestFlames, FlamesFor(G)); Place = Chosen.Enter(G.Id, static_cast<int>(std::min(999999999LL, G.Tally.Total())), FlamesFor(G)); Newly = Chosen.Fires() & ~Had; BoardOf = G.Id; Fell = 0; if (Host) Host("save"); }
		}
		Punch = std::max(0.f, Punch - Real * 5.f); Flash = std::max(0.f, Flash - Real * 2.2f); Shown += (G.Flame - Shown) * (1.f - std::exp(-7.f * Real)); Veil = std::max(0.f, Veil - Real * 2.f);
	}

	void Hud::Draw(const Game& G, const Canvas& InC, DrawList& O)
	{
		C = InC; Out = &O; Buttons.clear();
		const float Low = G.Now == State::Running ? Clamp01((.32f - G.Flame) * 4.f) : 0.f; Edges(Colour(.03f, .01f, .10f, .18f + .55f * Low * (.8f + .2f * std::sin(Clock * 5.f)))); Edges(Red.WithAlpha(.55f * Flash)); Edges((G.Surf > .5f ? Teal : Cyan).WithAlpha(.26f * G.Dash)); Edges(Gold.WithAlpha(.16f * G.Fly)); Edges(Colour(.25f, 1.f, .45f, .5f * std::max(0.f, 1.f - G.Stoned * 2.5f)));
		if (Open != Page::None && (G.Now == State::Title || G.Now == State::Paused))
			switch (Open) { case Page::Story: DrawStory(); break; case Page::Lesson: DrawLesson(); break; case Page::Map: DrawMap(); break; case Page::Scores: DrawScores(); break; case Page::Village: DrawVillage(); break; case Page::Moves: DrawMoves(); break; case Page::HowTo: DrawHowTo(G); break; default: DrawSettings(); break; }
		else switch (G.Now)
		{
		case State::Title: DrawTitle(G); break;
		case State::Running: DrawRun(G); if (G.Ready > 0.f) DrawReady(G); else if (G.IsAsking()) DrawAsk(G); else { DrawFork(G); if (G.Opening > 0.f) DrawChapter(G); else DrawNotice(G); DrawKeys(G); } if (!G.IsAsking()) DrawCaption(G.Caption, C.H - C.SafeBottom - (bKeys ? 384.f : 190.f)); break;
		case State::Paused: DrawPause(G); break;
		case State::Fallen: DrawFallen(G); break;
		case State::Won: if (!G.IsLast()) DrawDone(G, G.StateFor - .9f); else if (!G.IsHome() || G.IsEnding()) DrawEnding(G); else { DrawDone(G, G.StateFor - Game::EndingFor); Quad(C.W * .5f, C.H * .5f, C.W, C.H, Ink.WithAlpha(1.f - Clamp01((G.StateFor - Game::EndingFor) * 2.f))); } break;
		}
		if (Veil > 0.f) Quad(C.W * .5f, C.H * .5f, C.W, C.H, Ink.WithAlpha(Veil));
		// the arrow keys always stand on something: the page's first button to begin with
		bool bHave = false; for (const Button& B : Buttons) bHave |= B.bStop && B.Id == Focus; if (!bHave && !(Open == Page::Map && Focus == "level:" + std::to_string(Sel))) { Focus.clear(); for (const Button& B : Buttons) if (B.bStop && B.bEnabled) { Focus = B.Id; break; } }
		Out = nullptr;
	}

	void Hud::DrawRun(const Game& G)
	{
		const float Y = C.SafeTop + 92.f, X = C.W * .5f - 30.f, W = 560.f, In = G.Opening > 0.f ? Ease(1.f - G.Opening / .7f) : Ease(G.StateFor * 2.f), Up = (1.f - In) * -220.f; if (In <= 0.f) return;
		const float F = Clamp01(Shown); const bool bLow = F < .3f;
		Gilt(X + 20.f, Y + Up, W, 42.f, 21.f, 6.f); Lit(X + 20.f, Y + Up, W, 42.f, 21.f, Shade(Night, .6f), Tint(Night, .10f));
		const float L = std::max(42.f, W * F), Cx = X + 20.f - W * .5f + L * .5f; const Colour Hot = bLow ? Lerp(Red, Orange, .5f + .5f * std::sin(Clock * 9.f)) : Orange; Lit(Cx, Y + Up, L, 40.f, 20.f, Lerp(Hot, Gold, .55f), Shade(Lerp(Hot, Red, .35f), .92f)); Lit(Cx, Y + Up - 9.f, std::max(10.f, L - 24.f), 14.f, 7.f, White.WithAlpha(.62f), White.WithAlpha(.05f)); for (int i = 1; i < 4; ++i) { const float Tx = X + 20.f - W * .5f + W * .25f * static_cast<float>(i); Quad(Tx, Y + Up + 10.f, 3.f, 20.f, Ink.WithAlpha(.28f)); } if (F > .12f) { const float Gl = Clock * .35f, Gx = (Gl - std::floor(Gl)) * (L + 160.f) - 80.f; for (int i = 0; i < 2; ++i) { const float A0 = std::max(20.f, std::min(L - 20.f, Gx)), A1 = std::max(20.f, std::min(L - 20.f, Gx + (i ? -60.f : 60.f))), Ox = X + 20.f - W * .5f; const Colour Cw = White.WithAlpha(.34f), C0 = White.WithAlpha(0.f); Tri({ Ox + A0, Y + Up - 18.f, Cw }, { Ox + A1, Y + Up - 18.f, C0 }, { Ox + A1, Y + Up + 18.f, C0 }); Tri({ Ox + A0, Y + Up - 18.f, Cw }, { Ox + A1, Y + Up + 18.f, C0 }, { Ox + A0, Y + Up + 18.f, Cw }); } }
		FlameIcon(X - W * .5f + 8.f, Y + Up + 2.f, 46.f + 8.f * Punch, F);
		if (!G.bTutorial)
		{	// the score, what multiplies it and how near the next step is, and the last thing that earned some
			const Score& Sc = G.Tally; const float Sx = X - W * .5f - 8.f, Sy = Y + Up + 88.f; const TextStyle Big = Style(Font::Display, 62.f + 5.f * Punch, White, 6.f); const float Tw = Left(Thousands(Sc.Total()), Sx, Sy, Big);
			const int Times = Sc.Times(); const Colour Hue_ = Times >= 7 ? Red : Times >= 5 ? Violet : Times >= 3 ? Orange : Teal; if (Times > 1) { const float Mx = Sx + Tw + 62.f; Gilt(Mx, Sy, 92.f, 58.f, 29.f, 4.f); Lit(Mx, Sy, 92.f, 58.f, 29.f, Tint(Hue_, .2f), Shade(Hue_, .6f)); Line("x" + std::to_string(Times), Mx, Sy - 2.f, Style(Font::Hand, 46.f, White, 5.f)); }
			const float Bw = 220.f, K = Sc.ToNext(); Round(Sx + Bw * .5f, Sy + 48.f, Bw + 8.f, 16.f, 8.f, Ink.WithAlpha(.75f)); if (K > .02f) Round(Sx + Bw * K * .5f, Sy + 48.f, std::max(8.f, Bw * K), 8.f, 4.f, Hue_);
			if (G.Last.Age < 1.1f && !G.Last.Text.empty() && G.ForkShown() <= 0.f) { const float A = Clamp01((1.1f - G.Last.Age) * 4.f), P = Pop(G.Last.Age * 6.f); const bool bClose = G.Last.Text == "CLOSE!" || G.Last.Text == "PERFECT!" || G.Last.Text == "KNOCKOUT!"; Left(G.Last.Text + "  +" + Thousands(G.Last.Points), Sx, Sy + 96.f - 10.f * G.Last.Age, Style(Font::Hand, (bClose ? 52.f : 42.f) * (.7f + .3f * P), (bClose ? Gold : Cream).WithAlpha(A), 5.f)); }
		}
		// how far there is to go in this level
		if (!G.Foe().IsOn())
		{
			const LevelInfo& Lv = Level(G.Id); const float To = G.bTutorial ? 322.f : G.IsLast() ? G.BossS() : Lv.To, Px = X + 205.f, Pw = 160.f, Py = Y + Up + 62.f, K = Clamp01((G.S - (G.bTutorial ? 0.f : Lv.From)) / (To - (G.bTutorial ? 0.f : Lv.From))); Round(Px, Py, Pw + 8.f, 16.f, 8.f, Ink.WithAlpha(.8f)); Round(Px - Pw * .5f + std::max(8.f, Pw * K) * .5f, Py, std::max(8.f, Pw * K), 8.f, 4.f, Gold); if (!G.bTutorial) for (const StageInfo& T : Stages()) if (T.Level == G.Id && T.At > Lv.From + 1.f) { const float Tx = Px - Pw * .5f + Pw * (T.At - Lv.From) / (To - Lv.From); Disc(Tx, Py, 9.f, Ink); Disc(Tx, Py, 6.f, G.S > T.At ? Gold : Grey); }      // the shrines on the way
			Disc(Px + Pw * .5f, Py, 15.f, Ink); Disc(Px + Pw * .5f, Py, 10.f, K > .98f ? Gold : Cream); Disc(Px - Pw * .5f + Pw * K, Py, 13.f, Ink); Disc(Px - Pw * .5f + Pw * K, Py, 9.f, Orange);
		}
		else if (G.Id == LevelNight)
		{	// the three nails, as they sit in him: two high, one low over the heart
			if (G.Giant.Now != Battle::Phase::Intro || G.Giant.T > Talos::Roar_ + .6f) for (int i = 0; i < 3; ++i)
			{
				const bool bIn = G.Giant.bNail[i], bNow = bIn && i == G.Giant.Round; const float Hx = X + 196.f + 92.f * static_cast<float>(i - 1), Hy = Y + Up + 88.f, R = bNow ? 34.f + 3.f * std::sin(Clock * 8.f) : 28.f; Disc(Hx, Hy, R + 6.f, Ink); Disc(Hx, Hy, R, bIn ? Colour(.72f, .42f, .20f) : Orange);
				if (bIn) { const Colour Co = bNow ? Cyan : Colour(.55f, .80f, .92f); Round(Hx, Hy - R * .42f, R * 1.1f, R * .34f, R * .15f, Co); Tri({ Hx - R * .24f, Hy - R * .28f, Co }, { Hx + R * .24f, Hy - R * .28f, Co }, { Hx, Hy + R * .78f, White }); }
				else { Disc(Hx, Hy, R * .62f, Gold); Disc(Hx, Hy, R * .30f, White); }
			}
		}
		else if (G.Boss.Now != Battle::Phase::Intro || G.Boss.T > Hydra::Roar_ + .6f)
		{
			for (int i = 0; i < 3; ++i)
			{
				const HydraHead& H = G.Boss.Heads[static_cast<size_t>(i)]; const bool bOut = H.bOut || H.bLimp, bNow = !bOut && i == G.Boss.Round; const float Hx = X + 196.f + 92.f * static_cast<float>(i - 1), Hy = Y + Up + 88.f, R = bNow ? 34.f + 3.f * std::sin(Clock * 8.f) : 28.f; Disc(Hx, Hy, R + 6.f, Ink); Disc(Hx, Hy, R, bOut ? Grey : bNow ? Red : Teal);
				const Colour Eye = bOut ? Ink : Gold; for (float s : { -1.f, 1.f }) { Tri({ Hx + s * R * .12f, Hy + R * .16f, Eye }, { Hx + s * R * .66f, Hy - R * .30f, Eye }, { Hx + s * R * .58f, Hy + R * .12f, Eye }); } for (float s : { -.3f, .3f }) Tri({ Hx + s * R - R * .13f, Hy + R * .38f, White }, { Hx + s * R + R * .13f, Hy + R * .38f, White }, { Hx + s * R, Hy + R * .72f, White });
				if (bOut) { Quad(Hx, Hy, R * 2.1f, 11.f, Red, 45.f); Quad(Hx, Hy, R * 2.1f, 11.f, Red, -45.f); }
			}
		}
		// the gift she is using, and how much of it is left
		if (!G.Foe().IsOn() && (G.IsDashing() || G.IsFlying() || G.HasShield()))
		{
			const bool bStone = G.HasShield() && !G.IsDashing() && !G.IsFlying(), bWings = G.IsFlying() && !G.IsDashing(); const float K = Clamp01(bStone ? G.StoneLeft / Game::StoneFor : bWings ? G.FlyLeft / Game::FlyFor : G.DashLeft / Game::DashFor), Px = X + 205.f, Py = Y + Up + 122.f; const Colour Hue_ = bStone ? Colour(.25f, 1.f, .45f) : bWings ? Gold : G.bSurf ? Teal : Cyan;
			Line(bStone ? "SHIELD" : bWings ? "WINGS" : G.bSurf ? "WAVE" : "LIGHTNING", Px, Py, Style(Font::Hand, 38.f, Tint(Hue_, .35f), 5.f));
			if (bStone) for (int i = 0; i < Game::StonesMost; ++i) { const float Dx = Px + 46.f * static_cast<float>(i - 1); Disc(Dx, Py + 42.f, 17.f, Ink); Disc(Dx, Py + 42.f, 11.f, i < G.Stones ? Hue_ : Grey); }
			else { Round(Px, Py + 36.f, 168.f, 18.f, 9.f, Ink.WithAlpha(.8f)); const float Left = std::max(10.f, 160.f * K); Round(Px - 80.f + Left * .5f, Py + 36.f, Left, 10.f, 5.f, Hue_); }
		}
		if (G.Now == State::Running && !G.Foe().IsFinishing()) { const float Bx = C.W - 84.f, By = Y; Buttons.push_back({ "pause", Bx - 54.f, By - 54.f, 108.f, 108.f, true, false }); Gilt(Bx, By, 78.f, 78.f, 39.f, 6.f); Lit(Bx, By, 78.f, 78.f, 39.f, Tint(Night, .18f), Shade(Night, .6f)); Quad(Bx - 12.f, By, 11.f, 36.f, Cream); Quad(Bx + 12.f, By, 11.f, 36.f, Cream); if (bKeys && G.Ready <= 0.f) KeyCap(Bx, By + 84.f, 44.f, "Esc"); }
		if (G.Now == State::Running && G.bTutorial && G.S > 8.f && !G.IsAsking() && G.Ready <= 0.f) { const float Bx = C.W - 120.f, By = Y + 178.f; Buttons.push_back({ "skip", Bx - 96.f, By - 34.f, 192.f, 68.f, true, false }); Round(Bx, By, 192.f, 60.f, 30.f, Ink.WithAlpha(.62f)); Line("Skip", Bx, By - 1.f, Style(Font::Hand, 38.f, Cream)); }
	}

	void Hud::DrawNotice(const Game& G)
	{
		const Notice& N = G.Told; if (!N.IsOn()) return;
		const float In = Pop(N.Age * 5.5f), Gone = Clamp01((N.Life - N.Age) * 5.f), A = Gone * Clamp01(N.Age * 9.f); const Colour Tone = N.Tone == 1 ? Tint(Red, .18f) : N.Tone == 2 ? Gold : White; const bool bFork = G.ForkShown() > 0.f; const float Y = C.SafeTop + (bFork ? 318.f : 410.f);
		const float Width = C.W - 90.f; float Size = 104.f * (.55f + .45f * In); if (Measure) { const float Have = Measure(N.Big, Font::Display, 104.f); if (Have > Width) Size *= Width / Have; }
		Title(N.Big, C.W * .5f, Y, Size, Tone.WithAlpha(A), 0.f, Width);
		if (!N.Small.empty()) { const float W = std::min(C.W - 80.f, (Measure ? Measure(N.Small, Font::Hand, 50.f) : 500.f) + 76.f); Lit(C.W * .5f, Y + 102.f, W + 8.f, 84.f, 42.f, Shade(Gold, .95f).WithAlpha(.85f * A), Colour(.50f, .28f, .09f, .85f * A)); Lit(C.W * .5f, Y + 102.f, W, 76.f, 38.f, Colour(.17f, .14f, .30f, .97f * A), Ink.WithAlpha(.97f * A)); Line(N.Small, C.W * .5f, Y + 100.f, Style(Font::Hand, 50.f, Cream.WithAlpha(A))); }
		if (N.Show != Swipe::None)
		{	// the swipe to make, drawn where the thumb is
			const float Dx = N.Show == Swipe::Left ? -1.f : N.Show == Swipe::Right ? 1.f : 0.f, Dy = N.Show == Swipe::Up ? -1.f : N.Show == Swipe::Down ? 1.f : 0.f, Cx = C.W * .5f, Cy = C.H * .80f;
			if (bKeys) { MoveIcon(Cx + Dx * 210.f, C.H - C.SafeBottom - 226.f, 150.f, N.Show, A); return; }
			for (int i = 0; i < 3; ++i) { const float T = Clock * 1.7f + static_cast<float>(i) / 3.f, K = T - std::floor(T); Arrow(Cx + Dx * (K - .5f) * 330.f, Cy + Dy * (K - .5f) * 300.f, Dx, Dy, 88.f + 34.f * K, N.Tone == 1 ? Tint(Gold, .2f) : White, A * std::sin(Pi * K)); }
		}
	}

	void Hud::DrawFork(const Game& G)
	{
		const float K = G.ForkShown(); if (K <= 0.f) return; const int Lean = G.ForkLean(); const float Y = C.SafeTop + 500.f;
		for (int s = -1; s <= 1; s += 2)
		{
			const bool bOn = Lean == s; const float W = C.W * .5f - 62.f, X = C.W * .5f + static_cast<float>(s) * (C.W * .25f - 2.f + (1.f - Pop(K)) * 620.f), B = bOn ? 1.04f : .95f; const Colour Col = s < 0 ? Teal : Violet; if (bOn) Round(X, Y, W * B, 210.f * B, 20.f, Lerp(Col, White, .35f).WithAlpha(.75f), 0.f, 40.f); Scene(s < 0 ? LevelSea : LevelDead, X, Y, W * B, 210.f * B, bOn); Lit(X, Y + 30.f * B, W * B, 150.f * B, 4.f, Ink.WithAlpha(0.f), Ink.WithAlpha(.90f));
			Title(s < 0 ? "THE SEA" : "THE DEAD", X, Y + 14.f, 66.f, White, 0.f, W - 60.f); Line(s < 0 ? "Waves, lots of embers" : "Risky, hides a relic", X, Y + 72.f, Style(Font::Hand, 44.f, Cream, 4.f)); if (bKeys) KeyCap(X, Y + 158.f, 104.f, "", s < 0 ? Swipe::Left : Swipe::Right, bOn ? 1.f : 0.f); else Arrow(X + static_cast<float>(s) * (8.f * std::sin(Clock * 7.f)), Y + 148.f, static_cast<float>(s), 0.f, 92.f, bOn ? Gold : White, 1.f);
		}
	}

	/// A lesson: time stands still, one thing is said, and the key to press is right there.
	void Hud::DrawAsk(const Game& G)
	{
		const float In = Clamp01(G.AskedFor * 3.5f + .2f), A = Smooth01(In), X = C.W * .5f; const Vertex T0{ 0.f, 0.f, Ink.WithAlpha(.72f * A) }, T1{ C.W, 0.f, Ink.WithAlpha(.72f * A) }, M0{ 0.f, C.H * .46f, Ink.WithAlpha(.10f * A) }, M1{ C.W, C.H * .46f, Ink.WithAlpha(.10f * A) }, B0{ 0.f, C.H, Ink.WithAlpha(.80f * A) }, B1{ C.W, C.H, Ink.WithAlpha(.80f * A) }, N0{ 0.f, C.H * .70f, Ink.WithAlpha(.10f * A) }, N1{ C.W, C.H * .70f, Ink.WithAlpha(.10f * A) };
		Tri(T0, T1, M1); Tri(T0, M1, M0); Tri(M0, M1, N1); Tri(M0, N1, N0); Tri(N0, N1, B1); Tri(N0, B1, B0);
		const bool bFork = G.ForkShown() > 0.f, bRead = (G.Asked & AskAny) != 0; if (bFork) DrawFork(G); const float Y = C.SafeTop + (bFork ? 262.f : bRead ? 470.f : 400.f), Width = C.W - 110.f; float Size = 122.f; if (Measure) { const float Have = Measure(G.AskBig, Font::Display, Size); if (Have > Width) Size *= Width / Have; }
		Title(G.AskBig, X, Y, Size * (.7f + .3f * Pop(In)), Gold.WithAlpha(A), 0.f, Width); if (!bFork) Wrapped(G.AskSmall, X, Y + 112.f, C.W - 150.f, Style(Font::Hand, 60.f, Cream.WithAlpha(A), 6.f));
		if (G.bPointAtFlame) { const float Fx = X - 302.f, Fy = C.SafeTop + 92.f, W = 78.f + 8.f * std::sin(Clock * 6.f); for (int i = 0; i < 28; i += 2) { const float a0 = 2.f * Pi * (static_cast<float>(i) + Clock * 3.f) / 28.f, a1 = a0 + 2.f * Pi / 28.f; const Vertex P{ Fx + std::cos(a0) * W, Fy + std::sin(a0) * W, Gold }, Q{ Fx + std::cos(a1) * W, Fy + std::sin(a1) * W, Gold }, R{ Fx + std::cos(a1) * (W + 11.f), Fy + std::sin(a1) * (W + 11.f), Gold }, S{ Fx + std::cos(a0) * (W + 11.f), Fy + std::sin(a0) * (W + 11.f), Gold }; Tri(P, Q, R); Tri(P, R, S); } Arrow(Fx, Fy + 176.f + 14.f * std::sin(Clock * 6.f), 0.f, -1.f, 104.f, Gold, A); }
		const float Ky = C.H - C.SafeBottom - 168.f;
		if (bRead) { if (bKeys) { const TextStyle S = Style(Font::Hand, 58.f, Cream.WithAlpha(A), 6.f); Left("Press", X - 300.f, Ky, S); KeyCap(X, Ky, 120.f, "Space", Swipe::None, Clamp01(std::sin(Clock * 6.f) * 1.6f), A); Left("to go on", X + 130.f, Ky, S); } else Line("Tap to go on", X, Ky, Style(Font::Hand, 72.f, Cream.WithAlpha(A * (.7f + .3f * std::sin(Clock * 5.f))), 6.f)); return; }
		// all in one line under her feet, where it hides nothing
		const bool bBoth = (G.Asked & AskLeft) && (G.Asked & AskRight); const TextStyle S = Style(Font::Hand, 60.f, Cream.WithAlpha(A), 6.f); const struct { int Bit; Swipe Way; const char* Or; } Ways[4] = { { AskLeft, Swipe::Left, "or  A" }, { AskRight, Swipe::Right, "or  D" }, { AskUp, Swipe::Up, "or  Space" }, { AskDown, Swipe::Down, "or  S" } };
		if (!bKeys) { Line("Swipe", bBoth ? X : X - 290.f, bBoth ? Ky - 150.f : Ky, S); for (const auto& W : Ways) if (G.Asked & W.Bit) MoveIcon(X + (bBoth ? (W.Way == Swipe::Left ? -170.f : 170.f) : 0.f), Ky, 230.f, W.Way, A); return; }
		const float Pw = Measure ? Measure("Press", S.Face, S.Size) : 130.f; if (bBoth) { MoveIcon(X - 150.f, Ky, 180.f, Swipe::Left, A); MoveIcon(X + 150.f, Ky, 180.f, Swipe::Right, A); Line("or", X, Ky, S); Line("Press", X - 290.f - Pw * .5f, Ky, S); return; }
		for (const auto& W : Ways) if (G.Asked & W.Bit) { MoveIcon(X, Ky, 190.f, W.Way, A); Line("Press", X - 140.f - Pw * .5f, Ky, S); Left(W.Or, X + 140.f, Ky, S); }
	}

	void Hud::DrawReady(const Game& G)
	{
		const float Each = Game::ReadyFor / 3.f, K = G.Ready / Each; const int N = std::max(1, static_cast<int>(std::ceil(K))); const float T = static_cast<float>(N) - K; Dim(.34f); Title("GET READY", C.W * .5f, C.H * .27f, 96.f, Cream, 0.f, C.W - 160.f); Title(std::to_string(N), C.W * .5f, C.H * .41f, 330.f * (1.35f - .35f * Smooth01(T * 3.f)), Gold.WithAlpha(1.f - Clamp01((T - .8f) * 5.f))); DrawKeys(G);
	}

	/// The keys, along the bottom, for as long as the player wants them there.
	void Hud::DrawKeys(const Game& G)
	{
		if (!bKeys || !Chosen.bHints || G.Foe().IsFinishing()) return; const float S = 56.f, Y = C.H - C.SafeBottom - 62.f; const TextStyle St = Style(Font::Hand, 38.f, Cream); auto Wide = [&](const char* T) { return Measure ? Measure(T, Font::Hand, 38.f) : 80.f; };
		const float All = S * 4.f + 8.f + Wide("Move") + Wide("Jump") + Wide("Slide") + 3.f * 14.f + 2.f * 46.f; float X = C.W * .5f - All * .5f; Round(C.W * .5f, Y + 3.f, All + 64.f, 88.f, 44.f, Ink.WithAlpha(.58f));
		auto Cap = [&](Swipe W) { KeyCap(X + S * .5f, Y, S, "", W); X += S + 8.f; }; Cap(Swipe::Left); Cap(Swipe::Right); X += 6.f; X += Left("Move", X, Y, St) + 46.f; Cap(Swipe::Up); X += 6.f; X += Left("Jump", X, Y, St) + 46.f; Cap(Swipe::Down); X += 6.f; Left("Slide", X, Y, St);
	}

	void Hud::DrawTitle(const Game& G)
	{
		const float In = Ease(G.StateFor * 1.2f), X = C.W * .5f, B = C.H - C.SafeBottom, Lw = 880.f * (.90f + .10f * Pop(G.StateFor * 1.4f)), Lh = Lw * 798.f / 1216.f, Ly = C.SafeTop + 56.f + Lh * .5f + 6.f * std::sin(Clock * 1.1f); const Colour Q = White.WithAlpha(In);
		Fade(0.f, C.H * .44f, .72f, 0.f); Fade(B - 900.f, C.H, 0.f, .94f); Embers(34, 1.f); Soft(X, Ly - 40.f, 520.f, Orange.WithAlpha(.20f + .05f * std::sin(Clock * 3.f))); Image("logo", X - Lw * .5f, Ly - Lh * .5f, X + Lw * .5f, Ly + Lh * .5f, 0.f, 0.f, 1.f, 1.f, Q, Q, Q, Q);
		Title("OUTRUN THE GODS", X, C.SafeTop + 692.f, 60.f, Cream.WithAlpha(Ease(G.StateFor * 1.6f - .7f)), 0.f, 820.f); Mark();
		const bool bToday = Today > 0 && Chosen.Best(LevelTheft) > 0; PushButton("play", Chosen.bStory ? "PLAY" : "START", X, bToday ? B - 636.f : B - 492.f, 760.f, 176.f, Orange, 96.f);
		if (bToday)
		{	// one road a day, the same for everybody
			const bool bRan = Chosen.Day == Today; PushButton("daily", "", X, B - 474.f, 760.f, 138.f, Teal, 54.f); Title("TODAY'S RUN", X, B - 498.f, 50.f, White); Line(bRan ? "Best today  " + Thousands(Chosen.DayBest) : Chosen.Streak > 0 && IsDayAfter(Chosen.Day, Today) ? std::to_string(Chosen.Streak) + (Chosen.Streak == 1 ? " day in a row. Keep it burning" : " days in a row. Keep it burning") : "A new road every day", X, B - 447.f, Style(Font::Hand, 40.f, Cream, 4.f));
		}
		PushButton("village", "VILLAGE", X - 246.f, B - 322.f, 474.f, 124.f, Deep, 48.f); PushButton("scores", "HIGH SCORES", X + 246.f, B - 322.f, 474.f, 124.f, Deep, 46.f); PushButton("settings", "SETTINGS", X - 246.f, B - 182.f, 474.f, 124.f, Deep, 48.f); PushButton("howto", "HOW TO PLAY", X + 246.f, B - 182.f, 474.f, 124.f, Deep, 46.f); if (Chosen.Fires() & ~Chosen.Seen) { const float Bx = X - 246.f + 216.f, By = B - 322.f - 48.f; Soft(Bx, By, 70.f, Gold.WithAlpha(.6f + .3f * std::sin(Clock * 5.f))); Disc(Bx, By, 30.f, Ink); FlameIcon(Bx, By + 4.f, 18.f, 1.f); } if (bDesktop) RoundButton("quit", X + std::min(C.W, 1240.f) * .5f - 68.f, C.SafeTop + 72.f, 46.f, 3);
		if (Chosen.Total() > 0 && !bToday) Line("Best journey   " + Thousands(Chosen.Total()), X, B - 626.f, Style(Font::Hand, 50.f, Honey, 5.f));
		if (bKeys) { const TextStyle St = Style(Font::Hand, 38.f, Cream); const float Hy = B - 66.f; float Hx = X - 334.f; for (Swipe W : { Swipe::Left, Swipe::Right, Swipe::Up, Swipe::Down }) { KeyCap(Hx, Hy, 50.f, "", W); Hx += 58.f; } Hx += Left("Choose", Hx - 12.f, Hy, St) + 78.f; const float W = KeyCap(Hx, Hy, 50.f, "Enter"); Left("Select, or click", Hx + W * .5f + 16.f, Hy, St); }
		Glide(G.StateFor - .5f);
	}

	/// How it begins, told by the one who was there. Each line stays while he says it.
	void Hud::DrawStory()
	{
		static const float Where[4][6] = { { 1.20f, .42f, .46f, 1.08f, .50f, .40f }, { 1.05f, .50f, .42f, 1.26f, .50f, .34f }, { 1.30f, .46f, .34f, 1.06f, .50f, .38f }, { 1.06f, .50f, .42f, 1.24f, .62f, .32f } }; static const char* const Pics[4] = { "story1", "story2", "story3", "story4" };
		const float X = C.W * .5f, B = C.H - C.SafeBottom; float At = 0.f, End = .5f; for (int i = 0; i < 4; ++i) End += Voices()[static_cast<size_t>(i)].Seconds + .25f; Dim(1.f);
		for (int i = 0; i < 4; ++i) { const float Long = Voices()[static_cast<size_t>(i)].Seconds + .25f, T = PageFor - At, K = Ease(Clamp01(T / (Long + 1.5f)) * .5f) * 2.f; if (T > 0.f) Backdrop(Pics[i], Lerp(Where[i][0], Where[i][3], K), Lerp(Where[i][1], Where[i][4], K), Lerp(Where[i][2], Where[i][5], K), Ease(T * 1.1f)); At += Long; }
		Fade(C.H * .56f, C.H * .78f, 0.f, .88f); Fade(C.H * .78f, C.H, .88f, .96f); Embers(26, .8f); At = .5f;
		for (int i = 0; i < 4; ++i) { const VoiceLine& V = Voices()[static_cast<size_t>(i)]; const float T = PageFor - At, A = Ease(T * 1.8f) * (i == 3 ? 1.f : Clamp01((V.Seconds + .25f - T) * 4.f)); if (A > 0.f) Wrapped(V.Text, X, B - 420.f + 14.f * (1.f - A), 900.f, Style(Font::Hand, 68.f, Cream.WithAlpha(A), 6.f)); const float Dx = X + 44.f * (static_cast<float>(i) - 1.5f); Disc(Dx, B - 268.f, 11.f, Ink.WithAlpha(.9f)); Disc(Dx, B - 268.f, 8.f, T > 0.f ? Gold : Grey.WithAlpha(.6f)); At += V.Seconds + .25f; }
		PushButton("told", PageFor > End ? "NEXT" : "SKIP STORY", X, B - 148.f, PageFor > End ? 620.f : 520.f, PageFor > End ? 148.f : 122.f, PageFor > End ? Orange : Deep, PageFor > End ? 76.f : 48.f);
	}

	/// The one question before the first level.
	void Hud::DrawLesson()
	{
		const float X = C.W * .5f, B = C.H - C.SafeBottom; Backdrop("story3", 1.34f - .05f * Ease(PageFor * .2f), .45f, .30f); Fade(C.H * .34f, B - 820.f, 0.f, .90f); Fade(B - 820.f, C.H, .90f, .97f); Embers(26, .9f); Mark();
		Title("FIRST TIME RUNNING?", X, B - 912.f, 88.f, Gold, 0.f, 960.f); Rule(X, B - 828.f, 760.f, 1.f); const float My = B - 716.f; MoveIcon(X - 340.f, My, 104.f, Swipe::Left); MoveIcon(X - 220.f, My, 104.f, Swipe::Right); MoveIcon(X + 30.f, My, 104.f, Swipe::Up); MoveIcon(X + 280.f, My, 104.f, Swipe::Down); const TextStyle S = Style(Font::Hand, 46.f, Honey); Line("Move", X - 280.f, My + 88.f, S); Line("Jump", X + 30.f, My + 88.f, S); Line("Slide", X + 280.f, My + 88.f, S);
		Line("It takes one minute, and time waits for you.", X, B - 548.f, Style(Font::Hand, 50.f, Cream)); PushButton("moves", "PLAY THE TUTORIAL", X, B - 418.f, 900.f, 168.f, Orange, 72.f); PushButton("nolesson", "SKIP IT", X, B - 238.f, 620.f, 138.f, Deep, 62.f); Line("You can play it later from How to play.", X, B - 120.f, Style(Font::Hand, 44.f, Cream.WithAlpha(.85f))); Glide(PageFor);
	}

	void Hud::Flames(float X, float Y, float R, float Gap, int Have, float A) { for (int i = 0; i < 3; ++i) { const float Fx = X + Gap * static_cast<float>(i - 1); if (i < Have) FlameIcon(Fx, Y + R * .2f, R, 1.f); else { Disc(Fx, Y, R * .74f, Ink.WithAlpha(.8f * A)); Disc(Fx, Y, R * .58f, Grey.WithAlpha(.55f * A)); } } }

	/// The journey as a painted land: the mountain, the crossroads, the sea and the Underworld, the causeway, and home. Its roads light up as they open.
	void Hud::DrawMap()
	{
		static const float At[5][2] = { { .600f, .232f }, { .155f, .527f }, { .836f, .500f }, { .470f, .735f }, { .645f, .858f } };
		static const std::vector<std::array<float, 2>> Ways[5] = { { { .600f, .207f }, { .610f, .235f }, { .490f, .258f }, { .505f, .283f }, { .645f, .306f }, { .600f, .340f }, { .425f, .360f }, { .425f, .386f }, { .510f, .420f }, { .512f, .445f } }, { { .512f, .445f }, { .420f, .470f }, { .270f, .487f }, { .152f, .525f }, { .170f, .560f }, { .258f, .588f }, { .200f, .612f } }, { { .512f, .445f }, { .650f, .466f }, { .800f, .482f }, { .836f, .502f }, { .700f, .540f }, { .678f, .566f }, { .800f, .596f }, { .857f, .620f }, { .820f, .645f }, { .720f, .668f } }, { { .720f, .668f }, { .250f, .805f }, { .140f, .852f }, { .140f, .880f }, { .215f, .926f } }, { { .215f, .926f }, { .330f, .938f }, { .470f, .925f }, { .580f, .895f }, { .645f, .858f } } };
		const float X = C.W * .5f, T = C.SafeTop, B = C.H - C.SafeBottom, Top = B - 560.f, Bot = Top + 90.f, Wp = std::max(std::min(C.W, 1240.f), Bot * PicWide) * 1.05f, Hp = Wp / PicWide; if (Focus.rfind("level:", 0) == 0 && Sel != Focus[6] - '0') { Sel = Focus[6] - '0'; SelFor = 0.f; }
		const float Ox = Wp > C.W ? std::max(C.W - Wp, std::min(0.f, X - (.5f + (MapU - .5f) * .3f) * Wp)) : (C.W - Wp) * .5f, Oy = std::max(Bot - Hp, std::min(0.f, (T + 190.f + Top) * .5f - MapV * Hp)); auto Px = [&](const float* P) { return std::array<float, 2>{ Ox + P[0] * Wp, Oy + P[1] * Hp }; };
		// the painted land; a wide window shows a dark echo of it on both sides
		Dim(1.f); if (Ox > 0.f) { const Colour Dk(.16f, .14f, .22f); Image("map", 0.f, 0.f, C.W, C.H, 0.f, .2f, 1.f, .2f + PicWide * C.H / C.W, Dk, Dk, Dk, Dk); const float E = 90.f; const float Xs[4] = { 0.f, E, Wp - E, Wp }; for (int i = 0; i < 3; ++i) { const Colour L = White.WithAlpha(i == 0 ? 0.f : 1.f), R = White.WithAlpha(i == 2 ? 0.f : 1.f); Image("map", Ox + Xs[i], Oy, Ox + Xs[i + 1], Oy + Hp, Xs[i] / Wp, 0.f, Xs[i + 1] / Wp, 1.f, L, R, R, L); } } else Image("map", Ox, Oy, Ox + Wp, Oy + Hp, 0.f, 0.f, 1.f, 1.f, White, White, White, White);
		// night still lies on the places she has not reached; sparks run along the roads that are open
		for (int i = 0; i < LevelCount; ++i) if (!Chosen.IsOpen(i)) { const auto P = Px(At[i]); Soft(P[0], P[1], 430.f, Ink.WithAlpha(.86f)); }
		for (int i = 0; i < LevelCount; ++i) if (Chosen.IsOpen(i)) { const auto& W = Ways[i]; const float N = static_cast<float>(W.size() - 1); for (int k = 0; k < 7; ++k) { const float q = Clock * .045f + static_cast<float>(k) / 7.f, u = (q - std::floor(q)) * N; const size_t a = std::min(W.size() - 2, static_cast<size_t>(u)); const float f = u - static_cast<float>(a), P[2] = { Lerp(W[a][0], W[a + 1][0], f), Lerp(W[a][1], W[a + 1][1], f) }; const auto Q = Px(P); const float L = .6f + .4f * std::sin(Clock * 5.f + static_cast<float>(k) * 2.f); Soft(Q[0], Q[1], 34.f, Orange.WithAlpha(.55f * L)); Soft(Q[0], Q[1], 11.f, Lerp(Gold, White, .5f)); } }
		Embers(18, .6f); Fade(0.f, T + 300.f, .90f, 0.f); Fade(Top - 190.f, Top + 40.f, 0.f, .97f); Fade(Top + 40.f, C.H, .97f, 1.f);
		for (int i = 0; i < 5; ++i)
		{
			const auto P = Px(At[i]); if (P[1] < T + 220.f || P[1] > Top - 74.f) continue; const bool bOpen = Chosen.IsOpen(i), bOn = i == Sel; const float S = std::sin(Clock * 3.4f), R = (bOn ? 64.f + 3.f * S : 50.f) * (bOpen ? 1.f : .86f) * Pop(PageFor * 2.5f - .25f * static_cast<float>(i));
			static const Colour Hue_[5] = { Orange, Teal, Violet, Red, Colour(.20f, .42f, .92f) }; static const char* const Num[5] = { "I", "II", "II", "III", "IV" }; const std::string Id = "level:" + std::to_string(i); Buttons.push_back({ Id, P[0] - 72.f, P[1] - 72.f, 144.f, 144.f, bOpen }); if (R < 8.f) continue;
			if (bOn) { Soft(P[0], P[1], 190.f, Gold.WithAlpha(.55f + .15f * S)); Arrow(P[0], P[1] - R - 62.f + 10.f * S, 0.f, 1.f, 70.f, Gold, 1.f); }
			Gilt(P[0], P[1], R * 1.7f, R * 1.7f, R * .85f, R * .15f); const Colour Cf = bOpen ? Hue_[i] : Lerp(Grey, Ink, .5f); Lit(P[0], P[1], R * 1.7f, R * 1.7f, R * .85f, Tint(Cf, .25f), Shade(Cf, .42f)); Lit(P[0], P[1] - R * .42f, R * 1.1f, R * .62f, R * .31f, White.WithAlpha(.34f), White.WithAlpha(.02f));
			if (bOpen) { Title(Num[i], P[0], P[1], R * .95f, White); if (const int Have = Chosen.Flames(i)) { Round(P[0], P[1] + R + 24.f, 130.f, 44.f, 22.f, Ink.WithAlpha(.78f)); Flames(P[0], P[1] + R + 22.f, 15.f, 38.f, Have); } }
			else { Round(P[0], P[1] - R * .16f, R * .50f, R * .66f, R * .25f, Cream); Round(P[0], P[1] - R * .12f, R * .28f, R * .44f, R * .14f, Shade(Cf, .7f)); Round(P[0], P[1] + R * .18f, R * .76f, R * .58f, R * .10f, Cream); Disc(P[0], P[1] + R * .16f, R * .10f, Ink); }
		}
		Title("THE JOURNEY", X, T + 100.f, 92.f, Gold, 0.f, 690.f); if (Chosen.Total()) Line("Best journey   " + Thousands(Chosen.Total()), X, T + 176.f, Style(Font::Hand, 46.f, Honey, 5.f)); const float Side = std::min(C.W, 1240.f) * .5f - 92.f; RoundButton("back", X - Side, T + 100.f, 58.f, 0); RoundButton("scores", X + Side, T + 100.f, 58.f, 1);
		// the chapter that is chosen
		Mark(); const LevelInfo& L = Level(Sel); const float Cy = B - 288.f; Panel(X, Cy, 1000.f, 500.f, 44.f); Line(L.Number, X, Cy - 190.f, Style(Font::Hand, 44.f, Honey)); Title(L.Name, X, Cy - 122.f, 80.f, White, 0.f, 860.f); Wrapped(L.Tale, X, Cy - 22.f, 800.f, Style(Font::Hand, 46.f, Cream));
		if (Chosen.Best(Sel)) { Left("Best  " + Thousands(Chosen.Best(Sel)), X - 400.f, Cy + 78.f, Style(Font::Hand, 50.f, Gold)); Flames(X + 310.f, Cy + 74.f, 27.f, 66.f, Chosen.Flames(Sel)); } else Line(L.Goal, X, Cy + 74.f, Style(Font::Hand, 48.f, Gold));
		PushButton("go", Chosen.Best(Sel) ? "RUN AGAIN" : "RUN", X, Cy + 168.f, 640.f, 138.f, Orange, 72.f); Glide(std::min(PageFor - .2f, SelFor + .18f));
	}

	/// Ten places for every level.
	void Hud::DrawScores()
	{
		Backdrop("hall", 1.04f, .5f, .5f); Embers(16, .7f); Mark(); const float X = C.W * .5f, T = C.SafeTop, B = C.H - C.SafeBottom; Head("HIGH SCORES"); const LevelInfo& L = Level(BoardOf); const auto& R = Chosen.Board[static_cast<size_t>(BoardOf)];
		const float Hy = T + 344.f; Buttons.push_back({ "row:board", X - 390.f, Hy - 104.f, 780.f, 208.f, true }); if (bKeys && Focus == "row:board") Round(X, Hy, 780.f, 196.f, 20.f, Gold.WithAlpha(.6f + .25f * std::sin(Clock * 4.f)), 0.f, 40.f); Scene(BoardOf, X, Hy, 780.f, 190.f); Lit(X, Hy + 52.f, 780.f, 86.f, 6.f, Ink.WithAlpha(.05f), Ink.WithAlpha(.85f)); Line(L.Number, X, Hy + 8.f, Style(Font::Hand, 42.f, Honey, 5.f)); Title(L.Name, X, Hy + 56.f, 62.f, White, 0.f, 720.f);
		for (int s = -1; s <= 1; s += 2) { const float Bx = X + 462.f * static_cast<float>(s); Buttons.push_back({ s < 0 ? "board-" : "board+", Bx - 56.f, Hy - 56.f, 112.f, 112.f, true, false }); Gilt(Bx, Hy, 88.f, 88.f, 44.f, 5.f); Lit(Bx, Hy, 88.f, 88.f, 44.f, Tint(Deep, .2f), Shade(Deep, .55f)); Arrow(Bx, Hy, static_cast<float>(s), 0.f, 50.f, Honey, 1.f); }
		const float Top = T + 506.f, Step = 97.f; Panel(X, Top + Step * 5.f, 980.f, Step * 10.f + 64.f, 44.f); for (int i = 0; i < Prefs::Places; ++i)
		{
			const Prefs::Entry& E = R[static_cast<size_t>(i)]; const float Y = Top + Step * (static_cast<float>(i) + .5f); const bool bNew = i == Place && E.Points > 0; if (bNew) Round(X, Y, 850.f, Step - 22.f, 24.f, Orange.WithAlpha(.34f + .12f * std::sin(Clock * 5.f)), 0.f, 16.f); if (i) Thread(Y - Step * .5f, 800.f, .5f);
			const Colour Medal = i == 0 ? Gold : i == 1 ? Colour(.82f, .86f, .92f) : i == 2 ? Colour(.88f, .55f, .31f) : Shade(Deep, .8f); const float Mx = X - 356.f; if (i < 3) { Gilt(Mx, Y, 56.f, 56.f, 28.f, 4.f, E.Points ? 1.f : .6f); Lit(Mx, Y, 56.f, 56.f, 28.f, Tint(Medal, .35f).WithAlpha(E.Points ? 1.f : .5f), Shade(Medal, .7f).WithAlpha(E.Points ? 1.f : .5f)); } Line(std::to_string(i + 1), Mx, Y - 1.f, Style(Font::Hand, 42.f, i < 3 ? Ink : Cream.WithAlpha(E.Points ? 1.f : .5f)));
			if (E.Points) { Left(Thousands(E.Points), X - 286.f, Y, Style(Font::Display, 58.f, bNew ? Gold : White, 5.f)); Flames(X + 316.f, Y, 24.f, 58.f, E.Flames); if (bNew) Line("NEW", X + 140.f, Y, Style(Font::Hand, 44.f, Honey)); } else Left(i == 0 ? "No one has run here yet" : "-", X - 286.f, Y, Style(Font::Hand, 46.f, Cream.WithAlpha(i == 0 ? .8f : .35f)));
		}
		Line("All chapters together   " + Thousands(Chosen.Total()), X, Top + Step * 10.f + 84.f, Style(Font::Hand, 50.f, Honey, 5.f)); if (Chosen.IsOpen(BoardOf)) { PushButton("back", "BACK", X - 300.f, B - 128.f, 340.f, 130.f, Deep, 54.f); PushButton("run", Chosen.Best(BoardOf) ? "BEAT IT" : "RUN IT", X + 186.f, B - 128.f, 580.f, 140.f, Orange, 62.f); } else PushButton("back", "BACK", X, B - 128.f, 520.f, 136.f, Orange, 62.f); Glide(PageFor);
	}

	struct Hearth { const char *Name, *Tale; float U, V, Ru, Rv; };      // a place in the village, and how far its light reaches over the painting
	static const std::array<Hearth, Prefs::FireCount>& Hearths()
	{
		static const std::array<Hearth, Prefs::FireCount> H = { {
			{ "NIKO'S WINDOW", "One lamp in one window. Niko sits beside it and waits.", .633f, .565f, .15f, .085f }, { "THE HARBOUR", "The fishing boats can find their way home again.", .575f, .462f, .19f, .085f },
			{ "THE OLD SQUARE", "Neighbours come out of their doors, and nobody goes to bed.", .850f, .570f, .17f, .105f }, { "BAKER'S STREET", "The ovens are hot. The whole street smells of bread.", .715f, .385f, .14f, .055f },
			{ "THE HIGH HOUSES", "The grandmothers light their lamps and talk about the summer.", .905f, .335f, .17f, .075f }, { "THE LANTERN STEPS", "The children hang a lantern on every step.", .880f, .455f, .17f, .075f },
			{ "THE LITTLE TEMPLE", "Hestia of the hearth smiles, where no other god can see it.", .530f, .325f, .16f, .060f }, { "THE GREAT FIRE", "It burns for everyone, and no god will ever put it out.", .296f, .440f, .36f, .25f } } }; return H;
	}

	/// Home: the painting from the first page of the story, lit place by place with the same painting full of light.
	void Hud::DrawVillage()
	{
		const float X = C.W * .5f, T = C.SafeTop, B = C.H - C.SafeBottom, Is = C.W / C.H, Pu = .66f; const bool bWide = Is > PicWide * 1.15f; Backdrop("story1", 1.f, Pu, .5f);
		const float Du = bWide ? 1.f : std::min(1.f, Is / PicWide), Dv = bWide ? 1.f : std::min(1.f, PicWide / Is), Uo = std::max(Du * .5f, std::min(1.f - Du * .5f, Pu)) - Du * .5f, Vo = .5f - Dv * .5f, Wp = bWide ? C.H * PicWide : C.W / Du, Hp = C.H / Dv, Xo = bWide ? (C.W - Wp) * .5f : 0.f; auto At = [&](float u, float v) { return std::array<float, 2>{ Xo + (u - Uo) * Wp, (v - Vo) * Hp }; };
		float Burn[Prefs::FireCount] = {}; int K = 0; const int New = Chosen.Fires() & ~Chosen.Seen; for (int I = 0; I < Prefs::FireCount; ++I) if (Chosen.IsLit(I)) { Burn[I] = 1.f; if (New >> I & 1) Burn[I] = Ease((PageFor - FireWait(K++)) * 1.1f); }
		for (int I = 0; I < Prefs::FireCount; ++I) if (Burn[I] > 0.f)
		{	// that part of the lit painting, melting into the dark one round it
			const Hearth& H = Hearths()[static_cast<size_t>(I)]; constexpr int N = 10; auto A = [&](float a, float b) { const float u = H.U + a * H.Ru, E = bWide ? Clamp01((1.f - u) * 12.f) : 1.f; return White.WithAlpha(Burn[I] * E * Smooth01(1.7f - 1.7f * std::sqrt(a * a + b * b))); };
			for (int i = 0; i < N; ++i) for (int j = 0; j < N; ++j) { const float a0 = -1.f + .2f * static_cast<float>(i), b0 = -1.f + .2f * static_cast<float>(j), a1 = std::min(a0 + .2f, (1.f - H.U) / H.Ru), b1 = b0 + .2f; if (a1 <= a0) continue; const auto P = At(H.U + a0 * H.Ru, H.V + b0 * H.Rv), Q = At(H.U + a1 * H.Ru, H.V + b1 * H.Rv); Image("village", P[0], P[1], Q[0], Q[1], H.U + a0 * H.Ru, H.V + b0 * H.Rv, H.U + a1 * H.Ru, H.V + b1 * H.Rv, A(a0, b0), A(a1, b0), A(a1, b1), A(a0, b1)); }
		}
		for (int I = 0; I < Prefs::FireCount; ++I) if (Burn[I] > 0.f) { const Hearth& H = Hearths()[static_cast<size_t>(I)]; const auto P = At(H.U, H.V); const float Up_ = (New >> I & 1) ? std::max(0.f, 1.f - std::fabs(Burn[I] - .45f) * 2.2f) : 0.f, F = .17f + .04f * std::sin(Clock * (3.f + .7f * static_cast<float>(I)) + static_cast<float>(I)); Soft(P[0], P[1], H.Ru * Wp * 1.1f, Orange.WithAlpha(F * Burn[I])); if (Up_ > 0.f) { Soft(P[0], P[1], H.Ru * Wp * 2.1f, Gold.WithAlpha(.8f * Up_)); Rays(P[0], P[1], 20.f, 330.f * Burn[I], 12, Gold.WithAlpha(.55f * Up_), Gold.WithAlpha(0.f), Clock * .6f); } }
		Embers(10 + 3 * Chosen.FiresLit(), .8f); Fade(0.f, T + 260.f, .86f, 0.f); Fade(B - 800.f, B - 560.f, 0.f, .92f); Fade(B - 560.f, C.H, .92f, .97f);
		for (int I = 0; I < Prefs::FireCount; ++I)
		{	// a flame or a cold ring on every place; the chosen one is pointed at
			const Hearth& H = Hearths()[static_cast<size_t>(I)]; const auto P = At(H.U, H.V + (I == Prefs::GreatFire ? .135f : 0.f)); const float Px = std::max(64.f, std::min(C.W - 64.f, P[0])), Py = P[1], R = I == Prefs::GreatFire ? 30.f : 23.f; const std::string Id = "fire:" + std::to_string(I); Buttons.push_back({ Id, Px - 50.f, Py - 50.f, 100.f, 100.f, true }); const bool bOn = I == Spot_;
			if (bOn) { const float S = std::sin(Clock * 3.4f); Soft(Px, Py, 110.f, Gold.WithAlpha(.5f + .15f * S)); Arrow(Px, Py - R - 46.f + 7.f * S, 0.f, 1.f, 52.f, Gold, 1.f); }
			Disc(Px, Py, R + 7.f, Ink.WithAlpha(.80f)); Disc(Px, Py, R + 3.f, (Burn[I] > .5f ? Gold : Grey).WithAlpha(.95f)); Disc(Px, Py, R, Burn[I] > .5f ? Lerp(Ink, Orange, .30f) : Lerp(Ink, Deep, .35f)); if (Burn[I] > .5f) FlameIcon(Px, Py + 4.f, R * .58f, 1.f); else Disc(Px, Py, 5.f, Grey);
		}
		Title("THE VILLAGE", X, T + 100.f, 92.f, Gold, 0.f, 760.f); const int Lit_ = Chosen.FiresLit(); Line(Lit_ == 0 ? "No fire burns here yet" : Lit_ == Prefs::FireCount ? "Every fire burns again" : std::to_string(Lit_) + (Lit_ == 1 ? " fire burns, " : " fires burn, ") + std::to_string(Prefs::FireCount - Lit_) + " still dark", X, T + 176.f, Style(Font::Hand, 48.f, Honey, 5.f));
		Mark(); const Hearth& H = Hearths()[static_cast<size_t>(Spot_)]; const bool bLit = Chosen.IsLit(Spot_); const float Cy = B - 398.f; Panel(X, Cy, 1000.f, 420.f, 44.f); Title(H.Name, X, Cy - 142.f, 66.f, bLit ? Gold : Cream, 0.f, 860.f);
		if (bLit) Wrapped(H.Tale, X, Cy - 54.f, 840.f, Style(Font::Hand, 46.f, Cream)); else if (Spot_ == Prefs::GreatFire) Wrapped("Cold since the gods took the flame. Beat the Hydra to light it.", X, Cy - 54.f, 840.f, Style(Font::Hand, 46.f, Cream)); else { const int Left_ = Prefs::FireAt(Spot_) - Chosen.Carried; Wrapped("Still dark. Carry home " + Thousands(Left_) + (Left_ == 1 ? " more ember" : " more embers") + " to light it.", X, Cy - 54.f, 840.f, Style(Font::Hand, 46.f, Cream)); }
		int Next = 0; while (Next < Prefs::GreatFire && Chosen.IsLit(Next)) ++Next; const float By = Cy + 66.f; if (Next < Prefs::GreatFire) { const int From_ = Next ? Prefs::FireAt(Next - 1) : 0; const float F = Clamp01(static_cast<float>(Chosen.Carried - From_) / static_cast<float>(Prefs::FireAt(Next) - From_)); Round(X, By, 800.f, 40.f, 20.f, Ink); const float L = std::max(30.f, 788.f * F); Lit(X - 394.f + L * .5f, By, L, 28.f, 14.f, Lerp(Orange, Gold, .6f), Shade(Orange, .8f)); Line(Thousands(Chosen.Carried) + " of " + Thousands(Prefs::FireAt(Next)) + " embers for the next fire", X, By - 1.f, Style(Font::Hand, 36.f, White, 4.f)); } else Line(Thousands(Chosen.Carried) + " embers carried home", X, By, Style(Font::Hand, 46.f, Gold));
		static const char* const Grown[5] = { "Pip is a hatchling, and grows with every fire.", "Pip is a fledgling, and fetches embers now.", "Pip is a young griffin, and reaches further.", "Pip is a sky hunter. Few embers get away.", "Pip is full grown: the guardian of the flame." }; Line(Grown[std::max(0, std::min(4, Chosen.PipStage()))], X, Cy + 142.f, Style(Font::Hand, 42.f, Honey));
		// again, or on: the way back is there too, but it is the small one
		if (Onward >= 0) { PushButton("back", "BACK", X - 388.f, B - 104.f, 210.f, 124.f, Deep, 44.f); PushButton("again", "PLAY AGAIN", X - 72.f, B - 104.f, 390.f, 136.f, Teal, 54.f); PushButton("onward", "NEXT CHAPTER", X + 316.f, B - 104.f, 356.f, 136.f, Orange, 46.f); }
		else { PushButton("back", "BACK", X - 344.f, B - 104.f, 260.f, 124.f, Deep, 48.f); PushButton("again", Chosen.Last < 0 ? "PLAY" : "PLAY AGAIN", X + 140.f, B - 104.f, 660.f, 136.f, Orange, 66.f); } Glide(PageFor);
	}

	/// The name of the level, while the camera takes its first look.
	void Hud::DrawChapter(const Game& G)
	{
		const float T = Game::OpeningFor - G.Opening, A = Clamp01(T * 3.f) * Clamp01(G.Opening * 2.5f), X = C.W * .5f, Y = C.H * .17f; const LevelInfo& L = Level(G.Id); if (A <= 0.f) return; const Vertex T0{ 0.f, 0.f, Ink.WithAlpha(.78f * A) }, T1{ C.W, 0.f, Ink.WithAlpha(.78f * A) }, M0{ 0.f, C.H * .46f, Ink.WithAlpha(0.f) }, M1{ C.W, C.H * .46f, Ink.WithAlpha(0.f) }; Tri(T0, T1, M1); Tri(T0, M1, M0);
		Line(L.Number, X, Y - 96.f, Style(Font::Hand, 58.f, Cream.WithAlpha(A), 6.f)); Title(L.Name, X, Y + 8.f, 128.f * (.86f + .14f * Ease(T)), Gold.WithAlpha(A), 0.f, C.W - 90.f); Rule(X, Y + 104.f, 760.f, A); Wrapped(L.Tale, X, Y + 196.f, 900.f, Style(Font::Hand, 50.f, Cream.WithAlpha(A * Ease((T - .5f) * 2.f)), 6.f));
	}

	/// What someone says, along the foot of the picture. A god has his name in front of it.
	/// The last minute of the story: the host shows the world, and then the village as it looks with every fire lit.
	void Hud::DrawEnding(const Game& G)
	{
		const float T = G.IsHome() ? G.StateFor : 0.f; auto Flashed = [&](float At) { return T >= At ? std::max(0.f, 1.f - (T - At) * 3.f) : 0.f; };
		const float In = Ease((T - Game::ToVillage) * .85f); if (In > 0.f)
		{
			const float On = Clamp01((T - Game::ToVillage) / (Game::EndingFor - Game::ToVillage)); Backdrop("village", 1.42f - .30f * Smooth01(On), .60f - .08f * On, .52f, In);
			Soft(C.W * (.30f + .02f * std::sin(Clock * 3.f)), C.H * .47f, C.W * (.42f + .02f * std::sin(Clock * 11.f)), Orange.WithAlpha(.20f * In)); Embers(34, In); Fade(C.H * .62f, C.H, 0.f, .80f * In); Fade(0.f, C.H * .22f, .55f * In, 0.f);
		}
		Quad(C.W * .5f, C.H * .5f, C.W, C.H, Colour(1.f, .90f, .66f, .60f * std::max(Flashed(Game::ToHer), Flashed(Game::ToSky))));
		DrawNotice(G); DrawCaption(G.Caption, C.H - C.SafeBottom - 300.f);
		if (T > 2.2f) Line(bKeys ? "Enter: go on" : "Tap to go on", C.W * .5f, C.H - C.SafeBottom - 96.f, Style(Font::Hand, 38.f, White.WithAlpha(.62f * Clamp01(T - 2.2f)), 4.f));
		if (T > Game::EndingFor - .6f) Quad(C.W * .5f, C.H * .5f, C.W, C.H, Ink.WithAlpha(Clamp01((T - Game::EndingFor + .6f) / .55f)));
	}

	void Hud::DrawCaption(const Notice& N, float Y)
	{
		if (!N.IsOn()) return; const float A = Clamp01(N.Age * 5.f) * Clamp01((N.Life - N.Age) * 4.f), X = C.W * .5f; const bool bGod = N.Tone == 1; const TextStyle S = Style(Font::Hand, 50.f, (bGod ? Gold : Cream).WithAlpha(A), 5.f); const float W = Measure ? Measure(N.Big, Font::Hand, 50.f) : 600.f; const bool bTwo = W > 880.f;
		Round(X, Y, std::min(970.f, (bTwo ? 900.f : W) + 90.f), bTwo ? 150.f : 92.f, 40.f, Ink.WithAlpha(.62f * A)); if (bTwo) Wrapped(N.Big, X, Y - 3.f, 880.f, S); else Line(N.Big, X, Y - 2.f, S); if (bGod) { const float Nw = Measure ? Measure(N.Small, Font::Display, 42.f) : 120.f; Round(X, Y - (bTwo ? 92.f : 62.f), Nw + 60.f, 56.f, 28.f, Shade(Violet, .55f).WithAlpha(.95f * A)); Line(N.Small, X, Y - (bTwo ? 93.f : 63.f), Style(Font::Display, 42.f, White.WithAlpha(A), 4.f)); }
	}

	void Hud::DrawMoves()
	{
		Backdrop("hall", 1.04f, .5f, .5f); Embers(16, .7f); Mark(); const float X = C.W * .5f, T = C.SafeTop, B = C.H - C.SafeBottom; Head("YOUR THREE MOVES"); Line(Name("These are your keys", "Swipe anywhere on the screen"), X, T + 292.f, Style(Font::Hand, 56.f, Cream, 5.f)); Panel(X, T + 830.f, 980.f, 950.f, 44.f);
		const struct { const char* What; const char* How; const char* Or; } Rows[3] = { { "MOVE", "Left or right, to a clear lane", "or  A  and  D" }, { "JUMP", "Over fallen columns", "or  W  or  Space" }, { "SLIDE", "Under low beams", "or  S" } };
		for (int i = 0; i < 3; ++i)
		{
			const float Y = T + 530.f + 300.f * static_cast<float>(i); if (i) Thread(Y - 150.f, 860.f, .7f); if (i == 0) { MoveIcon(X - 352.f, Y, bKeys ? 132.f : 116.f, Swipe::Left); MoveIcon(X - 202.f, Y, bKeys ? 132.f : 116.f, Swipe::Right); } else MoveIcon(X - 277.f, Y, bKeys ? 158.f : 176.f, i == 1 ? Swipe::Up : Swipe::Down);
			const TextStyle Big = Style(Font::Display, 76.f, White, 5.f); Left(Rows[i].What, X - 84.f, Y - 62.f, Big); Left(Rows[i].How, X - 84.f, Y + 22.f, Style(Font::Hand, 44.f, Cream)); if (bKeys) Left(Rows[i].Or, X - 84.f, Y + 82.f, Style(Font::Hand, 42.f, Gold));
		}
		Line("We will try each one together, slowly.", X, B - 388.f, Style(Font::Hand, 54.f, Cream, 5.f)); PushButton("learn", "LET'S GO", X, B - 240.f, 720.f, 168.f, Orange, 84.f); Line(bKeys ? "You can also drag with the mouse" : "", X, B - 110.f, Style(Font::Hand, 42.f, Cream, 4.f)); Glide(PageFor);
	}

	void Hud::DrawHowTo(const Game& G)
	{
		Backdrop("hall", 1.04f, .5f, .5f); Embers(16, .7f); Mark(); const float X = C.W * .5f, T = C.SafeTop, B = C.H - C.SafeBottom; Head("HOW TO PLAY");
		const struct { const char* What; const char* How; } Rows[8] = { { "Move", "To a clear lane, or to pick a road" }, { "Jump", "Over columns and low fire" }, { "Slide", "Under beams and high fire" }, { "Your torch", "It is your life. Getting hit dims it." }, { "Embers", "Run through them to feed the torch" }, { "Lightning", "Smash through everything for a while" }, { "Red lanes", "The Hydra bites there. Get to another." }, { "Score", "Dodge late for more. A hit resets it." } };
		const float Step = 158.f; Panel(X, T + 268.f + Step * 4.f, 980.f, Step * 8.f + 60.f, 44.f); for (int i = 0; i < 8; ++i)
		{
			const float Y = T + 268.f + Step * (static_cast<float>(i) + .5f), Ix = X - 318.f; if (i) Thread(Y - Step * .5f, 860.f, .6f);
			switch (i) { case 0: MoveIcon(Ix - 44.f, Y + 10.f, bKeys ? 78.f : 76.f, Swipe::Left, 1.f, false); MoveIcon(Ix + 44.f, Y + 10.f, bKeys ? 78.f : 76.f, Swipe::Right, 1.f, false); break; case 1: MoveIcon(Ix, Y, bKeys ? 100.f : 112.f, Swipe::Up, 1.f, false); break; case 2: MoveIcon(Ix, Y, bKeys ? 100.f : 112.f, Swipe::Down, 1.f, false); break; case 3: FlameIcon(Ix, Y + 14.f, 42.f, 1.f); break; case 4: for (int k = 0; k < 3; ++k) { const float Ex = Ix - 46.f + 46.f * static_cast<float>(k), Ey = Y + (k == 1 ? -14.f : 12.f); Disc(Ex, Ey, 24.f, Orange.WithAlpha(.35f)); Disc(Ex, Ey, 15.f, Orange); Disc(Ex, Ey, 7.f, Tint(Gold, .6f)); } break; case 5: BoltIcon(Ix, Y, 88.f); break; case 7: Gilt(Ix, Y, 130.f, 76.f, 38.f, 5.f); Lit(Ix, Y, 130.f, 76.f, 38.f, Tint(Orange, .2f), Shade(Orange, .6f)); Line("x8", Ix, Y - 2.f, Style(Font::Hand, 58.f, White, 5.f)); break; default: for (int k = -1; k <= 1; ++k) Quad(Ix + 46.f * static_cast<float>(k), Y, 38.f, 96.f, k ? Shade(Cream, .45f) : Red); break; }
			Left(Rows[i].What, X - 208.f, Y - 30.f, Style(Font::Display, 52.f, Honey)); Left(Rows[i].How, X - 208.f, Y + 32.f, Style(Font::Hand, 43.f, Cream));
		}
		const float By = B - 150.f; PushButton("back", "BACK", G.Now == State::Title ? X - 246.f : X, By, 474.f, 138.f, Orange, 62.f); if (G.Now == State::Title) PushButton("moves", "TUTORIAL", X + 246.f, By, 474.f, 138.f, Deep, 58.f); Glide(PageFor);
	}

	void Hud::Setting(const char* Id, const char* What, float Y, int Value, const char* Word)
	{
		const float X = C.W * .5f; const std::string Row = std::string("row:") + Id; Buttons.push_back({ Row, X - 470.f, Y - 76.f, 940.f, 152.f, true }); if (bKeys && Focus == Row) Round(X, Y, 850.f, 124.f, 30.f, Gold.WithAlpha(.20f + .07f * std::sin(Clock * 5.f)), 0.f, 18.f); Left(What, X - 400.f, Y - 2.f, Style(Font::Hand, 56.f, bKeys && Focus == Row ? Honey : White));
		if (Word) { Gilt(X + 250.f, Y, 310.f, 88.f, 44.f, 5.f); Lit(X + 250.f, Y, 310.f, 88.f, 44.f, Tint(Deep, .22f), Shade(Deep, .6f)); Title(Word, X + 250.f, Y, 46.f, Honey, 0.f, 270.f); return; }
		for (int s = -1; s <= 1; s += 2) { const float Bx = s < 0 ? X - 30.f : X + 400.f; Buttons.push_back({ std::string(Id) + (s < 0 ? "-" : "+"), Bx - 50.f, Y - 62.f, 100.f, 124.f, true, false }); Gilt(Bx, Y, 72.f, 72.f, 36.f, 4.f); Lit(Bx, Y, 72.f, 72.f, 36.f, Tint(Deep, .22f), Shade(Deep, .6f)); Quad(Bx, Y, 34.f, 9.f, Honey); if (s > 0) Quad(Bx, Y, 9.f, 34.f, Honey); }
		for (int i = 0; i < 10; ++i) Round(X + 50.f + 30.f * static_cast<float>(i), Y, 20.f, 30.f + 4.f * static_cast<float>(i), 7.f, i < Value ? Gold : Grey.WithAlpha(.45f));
	}

	void Hud::DrawSettings()
	{
		Backdrop("hall", 1.04f, .5f, .5f); Embers(16, .7f); Mark(); const float X = C.W * .5f, B = C.H - C.SafeBottom; const int All = 3 + (bKeys ? 1 : 0) + (bDesktop ? 1 : 0); const float Step = 168.f, Top = C.SafeTop + 300.f; float Y = Top + 30.f + Step * .5f; Head("SETTINGS"); Panel(X, Top + 30.f + Step * static_cast<float>(All) * .5f, 980.f, Step * static_cast<float>(All) + 60.f, 44.f); for (int i = 1; i < All; ++i) Thread(Top + 30.f + Step * static_cast<float>(i), 860.f, .6f); auto Row = [&](const char* Id, const char* What, int V, const char* W = nullptr) { Setting(Id, What, Y, V, W); Y += Step; };
		Row("music", "Music", Chosen.Music); Row("sound", "Sounds", Chosen.Sound); Row("easy", "Speed", 0, Chosen.bEasy ? "RELAXED" : "NORMAL"); if (bKeys) Row("hints", "Keys on screen", 0, Chosen.bHints ? "ON" : "OFF"); if (bDesktop) Row("fullscreen", "Full screen", 0, bFullscreen ? "ON" : "OFF");
		Line(Chosen.bEasy ? "Relaxed: slower, and hits cost less." : "Normal: the full challenge.", X, Y + 10.f, Style(Font::Hand, 48.f, Cream, 5.f)); PushButton("back", "DONE", X, B - 200.f, 560.f, 152.f, Orange, 72.f); Glide(PageFor);
	}

	void Hud::DrawPause(const Game& G)
	{
		DrawRun(G); Dim(.60f); Fade(0.f, C.H, .30f, .55f); Mark(); const float X = C.W * .5f; float Y = C.H * .36f; Title("PAUSED", X, C.H * .20f, 140.f, Gold, 0.f, C.W - 160.f); Rule(X, C.H * .20f + 108.f, 760.f, 1.f); PushButton("resume", "KEEP RUNNING", X, Y, 820.f, 164.f, Orange, 68.f); Y += 182.f;
		auto Row = [&](const char* Id, const char* What) { PushButton(Id, What, X, Y, 640.f, 130.f, Deep, 52.f); Y += 148.f; }; if (G.bTutorial) Row("skip", "SKIP TUTORIAL"); Row("howto", "HOW TO PLAY"); Row("settings", "SETTINGS"); Row("restart", "START AGAIN"); Row("map", "CHAPTERS"); Glide(std::min(PageFor, G.StateFor) + .1f);
	}

	void Hud::DrawFallen(const Game& G)
	{
		const float In = Ease((G.StateFor - .7f) * 1.6f); if (In <= 0.f) return; const float X = C.W * .5f, B = C.H - C.SafeBottom; Backdrop("story1", 1.34f - .05f * Ease((G.StateFor - .7f) * .12f), .36f, .60f, In); Fade(C.H * .42f, B - 880.f, 0.f, .86f * In); Fade(B - 880.f, C.H, .86f * In, .97f * In); Mark();
		Title("YOUR FLAME WENT OUT", X, B - 880.f, 92.f, Orange.WithAlpha(In), 0.f, 980.f); Rule(X, B - 796.f, 760.f, In); const bool bBoss = G.IsLast() && G.Foe().Now != Battle::Phase::Away, bShrine = G.Checkpoint > Level(G.Id).From + 1.f; Wrapped(!bBoss ? "Every hit dims the torch. Run through embers to feed it again." : G.Id == LevelNight ? "Talos is still waiting. Leave the red lanes, jump the wave, and slide under his arm." : "The Hydra is still waiting. Watch for the red lanes, and jump or slide its fire.", X, B - 690.f, 860.f, Style(Font::Hand, 54.f, Cream.WithAlpha(In), 5.f));
		if (G.StateFor > 1.1f) { PushButton("retry", "TRY AGAIN", X, B - 522.f, 820.f, 170.f, Orange, 80.f); Line(bBoss && G.Foe().Now != Battle::Phase::Away ? (G.Id == LevelNight ? "The nails you pulled stay out. Your score is halved." : "Beaten heads stay beaten. Your score is halved.") : bShrine ? "From the last shrine, with half your score" : "From the start of this chapter", X, B - 404.f, Style(Font::Hand, 46.f, Honey, 4.f)); float By = B - 292.f; if (Fell > 1 && !Chosen.bEasy) { PushButton("easier", "MAKE IT EASIER", X, By, 640.f, 130.f, Deep, 52.f); By += 148.f; } PushButton("map", "CHAPTERS", X, By, 640.f, 130.f, Deep, 54.f); }
	}

	/// The end of a level: how it went, what it scored, and where the road goes on.
	void Hud::DrawDone(const Game& G, float T)
	{
		if (T <= 0.f) return; const float X = C.W * .5f, In = Ease(T * 2.f), Y = C.SafeTop + 150.f, B = C.H - C.SafeBottom; const bool bEnd = G.IsLast(), bNight = G.Id == LevelNight; Edges(Ink.WithAlpha(.5f * In));
		if (G.bTutorial) { Dim(.35f * In); Title("YOU ARE", X, Y + 60.f, 132.f, Cream.WithAlpha(In), 0.f, C.W - 130.f); Title("READY", X, Y + 216.f, 170.f, Gold.WithAlpha(In), 0.f, C.W - 130.f); Rule(X, Y + 340.f, 760.f, In); Wrapped("Zeus has just counted his fires. One is missing.", X, Y + 470.f, 860.f, Style(Font::Hand, 60.f, Cream.WithAlpha(In), 6.f)); if (T > .5f) { PushButton("next", "BEGIN THE STORY", X, B - 330.f, 900.f, 170.f, Orange, 72.f); PushButton("restart", "ONCE MORE", X, B - 160.f, 474.f, 124.f, Deep, 54.f); } return; }
		const LevelInfo& L = Level(G.Id); Title(bEnd ? (bNight ? "THE FLAME" : "THE LIGHT") : bDaily ? "TODAY'S RUN" : L.Number, X, Y, bEnd ? 112.f : 66.f, Cream.WithAlpha(In), 0.f, C.W - 130.f); Title(bEnd ? (bNight ? "IS YOURS" : "COMES HOME") : "COMPLETE", X, Y + 122.f, 118.f, Gold.WithAlpha(In), 0.f, C.W - 110.f); if (G.Caption.IsOn()) DrawCaption(G.Caption, Y + 290.f); else if (bDaily) Line(std::to_string(Chosen.Streak) + (Chosen.Streak == 1 ? " day in a row" : " days in a row"), X, Y + 214.f, Style(Font::Hand, 56.f, Honey.WithAlpha(In), 5.f));
		const Score& S = G.Tally; const float Cy = B - 790.f, H = 850.f; Panel(X, Cy, 980.f, H, 44.f, In); const float Pt = Cy - H * .5f; const int Have = FlamesFor(G); const struct { std::string Why; bool bOn; } Why[3] = { { "Finished", true }, { "One hit or none", S.Hits <= 1 }, { Thousands(L.Target) + " points", S.Total() >= L.Target } }; (void)Have;
		{	// what she carried home
			const float A = Ease(T * 2.f - 1.2f), Vy = Pt - 74.f; std::string Say_ = Brought == 1 ? "1 ember for the village" : Thousands(Brought) + " embers for the village"; for (int I = 0; I < Prefs::GreatFire; ++I) if (Newly >> I & 1) Say_ = std::string("A fire is lit:  ") + Hearths()[static_cast<size_t>(I)].Name; const TextStyle St = Style(Font::Hand, 50.f, (Newly ? Gold : Honey).WithAlpha(A), 5.f); const float W = (Measure ? Measure(Say_, St.Face, St.Size) : 500.f) + 130.f; if (Newly) Round(X, Vy, W, 74.f, 37.f, Gold.WithAlpha(.45f * A * (.7f + .3f * std::sin(Clock * 5.f))), 0.f, 30.f); Round(X, Vy, W, 74.f, 37.f, Ink.WithAlpha(.80f * A)); if (A > .5f) FlameIcon(X - W * .5f + 48.f, Vy + 6.f, 17.f, 1.f); Line(Say_, X + 28.f, Vy, St);
		}
		for (int i = 0; i < 3; ++i) { const float Fx = X + 284.f * static_cast<float>(i - 1), K = Clamp01((T - .4f - .35f * static_cast<float>(i)) * 3.f); if (Why[i].bOn && K > 0.f) FlameIcon(Fx, Pt + 120.f, 56.f * Pop(K), 1.f); else { Disc(Fx, Pt + 116.f, 44.f, Ink.WithAlpha(In)); Disc(Fx, Pt + 116.f, 36.f, Grey.WithAlpha(.55f * In)); } Line(Why[i].Why, Fx, Pt + 208.f, Style(Font::Hand, 40.f, (Why[i].bOn ? Gold : Cream).WithAlpha(In * (Why[i].bOn ? 1.f : .6f)))); }
		const double Count = static_cast<double>(Smooth01((T - .5f) / 1.5f)); Title(Thousands(static_cast<long long>(S.Points * Count)), X, Pt + 318.f, 138.f, White.WithAlpha(In), 0.f, 820.f);
		if (Place >= 0 && T > 2.f) { const float P = Pop((T - 2.f) * 4.f); Title(Place == 0 ? "NEW HIGH SCORE!" : "NUMBER " + std::to_string(Place + 1) + " ON THE BOARD", X, Pt + 424.f, 62.f * (.6f + .4f * P), Gold, 0.f, 820.f); } else if (Place < 0 && T > 2.f) Line("Best  " + Thousands(Chosen.Best(G.Id)), X, Pt + 424.f, Style(Font::Hand, 54.f, Cream));
		const struct { const char* What; std::string How; } Rows[4] = { { "Embers   /   smashed", Thousands(S.Embers) + "   /   " + Thousands(S.Smashed) }, { "Close calls   /   best multiplier", Thousands(S.Close) + "   /   x" + std::to_string(S.TopTimes) }, { "Flame still burning", "+" + Thousands(S.FlameBonus) }, { "Never hit", S.CleanBonus ? "+" + Thousands(S.CleanBonus) : std::string("-") } };
		for (int i = 0; i < 4; ++i) { const float A = Ease(T * 2.5f - 1.4f - .35f * static_cast<float>(i)), Ry = Pt + 512.f + 72.f * static_cast<float>(i), Rw = Measure ? Measure(Rows[i].How, Font::Hand, 52.f) : 90.f; Left(Rows[i].What, X - 384.f, Ry, Style(Font::Hand, 46.f, Cream.WithAlpha(A))); Line(Rows[i].How, X + 384.f - Rw * .5f, Ry, Style(Font::Hand, 52.f, Gold.WithAlpha(A))); }
		if (T > .9f) { const int N = bDaily ? -1 : G.Next(); if (N >= 0) { PushButton("next", N == LevelNight ? "THE LONG NIGHT" : N == LevelHydra ? "ON TO THE GATE" : N == LevelSea ? "INTO THE SEA" : "INTO THE DARK", X, B - 260.f, 900.f, 158.f, Orange, 72.f); } else PushButton("map", "CHAPTERS", X, B - 260.f, 900.f, 158.f, Orange, 72.f); PushButton("restart", "PLAY AGAIN", X - 246.f, B - 112.f, 474.f, 122.f, Deep, 54.f); if (Newly || (N >= 0 && !bDaily)) PushButton("village", "THE VILLAGE", X + 246.f, B - 112.f, 474.f, 122.f, Teal, 46.f); else PushButton(N >= 0 ? "map" : "scores", N >= 0 ? "CHAPTERS" : "HIGH SCORES", X + 246.f, B - 112.f, 474.f, 122.f, Deep, 46.f); }
	}

	// ---- pointer ----

	void Hud::PointerDown(Game& G, float X, float Y)
	{
		(void)G; Pressed.clear(); StartX = X; StartY = Y; bTracking = false;
		for (auto B = Buttons.rbegin(); B != Buttons.rend(); ++B) if (X >= B->X - 10.f && X <= B->X + B->W + 10.f && Y >= B->Y - 10.f && Y <= B->Y + B->H + 10.f) { if (B->bEnabled) Pressed = B->Id; return; }
		bTracking = true;
	}

	void Hud::Hover(float X, float Y) { for (const Button& B : Buttons) if (B.bStop && B.bEnabled && X >= B.X && X <= B.X + B.W && Y >= B.Y && Y <= B.Y + B.H) Focus = B.Id; }

	void Hud::PointerMove(Game& G, float X, float Y)
	{
		const float Dx = X - StartX, Dy = Y - StartY; if (!bTracking || Dx * Dx + Dy * Dy < SwipeUnits * SwipeUnits) return;
		if (G.Now == State::Title && Open == Page::Map) { bTracking = false; Focus = "level:" + std::to_string(Sel); if (std::fabs(Dy) >= std::fabs(Dx)) { const std::string Was = Focus; Navigate(G, Dy < 0.f ? Swipe::Down : Swipe::Up); if (Focus.rfind("level:", 0) != 0) Focus = Was; } else Navigate(G, Dx < 0.f ? Swipe::Right : Swipe::Left); return; }      // pulling the map along
		if (G.Now != State::Running) return;
		bTracking = false;                                   // fires as soon as the finger moves far enough, not on release
		if (std::fabs(Dx) > std::fabs(Dy)) G.OnSwipe(Dx > 0.f ? Swipe::Right : Swipe::Left); else G.OnSwipe(Dy > 0.f ? Swipe::Down : Swipe::Up);
	}

	void Hud::PointerUp(Game& G, float X, float Y)
	{
		const std::string Id = Pressed; const bool bTap = bTracking && std::fabs(X - StartX) < TapSlop && std::fabs(Y - StartY) < TapSlop; PointerCancel();
		if (!Id.empty()) { for (const Button& B : Buttons) if (B.Id == Id && B.bEnabled && X >= B.X - 30.f && X <= B.X + B.W + 30.f && Y >= B.Y - 30.f && Y <= B.Y + B.H + 30.f) { Press(G, Id); return; } return; }
		if (bTap && G.Now == State::Running) G.Answer(); else if (bTap && G.Now == State::Won) G.SkipEnding();
	}

	void Hud::Press(Game& G, const std::string& Id)
	{
		auto Keep = [this]() { if (Host) Host("save"); }; auto Run = [&](int L, bool bLearn) { const bool bToday = Id == "daily" || ((Id == "restart" || Id == "again") && bDaily); Show(Page::None); G.bEasy = Chosen.bEasy; bDaily = bToday; if (Chosen.Last != L) { Chosen.Last = L; Keep(); } Onward = -1; G.Seed = bLearn ? 0 : bToday ? static_cast<uint64_t>(Today) : Chosen.Best(L) ? static_cast<uint64_t>(1000 + ++Chosen.Runs) : 0; G.Begin(L, bLearn || (L == LevelHydra && Chosen.bGuide && Chosen.Best(LevelHydra) == 0 && Chosen.BestFlames == 0) || (L == LevelNight && Chosen.bGuide && Chosen.Best(LevelNight) == 0)); Veil = 1.f; Fell = 0; Place = -1; if (Host) Host("hush"); }; auto Turn = [&](int& V, int By) { V = std::max(0, std::min(10, V + By)); Keep(); };
		G.PipStage = Chosen.PipStage();
		if (Id == "village") { if (G.Now == State::Won) { Onward = bDaily ? -1 : G.Next(); G.ToTitle(); Veil = 1.f; CameFrom = Page::Map; } else CameFrom = Open; Show(Page::Village); } else if (Id.rfind("fire:", 0) == 0) { Spot_ = Id[5] - '0'; SelFor = 0.f; Focus = Id; }
		else if (Id == "again") Run(Chosen.Last < 0 ? 0 : bDaily ? Chosen.DailyLevel(Today) : Chosen.Last, false); else if (Id == "onward") Run(Onward, false); else if (Id == "run") Run(BoardOf, false);
		else if (Id == "play") Show(Chosen.bStory ? Page::Map : Page::Story); else if (Id == "told") { Chosen.bStory = true; Keep(); if (Host) Host("hush"); Show(Page::Lesson); } else if (Id == "nolesson") { Chosen.bLearned = true; Chosen.bGuide = false; Keep(); Run(LevelTheft, false); }
		else if (Id.rfind("level:", 0) == 0) { const int L = Id[6] - '0'; if (Chosen.IsOpen(L)) { if (L == Sel && SelFor > .05f) Run(L, false); else { Sel = L; SelFor = 0.f; Focus = Id; } } } else if (Id == "go") Run(Sel, false); else if (Id == "daily") Run(Chosen.DailyLevel(Today), false); else if (Id == "next") Run(G.Next(), false); else if (Id == "map") { G.ToTitle(); Veil = 1.f; Show(Page::Map); } else if (Id == "scores") { if (G.Now == State::Won) G.ToTitle(); CameFrom = Open; Show(Page::Scores); } else if (Id == "board-" || Id == "board+" || Id == "row:board") { const std::string F = Focus; BoardOf = (BoardOf + (Id == "board-" ? LevelCount - 1 : 1)) % LevelCount; Place = -1; Focus = F; }
		else if (Id == "moves") Show(Page::Moves); else if (Id == "learn") { Chosen.bGuide = true; Run(LevelTheft, true); } else if (Id == "howto") { CameFrom = Open; Show(Page::HowTo); } else if (Id == "settings") { CameFrom = Page::None; Show(Page::Settings); } else if (Id == "back") Back(G);
		else if (Id == "skip") { Chosen.bLearned = true; Keep(); Run(LevelTheft, false); } else if (Id == "restart") Run(G.Id, G.bTutorial);
		else if (Id == "pause") { G.Pause(); Show(Page::None); } else if (Id == "resume") G.Resume(); else if (Id == "title") { Show(Page::None); G.ToTitle(); Veil = 1.f; } else if (Id == "retry") { G.Retry(); Veil = 1.f; }
		else if (Id == "easier") { Chosen.bEasy = G.bEasy = true; Keep(); G.Retry(); Veil = 1.f; } else if (Id == "quit") { if (Host) Host("quit"); }
		else if (Id == "music-") Turn(Chosen.Music, -1); else if (Id == "music+") Turn(Chosen.Music, 1); else if (Id == "sound-") { Turn(Chosen.Sound, -1); G.Say("light"); } else if (Id == "sound+") { Turn(Chosen.Sound, 1); G.Say("light"); }
		else if (Id == "row:easy") { Chosen.bEasy = !Chosen.bEasy; G.bEasy = Chosen.bEasy; Keep(); } else if (Id == "row:hints") { Chosen.bHints = !Chosen.bHints; Keep(); } else if (Id == "row:fullscreen") { bFullscreen = !bFullscreen; if (Host) Host("fullscreen"); }
		if (G.Now == State::Title || G.Now == State::Paused) G.Say("swish", .6f);
	}

	void Hud::Navigate(Game& G, Swipe W)
	{
		if (G.Now == State::Running) return;
		if ((Focus == "row:music" || Focus == "row:sound") && (W == Swipe::Left || W == Swipe::Right)) { Press(G, Focus.substr(4) + (W == Swipe::Left ? "-" : "+")); return; }
		if (Focus == "row:board" && (W == Swipe::Left || W == Swipe::Right)) { Press(G, W == Swipe::Left ? "board-" : "board+"); return; }
		if (Focus.rfind("row:", 0) == 0 && (W == Swipe::Left || W == Swipe::Right)) { const std::string Id = Focus; Press(G, Id); return; }
		if (Open == Page::Map && (W == Swipe::Up || W == Swipe::Down) && (Focus.rfind("level:", 0) == 0 || Focus == "go"))      // up and down the road, not across the page
		{
			const bool bGo = Focus == "go"; const int L = bGo ? Sel : Focus[6] - '0'; std::string To; if (W == Swipe::Up) To = bGo ? "level:" + std::to_string(Sel) : L == LevelNight ? "level:3" : L == LevelHydra ? "level:" + std::to_string(Chosen.Best(LevelSea) >= Chosen.Best(LevelDead) ? LevelSea : LevelDead) : L == LevelTheft ? "back" : "level:0";
			else if (!bGo) { const int N = L == LevelTheft ? (Chosen.Best(LevelSea) && !Chosen.Best(LevelDead) ? LevelDead : LevelSea) : L == LevelNight ? -1 : L == LevelHydra ? LevelNight : LevelHydra; To = N >= 0 && Chosen.IsOpen(N) ? "level:" + std::to_string(N) : "go"; }
			if (!To.empty()) { Focus = To; G.Say("swish", .45f); } return;
		}
		const Button* Here = nullptr; for (const Button& B : Buttons) if (B.Id == Focus) Here = &B; if (!Here) return; const Button* Best = nullptr; float Least = 1e9f; const float Dx = W == Swipe::Left ? -1.f : W == Swipe::Right ? 1.f : 0.f, Dy = W == Swipe::Up ? -1.f : W == Swipe::Down ? 1.f : 0.f;
		for (const Button& B : Buttons) { if (!B.bStop || !B.bEnabled || &B == Here) continue; const float X = B.X + B.W * .5f - Here->X - Here->W * .5f, Y = B.Y + B.H * .5f - Here->Y - Here->H * .5f, Along = X * Dx + Y * Dy, Across = std::fabs(X * Dy) + std::fabs(Y * Dx); if (Along < (Dy != 0.f ? 60.f : 20.f) || (Dx != 0.f && Across > 60.f)) continue; const float Far = Along + Across * .6f; if (Far < Least) { Least = Far; Best = &B; } }
		if (Best) { Focus = Best->Id; G.Say("swish", .45f); }
	}

	void Hud::Confirm(Game& G)
	{
		if (G.Now == State::Running) { G.Answer(); return; } if (G.Now == State::Won && G.IsEnding()) { G.SkipEnding(); return; }
		for (const Button& B : Buttons) if (B.Id == Focus && B.bStop && B.bEnabled) { const std::string Id = Focus; Press(G, Id); return; }
	}

	bool Hud::Back(Game& G)
	{
		if (G.Now == State::Running) { if (G.Foe().IsFinishing()) return true; G.Pause(); Show(Page::None); return true; }
		if (Open != Page::None) { if (Open == Page::Story && Host) Host("hush"); const Page To = Open == Page::Moves ? Page::Lesson : (Open == Page::Scores || Open == Page::HowTo || Open == Page::Village) && CameFrom == Page::Map && G.Now == State::Title ? Page::Map : Page::None; CameFrom = Page::None; Show(To); return true; }
		if (G.Now == State::Won && G.IsEnding()) { G.SkipEnding(); return true; }
		if (G.Now == State::Paused) { G.Resume(); return true; } if (G.Now != State::Title) { G.ToTitle(); Veil = 1.f; return true; } return false;
	}
}
