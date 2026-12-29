#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DsPieces.generated.h"

UCLASS()
class NEXUSUE_API UDsPieces : public UWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual bool DoesSupportWorldType(const EWorldType::Type T) const override { return T == EWorldType::Game || T == EWorldType::PIE; }
	virtual void OnWorldBeginPlay(UWorld& W) override;
	virtual void Deinitialize() override;

	static FName Named(const class UStaticMesh* M);

	static void Copy(const class UPrimitiveComponent* From, class UPrimitiveComponent* To);
private:
	int32 Scan(class ULevel* L);
	void Small(ULevel* L); void Views(class ULevel* L);
	FDelegateHandle Added;
};
