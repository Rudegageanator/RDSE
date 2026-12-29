#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DsSlime.generated.h"

UCLASS()
class ADsSlime : public AActor
{
	GENERATED_BODY()
public:
	ADsSlime(); virtual void Tick(float Dt) override;

	static void Here(class ADsFighter* F);
private:
	struct FDab { FVector2D P; double Born; float Life; bool bBig, bLocal; float Frame; TWeakObjectPtr<AActor> Of; }; struct FWho { FVector2D Was; float Way = 0, Debt = 0; double Seen = 0; };
	TArray<FDab> Dabs; TMap<TWeakObjectPtr<AActor>, FWho> Who; double Painted = 0, Looked = 0; bool bClean = false, bClear = false;
	UPROPERTY() TObjectPtr<class UTextureRenderTarget2D> Map; UPROPERTY() TObjectPtr<class UDecalComponent> Layer; UPROPERTY() TObjectPtr<class UTexture2D> Puff; UPROPERTY() TObjectPtr<class UTexture2D> Blob;
};
