// What persists between runs: save data, daily missions, ad pacing and the offers. The clock is passed in, so tests own time.
#pragma once
#include "InkTypes.h"

namespace InkRun
{
	struct MissionSave { std::string Id; int Target = 0; int Progress = 0; bool bDone = false; };

	struct SaveData
	{
		int BestDistance = 0;
		int Bank = 0;
		bool bSoundOn = true;
		std::string Outfit = "default";
		std::vector<std::string> Owned = { "default" };
		std::vector<float> RecentRunSeconds;
		int Sessions = 0;
		bool bStarterBought = false;
		bool bAdFree = false;
		int RewardedWatched = 0;
		long long LastInterstitialUnix = 0;
		std::vector<long long> InterstitialTimes;
		std::string MissionDay;
		std::vector<MissionSave> Missions;

		bool Owns(const std::string& Id) const;
		bool ShouldAssist(const Tuning& T) const;
		void RecordRun(float Seconds, const Tuning& T);

		/// One "key=value" per line. Unknown keys are skipped, so older and newer builds can read each other's saves.
		std::string ToText() const;
		static SaveData FromText(const std::string& Text);
	};

	struct MissionView { std::string Id, Text; int Target = 0, Progress = 0, Reward = 0; bool bDone = false; };
	struct MissionResult { int CoinsEarned = 0; std::vector<std::string> Cleared; };

	namespace Missions
	{
		/// FNV-1a, identical on every platform.
		uint32_t StableHash(const std::string& S);
		/// Three missions picked from the pool with a seed from the date, so every player gets the same three. Returns true if they changed.
		bool EnsureDay(SaveData& Save, const std::string& Day);
		std::vector<MissionView> View(const SaveData& Save);
		MissionResult ApplyRun(SaveData& Save, const RunStats& Run);
	}

	/// Interstitials only between runs, never in the first sessions, with a minimum gap and an hourly cap.
	namespace AdPacing
	{
		bool CanShowInterstitial(SaveData& Save, const Tuning& T, long long NowUnix);
		void RecordInterstitial(SaveData& Save, long long NowUnix);
	}

	/// Same prices for everyone; groups only decide which offer is shown.
	namespace Offers
	{
		constexpr int NewPlayerSessions = 3, AdWatcherThreshold = 10, StarterBundleCoins = 1500;
		inline bool ShowStarterBundle(const SaveData& S) { return S.Sessions <= NewPlayerSessions && !S.bStarterBought; }
		inline bool ShowAdFree(const SaveData& S) { return S.RewardedWatched >= AdWatcherThreshold && !S.bAdFree; }
		void GrantStarterBundle(SaveData& S);
		/// Buys with banked coins if not owned, then wears it. False if the player cannot afford it.
		bool BuyOrWear(SaveData& S, const std::string& OutfitId);
	}
}
