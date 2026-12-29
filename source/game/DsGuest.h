#pragma once
#include "CoreMinimal.h"
#include "DsPlayer.h"
#include "DsGuest.generated.h"
struct FDsPack;

struct FDsStep { double At = 0; FVector Pos = FVector::ZeroVector; double Yaw = 0; };

struct FDsTrail
{
	TArray<FDsStep> L; void Add(double At, const FVector& P, double Yaw); bool Now(double T, FVector& P, double& Yaw) const; void Cut() { L.Reset(); Err = FVector::ZeroVector; bGuess = false; ShownAt = -1; } bool Show(double T, FVector& P, double& Yaw);
private:
	FVector Err = FVector::ZeroVector, Shown = FVector::ZeroVector; double ShownAt = -1; bool bGuess = false;
};

struct FDsLag
{
	double Mean = 0.05, Dev = 0.01, D = 0.1; bool bSet = false; void Heard(double Late); void Step(double Dt, double Gap);
};

struct FDsSnap { double At = 0; FVector Pos = FVector::ZeroVector; double Yaw = 0; int32 Key = 0, Held = 0; uint16 Nr = 0; float T = 0, Rate = 1; uint8 F = 0; float Hp = 1, Most = 1, Stam = 0; bool Read(FDsPack& K); };

struct FDsBorrow
{
	FDsSave& Of; explicit FDsBorrow(FDsSave& S) : Of(S) { Swap(Ds::Save, Of); } ~FDsBorrow() { Swap(Ds::Save, Of); }
};

UCLASS()
class NEXUSUE_API ADsGuest : public ADsPlayer
{
	GENERATED_BODY()
public:
	ADsGuest(const FObjectInitializer& I);
	virtual void BeginPlay() override; virtual void Tick(float Dt) override; virtual void CalcCamera(float Dt, FMinimalViewInfo& V) override {}
	virtual int32 Held(int32 K) const override { return HeldKey >= 0 ? HeldKey : K; }
	virtual void Take(const FDsBlow& B, ADsFighter* From, const FVector& Where) override; virtual void Die(ADsFighter* By) override; virtual FDsBlow BlowFor(int32 Judge) override { return FDsBlow(); }
	virtual void Fire(int32 Judge) override {} virtual void HitLanded(ADsFighter* On, bool bBlocked) override {} virtual float Loud() const override { return 1; }
	virtual FVector GuardCut() const override { return FVector::ZeroVector; } virtual float GuardStam() const override { return 0; } virtual FVector Defence() const override { return FVector(80, 80, 80); } virtual bool Parrying() const override { return false; } virtual void MoveEnded() override {}
	virtual int32 GuardLevel() const override { return 0; } virtual int32 GuardWep() const override { return 0; } virtual int32 GuardFloor(int32 Lvl) const override { return -1000; } virtual FVector2f PushRate(bool bBlock) const override { return FVector2f(1, 0); }
	virtual FString Kind() const override; virtual int32 Made() const override; virtual bool Bounces() const override { return false; } virtual FString WallSound(const FString& On) const override;
	void Look(const FString& Text); void State(const FDsSnap& S); double View() const; static void Write(const ADsPlayer* P, FDsPack& K, uint8 More = 0); static FString Looks(const ADsPlayer* P);
	virtual bool Silent() const override { return FormAs > 0; } void Pale(); void Fade(float K); static uint8 Marks(const ADsPlayer* P); FLinearColor Glow = FLinearColor::Black; float Behind = 0.09f; FDsLag Lag;
	FString Who, Called; int32 Side = 0, Level = 1, FormAs = 0; bool bReady = false, bEvades = false, bOrange = false; FDsSave Theirs;
private:
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Pane; FDsTrail Way; TArray<FDsSnap> Next; void Act(const FDsSnap& S, double Past); int32 HeldKey = -1; uint16 Moves = 0; bool bSeen = false; FString Worn;
};
