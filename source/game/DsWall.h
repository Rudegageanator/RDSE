#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DsWall.generated.h"
class UDsQuad;

UCLASS()
class NEXUSUE_API ADsSpark : public AActor
{
	GENERATED_BODY()
public:
	ADsSpark(); virtual void Tick(float Dt) override;

	static void Warm(UWorld* W);
	static void At(UWorld* W, const FVector& P, const FVector& Off, const FVector& Along, const FString& On, bool bFull);
private:
	struct FBit { UDsQuad* Q; FVector P, V; float T, Max, W; uint8 Kind; FLinearColor C; };
	TArray<FBit> Bits; UPROPERTY() TArray<TObjectPtr<UDsQuad>> Keep; UPROPERTY() TObjectPtr<class UPointLightComponent> Lamp; float Age = 0, Bright = 0;
	void Add(uint8 Kind, const FVector& P, const FVector& V, float Max, float W, const FLinearColor& C);
};
