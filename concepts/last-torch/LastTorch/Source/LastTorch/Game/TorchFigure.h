#pragma once
#include "CoreMinimal.h"
#include "Components/PoseableMeshComponent.h"
#include "Sim/TorchGame.h"
#include "TorchFigure.generated.h"

/// A character whose bones follow the joints the game core works out.
UCLASS()
class UTorchFigure : public UPoseableMeshComponent
{
	GENERATED_BODY()
public:
	/// Takes the mesh and matches its bones to the core's joints by name. Returns how many joints have no bone.
	int32 Setup(USkeletalMesh* Mesh, const char* const* Names, int32 Count);
	/// Joints in world metres, in the order of the names. Size may be null. The component itself stands at Where.
	void Show(const Torch::Vec3& Where, const Torch::Quat* Turn, const Torch::Vec3* At, const float* Size = nullptr);

private:
	struct FBone { int32 Parent = INDEX_NONE; int32 Joint = INDEX_NONE; FTransform Local; FQuat Rest; };
	TArray<FBone> Bones;
	TArray<FTransform> Posed;
};
