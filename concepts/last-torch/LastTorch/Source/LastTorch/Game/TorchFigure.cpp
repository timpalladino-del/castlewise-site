#include "Game/TorchFigure.h"
#include "Engine/SkeletalMesh.h"
#include "Game/TorchConvert.h"
#include "ReferenceSkeleton.h"

int32 UTorchFigure::Setup(USkeletalMesh* Mesh)
{
	SetSkinnedAssetAndUpdate(Mesh);
	Bones.Reset(); if (!Mesh) return Torch::JointCount;
	const FReferenceSkeleton& Skeleton = Mesh->GetRefSkeleton(); int32 Found = 0; TArray<FTransform> Whole;
	for (int32 i = 0; i < Skeleton.GetNum(); ++i)
	{
		FBone B; B.Parent = Skeleton.GetParentIndex(i); B.Local = Skeleton.GetRefBonePose()[i];
		Whole.Add(B.Parent == INDEX_NONE ? B.Local : B.Local * Whole[B.Parent]); B.Rest = Whole[i].GetRotation();
		const FString Name = Skeleton.GetBoneName(i).ToString();
		for (int32 j = 0; j < Torch::JointCount; ++j) if (Name == UTF8_TO_TCHAR(Torch::JointName[static_cast<size_t>(j)])) { B.Joint = j; Found++; }
		Bones.Add(B);
	}
	Posed.SetNum(Bones.Num());
	return Torch::JointCount - Found;
}

void UTorchFigure::Show(const Torch::Figure& F)
{
	if (IsVisible() != F.bVisible) SetVisibility(F.bVisible);
	if (!F.bVisible || BoneSpaceTransforms.Num() != Bones.Num()) return;
	const FVector Here = TorchToUnreal(F.Pos);
	SetRelativeLocation(Here);
	for (int32 i = 0; i < Bones.Num(); ++i)
	{
		const FBone& B = Bones[i];
		if (B.Joint == INDEX_NONE) Posed[i] = B.Parent == INDEX_NONE ? B.Local : B.Local * Posed[B.Parent];
		else { const size_t j = static_cast<size_t>(B.Joint); Posed[i] = FTransform((TorchToUnreal(F.Body.Turn[j]) * B.Rest).GetNormalized(), TorchToUnreal(F.Body.At[j]) - Here); }
		BoneSpaceTransforms[i] = B.Parent == INDEX_NONE ? Posed[i] : Posed[i].GetRelativeTransform(Posed[B.Parent]);
	}
	MarkRefreshTransformDirty();
}
