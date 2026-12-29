#pragma once

#include "CoreMinimal.h"
class UMaterialInterface;
class UPrimitiveComponent;
class UTexture;
class UTexture2D;

namespace DsCleanSurf
{

	enum : uint8 { Cut = 1, TwoSided = 2, Glow = 4, Paint = 8, Uv1 = 16, Own4 = 32, Cube = 64 };

	UMaterialInterface* Master(const FString& Name, uint8 Marks);

	void Light(const FVector& Origin, const FVector& Size, UTexture* A, UTexture* D, bool bWater = false);
	UMaterialInterface* Make(const FString& Master, const TMap<FString, UTexture*>& Pictures, const TMap<FString, float>& Numbers, const TMap<FString, FLinearColor>& Colours, uint8 Marks = 0);

	bool Programs(const FString& File);

	UMaterialInterface* Read(FArchive& R, const TArray<UTexture*>& Pics);

	inline FVector4f PaintOf(const FColor& C) { const FLinearColor L(C); return FVector4f(L.R, L.G, L.B, L.A); }

	void Piece(UPrimitiveComponent* C, const FVector4f& Own);
}
