#pragma once
#include "CoreMinimal.h"
#include "DsFighter.h"
#include "DsPlayer.generated.h"
class UCameraComponent; class USkeletalMeshComponent; class USpringArmComponent; class UPointLightComponent;

enum class EDsWant : uint8 { None, Roll, Light, Heavy, LeftUse, Item, Two };

UCLASS()
class NEXUSUE_API ADsPlayer : public ADsFighter
{
	GENERATED_BODY()
public:
	bool Seizable() const; void Seized(const FDsBlow& B, ADsFighter* By, int32 Live, int32 Dies);
	ADsPlayer(const FObjectInitializer& I);
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void Take(const FDsBlow& B, ADsFighter* From, const FVector& Where) override; virtual int32 GuardWep() const override;
	virtual FDsBlow BlowFor(int32 Judge) override;
	virtual void Die(ADsFighter* By) override;
	virtual void HitLanded(ADsFighter* On, bool bBlocked) override; virtual FString Kind() const override; virtual int32 Made() const override; virtual bool Bounces() const override; virtual FString WallSound(const FString& On) const override;
	virtual int32 Held(int32 K) const override;   int32 Stand = -1;
	virtual FVector GuardCut() const override; virtual float GuardStam() const override; virtual FVector Defence() const override; virtual bool Parrying() const override;
	virtual float Loud() const override { return Ds::Clanks(Ds::Save.Arm[1]) ? 1.5f : 1.f; }
	virtual int32 GuardLevel() const override; virtual int32 GuardFloor(int32 Lvl) const override; virtual FVector2f PushRate(bool bBlock) const override;

	  static bool bTourGod; static bool bTourAsked;
	void Dress();   void Reface();
	virtual void CalcCamera(float Dt, FMinimalViewInfo& V) override;

	friend class ADsLook;   bool bShow = false; float Show = 0, ShowTurn = 0, ShowK = 0, ShowH = 0;
	  float ShowCm = 236, ShowZ = 14, ShowX = 6.5f;
	  bool bBareHead = false;   bool bTalkHead = false;

	bool bOwnEye = false; FVector EyeAt = FVector::ZeroVector; FRotator EyeLook = FRotator::ZeroRotator; float EyeLens = 25;
	  void Paint(USkeletalMeshComponent* C);
	const FDsWep* Right() const; const FDsWep* Left() const;
	  UPROPERTY() TObjectPtr<class ADsFilm> First;
	  void Arrive(); bool bComing = false;   float Here = 0;
	void Say(const FString& T) { Note = T; NoteFor = 3; }
	void Found(int32 Cat, int32 Id, int32 Num) { Finds.Add({ Cat, Id, Num, 5.f }); AutoEquip(Cat, Id); }
	void AutoEquip(int32 Cat, int32 Id);
	struct FFind { int32 Cat, Id, Num; float For; }; TArray<FFind> Finds;

	FString Action, Big; int32 Reading = 0; float ReadK = 0; float BigFor = 0; void Shout(const TCHAR* T) { Big = T; BigFor = 6; }
	void Oil(); void Grease(float Sec) { Boost = Sec; } int32 OilFx = 0; bool bBlackOil = false; TWeakObjectPtr<UStaticMesh> OilOn;
	FString Note; float NoteFor = 0, Mp = 0, DeadFor = 0, Hit = 0; bool bTwo = false, bHeld = false, bMenu = false;
	TWeakObjectPtr<ADsFighter> Lock;
	  void Climb(const FTransform& Lo, const FTransform& Hi, bool bDown); bool Climbing() const { return Rung > 0; }
	int32 ItemId() const; int32 InHand() const { return LastItem ? LastItem : ItemId(); } void Cycle(int32 What); void SetHeld(bool b) { bHeld = b; }
	UPROPERTY() TObjectPtr<UCameraComponent> Camera; UPROPERTY() TObjectPtr<USpringArmComponent> Boom;
private:
	  bool TryVault(const FVector& Dir); void OnVault(float Dt); bool bVault = false; float VaultFix = 0; FVector VaultTo = FVector::ZeroVector;
	void OnLadder(float Dt); FVector LadLo = FVector::ZeroVector, LadHi = FVector::ZeroVector; float LadYaw = 0; int32 Rung = 0, Foot = 0;
	  struct FHand { int32 Clip; int32 Do; }; TArray<FHand> HandQ; FHand Hand = { 0, 0 }; float HandT = 0; static int32 Place(const FDsWep* W); void Hands(float Dt); void HandDone(int32 What); void HandRush(); bool Handling() const { return Hand.Clip || HandQ.Num(); }
	void Act(EDsWant W, const FVector& Dir); bool Pushes() const; FVector Wish = FVector::ZeroVector; float Tilted = 99; bool bTilt = false; bool Attack(bool bHeavy); void UseItem(); void Cast(); void CastWith(bool bLeftHand); float Caught = 0, OverT = -1, OverLen = 0.1f; FVector OverA = FVector::ZeroVector, OverB = FVector::ZeroVector; FVector WasAt = FVector::ZeroVector; void StepOver(const FVector& Dir, float Size, float Dt); void Locomote(const FVector& Dir, float Size, bool bRun, float Dt);
	  int32 BowSt = 0, ArrowFx = 0, ArrowIs = 0; float BowT = 0; bool bReload = false; bool Aims() const { return BowSt > 0 && BowSt < 4; } void Arms(int32 St, int32 Clip); int32 BowClip = 0; bool bBowNext = false, bLoosed = false; UPROPERTY() TObjectPtr<UStaticMeshComponent> Arrow;
	const FDsWep* Quiver() const; bool Draw(); void Bow(float Dt, bool bKept); void Nock(); FVector Sight() const; virtual void Fire(int32 Judge) override;
	int32 Family() const; void Spend(float S) { Stam -= S; Rest = 0.55f; }
	UPROPERTY() TArray<TObjectPtr<USkeletalMeshComponent>> Parts;
	UPROPERTY() TObjectPtr<UPointLightComponent> Glow; UPROPERTY() TObjectPtr<UPointLightComponent> ShowLight;
	EDsWant Want = EDsWant::None; float WantFor = 0, HeldFor = 0, Rest = 0, Drop = 0, Regen = 0; bool bButton = false, bSprint = false, bAir = false, bStart = true;   FVector Safe = FVector::ZeroVector, SafeWas = FVector::ZeroVector, Below = FVector::ZeroVector; float SafeIn = 0, BelowFor = 0; bool bBelow = false; bool Firm(const FVector& At) const; void KeepSafe(float Dt); FVector StainAt() const; FVector Stood = FVector::ZeroVector, FallAt = FVector::ZeroVector, LeftAt = FVector::ZeroVector; bool bLeft = false; int32 Using = 0, LastItem = 0; float UseAt = -1, Turned = 0; TWeakObjectPtr<ADsFighter> Victim; float StabAt = -1; FVector2D Stick = FVector2D::ZeroVector; float HealLeft = 0, HealRate = 0, Boost = 0, Quick = 0, MpLeft = 0, MpRate = 0;
};

namespace DsTest { extern float TestX, TestY; extern bool bTestRoll, bTestLight, bTestHeavy, bTestGuard, bTestItem; }
