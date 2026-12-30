// Plays the real game core with the autopilot and writes chosen moments as JSON for Tools/render_preview.py.
//   preview <font advances file> <output folder>
#include "../Source/InkRun/Sim/InkStreet.h"
#include "../Source/InkRun/Sim/InkTour.h"
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>

using namespace InkRun;

static std::map<int, float> Advance[2];

static std::string Quote(const std::string& S) { std::string O = "\""; for (char c : S) { if (c == '"' || c == '\\') O += '\\'; O += c; } return O + "\""; }
static std::string N(float V) { char B[32]; std::snprintf(B, sizeof B, "%.4f", V); return B; }
static std::string V3(const Vec3& V) { return "[" + N(V.x) + "," + N(V.y) + "," + N(V.z) + "]"; }
static std::string Col(const Colour& C) { return "[" + N(C.r) + "," + N(C.g) + "," + N(C.b) + "," + N(C.a) + "]"; }
static std::string FigureJson(const Figure& F)
{
	std::string O = "{\"visible\":" + std::string(F.bVisible ? "true" : "false") + ",\"joints\":[";
	for (size_t j = 0; j < JointCount; ++j) { const Quat& Q = F.Body.Turn[j]; const Vec3& A = F.Body.At[j]; O += (j ? "," : "") + std::string("[") + N(Q.x) + "," + N(Q.y) + "," + N(Q.z) + "," + N(Q.w) + "," + N(A.x) + "," + N(A.y) + "," + N(A.z) + "]"; }
	return O + "]}";
}
static std::string Fx(const std::vector<FxVertex>& L)
{
	std::string O = "["; for (size_t i = 0; i < L.size(); ++i) { const FxVertex& V = L[i]; O += (i ? "," : "") + N(V.P.x) + "," + N(V.P.y) + "," + N(V.P.z) + "," + N(V.C.r) + "," + N(V.C.g) + "," + N(V.C.b) + "," + N(V.C.a) + "," + N(V.U) + "," + N(V.V); } return O + "]";
}

static void Write(const std::string& Dir, const std::string& Name, const Game& G, Hud& H, const Effects& E)
{
	Canvas C; C.W = 1080.f; C.H = 1920.f; DrawList L; H.Draw(G, C, L);
	std::ofstream F(Dir + "/" + Name + ".json");
	const CameraView& V = G.Camera(); FxLayer X; E.Build(G, X); Street S; S.Reset(7); S.Update(G.Run().Distance);
	const Mood M = G.Light(); const auto RGB = [](const Colour& Q) { return "[" + N(Q.r) + "," + N(Q.g) + "," + N(Q.b) + "]"; }; const Outfit* Wear = Story::FindOutfit(G.Save.Outfit);
	F << "{\"mood\":{\"to\":" << V3(M.SunTo) << ",\"sun\":" << RGB(M.Sun) << ",\"power\":" << N(M.SunPower) << ",\"ambient\":" << RGB(M.Ambient) << ",\"fill\":" << N(M.AmbientPower) << ",\"haze\":" << RGB(M.Haze) << ",\"sky\":" << RGB(M.Sky) << ",\"lift\":" << N(M.Lift) << ",\"lamps\":" << N(M.Lamps) << ",\"windows\":" << N(M.Windows) << "},\"dye\":" << (Wear && Wear->Price ? RGB(Wear->Jacket) : std::string("null"));
	F << ",\"area\":" << G.AreaIndex() << ",\"dash\":" << N(G.DashBlend()) << ",\"distance\":" << N(G.Run().Distance) << ",\"camera\":{\"pos\":" << V3(V.Pos) << ",\"look\":" << V3(V.LookAt) << ",\"roll\":" << N(V.Roll) << ",\"fov\":" << N(V.VerticalFov) << "}"
	  << ",\"hero\":" << FigureJson(G.Hero()) << ",\"crew\":" << FigureJson(G.Crew()) << ",\"glow\":" << Fx(X.Glow) << ",\"dust\":" << Fx(X.Dust) << ",\"street\":[";
	bool bFirst = true;
	for (const StreetPiece& P : S.Pieces()) { F << (bFirst ? "" : ",") << "{\"tile\":" << (P.Kind == StreetKind::Tile ? "true" : "false") << ",\"which\":" << P.Which << ",\"name\":\"" << (P.Side ? Buildings[static_cast<size_t>(P.Which)].Name : "") << "\",\"side\":" << P.Side << ",\"z\":" << N(P.Along - G.Run().Distance) << "}"; bFirst = false; }
	F << "],\"items\":["; bFirst = true;
	for (const Item& I : G.Items())
	{
		if (!I.bVisible) continue;
		F << (bFirst ? "" : ",") << "{\"kind\":\"" << KindName(I.Kind) << "\",\"pos\":" << V3(I.Pos + Vec3(0.f, 0.f, I.DriveOffset())) << ",\"spin\":" << N(I.SpinDegrees) << ",\"scale\":" << N(I.Scale) << ",\"tumble\":" << N(I.bSmashed ? I.Tumble : 0.f) << "}"; bFirst = false;
	}
	F << "],\"draw\":["; bFirst = true;
	for (const DrawCmd& D : L)
	{
		F << (bFirst ? "" : ","); bFirst = false;
		if (D.bText) { F << "{\"t\":" << Quote(D.Text) << ",\"x\":" << N(D.x) << ",\"y\":" << N(D.y) << ",\"f\":" << static_cast<int>(D.Style.Face) << ",\"s\":" << N(D.Style.Size) << ",\"c\":" << Col(D.Style.Fill) << ",\"o\":" << N(D.Style.Outline) << ",\"d\":" << N(D.Style.Degrees) << "}"; continue; }
		F << "{\"v\":["; for (size_t i = 0; i < D.Verts.size(); ++i) { const Vertex& V = D.Verts[i]; F << (i ? "," : "") << N(V.x) << "," << N(V.y) << "," << N(V.C.r) << "," << N(V.C.g) << "," << N(V.C.b) << "," << N(V.C.a); } F << "]}";
	}
	F << "]}";
	std::printf("%s: %s %.0f m, %zu draw commands\n", Name.c_str(), std::to_string(static_cast<int>(G.State())).c_str(), G.Run().Distance, L.size());
}

int main(int argc, char** argv)
{
	if (argc < 3) return 1;
	{ std::ifstream F(argv[1]); int Face, Code; float A; while (F >> Face >> Code >> A) Advance[Face][Code] = A; }
	const std::string Dir = argv[2];
	Hud H; H.Measure = [](const std::string& S, Font F, float Size) { float W = 0.f; for (char c : S) W += Advance[static_cast<int>(F)][static_cast<unsigned char>(c)]; return W * Size; };
	Game G; Tour T; T.Begin(G);
	while (!T.IsDone()) if (const char* Name = T.Tick(G, H)) Write(Dir, Name, G, H, T.Fx);
	// what a newcomer sees: the page tells them which way to swipe
	{
		Hud New; New.Measure = H.Measure; Game F; Effects E; F.Today = [] { return std::string("2026-01-01"); }; F.Save.Outfit = "delivery"; F.Save.Owned.push_back("delivery"); AutoPilot Pilot(5); Pilot.bDriveMenus = false; F.Boot(5); F.StartRun(); int Done = 0;
		const std::array<std::pair<const char*, const char*>, 4> Want{ { { "LANES", "14-coach-lanes" }, { "SWIPE UP", "15-coach-jump" }, { "SWIPE DOWN", "16-coach-slide" }, { "HT!", "17-coach-tram" } } }; std::array<int, 4> Seen{};
		for (int i = 0; i < 60 * 240 && Done < 4; ++i)
		{
			if (F.State() == GameState::Results || F.State() == GameState::Revive) { if (F.State() == GameState::Revive) F.GiveUp(); F.StartRun(); }
			if (F.State() == GameState::Running) Pilot.Tick(F, Tour::Step);
			F.Tick(Tour::Step); const std::vector<Event> Ev = F.TakeEvents(); New.Tick(F, Ev, Tour::Step); E.Tick(F, Ev, Tour::Step); DrawList L; New.Draw(F, Canvas(), L);
			for (size_t w = 0; w < Want.size(); ++w) if (Seen[w] >= 0) { bool bHere = false; for (const DrawCmd& D : L) bHere = bHere || (D.bText && D.Text.find(Want[w].first) != std::string::npos); if (bHere && ++Seen[w] == 14) { Seen[w] = -1; Done++; Write(Dir, Want[w].second, F, New, E); } }
		}
		if (Done < 4) std::printf("only %d of 4 swipe hints appeared\n", Done);
	}
	std::printf("%d moments missed\n", T.Missed());
	return T.Missed();
}
