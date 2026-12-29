#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NexusSeal.generated.h"
class UStaticMesh; class UStaticMeshComponent; class UMaterialInterface; class UMaterialInstanceDynamic; class UTexture2D;

UCLASS()
class NEXUSUE_API ANexusSeal : public AActor
{
	GENERATED_BODY()
public:
	ANexusSeal();
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Seal) TArray<TObjectPtr<UStaticMesh>> RingMeshes;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Seal) TArray<FVector> RingPivots;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Seal) TArray<float> RingTurns;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Seal) TObjectPtr<UStaticMesh> WaterMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Seal) TObjectPtr<UMaterialInterface> WaterMaterial;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Seal) FVector WaterOffset = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Seal) float Radius = 470.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Seal) float StepLength = 45.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Seal) float WaveSpeed = 130.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Seal) float Damping = 0.9f;

	UPROPERTY(VisibleAnywhere, Category = Seal) TObjectPtr<UStaticMeshComponent> Water;
	UPROPERTY(VisibleAnywhere, Category = Seal) TArray<TObjectPtr<UStaticMeshComponent>> Rings;
private:
	static constexpr int32 NumRings = 6;

	static constexpr int32 N = 192;
	static constexpr double StepTime = 1.0 / 120.0;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Mid;
	UPROPERTY(Transient) TObjectPtr<UTexture2D> WaveTex;
	TArray<float> Height, Speed; TArray<uint8> Inside;
	double Pending = 0; bool bWasOn = false; FVector2D Last = FVector2D::ZeroVector;
	double Cell() const { return 2.0 * Radius * 1.02 / N; }
	void Push(const FVector2D& Local, float Size, float Amount);
	void Step();
	void Upload();
};
