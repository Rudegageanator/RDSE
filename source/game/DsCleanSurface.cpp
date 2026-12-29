#include "DsCleanSurface.h"
#include "Engine/Texture.h"
#include "Engine/Texture2D.h"
#include UE_INLINE_GENERATED_CPP_BY_NAME(DsCleanSurface)

UDsCleanSurface* UDsCleanSurface::Make(UMaterialInterface* Master, const TMap<FString, UTexture*>& Pictures, const TMap<FString, UTexture*>& Volumes, const TMap<FString, float>& Numbers, const TMap<FString, FLinearColor>& Colours)
{
	UDsCleanSurface* M = NewObject<UDsCleanSurface>(GetTransientPackage());
	auto Pic = [M](const FString& K, UTexture* T) { if (!T) return; FTextureParameterValue& V = M->TextureParameterValues.AddDefaulted_GetRef(); V.ParameterInfo = FMaterialParameterInfo(FName(*K)); V.ParameterValue = T; };
	for (const auto& P : Pictures) Pic(P.Key, P.Value);
	for (const auto& P : Volumes) Pic(P.Key, P.Value);
	for (const auto& P : Numbers) { FScalarParameterValue& V = M->ScalarParameterValues.AddDefaulted_GetRef(); V.ParameterInfo = FMaterialParameterInfo(FName(*P.Key)); V.ParameterValue = P.Value; }
	for (const auto& P : Colours) { FVectorParameterValue& V = M->VectorParameterValues.AddDefaulted_GetRef(); V.ParameterInfo = FMaterialParameterInfo(FName(*P.Key)); V.ParameterValue = P.Value; }
	M->bLoose = !Volumes.Num(); M->SetParentInternal(Master, false); M->UpdateOverridableBaseProperties(); return M;
}

bool UDsCleanSurface::Loose(const UMaterialInterface* M)
{
	for (int32 i = 0; M && i < 8; ++i) { if (const UDsCleanSurface* S = Cast<UDsCleanSurface>(M)) return S->bLoose; const UMaterialInstance* I = Cast<UMaterialInstance>(M); M = I ? I->Parent.Get() : nullptr; }
	return false;
}
