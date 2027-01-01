#include "Game/TorchFigure.h"
#include "Engine/SkeletalMesh.h"
#include "Game/TorchConvert.h"
#include "ReferenceSkeleton.h"

int32 UTorchFigure::Setup(USkeletalMesh* Mesh, const char* const* Names, int32 Count)
{
	SetSkinnedAssetAndUpdate(Mesh);
	Bones.Reset(); if (!Mesh) return Count;
	const FReferenceSkeleton& Skeleton = Mesh->GetRefSkeleton(); int32 Found = 0; TArray<FTransform> Whole;
	for (int32 i = 0; i < Skeleton.GetNum(); ++i)
	{
		FBone B; B.Parent = Skeleton.GetParentIndex(i); B.Local = Skeleton.GetRefBonePose()[i];
		Whole.Add(B.Parent == INDEX_NONE ? B.Local : B.Local * Whole[B.Parent]); B.Rest = Whole[i].GetRotation();
		const FString Name = Skeleton.GetBoneName(i).ToString();
		for (int32 j = 0; j < Count; ++j) if (Name == UTF8_TO_TCHAR(Names[j])) { B.Joint = j; Found++; }
		Bones.Add(B);
	}
	Posed.SetNum(Bones.Num());
	return Count - Found;
}

void UTorchFigure::Show(const Torch::Vec3& Where, const Torch::Quat* Turn, const Torch::Vec3* At, const float* Size)
{
	if (!IsVisible()) SetVisibility(true);
	if (BoneSpaceTransforms.Num() != Bones.Num()) return;
	const FVector Here = TorchToUnreal(Where);
	SetRelativeLocation(Here);
	for (int32 i = 0; i < Bones.Num(); ++i)
	{
		const FBone& B = Bones[i];
		if (B.Joint == INDEX_NONE) Posed[i] = B.Parent == INDEX_NONE ? B.Local : B.Local * Posed[B.Parent];
		else Posed[i] = FTransform((TorchToUnreal(Turn[B.Joint]) * B.Rest).GetNormalized(), TorchToUnreal(At[B.Joint]) - Here, FVector(Size ? Size[B.Joint] : 1.f));
		BoneSpaceTransforms[i] = B.Parent == INDEX_NONE ? Posed[i] : Posed[i].GetRelativeTransform(Posed[B.Parent]);
	}
	MarkRefreshTransformDirty();
}
