#pragma once
#include "CoreMinimal.h"
#include "Components/CapsuleComponent.h"
#include "DsFighter.h"
#include "DsLua.h"
#include "DsEach.h"
#include "DsEnemy.generated.h"

struct FDsGoal { int32 Id = 0; float Life = -1, T = 0; TArray<FDsVal> P;   FString Name; bool bStarted = false; float Yaw0 = 0; double N(int32 I, double D = 0) const { return P.IsValidIndex(I) ? P[I].N : D; }   bool B(int32 I) const { return P.IsValidIndex(I) && P[I].N != 0; } };

UCLASS()
class NEXUSUE_API ADsEnemy : public ADsFighter
{
	GENERATED_BODY()
public:
	ADsEnemy(const FObjectInitializer& I);
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void Take(const FDsBlow& B, ADsFighter* From, const FVector& Where) override;
	virtual void Points(int32 Judge, TArray<FSeg>& Out) const override; TMap<int32, TPair<FName, FVector>> Dmy;
	virtual FDsBlow BlowFor(int32 Judge) override;
	  virtual int32 Held(int32 K) const override;
	virtual void Fire(int32 Judge) override;
	  bool PairLives() const;
	virtual void Die(ADsFighter* By) override; virtual bool CanLimp() const override { return !bBoss && Chr != TEXT("c5000"); }
	virtual void Blocked(ADsFighter* By, bool bBroken) override;
	  virtual void HitLanded(ADsFighter* On, bool bBlocked) override { bLanded = true; if (bBlocked && On && On->bRepels) Told |= 1u << 17;   }
	  virtual void Heard(ADsFighter* By, int32 What) override;
	virtual FVector GuardCut() const override;
	virtual float GuardStam() const override;
	virtual int32 GuardLevel() const override; virtual int32 GuardFloor(int32 Lvl) const override; virtual FVector2f PushRate(bool bBlock) const override; virtual bool NoHurt0() const override;
	virtual FVector Defence() const override; virtual FVector DefenceTo(const FDsBlow& B) const override;
	  virtual FVector Taken() const override { return FVector(1) / Ngp.Def.ComponentMax(FVector(0.01)); }
	  FDsNgp Ngp;

	void Init(const FString& InChr, int32 NpcId, const FVector& Home, float HomeYaw);
	virtual int32 Made() const override; uint32 Nid = 0; int32 NpcId = 0; const FDsNpc* Info = nullptr;
	TWeakObjectPtr<ADsFighter> Target; FVector HomePos = FVector::ZeroVector; float HomeYaw = 0;
	bool bFreed = false, bStands = false; float Settled = 0; bool bOldDead = false, bAwake = false, bAlert = false, bBoss = false; float Sleep = 0; double Awaited = -1;     void Unseen(bool b); struct FHid { TWeakObjectPtr<USceneComponent> C; bool bSeen = false, bTick = false; }; TArray<FHid> Hid;   bool bBare = false;   bool bSlowly = false;
	TArray<FDsGoal> Goals;

	int32 Team0 = 0, EventLoop = -1, EventStay = -1, EventFlinch = -1, Speak = 0, GoalState = -1, RouteAt = 0; bool bLogic = true, bStuck = false, bRides = false, bFirm = false, bDeaf = false, bAway = false, bArena = false, bBeyond = false, bAsked = false, bPartAsked = false; FString HomePart; int32 Leak[2] = { 0, 0 }, LeakOn = 0; float LeakIn = 0; void Leaks(const FString& M); int32 ThrowSec = 0; TArray<TPair<double, FVector>> WasAt; TArray<int32> Beside; TMap<int32, int32> Asked; FVector EventAt = FVector::ZeroVector; TArray<FVector> Route;

	  TMap<int32, int32> Command;   TWeakObjectPtr<ADsFighter> EventWho;   float EventNear = 330;
	int32 RouteKind = 0, RouteDir = 1, OrderNr = -1; bool bRouteSelf = true, bFalls = false, bLeap = false; FVector Born = FVector::ZeroVector, StillAt = FVector::ZeroVector; double OrderT = 0, FallTop = 0; float StillFor = 0;   double RoundAt = -1; TArray<FDsGoal> Orders;
	  int32 Pose = -1, PoseAt = 0; bool Posed(); bool PoseDies(); void PoseLies();
	void OwnRoute(); void NextPoint(); bool Spot(int32 T, FVector& P) const; bool Rounds(float Dt); bool Order(float Dt); void RunOrder(float Dt); bool FallsDown(float Dt);
	  int32 Laid = 0;
	  int32 Mind = 0;
	  void Add(const FString& File); void Seller();
	  void Away(bool b, bool bHome = true);
	  void EventGoal(int32 Id, float Life, bool bWalk = false);

public:
	  void DispMask(int32 Bits); void Shed(USkeletalMeshComponent* C); TArray<TWeakObjectPtr<AActor>> Shedded;

	virtual bool Seize(ADsFighter* V) override;
	void ScriptActivate(); bool Tell(uint32 What);
	bool CanSee(const ADsFighter* V) const;   FString SightOf(const ADsFighter* V) const;

	  int32 Aware = 0;

	struct FKnown { TWeakObjectPtr<ADsFighter> Who; bool bFight = false, bFirst = false, bHeld = false; float Gone = 0, Hit = 0, First = 0; double Worth = 0; }; TArray<FKnown> Known;
	  FVector HeardAt = FVector::ZeroVector; float HeardFor = 0, LookIn = 0;   TWeakObjectPtr<ADsFighter> Chosen;
	  bool Stirred() const { return bAlert || (Info && ((Aware == 1 && Info->ToCaution) || (Aware == 2 && Info->ToFind))); }
protected:
	virtual int32 ClipFor(int32 MoveId) const;   virtual int32 Strike(int32 Order) { return ClipFor(Order); }
private:
	void Think(float Dt); void Sense(float Dt); void Look(); void Listen();   void Plan(); void EndFight(); void Common(); void Own(uint32 What); const TPair<FString, FString>* Wit() const; bool HelpNear(float Dist) const; uint32 WitTold = 0; int32 WaitGoal = 0, Later = 0; bool bRuns = false, bHelps = false, bWings = false, bAir = false; FVector FixedAt = FVector::ZeroVector; float Rise = 0, LowFor = 0, HighFor = 0; void Wing(bool b); double Below(double Far) const; void Landing(); bool Winged(float Dt); bool Wings(FDsGoal& G, float Dt); bool Fly(const FVector& To, const FVector& Look, bool bWalk, float Dt); double HurtAt = -99, HelpIn = 0;   bool RunGoal(float Dt);   void Unfold();   void Drop();
	  bool Downed(); int32 Down = 0;
	FDsVal Ask(int32 Obj, const FString& M, const TArray<FDsVal>& A); FDsVal Script(const TCHAR* Part); FDsVal RunLua(const FString& Function); void Simple(int32 Id, float Life, std::initializer_list<double> P);
	  void Walk(const FVector& To, const FVector& Look, bool bWalk, float Dt);   void Walk(const FVector& To, const FVector& Look, int32, bool bWalk, float Dt) { Walk(To, Look, bWalk, Dt); } void Stand(float Dt, bool bLook);

 int32 MoveSet = 0; bool bSetUp = false; void Sets() { if (bWings) { MoveSet = bAir ? 0 : 1; return; } if (bGuard != bSetUp) { bSetUp = bGuard; MoveSet = bGuard ? 1 : 0; } }
	  int32 Pas(int32 Side, bool bWalk) const; int32 Rest() const;

	bool PlaceOf(int32 T, int32 Dir, float Metres, FVector& Out) const; FVector Feet() const { return GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()); }
	  bool Ground(const FVector& Dir, float Metres) const;
	  int32 MapPart = 0, Rank = -1; static void Ranks(UWorld* W);
	  struct FZone { int32 A = -1, B = -1, Dir = 0, Region = -1; float Angle = 360, Dist = 0; }; TMap<int32, FZone> Zones; bool InZone(int32 Key) const;
	  TArray<int32> Recs;   bool bReplan = false, bPlanned = false, bShield = false;
	  float SubLife = -1, HurtSum = 0;   TArray<FString> Over;
	FVector Next(const FVector& To); float Gap(const ADsFighter* V) const;
	  bool Striking() const { return !bLoopCur && Cur >= 0 && Cur == StruckCur; }

	bool MindOpen() const { return Mv && !bLoopCur && Cur >= 0 && (FDsMove::In(Mv->Ai.X >= 0 ? Mv->Ai : Mv->Next, Now()) || FDsMove::In(Mv->Move, Now())); }
	  bool ComboOpen() const { return Striking() && MindOpen(); }
	  bool WalkOpen() const { return Mv && !bLoopCur && FDsMove::In(Mv->Move, Now()); }
	  int32 TeamCount(int32 Type, int32 T, float Dist) const;
	bool bLanded = false; double StruckAt = -1; int32 Strikes = 0, StruckCur = -1;
	int32 InsertAt = -1;   uint32 Event = 0, Told = 0;
	  float Noticed = 0, React = 0; bool bCaught = false, bBroke = false; TArray<FDsVal> SubPar;
	  bool Barred(const FVector& Dir, float Dt); float BarAt = 0; bool bBar = false; FVector BarDir = FVector::ZeroVector;
	 float Timers[8] = {}; double Numbers[16] = {}; FVector PathAt = FVector::ZeroVector, PathTo = FVector::ZeroVector; float PathAge = 99;   bool bNoWay = false;
private:
	float DistTo(const ADsFighter* V) const { return V ? FVector::Dist(GetActorLocation(), V->GetActorLocation()) / 100.f : 999; }
	float IdleTimer = 0, StamRec = 10; int32 Var = 0;   float StuckFor = 0; bool bSmash = false, bWalled = false; int32 Blows = 0; FVector BlowAt = FVector(1e9);   int32 Stepped = -1; void Steps(const FVector& At);
	TArray<int32> ShownMask;
	  TArray<TPair<int32, TWeakObjectPtr<USkeletalMeshComponent>>> Masked;
public:
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> PartMeshes;
private:
	UPROPERTY() TArray<TObjectPtr<USkeletalMeshComponent>> SkinParts;
};
DS_EACH(ADsEnemy);
