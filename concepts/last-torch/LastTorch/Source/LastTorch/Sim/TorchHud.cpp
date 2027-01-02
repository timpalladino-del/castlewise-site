#include "TorchHud.h"
#include <cstdio>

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

	void Hud::Lit(float Cx, float Cy, float W, float H, float R, Colour Top, Colour Foot)
	{
		const size_t Start = Out->empty() || Out->back().bText ? 0 : Out->back().Verts.size(); Round(Cx, Cy, W, H, R, Top); auto& V = Out->back().Verts;
		for (size_t i = Start; i < V.size(); ++i) { const float K = Clamp01((V[i].y - Cy) / H + .5f), A = V[i].C.a; const Colour Q = Lerp(Top, Foot, K); V[i].C = A <= 0.f ? Q.WithAlpha(0.f) : Q; }
	}

	void Hud::Gilt(float Cx, float Cy, float W, float H, float R, float Wide, float A)
	{
		A = A * A * A;      // the layers underneath arrive last, so nothing shows through while a page fades in
		const Colour Bright(1.f, .90f, .58f, A), Old(.58f, .33f, .10f, A); Round(Cx, Cy + 7.f, W + Wide * 2.f + 12.f, H + Wide * 2.f + 12.f, R + Wide + 6.f, Ink.WithAlpha(.30f * A)); Round(Cx, Cy, W + Wide * 2.f + 8.f, H + Wide * 2.f + 8.f, R + Wide + 4.f, Ink.WithAlpha(A));
		Lit(Cx, Cy, W + Wide * 2.f, H + Wide * 2.f, R + Wide, Bright, Old); Lit(Cx, Cy, W + Wide, H + Wide, R + Wide * .5f, Shade(Gold, .80f).WithAlpha(A), Colour(.96f, .70f, .28f, A)); Round(Cx, Cy, W + 3.f, H + 3.f, R + 1.5f, Ink.WithAlpha(A));
	}

	void Hud::Panel(float Cx, float Cy, float W, float H, float R, float A, bool bWaves)
	{
		Gilt(Cx, Cy, W, H, R, 5.f, A); Lit(Cx, Cy, W, H, R, Colour(.20f, .17f, .36f, A), Colour(.075f, .06f, .15f, A)); Round(Cx, Cy - H * .5f + 9.f, W - R * 2.f, 3.f, 1.5f, White.WithAlpha(.16f * A)); if (bWaves) Waves(Cx, Cy + H * .5f - 15.f, W - R * 2.f, 17.f, Gold.WithAlpha(.20f * A));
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

	void Hud::PushButton(const std::string& Id, const std::string& Label, float Cx, float Cy, float W, float H, Colour Fill, float Size, bool bEnabled)
	{
		Buttons.push_back({ Id, Cx - W * 0.5f, Cy - H * 0.5f, W, H, bEnabled }); if (bKeys && Focus == Id) Ring(Cx, Cy + 7.f, W + 26.f, H + 34.f, 46.f);
		const bool bDown = Pressed == Id && bEnabled; const float R = std::min(34.f, H * .38f), Lip = std::min(14.f, H * .13f), Y = Cy + (bDown ? Lip * .7f : 0.f); if (!bEnabled) Fill = Grey;
		Gilt(Cx, Cy + Lip * .5f, W, H + Lip, R, 6.f); Round(Cx, Cy + Lip, W, H, R, Shade(Fill, .46f)); Lit(Cx, Y, W, H, R, Tint(Fill, .22f), Shade(Fill, .74f)); Lit(Cx, Y - H * .23f, W - 18.f, H * .40f, R * .72f, White.WithAlpha(.30f), White.WithAlpha(.02f)); Round(Cx, Y + H * .5f - 7.f, W - R * 1.7f, 3.f, 1.5f, White.WithAlpha(.22f));
		if (H > 105.f) Waves(Cx, Y + H * .5f - 19.f, W - R * 2.2f, 17.f, Shade(Fill, .42f).WithAlpha(.55f));
		TextStyle S = Style(Font::Display, Size, White, std::max(3.f, Size * .06f));
		if (Measure) { const float Have = Measure(Label, S.Face, S.Size); if (Have > W - 44.f) S.Size *= (W - 44.f) / Have; }
		Line(Label, Cx, Y, S);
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

	std::string Prefs::Write() const { char B[160]; std::snprintf(B, sizeof B, "music %d\nsound %d\neasy %d\nhints %d\nlearned %d\nembers %d\nflames %d\n", Music, Sound, bEasy ? 1 : 0, bHints ? 1 : 0, bLearned ? 1 : 0, BestEmbers, BestFlames); return B; }
	void Prefs::Read(const std::string& From)
	{
		auto Get = [&From](const char* K, int Low, int High, int Was) { const std::string Key = std::string(K) + " "; const size_t At = From.find(Key); if (At == std::string::npos || (At && From[At - 1] != '\n')) return Was; int V = Was; if (std::sscanf(From.c_str() + At + Key.size(), "%d", &V) != 1) return Was; return std::max(Low, std::min(High, V)); };
		Music = Get("music", 0, 10, Music); Sound = Get("sound", 0, 10, Sound); bEasy = Get("easy", 0, 1, bEasy) != 0; bHints = Get("hints", 0, 1, bHints) != 0; bLearned = Get("learned", 0, 1, bLearned) != 0; BestEmbers = Get("embers", 0, 999999, BestEmbers); BestFlames = Get("flames", 0, 3, BestFlames);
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
		Clock += Real; PageFor += Real;
		for (const Event& E : Events)
		{
			if (E.Type == EventType::Sound && E.Text == "ember") Punch = 1.f;
			if (E.Type == EventType::Sound && E.Text == "hurt") Flash = 1.f;
			if (E.Type == EventType::Sound && E.Text == "out") ++Fell;
			if (E.Type == EventType::Save && E.Text == "learned") { Chosen.bLearned = true; if (Host) Host("save"); }
			if (E.Type == EventType::Save && E.Text == "won") { bBest = G.Tally.Embers > Chosen.BestEmbers; Chosen.BestEmbers = std::max(Chosen.BestEmbers, G.Tally.Embers); Chosen.BestFlames = std::max(Chosen.BestFlames, FlamesFor(G)); Chosen.bLearned = true; Fell = 0; if (Host) Host("save"); }
		}
		Punch = std::max(0.f, Punch - Real * 5.f); Flash = std::max(0.f, Flash - Real * 2.2f); Shown += (G.Flame - Shown) * (1.f - std::exp(-7.f * Real)); Veil = std::max(0.f, Veil - Real * 2.f);
	}

	void Hud::Draw(const Game& G, const Canvas& InC, DrawList& O)
	{
		C = InC; Out = &O; Buttons.clear();
		const float Low = G.Now == State::Running ? Clamp01((.32f - G.Flame) * 4.f) : 0.f; Edges(Colour(.03f, .01f, .10f, .18f + .55f * Low * (.8f + .2f * std::sin(Clock * 5.f)))); Edges(Red.WithAlpha(.55f * Flash)); Edges(Cyan.WithAlpha(.26f * G.Dash));
		if (Open != Page::None && (G.Now == State::Title || G.Now == State::Paused))
			switch (Open) { case Page::Story: DrawStory(); break; case Page::Moves: DrawMoves(); break; case Page::HowTo: DrawHowTo(G); break; default: DrawSettings(); break; }
		else switch (G.Now)
		{
		case State::Title: DrawTitle(G); break;
		case State::Running: DrawRun(G); if (G.Ready > 0.f) DrawReady(G); else if (G.IsAsking()) DrawAsk(G); else { DrawFork(G); DrawNotice(G); DrawKeys(G); } break;
		case State::Paused: DrawPause(G); break;
		case State::Fallen: DrawFallen(G); break;
		case State::Won: if (G.Dawn < 1.f || G.StateFor < 4.2f) DrawNotice(G); else DrawWon(G); break;
		}
		if (Veil > 0.f) Quad(C.W * .5f, C.H * .5f, C.W, C.H, Ink.WithAlpha(Veil));
		// the arrow keys always stand on something: the page's first button to begin with
		bool bHave = false; for (const Button& B : Buttons) bHave |= B.bStop && B.Id == Focus; if (!bHave) { Focus.clear(); for (const Button& B : Buttons) if (B.bStop && B.bEnabled) { Focus = B.Id; break; } }
		Out = nullptr;
	}

	void Hud::DrawRun(const Game& G)
	{
		const float Y = C.SafeTop + 92.f, X = C.W * .5f - 30.f, W = 560.f, In = Ease(G.StateFor * 2.f - (G.Checkpoint > 0.f ? -1.f : .6f)), Up = (1.f - In) * -220.f; if (In <= 0.f) return;
		const float F = Clamp01(Shown); const bool bLow = F < .3f;
		Gilt(X + 20.f, Y + Up, W, 42.f, 21.f, 6.f); Lit(X + 20.f, Y + Up, W, 42.f, 21.f, Shade(Night, .6f), Tint(Night, .10f));
		const float L = std::max(42.f, W * F), Cx = X + 20.f - W * .5f + L * .5f; const Colour Hot = bLow ? Lerp(Red, Orange, .5f + .5f * std::sin(Clock * 9.f)) : Orange; Lit(Cx, Y + Up, L, 40.f, 20.f, Lerp(Hot, Gold, .55f), Shade(Lerp(Hot, Red, .35f), .92f)); Lit(Cx, Y + Up - 9.f, std::max(10.f, L - 24.f), 14.f, 7.f, White.WithAlpha(.62f), White.WithAlpha(.05f)); for (int i = 1; i < 4; ++i) { const float Tx = X + 20.f - W * .5f + W * .25f * static_cast<float>(i); Quad(Tx, Y + Up + 10.f, 3.f, 20.f, Ink.WithAlpha(.28f)); } if (F > .12f) { const float Gl = Clock * .35f, Gx = (Gl - std::floor(Gl)) * (L + 160.f) - 80.f; for (int i = 0; i < 2; ++i) { const float A0 = std::max(20.f, std::min(L - 20.f, Gx)), A1 = std::max(20.f, std::min(L - 20.f, Gx + (i ? -60.f : 60.f))), Ox = X + 20.f - W * .5f; const Colour Cw = White.WithAlpha(.34f), C0 = White.WithAlpha(0.f); Tri({ Ox + A0, Y + Up - 18.f, Cw }, { Ox + A1, Y + Up - 18.f, C0 }, { Ox + A1, Y + Up + 18.f, C0 }); Tri({ Ox + A0, Y + Up - 18.f, Cw }, { Ox + A1, Y + Up + 18.f, C0 }, { Ox + A0, Y + Up + 18.f, Cw }); } }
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
		if (G.Now == State::Running && !G.Boss.IsFinishing()) { const float Bx = C.W - 84.f, By = Y; Buttons.push_back({ "pause", Bx - 54.f, By - 54.f, 108.f, 108.f, true, false }); Gilt(Bx, By, 78.f, 78.f, 39.f, 6.f); Lit(Bx, By, 78.f, 78.f, 39.f, Tint(Night, .18f), Shade(Night, .6f)); Quad(Bx - 12.f, By, 11.f, 36.f, Cream); Quad(Bx + 12.f, By, 11.f, 36.f, Cream); if (bKeys && G.Ready <= 0.f) KeyCap(Bx, By + 84.f, 44.f, "Esc"); }
		if (G.Now == State::Running && G.bLearning && G.S < 300.f && G.S > 8.f && !G.IsAsking() && G.Ready <= 0.f) { const float Bx = C.W - 120.f, By = Y + 178.f; Buttons.push_back({ "skip", Bx - 96.f, By - 34.f, 192.f, 68.f, true, false }); Round(Bx, By, 192.f, 60.f, 30.f, Ink.WithAlpha(.62f)); Line("Skip lesson", Bx, By - 1.f, Style(Font::Hand, 34.f, Cream)); }
	}

	void Hud::DrawNotice(const Game& G)
	{
		const Notice& N = G.Told; if (!N.IsOn()) return;
		const float In = Pop(N.Age * 5.5f), Gone = Clamp01((N.Life - N.Age) * 5.f), A = Gone * Clamp01(N.Age * 9.f); const Colour Tone = N.Tone == 1 ? Tint(Red, .18f) : N.Tone == 2 ? Gold : White; const bool bFork = G.ForkShown() > 0.f; const float Y = C.SafeTop + (bFork ? 262.f : 385.f);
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
		const float K = G.ForkShown(); if (K <= 0.f) return; const int Lean = G.ForkLean(); const float Y = C.SafeTop + 452.f;
		for (int s = -1; s <= 1; s += 2)
		{
			const bool bOn = Lean == s; const float W = C.W * .5f - 62.f, X = C.W * .5f + static_cast<float>(s) * (C.W * .25f - 2.f + (1.f - Pop(K)) * 620.f), B = bOn ? 1.04f : .95f; const Colour Col = s < 0 ? Teal : Violet; Gilt(X, Y, W * B, 196.f * B, 36.f, bOn ? 9.f : 5.f); const Colour Cf = bOn ? Tint(Col, .08f) : Shade(Col, .62f); Lit(X, Y, W * B, 196.f * B, 36.f, Tint(Cf, .16f), Shade(Cf, .58f)); Waves(X, Y + 78.f * B, W * B - 80.f, 22.f, White.WithAlpha(bOn ? .36f : .18f)); if (bOn) Round(X, Y - 85.f * B, W * B - 64.f, 5.f, 2.5f, White.WithAlpha(.6f));
			Title(s < 0 ? "OCEAN" : "UNDERWORLD", X, Y - 34.f, 66.f, White, 0.f, W - 60.f); Line(s < 0 ? "Calm, lots of embers" : "Risky, hides a relic", X, Y + 34.f, Style(Font::Hand, 44.f, Cream)); if (bKeys) KeyCap(X, Y + 158.f, 104.f, "", s < 0 ? Swipe::Left : Swipe::Right, bOn ? 1.f : 0.f); else Arrow(X + static_cast<float>(s) * (8.f * std::sin(Clock * 7.f)), Y + 148.f, static_cast<float>(s), 0.f, 92.f, bOn ? Gold : White, 1.f);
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
		if (!bKeys || !Chosen.bHints || G.Boss.IsFinishing()) return; const float S = 56.f, Y = C.H - C.SafeBottom - 62.f; const TextStyle St = Style(Font::Hand, 38.f, Cream); auto Wide = [&](const char* T) { return Measure ? Measure(T, Font::Hand, 38.f) : 80.f; };
		const float All = S * 4.f + 8.f + Wide("Move") + Wide("Jump") + Wide("Slide") + 3.f * 14.f + 2.f * 46.f; float X = C.W * .5f - All * .5f; Round(C.W * .5f, Y + 3.f, All + 64.f, 88.f, 44.f, Ink.WithAlpha(.58f));
		auto Cap = [&](Swipe W) { KeyCap(X + S * .5f, Y, S, "", W); X += S + 8.f; }; Cap(Swipe::Left); Cap(Swipe::Right); X += 6.f; X += Left("Move", X, Y, St) + 46.f; Cap(Swipe::Up); X += 6.f; X += Left("Jump", X, Y, St) + 46.f; Cap(Swipe::Down); X += 6.f; Left("Slide", X, Y, St);
	}

	void Hud::DrawTitle(const Game& G)
	{
		const float In = Ease(G.StateFor * 1.2f), X = C.W * .5f, Y = C.SafeTop + 200.f, B = C.H - C.SafeBottom; Title("THE LAST", X, Y, 104.f, Cream.WithAlpha(In), 0.f, C.W - 160.f); Title("TORCH", X, Y + 158.f, 214.f, Gold.WithAlpha(In), 0.f, C.W - 130.f); Rule(X, Y + 292.f, 760.f, In); Line("Carry it home", X, Y + 366.f, Style(Font::Hand, 54.f, Cream.WithAlpha(In), 6.f));
		const Vertex S0{ 0.f, B - 760.f, Ink.WithAlpha(0.f) }, S1{ C.W, B - 760.f, Ink.WithAlpha(0.f) }, E0{ 0.f, C.H, Ink.WithAlpha(.86f) }, E1{ C.W, C.H, Ink.WithAlpha(.86f) }; Tri(S0, S1, E1); Tri(S0, E1, E0);
		PushButton("play", Chosen.bLearned ? "PLAY" : "START", X, B - 440.f, 640.f, 158.f, Orange, 92.f);
		const float Ry = B - 246.f; if (bDesktop) { PushButton("howto", "HOW TO PLAY", X - 272.f, Ry, 400.f, 112.f, Teal, 46.f); PushButton("settings", "SETTINGS", X + 112.f, Ry, 310.f, 112.f, Violet, 46.f); PushButton("quit", "QUIT", X + 378.f, Ry, 164.f, 112.f, Grey, 46.f); } else { PushButton("howto", "HOW TO PLAY", X - 222.f, Ry, 410.f, 112.f, Teal, 48.f); PushButton("settings", "SETTINGS", X + 222.f, Ry, 410.f, 112.f, Violet, 48.f); }
		if (Chosen.BestEmbers > 0) { for (int i = 0; i < 3; ++i) { const float Fx = X - 250.f + 62.f * static_cast<float>(i); if (i < Chosen.BestFlames) FlameIcon(Fx, B - 590.f, 22.f, 1.f); else Disc(Fx, B - 590.f, 16.f, Grey.WithAlpha(.8f)); } Left("Best run  " + Thousands(Chosen.BestEmbers) + " embers", X - 50.f, B - 592.f, Style(Font::Hand, 44.f, Cream.WithAlpha(In), 5.f)); }
		if (bKeys) { const TextStyle St = Style(Font::Hand, 38.f, Cream); const float Hy = B - 92.f; float Hx = X - 334.f; for (Swipe W : { Swipe::Left, Swipe::Right, Swipe::Up, Swipe::Down }) { KeyCap(Hx, Hy, 50.f, "", W); Hx += 58.f; } Hx += Left("Choose", Hx - 12.f, Hy, St) + 78.f; const float W = KeyCap(Hx, Hy, 50.f, "Enter"); Left("Select, or click", Hx + W * .5f + 16.f, Hy, St); }
	}

	void Hud::DrawStory()
	{
		Dim(.66f * Ease(PageFor * 2.f)); const float X = C.W * .5f, B = C.H - C.SafeBottom; const char* const Lines[4] = { "Every fire in the world has gone out.", "The gods kept one last flame for themselves.", "Tonight, you stole it.", "Now carry it home, before the dark catches you." };
		FlameIcon(X, C.H * .20f, 92.f, 1.f); for (int i = 0; i < 4; ++i) { const float A = Ease((PageFor - .3f - 1.5f * static_cast<float>(i)) * 1.6f); Wrapped(Lines[i], X, C.H * .33f + 190.f * static_cast<float>(i) + 16.f * (1.f - A), 960.f, Style(Font::Hand, i == 2 ? 76.f : 60.f, (i == 2 ? Gold : Cream).WithAlpha(A))); }
		PushButton("moves", "NEXT", X, B - 250.f, 480.f, 140.f, Orange, 76.f);
	}

	void Hud::DrawMoves()
	{
		Dim(.74f); const float X = C.W * .5f, T = C.SafeTop, B = C.H - C.SafeBottom; Title("YOUR THREE MOVES", X, T + 130.f, 110.f, Gold, 0.f, C.W - 110.f); Rule(X, T + 214.f, 760.f, 1.f); Line(Name("These are your keys", "Swipe anywhere on the screen"), X, T + 292.f, Style(Font::Hand, 56.f, Cream));
		const struct { const char* What; const char* How; const char* Or; } Rows[3] = { { "MOVE", "Left or right, to a clear lane", "or  A  and  D" }, { "JUMP", "Over fallen columns", "or  W  or  Space" }, { "SLIDE", "Under low beams", "or  S" } };
		for (int i = 0; i < 3; ++i)
		{
			const float Y = T + 500.f + 320.f * static_cast<float>(i); Panel(X, Y, 900.f, 274.f, 40.f); if (i == 0) { MoveIcon(X - 352.f, Y, bKeys ? 132.f : 116.f, Swipe::Left); MoveIcon(X - 202.f, Y, bKeys ? 132.f : 116.f, Swipe::Right); } else MoveIcon(X - 277.f, Y, bKeys ? 158.f : 176.f, i == 1 ? Swipe::Up : Swipe::Down);
			const TextStyle Big = Style(Font::Display, 76.f, White, 5.f); Left(Rows[i].What, X - 84.f, Y - 62.f, Big); Left(Rows[i].How, X - 84.f, Y + 22.f, Style(Font::Hand, 42.f, Cream)); if (bKeys) Left(Rows[i].Or, X - 84.f, Y + 82.f, Style(Font::Hand, 40.f, Gold));
		}
		Line("We will try each one together, slowly.", X, B - 388.f, Style(Font::Hand, 54.f, Cream)); PushButton("learn", "LET'S GO", X, B - 246.f, 620.f, 148.f, Orange, 82.f); Line(bKeys ? "You can also drag with the mouse" : "", X, B - 112.f, Style(Font::Hand, 40.f, Cream.WithAlpha(.75f)));
	}

	void Hud::DrawHowTo(const Game& G)
	{
		Dim(.80f); const float X = C.W * .5f, T = C.SafeTop, B = C.H - C.SafeBottom; Title("HOW TO PLAY", X, T + 92.f, 108.f, Gold, 0.f, C.W - 130.f); Rule(X, T + 176.f, 760.f, 1.f);
		const struct { const char* What; const char* How; } Rows[7] = { { "Move", "To a clear lane, or to pick a road" }, { "Jump", "Over columns and low fire" }, { "Slide", "Under beams and high fire" }, { "Your torch", "It is your life. Getting hit dims it." }, { "Embers", "Run through them to feed the torch" }, { "Lightning", "Smash through everything for a while" }, { "Red lanes", "The Hydra bites there. Get to another." } };
		const float Step = 176.f; for (int i = 0; i < 7; ++i)
		{
			const float Y = T + 312.f + Step * static_cast<float>(i), Ix = X - 352.f; Panel(X, Y, 930.f, Step - 30.f, 34.f, 1.f, false);
			switch (i) { case 0: MoveIcon(Ix - 50.f, Y, bKeys ? 88.f : 84.f, Swipe::Left, 1.f, false); MoveIcon(Ix + 50.f, Y, bKeys ? 88.f : 84.f, Swipe::Right, 1.f, false); break; case 1: MoveIcon(Ix, Y, bKeys ? 100.f : 112.f, Swipe::Up, 1.f, false); break; case 2: MoveIcon(Ix, Y, bKeys ? 100.f : 112.f, Swipe::Down, 1.f, false); break; case 3: FlameIcon(Ix, Y + 14.f, 42.f, 1.f); break; case 4: for (int k = 0; k < 3; ++k) { const float Ex = Ix - 46.f + 46.f * static_cast<float>(k), Ey = Y + (k == 1 ? -14.f : 12.f); Disc(Ex, Ey, 24.f, Orange.WithAlpha(.35f)); Disc(Ex, Ey, 15.f, Orange); Disc(Ex, Ey, 7.f, Tint(Gold, .6f)); } break; case 5: BoltIcon(Ix, Y, 88.f); break; default: for (int k = -1; k <= 1; ++k) Quad(Ix + 46.f * static_cast<float>(k), Y, 38.f, 96.f, k ? Shade(Cream, .45f) : Red); break; }
			Left(Rows[i].What, X - 222.f, Y - 32.f, Style(Font::Display, 52.f, White)); Left(Rows[i].How, X - 222.f, Y + 32.f, Style(Font::Hand, 42.f, Cream));
		}
		const float By = B - 170.f; PushButton("back", "BACK", G.Now == State::Title ? X - 250.f : X, By, 420.f, 130.f, Orange, 62.f); if (G.Now == State::Title) PushButton("learn", "PRACTICE", X + 250.f, By, 420.f, 130.f, Teal, 62.f);
	}

	void Hud::Setting(const char* Id, const char* What, float Y, int Value, const char* Word)
	{
		const float X = C.W * .5f; const std::string Row = std::string("row:") + Id; Buttons.push_back({ Row, X - 470.f, Y - 76.f, 940.f, 152.f, true }); if (bKeys && Focus == Row) Ring(X, Y, 940.f, 152.f, 36.f); Panel(X, Y, 930.f, 146.f, 36.f, 1.f, false); Left(What, X - 420.f, Y - 2.f, Style(Font::Hand, 56.f, White));
		if (Word) { Gilt(X + 262.f, Y, 330.f, 92.f, 30.f, 4.f); Lit(X + 262.f, Y, 330.f, 92.f, 30.f, Tint(Teal, .15f), Shade(Teal, .55f)); Title(Word, X + 262.f, Y, 48.f, White, 0.f, 300.f); return; }
		for (int s = -1; s <= 1; s += 2) { const float Bx = s < 0 ? X - 30.f : X + 400.f; Buttons.push_back({ std::string(Id) + (s < 0 ? "-" : "+"), Bx - 50.f, Y - 62.f, 100.f, 124.f, true, false }); Gilt(Bx, Y, 72.f, 72.f, 36.f, 4.f); Lit(Bx, Y, 72.f, 72.f, 36.f, Tint(Violet, .22f), Shade(Violet, .62f)); Quad(Bx, Y, 36.f, 9.f, White); if (s > 0) Quad(Bx, Y, 9.f, 36.f, White); }
		for (int i = 0; i < 10; ++i) Round(X + 50.f + 30.f * static_cast<float>(i), Y, 20.f, 30.f + 4.f * static_cast<float>(i), 7.f, i < Value ? Gold : Grey.WithAlpha(.45f));
	}

	void Hud::DrawSettings()
	{
		Dim(.80f); const float X = C.W * .5f, B = C.H - C.SafeBottom; float Y = C.SafeTop + 420.f; Title("SETTINGS", X, C.SafeTop + 150.f, 120.f, Gold, 0.f, C.W - 160.f); Rule(X, C.SafeTop + 246.f, 760.f, 1.f); auto Row = [&](const char* Id, const char* What, int V, const char* W = nullptr) { Setting(Id, What, Y, V, W); Y += 188.f; };
		Row("music", "Music", Chosen.Music); Row("sound", "Sounds", Chosen.Sound); Row("easy", "Speed", 0, Chosen.bEasy ? "RELAXED" : "NORMAL"); if (bKeys) Row("hints", "Keys on screen", 0, Chosen.bHints ? "ON" : "OFF"); if (bDesktop) Row("fullscreen", "Full screen", 0, bFullscreen ? "ON" : "OFF");
		Line(Chosen.bEasy ? "Relaxed: slower, and hits cost less." : "Normal: the full challenge.", X, Y - 10.f, Style(Font::Hand, 46.f, Cream)); PushButton("back", "DONE", X, B - 230.f, 480.f, 140.f, Orange, 70.f);
	}

	void Hud::DrawPause(const Game& G)
	{
		DrawRun(G); Dim(.66f); const float X = C.W * .5f; float Y = C.H * .36f; Title("PAUSED", X, C.H * .20f, 136.f, Gold, 0.f, C.W - 160.f); Rule(X, C.H * .20f + 104.f, 760.f, 1.f); PushButton("resume", "KEEP RUNNING", X, Y, 720.f, 146.f, Orange, 66.f); Y += 190.f;
		if (G.bLearning && G.S < 300.f) { PushButton("skip", "SKIP LESSON", X, Y, 620.f, 122.f, Teal, 54.f); Y += 160.f; } PushButton("howto", "HOW TO PLAY", X, Y, 620.f, 122.f, Teal, 54.f); Y += 160.f; PushButton("settings", "SETTINGS", X, Y, 620.f, 122.f, Violet, 54.f); Y += 160.f; PushButton("restart", "START AGAIN", X, Y, 620.f, 122.f, Violet, 54.f); Y += 160.f; PushButton("title", "MAIN MENU", X, Y, 620.f, 122.f, Grey, 54.f);
	}

	void Hud::DrawFallen(const Game& G)
	{
		const float In = Ease((G.StateFor - .7f) * 2.f); if (In <= 0.f) return; Dim(.56f * In); const float X = C.W * .5f, Y = C.H * .24f; Title("YOUR FLAME", X, Y - 76.f, 118.f, Cream.WithAlpha(In), 0.f, C.W - 130.f); Title("WENT OUT", X, Y + 60.f, 118.f, Orange.WithAlpha(In), 0.f, C.W - 130.f);
		const bool bBoss = G.Boss.IsOn() || G.Checkpoint >= Course::MergeAt; Wrapped(bBoss ? "The Hydra is still waiting. Watch for the red lanes, and jump or slide its fire." : "Every hit dims the torch. Run through embers to feed it again.", X, Y + 212.f, 840.f, Style(Font::Hand, 54.f, Cream.WithAlpha(In)));
		if (G.StateFor > 1.1f) { float By = C.H * .53f; PushButton("retry", "TRY AGAIN", X, By, 720.f, 152.f, Orange, 76.f); Line(G.Checkpoint >= Course::MergeAt ? "From the Hydra" : G.Checkpoint > 0.f ? "From the crossroads" : "From the start", X, By + 118.f, Style(Font::Hand, 46.f, Cream)); By += 230.f; if (Fell > 1 && !Chosen.bEasy) { PushButton("easier", "MAKE IT EASIER", X, By, 620.f, 122.f, Teal, 52.f); By += 160.f; } PushButton("title", "MAIN MENU", X, By, 620.f, 122.f, Violet, 54.f); }
	}

	void Hud::DrawWon(const Game& G)
	{
		const float T = G.StateFor - 4.2f, X = C.W * .5f, In = Ease(T * 2.f), Y = C.SafeTop + 180.f, B = C.H - C.SafeBottom; Title("THE LIGHT", X, Y, 112.f, Cream.WithAlpha(In), 0.f, C.W - 130.f); Title("COMES HOME", X, Y + 128.f, 112.f, Gold.WithAlpha(In), 0.f, C.W - 110.f); Rule(X, Y + 226.f, 760.f, In);
		const float Cy = B - 660.f; Panel(X, Cy, 880.f, 560.f, 44.f, In); const int Have = FlamesFor(G); const struct { const char* Why; bool bOn; } Why[3] = { { "Got home", true }, { "3 hits or fewer", G.Tally.Hits <= 3 }, { "3 perfect leaps", G.Tally.Perfect >= 3 } }; (void)Have;
		for (int i = 0; i < 3; ++i) { const float Fx = X + 284.f * static_cast<float>(i - 1), K = Clamp01((T - .5f - .4f * static_cast<float>(i)) * 3.f); if (Why[i].bOn && K > 0.f) FlameIcon(Fx, Cy - 156.f, 56.f * Pop(K), 1.f); else { Disc(Fx, Cy - 160.f, 44.f, Ink.WithAlpha(In)); Disc(Fx, Cy - 160.f, 36.f, Grey.WithAlpha(.55f * In)); } Line(Why[i].Why, Fx, Cy - 66.f, Style(Font::Hand, 40.f, (Why[i].bOn ? Gold : Cream.WithAlpha(.6f)).WithAlpha(In * (Why[i].bOn ? 1.f : .6f)))); }
		const struct { const char* What; std::string How; } Rows[3] = { { "Embers", Thousands(G.Tally.Embers) + (bBest ? "  New best!" : "") }, { "Smashed", Thousands(G.Tally.Smashed) }, { "Times hit", Thousands(G.Tally.Hits) } };
		for (int i = 0; i < 3; ++i) { const float A = Ease(T * 2.5f - 2.f - .35f * static_cast<float>(i)), Ry = Cy + 34.f + 82.f * static_cast<float>(i), Rw = Measure ? Measure(Rows[i].How, Font::Hand, 56.f) : 90.f; Left(Rows[i].What, X - 380.f, Ry, Style(Font::Hand, 52.f, Cream.WithAlpha(A))); Line(Rows[i].How, X + 380.f - Rw * .5f, Ry, Style(Font::Hand, 56.f, Gold.WithAlpha(A))); }
		if (T > 1.2f) { PushButton("restart", "RUN AGAIN", X - 190.f, B - 236.f, 500.f, 144.f, Orange, 68.f); PushButton("title", "MENU", X + 270.f, B - 236.f, 320.f, 144.f, Violet, 60.f); }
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
		if (!bTracking || G.Now != State::Running) return; const float Dx = X - StartX, Dy = Y - StartY; if (Dx * Dx + Dy * Dy < SwipeUnits * SwipeUnits) return;
		bTracking = false;                                   // fires as soon as the finger moves far enough, not on release
		if (std::fabs(Dx) > std::fabs(Dy)) G.OnSwipe(Dx > 0.f ? Swipe::Right : Swipe::Left); else G.OnSwipe(Dy > 0.f ? Swipe::Down : Swipe::Up);
	}

	void Hud::PointerUp(Game& G, float X, float Y)
	{
		const std::string Id = Pressed; const bool bTap = bTracking && std::fabs(X - StartX) < TapSlop && std::fabs(Y - StartY) < TapSlop; PointerCancel();
		if (!Id.empty()) { for (const Button& B : Buttons) if (B.Id == Id && B.bEnabled && X >= B.X - 30.f && X <= B.X + B.W + 30.f && Y >= B.Y - 30.f && Y <= B.Y + B.H + 30.f) { Press(G, Id); return; } return; }
		if (bTap && G.Now == State::Running) G.Answer();
	}

	void Hud::Press(Game& G, const std::string& Id)
	{
		auto Keep = [this]() { if (Host) Host("save"); }; auto Run = [&](bool bLearn) { Show(Page::None); G.bEasy = Chosen.bEasy; G.Begin(0.f, bLearn); Veil = 1.f; Fell = 0; }; auto Turn = [&](int& V, int By) { V = std::max(0, std::min(10, V + By)); Keep(); };
		if (Id == "play") { if (Chosen.bLearned) Run(false); else Show(Page::Story); }
		else if (Id == "moves") Show(Page::Moves); else if (Id == "learn") Run(true); else if (Id == "howto") Show(Page::HowTo); else if (Id == "settings") Show(Page::Settings); else if (Id == "back") Show(Page::None);
		else if (Id == "skip") { Chosen.bLearned = true; Keep(); Run(false); } else if (Id == "restart") Run(G.bLearning && !Chosen.bLearned);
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
		if (Focus.rfind("row:", 0) == 0 && (W == Swipe::Left || W == Swipe::Right)) { const std::string Id = Focus; Press(G, Id); return; }
		const Button* From = nullptr; for (const Button& B : Buttons) if (B.Id == Focus) From = &B; if (!From) return; const Button* Best = nullptr; float Least = 1e9f; const float Dx = W == Swipe::Left ? -1.f : W == Swipe::Right ? 1.f : 0.f, Dy = W == Swipe::Up ? -1.f : W == Swipe::Down ? 1.f : 0.f;
		for (const Button& B : Buttons) { if (!B.bStop || !B.bEnabled || &B == From) continue; const float X = B.X + B.W * .5f - From->X - From->W * .5f, Y = B.Y + B.H * .5f - From->Y - From->H * .5f, Along = X * Dx + Y * Dy, Across = std::fabs(X * Dy) + std::fabs(Y * Dx); if (Along < 20.f || (Dx != 0.f && Across > 60.f)) continue; const float Far = Along + Across * .6f; if (Far < Least) { Least = Far; Best = &B; } }
		if (Best) { Focus = Best->Id; G.Say("swish", .45f); }
	}

	void Hud::Confirm(Game& G)
	{
		if (G.Now == State::Running) { G.Answer(); return; }
		for (const Button& B : Buttons) if (B.Id == Focus && B.bStop && B.bEnabled) { const std::string Id = Focus; Press(G, Id); return; }
	}

	bool Hud::Back(Game& G)
	{
		if (G.Now == State::Running) { if (G.Boss.IsFinishing()) return true; G.Pause(); Show(Page::None); return true; }
		if (Open != Page::None) { Show(Open == Page::Moves ? Page::Story : Page::None); return true; }
		if (G.Now == State::Paused) { G.Resume(); return true; } if (G.Now != State::Title) { G.ToTitle(); Veil = 1.f; return true; } return false;
	}
}
