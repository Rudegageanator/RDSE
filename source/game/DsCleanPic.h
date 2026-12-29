#pragma once
#include "CoreMinimal.h"
#include "Engine/TextureMipDataProviderFactory.h"
#include "DsCleanPic.generated.h"
class UTexture;

UCLASS()
class NEXUSUE_API UDsCleanMips : public UTextureMipDataProviderFactory
{
	GENERATED_BODY()
public:
	FString File; TArray<int64> At, Size;
	virtual FTextureMipDataProvider* AllocateMipDataProvider(UTexture* Asset) override; virtual bool WillProvideMipDataWithoutDisk() const override { return true; }

	static UTexture* Read(FArchive& R, const FString& InFile, FString& Name, uint32 Keep = 128, FArchive* Pack = nullptr);

};
