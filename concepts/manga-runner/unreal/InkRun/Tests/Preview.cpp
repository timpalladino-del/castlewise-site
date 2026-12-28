// Plays the real game core with the autopilot and writes chosen moments as JSON for Tools/render_preview.py.
//   preview <font advances file> <output folder>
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
static std::string PoseJson(const Pose& P)
{
	return "{\"visible\":" + std::string(P.bVisible ? "true" : "false") + ",\"pos\":" + V3(P.Pos) + ",\"rot\":[" + N(P.Pitch) + "," + N(P.Yaw) + "," + N(P.Roll) + "],\"scale\":" + V3(P.Scale) +
		",\"swing\":[" + N(P.ArmL) + "," + N(P.ArmR) + "," + N(P.LegL) + "," + N(P.LegR) + "],\"armroll\":[" + N(P.ArmRollL) + "," + N(P.ArmRollR) + "],\"bob\":" + N(P.Bob) + "}";
}

static void Write(const std::string& Dir, const std::string& Name, const Game& G, Hud& H)
{
	Canvas C; C.W = 1080.f; C.H = 1920.f; DrawList L; H.Draw(G, C, L);
	std::ofstream F(Dir + "/" + Name + ".json");
	F << "{\"accent\":" << Col(G.Accent()) << ",\"sky\":" << Col(G.Sky()) << ",\"moon\":" << (G.CurrentArea().bCrescentMoon ? "true" : "false") << ",\"outfit\":" << Quote(G.Save.Outfit)
	  << ",\"camera\":{\"pos\":" << V3(G.Camera().Pos) << ",\"pitch\":" << N(G.Camera().PitchDown) << ",\"roll\":" << N(G.Camera().Roll) << ",\"fov\":" << N(G.Camera().VerticalFov) << "}"
	  << ",\"hero\":" << PoseJson(G.Hero()) << ",\"heroShadow\":" << N(G.HeroShadowScale()) << ",\"crew\":" << PoseJson(G.Crew()) << ",\"gang\":[" << PoseJson(G.Gang()[0]) << "," << PoseJson(G.Gang()[1]) << "," << PoseJson(G.Gang()[2]) << "]"
	  << ",\"kaiju\":{\"visible\":" << (G.KaijuVisible() ? "true" : "false") << ",\"pos\":" << V3(G.KaijuPos()) << ",\"scale\":" << N(G.KaijuScale()) << "},\"items\":[";
	bool bFirst = true;
	for (const Item& I : G.Items())
	{
		if (!I.bVisible) continue;
		F << (bFirst ? "" : ",") << "{\"kind\":\"" << KindName(I.Kind) << "\",\"pos\":" << V3(I.Pos) << ",\"spin\":" << N(I.SpinDegrees) << ",\"scale\":" << N(I.Scale) << ",\"area\":" << I.AreaIndex << ",\"side\":[" << N(I.SideOffset[0]) << "," << N(I.SideOffset[1]) << "]}";
		bFirst = false;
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
	while (!T.IsDone()) if (const char* Name = T.Tick(G, H)) Write(Dir, Name, G, H);
	std::printf("%d moments missed\n", T.Missed());
	return T.Missed();
}
