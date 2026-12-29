#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "DsSway.generated.h"
class UAnimSequence;

struct FDsSwayKit
{
	struct FTrack { FName Bone; TArray<FQuat> Q; TArray<FVector> P; };
	struct FClip { FString Name; int32 N = 0; float Fps = 15; TArray<FTrack> T; float Len() const { return FMath::Max(N - 1, 1) / Fps; } };
	struct FStep { int32 Clip = -1; FTransform At; FVector Half = FVector::ZeroVector; bool bIn = false; };
	struct FPlace { FVector Of; FString Clip; FTransform At; FVector Half; };
	TArray<FClip> Clips; TArray<FPlace> Places;
};

UCLASS(Transient)
class NEXUSUE_API UDsSwayAnim : public UAnimInstance
{
	GENERATED_BODY()
public:
	static bool Put(USkeletalMeshComponent* K, const FString& Model, const FVector& P, UAnimSequence* Idle);
	virtual void NativeUpdateAnimation(float Dt) override;
	UPROPERTY() TObjectPtr<UAnimSequence> Rest; TSharedPtr<FDsSwayKit> Kit; TArray<FDsSwayKit::FStep> Steps; TArray<float> On; float Now = 0;
protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
};
