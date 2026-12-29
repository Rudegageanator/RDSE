#pragma once
#include "CoreMinimal.h"
#include "Engine/Texture.h"
#include "GameFramework/Actor.h"
#include "DsEach.h"
#include "DsFxQuads.generated.h"

UCLASS(Transient)
class UDsRhiTexture : public UTexture
{
	GENERATED_BODY()
public:
	int32 Slot = -1; uint32 W = 1, H = 1, Layers = 1; bool bArray = false;
	virtual ETextureClass GetTextureClass() const override { return bArray ? ETextureClass::Array : ETextureClass::TwoD; }
	virtual FTextureResource* CreateResource() override;
	virtual EMaterialValueType GetMaterialType() const override { return bArray ? MCT_Texture2DArray : MCT_Texture2D; }
	virtual float GetSurfaceWidth() const override { return float(W); }
	virtual float GetSurfaceHeight() const override { return float(H); }
	virtual float GetSurfaceDepth() const override { return 0.f; }
	virtual uint32 GetSurfaceArraySize() const override { return bArray ? Layers : 0u; }
};

UCLASS()
class ADsFxQuads : public AActor
{
	GENERATED_BODY()
public:
	ADsFxQuads();
	virtual void BeginPlay() override;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UProceduralMeshComponent> Mesh;
	UPROPERTY(Transient) TArray<TObjectPtr<UDsRhiTexture>> Tex;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> Mid;

	static ADsFxQuads* Ensure(UWorld* World);
};
DS_EACH(ADsFxQuads);
