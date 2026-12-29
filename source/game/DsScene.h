#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DsEach.h"
#include "DsScene.generated.h"
class ADsFighter; class ADsDebris; class ADsObj; class AStaticMeshActor; class UProceduralMeshComponent; class UPointLightComponent; class USpotLightComponent; class UMaterialInstanceDynamic;

UCLASS()
class NEXUSUE_API ADsScene : public AActor
{
	GENERATED_BODY()
public:
	ADsScene(); void Init(const FString& Map); virtual void Tick(float Dt) override; static ADsScene* Of(const UObject* In);   void Anew();

	static void Broke(const UObject* In, int32 Nr, int32 Burn, ADsDebris* D);

	static void Clip(ADsFighter* F, double T0, double T1, int32 Key);

	static void FireAt(const UObject* In, const FVector& A, const FVector& B, float R);
private:

	struct FBanner { FVector At; FBox Box; bool bFound = false, bBurnt = false;   int32 Clip = 0; float T = 0, Len = 0;   FString Fx; FTransform X; }; void Burn(FBanner& Bn); void Seek(FBanner& Bn); TArray<FBanner> Banners; void Fire(const FVector& A, const FVector& B, float R);

	struct FCue { int32 Clip = 0; float T = 0, Len = 1, Size = 1; FString Fx; FName Bone; bool bWorld = false; FTransform X; };
	struct FKey { float T = 0; FVector Way, Light, Wind; };

	struct FBreath { int32 Clip = 0; float T = 0, Len = 0, Lt = 0, Ll = 0, Dt = 0, Dl = 0; FString Fx; FVector Head; TArray<FKey> K; };
	struct FPot { int32 Set = 0; FTransform X; }; struct FFlare { int32 Clip = 0; float T = 0, Len = 0; int32 Set = 0; }; struct FLit { int32 Clip = 0; float T = 0; int32 Nr = 0; };
	struct FThing { bool bStill = false; FString Dust; FTransform At, DustAt; float DustSize = 1; };
	struct FEnd { int32 Nr = 0; double At = 0; }; struct FGround { FVector At;   int32 Clip = 0; int32 Nr = 0; };

	struct FHeld { FString Who, Fx, Kit, Lamp, Room; int32 Clip = 0; float T = 0, Len = 0; bool bAgain = false, bOn = false; FTransform X; FVector LampAt; }; TArray<FHeld> Held; bool bHeldOut = false;

	struct FTold { FString Who, Name; int32 Clip = 0; float T = 0, Len = 0; }; TArray<FTold> Tolds; void Hold(); void Let(FHeld& H);
	struct FBurn { double Ends = 0; TArray<int32> Nrs; TWeakObjectPtr<ADsDebris> D; int32 Thing = -1; };
	struct FMove { TWeakObjectPtr<ADsFighter> F; const FBreath* B = nullptr; int32 Nr = 0, Blaze = 0; double Seen = 0; uint64 Frame = 0; FVector Wind = FVector(0), Went = FVector(0); bool bHurts = false; TArray<TPair<double, FVector>> Past; };
	struct FWatch { TWeakObjectPtr<ADsObj> O; int32 Cur = -1; float T = 0; double Whole = 0, Broke = -1; };
	void Start(const FCue& C, const FTransform& At, USceneComponent* On); void Ignite(const FTransform& At, bool bStill, int32 Burn, ADsDebris* D, int32 Thing); void Breathe(ADsFighter* F, const FBreath& B, double T); void Dark(); void Objects(); void Candles();
	TMap<FString, TArray<FCue>> Cues; TMap<FString, TArray<FBreath>> Breaths; TArray<FPot> Pots; TArray<FFlare> Flares; TArray<FLit> Lits; TArray<FThing> Things; TArray<FEnd> Ends; TArray<FGround> Grounds; TArray<FBurn> Burns; FMove Mouth; TArray<FWatch> Watch;
	struct FFlame { FVector At; float Size = 1; }; TArray<FFlame> Flames; TArray<FVector> Pos, Nor; TArray<FVector2D> Uv, Fr, Rg, Ba; int32 Room = 0;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Flame; UPROPERTY() TObjectPtr<USceneComponent> Jaw; UPROPERTY() TObjectPtr<USceneComponent> Land; UPROPERTY() TObjectPtr<USpotLightComponent> Beam; UPROPERTY() TObjectPtr<UPointLightComponent> Glow;
	double Now = 0, Looked = -9; bool bNexus = false, bEmber = false;
};
DS_EACH(ADsScene);
