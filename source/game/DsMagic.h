#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "DsEach.h"
#include "DsField.h"
#include "DsMagic.generated.h"
class ADsFighter; class ADsPlayer; class UStaticMesh; struct FDsBlow;

namespace DsMagic
{
	  struct FFx { float T = 0, D = 0; FString Kit; FName Bone; int32 Ends = 1; float Life = 0;   ADsField::FHang Hang; };
	struct FSn { float T = 0; FString Cue; FName Bone; };

	struct FPart { int32 Key = 0, Old = 0; FVector2f Rel = FVector2f(-1, -1), OldRel = FVector2f(-1, -1), Roll = FVector2f(-1, -1), Next = FVector2f(-1, -1), Move = FVector2f(-1, -1); TArray<FFx> Fx; TArray<FSn> Sn; };
	struct FSpell { int32 Id = 0, Slots = 1, Ref = 0, Bullet = 0, Effect = 0; float Mp = 0; bool bMiracle = false, bOffline = true; FString Name, Kind; TArray<FPart> Right, Left; };
	struct FBullet { int32 Id = 0, Atk = 0, Next = -1, Pos = 0, Follow = 0, Num = 1, Shooter = 0, Think = 0, Of = 6, How = 0; bool bEndless = false, bPen = false, bBoth = false, bOwner = false; float Life = 0, Dist = 0, Gap = 0, Ang = 0, AngStep = 0, Up = 0, GIn = 0, GOut = 0, Lim = 0, V0 = 0, AccIn = 0, AccOut = 0, VMax = 0, VMin = 0, AccFrom = 0, Home = 0, HomeAt = 0, R = 0, RMax = -1, Spread = 0, Find = 0; FString Fx, HitFx; TArray<FString> Sn, HitSn; TArray<int32> Se; };
	struct FHurt { float Phys = 0, Mag = 0, Fire = 0, Stam = 0, Push = 0; int32 Lvl = 0; };

	struct FEffect { int32 Id = 0, Icon = -1, State = 0, Cat = 0; float Sec = 0, Every = 0, Hpr = 0, Hp = 0, Souls = 1, Sight = 0, Hear = 0, Poison = 0, Plague = 0, Bleed = 0, Mpp = 0, Stam = 0, Heal = 1; int32 Soul = 0; bool bBack = false; bool bSelf = false, bFriend = false, bEnemy = false, bMag = false, bFaith = false; FVector Cut = FVector(1), Rate = FVector(1), Add = FVector(0); TArray<TPair<FString, FName>> Fx; FString Loop; };

	struct FGear { float Mp = 1, Mag = 1, Mir = 1, Def = 1, Mps = 0, Below = 0; };

	struct FBeing { float Poison = 100, Plague = 100, Bleed = 100, Steal = 1; bool bSees = false, bHears = false, bFree = false; };

	void Load(); const FSpell* Find(int32 Id); const FBullet* Shot(int32 Id); const FHurt* Hurt(int32 Id); const FEffect* Effect(int32 Id); const FBeing& Being(const ADsFighter* V);

	bool Can(const ADsPlayer* P, int32 Id, bool bLeft); float Cost(int32 Id);

	bool Start(ADsPlayer* P, int32 Id, bool bLeft, int32* Clip = nullptr, float* When = nullptr);

	void Step(ADsPlayer* P, float Dt); void Break(ADsPlayer* P); bool Casting(const ADsPlayer* P);

	void Release(ADsPlayer* P, int32 Id, bool bLeft, float Window = 0);
	  float Power(const ADsPlayer* P, bool bMiracle, bool bLeft);

	  FVector Cut(const ADsFighter* V);
	  void Arm(const ADsPlayer* P, FDsBlow& B);
	  float Eye(const ADsFighter* Seer, const ADsFighter* V);
	  float Souls(const ADsFighter* P);   float Heal(const ADsFighter* P);   float Stamina(const ADsFighter* P);
	  bool Rise(ADsFighter* P);
	  float MaxMp(); float Defence(const ADsPlayer* P);
	  TArray<int32> Icons(const ADsFighter* P);
	bool Has(const ADsFighter* V, int32 State);
	const TArray<int32>* WepHits(int32 Wep); const TArray<int32>* BlowHits(int32 Atk); void Struck(ADsFighter* V, const TArray<int32>& Se, ADsFighter* By, bool bBlocked); FVector Filled(const ADsFighter* V); float LeftOf(const ADsFighter* V, int32 State);
	  void Give(ADsFighter* V, int32 Id, ADsFighter* By, float Pow = 1); void Cure(ADsFighter* V, bool bPlague, bool bPoison = true);

	void Put(ADsFighter* V, int32 Id); void Take(ADsFighter* V, int32 Id);
	  FString Says(const ADsFighter* V);
}

UCLASS()
class NEXUSUE_API ADsSpell : public AActor
{
	GENERATED_BODY()
public:
	ADsSpell(); virtual void Tick(float Dt) override; virtual void EndPlay(const EEndPlayReason::Type R) override;
	static ADsSpell* Loose(ADsFighter* By, int32 Bullet, const FVector& At, const FVector& Dir, ADsFighter* Aim, float InPow, const FVector& InHang = FVector::ZeroVector);
	int32 Number = 0; TWeakObjectPtr<ADsFighter> Source;
private:
	const DsMagic::FBullet* B = nullptr; TWeakObjectPtr<ADsFighter> Goal; int32 Side = -1, Pic = 0; float Age = 0, Pow = 1; FVector Vel = FVector::ZeroVector, Out = FVector::ZeroVector, Hang = FVector::ZeroVector; FString Kind; TMap<TWeakObjectPtr<ADsFighter>, float> Met; TArray<int32> Noise;
	  void Reached(ADsFighter* V, const FVector& At);   void Over(const FVector& At, const FVector& Normal, const FHitResult* Wall, bool bHit); bool Funnel();
};
DS_EACH(ADsSpell);

UCLASS()
class NEXUSUE_API UDsMagic : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	struct FStep { int32 Clip = 0, Part = -1; FVector2f Rel = FVector2f(-1, -1); bool bOwn = false; };
	struct FGoing { int32 Id = 0, At = 0; bool bLeft = false, bOut = false; double T = -1; TArray<FStep> S; TArray<TPair<int32, float>> Fx;   TSet<int32> Kill; }; FGoing Going;
	  struct FVolley { TWeakObjectPtr<ADsPlayer> P; int32 Id = 0; bool bLeft = false; float Left = 0, Due = 0, Pow = 1; }; TArray<FVolley> Volleys;
	struct FLast { int32 Id = 0; float Left = 0, Due = 0, Pow = 1; TWeakObjectPtr<ADsFighter> By; TArray<int32> Fx; int32 Snd = 0; TWeakObjectPtr<UStaticMesh> On; };
	struct FLying { TArray<FLast> L; float Poison = 0, Plague = 0, Bleed = 0; }; TMap<TWeakObjectPtr<ADsFighter>, FLying> Bodies;
	FString Told; double ToldAt = -100; int32 ToldIcon = 0;
	static UDsMagic* Of(const UObject* O); virtual void Initialize(FSubsystemCollectionBase& C) override; virtual void Tick(float Dt) override; virtual TStatId GetStatId() const override;
	void Show(ADsFighter* V, FLast& L); void Hide(FLast& L); void Drop(ADsFighter* V, TFunctionRef<bool(const DsMagic::FEffect&)> Which);
	void NextMove(ADsPlayer* P); void EndFx(ADsPlayer* P, bool bAll = false); void Stop(ADsPlayer* P, int32 i); void Events(ADsPlayer* P, double T0, double T1); void Fire(ADsPlayer* P, int32 Id, bool bLeft, float Pow);
	  static void Life(ADsFighter* V, float Take, ADsFighter* By);
protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type T) const override { return T == EWorldType::Game || T == EWorldType::PIE; }
};
