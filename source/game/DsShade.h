#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DsShade.generated.h"
class ULocalLightComponent;

UCLASS()
class NEXUSUE_API UDsShade : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual void Tick(float Dt) override; virtual TStatId GetStatId() const override; virtual bool DoesSupportWorldType(const EWorldType::Type T) const override { return T == EWorldType::Game || T == EWorldType::PIE; }
	static bool Throws(const ULocalLightComponent* L);
private:
	TSet<TWeakObjectPtr<ULocalLightComponent>> Held; float Clock = 0; int32 Told = -1;
};
