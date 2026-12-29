#pragma once

#include "CoreMinimal.h"
#include "Materials/MaterialInstanceConstant.h"
#include "DsCleanSurface.generated.h"

UCLASS()
class UDsCleanSurface : public UMaterialInstanceConstant
{
	GENERATED_BODY()
public:

	bool bLoose = false;
	static UDsCleanSurface* Make(UMaterialInterface* Master, const TMap<FString, UTexture*>& Pictures, const TMap<FString, UTexture*>& Volumes, const TMap<FString, float>& Numbers, const TMap<FString, FLinearColor>& Colours);

	static bool Loose(const UMaterialInterface* M);
};
