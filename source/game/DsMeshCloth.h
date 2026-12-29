#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/ObjectKey.h"
#include "Tasks/Task.h"
#include "DsMeshCloth.generated.h"

class USkeletalMeshComponent;
class UStaticMeshComponent;

UCLASS()
class NEXUSUE_API UDsMeshCloth : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual bool DoesSupportWorldType(const EWorldType::Type T) const override { return T == EWorldType::Game || T == EWorldType::PIE; }
	virtual void Initialize(FSubsystemCollectionBase& C) override;
	virtual void OnWorldBeginPlay(UWorld& W) override;
	virtual void Deinitialize() override;
	virtual void Tick(float Dt) override;
	virtual TStatId GetStatId() const override;

	static void Watch(USkeletalMeshComponent* C);

	static bool On();

	static void Warm();

	struct FInst;
private:
	void Scan(ULevel* L);
	void Add(USkeletalMeshComponent* Sk, UStaticMeshComponent* St);
	FDelegateHandle Added;
	TArray<TSharedPtr<FInst>> Insts;
	TSet<FObjectKey> Known;
	double LogAt = 0;
	  TArray<UE::Tasks::FTask> Going;
};
