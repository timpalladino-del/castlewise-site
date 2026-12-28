#include "InkPatterns.h"

namespace InkRun
{
	// a coin arc over a jump: peak height at index Mid
	static std::function<float(int)> Arc(float Peak, float Mid)
	{
		return [Peak, Mid](int i) { const float t = (i - Mid) / Mid; return Peak * (1.f - t * t); };
	}

	static std::vector<Pattern> Build()
	{
		using K = ItemKind;
		std::vector<Pattern> P;
		auto Make = [&P](const char* Name, float Weight, float MinDistance, float Length) -> Pattern&
		{
			P.push_back(Pattern()); Pattern& N = P.back();
			N.Name = Name; N.Weight = Weight; N.MinDistance = MinDistance; N.Length = Length;
			return N;
		};

		Make("SingleObstacle", 2.2f, 0.f, 10.f).Add(K::Barrier, 1, 0.f).Coins(0, -2.f, 5);
		Make("TwoBlockedOneFree", 2.0f, 150.f, 12.f).Add(K::Wall, 0, 0.f).Add(K::Sign, 2, 1.f).Coins(1, -3.f, 6);
		Make("BarrierRowWithArc", 1.2f, 300.f, 12.f).Row(K::Barrier, 0.f).Coins(1, -5.f, 5, 2.5f, Arc(1.6f, 2.f));
		Make("SignRow", 0.8f, 400.f, 10.f).Row(K::Sign, 0.f).Coins(0, -4.f, 5);
		{
			Pattern& Z = Make("CoinZigzag", 0.8f, 0.f, 14.f);
			int Lane = 0;
			for (int i = 0; i < 8; ++i)
			{
				Z.Add(K::Coin, Lane, i * 1.6f);
				if (i % 3 == 2) Lane = Lane == 1 ? (i % 2 == 0 ? 0 : 2) : 1;
			}
		}
		Make("PowerUp", 0.5f, 200.f, 8.f).Add(K::Magnet, 2, 0.f, 0.6f).Coins(0, 0.f, 4);
		Make("GapAndTrain", 1.0f, 250.f, 12.f).Add(K::Gap, 1, 0.f).Add(K::Wall, 2, 0.f).Coins(0, -2.f, 5);
		Make("DoubleBarrierRows", 0.9f, 500.f, 16.f).Row(K::Barrier, 0.f).Row(K::Barrier, 8.f).Coins(1, 2.5f, 3);
		Make("SignsAndTrain", 0.9f, 400.f, 14.f).Add(K::Sign, 0, 0.f).Add(K::Sign, 1, 0.f).Add(K::Wall, 2, 0.f).Coins(0, 3.f, 4);
		Make("CoinRiver", 0.7f, 0.f, 12.f).Coins(0, 0.f, 6).Coins(1, 0.f, 6).Coins(2, 0.f, 6);
		Make("Gauntlet", 0.8f, 700.f, 16.f).Add(K::Wall, 0, 0.f).Add(K::Wall, 2, 0.f).Add(K::Barrier, 1, 4.f).Coins(1, 6.f, 4, 1.6f, Arc(1.4f, 1.5f));
		Make("GapRow", 0.8f, 350.f, 12.f).Add(K::Gap, 0, 0.f).Add(K::Gap, 1, 0.f).Coins(2, -2.f, 6);
		// a dash, then a wall of things to smash through: the one place the WHAM! pays off
		Make("DashRunway", 0.6f, 300.f, 44.f).Add(K::Dash, 1, 0.f, 0.6f).Row(K::Barrier, 14.f).Add(K::Sign, 1, 24.f).Add(K::Wall, 0, 32.f).Add(K::Wall, 2, 32.f).Coins(1, 16.f, 10, 2.2f);
		Make("DashSide", 0.4f, 600.f, 14.f).Add(K::Dash, 0, 0.f, 0.6f).Add(K::Wall, 1, 2.f).Coins(2, -2.f, 6);
		Make("MagnetArc", 0.5f, 450.f, 20.f).Add(K::Magnet, 1, 0.f, 0.6f).Coins(0, 6.f, 6, 1.8f).Coins(1, 6.f, 6, 1.8f, Arc(1.5f, 2.5f)).Coins(2, 6.f, 6, 1.8f);
		// trains on both sides, two barriers down the middle: jump, land, jump
		Make("TrainCorridor", 0.9f, 1000.f, 18.f).Add(K::Wall, 0, 0.f).Add(K::Wall, 2, 0.f).Add(K::Barrier, 1, 2.f).Add(K::Barrier, 1, 12.f).Coins(1, 5.f, 3, 1.8f, Arc(1.4f, 1.f));
		// every lane needs a different move
		Make("Stagger", 1.0f, 1400.f, 18.f).Add(K::Sign, 0, 0.f).Add(K::Barrier, 1, 4.f).Add(K::Sign, 2, 8.f).Add(K::Gap, 1, 12.f).Coins(0, 3.f, 4).Coins(2, 11.f, 4);
		return P;
	}

	const std::vector<Pattern>& DefaultPatterns()
	{
		static const std::vector<Pattern> P = Build();
		return P;
	}
}
