#pragma once
#include "CoreMinimal.h"

class UPhysicsAsset;
class USkeletalMeshComponent;

struct FDsLimb { FName Bone; bool bArms = false, bBox = false; FVector A = FVector::ZeroVector, B = FVector::ZeroVector, Half = FVector::ZeroVector; float R = 0; FTransform Box; };

namespace DsRagdoll
{

	UPhysicsAsset* Build(const FString& Chr, USkeletalMeshComponent* M, const FString& File = FString());

	void Limbs(const FString& Chr, USkeletalMeshComponent* M, TArray<FDsLimb>& Out);
	UPhysicsAsset* BuildProp(const FString& Prop, USkeletalMeshComponent* M, const FString& File = FString());
}
