#include "InkMeta.h"
#include "InkStory.h"
#include <algorithm>
#include <cstdlib>

namespace InkRun
{
	bool SaveData::Owns(const std::string& Id) const { return std::find(Owned.begin(), Owned.end(), Id) != Owned.end(); }

	bool SaveData::ShouldAssist(const Tuning& T) const
	{
		const size_t N = static_cast<size_t>(T.AssistAfterQuickRuns);
		if (RecentRunSeconds.size() < N) return false;
		for (size_t i = RecentRunSeconds.size() - N; i < RecentRunSeconds.size(); ++i) if (RecentRunSeconds[i] >= T.QuickRunSeconds) return false;
		return true;
	}

	void SaveData::RecordRun(float Seconds, const Tuning& T)
	{
		if (Seconds > T.AssistClearsAfterSeconds) RecentRunSeconds.clear();
		RecentRunSeconds.push_back(Seconds);
		while (RecentRunSeconds.size() > 5) RecentRunSeconds.erase(RecentRunSeconds.begin());
	}

	// ---- text form ----

	static std::vector<std::string> Split(const std::string& S, char Sep)
	{
		std::vector<std::string> Out; std::string Cur;
		for (char c : S) { if (c == Sep) { Out.push_back(Cur); Cur.clear(); } else Cur += c; }
		if (!Cur.empty() || !Out.empty()) Out.push_back(Cur);
		return Out;
	}

	std::string SaveData::ToText() const
	{
		std::string S;
		auto Put = [&S](const char* K, const std::string& V) { S += K; S += '='; S += V; S += '\n'; };
		auto Int = [&Put](const char* K, long long V) { Put(K, std::to_string(V)); };
		Int("best", BestDistance); Int("bank", Bank); Int("sound", bSoundOn); Put("outfit", Outfit);
		std::string L; for (const auto& O : Owned) { if (!L.empty()) L += ','; L += O; } Put("owned", L);
		L.clear(); for (float F : RecentRunSeconds) { if (!L.empty()) L += ','; L += std::to_string(static_cast<int>(F * 1000.f)); } Put("recentMs", L);
		Int("sessions", Sessions); Int("starter", bStarterBought); Int("adfree", bAdFree); Int("rewarded", RewardedWatched); Int("lastInterstitial", LastInterstitialUnix);
		L.clear(); for (long long T : InterstitialTimes) { if (!L.empty()) L += ','; L += std::to_string(T); } Put("interstitials", L);
		Put("missionDay", MissionDay);
		for (const auto& M : Missions) Put("mission", M.Id + "," + std::to_string(M.Target) + "," + std::to_string(M.Progress) + "," + (M.bDone ? "1" : "0"));
		return S;
	}

	SaveData SaveData::FromText(const std::string& Text)
	{
		SaveData D;
		auto Num = [](const std::string& V) { return std::strtoll(V.c_str(), nullptr, 10); };
		auto Small = [&Num](const std::string& V) { const long long N = Num(V); return static_cast<int>(N < 0 ? 0 : (N > 2000000000LL ? 2000000000LL : N)); };
		for (const std::string& Line : Split(Text, '\n'))
		{
			const size_t Eq = Line.find('='); if (Eq == std::string::npos) continue;
			const std::string K = Line.substr(0, Eq), V = Line.substr(Eq + 1);
			if (K == "best") D.BestDistance = Small(V);
			else if (K == "bank") D.Bank = Small(V);
			else if (K == "sound") D.bSoundOn = V != "0";
			else if (K == "outfit") D.Outfit = V;
			else if (K == "owned") D.Owned = Split(V, ',');
			else if (K == "recentMs") { for (const auto& P : Split(V, ',')) if (!P.empty()) D.RecentRunSeconds.push_back(static_cast<float>(Num(P)) / 1000.f); }
			else if (K == "sessions") D.Sessions = Small(V);
			else if (K == "starter") D.bStarterBought = V == "1";
			else if (K == "adfree") D.bAdFree = V == "1";
			else if (K == "rewarded") D.RewardedWatched = Small(V);
			else if (K == "lastInterstitial") D.LastInterstitialUnix = Num(V);
			else if (K == "interstitials") { for (const auto& P : Split(V, ',')) if (!P.empty()) D.InterstitialTimes.push_back(Num(P)); }
			else if (K == "missionDay") D.MissionDay = V;
			else if (K == "mission")
			{
				const auto P = Split(V, ',');
				if (P.size() == 4) { MissionSave M; M.Id = P[0]; M.Target = Small(P[1]); M.Progress = Small(P[2]); M.bDone = P[3] == "1"; D.Missions.push_back(M); }
			}
		}
		if (!D.Owns("default")) D.Owned.push_back("default");
		if (!Story::FindOutfit(D.Outfit) || !D.Owns(D.Outfit)) D.Outfit = "default";
		return D;
	}

	// ---- missions ----

	namespace Missions
	{
		struct Def { const char* Id; const char* Before; const char* After; int Targets[2]; int TargetCount; int Reward; int (*Stat)(const RunStats&); };

		static const Def Pool[] = {
			{ "jump",   "Jump ",    " times",                 { 30, 50 },     2, 100, [](const RunStats& R) { return R.Jumps; } },
			{ "coins",  "Collect ", " coins",                 { 150, 300 },   2, 150, [](const RunStats& R) { return R.Coins; } },
			{ "slide",  "Slide ",   " times",                 { 20, 40 },     2, 100, [](const RunStats& R) { return R.Slides; } },
			{ "dist",   "Run ",     "m in total",             { 2000, 4000 }, 2, 150, [](const RunStats& R) { return static_cast<int>(R.Distance); } },
			{ "harbor", "Reach The Harbor in one run", nullptr, { 1, 1 },     1, 200, [](const RunStats& R) { return R.bReachedHarbor ? 1 : 0; } },
			{ "smash",  "Smash ",   " obstacles with a dash", { 3, 6 },       2, 150, [](const RunStats& R) { return R.Smashes; } },
			{ "revive", "Keep running after a crash", nullptr, { 1, 1 },      1, 100, [](const RunStats& R) { return R.Revives; } },
			{ "close",  "Clear ",   " obstacles up close",    { 15, 30 },     2, 120, [](const RunStats& R) { return R.CloseCalls; } },
		};
		constexpr int PoolSize = static_cast<int>(sizeof(Pool) / sizeof(Pool[0]));

		static const Def* Find(const std::string& Id) { for (const Def& D : Pool) if (Id == D.Id) return &D; return nullptr; }
		static std::string TextFor(const Def& D, int Target) { return D.After ? std::string(D.Before) + Thousands(Target) + D.After : std::string(D.Before); }

		uint32_t StableHash(const std::string& S)
		{
			uint32_t H = 2166136261u;
			for (char c : S) { H ^= static_cast<uint8_t>(c); H *= 16777619u; }
			return H;
		}

		bool EnsureDay(SaveData& Save, const std::string& Day)
		{
			if (Save.MissionDay == Day && Save.Missions.size() == 3) return false;
			Random Rng(StableHash(Day));
			std::vector<int> Chosen;
			while (Chosen.size() < 3) { const int i = Rng.Index(PoolSize); if (std::find(Chosen.begin(), Chosen.end(), i) == Chosen.end()) Chosen.push_back(i); }
			Save.MissionDay = Day; Save.Missions.clear();
			for (int i : Chosen) { MissionSave M; M.Id = Pool[i].Id; M.Target = Pool[i].Targets[Rng.Index(Pool[i].TargetCount)]; Save.Missions.push_back(M); }
			return true;
		}

		std::vector<MissionView> View(const SaveData& Save)
		{
			std::vector<MissionView> Out;
			for (const MissionSave& M : Save.Missions)
			{
				const Def* D = Find(M.Id); if (!D) continue;
				MissionView V; V.Id = M.Id; V.Text = TextFor(*D, M.Target); V.Target = M.Target; V.Progress = M.Progress; V.Reward = D->Reward; V.bDone = M.bDone;
				Out.push_back(V);
			}
			return Out;
		}

		MissionResult ApplyRun(SaveData& Save, const RunStats& Run)
		{
			MissionResult R;
			for (MissionSave& M : Save.Missions)
			{
				if (M.bDone) continue;
				const Def* D = Find(M.Id); if (!D) continue;
				M.Progress = std::min(M.Target, M.Progress + D->Stat(Run));
				if (M.Progress >= M.Target) { M.bDone = true; R.CoinsEarned += D->Reward; R.Cleared.push_back(TextFor(*D, M.Target)); }
			}
			return R;
		}
	}

	// ---- ads and offers ----

	namespace AdPacing
	{
		bool CanShowInterstitial(SaveData& S, const Tuning& T, long long Now)
		{
			if (S.bAdFree) return false;
			if (S.Sessions <= T.NoInterstitialsForFirstSessions) return false;
			if (static_cast<float>(Now - S.LastInterstitialUnix) < T.MinSecondsBetweenInterstitials) return false;
			auto& V = S.InterstitialTimes;
			V.erase(std::remove_if(V.begin(), V.end(), [Now](long long t) { return Now - t > 3600; }), V.end());
			return static_cast<int>(V.size()) < T.MaxInterstitialsPerHour;
		}
		void RecordInterstitial(SaveData& S, long long Now) { S.LastInterstitialUnix = Now; S.InterstitialTimes.push_back(Now); }
	}

	namespace Offers
	{
		void GrantStarterBundle(SaveData& S)
		{
			if (S.bStarterBought) return;
			S.bStarterBought = true; S.Bank += StarterBundleCoins;
			if (!S.Owns("delivery")) S.Owned.push_back("delivery");
		}
		bool BuyOrWear(SaveData& S, const std::string& Id)
		{
			const Outfit* O = Story::FindOutfit(Id); if (!O) return false;
			if (!S.Owns(Id))
			{
				if (S.Bank < O->Price) return false;
				S.Bank -= O->Price; S.Owned.push_back(Id);
			}
			S.Outfit = Id;
			return true;
		}
	}
}
