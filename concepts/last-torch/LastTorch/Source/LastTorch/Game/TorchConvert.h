// The game core uses metres with x right, y up, z ahead. Unreal uses centimetres with X ahead, Y right, Z up.
#pragma once
#include "CoreMinimal.h"
#include "Sim/TorchAnim.h"

inline FVector TorchToUnreal(const Torch::Vec3& V) { return FVector(V.z, V.x, V.y) * 100.0; }
inline FVector TorchToUnrealDirection(const Torch::Vec3& V) { return FVector(V.z, V.x, V.y); }
/// The axes are only renamed in a circle, so a turn keeps its handedness.
inline FQuat TorchToUnreal(const Torch::Quat& Q) { return FQuat(Q.z, Q.x, Q.y, Q.w); }

inline FColor TorchToColor(const Torch::Colour& C) { return FColor(FMath::RoundToInt(FMath::Clamp(C.r, 0.f, 1.f) * 255.f), FMath::RoundToInt(FMath::Clamp(C.g, 0.f, 1.f) * 255.f), FMath::RoundToInt(FMath::Clamp(C.b, 0.f, 1.f) * 255.f), FMath::RoundToInt(FMath::Clamp(C.a, 0.f, 1.f) * 255.f)); }
inline FLinearColor TorchToLinear(const Torch::Colour& C) { FLinearColor L = FLinearColor::FromSRGBColor(TorchToColor(C)); L.A = C.a; return L; }
inline FString TorchToString(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); }
