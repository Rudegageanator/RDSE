#pragma once
#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "DsEach.h"
#include "DsFx.generated.h"
class UMaterialInstanceDynamic; class ADsPlayer; class ADsWorld;

UCLASS()
class NEXUSUE_API UDsQuad : public UStaticMeshComponent
{
	GENERATED_BODY()
public:
	UDsQuad();

	static UDsQuad* Make(AActor* On, const TCHAR* Tex, int32 Cols, int32 Rows, float Fps, float Cell, const FLinearColor& Col, float W, float H, const FVector& At, const FRotator& Rot, bool bFaceCamera, bool bAdd = true);
	virtual void TickComponent(float Dt, ELevelTick T, FActorComponentTickFunction* F) override;
	void Tint(const FLinearColor& C);
	bool bFace = false; float Spin = 0, Roll = 0, Pulse = 0, Rate = 1, Life = 0; FLinearColor Base = FLinearColor::White; float K = 1;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Mat;
};

UCLASS()
class NEXUSUE_API ADsMessage : public AActor
{
	GENERATED_BODY()
public:
	ADsMessage(); virtual void Tick(float Dt) override; int32 Fx = 0; void Init(int32 InId); int32 Id = 0;
	static FString Words(int32 Id);
};
DS_EACH(ADsMessage);

UCLASS()
class NEXUSUE_API ADsFog : public AActor
{
	GENERATED_BODY()
public:
	ADsFog(); virtual void Tick(float Dt) override; void Init(float W, float H, bool InStay); void Enter(ADsPlayer* P); void Vanish() { bGone = true; }
	  bool bScript = false; void Set(bool bShow, bool bBlock);

	bool bStay = false, bGone = false, bPassed = false;
	TWeakObjectPtr<ADsPlayer> Who; FVector From = FVector::ZeroVector, To = FVector::ZeroVector; float T = -1, K = 1, Wide = 0;
	float Tall = 0, Bright = 0;   TArray<float> Share; void Shine(float Much); int32 Door = -1; bool bLooked = false, bSeen = true;   double LitAt = 0; bool bThins = false; float Dim = -1; TWeakObjectPtr<class ADsField> Field; void Light();
	UPROPERTY() TObjectPtr<class UBoxComponent> Box; UPROPERTY() TArray<TObjectPtr<class UPointLightComponent>> Lamp;
};
DS_EACH(ADsFog);
