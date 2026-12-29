#include "CoreMinimal.h"
#include "DsGuest.h"
#include "DsOnline.h"
#include "Animation/AnimSequence.h"
#include "Components/MeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "DsEvents.h"
#include "DsData.h"
#include "DsLua.h"
#include "DsField.h"
#include "DsMagic.h"
#include "DsBreak.h"
#include "DsEnemy.h"
#include "DsFighter.h"
#include "DsPlayer.h"
#include "DsWorld.h"
#include "TimerManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

typedef const TArray<FDsVal>& FAW;
static double NW(FAW A, int32 I, double D = 0) { return A.IsValidIndex(I) ? A[I].N : D; }
static int32 IW(FAW A, int32 K, int32 D = 0) { return A.IsValidIndex(K) ? A[K].I() : D; }
static bool BW(FAW A, int32 K) { return A.IsValidIndex(K) && A[K].N != 0; }
static FString SW(FAW A, int32 K) { return A.IsValidIndex(K) ? A[K].S : FString(); }

FString DsWorldsKit(int32 Sfx)
{
	const FString Named = ADsField::Named(Sfx); if (!Named.IsEmpty()) return Named;
	static TMap<int32, FString> ByNr; static bool bRead = false;
	if (!bRead)
	{
		bRead = true;
		for (const TCHAR* F : { TEXT("fxg.txt"), TEXT("fxmore.txt"), TEXT("fxg_impact.txt"), TEXT("fxg_tk.txt"), TEXT("fxg_all.txt"), TEXT("fxg_scene.txt"), TEXT("fxg_magic.txt"), TEXT("fxg_blood.txt") })
		{
			TArray<FString> L; if (!FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data") / F))) continue;
			for (const FString& Ln : L)
			{
				FString Name; if (Ln.StartsWith(TEXT("K "))) Name = Ln.Mid(2); else if (Ln.StartsWith(TEXT("C g:"))) Name = Ln.Mid(4); else continue;
				int32 Sp; if (Name.FindChar(TEXT(' '), Sp)) Name.LeftInline(Sp); TArray<FString> Parts; Name.ParseIntoArray(Parts, TEXT("_"));
				for (int32 k = Parts.Num() - 1; k >= 0; --k)
				{
					FString P = Parts[k]; if (P.StartsWith(TEXT("f"))) P.RightChopInline(1); if (P.Len() < 5 || !P.IsNumeric()) continue;
					const int32 Nr = FCString::Atoi(*P); if (!ByNr.Contains(Nr)) ByNr.Add(Nr, Name); break;
				}
			}
		}
	}
	const FString* K = ByNr.Find(Sfx); return K ? *K : FString();
}

static FString DsWorldsLine(int32 Id)
{
	static TMap<int32, FString> Lines; static bool bRead = false;
	if (!bRead)
	{
		bRead = true; FString T; TSharedPtr<FJsonObject> J;
		if (FFileHelper::LoadFileToString(T, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/talk.json"))) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(T), J) && J)
		{
			const TSharedPtr<FJsonObject>* L = nullptr; if (J->TryGetObjectField(TEXT("lines"), L)) for (const auto& P : (*L)->Values) { const TSharedPtr<FJsonObject>* O = nullptr; FString S; if (P.Value->TryGetObject(O) && (*O)->TryGetStringField(TEXT("t"), S)) Lines.Add(FCString::Atoi(*P.Key), S); }
		}
	}
	const FString* S = Lines.Find(Id); return S ? *S : FString();
}

struct FDsEvBeh { int32 Ref = -1, Atk = 0, Bullet = 0; };
struct FDsEvShot { float T = 0; int32 Beh = 0, Dmy = 0; };
struct FDsEvData { TMap<int32, FDsEvBeh> Beh; TMap<int32, FDsAtk> Atk; TMap<int32, FDsShot> Shot; TMap<FString, TMap<int32, TArray<FDsEvShot>>> ObjShot; };
static const FDsEvData& DsEvData()
{
	static FDsEvData D; static bool bRead = false; if (bRead) return D; bRead = true;
	FString T; TSharedPtr<FJsonObject> J;
	if (!FFileHelper::LoadFileToString(T, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/evbeh.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(T), J) || !J) { UE_LOG(LogTemp, Warning, TEXT("Ds: evbeh.json could not be read")); return D; }
	auto Num = [](const TSharedPtr<FJsonObject>& O, const TCHAR* K, double Df = 0) { double V = Df; O->TryGetNumberField(K, V); return V; };
	const TSharedPtr<FJsonObject>* O = nullptr;
	if (J->TryGetObjectField(TEXT("beh"), O)) for (const auto& P : (*O)->Values) { const TArray<TSharedPtr<FJsonValue>>& A = P.Value->AsArray(); if (A.Num() < 3) continue; FDsEvBeh B; B.Ref = (int32)A[0]->AsNumber(); B.Atk = (int32)A[1]->AsNumber(); B.Bullet = (int32)A[2]->AsNumber(); D.Beh.Add(FCString::Atoi(*P.Key), B); }
	if (J->TryGetObjectField(TEXT("atk"), O)) for (const auto& P : (*O)->Values)
	{
		const TSharedPtr<FJsonObject> Q = P.Value->AsObject(); if (!Q) continue; FDsAtk A;
		A.Phys = Num(Q, TEXT("phys")); A.Mag = Num(Q, TEXT("mag")); A.Fire = Num(Q, TEXT("fire")); A.Stam = Num(Q, TEXT("stam")); A.CP = Num(Q, TEXT("cp")); A.CM = Num(Q, TEXT("cm")); A.CF = Num(Q, TEXT("cf")); A.CS = Num(Q, TEXT("cs"));
		A.Push = Num(Q, TEXT("push")); A.Rad = Num(Q, TEXT("rad")); A.Lvl = (int32)Num(Q, TEXT("lvl")); A.Poise = (int32)Num(Q, TEXT("poise")); A.Rep = Num(Q, TEXT("rep")); A.CRep = Num(Q, TEXT("crep")); A.RDef = Num(Q, TEXT("rdef")); A.CSa = Num(Q, TEXT("csa"));
		const TArray<TSharedPtr<FJsonValue>>* H = nullptr; if (Q->TryGetArrayField(TEXT("h"), H)) for (const auto& V : *H) { const auto& X = V->AsArray(); if (X.Num() >= 3) A.Shape.Add(FVector(X[0]->AsNumber(), X[1]->AsNumber(), X[2]->AsNumber())); }
		Ds::GuardRules(FCString::Atoi(*P.Key), A); D.Atk.Add(FCString::Atoi(*P.Key), A);
	}
	if (J->TryGetObjectField(TEXT("bullet"), O)) for (const auto& P : (*O)->Values)
	{
		const TSharedPtr<FJsonObject> Q = P.Value->AsObject(); if (!Q) continue; FDsShot B;
		B.Atk = (int32)Num(Q, TEXT("atk")); B.Next = (int32)Num(Q, TEXT("next"), -1); B.Life = Num(Q, TEXT("life")); B.Dist = Num(Q, TEXT("dist")); B.GIn = Num(Q, TEXT("gi")); B.GOut = Num(Q, TEXT("go")); B.V0 = Num(Q, TEXT("v0")); B.R = Num(Q, TEXT("r"));
		D.Shot.Add(FCString::Atoi(*P.Key), B);
	}
	if (J->TryGetObjectField(TEXT("objshot"), O)) for (const auto& P : (*O)->Values)
	{
		const TSharedPtr<FJsonObject> Q = P.Value->AsObject(); if (!Q) continue; TMap<int32, TArray<FDsEvShot>>& Mv = D.ObjShot.Add(P.Key);
		for (const auto& K : Q->Values) { TArray<FDsEvShot>& L = Mv.Add(FCString::Atoi(*K.Key)); for (const auto& V : K.Value->AsArray()) { const auto& X = V->AsArray(); if (X.Num() < 3) continue; FDsEvShot S; S.T = X[0]->AsNumber(); S.Beh = (int32)X[1]->AsNumber(); S.Dmy = (int32)X[2]->AsNumber(); L.Add(S); } }
	}
	UE_LOG(LogTemp, Display, TEXT("Ds: evbeh.json: %d behaviours, %d attacks and %d bullets more, %d things that shoot"), D.Beh.Num(), D.Atk.Num(), D.Shot.Num(), D.ObjShot.Num());
	return D;
}
static void DsEvJoin() { const FDsEvData& D = DsEvData(); for (const auto& P : D.Atk) if (!Ds::Atk.Contains(P.Key)) Ds::Atk.Add(P.Key, P.Value); for (const auto& P : D.Shot) if (!Ds::Shot.Contains(P.Key)) Ds::Shot.Add(P.Key, P.Value); }

struct FDsGenDef { int32 Id = 0, Max = 1, Limit = -1, MinW = 1, MaxW = 1, Init = 0; float T0 = 30, T1 = 30; TArray<FVector> Pts; TArray<float> Yaw; TArray<int32> Parts; };
static const TArray<FDsGenDef>& DsGenDefs(const FString& Map)
{
	static TMap<FString, TArray<FDsGenDef>> All; static bool bRead = false; static const TArray<FDsGenDef> None;
	if (!bRead)
	{
		bRead = true; FString T; TSharedPtr<FJsonObject> J;
		if (FFileHelper::LoadFileToString(T, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/gen.json"))) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(T), J) && J)
			for (const auto& P : J->Values) for (const auto& V : P.Value->AsArray())
			{
				const TSharedPtr<FJsonObject> Q = V->AsObject(); if (!Q) continue; FDsGenDef G; double N = 0;
				if (Q->TryGetNumberField(TEXT("id"), N)) G.Id = (int32)N; if (Q->TryGetNumberField(TEXT("max"), N)) G.Max = (int32)N; if (Q->TryGetNumberField(TEXT("limit"), N)) G.Limit = (int32)N;
				if (Q->TryGetNumberField(TEXT("min"), N)) G.MinW = (int32)N; if (Q->TryGetNumberField(TEXT("maxw"), N)) G.MaxW = (int32)N; if (Q->TryGetNumberField(TEXT("init"), N)) G.Init = (int32)N;
				if (Q->TryGetNumberField(TEXT("t0"), N)) G.T0 = N; if (Q->TryGetNumberField(TEXT("t1"), N)) G.T1 = N;
				const TArray<TSharedPtr<FJsonValue>>* L = nullptr;
				if (Q->TryGetArrayField(TEXT("points"), L)) for (const auto& X : *L) { const auto& C = X->AsArray(); if (C.Num() < 4) continue; G.Pts.Add(FVector(C[0]->AsNumber(), C[1]->AsNumber(), C[2]->AsNumber())); G.Yaw.Add(C[3]->AsNumber()); }
				if (Q->TryGetArrayField(TEXT("parts"), L)) for (const auto& X : *L) G.Parts.Add((int32)X->AsNumber());
				All.FindOrAdd(P.Key).Add(G);
			}
		else UE_LOG(LogTemp, Warning, TEXT("Ds: gen.json could not be read"));
	}
	const TArray<FDsGenDef>* L = All.Find(Map); return L ? *L : None;
}

#define VERBW(Name) if (!Do.Contains(TEXT(Name))) Do.Add(TEXT(Name)) = [=, this](FAW A) -> FDsVal

void ADsEvents::VerbsWorlds()
{

	struct FMine { int32 Kind = 0, Obj = 0, Dmy = 0, Atk = 0, Mask = 0, Who = 0, Tgt = 0; float Rad = 0, Life = -1, Age = 0, Dist = 0, Ang = 0, Every = 0, Again = 1; FVector Last = FVector::ZeroVector; bool bIn = false, bHad = false; TSharedPtr<FReg> R; TSet<TWeakObjectPtr<ADsFighter>> Met; };
	struct FTalkW { int32 Who = 0, Talk = 0, Page = 0; bool bValid = true; };
	struct FWState
	{
		TArray<TSharedPtr<FMine>> Mine; TMap<int32, TArray<TPair<int32, int32>>> ObjFx; TMap<int32, int32> CamFx; TMap<int32, FTalkW> Talks; TMap<TWeakObjectPtr<ADsFighter>, uint8> Guard;
		TSet<int32> NoBreak, NoHide, NoCollect; int32 Party = 0, SaidBy = 0; bool bLongSword = false; TSet<FString> Told;

		struct FGen { FDsGenDef D; bool bOn = false; float Wait = -1; int32 Made = 0; TArray<int32> Events; };
		TMap<int32, FGen> GenL; bool bGenUp = false; TArray<TWeakObjectPtr<ADsEnemy>> Made;

		TMap<int32, int32> Ballista; int32 BeastLeft = -1; TMap<int32, TArray<int32>> Hung; int32 LeechSet = 0;
	};
	enum : int32 { KHarm = 1, KJustIn = 2, KAngle = 3, KTreasure = 4 };
	TSharedPtr<FWState> W = MakeShared<FWState>();

	auto Todo = [W](const TCHAR* Verb, const FString& What) { const FString K = FString(Verb) + What; if (W->Told.Contains(K)) return; W->Told.Add(K); UE_LOG(LogTemp, Display, TEXT("Ds: %s %s: not in the port yet"), Verb, *What); };
	auto Forward = [this](const TCHAR* Verb, const TArray<FDsVal>& Args) -> FDsVal { const FDo F = Do.FindRef(Verb); return F ? F(Args) : FDsVal(); };

	auto AddMine = [this, W](int32 Kind, int32 Id, const FString& Fn, bool bOnce) -> TSharedPtr<FMine>
	{
		if (Flag(Id) && !Repeat) return nullptr;
		TSharedPtr<FReg> R = MakeShared<FReg>(); R->K = EOn::Msg; R->Id = Id; R->Who = 0; R->Fn = Fn; R->bOnce = bOnce; Regs.Add(R);
		TSharedPtr<FMine> M = MakeShared<FMine>(); M->Kind = Kind; M->R = R; W->Mine.Add(M); return M;
	};

	auto Guard = [W](ADsFighter* V, uint8 Bit, bool b) { if (!V) return; uint8& G = W->Guard.FindOrAdd(V); G = b ? (G | Bit) : (G & ~Bit); V->Soak = G ? 0.f : 1.f; };
	auto Blow = [](const FDsAtk& K) { FDsBlow B; B.Phys = K.Phys; B.Mag = K.Mag; B.Fire = K.Fire; B.Stam = K.Stam; B.Push = K.Push; B.Lvl = K.Lvl; B.bShot = true; B.Of(K); return B; };
	auto Sfx = [this, Todo](const TCHAR* Verb, int32 Nr, const FVector& At, const FRotator& Rot, USceneComponent* On) -> int32
	{
		const FString Kit = DsWorldsKit(Nr); if (Kit.IsEmpty() || !ADsField::Knows(this, Kit)) { Todo(Verb, FString::Printf(TEXT("effect %d"), Nr)); return 0; }
		return ADsField::Play(this, Kit, At, Rot, On);
	};

	DsEvJoin();

	auto Fling = [this, Todo](const TCHAR* Verb, ADsFighter* By, int32 Beh, const FVector& At, const FVector& To) -> bool
	{
		const FDsEvBeh* H = DsEvData().Beh.Find(Beh);
		if (H && H->Ref == 1)
		{
			const FDsShot* S = Ds::Shot.Find(H->Bullet); if (!S) { Todo(Verb, FString::Printf(TEXT("bullet %d of behaviour %d"), H->Bullet, Beh)); return false; }
			if (S->V0 > 0 && By) { ADsShot::Loose(By, H->Bullet, At, To, FVector::ZeroVector); return true; }
			const FDsShot* N = S->Atk > 0 ? nullptr : Ds::Shot.Find(S->Next); const int32 Ak = S->Atk > 0 ? S->Atk : N ? N->Atk : 0; const FDsAtk* K = Ds::Atk.Find(Ak);
			if (!K) { Todo(Verb, FString::Printf(TEXT("attack %d of bullet %d"), Ak, H->Bullet)); return false; }
			const float R = FMath::Max(50.f, (S->Atk > 0 ? S->R : N ? N->R : 0.f) * 100.f), Delay = S->Atk > 0 ? 0.f : FMath::Max(0.f, S->Life);
			const FDsAtk Kc = *K; TWeakObjectPtr<ADsFighter> Wb = By;
			if (Delay <= 0) Burst(At, R, Kc, By); else { FTimerHandle Th; GetWorldTimerManager().SetTimer(Th, FTimerDelegate::CreateWeakLambda(this, [this, At, R, Kc, Wb]() { Burst(At, R, Kc, Wb.Get()); }), Delay, false); }
			return true;
		}
		if (H && H->Ref == 0) { if (const FDsAtk* K = Ds::Atk.Find(H->Atk)) { Burst(At, 300, *K, By); return true; } }
		if (By && DsMagic::Shot(Beh)) { if (ADsSpell::Loose(By, Beh, At, To - At, nullptr, 1)) return true; }
		if (const FDsAtk* K = Ds::Atk.Find(Beh)) { Burst(At, 300, *K, By); return true; }
		Todo(Verb, FString::Printf(TEXT("spell / bullet %d"), Beh)); return false;
	};
	auto CastSpell = [Fling](const TCHAR* Verb, ADsFighter* By, int32 Id, const FVector& At, ADsFighter* Aim) -> bool
	{
		const FVector To = Aim ? Aim->Chest() : By ? At + By->GetActorForwardVector() * 1000 : At + FVector(0, 0, -100); return Fling(Verb, By, Id, At, To);
	};
	auto PlaceDmy = [this](int32 Id, int32 Dmy, FVector& At) -> bool { FTransform Mk; if (const ADsObj* O = Thing(Id)) { At = O->Mark(Dmy, Mk) ? Mk.GetLocation() : O->Space().GetCenter(); return true; } return Place(Id, At); };

	VERBW("GetPlayID") { return FDsVal(0.0); };
	VERBW("IsHost") { return FDsVal(!DsOnline::Guest()); };
	VERBW("IsOnline") { return FDsVal(DsOnline::Ready()); };
	VERBW("IsBlackGhost") { return FDsVal(DsOnline::Side() > 1); };
	VERBW("GetWhiteGhostCount") { return FDsVal((double)DsOnline::Blues()); };
	VERBW("GetTempSummonParam") { return FDsVal((double)DsOnline::Summon()); };
	VERBW("GetEnemyPlayerId_Random") { return FDsVal((double)DsOnline::Foe()); };
	VERBW("GetPlayerId_Random") { return FDsVal(0.0); };
	VERBW("GetPartyRestrictNum") { return FDsVal((double)W->Party); };
	VERBW("SetPartyRestrictNum") { W->Party = IW(A, 0); return FDsVal(); };
	VERBW("SummonBlackRequest") { DsOnline::Monk(true); return FDsVal(); };
	VERBW("SummonBlackEnd") { DsOnline::Monk(false); return FDsVal(); };
	VERBW("SetIsAnimPauseOnRemoPlayForEvent") { return FDsVal(); };
	VERBW("BP_NetSyncAnim") { return FDsVal(); };
	VERBW("BP_ForceObjInsBackreadBlockUpdate") { return FDsVal(); };
	VERBW("SetDrawGroup") { return FDsVal(); };
	VERBW("BP_SetObjNotifyAttacker") { return FDsVal(); };
	VERBW("BP_PopAllScenes") { return FDsVal(); };
	VERBW("WARN") { UE_LOG(LogTemp, Warning, TEXT("Ds: script warns: %s"), *SW(A, 0)); return FDsVal(); };
	VERBW("OnNetRegion") { return Forward(TEXT("OnNetRegionAttr"), A); };
	VERBW("OnNetDistanceInAttr") { if (Attr(IW(A, 4, 255))) Put(EOn::Near, A, -1, 1, 3, -1, [&](FReg& R) { R.Who = 10000; R.Dist = NW(A, 2); R.bOnce = true; }); return FDsVal(); };
	VERBW("IsEquip") { const double T = NW(A, 0); const int32 Id = IW(A, 1); const FDsSave& V = Ds::Save; bool b = false;
		if (T == 0) b = V.R[0] == Id || V.R[1] == Id || V.L[0] == Id || V.L[1] == Id; else if (T == 268435456.0) { for (int32 X : V.Arm) b |= X == Id; } else if (T == 536870912.0) b = V.Ring[0] == Id || V.Ring[1] == Id; else if (T == 1073741824.0) b = V.Belt.Contains(Id);
		return FDsVal(b); };
	VERBW("GetRightCurrentWeponId") { return FDsVal((double)Ds::Save.R[FMath::Clamp(Ds::Save.CR, 0, 1)]); };
	VERBW("GetLeftCurrentWeponId") { return FDsVal((double)Ds::Save.L[FMath::Clamp(Ds::Save.CL, 0, 1)]); };
	VERBW("GetLocalPlayerSoulLv") { return FDsVal((double)Ds::Save.Level()); };
	VERBW("DivideRest") { const int32 a = IW(A, 0), b = IW(A, 1); return FDsVal((double)(b ? ((a % b) + b) % b : 0)); };
	VERBW("CompleteEvent") { return Forward(TEXT("SetEventFlag"), { A.IsValidIndex(0) ? A[0] : FDsVal(0.0), FDsVal(true) }); };

	VERBW("GetBlockId") { const FString& Mp = MapName; return FDsVal((double)(Mp.Len() && FChar::IsDigit(Mp[Mp.Len() - 1]) ? FMath::Max(0, Mp[Mp.Len() - 1] - TEXT('0') - 1) : 0)); };

	VERBW("OnCharacterAnimEnd") { const bool bObj = Thing(IW(A, 1)) != nullptr; Put(bObj ? EOn::ObjEnd : EOn::ChrEnd, A, 1, -1, 3, 4, [&](FReg& R) { R.Par = IW(A, 2); }); return FDsVal(); };
	VERBW("OnCharacterAnimEndPlus") { const bool bObj = Thing(IW(A, 1)) != nullptr; Put(bObj ? EOn::ObjEnd : EOn::ChrEnd, A, 1, -1, 3, 4, [&](FReg& R) { R.Par = IW(A, 2); }); return FDsVal(); };
	VERBW("OnObjAnimEndPlus") { Put(EOn::ObjEnd, A, 1, -1, 3, 4, [&](FReg& R) { R.Par = IW(A, 2); }); return FDsVal(); };
	VERBW("OnPlayerActionInRegionAngle") { Put(EOn::ActIn, A, -1, 1, 2, 5, [&](FReg& R) { R.Help = IW(A, 4); }); return FDsVal(); };
	VERBW("OnDistanceJustIn") { if (TSharedPtr<FMine> M = AddMine(KJustIn, IW(A, 0), SW(A, 3), BW(A, 5))) { M->Who = IW(A, 1); M->Tgt = IW(A, 2); M->Dist = NW(A, 4); } return FDsVal(); };
	VERBW("OnPlayerDistanceAngleInTarget") { if (TSharedPtr<FMine> M = AddMine(KAngle, IW(A, 0), SW(A, 3), BW(A, 6))) { M->Who = IW(A, 1); M->Tgt = IW(A, 2); M->Dist = NW(A, 4); M->Ang = NW(A, 5, 360); } return FDsVal(); };

	auto Harm = [this, W, AddMine](FAW A, int32 Kind)
	{
		++Repeat; const TSharedPtr<FMine> M = AddMine(KHarm, IW(A, 0), Kind == 1 ? SW(A, 7) : FString(), BW(A, Kind ? 8 : 7)); --Repeat; if (!M) return;
		M->Obj = IW(A, 1); M->Dmy = IW(A, 2); M->Atk = IW(A, 3); M->Mask = IW(A, 4, 3); M->Rad = NW(A, 5); M->Life = NW(A, 6, -1); if (Kind == 2) M->Every = NW(A, 7, 1);
		ADsObj* O = Thing(M->Obj); if (O && Kind == 2) O->bRolls = true;
		UE_LOG(LogTemp, Display, TEXT("Ds: event %d: thing %d hurts at its point %d, attack %d, radius %.1f m, %.0f s"), IW(A, 0), M->Obj, M->Dmy, M->Atk, M->Rad, M->Life);
	};
	VERBW("OnObjectDamageHit") { Harm(A, 1); return FDsVal(); };
	VERBW("OnObjectDamageHit_NoCall") { Harm(A, 0); return FDsVal(); };
	VERBW("OnObjectDamageHit_NoCallPlus") { Harm(A, 2); return FDsVal(); };
	VERBW("AddTreasureEvent") { if (TSharedPtr<FMine> M = AddMine(KTreasure, IW(A, 0), FString(), true)) M->Obj = IW(A, 1); return FDsVal(); };
	VERBW("CustomLuaCallStartPlus") { Starts.Add({ IW(A, 0), IW(A, 1), IW(A, 2), true, Hears(IW(A, 0), 0, true) }); return FDsVal(); };
	VERBW("CreateEventBodyPlus") { FBody& D = Bodies.FindOrAdd(IW(A, 0)); D = FBody(); D.Chr = IW(A, 1); D.Fn = SW(A, 2); D.Hp = NW(A, 3); D.Rate = NW(A, 4, 1); if (NW(A, 5) > 0) D.Shot = NW(A, 5); D.bOnce = BW(A, 6); return FDsVal(true); };

	auto Break = [this](ADsObj* O) { if (!O || O->bBroken) return; O->bBroken = true; if (!O->Play(1)) O->Show(false); O->Hit(false); };
	VERBW("ChangeModel") { ADsObj* O = Thing(IW(A, 0)); if (!O) return FDsVal(); if (IW(A, 1) >= 1) Break(O); else { O->bBroken = false; O->Show(true); O->Hit(true); } return FDsVal(); };
	VERBW("SetBrokenPiece") { Break(Thing(IW(A, 0))); return FDsVal(); };
	VERBW("RestorePiece") { if (ADsObj* O = Thing(IW(A, 0))) { O->bBroken = false; O->Show(true); O->Hit(true); } return FDsVal(); };
	VERBW("IsDestroyed") { const ADsObj* O = Thing(IW(A, 0)); return FDsVal(O && O->bBroken); };
	VERBW("GetObjHp") { const ADsObj* O = Thing(IW(A, 0)); return FDsVal(O && !O->bBroken ? 100.0 : 0.0); };
	VERBW("SetObjDisableBreak") { const int32 Id = IW(A, 0); if (BW(A, 1)) W->NoBreak.Add(Id); else W->NoBreak.Remove(Id); return FDsVal(); };
	VERBW("SetFirstSpeed") { return FDsVal(); };
	VERBW("SetFirstSpeedPlus") { return FDsVal(); };
	VERBW("ObjRootMtxMove") { return FDsVal(); };
	VERBW("ObjRootMtxMoveDmyPoly") { return FDsVal(); };
	VERBW("IsReady_Obj") { return FDsVal(Thing(IW(A, 0)) != nullptr); };
	VERBW("TreasureDispModeChange") { if (ADsObj* O = Thing(IW(A, 0))) O->Glow(BW(A, 1)); return FDsVal(); };
	VERBW("CheckChrHit_Obj") { const ADsFighter* V = Who(IW(A, 0)); const ADsObj* O = Thing(IW(A, 1)); return FDsVal(V && O && O->bShown && O->Space().ExpandBy(20).IsInside(FeetOf(V))); };
	VERBW("BP_ForcePlayAnimationEx") { return Forward(TEXT("ForcePlayAnimation"), { A.IsValidIndex(0) ? A[0] : FDsVal(0.0), A.IsValidIndex(1) ? A[1] : FDsVal(0.0) }); };

	VERBW("SetObjSfx")
	{

		ADsObj* O = Thing(IW(A, 0)); if (!O) return FDsVal(); FTransform Mk; const int32 Dmy = IW(A, 1); const bool bMk = O->Mark(Dmy, Mk);
		const int32 Nr = Sfx(TEXT("SetObjSfx"), IW(A, 2), bMk ? Mk.GetLocation() : O->Space().GetCenter(), bMk ? Mk.Rotator() : O->GetActorRotation(), O->GetRootComponent()); if (Nr) W->ObjFx.FindOrAdd(O->Id).Add({ Dmy, Nr }); return FDsVal();
	};
	VERBW("DeleteObjSfxEventID") { if (TArray<TPair<int32, int32>>* L = W->ObjFx.Find(IW(A, 0))) { for (TPair<int32, int32>& P : *L) ADsField::End(this, P.Value); L->Reset(); } return FDsVal(); };
	VERBW("DeleteObjSfxDmyPlyID") { if (TArray<TPair<int32, int32>>* L = W->ObjFx.Find(IW(A, 0))) for (int32 k = L->Num() - 1; k >= 0; --k) if ((*L)[k].Key == IW(A, 1)) { ADsField::End(this, (*L)[k].Value); L->RemoveAt(k); } return FDsVal(); };
	VERBW("CreateSfx") { const FDsPlace* R = Region(IW(A, 0)); FVector At; if (R) Sfx(TEXT("CreateSfx"), IW(A, 1), R->Pos, FRotator(0, R->Yaw, 0), nullptr); else if (Place(IW(A, 0), At)) Sfx(TEXT("CreateSfx"), IW(A, 1), At, FRotator::ZeroRotator, nullptr); return FDsVal(); };
	VERBW("CreateCamSfx")
	{

		APlayerController* C = GetWorld()->GetFirstPlayerController(); if (!C || !C->PlayerCameraManager) return FDsVal(); const int32 Slot = IW(A, 1); if (int32* Old = W->CamFx.Find(Slot)) ADsField::End(this, *Old);
		const int32 Nr = Sfx(TEXT("CreateCamSfx"), IW(A, 0), C->PlayerCameraManager->GetCameraLocation(), C->PlayerCameraManager->GetCameraRotation(), C->PlayerCameraManager->GetRootComponent()); if (Nr) W->CamFx.Add(Slot, Nr); return FDsVal();
	};
	VERBW("DeleteCamSfx") { if (int32* Old = W->CamFx.Find(IW(A, 0))) { ADsField::End(this, *Old); W->CamFx.Remove(IW(A, 0)); } return FDsVal(); };
	VERBW("PlayObjectSE") { Todo(TEXT("PlayObjectSE"), FString::Printf(TEXT("sound %d"), IW(A, 1))); return FDsVal(); };
	VERBW("AddRumble") { return FDsVal(); };

	VERBW("CastPointSpell_Horming") { FVector At; if (!PlaceDmy(IW(A, 1), 1, At)) return FDsVal(); At += FVector(NW(A, 3), NW(A, 5), NW(A, 4)) * 100; CastSpell(TEXT("CastPointSpell_Horming"), Who(IW(A, 0)), IW(A, 2), At, Who(IW(A, 6))); return FDsVal(); };
	VERBW("CastPointSpellPlus") { FVector At; if (!Place(IW(A, 1), At)) return FDsVal(); At += FVector(NW(A, 4), NW(A, 6), NW(A, 5)) * 100; CastSpell(TEXT("CastPointSpellPlus"), Who(IW(A, 0)), IW(A, 2), At, nullptr); return FDsVal(); };
	VERBW("CastTargetSpell") { FVector At; if (!PlaceDmy(IW(A, 1), IW(A, 2), At)) return FDsVal(); CastSpell(TEXT("CastTargetSpell"), Who(IW(A, 0)), IW(A, 4), At, Who(IW(A, 3))); return FDsVal(); };
	VERBW("CastTargetSpellPlus") { FVector At; if (!PlaceDmy(IW(A, 1), IW(A, 2), At)) return FDsVal(); const int32 Id = DsEvData().Beh.Contains(IW(A, 4)) ? IW(A, 4) : IW(A, 5); CastSpell(TEXT("CastTargetSpellPlus"), Who(IW(A, 0)), Id, At, Who(IW(A, 3))); return FDsVal(); };
	VERBW("CreateDamage_NoCollision") { ADsFighter* V = Who(IW(A, 2)); const FDsAtk* K = Ds::Atk.Find(IW(A, 0)); if (!K) { Todo(TEXT("CreateDamage_NoCollision"), FString::Printf(TEXT("attack %d"), IW(A, 0))); return FDsVal(); } if (V && !V->bDead && !V->Harmless()) V->Take(Blow(*K), Who(IW(A, 1)), V->GetActorLocation()); return FDsVal(); };

	VERBW("EnableInvincible") { Guard(Who(IW(A, 0)), 1, BW(A, 1)); return FDsVal(); };
	VERBW("SetIgnoreHit") { Guard(Who(IW(A, 0)), 2, BW(A, 1)); return FDsVal(); };
	VERBW("DisableDamage") { Guard(Who(IW(A, 0)), 4, BW(A, 1)); return FDsVal(); };
	VERBW("SetDisableDamage") { const int32 Id = IW(A, 0); if (FBody* D = Bodies.Find(Id)) D->bArmed = !BW(A, 1); else if (ADsFighter* V = Who(Id)) Guard(V, 4, BW(A, 1)); else Todo(TEXT("SetDisableDamage"), FString::Printf(TEXT("event %d"), Id)); return FDsVal(); };
	VERBW("EnableHide") { const int32 Id = IW(A, 0); if (BW(A, 1)) W->NoHide.Add(Id); else W->NoHide.Remove(Id); Todo(TEXT("EnableHide"), TEXT("(lock-on and eyes do not read it)")); return FDsVal(); };
	VERBW("SetHitMask") { Todo(TEXT("SetHitMask"), FString::Printf(TEXT("%d"), IW(A, 0))); return FDsVal(); };
	VERBW("ChangeTarget") { ADsEnemy* E = Cast<ADsEnemy>(Who(IW(A, 0))); if (ADsFighter* T = Who(IW(A, 1))) if (E) { E->Target = T; E->bAlert = true; } return FDsVal(); };
	VERBW("SetEventCommandIndex") { if (ADsEnemy* E = Cast<ADsEnemy>(Who(IW(A, 0)))) E->Command.Add(IW(A, 2), IW(A, 1)); return FDsVal(); };
	VERBW("ChrResetAnimation") { if (ADsEnemy* E = Cast<ADsEnemy>(Who(IW(A, 0)))) E->EventLoop = E->EventStay = -1; return FDsVal(); };
	VERBW("PlayerChrResetAnimation_RemoOnly") { return FDsVal(); };
	VERBW("ChrResetRequest") { return FDsVal(); };
	VERBW("SetDefaultRoutePoint") { if (ADsEnemy* E = Cast<ADsEnemy>(Who(IW(A, 0)))) E->OwnRoute(); return FDsVal(); };
	VERBW("SetCompletelyNoMove") { ADsFighter* V = Who(IW(A, 0)); if (V && !V->IsPlayerControlled()) V->GetCharacterMovement()->SetMovementMode(BW(A, 1) ? MOVE_None : MOVE_Walking); return FDsVal(); };
	VERBW("IsPlayerStay") { const ADsFighter* V = Who(IW(A, 0)); return FDsVal(V && V->GetVelocity().Size2D() < 10); };
	VERBW("IsLand") { const ADsFighter* V = Who(IW(A, 0)); return FDsVal(V && V->GetCharacterMovement()->IsMovingOnGround()); };
	VERBW("BP_WarpEx") { return Forward(TEXT("Warp"), { A.IsValidIndex(0) ? A[0] : FDsVal(0.0), A.IsValidIndex(1) ? A[1] : FDsVal(0.0) }); };
	VERBW("WarpRestart") { const TArray<FDsVal> X = { A.IsValidIndex(0) ? A[0] : FDsVal(0.0), A.IsValidIndex(1) ? A[1] : FDsVal(0.0) }; Forward(TEXT("Warp"), X); Forward(TEXT("ChangeInitPosAng"), X); return FDsVal(); };
	VERBW("ClearBossGauge") { Gauge = Gauge2 = 0; return FDsVal(); };
	VERBW("DisableCollection") { const int32 Id = IW(A, 0); if (BW(A, 1)) W->NoCollect.Add(Id); else W->NoCollect.Remove(Id); Todo(TEXT("DisableCollection"), TEXT("(souls and drops of a kill do not read it)")); return FDsVal(); };
	VERBW("SetHitInfo") { Todo(TEXT("SetHitInfo"), FString::Printf(TEXT("%d %d"), IW(A, 0), IW(A, 1))); return FDsVal(); };
	VERBW("SetExVelocity") { Todo(TEXT("SetExVelocity"), FString::Printf(TEXT("%d"), IW(A, 0))); return FDsVal(); };
	VERBW("SetEventBodyMaterialSeAndSfx") { return FDsVal(); };
	VERBW("BP_PlayAnimationBPE") { Todo(TEXT("BP_PlayAnimationBPE"), SW(A, 1)); return FDsVal(); };
	VERBW("GetFloorMaterial") { Todo(TEXT("GetFloorMaterial"), TEXT("(no ground numbers on the port's collision)")); return FDsVal(0.0); };
	VERBW("IsDropCheck_Only") { return FDsVal(false); };
	VERBW("IsRegionDrop") { return FDsVal(false); };
	VERBW("SetIsUseLongLongSword") { W->bLongSword = BW(A, 0); Todo(TEXT("SetIsUseLongLongSword"), TEXT("(the Storm Ruler's long blade)")); return FDsVal(); };

	auto GenUp = [this, W]()
	{
		if (W->bGenUp) return; W->bGenUp = true;
		for (const FDsGenDef& D : DsGenDefs(MapName))
		{
			FWState::FGen& G = W->GenL.Add(D.Id); G.D = D;
			for (int32 k = FMath::Max(0, D.Init); k < D.Parts.Num(); ++k) if (ADsEnemy* E = Cast<ADsEnemy>(Who(D.Parts[k]))) if (!E->bDead) E->Away(true);
		}
		if (W->GenL.Num()) UE_LOG(LogTemp, Display, TEXT("Ds: %d generators in %s"), W->GenL.Num(), *MapName);
	};

	auto Regen = [this](int32 Ent, const FVector& At, float Yaw) -> ADsEnemy*
	{
		ADsEnemy* Old = Cast<ADsEnemy>(Who(Ent));
		if (Old && !Old->bDead) { if (!Old->bAway) return nullptr; Old->HomePos = At; Old->HomeYaw = Yaw; Old->Away(false); return Old; }
		const FDsPlace* P = M ? M->Enemies.FindByPredicate([Ent](const FDsPlace& Q) { return Q.Ent == Ent; }) : nullptr; const FDsNpc* N = P ? Ds::Npc.Find(P->Npc) : nullptr; if (!N) return nullptr;
		FString Kind = P->Name; int32 Cut; if (Kind.FindChar(TEXT('_'), Cut)) Kind.LeftInline(Cut);
		FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		ADsEnemy* E = GetWorld()->SpawnActor<ADsEnemy>(At + FVector(0, 0, N->H * 50 + 5), FRotator(0, Yaw, 0), Sp); if (!E) return nullptr;
		if (Old) { Old->Ent = 0; Old->Destroy(); }
		E->Ent = Ent; E->Init(Kind, P->Npc, At, Yaw); E->Team0 = E->Team; if (P->Stay > 0) E->EventStay = P->Stay; return E;
	};
	VERBW("EnableGeneratorSystem")
	{
		GenUp(); const int32 Id = IW(A, 0); FWState::FGen* G = W->GenL.Find(Id);
		if (!G) { Todo(TEXT("EnableGeneratorSystem"), FString::Printf(TEXT("%d (no generator entry of this number in %s's map)"), Id, *MapName)); return FDsVal(); }
		const bool b = BW(A, 1); if (b && !G->bOn) G->Wait = FMath::FRandRange(G->D.T0, G->D.T1); G->bOn = b; return FDsVal();
	};

	VERBW("AddGeneEvent") { GenUp(); if (FWState::FGen* G = W->GenL.Find(IW(A, 1))) G->Events.AddUnique(IW(A, 0)); else Todo(TEXT("AddGeneEvent"), FString::Printf(TEXT("generator %d"), IW(A, 1))); return FDsVal(); };

	VERBW("SetEventGenerate") { if (ADsEnemy* E = Cast<ADsEnemy>(Who(IW(A, 0)))) { if (!E->bDead) E->Away(BW(A, 1)); } else Todo(TEXT("SetEventGenerate"), FString::Printf(TEXT("%d"), IW(A, 0))); return FDsVal(); };
	VERBW("RequestGenerate") { if (ADsEnemy* E = Cast<ADsEnemy>(Who(IW(A, 0)))) Regen(IW(A, 0), E->HomePos, E->HomeYaw); else Todo(TEXT("RequestGenerate"), FString::Printf(TEXT("%d"), IW(A, 0))); return FDsVal(); };

	VERBW("SetBallista") { W->Ballista.Add(IW(A, 0), IW(A, 1)); return FDsVal(); };
	for (const TCHAR* X : { TEXT("PlayAnimation"), TEXT("ForcePlayAnimation"), TEXT("ForcePlayAnimationStayCancel"), TEXT("BP_PlayAnimationEx") })
	{
		const FDo Old = Do.FindRef(X); if (!Old) continue;
		Do.Add(X, [this, W, Old, Fling, Todo](FAW A) -> FDsVal
		{
			const FDsVal R = Old(A); const int32 Id = IW(A, 0), K = IW(A, 1); const int32* Own = W->Ballista.Find(Id); ADsObj* O = Own ? Thing(Id) : nullptr; if (!O) return R;
			const TMap<int32, TArray<FDsEvShot>>* Mv = DsEvData().ObjShot.Find(O->Model.Left(5)); const TArray<FDsEvShot>* L = Mv ? Mv->Find(K) : nullptr; if (!L) return R;
			const int32 Owner = *Own; TWeakObjectPtr<ADsObj> Wo = O;
			for (const FDsEvShot& S : *L)
			{
				auto Shoot = [this, Wo, Owner, S, Fling, Todo]()
				{
					ADsObj* T = Wo.Get(); if (!T || T->bBroken) return; ADsFighter* By = Who(Owner); if (!By) { Todo(TEXT("SetBallista"), FString::Printf(TEXT("owner %d of thing %d"), Owner, T->Id)); return; }
					FTransform Mk; const bool bMk = T->Mark(S.Dmy, Mk); const FVector At = bMk ? Mk.GetLocation() : T->Space().GetCenter(), Dir = bMk ? Mk.GetUnitAxis(EAxis::X) : T->GetActorForwardVector();
					Fling(TEXT("SetBallista"), By, S.Beh, At, At + Dir * 1000);
				};
				if (S.T <= 0) Shoot(); else { FTimerHandle Th; GetWorldTimerManager().SetTimer(Th, FTimerDelegate::CreateWeakLambda(this, Shoot), S.T, false); }
			}
			return R;
		});
	}

	VERBW("BP_TailCut") { ADsFighter* Mn = Who(IW(A, 0)); ADsFighter* Sb = Who(IW(A, 1)); if (Mn && Sb) Sb->SetActorLocationAndRotation(Mn->GetActorLocation(), Mn->GetActorRotation(), false, nullptr, ETeleportType::TeleportPhysics); return FDsVal(); };

	VERBW("BP_UpdateBossStormBeastCount") { if (W->BeastLeft != IW(A, 0)) UE_LOG(LogTemp, Display, TEXT("Ds: music parameter boss_storm_beasts = %d"), IW(A, 0)); W->BeastLeft = IW(A, 0); return FDsVal(); };

	static TSharedPtr<FJsonObject> HangDmy;
	if (!HangDmy) { FString Text; HangDmy = MakeShared<FJsonObject>(); TSharedPtr<FJsonObject> O; if (FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/dmy_hang.json"))) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), O) && O) HangDmy = O; }
	auto HangOn = [](ADsFighter* B, ADsObj* O, int32 Dmy)
	{
		USkeletalMeshComponent* Mc = B->GetMesh(); const USkeletalMesh* Sk = Mc ? Mc->GetSkeletalMeshAsset() : nullptr; const TSharedPtr<FJsonObject>* Mine = nullptr; const TArray<TSharedPtr<FJsonValue>>* Q = nullptr;
		if (USceneComponent* Rc = O->GetRootComponent()) Rc->SetMobility(EComponentMobility::Movable);
		if (!Sk || !HangDmy->TryGetObjectField(B->Chr, Mine) || !(*Mine)->TryGetArrayField(FString::FromInt(Dmy), Q) || Q->Num() < 10) { O->AttachToComponent(Mc, FAttachmentTransformRules::SnapToTargetNotIncludingScale); return false; }
		const FName Bone(*(*Q)[0]->AsString()); const FReferenceSkeleton& R = Sk->GetRefSkeleton(); int32 I = R.FindBoneIndex(Bone);
		if (I < 0) { O->AttachToComponent(Mc, FAttachmentTransformRules::SnapToTargetNotIncludingScale); return false; }
		FTransform T = FTransform::Identity; for (; I >= 0; I = R.GetParentIndex(I)) T *= R.GetRefBonePose()[I];
		auto V = [Q](int32 k) { return FVector((*Q)[k]->AsNumber(), (*Q)[k + 1]->AsNumber(), (*Q)[k + 2]->AsNumber()); };
		const FVector Fw = V(4).GetSafeNormal(), Up = V(7).GetSafeNormal();
		const FTransform D(FMatrix(FVector::CrossProduct(Fw, Up), Fw, Up, V(1))); const FTransform Rel = D.GetRelativeTransform(T);
		O->AttachToComponent(Mc, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Bone);
		if (USceneComponent* Rc = O->GetRootComponent()) Rc->SetRelativeLocationAndRotation(Rel.GetLocation(), Rel.GetRotation());
		return true;
	};
	auto Hang = [this, W, HangOn](int32 Boss, const TArray<int32>& Ids, const TArray<int32>& Dmys)
	{
		ADsFighter* B = Who(Boss); if (!B) return; TArray<int32>& L = W->Hung.FindOrAdd(Boss); int32 n = 0, d = 0;
		for (int32 k = 0; k < Ids.Num(); ++k) if (ADsObj* O = Thing(Ids[k])) { if (O->bBroken) continue; d += HangOn(B, O, Dmys.IsValidIndex(k) ? Dmys[k] : -1) ? 1 : 0; L.AddUnique(Ids[k]); ++n; }
		UE_LOG(LogTemp, Display, TEXT("Ds: %d things hang on %d (%d on their dummies)"), n, Boss, d);
	};
	auto LeechIds = [](int32 Set) { const int32 First = Set == 0 ? 1130 : Set == 1 ? 1150 : 1154; return TArray<int32>{ First, First + 1, First + 2, First + 3 }; };
	static const TArray<int32> LeechDmy = { 100, 101, 102, 103 };
	static const TArray<int32> CrowdDmy = { 100, 118, 119, 120, 121, 122, 123, 124, 125, 105, 106, 111, 108, 107, 104, 109, 110, 103, 101, 102, 112, 113, 114, 115, 116, 117 };
	VERBW("CreateLeechDemon") { W->LeechSet = 0; Hang(IW(A, 0), LeechIds(0), LeechDmy); return FDsVal(); };
	VERBW("Attach_LeechDemon")
	{
		for (int32 Id : LeechIds(W->LeechSet)) if (ADsObj* O = Thing(Id)) if (!O->bBroken) { O->Hit(false); O->Show(false); }
		W->LeechSet = (W->LeechSet + 1) % 3; if (W->LeechSet == 0) W->LeechSet = 1;
		TArray<int32> Bosses; W->Hung.GetKeys(Bosses); for (int32 Bo : Bosses) Hang(Bo, LeechIds(W->LeechSet), LeechDmy);
		return FDsVal();
	};
	VERBW("CreateFlyCrowdDemon") { TArray<int32> L; for (int32 k = 0; k < 26; ++k) L.Add(IW(A, 1) + k); Hang(IW(A, 0), L, CrowdDmy); return FDsVal(); };

	VERBW("RegistSimpleTalk") { FTalkW& T = W->Talks.FindOrAdd(IW(A, 0)); T.Who = IW(A, 1); T.Talk = IW(A, 2); T.Page = 0; T.bValid = true; return FDsVal(); };
	VERBW("SetValidTalk") { if (FTalkW* T = W->Talks.Find(IW(A, 0))) T->bValid = BW(A, 1); return FDsVal(); };
	VERBW("TalkNextPage")
	{

		FTalkW* T = W->Talks.Find(IW(A, 0)); if (!T || !T->bValid) return FDsVal(); const FString L = DsWorldsLine(T->Talk + T->Page);
		if (L.IsEmpty()) { Todo(TEXT("TalkNextPage"), FString::Printf(TEXT("talk line %d"), T->Talk + T->Page)); return FDsVal(); }
		if (ADsPlayer* P = Cast<ADsPlayer>(Who(10000))) { P->Say(L); W->SaidBy = IW(A, 0); } ++T->Page; return FDsVal();
	};
	VERBW("CloseTalk") { if (W->SaidBy == IW(A, 0)) { if (ADsPlayer* P = Cast<ADsPlayer>(Who(10000))) P->NoteFor = 0; W->SaidBy = 0; } return FDsVal(); };

	FWorldDelegates::OnWorldPostActorTick.AddWeakLambda(this, [this, W, Blow](UWorld* Wd, ELevelTick, float Dt)
	{
		if (Wd != GetWorld() || Wd->IsPaused() || !bBegun || FilmId || Leaving >= 0 || Hall >= 0 || !W->Mine.Num()) return; const ADsFighter* P = Who(10000); if (!P || P->bDead) return;
		auto Done = [this, W](const TSharedPtr<FMine>& M) { M->R->bGone = true; Regs.Remove(M->R); W->Mine.Remove(M); };
		const TArray<TSharedPtr<FMine>> L = W->Mine;
		for (const TSharedPtr<FMine>& M : L)
		{
			if (M->R->bGone) { W->Mine.Remove(M); continue; }
			switch (M->Kind)
			{
			case KHarm:
			{
				ADsObj* O = Thing(M->Obj); M->Age += Dt; if (!O || (M->Life >= 0 && M->Age > M->Life)) { Done(M); break; } if (!O->bShown) break;
				if (M->Every > 0 && (M->Again -= Dt) <= 0) { M->Again = M->Every; M->Met.Reset(); }
				FTransform Mk; const bool bMk = O->Mark(M->Dmy, Mk); const FVector C = bMk ? Mk.GetLocation() : O->Space().GetCenter(); const float R = FMath::Max(10.f, M->Rad * 100);
				const FVector From = M->bHad ? M->Last : C; M->Last = C; M->bHad = true;
				const FBox X = bMk ? FBox::BuildAABB(C, FVector(R)) : O->Space().ExpandBy(FMath::Min(R, 60.f));
				if (M->Mask & 2) if (ADsBreak* Br = ADsBreak::Of(GetWorld())) Br->Crush(X, C);
				const FDsAtk* K = Ds::Atk.Find(M->Atk);
				const TArray<TWeakObjectPtr<ADsFighter>> All = ADsFighter::All();
				for (const TWeakObjectPtr<ADsFighter>& V : All)
				{
					if (!V.IsValid() || V->GetWorld() != GetWorld() || V->bDead || M->Met.Contains(V) || M->R->bGone) continue;
					bool bIn = X.IsInside(V->GetActorLocation());
					if (bMk) { const float Cr = V->GetCapsuleComponent()->GetScaledCapsuleRadius(), Ch = FMath::Max(1.f, V->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Cr); const FVector At = V->GetActorLocation(); FVector P1, P2; FMath::SegmentDistToSegmentSafe(From, C, At - FVector(0, 0, Ch), At + FVector(0, 0, Ch), P1, P2); bIn = FVector::DistSquared(P1, P2) < FMath::Square(R + Cr); }
					if (!bIn) continue; M->Met.Add(V); if (V->Harmless()) continue; const float Had = V->Hp; if (K) V->Take(Blow(*K), nullptr, C);
					UE_LOG(LogTemp, Display, TEXT("Ds: thing %d strikes %s (%d) with attack %d: health %.0f -> %.0f%s"), M->Obj, *V->Chr, V->Ent, M->Atk, Had, V->Hp, V->bDead ? TEXT(", dead") : TEXT("")); if (!(M->Mask & 1)) continue;
					if (!M->R->Fn.IsEmpty()) Fire(M->R, V->IsPlayerControlled() ? 10000 : V->Ent); else if (M->R->bOnce) Done(M);
				}
				break;
			}
			case KJustIn: { FVector a, b; const bool bNow = Place(M->Who, a) && Place(M->Tgt, b) && FVector::Dist(a, b) <= M->Dist * 100; const bool bWas = M->bIn; M->bIn = bNow; if (bNow && !bWas) Fire(M->R); break; }
			case KAngle: { const ADsFighter* V = Who(M->Who); FVector b; if (V && !V->bDead && Place(M->Tgt, b) && FVector::Dist(V->GetActorLocation(), b) <= M->Dist * 100 && (M->Ang >= 360 || V->Facing(b, M->Ang * 0.5f))) Fire(M->R); break; }
			case KTreasure: if (Ds::Save.Taken.Contains(FString::Printf(TEXT("%s_%d"), *MapName, M->Obj))) { Ds::Save.Flags.Add(M->R->Id); UE_LOG(LogTemp, Display, TEXT("Ds: treasure %d taken: event %d"), M->Obj, M->R->Id); Done(M); } break;
			default: break;
			}
		}
	});

	FWorldDelegates::OnWorldPostActorTick.AddWeakLambda(this, [this, W, GenUp, Regen](UWorld* Wd, ELevelTick, float Dt)
	{
		if (Wd != GetWorld() || Wd->IsPaused() || !bBegun || FilmId || Leaving >= 0 || Hall >= 0) return; GenUp(); if (!W->GenL.Num()) return;
		const ADsFighter* P = Who(10000); if (!P || P->bDead) return;
		for (auto& Pr : W->GenL)
		{
			FWState::FGen& G = Pr.Value; if (!G.bOn || !G.D.Parts.Num() || !G.D.Pts.Num()) continue;
			int32 Alive = 0; TArray<int32> Free;
			for (int32 Ent : G.D.Parts) { const ADsEnemy* E = Cast<ADsEnemy>(Who(Ent)); if (E && !E->bDead && !E->bAway) ++Alive; else Free.Add(Ent); }
			if (Alive >= G.D.Max || !Free.Num() || (G.D.Limit >= 0 && G.Made >= G.D.Limit)) { G.Wait = FMath::FRandRange(G.D.T0, G.D.T1); continue; }
			G.Wait -= Dt; if (G.Wait > 0) continue;
			int32 N = FMath::Min3(FMath::RandRange(G.D.MinW, FMath::Max(G.D.MinW, G.D.MaxW)), G.D.Max - Alive, Free.Num()); if (G.D.Limit >= 0) N = FMath::Min(N, G.D.Limit - G.Made);
			for (int32 k = 0; k < N; ++k)
			{
				const int32 Ent = Free[k], Pi = FMath::RandRange(0, G.D.Pts.Num() - 1);
				ADsEnemy* E = Regen(Ent, G.D.Pts[Pi], G.D.Yaw.IsValidIndex(Pi) ? G.D.Yaw[Pi] : 0.f); if (!E) continue; ++G.Made; W->Made.AddUnique(E);
				for (int32 Ev : G.Events) Starts.Add({ Ev, Ent, 0, true, Hears(Ev, 0, true) });
				UE_LOG(LogTemp, Display, TEXT("Ds: generator %d made %d (%d made)"), G.D.Id, Ent, G.Made);
			}
			G.Wait = FMath::FRandRange(G.D.T0, G.D.T1);
		}

		W->Made.RemoveAll([](const TWeakObjectPtr<ADsEnemy>& E) { return !E.IsValid(); });
		for (const TWeakObjectPtr<ADsEnemy>& E : W->Made)
			if (!E->bDead && !E->bAway && !E->IsActorTickEnabled() && FVector::Dist(P->GetActorLocation(), E->GetActorLocation()) / 100 < 65) { E->SetActorTickEnabled(true); E->Unseen(false); E->GetCharacterMovement()->SetComponentTickEnabled(true); E->Sleep = 0; }
	});
}
#undef VERBW
