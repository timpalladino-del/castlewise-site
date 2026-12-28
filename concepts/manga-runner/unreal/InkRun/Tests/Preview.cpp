// Plays the real game core with the autopilot and writes chosen moments as JSON for Tools/render_preview.py.
//   preview <font advances file> <output folder>
#include "../Source/InkRun/Sim/InkAutoPilot.h"
#include "../Source/InkRun/Sim/InkHud.h"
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
	Game G; G.Save.BestDistance = 1510; G.Save.Bank = 1240; G.Save.Sessions = 8; G.Save.bStarterBought = true; G.Save.Owned.push_back("delivery"); G.Boot(21);
	AutoPilot A(3); A.bDriveMenus = false;
	const float Dt = 1.f / 60.f;
	auto Step = [&] { if (G.State() == GameState::Running) A.Tick(G, Dt); G.Tick(Dt); H.Tick(G, G.TakeEvents(), Dt); };
	auto Until = [&](const std::function<bool()>& Done, int Max = 60 * 240) { for (int i = 0; i < Max; ++i) { Step(); if (Done()) return true; } std::printf("moment never came\n"); return false; };
	auto Tap = [&](float X, float Y) { H.PointerDown(G, X, Y); H.PointerUp(G, X, Y); };
	auto Shot = [&](const char* Name) { Write(Dir, Name, G, H); };
	auto InFront = [&](ItemKind K, float Lo, float Hi) { for (const Item& I : G.Items()) if (I.Kind == K && I.bVisible && I.Pos.z > Lo && I.Pos.z < Hi) return true; return false; };

	Until([&] { return G.StateSeconds() > 1.f; }); Shot("01-title");
	Tap(300.f, 1770.f); Step(); Shot("02-wardrobe"); H.Back(G);
	Tap(540.f, 760.f);
	Until([&] { return G.Run().Seconds > 1.1f; }); Shot("03-start");
	Until([&] { return G.Gang()[0].bVisible && G.Gang()[0].Pos.z < 14.f; }); Shot("04-gang");
	Until([&] { return G.IsAirborne() && G.Height() > 1.2f && InFront(ItemKind::Barrier, -1.f, 4.f); }); Shot("05-jump");
	Until([&] { return G.IsSliding() && InFront(ItemKind::Sign, 0.2f, 3.f); }); Shot("06-slide");
	Until([&] { return InFront(ItemKind::Wall, 10.f, 20.f) && InFront(ItemKind::Coin, 3.f, 30.f) && !G.IsAirborne(); }); Shot("07-tram");
	Until([&] { return G.DashLeft() > 1.f && G.DashLeft() < 3.f; }, 60 * 600); Shot("08-dash");
	Until([&] { return G.AreaIndex() == 1; }, 60 * 600); Until([&] { static float D = G.Run().Distance; return G.Run().Distance > D + 200.f; }); Shot("09-harbor");
	Until([&] { return G.AreaIndex() == 2; }, 60 * 600); Until([&] { static float D = G.Run().Distance; return G.Run().Distance > D + 240.f; }); Shot("10-alley");
	A.MistakeChance = 1.f; A.bChaseCoins = false;
	Until([&] { return G.State() == GameState::Crashed && G.StateSeconds() > 0.42f; }, 60 * 600); Shot("11-crash");
	Until([&] { return G.State() == GameState::Revive && G.StateSeconds() > 1.6f; }); Shot("12-revive");
	Tap(540.f, 960.f + 660.f); Until([&] { return G.State() == GameState::Results && G.StateSeconds() > 0.6f; }); Shot("13-results");
	return 0;
}
