#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameFramework/Actor.h"
#include "DsFxAsset.generated.h"

UCLASS(BlueprintType)
class NEXUSUE_API UDsFxAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()
public:
	  UPROPERTY(EditAnywhere, Category = "Original", AssetRegistrySearchable) FString Effect;
	  UPROPERTY(EditAnywhere, Category = "Original") TArray<FString> Parts;

	  UPROPERTY(EditAnywhere, Category = "Edit", meta = (ClampMin = "0.01")) float Size = 1;
	  UPROPERTY(EditAnywhere, Category = "Edit") FLinearColor Tint = FLinearColor::White;
	  UPROPERTY(EditAnywhere, Category = "Edit", meta = (ClampMin = "0")) float Brightness = 1;
	  UPROPERTY(EditAnywhere, Category = "Edit", meta = (ClampMin = "0")) float Opacity = 1;
	  UPROPERTY(EditAnywhere, Category = "Edit", meta = (ClampMin = "0")) float Count = 1;
	  UPROPERTY(EditAnywhere, Category = "Edit", meta = (ClampMin = "0.01")) float Life = 1;

	  UFUNCTION(CallInEditor, Category = "Edit") void ResetToOriginal();
	bool IsOriginal() const;
	  void SaveEdit() const;
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& E) override;
#endif
};

UCLASS()
class NEXUSUE_API ADsFxPreview : public AActor
{
	GENERATED_BODY()
public:
	ADsFxPreview();
	UPROPERTY(EditAnywhere, Category = "Effect") TObjectPtr<UDsFxAsset> Effect;
	  UPROPERTY(EditAnywhere, Category = "Effect", meta = (ClampMin = "0.2")) float Every = 4;
	  UPROPERTY(EditAnywhere, Category = "Effect") bool bOnPlayer = false;
	  UPROPERTY(EditAnywhere, Category = "Effect", meta = (EditCondition = "bOnPlayer")) FName Bone = TEXT("pelvis");
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
private:
	float Wait = 0; int32 Nr = 0;
	UPROPERTY() TObjectPtr<class UBillboardComponent> Icon;
};
