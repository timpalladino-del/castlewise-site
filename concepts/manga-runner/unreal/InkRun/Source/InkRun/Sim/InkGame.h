// The whole game as one deterministic object: feed it real seconds and swipes, read back what to draw and what happened.
#pragma once
#include <algorithm>
#include "InkAnim.h"
#include "InkMeta.h"
#include "InkPatterns.h"
#include "InkStory.h"
#include <array>
#include <functional>

namespace InkRun
{
	/// Something on the track. Pooled by the renderer through its Id.
	struct Item
	{
		uint32_t Id = 0;
		ItemKind Kind = ItemKind::Coin;
		int Lane = 1;
		Vec3 Pos;
		bool bVisible = true;
		bool bTouching = false;         // the hero is inside its trigger: hits fire on entry, as in the original
		bool bPassed = false;
		bool bCollected = false;
		float Pop = -1.f;               // seconds since collected, -1 before
		float SpinDegrees = 0.f;
		float Scale = 1.f;
		// a smashed obstacle is knocked out of the way and tumbles for a moment
		bool bSmashed = false;
		Vec3 Fly; float Tumble = 0.f, SmashAge = 0.f;
		/// Trams drive towards the hero: how much further ahead one is drawn. It is nothing by the time it arrives, so dodging stays exact.
		float DriveOffset() const { if (Kind != ItemKind::Wall || bSmashed) return 0.f; const float Far = 1.f - Clamp01(Pos.z / 40.f); return 10.5f * (1.f - Far * Far); }
	};

	/// A character ready to draw: every joint in world space.
	struct Figure { bool bVisible = true; BodyPose Body; Vec3 Pos; };

	struct CameraView
	{
		Vec3 Pos, LookAt{ 0.f, 0.f, 1.f }; float Roll = 0.f;   // roll in degrees
		float VerticalFov = 60.f;                              // on a 9:16 screen
		/// Tangent of half the view's width. Taller phones keep the 9:16 width, so the outer lanes are never cut off.
		float HalfWidthTan(float Aspect) const { return std::tan(VerticalFov * 3.14159265f / 360.f) * std::max(Aspect, 9.f / 16.f); }
		/// Which way right, up and ahead are on the screen.
		void Axes(Vec3& Right, Vec3& Up, Vec3& Ahead) const;
	};

	enum class EventType : uint8_t { State, Word, Sound, Chapter, NearRecord, Burst, Analytics, SaveNeeded };
	struct Event { EventType Type; std::string Text; Vec3 Pos; float Value = 1.f; };

	struct RunResult { bool bRecord = false; std::vector<std::string> MissionsCleared; int MissionCoins = 0; };

	/// The game only talks to this. Without one it uses built-in stand-ins that reward after a short pause.
	class IAdService
	{
	public:
		virtual ~IAdService() = default;
		virtual bool IsRewardedReady() const = 0;
		virtual bool IsInterstitialReady() const = 0;
		virtual void ShowRewarded(const std::string& Placement, std::function<void(bool)> Done) = 0;
		virtual void ShowInterstitial() = 0;
	};

	class Game
	{
	public:
		Game();
		Tuning T;
		SaveData Save;
		/// Wall clock, set by the host. Defaults keep tests deterministic.
		std::function<long long()> NowUnix = [] { return 0LL; };
		std::function<std::string()> Today = [] { return std::string("2026-01-01"); };
		IAdService* Ads = nullptr;

		void Boot(uint64_t Seed);

		// input
		void OnSwipe(Swipe S);
		void StartRun();
		void Pause();
		void Resume();
		void RequestRevive();
		void GiveUp();
		void RequestDoubleCoins();
		void BackToStart();
		void ToggleSound();
		void BuyStarterBundle();
		bool BuyOrWear(const std::string& OutfitId);

		void Tick(float RealSeconds);

		// what happened since the last call
		std::vector<Event> TakeEvents() { std::vector<Event> E; E.swap(Events); return E; }

		// state
		GameState State() const { return Current; }
		const RunStats& Run() const { return Stats; }
		float Speed() const { return SpeedNow; }
		float DashLeft() const { return DashTime; }
		float MagnetLeft() const { return MagnetTime; }
		float InvulnerableLeft() const { return SafeTime; }
		bool IsDashing() const { return DashTime > 0.f; }
		bool IsInvulnerable() const { return SafeTime > 0.f || IsDashing(); }
		int Lane() const { return LaneIndex; }
		bool IsAirborne() const { return JumpT >= 0.f; }
		bool IsSliding() const { return SlideT >= 0.f; }
		float Height() const { return HeroY; }
		Vec3 HeroPos() const { return { LaneX, HeroY, 0.f }; }
		int AreaIndex() const { return AreaNow; }
		const Area& CurrentArea() const { return Story::Areas[static_cast<size_t>(AreaNow)]; }
		Colour Accent() const { return AccentNow; }
		ItemKind LastCrashKind() const { return CrashKind; }
		const RunResult& Result() const { return LastResult; }
		bool IsHaulDoubled() const { return bHaulDoubled; }
		bool IsAdPlaying() const { return bAdPending; }
		bool CanDoubleCoins() const { return Current == GameState::Results && Stats.Coins > 0 && !bHaulDoubled && !bAdPending && RewardedReady(); }
		float ReviveSecondsLeft() const { return ReviveLeft; }
		float StateSeconds() const { return StateClock; }              // real seconds in the current state
		float TimeScale() const { return Scale; }

		// what to draw
		const std::vector<Item>& Items() const { return Live; }
		const Figure& Hero() const { return HeroFigure; }
		const Figure& Crew() const { return CrewFigure; }
		const BodyAnimator& HeroMotion() const { return HeroAnim; }     // footfalls and push-offs, for dust
		const BodyAnimator& CrewMotion() const { return CrewAnim; }
		float DashBlend() const { return Sprint; }                      // 0..1, eased in and out of the power sprint
		/// The light of this moment, eased from the last chapter's to this one's.
		Mood Light() const { return Lerp(Story::Moods[static_cast<size_t>(LastAreaIndex())], Story::Moods[static_cast<size_t>(AreaIndex())], Smooth01(FadeT)); }
		int LastAreaIndex() const { return AreaBefore; }
		const CameraView& Camera() const { return View; }

		const std::vector<Pattern>* Patterns = &DefaultPatterns();

	private:
		// flow
		void SetState(GameState S);
		void Step(float Dt);
		void Crash(Item& O);
		void AfterCrash();
		void Revive();
		void EndRun();
		void MaybeInterstitial();
		bool RewardedReady() const { return Ads ? Ads->IsRewardedReady() : true; }
		void ShowRewarded(const std::string& Placement, std::function<void(bool)> Done);
		// world
		void ResetTrack();
		void SpawnPattern(const Pattern& P, float Z);
		void FillTrack();
		const Pattern* Pick(float Distance);
		Item& Spawn(ItemKind Kind, int Lane, float Z, float Height);
		void TouchItems();
		void PassItems();
		bool Overlaps(const Item& I) const;
		bool IsSafe(const Item& I) const;
		void Collect(Item& I);
		void StartArea(int Index, bool bInstant);
		// figures and camera
		void AnimateHero(float Dt, float RealDt);
		void AnimateCrew(float Dt, float RealDt);
		void AnimateCamera(float Dt, float RealDt);
		void ResetFigures();
		void Knock(Item& I);
		// events
		void Emit(EventType Type, const std::string& Text, Vec3 Pos = {}, float Value = 1.f) { Events.push_back({ Type, Text, Pos, Value }); }
		void Sound(const char* Id, float Volume = 1.f) { if (Save.bSoundOn) Emit(EventType::Sound, Id, {}, Volume); }
		void Word(const std::string& Text, Vec3 Pos, float Size);

		GameState Current = GameState::Idle;
		float Scale = 1.f, StateClock = 0.f, RunClock = 0.f;
		RunStats Stats;
		RunResult LastResult;
		std::vector<Event> Events;
		Random Rng{ 1 };

		float SpeedNow = 0.f, DashTime = 0.f, MagnetTime = 0.f, SafeTime = 0.f;
		int RevivesUsed = 0;
		ItemKind CrashKind = ItemKind::Barrier;
		bool bNearRecordShown = false, bHaulDoubled = false, bAdPending = false;
		float FakeAdTimer = -1.f; std::function<void(bool)> FakeAdDone;
		float ReviveLeft = 0.f, CloseCallReadyAt = 0.f;

		int LaneIndex = 1;
		Glide LaneMove; float LaneX = 0.f, JumpT = -1.f, SlideT = -1.f, HeroY = 0.f;

		std::vector<Item> Live;
		uint32_t NextId = 1;
		float UntilNextPattern = 0.f;

		int AreaNow = 0, AreaBefore = 0;
		Glide Fallen;                                                  // 0..1: how far the camera has backed off after a crash
		float FadeT = 1.f;
		Colour AccentNow, AccentFrom;

		BodyAnimator HeroAnim, CrewAnim;
		Figure HeroFigure, CrewFigure;
		float Sprint = 0.f, AnimClock = 0.f, CrashT = 0.f, Knockback = 0.f, OnStage = 1.f;   // OnStage: 1 facing the camera on the title page, 0 running away from it
		bool bFlip = false;
		float CrewDist = 3.f, CrewSince = 0.f; Glide CrewMove, CrewSide;
		CameraView View; float CamX = 0.f, CamY = 0.f, CamRoll = 0.f, CamFov = 60.f, Shake = 0.f;
	};
}
