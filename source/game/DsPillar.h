#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DsPillar.generated.h"
class ADsFighter; class UAnimSequence; class UPrimitiveComponent; class USkeletalMeshComponent; class UStaticMeshComponent;

UCLASS()
class NEXUSUE_API UDsPillars : public UWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual bool DoesSupportWorldType(const EWorldType::Type T) const override { return T == EWorldType::Game || T == EWorldType::PIE; }
	virtual void OnWorldBeginPlay(UWorld& W) override;
	virtual void Deinitialize() override;
	  void Tell() const; void Knock(int32 I);
	  void Anew();
private:
	struct FPillar
	{
		FString Piece, Key, Clip, Fx; FVector At = FVector::ZeroVector; bool bBosses = false, bGone = false; FTransform Fall, Dust;   ECollisionEnabled::Type Solid = ECollisionEnabled::NoCollision; bool bShade = true;
		TWeakObjectPtr<UStaticMeshComponent> Still; TWeakObjectPtr<USkeletalMeshComponent> Fallen; TWeakObjectPtr<UAnimSequence> Seq; TArray<TWeakObjectPtr<UPrimitiveComponent>> Body; TArray<TWeakObjectPtr<UStaticMeshComponent>> Twins;
	};

	struct FBlow { uint64 Frame = 0; TArray<TPair<FVector, FVector>> Was, Is; };
	void Scan(class ULevel* L); void Sweep(ADsFighter* By, const FVector& A, const FVector& B, float R); void Break(FPillar& P, const ADsFighter* By);
	TArray<FPillar> All; TArray<TPair<FString, float>> Sounds; TMap<TWeakObjectPtr<ADsFighter>, FBlow> Blows; FDelegateHandle Added, Swung;
	UPROPERTY() TArray<TObjectPtr<UObject>> Keep;
};
