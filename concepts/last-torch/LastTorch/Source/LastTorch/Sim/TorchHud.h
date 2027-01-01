// Every page of the game as a list of triangles and text, laid out on a canvas at least 1080 x 1920 units.
// The host only has to draw the list and report the pointer, so the layout is identical in the engine and in tests.
#pragma once
#include "TorchGame.h"
#include <algorithm>
#include <functional>

namespace Torch
{
	enum class Font : uint8_t { Display, Hand };         // Cinzel Decorative for headings and buttons, Alegreya Sans for sentences

	struct Vertex { float x, y; Colour C; };

	struct TextStyle
	{
		Font Face = Font::Hand;
		float Size = 34.f;                                 // em height in canvas units
		Colour Fill;
		float Outline = 0.f;                               // outline width in canvas units
		Colour Edge{ .070f, .055f, .130f };                // outline colour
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

	private:
		struct Button { std::string Id; float X, Y, W, H; bool bEnabled; };

		// primitives
		void Tri(const Vertex& A, const Vertex& B, const Vertex& C);
		void Quad(float Cx, float Cy, float W, float H, Colour Col, float Degrees = 0.f);
		void Round(float Cx, float Cy, float W, float H, float R, Colour Fill, float Degrees = 0.f);
		/// A rounded panel with a dark rim and a soft shadow.
		void Card(float Cx, float Cy, float W, float H, float R, Colour Fill, float Rim = 6.f, float Degrees = 0.f);
		void Title(const std::string& S, float X, float Y, float Size, Colour Fill, float Degrees = 0.f, float MaxWidth = 0.f);
		void FlameIcon(float X, float Y, float R, float Life);
		void Edges(Colour C);
		void Arrow(float X, float Y, float Dx, float Dy, float Size, Colour Fill, float Alpha);
		void Rays(float X, float Y, float R0, float R1, int N, Colour A, Colour B, float Turn);
		void Line(const std::string& S, float X, float Y, TextStyle St);
		void Wrapped(const std::string& S, float X, float Y, float MaxWidth, TextStyle St);
		void PushButton(const std::string& Id, const std::string& Label, float Cx, float Cy, float W, float H, Colour Fill, float Size, bool bEnabled = true);
		void Disc(float Cx, float Cy, float R, Colour C);

		// pages
		void DrawRun(const Game& G);
		void DrawNotice(const Game& G);
		void DrawFork(const Game& G);
		void DrawTitle(const Game& G);
		void DrawPause();
		void DrawFallen(const Game& G);
		void DrawWon(const Game& G);
		void Press(Game& G, const std::string& Id);

		DrawList* Out = nullptr; Canvas C; std::vector<Button> Buttons; std::string Pressed; bool bTracking = false; float StartX = 0.f, StartY = 0.f, Clock = 0.f, Punch = 0.f, Flash = 0.f, Shown = .85f, Veil = 0.f;
	};
}
