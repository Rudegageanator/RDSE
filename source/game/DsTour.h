#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DsTour.generated.h"
class ACameraActor;

UCLASS()
class NEXUSUE_API ADsTour : public AActor
{
	GENERATED_BODY()
public:
	ADsTour(); virtual void Tick(float Dt) override; static void Maybe(UWorld* W);
private:
	void One(const TArray<FString>& A); UPROPERTY() TObjectPtr<ACameraActor> Cam; UPROPERTY() TObjectPtr<class UPointLightComponent> Lamp; float Wait = 0, LogT = 0; FKey Held; float HeldFor = 0; int32 Watch = 0; FString Swing; int32 SwingN = 0; float SwingT = 0;   FVector GoTo = FVector::ZeroVector; float GoFor = 0;
};
