#pragma once
#include "DsFlags.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "DsLua.h"
#include "DsWords.h"
#include "DsData.generated.h"
class UAnimSequence; class USkeletalMesh; class UStaticMesh; class UTexture2D; class UMaterialInterface;

struct FDsHit { float S = 0, E = 0; int32 J = 0;   int32 Slot = 0; };

struct FDsMove
{
	TArray<FDsHit> Hits, Shots; FVector2f Inv{ -1, -1 }, Roll{ -1, -1 }, Next{ -1, -1 }, Move{ -1, -1 }, Parry{ -1, -1 }, Hold{ -1, -1 };
	  FVector2f Guard{ -1, -1 };
	  FVector2f Ai{ -1, -1 };
	static bool In(const FVector2f& W, float T) { return W.X >= 0 && T >= W.X && T <= W.Y; }
	static bool After(const FVector2f& W, float T) { return W.X >= 0 && T >= W.X; }
};
struct FDsPair { int32 Of = 0; FVector2f At = FVector2f(0); float Yaw = 0, Hurt = -1, Free = -1, Limp = -1, Dead = -1; };
struct FDsAtk { float Phys = 0, Mag = 0, Fire = 0, Stam = 0, CP = 0, CM = 0, CF = 0, CS = 0, Push = 0, Rad = 0.3f; int32 Lvl = 1, Poise = 0;   float Rep = 0, CRep = 0, RDef = 0, CSa = 0;   int32 Cancel = 0; bool bNoGuard = false;   float PushT = 0, PushDec = 0; bool bPushAll = false; TArray<FVector> Shape;   };

struct FDsShot { int32 Atk = 0, Next = -1; float Life = 5, Dist = 0, GIn = 0, GOut = 0, V0 = 10, R = 0.1f; TArray<int32> Se; };

struct FDsSp { float Fire = 0, Mag = 0, Phys = 0; int32 Fx = 0, Info = 0; };

struct FDsNgp { float Hp = 1, Stam = 1, Souls = 1, Mp = 1, StamMax = 1; FVector Atk = FVector(1), Def = FVector(1), AtkRate = FVector(1), Regist = FVector(1); };
struct FDsBeh { int32 Atk = 0; float Stam = 0; int32 Ref = 0;   int32 Type = 3; };
struct FDsNpc
{
	FString Name; int32 Id = 0, Var = 0, Goal = 0, Aoff = 0, Team = 0, Souls = 0; float Hp = 100, Stam = 100, StamRec = 10, Turn = 180, H = 1.5f, R = 0.4f, Def = 80, DefM = 80, DefF = 80,   DefKind[3] = { 0, 0, 0 }, GP = 50, GM = 0, GF = 0, GS = 0, Poise = 0,   PoiseT = 0, PoiseUp = 0,   PushCut = 0, PushGuard = 0,   FallCut = 0;
	  int32 GuardLv = 0; bool bNoHurt0 = false;
	  TArray<int32> Sp;   int32 ClearSp = 0;
	float Eye = 20, EyeX = 120, Ear = 0.1f, Start = 20, Home = 65, MaxHome = 75,   BatHome = 15, Forget = 600, Near = 2, Mid = 5, Far = 10, Out = 20; TArray<int32> Lots, Mask;

 int32 Think = 0, Weight = 25, Gait[3] = { 100, 102, 100 };

	float EyeUp = 60, EyeSide = 60, Nose = 0, Cut = 0, SeeFor = 20, HearFor = 10, IdleLife = 5; int32 ToCaution = 2, ToFind = 2, CautionGoal = 0, FindGoal = 0, Smash = -1;   float WallHome = 0;
};

struct FDsGait { int32 Stay = 0, Walk[4] = { 200, 201, 202, 203 }, Dash[4] = { 500, 501, 502, 503 }, Turn[4] = { 602, 603, 604, 605 }; };
struct FDsWep { FString Name, Img; int32 Id = 0, Model = 0, Cat = 0, Mot = 23, One = 0, Two = 10, Var = 0; float Wt = 0, Phys = 0, Mag = 0, Fire = 0, St = 0, GP = 0, GM = 0, GF = 0, GS = 0,   Sa = 0, Rep = 0, GRep = 0, C[4] = {}, R[4] = {},   Grow = 0,   PushGuard = 0, PushBack = 0; int32 GuardLv = 0; bool bGuard = false, bParry = false, bMagic = false, bMiracle = false, bRight = true, bLeft = true; };
struct FDsArm { FString Name, Img; int32 Id = 0, Slot = 0, Model = 0, Sex = 3; float Wt = 0, Phys = 0, Mag = 0, Fire = 0, Slash = 0, Blow = 0, Thrust = 0, Bleed = 0, Poison = 0, Plague = 0,   PushCut = 0; };
struct FDsGood { FString Name, Img, Desc, Info; int32 Id = 0, Type = 0, Anim = 0, Ref = 0, Max = 99; float Wt = 0; bool bUse = false; TMap<FString, float> Fx; float F(const TCHAR* K) const { const float* V = Fx.Find(K); return V ? *V : 0; } };
struct FDsRing { FString Name, Img, Desc, Info; int32 Id = 0; };
struct FDsClass { FString Name; int32 Stat[8] = {}; TMap<FString, int32> Gear; };
struct FDsPlace { FString Name; int32 Npc = 0, Ent = 0, Talk = 0, Stay = 0; FVector Pos = FVector::ZeroVector; float Yaw = 0; TArray<int32> Lots; FVector Dim = FVector::ZeroVector; int32 Shape = 0; };
struct FDsLot { int32 Cat = 15, Id = 0, Num = 0, W = 0; };

struct FDsPerson { FString Name, Head; int32 Ent = 0, Npc = 0, Talk = 0, Team = 0, Stat[8] = { 10, 10, 10, 10, 10, 10, 10, 10 }, Right = 0, Left = 0, Arm[4] = {}, Idle = 0, Stay = -1, Flinch = -1,   Draw = 0; bool bFemale = false, bBody = false; FVector Atk = FVector(1), Cut = FVector(1), Dfn = FVector(1); float End = 1; };
struct FDsSale { int32 Row = 0, Type = 0, Id = 0, Price = 0, Left = -1; };
struct FDsMapData { TArray<FDsPlace> Enemies, Treasure, Points,   Dummies; TArray<FVector3f> V; struct FTri { int32 I[3]; int32 N[3]; }; TArray<FTri> Tri; TArray<FVector> Mid;   TArray<float> Wide;   TArray<FVector3f> Door; TArray<float> DoorW; };
enum EDsCat : int32 { DsWeapon = 0, DsArmour = 1, DsRing = 2, DsGoods = 4, DsNone = 15 };

enum EDsStat : int32 { DsVit, DsWil, DsEnd, DsStr, DsDex, DsMag, DsFai, DsLuc };

struct FDsFace
{
	enum { IrisA, IrisB, HairC, SideC, MustC, ChinC, BrowC, TeethC, SkinC, Cols }; enum { Slides = 28 };
	int32 Part[6] = { 0, 0, 0, 0, 0, 0 }, Tone = 3, Iris = 0, Hair = 0, Side = 0, Must = 0, Chin = 0, Brow = 0, Teeth = 0, Decal[4] = { 0, 0, 0, 0 }, Preset = -1;
	float Slide[Slides] = {}, Glow = 0, Turn[4] = { 0, 0, 0, 0 }; FVector3f Col[Cols], At[4];
	FDsFace() { for (FVector3f& C : Col) C = FVector3f(25, 0.5f, 0.05f); Col[SkinC] = Col[TeethC] = FVector3f(0, 0, 1); for (FVector3f& A : At) A = FVector3f(0, 0.25f, 0.5f); }

	void Take(int32 Gender, int32 I, int32* Voice = nullptr, int32* Walk = nullptr);
	FString Text() const; bool Read(const FString& S); TMap<FName, float> Shapes(bool bFemale) const;
	FLinearColor Colour(int32 C) const { return FLinearColor(FMath::Fmod(Col[C].X, 360.f), Col[C].Y, Col[C].Z).HSVToLinearRGB(); }
};

struct FDsSave
{
	bool bStarted = false, bSoulForm = false; int32 Class = 1; int32 Stat[8] = { 10, 11, 11, 14, 10, 10, 11, 7 }; int32 Souls = 0; TMap<int32, int32> Goods; TArray<int32> Weps, Arms, Rings;

	int32 Gender = 0;
	int32 Voice = 0, Walk = 0; FDsFace Face;
	FString Name = DSWX(E7F8F158, ccct);
	int32 R[2] = { 0, 0 }, L[2] = { 0, 0 }, CR = 0, CL = 0, Arm[4] = { 0, 0, 0, 0 }, Ring[2] = { 0, 0 }, Spell = 0;   TArray<int32> Known, Mem; TArray<int32> Belt; int32 At = 0; TSet<FString> Taken; FString StainMap; FVector StainPos = FVector::ZeroVector; int32 StainSouls = 0;
	float Hp = -1, Mp = -1;
	  FDsFlags Flags; TMap<int32, int32> Counts;
	  int32 Tend[5] = {}, Wait[5] = {}, Own = 0, OwnWait = 0;

	TArray<int32> BoxWeps, BoxArms, BoxRings; TMap<int32, int32> BoxGoods;
	  TMap<int32, int32> Wear, Sold;
	FString Deal; TArray<int32> DealGive, DealGet;

	int32 Clears = 0, ClearState = 0; bool bClearItem = false;
	  int32 GoodEnds = 0, BadEnds = 0;
	  FString Map, Arrive; FVector4 Place = FVector4(0, 0, 0, 0); int32 Level() const { int32 S = 0; for (int32 V : Stat) S += V; return S - 80; }
};

namespace Ds
{
	extern TMap<int32, FDsNpc> Npc; extern TMap<int32, FDsAtk> Atk, PAtk; extern TMap<int32, TMap<int32, FDsBeh>> NBeh, PBeh; extern TMap<int32, FDsShot> Shot;   extern TMap<FString, TMap<int32, int32>> Alias; extern TMap<FString, TMap<int32, FDsMove>> Moves; extern TMap<int32, FDsSp> Sp;   extern TMap<int32, FDsNgp> Ngp;
	extern TMap<int32, TArray<FDsLot>> Lots; extern TMap<int32, FDsWep> Wep; extern TMap<int32, FDsArm> Arm; extern TMap<int32, FDsGood> Good; extern TMap<int32, FDsRing> Ring; extern TArray<FDsClass> Classes; extern TArray<FDsSale> Shop; extern TMap<int32, int32> GoodShot;
	extern TMap<FString, FDsMapData> Maps; extern FDsSave Save; extern FDsLua Lua; extern TMap<int32, TPair<FString, FString>> Minds;
	extern TMap<int32, FDsPerson> People; extern TMap<int32, TPair<FDsLot, int32>> Fixed;

 extern TMap<FString, FDsPerson> PeopleAt; FString ScopeOf(const FString& Map); const FDsPerson* Person(int32 Ent, const UObject* Where);
	  int32 WorldOf(const FString& Map);
	  bool Tendency(int32 Test, const FString& Map); void Killed(int32 NpcId, const FString& Map); void DiedInBody(const FString& Map); void Arrived();
	void Load(); void Store(); void Restore();   FString SaveFile(); void Begin(int32 Class, bool bStore = true);
	  void NewCycle();
	  float NgpFactor();
	float Curve(int32 Row, float X);
	float MaxHp(); float FullHp(); float MaxMp(); float MaxStam(); int32 LevelCost(); float Burden(); float MaxBurden(); float MaxItemBurden(); float WeightOf(int32 C, int32 Id); float Carried(); int32 Discovery();

	FVector BaseDefence();

	FVector BaseResist();

	float Hurt(float Attack, float Defence);
	  int32 NoiseRow(const FString& Chr, int32 Clip, float Time); FVector2f NoiseSize(int32 Row); bool Clanks(int32 Armour);
	  void GuardRules(int32 Row, FDsAtk& A, bool bPc = false);   int32 GuardFloor(int32 Lvl, int32 Mot, bool bTwo); bool Weak(const FString& Chr, int32 Clip, float Time);   bool Firm(const FString& Chr, int32 Clip, float Time); bool Soft(const FString& Chr, int32 Clip, float Time);   bool NoTurn(const FString& Chr, int32 Clip, float Time, const FVector2f& One);

	FVector Rating(const FDsWep& W, bool bBoth = false);   float Grip(const FDsWep& W, int32 I, bool bBoth = false);   int32 Hits(int32 Id);
	FDsLot Roll(int32 Lot);
	FString NameOf(int32 Cat, int32 Id); FString ImgOf(int32 Cat, int32 Id); FString Lore(int32 Cat, int32 Id);
	void Give(int32 Cat, int32 Id, int32 Num);

	bool Route(const FDsMapData& M, const FVector& A, const FVector& B, TArray<FVector>& Out);   FVector OnTri(const FDsMapData& M, int32 I, const FVector& P);
	const FDsPair* PairOf(const FString& Chr, int32 Key);
	const FDsMove* MoveOf(const FString& Chr, int32 Key);   int32 Real(const FString& Chr, int32 Key);
	extern TMap<int32, FDsGait> Gaits;   int32 BlockAt(const FString& Map, const FVector& Place);
	FString MapName(const UWorld* W);   FString PlaceName(const FString& Map);

	enum EUpgPath : int32 { UpNormal = 0, UpQuality = 1, UpMercury = 2, UpSharp = 3, UpFatal = 4, UpCrescent = 5, UpDragon = 6, UpCrushing = 7, UpBlessed = 8, UpSticky = 9, UpCount = 10 };
	struct FUpgCost { int32 Souls = 0; int32 Stone = 0; int32 StoneNum = 1; };
	FUpgCost UpgradeCost(int32 WepId, EUpgPath Path, int32 ToLevel);
	int32 UpgradeResult(int32 WepId, EUpgPath Path, int32 ToLevel);
	bool CanUpgrade(int32 WepId, EUpgPath Path, int32 ToLevel);
	bool DoUpgrade(int32 WepId, EUpgPath Path, int32 ToLevel);
	TArray<TPair<EUpgPath, int32>> AvailableUpgrades(int32 WepId);
	FString PathName(EUpgPath P);
}

USTRUCT()
struct FDsClips { GENERATED_BODY() UPROPERTY() TMap<int32, TObjectPtr<UAnimSequence>> M; };

UCLASS()
class NEXUSUE_API UDsFiles : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	virtual void Initialize(FSubsystemCollectionBase& C) override;
	const TMap<int32, TObjectPtr<UAnimSequence>>& Clips(const FString& Name);
	  void StyleB(bool bAll);
	USkeletalMesh* Skin(const FString& Folder, const FString& Name); bool Has(const FString& Folder, const FString& Name) const;
	UStaticMesh* Solid(const FString& Folder, const FString& Name);
	UStaticMesh* Weapon(int32 Model);
	UTexture2D* Pic(const FString& Name);
	UTexture2D* UiTex(const FString& RelPath);
	  UTexture2D* Tex(const FString& Name);

	USkeletalMesh* Armour(int32 Model, int32 Slot, int32 Sex, bool bFemale);
	void ApplyMaterials(USkeletalMeshComponent* Comp);

	UMaterialInterface* LevelSurface(const FString& Name);

	void Dress(class UMeshComponent* Comp, const FString& Model);
	static UDsFiles* Get(const UObject* O);

	TSharedPtr<struct FStreamableHandle> Preload(const TArray<FString>& Kinds);
private:
	UPROPERTY() TMap<FString, FDsClips> Sets;
	UPROPERTY() TMap<FString, TObjectPtr<UObject>> Cache;
	UPROPERTY() TMap<FString, TObjectPtr<UTexture2D>> TexCache;
	TMap<FString, FSoftObjectPath> Where;
};
