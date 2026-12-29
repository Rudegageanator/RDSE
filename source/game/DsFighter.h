#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "GameFramework/Character.h"
#include "DsData.h"
#include "UObject/StrongObjectPtr.h"
#include "Animation/AnimSequence.h"
#include "Components/MeshComponent.h"
#include "DsEach.h"
#include "DsRagdoll.h"
#include "DsFighter.generated.h"
class UStaticMeshComponent; class UAnimSequence;

struct FDsLayer { UAnimSequence* Seq = nullptr; double T = 0; bool bLoop = false, bLift = false; float W = 1, Fade = 0.1f, Rate = 1; FTransform Root0; };

UCLASS(Transient)
class NEXUSUE_API UDsAnim : public UAnimInstance
{
	GENERATED_BODY()
protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
};

UCLASS(Transient)
class NEXUSUE_API UDsClothAnim : public UAnimInstance
{
	GENERATED_BODY()
public:

	TWeakObjectPtr<USkeletalMeshComponent> Source;

	TWeakObjectPtr<USkeletalMeshComponent> Face; bool bFemale = false;

	static void Wear(USkeletalMeshComponent* C, USkeletalMeshComponent* Body, USkeletalMeshComponent* Head = nullptr, bool bWoman = false);
protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
};

struct FDsBlow { float Phys = 0, Mag = 0, Fire = 0, Stam = 0, Push = 0, Poise = 0, Rep = -1; int32 Lvl = 1; float Rad = 0.3f; bool bShot = false, bCritical = false; FString Kind;   int32 Type = 3, Cancel = 0; bool bNoGuard = false;   float PushT = 0, PushDec = 0; bool bPushAll = false; TArray<int32> Se; void Of(const FDsAtk& A) { Cancel = A.Cancel; bNoGuard = A.bNoGuard; PushT = A.PushT; PushDec = A.PushDec; bPushAll = A.bPushAll; } };

UCLASS(Abstract)
class NEXUSUE_API ADsFighter : public ACharacter
{
	GENERATED_BODY()
public:
	ADsFighter(const FObjectInitializer& I);
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type R) override;

	  int32 Ent = 0; float Soak = 1; bool bNoDie = false, bPerson = false;
	DECLARE_MULTICAST_DELEGATE_FourParams(FHurting, ADsFighter*, ADsFighter*, float, bool); static FHurting& Hurting();

	static TFunction<float(ADsFighter*, const FVector&, float, bool)> PartRate;
	DECLARE_MULTICAST_DELEGATE_FiveParams(FSweeping, ADsFighter*, const FVector&, const FVector&, float, bool); static FSweeping& Sweeping();   static int32 SweepLvl;
	FString Chr;   int32 TeamType = 1; int32 Team = 0; float Hp = 1, HpMax = 1, Stam = 100, StamMax = 100; bool bDead = false, bGuard = false; float ShownHp = 1, LastHurt = -100;
	TArray<FDsLayer> Layers; FDsLayer Upper; float UpperW = 0; FName UpperFrom = TEXT("upper_root");
	  bool bSweepLift = false, bLift = false;

 float FootDrop[2] = {0, 0}; float HipDrop = 0;
	  virtual int32 Held(int32 K) const { return K; } int32 CurHeld = -1;   int32 StabFam = 0; bool bUpOnce = false, bLed = false; void Lead() { bBusy = true; }
	int32 Cur = -1; bool bLoopCur = false; const FDsMove* Mv = nullptr; float Turn = 400;

	bool Play(int32 Key, float Fade = 0.12f, bool bLoop = false, float Rate = 1, float From = 0);
	bool HasClip(int32 Key) const { return Set && Set->Contains(Key); }
	float Len(int32 Key) const;

	float Pace(int32 Key) const;
	float Now() const { return Layers.Num() ? (float)Layers.Last().T : 0; }
	double Since() const { return Layers.Num() ? Layers.Last().T / FMath::Max(0.1, double(Layers.Last().Rate)) : 0; }
	float CurLen() const { return Layers.Num() && Layers.Last().Seq ? Layers.Last().Seq->GetPlayLength() : 0; }
	bool Ended() const { return !bLoopCur && Now() >= CurLen() - 0.02f; }

	bool Busy() const { return bBusy; }
	void Do(int32 Key, float Fade = 0.1f, float Rate = 1) { if (Play(Key, Fade, false, Rate)) { bBusy = true; } }
	bool Harmless() const; virtual bool Seize(ADsFighter* V) { return false; } double NumbTill = -1; bool Numb() const;
	virtual void Take(const FDsBlow& B, ADsFighter* From, const FVector& Where); virtual int32 GuardWep() const { return 0; }
	virtual FDsBlow BlowFor(int32 Judge) { return FDsBlow(); }
	virtual void Fire(int32 Judge) {}   virtual FString Kind() const; virtual int32 Made() const { return 59; }
	virtual void Die(ADsFighter* By);   void Limp(); virtual bool CanLimp() const { return false; } float DeadT = 0, LimpAt = -1; bool bLimp = false; TWeakObjectPtr<ADsFighter> Mate; double MateTill = 0; void Join(ADsFighter* With, double For); void Part();   double DiedAt = -1e9; float DeadMark = 0; void MarkDeath(); bool Fallen(float After = 0) const;
	virtual void Blocked(ADsFighter* By, bool bBroken) {}
	virtual void HitLanded(ADsFighter* On, bool bBlocked) {}

	void Announce(int32 What); virtual void Heard(ADsFighter* By, int32 What) {}

	struct FNoise { TWeakObjectPtr<ADsFighter> By; FVector At = FVector::ZeroVector; float R = 0; double Till = 0; int32 Row = 0; }; static TArray<FNoise>& Noises(); void Noise(const FVector& At, float R, float For, int32 Row);
	  virtual float Loud() const { return 1; }
	virtual FVector GuardCut() const { return FVector(50, 0, 0); }
	virtual float GuardStam() const { return 0; }
	virtual FVector Defence() const { return FVector(80, 80, 80); }   virtual FVector DefenceTo(const FDsBlow& B) const { return Defence(); }
	  virtual FVector Taken() const { return FVector(1); }
	virtual bool Parrying() const { return false; }
	  bool Guarding() const;
	  float GuardRepel() const;
	  bool bRepels = false;
	  float PoiseHit = 0, PoiseAt = -100;
	  virtual int32 GuardLevel() const { return 0; }   virtual int32 GuardFloor(int32 Lvl) const { return -1000; } virtual FVector2f PushRate(bool bBlock) const { return FVector2f::ZeroVector; } virtual bool NoHurt0() const { return false; }
	  void Knock(const FVector& V, float For, float Dec) { Shove = FVector(V.X, V.Y, 0); ShoveT = For; ShoveDec = Dec; }
	void Parried(); bool Open(float More) const;
	virtual bool Bounces() const { return false; }   virtual FString WallSound(const FString& On) const;
	void Flinch(int32 Lvl, const FVector& FromDir, bool bForce = false, bool bLit = false);   int32 SideOf(const FVector& Dir) const;   static float FallCost(float H, int32 Dex, float Cut = 0);
	void FaceTo(const FVector& At, float Dt, float Speed);
	FVector Chest() const { return GetActorLocation() + FVector(0, 0, 20); }
	bool Facing(const FVector& At, float HalfAngle) const;
	static bool Hostile(const ADsFighter* A, const ADsFighter* B);
	static const TArray<TWeakObjectPtr<ADsFighter>>& All() { return Everyone; } static void Forget(ADsFighter* F) { Everyone.Remove(F); } virtual bool Silent() const { return false; }
	UPROPERTY() TObjectPtr<UStaticMeshComponent> RHand; UPROPERTY() TObjectPtr<UStaticMeshComponent> LHand;
	TArray<FDsLimb> Flesh; UPROPERTY() TArray<TObjectPtr<class UPrimitiveComponent>> Limbs; void Grow(); bool Touched(const FVector& A, const FVector& B, float R, FVector& At, FName& Bone) const; static FName StruckBone;
	TArray<TPair<FName, FVector>> Reach;
	float ParriedFor = 0; static FString Begun;

	  bool FadeCentre(FVector& At, FRotator& R, FName& Bone) const; void FadeOwn(float Lag = 0);
	  void Unglass(); void Vanish(FName Bone, const FVector& Off, float Radius, float Speed, float Wide, bool bInside, float For, bool bKeep = false, int32 Warp = 0, float Lag = 0);   void Glass(float K); float Clear = 1; void Burn();   void Give(const FString& What); TArray<USkeletalMeshComponent*> Worn() const; bool bSoulBody = false;
protected:
	void Setup(const FString& InChr, float Scale = 1);
	void Arm(UStaticMeshComponent* C, UStaticMesh* M, FName Bone);
	virtual void MoveEnded() {}
	struct FSeg { FVector A, B; float R = -1; };

	virtual void Points(int32 Judge, TArray<FSeg>& Out) const {}
	  bool StanceBroken(float H);
	  void Enchant(FDsBlow& B) const;
	bool bBusy = false, bLeft = false, bRoot = true; const TMap<int32, TObjectPtr<UAnimSequence>>* Set = nullptr; FVector Shove = FVector::ZeroVector; float ShoveT = 0, ShoveDec = 0;   int32 LastLvl = 0; bool bLastLit = false;   FVector LastFrom = FVector::ZeroVector; int32 DieAs = 0;
private:
	struct FGoing { FName Bone; FVector Off; float R = 0, V = 0, W = 1, T = 0, For = 0; bool bIn = true, bKeep = false; int32 Warp = 0; float Lag = 0, Edge = 0;   float Since = -1; TArray<TWeakObjectPtr<class UMaterialInstanceDynamic>> M; TArray<TWeakObjectPtr<UMeshComponent>> OC; TArray<int32> OI; TArray<TStrongObjectPtr<UMaterialInterface>> OM; } Going; public:   float DissolvedFor() const { return Going.Since; } private: struct FEmber { float X = 0, Aim = 0; bool bOn = false; TArray<TWeakObjectPtr<UMeshComponent>> C; TArray<int32> I; TArray<TStrongObjectPtr<UMaterialInterface>> Own; TArray<TStrongObjectPtr<class UMaterialInstanceDynamic>> M; } Ember; void Embers(float Dt); void Body(float Dt); int32 Aura[4] = {}, Flame[8] = {}; float FlameFor = 0, AuraT = 0;
	  bool Walls(const TArray<FSeg>& Seg); double WallAt = -9; int32 WallCur = -1, WallWin = -1;
	  void KeepOut(float Dt); FVector WallOff = FVector::ZeroVector; float WallOffFor = 0; FVector BodyWas[4] = {}; int32 BodyFor = -1;
	void Advance(float Dt); void Swing(float T0, float T1); void SwingIn(float T0, float T1, int32 Slot);   struct FSlot { TArray<FSeg> Prev; TSet<TWeakObjectPtr<ADsFighter>> Struck; int32 Window = -1; bool bSwung = false; }; TArray<FSlot> Slots; TArray<FSeg> Prev; TSet<TWeakObjectPtr<ADsFighter>> Struck; int32 Window = -1; int32 Window2 = -1; bool bSwung = false, bGuardTold = false; int32 DiagCur = -1; double DiagT = -9;
	static TArray<TWeakObjectPtr<ADsFighter>> Everyone; public: struct FStrike { int32 J = -1, W = -1; }; static FStrike Striking; private:
	  void ClothParts(float Dt); float ClothScan = 0; int32 ClothComps = -1;
};
DS_EACH(ADsFighter);
