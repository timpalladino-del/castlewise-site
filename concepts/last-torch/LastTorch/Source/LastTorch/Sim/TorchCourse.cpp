#include "TorchCourse.h"

namespace Torch
{
#include "TorchCourse.inl"

	namespace Course
	{
		struct Table { const float (*P)[4]; int N; };
		static Table Of(Road R)
		{
			switch (R)
			{
			case Road::Ocean: return { OceanPath, static_cast<int>(sizeof(OceanPath) / sizeof(OceanPath[0])) };
			case Road::Underworld: return { UnderworldPath, static_cast<int>(sizeof(UnderworldPath) / sizeof(UnderworldPath[0])) };
			case Road::Causeway: return { CausewayPath, static_cast<int>(sizeof(CausewayPath) / sizeof(CausewayPath[0])) };
			case Road::Harbour: return { HarbourPath, static_cast<int>(sizeof(HarbourPath) / sizeof(HarbourPath[0])) };
			default: return { CliffsPath, static_cast<int>(sizeof(CliffsPath) / sizeof(CliffsPath[0])) };
			}
		}
		constexpr float Step = 2.f;

		float Length(Road R) { return static_cast<float>(Of(R).N - 1) * Step; }
		float StartOf(Road R) { return R == Road::Cliffs ? 0.f : R == Road::Harbour ? HarbourAt : R == Road::Causeway ? MergeAt : ForkAt; }

		Spot On(Road R, float Along)
		{
			const Table T = Of(R); const float F = Along / Step; const int i = static_cast<int>(Clamp(std::floor(F), 0.f, static_cast<float>(T.N - 2))); const float K = F - static_cast<float>(i);
			const float *A = T.P[i], *B = T.P[i + 1]; Spot S; S.Pos = Vec3(A[0], A[1], A[2]) + Vec3(B[0] - A[0], B[1] - A[1], B[2] - A[2]) * K;      // not clamped: carries on straight past either end
			S.Heading = Lerp(A[3], B[3], K); S.Ahead = Vec3(std::sin(S.Heading), 0.f, std::cos(S.Heading)); S.Right = Vec3(S.Ahead.z, 0.f, -S.Ahead.x); return S;
		}

		Road At(float S, Road Branch) { return S < ForkAt ? Road::Cliffs : S < MergeAt ? Branch : S < HarbourAt - 100.f ? Road::Causeway : Road::Harbour; }
		Spot Where(float S, Road Branch) { const Road R = At(S, Branch); return On(R, S - StartOf(R)); }
	}
}
