#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DsStrike.generated.h"
class ULocalLightComponent; class USkeletalMeshComponent; class UStaticMeshComponent;

UCLASS()
class NEXUSUE_API UDsStrike : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual void OnWorldBeginPlay(UWorld& W) override;
	virtual void Tick(float Dt) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UDsStrike, STATGROUP_Tickables); }
	void Now();
protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type T) const override { return T == EWorldType::Game || T == EWorldType::PIE; }
private:
	struct FThing { TCHAR Kind = 0; bool bHit = false, bOn = false; FString Name; FTransform X; float Size = 1; };
	bool Quiet(bool bOn); bool Burn(); void Tree(const TCHAR* Clip, bool bLoop); USkeletalMeshComponent* Top() const; FString Key() const;
	TArray<FThing> Things; FTransform Box; FVector Half = FVector::ZeroVector; float Wait = 0, Since = -1, Bright = 0; int32 Step = 0, Tries = 0; bool bBurns = false;
	TWeakObjectPtr<ULocalLightComponent> Flash;
};
