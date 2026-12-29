#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DsPropAnim.generated.h"

UCLASS()
class NEXUSUE_API UDsPropAnim : public UWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual bool DoesSupportWorldType(const EWorldType::Type T) const override { return T == EWorldType::Game || T == EWorldType::PIE; }
	virtual void OnWorldBeginPlay(UWorld& W) override;
	virtual void Deinitialize() override;

	int32 Playing() const { return Done.Num(); }
private:
	void Scan(ULevel* L);
	FDelegateHandle Added;
	TSet<TWeakObjectPtr<class UStaticMeshComponent>> Done;
};
