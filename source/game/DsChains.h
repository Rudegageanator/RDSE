#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DsChains.generated.h"

class ADsFighter;

UCLASS()
class NEXUSUE_API UDsChains : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual bool DoesSupportWorldType(const EWorldType::Type T) const override { return T == EWorldType::Game || T == EWorldType::PIE; }
	virtual void OnWorldBeginPlay(UWorld& W) override;
	virtual void Deinitialize() override;
	virtual void Tick(float Dt) override;
	virtual TStatId GetStatId() const override;
	struct FChain;
private:
	void Scan(class ULevel* L);
	void Blow(ADsFighter* By, const FVector& A, const FVector& B, float R, bool bFire);
	void Pose(FChain& C);
	FDelegateHandle Added, OnBlow;
	TArray<TSharedPtr<FChain>> All; TSet<TWeakObjectPtr<class UStaticMeshComponent>> Done;

	struct FShape { FName Bone; FVector A, B; float R; };
	struct FBody { TArray<FShape> S; TArray<FVector> Was, Is; uint64 Frame = 0; bool bRead = false; };
	TMap<TWeakObjectPtr<ADsFighter>, FBody> Bodies;
	  struct FBlade { FVector A, B; }; struct FBlades { TArray<FBlade> Was, Is; uint64 Frame = 0; }; TMap<TWeakObjectPtr<ADsFighter>, FBlades> Blades;
	double LogAt = 0;
};
