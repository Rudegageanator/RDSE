#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DsSouls.generated.h"
class UProceduralMeshComponent; class ADsPlayer;

UCLASS()
class NEXUSUE_API ADsSouls : public AActor
{
	GENERATED_BODY()
public:
	ADsSouls(); static void Fly(ADsPlayer* To, const FVector& From); virtual void Tick(float Dt) override;
private:
	TWeakObjectPtr<ADsPlayer> Who; FVector Src; float T = 0; bool bLeft = false; bool bMade = false; UPROPERTY() TObjectPtr<UProceduralMeshComponent> M; UPROPERTY() TObjectPtr<class UPointLightComponent> L;
};
