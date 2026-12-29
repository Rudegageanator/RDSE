#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DsData.h"
#include "DsLua.h"
#include "DsEach.h"
#include "Components/SkeletalMeshComponent.h"
#include "DsEvents.generated.h"
class ADsPlayer; class ADsFighter; class ADsEnemy; class ADsFog; class ADsPickup; class UAnimSequence; class UBoxComponent; class USkeletalMeshComponent; class UStaticMeshComponent; class AStaticMeshActor; class UDsQuad;

UCLASS()
class NEXUSUE_API UDsObjSkin : public USkeletalMeshComponent
{
	GENERATED_BODY()
public:
	virtual FBoxSphereBounds CalcBounds(const FTransform& T) const override;
};

UCLASS()
class NEXUSUE_API ADsObj : public AActor
{
	GENERATED_BODY()
public:
	ADsObj(); virtual void Tick(float Dt) override;
	void Init(int32 InId, const FString& InModel);

	bool Play(int32 K, bool bLoop = false); void End(int32 K);
	void Show(bool b); void Far(bool b); FString Part; TArray<int32> Beside; bool bAsked = false, bFar = false; void Hit(bool b); void Glow(bool b);

	bool Mark(int32 N, FTransform& Out) const; FBox Space() const;
	int32 Id = 0, Cur = -1, Sit = -1; FString Model; bool bShown = true, bSolid = true, bBroken = false, bOver = false, bLoopCur = false, bRolls = false, bShut = false; float T = 0, L = 0;   FBox LastBox = FBox(ForceInit);
	TWeakObjectPtr<ADsFog> Fog;
private:
	void Pose(); void Rest();
	  const TObjectPtr<class UAnimSequence>* Move(int32 K);
	  bool Shatter();
	UPROPERTY() TMap<int32, TObjectPtr<class UAnimSequence>> Named; bool bNamed = false, bShattered = false;
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> Skin; UPROPERTY() TObjectPtr<UStaticMeshComponent> Solid; UPROPERTY() TArray<TObjectPtr<UBoxComponent>> Boxes; UPROPERTY() TArray<TObjectPtr<UPrimitiveComponent>> Hulls; UPROPERTY() TArray<TObjectPtr<AStaticMeshActor>> Old; UPROPERTY() TArray<TObjectPtr<AStaticMeshActor>> Hard; int32 Shine = 0;
	const TMap<int32, TObjectPtr<UAnimSequence>>* Set = nullptr; TMap<int32, FTransform> Marks;   TMap<int32, FName> Hangs;
};
DS_EACH(ADsObj);

UCLASS()
class NEXUSUE_API ADsEvents : public AActor
{
	GENERATED_BODY()
public:
	  bool CallFn(const FString& F);
	  void GoHall() { if (!HallFn.IsEmpty() && Hall < 0) Hall = 0.01f; }
	ADsEvents(); virtual void Tick(float Dt) override; virtual void EndPlay(const EEndPlayReason::Type R) override;

	bool Begin(const FString& Map);

	bool Things(const FString& Map, TFunctionRef<bool()> Full); int32 ThingAt = 0; TMap<FString, FString> PartOf; void FarThings(); TWeakObjectPtr<ADsFog> Veil; float FarIn = 1; int32 FarWas = 0, FarFoes = 0; TSharedPtr<struct FDsPieceGrid> Pieces;

	bool Offer(ADsPlayer* P, bool bYes);
	static ADsEvents* Of(const UWorld* W);   bool Demon(int32 Id) const { return Clears.Contains(Id); }   static void Settle(const UWorld* W); void Deaths(bool bAll);
	  void Said(ADsFighter* V, int32 Msg);

	void Struck(int32 ObjId, ADsFighter* By, bool bFire); bool Sweep(ADsFighter* By, const FVector& A, const FVector& B, float R, bool bFire);

	void Burst(const FVector& At, float R, const FDsAtk& A, ADsFighter* By);
	  void Twin(const FVector& At, const FString& Name, bool bUp);
	  void Powder(const FVector& At, ADsFighter* By);
	ADsFighter* Who(int32 Id) const; ADsObj* Thing(int32 Id) const { const TObjectPtr<ADsObj>* O = Objs.Find(Id); return O ? O->Get() : nullptr; } FString Text(int32 Msg) const;
	bool In(int32 Region, const FVector& Feet) const { return Inside(Region, Feet); }
	bool Place(int32 Id, FVector& At) const; const FDsPlace* Region(int32 Id) const; void Warp(int32 Who, const FVector& Feet, float Yaw);

 void Said(int32 Id) { UE_LOG(LogTemp, Display, TEXT("Ds: talk event %d"), Id); Starts.Add({ Id, 0, 0, false }); } bool Flag(int32 Id) const;

	int32 Gauge = 0;

	int32 Gauge2 = 0; TMap<int32, FString> GaugeNames;
	void Deliver(int32 Id, int32 Par, int32 P3); void Remote(int32 By, int32 Id, int32 Kind, int32 Par, const FString& Fn, int32 Obj, int32 P3);

	bool Owe(int32 Boss, int32 Souls); void Pay();
private:
	enum class EOn : uint8 { Act, ActIn, Time, In, JustIn, JustOut, Func, Net, Near, Far, ObjEnd, ChrEnd, Turned, Dead, Hp, Hurt, Struck, Fire, Broke, Dialog, Call, Custom, Msg };
	struct FReg { EOn K = EOn::Call; int32 Id = 0, Who = 0, Obj = 0, Help = 0, Par = 0; FString Fn, Check; float Dist = 0, Sec = 0, Acc = 0;   FVector Off = FVector::ZeroVector; bool bUsed = false, bOnce = false, bIn = false, bGone = false, bTold = false, bNet = false; };
	struct FStart { int32 Id, Par, P3; bool bCustom;   TArray<TSharedPtr<FReg>> L; };
	TArray<TSharedPtr<FReg>> Hears(int32 Id, int32 Par, bool bC) const { TArray<TSharedPtr<FReg>> L; for (const auto& R : Regs) if (!R->bGone && R->Id == Id && (bC ? R->K == EOn::Custom : R->K == EOn::Call && R->Par == Par)) L.Add(R); return L; }
	struct FPar { int32 Ev = 0, Obj = 0, P3 = 0; bool bNet = false; int32 By = 0; }; int32 NoNet = 0, NetBy = -1; bool bGauged = false; TMap<FString, double> Ran;

	struct FBody { int32 Chr = 0; FString Fn; float Hp = 0, Rate = 1, Shot = 1; bool bOnce = false, bArmed = true, bUsed = false; TArray<FString> Bones, Ignore; };
	TMap<int32, FBody> Bodies; TArray<int32> BodyDue; float BodyRate(ADsFighter* V, const FVector& Where, float H, bool bShot); bool bIn12 = false;

	struct FJr { int32 State = 4, Dmy = -1, Reserve = -1; double Wait = 0; float Fall = 0, Slide = 0, Rest = 0; };
	typedef TFunction<FDsVal(const TArray<FDsVal>&)> FDo;
	void Verbs(); void VerbsPeople(); void VerbsPhalanx(); void VerbsWorlds();   void VerbsStatue();
	void Put(EOn K, const TArray<FDsVal>& A, int32 Who, int32 Obj, int32 Fn, int32 Once, TFunctionRef<void(FReg&)> More); void Fire(TSharedPtr<FReg> R, int32 Obj = 0, int32 P3 = 0); void Call(const FString& Fn, const FPar& P);
	bool Inside(int32 Region, const FVector& At, float More = 0) const; void Poll(float Dt); void Phalanx(float Dt); void Film(float Dt);   void Leave(FName Map, FName At, float In = 0.6f);
	bool Same(int32 Asked, const ADsFighter* V) const; void Hurt(ADsFighter* V, ADsFighter* By, float N, bool bFire); static bool Attr(int32 A); static FVector FeetOf(const ADsFighter* V);
	FDsLua Lua; TMap<FString, FDo> Do; TArray<TSharedPtr<FReg>> Regs; TArray<FStart> Starts; FPar Now; int32 Repeat = 0; FString MapName; TMap<int32, FString> Texts; TSet<FString> Missing; bool bBegun = false; bool bRevivesItself = false;
	int32 Owed = 0; TSet<int32> Clears;
	UPROPERTY() TMap<int32, TObjectPtr<ADsObj>> Objs;
	const FDsMapData* M = nullptr; double Ignore = 0; TMap<int32, int32> Corpses;
	TMap<int32, FJr> Jrs; int32 TempJr = 0, ReturnMax = 3; bool bJrsRun = false; float SwapRest = 0; TArray<FVector> CorePts; TArray<FQuat> CoreTurn; int32 Green = 0; float GreenIn = 0; void NeckGlow(float Dt); bool OverNeck(int32 k) const { return CorePts.IsValidIndex(k) && CorePts[k].Z > 180; } TArray<FIntVector4> Beside; void Swap(float Dt, const FTransform& X);
	UPROPERTY() TObjectPtr<class ADsFilm> Film_; int32 FilmId = 0, FilmEv = 0; float FilmT = 0, FilmL = 0; FDelegateHandle OnHurt, OnSweep; float Leaving = -1; FName LeaveTo, LeaveAt; bool bStonePage = false;   float Hall = -1; FString HallFn; int32 Loot = 0;
	  int32 LastInit = 0, ClearBonus = 0;
};
