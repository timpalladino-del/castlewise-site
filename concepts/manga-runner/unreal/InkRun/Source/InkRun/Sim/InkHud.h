// Every page of the game as a list of triangles and text, laid out on a canvas at least 1080 x 1920 units.
// The host only has to draw the list and report the pointer, so the layout is identical in the engine and in tests.
#pragma once
#include "InkGame.h"
#include <algorithm>

namespace InkRun
{
	enum class Font : uint8_t { Display, Hand };         // Bangers for titles and sound words, Patrick Hand for captions

	struct Vertex { float x, y; Colour C; };

	struct TextStyle
	{
		Font Face = Font::Hand;
		float Size = 34.f;                                 // em height in canvas units
		Colour Fill;
		float Outline = 0.f;                               // ink outline width in canvas units
		float Degrees = 0.f;                               // clockwise
	};

	struct DrawCmd
	{
		bool bText = false;
		std::vector<Vertex> Verts;                         // triangles, three vertices each
		std::string Text;                                  // one line, centred on (x, y)
		float x = 0.f, y = 0.f;
		TextStyle Style;
	};
	using DrawList = std::vector<DrawCmd>;

	/// Width of a line in canvas units. The host answers with its own font renderer.
	using MeasureText = std::function<float(const std::string&, Font, float Size)>;

	struct Canvas { float W = 1080.f, H = 1920.f, SafeTop = 0.f, SafeBottom = 0.f; };

	class Hud
	{
	public:
		MeasureText Measure;

		/// Pixels to canvas units: whole pages always fit, on tall phones and wide windows alike.
		static float CanvasScale(float PixelW, float PixelH) { return std::min(PixelW / 1080.f, PixelH / 1920.f); }

		void Tick(const Game& G, const std::vector<Event>& Events, float RealSeconds);
		void Draw(const Game& G, const Canvas& C, DrawList& Out);

		// pointer in canvas units
		void PointerDown(Game& G, float X, float Y);
		void PointerMove(Game& G, float X, float Y);
		void PointerUp(Game& G, float X, float Y);
		void PointerCancel() { bTracking = false; Pressed.clear(); }
		/// Enter or Space on a page: the page's main button.
		void Confirm(Game& G);
		/// Escape or the Android back button. False if the page has nothing to go back to.
		bool Back(Game& G);

		bool IsWardrobeOpen() const { return bWardrobe; }

	private:
		struct Button { std::string Id; float X, Y, W, H; bool bEnabled; };
		struct WordFx { std::string Text; Vec3 Pos; float Size, Age, Life, Degrees; };

		// primitives
		void Tri(const Vertex& A, const Vertex& B, const Vertex& C);
		void Quad(float Cx, float Cy, float W, float H, Colour Col, float Degrees = 0.f);
		void Box(float Cx, float Cy, float W, float H, Colour Fill, float Border = 4.f, float Degrees = 0.f);
		void Line(const std::string& S, float X, float Y, TextStyle St);
		void Wrapped(const std::string& S, float X, float Y, float MaxWidth, TextStyle St);
		void PushButton(const std::string& Id, const std::string& Label, float Cx, float Cy, float W, float H, Colour Fill, Colour TextCol, float Size, bool bEnabled = true);
		void Disc(float Cx, float Cy, float R, Colour C);
		void Blob(float Cx, float Cy, float R, Colour C);
		void Halftone(float X0, float Y0, float X1, float Y1, float Cell, float RTop, float RBottom, Colour C);

		// pages
		void DrawSpeedLines(const Game& G);
		void DrawWords(const Game& G);
		void DrawRunHud(const Game& G);
		void DrawCaptions();
		void DrawTitle(const Game& G);
		void DrawWardrobe(const Game& G);
		void DrawChibi(const std::string& OutfitId, float Cx, float Cy, float S, Colour Accent);
		void DrawCrashStrip(const Game& G);
		void DrawRevive(const Game& G);
		void DrawResults(const Game& G);
		void DrawPause();
		bool Project(const Game& G, const Vec3& World, float& X, float& Y, float& PixelsPerMetre) const;

		void Press(Game& G, const std::string& Id);
		void PlayCaptions(const std::array<const char*, 3>& L) { Captions = L; CaptionT = 0.f; bCaptions = true; }

		DrawList* Out = nullptr; Canvas C;
		std::vector<Button> Buttons;
		std::string Pressed; bool bTracking = false; float StartX = 0.f, StartY = 0.f, LastX = 0.f, LastY = 0.f;
		bool bWardrobe = false;

		std::vector<WordFx> Words;
		float ChapterCard = 0.f; int ChapterIndex = 0;
		float Bubble = 0.f; std::string BubbleText;
		float CoinPunch = 0.f; int LastCoins = 0;
		std::array<const char*, 3> Captions{ { "", "", "" } }; float CaptionT = 0.f; bool bCaptions = false, bColdOpenDone = false;
		float Clock = 0.f; uint32_t WordSeed = 1;
	};
}
