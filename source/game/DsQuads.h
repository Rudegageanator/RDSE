#pragma once
#include "CoreMinimal.h"
#include "Components/MeshComponent.h"
#include "DsQuads.generated.h"

struct FDsCorner { FVector3f P; FVector2f A, B, C2, D; };

UCLASS()
class NEXUSUE_API UDsQuads : public UMeshComponent
{
	GENERATED_BODY()
public:
	UDsQuads();

	void Take(const FDsCorner* V, int32 Quads);

	static void Send(const TArray<UDsQuads*>& L);
	int32 Quads() const { return Pos.Num() / 4; }
	virtual FPrimitiveSceneProxy* CreateSceneProxy() override; virtual FBoxSphereBounds CalcBounds(const FTransform& T) const override; virtual int32 GetNumMaterials() const override { return 1; }
private:
	friend class FDsQuadsProxy; struct FUv { FFloat16 V[8]; }; TArray<FVector3f> Pos; TArray<FUv> Uv; FBox3f Fresh = FBox3f(ForceInit), Box = FBox3f(ForceInit); int32 First = 0, Count = 0; uint32 Stamp = 0;
	friend struct FDsQuadBlob; friend struct FDsQuadPool;
};
