// The game core uses metres with x right, y up, z ahead. Unreal uses centimetres with X ahead, Y right, Z up.
#pragma once
#include "CoreMinimal.h"
#include "Sim/InkTypes.h"

inline FVector InkToUnreal(const InkRun::Vec3& V) { return FVector(V.z, V.x, V.y) * 100.0; }
inline FVector InkToUnrealScale(const InkRun::Vec3& V) { return FVector(V.z, V.x, V.y); }

/// Degrees about the core's x, y and z axes, applied z first, then x, then y.
inline FQuat InkToUnrealRotation(float Pitch, float Yaw, float Roll)
{
	const FQuat X(FVector::RightVector, FMath::DegreesToRadians(Pitch)), Y(FVector::UpVector, FMath::DegreesToRadians(Yaw)), Z(FVector::ForwardVector, FMath::DegreesToRadians(Roll));
	return Y * X * Z;
}

inline FColor InkToColor(const InkRun::Colour& C) { return FColor(FMath::RoundToInt(FMath::Clamp(C.r, 0.f, 1.f) * 255.f), FMath::RoundToInt(FMath::Clamp(C.g, 0.f, 1.f) * 255.f), FMath::RoundToInt(FMath::Clamp(C.b, 0.f, 1.f) * 255.f), FMath::RoundToInt(FMath::Clamp(C.a, 0.f, 1.f) * 255.f)); }
inline FLinearColor InkToLinear(const InkRun::Colour& C) { FLinearColor L = FLinearColor::FromSRGBColor(InkToColor(C)); L.A = C.a; return L; }
inline FString InkToString(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); }
