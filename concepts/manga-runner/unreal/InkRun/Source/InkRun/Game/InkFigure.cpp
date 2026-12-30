#include "Game/InkFigure.h"
#include "Engine/SkeletalMesh.h"
#include "Game/InkConvert.h"
#include "ReferenceSkeleton.h"

int32 UInkFigure::Setup(USkeletalMesh* Mesh)
{
	SetSkinnedAssetAndUpdate(Mesh);
	Bones.Reset(); if (!Mesh) return InkRun::JointCount;
	const FReferenceSkeleton& Skeleton = Mesh->GetRefSkeleton(); int32 Found = 0; TArray<FTransform> Whole;
	for (int32 i = 0; i < Skeleton.GetNum(); ++i)
	{
		FBone B; B.Parent = Skeleton.GetParentIndex(i); B.Local = Skeleton.GetRefBonePose()[i];
		Whole.Add(B.Parent == INDEX_NONE ? B.Local : B.Local * Whole[B.Parent]); B.Rest = Whole[i].GetRotation();
		const FString Name = Skeleton.GetBoneName(i).ToString();
		for (int32 j = 0; j < InkRun::JointCount; ++j) if (Name == UTF8_TO_TCHAR(InkRun::JointName[static_cast<size_t>(j)])) { B.Joint = j; Found++; }
		Bones.Add(B);
	}
	Posed.SetNum(Bones.Num());
	return InkRun::JointCount - Found;
}

void UInkFigure::Show(const InkRun::Figure& F)
{
	if (IsVisible() != F.bVisible) SetVisibility(F.bVisible);
	if (!F.bVisible || BoneSpaceTransforms.Num() != Bones.Num()) return;
	const FVector Here = InkToUnreal(F.Pos);
	SetRelativeLocation(Here);
	for (int32 i = 0; i < Bones.Num(); ++i)
	{
		const FBone& B = Bones[i];
		if (B.Joint == INDEX_NONE) Posed[i] = B.Parent == INDEX_NONE ? B.Local : B.Local * Posed[B.Parent];
		else { const size_t j = static_cast<size_t>(B.Joint); Posed[i] = FTransform((InkToUnreal(F.Body.Turn[j]) * B.Rest).GetNormalized(), InkToUnreal(F.Body.At[j]) - Here); }
		BoneSpaceTransforms[i] = B.Parent == INDEX_NONE ? Posed[i] : Posed[i].GetRelativeTransform(Posed[B.Parent]);
	}
	MarkRefreshTransformDirty();
}
