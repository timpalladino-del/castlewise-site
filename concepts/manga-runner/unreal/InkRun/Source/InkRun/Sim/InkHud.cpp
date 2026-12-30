#include "InkHud.h"

namespace InkRun
{
	static const Colour Navy(.063f, .078f, .204f), White(1.f, 1.f, 1.f), Red(.93f, .16f, .25f), Yellow(1.f, .80f, .12f), Cyan(.10f, .80f, 1.f), Pink(1.f, .22f, .62f), Green(.16f, .78f, .42f), Violet(.52f, .30f, 1.f), Pale(.87f, .90f, .97f), Grey(.62f, .66f, .76f);
	constexpr float Pi = 3.14159265f, SwipeUnits = 60.f, TapSlop = 40.f, CaptionSeconds = 0.9f;

	static float Hash(uint32_t N) { N = (N ^ 61u) ^ (N >> 16); N *= 9u; N ^= N >> 4; N *= 0x27d4eb2du; N ^= N >> 15; return static_cast<float>(N & 0xFFFFFFu) / 16777216.f; }
	static float Smooth(float T) { T = Clamp01(T); return T * T * (3.f - 2.f * T); }
	/// 0 to 1 with a little overshoot, for things that pop onto the page.
	static float Pop(float T) { T = Clamp01(T) - 1.f; return 1.f + 2.7f * T * T * T + 1.7f * T * T; }
	static Colour Shade(const Colour& C, float K) { return { C.r * K, C.g * K, C.b * K, C.a }; }
	static Colour Tint(const Colour& C, float K) { return Lerp(C, Colour(1.f, 1.f, 1.f, C.a), K); }
	static TextStyle Style(Font F, float Size, Colour Fill = Navy, float Outline = 0.f, float Degrees = 0.f) { TextStyle S; S.Face = F; S.Size = Size; S.Fill = Fill; S.Outline = Outline; S.Degrees = Degrees; return S; }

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
		const float A = Fill.a; Round(Cx, Cy + 10.f, W + Rim * 2.f + 6.f, H + Rim * 2.f + 6.f, R + Rim + 3.f, Navy.WithAlpha(.28f * A), Degrees);
		if (Rim > 0.f) Round(Cx, Cy, W + Rim * 2.f, H + Rim * 2.f, R + Rim, Navy.WithAlpha(A), Degrees);
		Round(Cx, Cy, W, H, R, Fill, Degrees);
	}

	/// Big lettering: white or bright with a navy outline and a drop shadow, narrowed until it fits.
	void Hud::Title(const std::string& S, float X, float Y, float Size, Colour Fill, float Degrees, float MaxWidth)
	{
		if (Measure && MaxWidth > 0.f) { const float Have = Measure(S, Font::Display, Size); if (Have > MaxWidth) Size *= MaxWidth / Have; }
		const float Edge = std::max(3.f, Size * .07f); TextStyle Under = Style(Font::Display, Size, Navy.WithAlpha(Fill.a), Edge, Degrees);
		Line(S, X, Y + Size * .06f, Under); Line(S, X, Y, Style(Font::Display, Size, Fill, Edge, Degrees));
	}

	void Hud::CoinIcon(float X, float Y, float R) { Disc(X, Y, R + 4.f, Navy); Disc(X, Y, R, Yellow); Disc(X, Y, R * .70f, Colour(.96f, .60f, .06f)); Disc(X, Y, R * .54f, Tint(Yellow, .35f)); }

	void Hud::Arrow(float X, float Y, float Dx, float Dy, float S, Colour Fill, float Alpha)
	{
		auto Shape = [&](float Grow, Colour Col)
		{
			auto P = [&](float Along, float Across) { return Vertex{ X + (Dx * Along - Dy * Across), Y + (Dy * Along + Dx * Across), Col }; };
			const float H = S * .62f + Grow, W = S * .24f + Grow * .8f; Tri(P(S * .62f + Grow * 1.5f, 0.f), P(-S * .05f - Grow * .8f, H), P(-S * .05f - Grow * .8f, -H));
			Tri(P(-S * .04f, W), P(-S * .60f - Grow, W), P(-S * .60f - Grow, -W)); Tri(P(-S * .04f, W), P(-S * .60f - Grow, -W), P(-S * .04f, -W));
		};
		Shape(S * .12f, Navy.WithAlpha(Alpha)); Shape(0.f, Fill.WithAlpha(Alpha));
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
		Round(Cx, Cy + Lip + 9.f, W + 18.f, H + 14.f, R + 7.f, Navy.WithAlpha(.25f)); Round(Cx, Cy + Lip * .5f, W + 14.f, H + 14.f + Lip, R + 7.f, Navy);
		Round(Cx, Cy + Lip, W, H, R, Shade(Fill, .68f)); Round(Cx, Y, W, H, R, Fill); Round(Cx, Y - H * .24f, W - 22.f, H * .36f, R * .7f, White.WithAlpha(.16f));
		TextStyle S = Style(Font::Display, Size, bEnabled ? White : Pale, std::max(3.f, Size * .06f));
		if (Measure) { const float Have = Measure(Label, S.Face, S.Size); if (Have > W - 44.f) S.Size *= (W - 44.f) / Have; }
		Line(Label, Cx, Y, S);
	}

	void Hud::Disc(float Cx, float Cy, float R, Colour Col)
	{
		constexpr int N = 24;
		for (int i = 1; i < N - 1; ++i) { const float A = 2.f * Pi * i / N, B = 2.f * Pi * (i + 1) / N; Tri({ Cx + R, Cy, Col }, { Cx + std::cos(A) * R, Cy + std::sin(A) * R, Col }, { Cx + std::cos(B) * R, Cy + std::sin(B) * R, Col }); }
	}

	bool Hud::Project(const Game& G, const Vec3& W, float& X, float& Y, float& Ppm) const
	{
		const CameraView& V = G.Camera();
		Vec3 X0, Y0, Z0; V.Axes(X0, Y0, Z0); const auto Dot = [](const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; };
		const Vec3 D = W - V.Pos; const float Fwd = Dot(D, Z0), Side = Dot(D, X0), Up = Dot(D, Y0);
		if (Fwd < 0.5f) return false;
		Ppm = C.W * 0.5f / V.HalfWidthTan(C.W / C.H) / Fwd;
		X = C.W * 0.5f + Side * Ppm; Y = C.H * 0.5f - Up * Ppm;
		return true;
	}

	// ---- state that only the pages need ----

	void Hud::Tick(const Game& G, const std::vector<Event>& Events, float Real)
	{
		const float Dt = Real * G.TimeScale(); Clock += G.State() == GameState::Paused ? 0.f : Real;
		for (const Event& E : Events)
			switch (E.Type)
			{
			case EventType::Word:
				if (E.Value > .95f) Words.erase(std::remove_if(Words.begin(), Words.end(), [](const WordFx& W) { return W.Size > .95f; }), Words.end());      // one big word at a time
				Words.push_back({ E.Text, E.Pos, E.Value, 0.f, E.Value > .95f ? 1.0f : .7f, Hash(WordSeed) * 12.f - 6.f, static_cast<int>(WordSeed % 3u) }); ++WordSeed; break;
			case EventType::Chapter:
				ChapterCard = 2.2f; ChapterIndex = static_cast<int>(E.Value);
				if (G.Run().Distance > 10.f) PlayCaptions(Story::TransitionPanels(ChapterIndex));
				break;
			case EventType::NearRecord: Bubble = 2.6f; BubbleText = E.Text; break;
			case EventType::State:
				bWardrobe = false; PointerCancel();
				if (G.State() == GameState::Running && !bColdOpenDone) { bColdOpenDone = true; PlayCaptions(Story::ColdOpen); }
				else if (G.State() != GameState::Running && G.State() != GameState::Paused) bCaptions = false;
				if (G.State() == GameState::Idle) { Words.clear(); ChapterCard = Bubble = 0.f; }
				break;
			default: break;
			}
		for (WordFx& W : Words) W.Age += Dt;
		Words.erase(std::remove_if(Words.begin(), Words.end(), [](const WordFx& W) { return W.Age > W.Life; }), Words.end());
		ChapterCard = std::max(0.f, ChapterCard - Dt); Bubble = std::max(0.f, Bubble - Dt);
		if (G.Run().Coins != LastCoins) { if (G.Run().Coins > LastCoins) CoinPunch = 1.f; LastCoins = G.Run().Coins; }
		CoinPunch = std::max(0.f, CoinPunch - Dt * 6.f);
		if (bCaptions) { CaptionT += Dt; if (CaptionT > CaptionSeconds * 4.f) bCaptions = false; }
	}

	void Hud::Draw(const Game& G, const Canvas& Cv, DrawList& O)
	{
		C = Cv; Out = &O; Buttons.clear();
		if (G.State() == GameState::Running) DrawSpeedLines(G);
		switch (G.State())
		{
		case GameState::Idle: if (bWardrobe) DrawWardrobe(G); else DrawTitle(G); break;
		case GameState::Running: DrawRunHud(G); DrawWords(G); DrawCoach(G); DrawCaptions(); break;
		case GameState::Crashed: DrawCrashStrip(G); break;
		case GameState::Revive: DrawRevive(G); break;
		case GameState::Results: DrawResults(G); break;
		case GameState::Paused: DrawRunHud(G); DrawPause(); break;
		}
		Out = nullptr;
	}

	// ---- over the run ----

	/// White speed lines at the edges of the screen, only while he sprints. They never reach the road ahead.
	void Hud::DrawSpeedLines(const Game& G)
	{
		const float I = G.DashBlend(); if (I <= .02f) return;
		constexpr int N = 120; const float Cx = C.W * .5f, Cy = C.H * .42f; const uint32_t Beat = static_cast<uint32_t>(Clock * 20.f) * 131u;
		for (int i = 0; i < N; ++i)
		{
			const uint32_t Seed = static_cast<uint32_t>(i) + Beat; if (Hash(Seed) > .30f) continue;
			const float A = (static_cast<float>(i) + .5f) / N * 2.f * Pi, Half = (.10f + .30f * Hash(Seed * 7u + 3u)) / N * Pi, Edge = std::min(C.W * .5f / std::max(.001f, std::fabs(std::cos(A))), C.H * .58f / std::max(.001f, std::fabs(std::sin(A)))), From = Edge * (.74f + .20f * Hash(Seed * 13u + 5u));
			const Colour Full = White.WithAlpha(I * (.35f + .35f * Hash(Seed * 17u + 11u))), None = Full.WithAlpha(0.f);
			Tri({ Cx + std::cos(A) * From, Cy + std::sin(A) * From, None }, { Cx + std::cos(A - Half) * Edge * 1.3f, Cy + std::sin(A - Half) * Edge * 1.3f, Full }, { Cx + std::cos(A + Half) * Edge * 1.3f, Cy + std::sin(A + Half) * Edge * 1.3f, Full });
		}
	}

	/// Big words are banners above the road; small ones pop up beside him. Neither covers him or what is coming.
	void Hud::DrawWords(const Game& G)
	{
		static const Colour Hues[3] = { Yellow, Cyan, Pink };
		for (const WordFx& W : Words)
		{
			const float In = Pop(W.Age / .16f), Fade = Clamp01((W.Life - W.Age) / .22f);
			if (W.Size > .95f) { Title(W.Text, C.W * .5f, C.SafeTop + 400.f - 26.f * W.Age, 150.f * std::max(.05f, In), Hues[W.Hue].WithAlpha(Fade), W.Degrees * .5f, C.W - 160.f); continue; }
			float X, Y, Ppm; if (!Project(G, W.Pos, X, Y, Ppm)) continue;
			const float Size = 74.f * std::max(.05f, In), Half = Measure ? Measure(W.Text, Font::Display, Size) * .5f : Size;
			X = Clamp(X, std::min(Half + 30.f, C.W * .5f), std::max(C.W - Half - 30.f, C.W * .5f));
			Title(W.Text, X, Y - 60.f * W.Age, Size, White.WithAlpha(Fade), W.Degrees);
		}
	}

	void Hud::DrawRunHud(const Game& G)
	{
		const float Top = C.SafeTop + 60.f, Cx = C.W * 0.5f;
		Title(Thousands(static_cast<int>(G.Run().Distance)) + "m", Cx, Top + 48.f, 118.f, White);
		const std::string Best = "BEST " + Thousands(G.Save.BestDistance) + "m"; if (G.Save.BestDistance > 0) Line(Best, Cx, Top + 132.f, Style(Font::Display, 40.f, Pale, 3.f));
		const std::string Coins = Thousands(G.Run().Coins); const float Cw = Measure ? Measure(Coins, Font::Display, 60.f) : 60.f, Pw = std::max(170.f, Cw + 116.f), Px = C.W - 40.f - Pw * .5f;
		Round(Px, Top + 48.f, Pw, 82.f, 41.f, Navy.WithAlpha(.72f)); CoinIcon(C.W - 40.f - Pw + 44.f, Top + 48.f, 27.f * (1.f + .22f * CoinPunch)); Line(Coins, Px + 34.f, Top + 48.f, Style(Font::Display, 60.f * (1.f + .22f * CoinPunch * CoinPunch), White));
		if (G.State() == GameState::Running) { Buttons.push_back({ "pause", 40.f, Top + 7.f, 96.f, 82.f, true }); Round(88.f, Top + 48.f, 96.f, 82.f, 30.f, Navy.WithAlpha(.72f)); Line("II", 88.f, Top + 48.f, Style(Font::Display, 56.f, White)); }
		if (G.Run().bAssist) { Round(110.f, Top + 132.f, 140.f, 46.f, 23.f, Green); Line("ASSIST", 110.f, Top + 132.f, Style(Font::Display, 32.f, White)); }

		float Y = Top + 200.f;
		auto Bar = [&](const char* Label, float K, Colour Col)
		{
			if (K <= 0.f) return;
			const float W = 420.f, H = 50.f; K = Clamp01(K); Round(Cx, Y, W + 12.f, H + 12.f, 31.f, Navy.WithAlpha(.80f)); const float Fw = std::max(H, W * K); Round(Cx - (W - Fw) * .5f, Y, Fw, H, 25.f, Col); Round(Cx - (W - Fw) * .5f, Y - 11.f, std::max(8.f, Fw - 24.f), 12.f, 6.f, White.WithAlpha(.35f));
			Line(Label, Cx, Y, Style(Font::Display, 40.f, White, 3.f)); Y += 74.f;
		};
		Bar("POWER SPRINT", G.DashLeft() / G.T.DashDuration, Pink); Bar("COIN MAGNET", G.MagnetLeft() / G.T.MagnetDuration, Cyan);

		if (ChapterCard > 0.f && G.State() == GameState::Running)
		{
			const Area& A = Story::Areas[static_cast<size_t>(ChapterIndex)]; const float Age = 2.2f - ChapterCard, K = Smooth(Age / .25f) * Smooth(ChapterCard / .25f), Cy = C.SafeTop + 430.f, Dx = (1.f - K) * (Age < 1.f ? -C.W : C.W);
			Quad(Cx + Dx, Cy + 12.f, C.W * 1.2f, 214.f, Navy.WithAlpha(.35f), -3.f); Quad(Cx + Dx, Cy, C.W * 1.2f, 200.f, A.Accent, -3.f); Quad(Cx + Dx, Cy - 92.f, C.W * 1.2f, 8.f, White.WithAlpha(.9f), -3.f); Quad(Cx + Dx, Cy + 92.f, C.W * 1.2f, 8.f, White.WithAlpha(.9f), -3.f);
			Line(A.ChapterLabel, Cx + Dx, Cy - 50.f, Style(Font::Display, 56.f, White, 0.f, -3.f)); Title(A.DisplayName, Cx + Dx, Cy + 26.f, 128.f, White, -3.f, C.W - 120.f);
		}
		if (Bubble > 0.f && G.State() == GameState::Running)
		{
			const float K = std::max(.05f, Pop((2.6f - Bubble) / .2f)); Card(Cx, C.SafeTop + 400.f, 760.f * K, 120.f * K, 60.f, Red); Line(BubbleText, Cx, C.SafeTop + 400.f, Style(Font::Display, 64.f * K, White));
		}
	}

	/// Until he has run far enough to know the moves, the page says which way to swipe for what is coming.
	void Hud::DrawCoach(const Game& G)
	{
		if (G.IsDashing() || (G.Save.BestDistance >= 900 && G.Save.Sessions > 3)) return;
		const Item* Next = nullptr; for (const Item& I : G.Items()) if (IsObstacle(I.Kind) && I.bVisible && !I.bSmashed && I.Lane == G.Lane() && I.Pos.z > .4f && (!Next || I.Pos.z < Next->Pos.z)) Next = &I;
		const float When = Next ? Next->Pos.z / std::max(1.f, G.Speed()) : 9.f; const char* Say = nullptr; float Dx = 0.f, Dy = 0.f; Colour Col = Yellow; float K = 1.f;
		if (Next && When < 1.45f)
		{
			K = Clamp01((1.45f - When) / .15f);
			if (Next->Kind == ItemKind::Wall)
			{
				auto Blocked = [&](int L) { if (L < 0 || L > 2) return true; for (const Item& I : G.Items()) if (I.Kind == ItemKind::Wall && I.bVisible && I.Lane == L && I.Pos.z > -6.5f && I.Pos.z < Next->Pos.z + 8.f) return true; return false; };
				const bool bRight = !Blocked(G.Lane() + 1); Dx = bRight ? 1.f : -1.f; Say = bRight ? "SWIPE RIGHT!" : "SWIPE LEFT!"; Col = Cyan;
			}
			else if (Next->Kind == ItemKind::Sign) { if (G.IsSliding()) return; Dy = 1.f; Say = "SWIPE DOWN TO SLIDE!"; Col = Pink; }
			else { if (G.IsAirborne()) return; Dy = -1.f; Say = "SWIPE UP TO JUMP!"; }
		}
		else if (G.Run().Seconds > 3.2f && G.Run().Seconds < 6.2f && G.Run().Distance < 90.f && !bCaptions)
		{
			K = Clamp01((G.Run().Seconds - 3.2f) / .2f) * Clamp01((6.2f - G.Run().Seconds) / .2f); const float Cx = C.W * .5f, Y = C.H * .47f;
			Title("SWIPE TO CHANGE LANES", Cx, Y, 92.f, White.WithAlpha(K), 0.f, C.W - 120.f); const float Nudge = 16.f * std::sin(Clock * 7.f); Arrow(Cx - 330.f - Nudge, Y + 150.f, -1.f, 0.f, 130.f, Cyan, K); Arrow(Cx + 330.f + Nudge, Y + 150.f, 1.f, 0.f, 130.f, Cyan, K); return;
		}
		if (!Say) return;
		const float Cx = C.W * .5f, Y = C.H * .46f, Beat = std::fmod(Clock * 2.4f, 1.f); Title(Say, Cx, Y, 100.f * (1.f + .05f * std::sin(Clock * 14.f)), White.WithAlpha(K), 0.f, C.W - 120.f);
		const float Ax = Cx + (Dx != 0.f ? Dx * 330.f : 330.f), Ay = Y + 170.f; for (int i = 0; i < 2; ++i) { const float U = std::fmod(Beat + static_cast<float>(i) * .5f, 1.f), S = 90.f * (U - .5f); Arrow(Ax + Dx * S, Ay + Dy * S, Dx, Dy, 120.f, Col, K * std::sin(Pi * U)); }
	}

	void Hud::DrawCaptions()
	{
		if (!bCaptions) return;
		const int i = std::min(2, static_cast<int>(CaptionT / (CaptionSeconds * 1.3f))); const float T = CaptionT - static_cast<float>(i) * CaptionSeconds * 1.3f, K = Smooth(T / .15f) * (i < 2 ? Smooth((CaptionSeconds * 1.3f - T) / .12f) : Smooth((CaptionSeconds * 4.f - CaptionT) / .2f));
		const std::string S = Captions[static_cast<size_t>(i)]; const float W = std::min(C.W - 90.f, (Measure ? Measure(S, Font::Hand, 46.f) : 800.f) + 80.f), Y = C.H - C.SafeBottom - 170.f;      // one line at a time at the foot of the page, like a subtitle
		Round(C.W * .5f, Y, W, 96.f, 48.f, Navy.WithAlpha(.78f * K)); Wrapped(S, C.W * .5f, Y, W - 50.f, Style(Font::Hand, 46.f, White.WithAlpha(K)));
	}

	// ---- title ----

	void Hud::DrawTitle(const Game& G)
	{
		const float Cx = C.W * 0.5f, T0 = C.SafeTop, B0 = C.H - C.SafeBottom, Bob = 6.f * std::sin(Clock * 1.7f);
		// the logo, with the sprint's neon colours sliding out from behind it
		for (const auto& L : { std::make_pair(-1.f, Cyan), std::make_pair(1.f, Pink) }) Line("INK RUN", Cx + L.first * 13.f, T0 + 226.f + Bob + 9.f, Style(Font::Display, 300.f, L.second, 0.f, -4.f));
		Line("INK RUN", Cx, T0 + 220.f + Bob, Style(Font::Display, 300.f, White, 18.f, -4.f));
		Round(Cx - 210.f, T0 + 420.f, 390.f, 76.f, 38.f, Navy.WithAlpha(.72f)); Line("BEST " + Thousands(G.Save.BestDistance) + "m", Cx - 210.f, T0 + 420.f, Style(Font::Display, 50.f, White));
		Round(Cx + 210.f, T0 + 420.f, 390.f, 76.f, 38.f, Navy.WithAlpha(.72f)); CoinIcon(Cx + 74.f, T0 + 420.f, 25.f); Line(Thousands(G.Save.Bank), Cx + 226.f, T0 + 420.f, Style(Font::Display, 54.f, White));

		if (Offers::ShowStarterBundle(G.Save))
		{
			Card(Cx, B0 - 742.f, 940.f, 96.f, 30.f, Violet); Line("Starter pack: 1,500 coins + Courier outfit", Cx - 105.f, B0 - 742.f, Style(Font::Hand, 42.f, White)); PushButton("bundle", "BUY", Cx + 370.f, B0 - 746.f, 160.f, 66.f, Yellow, 46.f);
		}
		else if (G.Save.ShouldAssist(G.T)) { Round(Cx, B0 - 730.f, 760.f, 72.f, 36.f, Green); Line("Assist on: slower start, fewer obstacles", Cx, B0 - 730.f, Style(Font::Hand, 42.f, White)); }
		const auto M = Missions::View(G.Save); const float My = B0 - 560.f; Round(Cx, My, 960.f, 250.f, 34.f, Navy.WithAlpha(.74f)); float Y = My - 82.f;
		for (const MissionView& V : M)
		{
			const TextStyle S = Style(Font::Hand, 44.f, V.bDone ? Grey : White); const float W = Measure ? Measure(V.Text, S.Face, S.Size) : 400.f; Line(V.Text, Cx - 440.f + W * 0.5f, Y - 8.f, S);
			const std::string Right = V.bDone ? "+" + std::to_string(V.Reward) + " done" : Thousands(V.Progress) + "/" + Thousands(V.Target); const float Rw = Measure ? Measure(Right, Font::Display, 42.f) : 120.f; Line(Right, Cx + 440.f - Rw * 0.5f, Y - 8.f, Style(Font::Display, 42.f, V.bDone ? Green : Yellow));
			const float K = V.bDone ? 1.f : static_cast<float>(V.Progress) / static_cast<float>(std::max(1, V.Target)); Round(Cx, Y + 25.f, 880.f, 8.f, 4.f, White.WithAlpha(.18f)); if (K > .01f) Round(Cx - 440.f * (1.f - K), Y + 25.f, 880.f * K, 8.f, 4.f, V.bDone ? Green : Yellow);
			Y += 82.f;
		}
		const float Pulse = 1.f + 0.02f * std::sin(Clock * 5.f); PushButton("run", "TAP TO RUN", Cx, B0 - 330.f, 720.f * Pulse, 160.f * Pulse, Red, 118.f * Pulse);
		PushButton("wardrobe", "WARDROBE", Cx - 245.f, B0 - 168.f, 440.f, 92.f, Violet, 56.f); PushButton("sound", G.Save.bSoundOn ? "SOUND: ON" : "SOUND: OFF", Cx + 245.f, B0 - 168.f, 440.f, 92.f, Colour(.16f, .45f, .95f), 56.f);
		Line(Story::Build, Cx, B0 - 56.f, Style(Font::Hand, 30.f, White.WithAlpha(.8f), 2.f));
	}

	// ---- wardrobe ----

	/// He stands behind the page wearing what is picked.
	void Hud::DrawWardrobe(const Game& G)
	{
		const float Cx = C.W * 0.5f, B0 = C.H - C.SafeBottom;
		Title("WARDROBE", Cx, C.SafeTop + 170.f, 170.f, White, -3.f); Round(Cx, C.SafeTop + 318.f, 330.f, 76.f, 38.f, Navy.WithAlpha(.72f)); CoinIcon(Cx - 110.f, C.SafeTop + 318.f, 25.f); Line(Thousands(G.Save.Bank), Cx + 26.f, C.SafeTop + 318.f, Style(Font::Display, 54.f, White));
		float X = Cx - 340.f; const float Y = B0 - 480.f;
		for (const Outfit& O : Story::Outfits)
		{
			const bool bOwned = G.Save.Owns(O.Id), bWearing = G.Save.Outfit == O.Id;
			Card(X, Y, 310.f, 400.f, 34.f, bWearing ? White : Pale, bWearing ? 10.f : 6.f); Round(X, Y - 122.f, 270.f, 116.f, 24.f, O.Jacket); Round(X, Y - 154.f, 240.f, 30.f, 15.f, White.WithAlpha(.25f));
			Line(O.Name, X, Y - 26.f, Style(Font::Display, 62.f)); Wrapped(O.Description, X, Y + 44.f, 280.f, Style(Font::Hand, 38.f));
			PushButton(std::string("outfit:") + O.Id, bWearing ? "WEARING" : bOwned ? "WEAR" : "BUY " + Thousands(O.Price), X, Y + 138.f, 256.f, 80.f, bOwned ? Green : Yellow, 50.f, !bWearing && (bOwned || G.Save.Bank >= O.Price));
			X += 340.f;
		}
		PushButton("back", "BACK", Cx, B0 - 150.f, 440.f, 110.f, Colour(.16f, .45f, .95f), 76.f);
	}

	// ---- crash, revive, results, pause ----

	/// The hit: a burst of colour and one word, then what happened. The scene stays in view behind it.
	void Hud::DrawCrashStrip(const Game& G)
	{
		const float T = G.StateSeconds(), Cx = C.W * 0.5f, Cy = C.H * .30f; const auto L = Story::DeathPanels(G.LastCrashKind());
		const float K = Clamp01(1.f - (T - .5f) / .35f), Big = std::max(.05f, Pop(T / .16f)), Shake = T < .3f ? 16.f * (1.f - T / .3f) : 0.f, X = Cx + std::sin(T * 90.f) * Shake, Y = Cy + std::cos(T * 70.f) * Shake;
		Rays(X, Y, 150.f, 620.f * Big, 26, Yellow.WithAlpha(.85f * K), Pink.WithAlpha(.85f * K), T * .6f); Title(L[1], X, Y, 300.f * Big, White, -6.f, C.W - 100.f);
		if (T > .28f) { const float In = Smooth((T - .28f) / .12f); Round(Cx, C.H - C.SafeBottom - 260.f, C.W - 90.f, 150.f, 50.f, Navy.WithAlpha(.80f * In)); Wrapped(L[2], Cx, C.H - C.SafeBottom - 260.f, C.W - 170.f, Style(Font::Hand, 56.f, White.WithAlpha(In))); }
		const float Flash = .85f - T * 9.f; if (Flash > 0.f) Quad(Cx, C.H * 0.5f, C.W, C.H, White.WithAlpha(Flash));
	}

	void Hud::DrawRevive(const Game& G)
	{
		const float Cx = C.W * 0.5f, Mid = C.H * 0.5f, In = Smooth(G.StateSeconds() / .25f);
		Quad(Cx, Mid, C.W, C.H, Navy.WithAlpha(.50f * In)); Title("KEEP GOING?", Cx, Mid - 560.f, 190.f, White, -3.f, C.W - 90.f);
		Title(Thousands(static_cast<int>(G.Run().Distance)) + "m", Cx, Mid - 390.f, 130.f, Yellow);
		if (G.IsAdPlaying()) { Title("Ad playing...", Cx, Mid + 120.f, 90.f, White); PushButton("revive", "HOLD ON", Cx, Mid + 330.f, 820.f, 170.f, Green, 110.f, false); return; }
		// the seconds left run round a ring
		const float Left = std::max(0.f, G.ReviveSecondsLeft()), Part = Clamp01(Left / G.T.ReviveCountdownSeconds), Y = Mid + 60.f; Disc(Cx, Y, 128.f, Navy.WithAlpha(.75f)); constexpr int N = 60;
		for (int i = 0; i < N; ++i)
		{
			if (static_cast<float>(i) / N >= Part) break;
			const float A = -Pi * .5f + 2.f * Pi * static_cast<float>(i) / N, B = A + 2.f * Pi / N + .004f; auto P = [&](float Ang, float R) { return Vertex{ Cx + std::cos(Ang) * R, Y + std::sin(Ang) * R, Part < .35f ? Red : Cyan }; };
			Tri(P(A, 94.f), P(A, 118.f), P(B, 118.f)); Tri(P(A, 94.f), P(B, 118.f), P(B, 94.f));
		}
		Line(std::to_string(static_cast<int>(std::ceil(Left))), Cx, Y, Style(Font::Display, 130.f, White));
		PushButton("revive", "KEEP RUNNING", Cx, Mid + 330.f, 820.f, 170.f, Green, 124.f); Line("One short ad to keep running", Cx, Mid + 462.f, Style(Font::Hand, 46.f, White)); PushButton("giveup", "GIVE UP", Cx, Mid + 580.f, 380.f, 92.f, Grey, 54.f);
	}

	void Hud::DrawResults(const Game& G)
	{
		const float Cx = C.W * 0.5f, Mid = C.H * 0.5f, T = G.StateSeconds(); const RunResult& R = G.Result(); const bool bDoubled = G.IsHaulDoubled(), bAd = G.IsAdPlaying();
		Quad(Cx, Mid, C.W, C.H, Navy.WithAlpha(.55f * Smooth(T / .25f)));
		if (R.bRecord) Rays(Cx, Mid - 640.f, 120.f, 620.f, 30, Yellow.WithAlpha(.30f), Pink.WithAlpha(.30f), Clock * .15f);
		Title(R.bRecord ? "NEW RECORD!" : "NICE RUN!", Cx, Mid - 640.f, 210.f, R.bRecord ? Yellow : White, -4.f, C.W - 90.f);
		Card(Cx, Mid - 240.f, 960.f, 500.f, 48.f, White); const float Count = Smooth(T / .7f);
		{ TextStyle S = Style(Font::Display, 230.f, Red); const std::string V = Thousands(static_cast<int>(G.Run().Distance * Count)) + "m"; if (Measure) { const float W = Measure(V, S.Face, S.Size); if (W > 860.f) S.Size *= 860.f / W; } Line(V, Cx, Mid - 356.f, S); }
		Line(G.AreaIndex() || G.Run().Distance > G.T.AreaLength ? std::string("You reached ") + G.CurrentArea().DisplayName : std::string("Best ") + Thousands(G.Save.BestDistance) + "m", Cx, Mid - 226.f, Style(Font::Hand, 50.f));
		Round(Cx - 225.f, Mid - 92.f, 410.f, 130.f, 34.f, Pale); CoinIcon(Cx - 360.f, Mid - 92.f, 38.f); Line(Thousands(static_cast<long long>(static_cast<float>(G.Run().Coins) * Count) * (bDoubled ? 2 : 1)), Cx - 190.f, Mid - 92.f, Style(Font::Display, 90.f));
		Round(Cx + 225.f, Mid - 92.f, 410.f, 130.f, 34.f, Pale); Line("BEST", Cx + 100.f, Mid - 92.f, Style(Font::Display, 46.f, Grey)); { TextStyle S = Style(Font::Display, 80.f); const std::string V = Thousands(G.Save.BestDistance); if (Measure) { const float W = Measure(V, S.Face, S.Size); if (W > 230.f) S.Size *= 230.f / W; } Line(V, Cx + 280.f, Mid - 92.f, S); }
		if (!R.MissionsCleared.empty())
		{
			std::string S = "Mission clear: "; for (size_t i = 0; i < R.MissionsCleared.size(); ++i) S += (i ? ", " : "") + R.MissionsCleared[i]; S += " (+" + std::to_string(R.MissionCoins) + " coins)";
			Card(Cx, Mid + 104.f, 960.f, 116.f, 40.f, Green); Wrapped(S, Cx, Mid + 104.f, 900.f, Style(Font::Hand, 44.f, White));
		}
		PushButton("double", bDoubled ? "COINS DOUBLED!" : bAd ? "AD PLAYING..." : "2X COINS (SHORT AD)", Cx, Mid + 262.f, 820.f, 120.f, Yellow, 76.f, G.CanDoubleCoins());
		PushButton("again", "RUN AGAIN", Cx, Mid + 446.f, 820.f, 170.f, Red, 130.f, !bAd); PushButton("home", "TITLE PAGE", Cx, Mid + 610.f, 420.f, 92.f, Colour(.16f, .45f, .95f), 56.f, !bAd);
		Round(Cx, Mid + 736.f, 440.f, 70.f, 35.f, Navy.WithAlpha(.72f)); CoinIcon(Cx - 170.f, Mid + 736.f, 23.f); Line("Bank: " + Thousands(G.Save.Bank), Cx + 22.f, Mid + 736.f, Style(Font::Hand, 46.f, White));
	}

	void Hud::DrawPause()
	{
		const float Cx = C.W * 0.5f, Mid = C.H * 0.5f; Quad(Cx, Mid, C.W, C.H, Navy.WithAlpha(.55f)); Title("PAUSED", Cx, Mid - 80.f, 240.f, White, -3.f); Line("Tap to keep running", Cx, Mid + 120.f, Style(Font::Hand, 64.f, White));
	}

	// ---- pointer ----

	void Hud::PointerDown(Game& G, float X, float Y)
	{
		(void)G; Pressed.clear(); StartX = LastX = X; StartY = LastY = Y; bTracking = false;
		for (auto B = Buttons.rbegin(); B != Buttons.rend(); ++B)
			if (X >= B->X - 10.f && X <= B->X + B->W + 10.f && Y >= B->Y - 10.f && Y <= B->Y + B->H + 10.f) { if (B->bEnabled) Pressed = B->Id; return; }
		bTracking = true;
	}

	void Hud::PointerMove(Game& G, float X, float Y)
	{
		LastX = X; LastY = Y;
		if (!bTracking || G.State() != GameState::Running) return;
		const float Dx = X - StartX, Dy = Y - StartY;
		if (Dx * Dx + Dy * Dy < SwipeUnits * SwipeUnits) return;
		bTracking = false;                                   // fires as soon as the finger moves far enough, not on release
		if (std::fabs(Dx) > std::fabs(Dy)) G.OnSwipe(Dx > 0.f ? Swipe::Right : Swipe::Left); else G.OnSwipe(Dy > 0.f ? Swipe::Down : Swipe::Up);
	}

	void Hud::PointerUp(Game& G, float X, float Y)
	{
		const std::string Id = Pressed; const bool bTap = bTracking && std::fabs(X - StartX) < TapSlop && std::fabs(Y - StartY) < TapSlop;
		PointerCancel();
		if (!Id.empty())
		{
			for (const Button& B : Buttons) if (B.Id == Id && B.bEnabled && X >= B.X - 30.f && X <= B.X + B.W + 30.f && Y >= B.Y - 30.f && Y <= B.Y + B.H + 30.f) { Press(G, Id); return; }
			return;
		}
		if (!bTap) return;
		if (G.State() == GameState::Paused) G.Resume();
		else if (G.State() == GameState::Idle && !bWardrobe) G.StartRun();
	}

	void Hud::Press(Game& G, const std::string& Id)
	{
		if (Id == "run") G.StartRun();
		else if (Id == "pause") G.Pause();
		else if (Id == "wardrobe") bWardrobe = true;
		else if (Id == "back") bWardrobe = false;
		else if (Id == "sound") G.ToggleSound();
		else if (Id == "bundle") G.BuyStarterBundle();
		else if (Id == "revive") G.RequestRevive();
		else if (Id == "giveup") G.GiveUp();
		else if (Id == "double") G.RequestDoubleCoins();
		else if (Id == "again") { G.BackToStart(); G.StartRun(); }
		else if (Id == "home") G.BackToStart();
		else if (Id.rfind("outfit:", 0) == 0) G.BuyOrWear(Id.substr(7));
	}

	void Hud::Confirm(Game& G)
	{
		switch (G.State())
		{
		case GameState::Idle: if (bWardrobe) bWardrobe = false; else G.StartRun(); break;
		case GameState::Paused: G.Resume(); break;
		case GameState::Revive: G.RequestRevive(); break;
		case GameState::Results: Press(G, "again"); break;
		default: break;
		}
	}

	bool Hud::Back(Game& G)
	{
		if (bWardrobe) { bWardrobe = false; return true; }
		switch (G.State())
		{
		case GameState::Running: G.Pause(); return true;
		case GameState::Paused: G.Resume(); return true;
		case GameState::Revive: G.GiveUp(); return true;
		case GameState::Results: G.BackToStart(); return true;
		default: return false;
		}
	}
}
