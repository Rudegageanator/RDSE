#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DsEach.h"
#include "DsBreak.generated.h"
class ADsFighter; class AStaticMeshActor; class UBoxComponent; class UStaticMeshComponent; class UPoseableMeshComponent; class USoundBase;

UCLASS()
class NEXUSUE_API ADsDebris : public AActor
{
	GENERATED_BODY()
public:
	ADsDebris(); virtual void Tick(float Dt) override; void Rest();
	  UPROPERTY() TObjectPtr<UStaticMeshComponent> Whole;
	UPROPERTY() TObjectPtr<UPoseableMeshComponent> Skin; UPROPERTY() TArray<TObjectPtr<UBoxComponent>> Bodies; TArray<FName> Bones; TArray<FTransform> From; float T = 0; bool bRest = false;   double Floor = 0; int32 Looks = 0, Back = 0;
};
DS_EACH(ADsDebris);

UCLASS()
class NEXUSUE_API ADsBreak : public AActor
{
	GENERATED_BODY()
public:
	ADsBreak(); virtual void Tick(float Dt) override; virtual void EndPlay(const EEndPlayReason::Type R) override; bool Begin(const FString& Map); static ADsBreak* Of(const UWorld* W);
	    void Tell(const FVector& P, float R) const; int32 At(const FVector& P, float R) const;

	bool Touch(const FVector& P) const { TArray<int32> L; Near(FBox(P - FVector(25), P + FVector(25)), L); return L.ContainsByPredicate([this](int32 i) { const FKind& K = Kinds[Things[i].Kind]; return K.bBlocks && (K.By & (Attack | Arrow)) != 0; }); }
	void Gone(int32 i); void Smash(int32 i, const FVector& From, ADsFighter* By);   void Crush(const FBox& X, const FVector& From);   void Blast(const FVector& P, float R, ADsFighter* By);   void Flame(int32 i) { TGuardValue<int32> Lit(Burn, 1); Smash(i, Things.IsValidIndex(i) ? Things[i].X.GetLocation() : FVector::ZeroVector, nullptr); }
	enum : uint8 { Attack = 1, Arrow = 2, Magic = 4, Roll = 8, Walk = 16, Fall = 32 };
	struct FKind { uint8 By = 0; float In = 0.3f, Out = 1, V0 = 5, V1 = 1; bool bBoom = false, bBlocks = true; TArray<FString> Sound; };
	struct FPiece { FName Bone; FVector Mid, Half, Off; FQuat Q; float Mass; bool bRound; };
	struct FModel { FString Name; float Friction, Bounce; bool bWhole = false; TArray<FPiece> P; };
	struct FThing { int32 Kind = 0, Model = -1; TWeakObjectPtr<AStaticMeshActor> A;   TArray<TWeakObjectPtr<AStaticMeshActor>> Own; FTransform X; TArray<int32> With; FBox Space = FBox(ForceInit); bool bGone = false; };
	TArray<FKind> Kinds; TArray<FModel> Models; TArray<FThing> Things; int32 Broken = 0, Burn = 0;
private:
	  int32 Scan(const ULevel* Only); FDelegateHandle OnLevel;
	void Near(const FBox& B, TArray<int32>& Out) const; void Sweep(ADsFighter* By, const FVector& A, const FVector& B, float R, bool bFire); void Push(ADsFighter* V, float Dt);
	struct FTake { FString W; float V; }; TMap<FString, TArray<TArray<FTake>>> Sounds;

	void Body(const FThing& G); static void Free(const FThing& G); TMap<FIntVector, TArray<TWeakObjectPtr<AStaticMeshActor>>> Bodies; bool bBodies = false;
	TMap<FIntVector, TArray<int32>> Cells; UPROPERTY() TArray<TObjectPtr<ADsDebris>> Debris; FDelegateHandle OnSweep; float FallZ = 0; bool bFell = false;
};
