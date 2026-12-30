#include "InkHud.h"

namespace InkRun
{
	static const Colour InkCol(0.07f, 0.07f, 0.07f), Paper(1.f, 1.f, 1.f), Tone(0.75f, 0.75f, 0.75f), Rail(0.88f, 0.88f, 0.88f), Red(0.878f, 0.125f, 0.165f);
	constexpr float Pi = 3.14159265f, SwipeUnits = 60.f, TapSlop = 40.f, CaptionSeconds = 0.7f;

	static float Hash(uint32_t N) { N = (N ^ 61u) ^ (N >> 16); N *= 9u; N ^= N >> 4; N *= 0x27d4eb2du; N ^= N >> 15; return static_cast<float>(N & 0xFFFFFFu) / 16777216.f; }
	static float Smooth(float T) { T = Clamp01(T); return T * T * (3.f - 2.f * T); }
	static TextStyle Style(Font F, float Size, Colour Fill = InkCol, float Outline = 0.f, float Degrees = 0.f) { TextStyle S; S.Face = F; S.Size = Size; S.Fill = Fill; S.Outline = Outline; S.Degrees = Degrees; return S; }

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

	void Hud::Box(float Cx, float Cy, float W, float H, Colour Fill, float Border, float Degrees)
	{
		if (Border > 0.f) Quad(Cx, Cy, W + Border * 2.f, H + Border * 2.f, InkCol, Degrees);
		Quad(Cx, Cy, W, H, Fill, Degrees);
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

	void Hud::PushButton(const std::string& Id, const std::string& Label, float Cx, float Cy, float W, float H, Colour Fill, Colour TextCol, float Size, bool bEnabled)
	{
		Buttons.push_back({ Id, Cx - W * 0.5f, Cy - H * 0.5f, W, H, bEnabled });
		const bool bDown = Pressed == Id && bEnabled;
		if (Fill.a > 0.f)
		{
			if (bEnabled) Quad(Cx + 9.f, Cy + 9.f, W + 8.f, H + 8.f, InkCol);                        // the hard drop shadow of a printed panel
			Box(Cx + (bDown ? 7.f : 0.f), Cy + (bDown ? 7.f : 0.f), W, H, bEnabled ? Fill : Rail, 5.f);
		}
		TextStyle S = Style(Font::Display, Size, bEnabled ? TextCol : Colour(0.45f, 0.45f, 0.45f));
		if (Measure) { const float Have = Measure(Label, S.Face, S.Size); if (Have > W - 36.f) S.Size *= (W - 36.f) / Have; }
		Line(Label, Cx + (bDown ? 7.f : 0.f), Cy + (bDown ? 7.f : 0.f), S);
	}

	void Hud::Blob(float Cx, float Cy, float R, Colour Col)
	{
		constexpr int N = 40, Rings = 5;
		auto P = [&](int Ring, int i)
		{
			const float K = static_cast<float>(Ring) / Rings, A = 2.f * Pi * i / N;
			return Vertex{ Cx + std::cos(A) * R * K, Cy + std::sin(A) * R * K, Col.WithAlpha(Col.a * (1.f - Smooth((K - 0.45f) / 0.55f))) };
		};
		for (int r = 0; r < Rings; ++r) for (int i = 0; i < N; ++i) { Tri(P(r, i), P(r + 1, i), P(r + 1, i + 1)); if (r > 0) Tri(P(r, i), P(r + 1, i + 1), P(r, i + 1)); }
	}

	void Hud::Disc(float Cx, float Cy, float R, Colour Col)
	{
		constexpr int N = 24;
		for (int i = 1; i < N - 1; ++i) { const float A = 2.f * Pi * i / N, B = 2.f * Pi * (i + 1) / N; Tri({ Cx + R, Cy, Col }, { Cx + std::cos(A) * R, Cy + std::sin(A) * R, Col }, { Cx + std::cos(B) * R, Cy + std::sin(B) * R, Col }); }
	}

	/// Screentone: a staggered grid of dots whose size runs from RTop to RBottom.
	void Hud::Halftone(float X0, float Y0, float X1, float Y1, float Cell, float RTop, float RBottom, Colour Col)
	{
		int Row = 0;
		for (float Y = Y0 + Cell * 0.5f; Y < Y1; Y += Cell * 0.5f, ++Row)
		{
			const float R = Lerp(RTop, RBottom, (Y - Y0) / std::max(1.f, Y1 - Y0)); if (R < 0.6f) continue;
			for (float X = X0 + (Row % 2 ? Cell * 0.5f : 0.f); X < X1; X += Cell)
				for (int i = 1; i < 7; ++i)
				{
					const float A = 2.f * Pi * i / 8.f, B = 2.f * Pi * (i + 1) / 8.f;
					Tri({ X + R, Y, Col }, { X + std::cos(A) * R, Y + std::sin(A) * R, Col }, { X + std::cos(B) * R, Y + std::sin(B) * R, Col });
				}
		}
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
		const float Dt = Real * G.TimeScale(); Clock += Dt;
		for (const Event& E : Events)
			switch (E.Type)
			{
			case EventType::Word: Words.push_back({ E.Text, E.Pos, E.Value, 0.f, E.Value > 1.2f ? 1.2f : 0.8f, Hash(WordSeed++) * 24.f - 12.f }); break;
			case EventType::Chapter:
				ChapterCard = 1.6f; ChapterIndex = static_cast<int>(E.Value);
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
		if (bCaptions) { CaptionT += Dt; if (CaptionT > CaptionSeconds * 4.2f) bCaptions = false; }
	}

	void Hud::Draw(const Game& G, const Canvas& Cv, DrawList& O)
	{
		C = Cv; Out = &O; Buttons.clear();
		DrawSpeedLines(G); DrawWords(G);
		switch (G.State())
		{
		case GameState::Idle: DrawTitle(G); if (bWardrobe) DrawWardrobe(G); break;
		case GameState::Running: DrawRunHud(G); DrawCaptions(); break;
		case GameState::Crashed: DrawRunHud(G); DrawCrashStrip(G); break;
		case GameState::Revive: DrawRevive(G); break;
		case GameState::Results: DrawResults(G); break;
		case GameState::Paused: DrawRunHud(G); DrawPause(); break;
		}
		Out = nullptr;
	}

	// ---- over the run ----

	void Hud::DrawSpeedLines(const Game& G)
	{
		const float I = G.SpeedLineIntensity(); if (I <= 0.f) return;
		constexpr int N = 160;
		const float Cx = C.W * 0.5f, Cy = C.H * 0.385f, Unit = C.H, Reach = 1.25f;                   // the street's vanishing point
		const uint32_t Beat = static_cast<uint32_t>(Clock * 10.f) * 131u;
		for (int i = 0; i < N; ++i)
		{
			const uint32_t Seed = static_cast<uint32_t>(i) + Beat;
			if (Hash(Seed) > I) continue;
			const float Half = (0.05f + 0.16f * Hash(Seed * 7u + 3u)) / N * 2.f * Pi, A = (i + 0.5f) / N * 2.f * Pi, R0 = (G.IsDashing() ? 0.10f : 0.30f) + 0.25f * Hash(Seed * 13u + 5u);      // cruising, they stay at the page's edges
			const Colour Full = InkCol.WithAlpha((0.35f + 0.65f * Hash(Seed * 17u + 11u)) * Clamp01(0.45f + I)), None = Full.WithAlpha(0.f);
			auto P = [&](float R, float Off, Colour Col) { return Vertex{ Cx + std::cos(A + Off) * R * Unit, Cy + std::sin(A + Off) * R * Unit, Col }; };
			const Vertex A0 = P(R0, -Half, None), A1 = P(R0, Half, None), B0 = P(R0 + 0.12f, -Half, Full), B1 = P(R0 + 0.12f, Half, Full), D0 = P(Reach, -Half, Full), D1 = P(Reach, Half, Full);
			Tri(A0, B0, B1); Tri(A0, B1, A1); Tri(B0, D0, D1); Tri(B0, D1, B1);
		}
	}

	void Hud::DrawWords(const Game& G)
	{
		for (const WordFx& W : Words)
		{
			float X, Y, Ppm; if (!Project(G, W.Pos, X, Y, Ppm)) continue;
			const float K = 1.f - Clamp01(W.Age / 0.12f), Size = Clamp(W.Size * 0.8f * Ppm * (1.f + 0.6f * K * K), 30.f, 420.f);
			const float Half = Measure ? Measure(W.Text, Font::Display, Size) * 0.5f : Size;
			X = Clamp(X, std::min(Half + 24.f, C.W * 0.5f), std::max(C.W - Half - 24.f, C.W * 0.5f));     // a word pushed half off the page cannot be read
			const float Fade = Clamp01((W.Life - W.Age) / 0.15f);
			Line(W.Text, X, Y, Style(Font::Display, Size, Paper.WithAlpha(Fade), std::max(3.f, Size * 0.075f), W.Degrees));
		}
	}

	void Hud::DrawRunHud(const Game& G)
	{
		const float Top = C.SafeTop + 70.f, Cx = C.W * 0.5f;
		Box(Cx, Top + 56.f, 400.f, 112.f, Paper, 5.f);
		Line(Thousands(static_cast<int>(G.Run().Distance)) + "m", Cx, Top + 56.f, Style(Font::Display, 88.f));
		Box(40.f + 130.f, Top + 36.f, 240.f, 66.f, Paper);
		Line("BEST " + Thousands(G.Save.BestDistance), 170.f, Top + 36.f, Style(Font::Display, 40.f));
		Box(C.W - 145.f, Top + 40.f, 200.f, 76.f, Paper);
		Disc(C.W - 208.f, Top + 40.f, 22.f, InkCol); Disc(C.W - 208.f, Top + 40.f, 18.f, G.Accent()); Disc(C.W - 208.f, Top + 40.f, 7.f, Paper);
		Line(Thousands(G.Run().Coins), C.W - 128.f, Top + 40.f, Style(Font::Display, 54.f * (1.f + 0.35f * CoinPunch * CoinPunch)));
		if (G.State() == GameState::Running) PushButton("pause", "II", C.W - 92.f, Top + 140.f, 96.f, 78.f, Paper, InkCol, 44.f);
		if (G.Run().bAssist) { Box(120.f, Top + 112.f, 140.f, 46.f, Paper, 3.f); Line("ASSIST", 120.f, Top + 112.f, Style(Font::Display, 30.f)); }

		float Y = Top + 156.f;
		auto Bar = [&](const char* Label, float K)
		{
			if (K <= 0.f) return;
			Box(Cx + 40.f, Y, 300.f, 24.f, Paper, 4.f); Quad(Cx + 40.f - 150.f * (1.f - Clamp01(K)), Y, 300.f * Clamp01(K), 24.f, G.Accent());
			Line(Label, Cx - 172.f, Y, Style(Font::Display, 32.f, Paper, 3.f)); Y += 46.f;
		};
		Bar("DASH", G.DashLeft() / G.T.DashDuration); Bar("MAGNET", G.MagnetLeft() / G.T.MagnetDuration);

		if (ChapterCard > 0.f && G.State() != GameState::Crashed)
		{
			const Area& A = Story::Areas[static_cast<size_t>(ChapterIndex)];
			const float In = Smooth((1.6f - ChapterCard) / 0.12f), Slide = (1.f - In) * -C.W, Cy = C.SafeTop + 470.f;
			Quad(Cx + Slide + 12.f, Cy + 12.f, 860.f, 230.f, InkCol, -2.f); Box(Cx + Slide, Cy, 850.f, 220.f, Paper, 6.f, -2.f);
			Line(A.ChapterLabel, Cx + Slide, Cy - 48.f, Style(Font::Display, 76.f, InkCol, 0.f, -2.f));
			Line(A.DisplayName, Cx + Slide, Cy + 44.f, Style(Font::Display, 92.f, A.Accent, 0.f, -2.f));
		}
		if (Bubble > 0.f && G.State() == GameState::Running)
		{
			const float Cy = C.H * 0.46f;
			Tri({ Cx - 60.f, Cy + 60.f, InkCol }, { Cx + 30.f, Cy + 60.f, InkCol }, { Cx - 6.f, Cy + 140.f, InkCol });
			Box(Cx, Cy, 720.f, 130.f, Paper, 5.f);
			Tri({ Cx - 50.f, Cy + 60.f, Paper }, { Cx + 20.f, Cy + 60.f, Paper }, { Cx - 8.f, Cy + 124.f, Paper });
			Line(BubbleText, Cx, Cy, Style(Font::Display, 64.f, Red));
		}
	}

	void Hud::DrawCaptions()
	{
		if (!bCaptions) return;
		for (int i = 0; i < 3; ++i)
		{
			if (CaptionT < CaptionSeconds * i) break;
			const float In = Smooth((CaptionT - CaptionSeconds * i) / 0.1f), Y = C.H - C.SafeBottom - 420.f + i * 104.f;       // below the hero, clear of the chapter card
			const float W = std::min(C.W - 90.f, (Measure ? Measure(Captions[static_cast<size_t>(i)], Font::Hand, 42.f) : 800.f) + 60.f), X = 45.f + W * 0.5f - (1.f - In) * 260.f;
			Box(X, Y, W, 82.f, Paper, 4.f); Wrapped(Captions[static_cast<size_t>(i)], X, Y, W - 30.f, Style(Font::Hand, 42.f));
		}
	}

	// ---- title ----

	void Hud::DrawTitle(const Game& G)
	{
		const float Cx = C.W * 0.5f, T0 = C.SafeTop, B0 = C.H - C.SafeBottom; const Colour A = G.Accent();
		Quad(Cx, T0 + 420.f, C.W, 1100.f, Paper.WithAlpha(0.86f));
		Halftone(0.f, T0 + 970.f, C.W, T0 + 1160.f, 26.f, 12.5f, 0.f, Paper.WithAlpha(0.86f));       // the sky wash breaks up into screentone
		// the logo: two slanted slabs, like a volume cover
		Box(Cx - 270.f, T0 + 196.f, 260.f, 62.f, InkCol, 0.f, -5.f); Line("VOLUME 1", Cx - 270.f, T0 + 196.f, Style(Font::Display, 50.f, Paper, 0.f, -5.f));
		Quad(Cx + 14.f, T0 + 420.f, 800.f, 290.f, InkCol, -5.f); Box(Cx, T0 + 404.f, 800.f, 290.f, A, 8.f, -5.f);
		Line("INK RUN", Cx, T0 + 408.f, Style(Font::Display, 270.f, Paper, 12.f, -5.f));
		Line("Swipe to change lanes, up to jump, down to slide.", Cx, T0 + 620.f, Style(Font::Hand, 44.f));
		const float Pulse = 1.f + 0.02f * std::sin(Clock * 5.f);
		PushButton("run", "TAP TO RUN", Cx, T0 + 760.f, 600.f * Pulse, 150.f * Pulse, A, Paper, 96.f * Pulse);

		auto Stat = [&](float X, const std::string& V, const char* L) { Line(V, X, T0 + 916.f, Style(Font::Display, 84.f)); Line(L, X, T0 + 984.f, Style(Font::Hand, 34.f)); };
		Stat(Cx - 200.f, Thousands(G.Save.BestDistance) + "m", "best run"); Stat(Cx + 200.f, Thousands(G.Save.Bank), "coins banked");

		// today's missions sit at the foot of the page, so the hero stays in view between
		const auto M = Missions::View(G.Save); float Y = B0 - 456.f;
		if (Offers::ShowStarterBundle(G.Save))
		{
			Box(Cx, Y - 118.f, 960.f, 96.f, Paper, 4.f); Line("Starter bundle: 1,500 coins + Delivery outfit", Cx - 100.f, Y - 118.f, Style(Font::Hand, 38.f));
			PushButton("bundle", "BUY", Cx + 380.f, Y - 118.f, 150.f, 66.f, A, Paper, 46.f);
		}
		else if (G.Save.ShouldAssist(G.T)) { Box(Cx, Y - 104.f, 720.f, 64.f, Paper, 3.f); Line("Assist on: slower start, fewer obstacles", Cx, Y - 104.f, Style(Font::Hand, 38.f)); }
		for (const MissionView& V : M)
		{
			Box(Cx, Y, 960.f, 76.f, V.bDone ? Rail : Paper, 4.f);
			const TextStyle S = Style(Font::Hand, 42.f); const float W = Measure ? Measure(V.Text, S.Face, S.Size) : 400.f;
			Line(V.Text, Cx - 450.f + W * 0.5f, Y - 7.f, S);
			const std::string Right = V.bDone ? "+" + std::to_string(V.Reward) + " done" : Thousands(V.Progress) + "/" + Thousands(V.Target);
			const float Rw = Measure ? Measure(Right, Font::Display, 40.f) : 120.f; Line(Right, Cx + 450.f - Rw * 0.5f, Y - 7.f, Style(Font::Display, 40.f, V.bDone ? InkCol : A));
			const float K = V.bDone ? 1.f : static_cast<float>(V.Progress) / static_cast<float>(std::max(1, V.Target));
			Quad(Cx, Y + 27.f, 900.f, 8.f, Tone); Quad(Cx - 450.f * (1.f - K), Y + 27.f, 900.f * K, 8.f, A);
			Y += 90.f;
		}
		PushButton("wardrobe", "WARDROBE", Cx - 245.f, B0 - 150.f, 440.f, 104.f, Paper, InkCol, 58.f);
		PushButton("sound", G.Save.bSoundOn ? "SOUND: ON" : "SOUND: OFF", Cx + 245.f, B0 - 150.f, 440.f, 104.f, Paper, InkCol, 58.f);
		Quad(Cx, B0 - 48.f, 250.f, 40.f, Paper.WithAlpha(0.86f)); Line(Story::Build, Cx, B0 - 48.f, Style(Font::Hand, 32.f));
	}

	// ---- wardrobe ----

	void Hud::DrawChibi(const std::string& Id, float Cx, float Cy, float S, Colour A)
	{
		auto R = [&](float X, float Y, float W, float H, Colour Col, float Deg = 0.f) { Box(Cx + X * S, Cy - Y * S, W * S, H * S, Col, 3.f, -Deg); };
		if (Id == "delivery") { R(-82, -40, 60, 54, Tone); R(-82, -40, 60, 8, A); }
		if (Id == "ronin") R(70, -30, 9, 150, InkCol, 22.f);
		R(-20, -105, 24, 44, InkCol); R(20, -105, 24, 44, InkCol); R(-20, -132, 32, 14, Paper); R(20, -132, 32, 14, Paper);
		R(-62, -30, 22, 60, A); R(62, -30, 22, 60, A); R(0, -40, 100, 90, A);
		R(-24, 98, 14, 32, InkCol, 28.f); R(0, 104, 14, 34, InkCol); R(24, 98, 14, 32, InkCol, -28.f);
		R(0, 50, 82, 82, Paper); Quad(Cx - 16.f * S, Cy - 44.f * S, 8.f * S, 14.f * S, InkCol); Quad(Cx + 16.f * S, Cy - 44.f * S, 8.f * S, 14.f * S, InkCol);
		if (Id == "delivery") { R(0, 92, 92, 20, InkCol); R(40, 84, 34, 8, InkCol); }
		else if (Id == "ronin") { R(54, 44, 8, 34, A, -25.f); R(0, 64, 88, 10, A); }
		else { R(0, 62, 84, 8, InkCol); R(0, 68, 60, 14, A); }
	}

	void Hud::DrawWardrobe(const Game& G)
	{
		Buttons.clear();                                                                        // the title underneath must not take taps
		const float Cx = C.W * 0.5f, Mid = C.H * 0.5f; const Colour A = G.Accent();
		Quad(Cx, Mid, C.W, C.H, Paper); Halftone(0.f, C.H - 420.f, C.W, C.H, 30.f, 0.f, 13.f, Rail);
		Quad(Cx, C.SafeTop + 240.f, 560.f, 130.f, InkCol, -3.f); Line("WARDROBE", Cx, C.SafeTop + 240.f, Style(Font::Display, 112.f, Paper, 0.f, -3.f));
		float X = Cx - 340.f;
		for (const Outfit& O : Story::Outfits)
		{
			const bool bOwned = G.Save.Owns(O.Id), bWearing = G.Save.Outfit == O.Id;
			Quad(X + 10.f, Mid - 20.f + 10.f, 318.f, 628.f, InkCol); Box(X, Mid - 20.f, 310.f, 620.f, Paper, 5.f);
			Quad(X, Mid - 180.f, 310.f, 300.f, bWearing ? A.WithAlpha(0.18f) : Rail);
			DrawChibi(O.Id, X, Mid - 176.f, 0.98f, A);
			Line(O.Name, X, Mid + 16.f, Style(Font::Display, 62.f));
			Wrapped(O.Description, X, Mid + 104.f, 270.f, Style(Font::Hand, 38.f));
			PushButton(std::string("outfit:") + O.Id, bWearing ? "WEARING" : bOwned ? "WEAR" : "BUY " + Thousands(O.Price), X, Mid + 222.f, 240.f, 84.f, A, Paper, 50.f, !bWearing && (bOwned || G.Save.Bank >= O.Price));
			X += 340.f;
		}
		Line("Coins banked: " + Thousands(G.Save.Bank), Cx, Mid + 400.f, Style(Font::Display, 60.f));
		PushButton("back", "BACK", Cx, C.H - C.SafeBottom - 220.f, 420.f, 120.f, InkCol, Paper, 72.f);
	}

	// ---- crash, revive, results, pause ----

	void Hud::DrawCrashStrip(const Game& G)
	{
		const float T = G.StateSeconds(), Cut = 0.3f, Cx = C.W * 0.5f; const int Panel = std::min(2, static_cast<int>(T / Cut)); const float Since = T - Panel * Cut;
		const auto L = Story::DeathPanels(G.LastCrashKind()); const Colour A = G.Accent();
		const float Kick = Panel == 1 && Since < 0.15f ? 14.f * (1.f - Since / 0.15f) : 0.f, Sx = std::sin(T * 90.f) * Kick, Sy = std::cos(T * 70.f) * Kick * 0.6f;
		Quad(Cx, C.H * 0.5f, C.W, C.H, Paper.WithAlpha(0.72f));
		// three slanted panels, revealed on hard cuts
		Box(Cx, C.H * 0.24f, C.W - 80.f, 250.f, Paper, 7.f, -1.5f); Wrapped(L[0], Cx, C.H * 0.24f, C.W - 180.f, Style(Font::Hand, 62.f, InkCol, 0.f, -1.5f));
		if (Panel >= 1)
		{
			Box(Cx + Sx, C.H * 0.5f + Sy, C.W - 40.f, 520.f, A, 9.f, 2.f);
			for (int i = 0; i < 28; ++i)                                                    // impact rays from the word to the panel's edge
			{
				const float An = 2.f * Pi * (i + Hash(static_cast<uint32_t>(i)) * 0.6f) / 28.f, W = 0.03f + 0.03f * Hash(static_cast<uint32_t>(i) + 50u), Tilt = 2.f * Pi / 180.f;
				auto P = [&](float Angle, float From)
				{
					const float Co = std::cos(Angle), Si = std::sin(Angle), Edge = std::min((C.W * 0.5f - 28.f) / std::max(0.001f, std::fabs(Co)), 252.f / std::max(0.001f, std::fabs(Si)));
					const float X = Co * Edge * From, Yy = Si * Edge * From;
					return Vertex{ Cx + Sx + X * std::cos(Tilt) - Yy * std::sin(Tilt), C.H * 0.5f + Sy + X * std::sin(Tilt) + Yy * std::cos(Tilt), Paper };
				};
				Tri(P(An, 0.62f), P(An - W, 1.f), P(An + W, 1.f));
			}
			Line(L[1], Cx + Sx, C.H * 0.5f + Sy, Style(Font::Display, 300.f, Paper, 16.f, 2.f));
		}
		if (Panel >= 2) { Box(Cx, C.H * 0.76f, C.W - 80.f, 250.f, InkCol, 7.f, -1.f); Wrapped(L[2], Cx, C.H * 0.76f, C.W - 180.f, Style(Font::Hand, 58.f, Paper, 0.f, -1.f)); }
		const float Flash = 0.9f - Since * 8.f; if (Flash > 0.f) Quad(Cx, C.H * 0.5f, C.W, C.H, Paper.WithAlpha(Flash));
	}

	void Hud::DrawRevive(const Game& G)
	{
		const float Cx = C.W * 0.5f, Mid = C.H * 0.5f, K = Clamp01(G.StateSeconds() / 6.f);
		Quad(Cx, Mid, C.W, C.H, Paper.WithAlpha(0.8f));
		Blob(C.W * 0.78f - 60.f * K, C.H * 0.38f + 120.f * K, 550.f * Lerp(0.7f, 1.6f, K * K), InkCol.WithAlpha(0.5f));          // the shadow gets closer...
		Box(Cx, Mid - 520.f, 940.f, 180.f, InkCol, 6.f); Wrapped(Story::RevivePanels[0], Cx, Mid - 520.f, 860.f, Style(Font::Hand, 52.f, Paper));
		Box(Cx, Mid - 310.f, 940.f, 180.f, Paper, 6.f); Wrapped(Story::RevivePanels[1], Cx, Mid - 310.f, 860.f, Style(Font::Hand, 50.f));
		Line("TO BE", Cx, Mid - 90.f, Style(Font::Display, 170.f, Red, 9.f, -3.f)); Line("CONTINUED...?", Cx, Mid + 72.f, Style(Font::Display, 170.f, Red, 9.f, -3.f));
		Line(Thousands(static_cast<int>(G.Run().Distance)) + "m and counting.", Cx, Mid + 196.f, Style(Font::Hand, 52.f));
		if (G.IsAdPlaying()) { Line("Ad playing...", Cx, Mid + 296.f, Style(Font::Display, 80.f)); PushButton("revive", "HOLD ON", Cx, Mid + 450.f, 800.f, 160.f, Red, Paper, 100.f, false); return; }
		Line(std::to_string(static_cast<int>(std::ceil(std::max(0.f, G.ReviveSecondsLeft())))), Cx, Mid + 296.f, Style(Font::Display, 130.f));
		PushButton("revive", "KEEP RUNNING", Cx, Mid + 450.f, 800.f, 160.f, Red, Paper, 110.f);
		Line("One short ad to keep running", Cx, Mid + 570.f, Style(Font::Hand, 40.f));
		PushButton("giveup", "Give up", Cx, Mid + 660.f, 340.f, 90.f, Paper, InkCol, 52.f);
	}

	void Hud::DrawResults(const Game& G)
	{
		const float Cx = C.W * 0.5f, Mid = C.H * 0.5f; const RunResult& R = G.Result(); const bool bDoubled = G.IsHaulDoubled();
		Quad(Cx, Mid, C.W, C.H, Paper.WithAlpha(0.9f)); Halftone(0.f, 0.f, C.W, 460.f, 30.f, 13.f, 0.f, Rail);
		if (R.bRecord) { Quad(Cx, Mid - 640.f, 860.f, 170.f, Red, 5.f); Line("NEW RECORD!", Cx, Mid - 640.f, Style(Font::Display, 150.f, Paper, 9.f, 5.f)); }
		Line(R.bRecord ? "A new page in the record" : std::string("End of chapter ") + std::to_string(G.AreaIndex() + 1), Cx, Mid - 470.f, Style(Font::Display, 76.f));
		Box(Cx, Mid - 270.f, 980.f, 260.f, Paper, 6.f);
		auto Stat = [&](float X, const std::string& V, const char* L, Colour Col) { TextStyle S = Style(Font::Display, 120.f, Col); if (Measure) { const float W = Measure(V, S.Face, S.Size); if (W > 290.f) S.Size *= 290.f / W; } Line(V, X, Mid - 300.f, S); Line(L, X, Mid - 196.f, Style(Font::Hand, 42.f)); };
		Stat(Cx - 320.f, Thousands(static_cast<int>(G.Run().Distance)), "meters", InkCol); Stat(Cx, Thousands(static_cast<long long>(G.Run().Coins) * (bDoubled ? 2 : 1)), "coins", G.Accent()); Stat(Cx + 320.f, Thousands(G.Save.BestDistance), "best", InkCol);
		float Y = Mid - 40.f;
		if (!R.MissionsCleared.empty())
		{
			std::string S = "Mission clear: "; for (size_t i = 0; i < R.MissionsCleared.size(); ++i) S += (i ? ", " : "") + R.MissionsCleared[i]; S += " (+" + std::to_string(R.MissionCoins) + " coins)";
			Box(Cx, Y + 20.f, 980.f, 130.f, InkCol, 0.f); Wrapped(S, Cx, Y + 20.f, 920.f, Style(Font::Hand, 44.f, Paper));
		}
		Y = Mid + 180.f;
		const bool bAd = G.IsAdPlaying();
		PushButton("double", bDoubled ? "HAUL DOUBLED!" : bAd ? "AD PLAYING..." : "SAVE THE HAUL: 2X COINS (AD)", Cx, Y, 860.f, 130.f, Paper, InkCol, 66.f, G.CanDoubleCoins());
		PushButton("again", "RUN AGAIN", Cx, Y + 190.f, 700.f, 160.f, Red, Paper, 110.f, !bAd);
		PushButton("home", "TITLE PAGE", Cx, Y + 350.f, 400.f, 90.f, Paper, InkCol, 50.f, !bAd);
		Line("Coins banked: " + Thousands(G.Save.Bank), Cx, Y + 460.f, Style(Font::Hand, 46.f));
	}

	void Hud::DrawPause()
	{
		const float Cx = C.W * 0.5f, Mid = C.H * 0.5f;
		Quad(Cx, Mid, C.W, C.H, Paper.WithAlpha(0.82f)); Quad(Cx, Mid - 60.f, 700.f, 220.f, InkCol, -3.f);
		Line("PAUSED", Cx, Mid - 60.f, Style(Font::Display, 200.f, Paper, 0.f, -3.f)); Line("Tap to keep running", Cx, Mid + 130.f, Style(Font::Hand, 58.f));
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
