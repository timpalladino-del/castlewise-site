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

	/// What the player has chosen and done. The host keeps it between visits.
	struct Prefs
	{
		int Music = 7, Sound = 8; bool bEasy = false, bHints = true, bLearned = false; int BestEmbers = 0, BestFlames = 0;
		std::string Write() const;
		void Read(const std::string& From);
	};

	enum class Page : uint8_t { None, Story, Moves, HowTo, Settings };    // pages that lie on top of the title or the pause page

	class Hud
	{
	public:
		struct Button { std::string Id; float X, Y, W, H; bool bEnabled; bool bStop = true; };     // bStop: the arrow keys can stop here
		const std::vector<Button>& Laid() const { return Buttons; }
		MeasureText Measure;
		Prefs Chosen;
		std::function<void(const char*)> Host;             // "save", "quit", "fullscreen"
		bool bKeys = false, bDesktop = false, bFullscreen = false;     // which controls to picture: keys or a finger
		Page Open = Page::None;
		void Show(Page P) { Open = P; PageFor = 0.f; Focus.clear(); }
		const std::string& Focused() const { return Focus; }
		/// An arrow key on a page.
		void Navigate(Game& G, Swipe W);
		void Hover(float X, float Y);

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

		// primitives
		void Tri(const Vertex& A, const Vertex& B, const Vertex& C);
		void Quad(float Cx, float Cy, float W, float H, Colour Col, float Degrees = 0.f);
		void Round(float Cx, float Cy, float W, float H, float R, Colour Fill, float Degrees = 0.f);
		/// The same with the light falling from above: one colour at the top, another at the foot.
		void Lit(float Cx, float Cy, float W, float H, float R, Colour Top, Colour Foot);
		/// A gilded rim: dark edge, bright gold over old bronze, dark line inside. What goes in it is drawn on top.
		void Gilt(float Cx, float Cy, float W, float H, float R, float Wide, float A = 1.f);
		/// A dark plate in a thin gilded rim, with a faint row of waves along its foot.
		void Panel(float Cx, float Cy, float W, float H, float R, float A = 1.f, bool bWaves = true);
		void Stroke(const std::vector<std::array<float, 2>>& P, float Wide, Colour C0, Colour C1);
		void Waves(float Cx, float Cy, float W, float S, Colour Col);
		void Laurel(float X, float Y, float S, float Side, float A);
		/// A line that thins out to both sides, with a small flame in its middle and laurels round it.
		void Rule(float X, float Y, float W, float A);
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
		void Ring(float Cx, float Cy, float W, float H, float R);
		/// A key from the keyboard: a word, or an arrow.
		float KeyCap(float Cx, float Cy, float Size, const char* Word, Swipe Way = Swipe::None, float Press = 0.f, float Alpha = 1.f);
		/// The move as this player makes it: a key, or a finger that swipes.
		void MoveIcon(float Cx, float Cy, float Size, Swipe Way, float Alpha = 1.f, bool bMoving = true);
		void BoltIcon(float Cx, float Cy, float S);
		float Left(const std::string& S, float X, float Y, const TextStyle& St);      // a line that starts at X; gives its width
		void Dim(float Alpha);
		void Setting(const char* Id, const char* Name, float Y, int Value, const char* Word);

		// pages
		void DrawRun(const Game& G);
		void DrawNotice(const Game& G);
		void DrawFork(const Game& G);
		void DrawTitle(const Game& G);
		void DrawPause(const Game& G);
		void DrawStory();
		void DrawMoves();
		void DrawHowTo(const Game& G);
		void DrawSettings();
		void DrawAsk(const Game& G);
		void DrawReady(const Game& G);
		void DrawKeys(const Game& G);
		static int FlamesFor(const Game& G) { return 1 + (G.Tally.Hits <= 3 ? 1 : 0) + (G.Tally.Perfect >= 3 ? 1 : 0); }
		const char* Name(const char* Keys, const char* Touch) const { return bKeys ? Keys : Touch; }
		void DrawFallen(const Game& G);
		void DrawWon(const Game& G);
		void Press(Game& G, const std::string& Id);

		DrawList* Out = nullptr; Canvas C; std::vector<Button> Buttons; std::string Pressed, Focus; int Fell = 0; bool bBest = false; float PageFor = 0.f; bool bTracking = false; float StartX = 0.f, StartY = 0.f, Clock = 0.f, Punch = 0.f, Flash = 0.f, Shown = .85f, Veil = 0.f;
	};
}
