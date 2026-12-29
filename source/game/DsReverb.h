#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DsReverb.generated.h"
class UAudioComponent; class USoundSubmix; class USoundEffectSubmixPreset;

struct FDsReverbRoom { FString Bus, Name; int32 Priority = 0; float Volume = 1; FVector At = FVector::ZeroVector, Half = FVector::ZeroVector; FVector Ax[3]; double Size = 0; };

UCLASS()
class NEXUSUE_API UDsReverb : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	static UDsReverb* Of(const UObject* O);

	static void Send(UAudioComponent* C, bool bWorld);
	virtual void Tick(float Dt) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual void Deinitialize() override;

	FString Bus, Room;
protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type T) const override { return T == EWorldType::Game || T == EWorldType::PIE; }
private:
	bool Start();
	USoundEffectSubmixPreset* PresetOf(const FString& Name);
	UPROPERTY() TObjectPtr<USoundSubmix> Submix;
	UPROPERTY() TMap<FString, TObjectPtr<USoundEffectSubmixPreset>> Presets;
	UPROPERTY() TArray<TObjectPtr<UObject>> Keep;
	FString Map; float Wait = 0; bool bStarted = false;
};
