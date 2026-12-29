#pragma once
#include "CoreMinimal.h"
#include "Components/PrimitiveComponent.h"
#include "DsHull.generated.h"
class UBodySetup; class USkeletalMeshComponent;

UCLASS(Transient)
class NEXUSUE_API UDsHull : public UPrimitiveComponent
{
	GENERATED_BODY()
public:
	static int32 Known(const FString& Model);
	static int32 Put(AActor* A, USkeletalMeshComponent* Skin, const FString& Model, TArray<TObjectPtr<UPrimitiveComponent>>& Out);
	static void Check(UWorld* W);
	virtual UBodySetup* GetBodySetup() override { return Shape; }
	virtual FBoxSphereBounds CalcBounds(const FTransform& T) const override { return FBoxSphereBounds(Box).TransformBy(T); }
	UPROPERTY() TObjectPtr<UBodySetup> Shape; FBox Box = FBox(ForceInit);
};
