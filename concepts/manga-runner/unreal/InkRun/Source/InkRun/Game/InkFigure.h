#pragma once
#include "CoreMinimal.h"
#include "Components/PoseableMeshComponent.h"
#include "Sim/InkGame.h"
#include "InkFigure.generated.h"

/// A character whose bones follow the joints the game core works out.
UCLASS()
class UInkFigure : public UPoseableMeshComponent
{
	GENERATED_BODY()
public:
	/// Takes the mesh and matches its bones to the core's joints by name. Returns how many joints have no bone.
	int32 Setup(USkeletalMesh* Mesh);
	void Show(const InkRun::Figure& F);

private:
	struct FBone { int32 Parent = INDEX_NONE; int32 Joint = INDEX_NONE; FTransform Local; FQuat Rest; };
	TArray<FBone> Bones;
	TArray<FTransform> Posed;
};
