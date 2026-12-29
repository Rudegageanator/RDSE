#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DsEach.h"
#include "DsFilm.generated.h"
class FJsonValue; class ACameraActor; class UAnimSequence; class UAudioComponent; class USkeletalMeshComponent; class ADsPlayer;

UCLASS()
class NEXUSUE_API ADsFilm : public AActor
{
	GENERATED_BODY()
public:
	ADsFilm(); virtual void Tick(float Dt) override; virtual void EndPlay(const EEndPlayReason::Type R) override;
	  float Begin(int32 Id); void Stop(); bool Over() const { return !bRun; }   static int32 Running;
	  static float Dark(const UWorld* W);   static bool Body(const UWorld* W, FVector& At);
	  static FString Said(const UWorld* W);
	  static int32 Before;
private:
	struct FShot { float S, L; TArray<TArray<float>> Cam;   bool bDof = false; }; struct FAct { TWeakObjectPtr<AActor> A; float S, L; TArray<FVector> Path; TWeakObjectPtr<USkeletalMeshComponent> Skin; int32 Old = 0; };
	struct FFade { bool bOut; float S, L; };
	  struct FLight { TWeakObjectPtr<class ULocalLightComponent> L; float On, Off, I; TArray<FVector2f> K;   int32 Act = -1; FName Bone; FVector At = FVector::ZeroVector; };
	struct FFx { float S = 0; FString Kit; FVector At = FVector::ZeroVector; int32 Nr = 0; bool bDone = false;   int32 Act = -1; FName Bone; FQuat Turn = FQuat::Identity; TArray<TSharedPtr<FJsonValue>> Dcl;   float End = 0, Size = 1,   Grow = 0; }; struct FBody { TWeakObjectPtr<AActor> A; float On, Off = 1e9f;   bool bShade = false; };
	  struct FGone { FVector At; float R, From, To; bool bFx, bNow = false; TArray<TWeakObjectPtr<AActor>> A; }; TArray<FGone> Gones;   struct FLate { FString F; float S; }; TArray<FLate> Late;
	  TArray<TWeakObjectPtr<class ULightComponent>> Lent; TWeakObjectPtr<AActor> Bare; TArray<TWeakObjectPtr<AActor>> Doubles; TMap<TWeakObjectPtr<AActor>, bool> Twins; UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> Dof; struct FSub { float S, L; FString T; };
	TArray<FLight> Lights; TArray<FFx> Fxs;   TArray<double> Steps; TArray<FBody> Bodies; TArray<FSub> Subs; float Portal = -1; bool bWait = false;
	AActor* Cast_(const FString& Model, const FVector& At); TArray<FShot> Shots; TArray<FAct> Acts; TArray<FFade> Fades; TArray<int32> Hidden;
	UPROPERTY() TObjectPtr<ACameraActor> Cam; UPROPERTY() TArray<TObjectPtr<UAudioComponent>> Snd; float T = 0, Len = 0; int32 Film = 0, Shot = -1; bool bRun = false;   double Real = 0;
};
DS_EACH(ADsFilm);
