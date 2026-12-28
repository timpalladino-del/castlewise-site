#include "InkTypes.h"

namespace InkRun
{
	const char* KindName(ItemKind k)
	{
		switch (k)
		{
		case ItemKind::Barrier: return "Barrier";
		case ItemKind::Sign: return "Sign";
		case ItemKind::Wall: return "Wall";
		case ItemKind::Gap: return "Gap";
		case ItemKind::Coin: return "Coin";
		case ItemKind::Magnet: return "Magnet";
		case ItemKind::Dash: return "Dash";
		case ItemKind::TrackPiece: return "TrackPiece";
		}
		return "?";
	}

	float Tuning::SpeedAt(float Distance, bool bAssist, bool bDashing) const
	{
		const float Ramp = 1.f - std::exp(-Distance / RampDistance);
		const float S = (BaseSpeed + MaxSpeedBonus * Ramp) * (bAssist ? AssistSpeedMultiplier : 1.f);
		return bDashing ? S * DashMultiplier : S;
	}

	float Tuning::PatternGapAt(float Distance, bool bAssist) const
	{
		const float Ramp = 1.f - std::exp(-Distance / RampDistance);
		const float G = Lerp(PatternGapStart, PatternGapMin, Ramp);
		return bAssist ? G * AssistGapMultiplier : G;
	}

	std::string Thousands(long long n)
	{
		std::string S = std::to_string(n < 0 ? -n : n);
		for (int i = static_cast<int>(S.size()) - 3; i > 0; i -= 3) S.insert(static_cast<size_t>(i), ",");
		return n < 0 ? "-" + S : S;
	}
}
