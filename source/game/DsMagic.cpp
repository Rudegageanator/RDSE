#include "DsMagic.h"
#include "DsBind.h"
#include "DsGuest.h"
#include "DsOnline.h"
#include "DsWords.h"
#include "DsAgain.h"
#include "DsEvents.h"
#include "DsOrder.h"
#include "DsGive.h"
#include "DsPlayer.h"
#include "DsEnemy.h"
#include "DsField.h"
#include "DsSound.h"
#include "DsTravel.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Stats/Stats.h"

static const FName DsOnWeapon(TEXT("weapon"));

static bool DsWeaponPoint(const UStaticMesh* M, int32 Id, FVector& Out)
{
	static TMap<FString, TMap<int32, FVector>> All; static bool bRead = false;
	if (!bRead) { bRead = true; TArray<FString> L; FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/wpdmy.txt"))); for (const FString& S : L) { TArray<FString> W; S.ParseIntoArray(W, TEXT(" ")); if (W.Num() < 5) continue; TMap<int32, FVector>& P = All.Add(W[0].ToLower()); for (int32 q = 1; q + 3 < W.Num(); q += 4) P.Add(FCString::Atoi(*W[q]), FVector(FCString::Atof(*W[q + 1]), FCString::Atof(*W[q + 2]), FCString::Atof(*W[q + 3]))); } }
	const TMap<int32, FVector>* P = M ? All.Find(M->GetName().ToLower()) : nullptr; const FVector* V = P ? P->Find(Id) : nullptr; if (!V) return false; Out = *V; return true;
}

namespace DsMagic
{

static constexpr float StormR = 600;
static constexpr float FunnelR = 80;
static constexpr float TouchGap = 0.5f;

typedef TSharedPtr<FJsonObject> FMJ; typedef TSharedPtr<FJsonValue> FMV;
static TMap<int32, FSpell> Spells; static TMap<int32, FBullet> Bullets; static TMap<int32, FHurt> Hurts; static TMap<int32, FEffect> Effects; static TMap<int32, FGear> Weps, Rings; static TMap<int32, int32> RingIcon; static TMap<int32, FBeing> Beings;
static float Num(const FMJ& O, const TCHAR* K, float D = 0) { double V; return O->TryGetNumberField(FStringView(K), V) ? (float)V : D; }
static int32 Int(const FMJ& O, const TCHAR* K, int32 D = 0) { double V; return O->TryGetNumberField(FStringView(K), V) ? (int32)V : D; }
static FString Str(const FMJ& O, const TCHAR* K) { FString V; O->TryGetStringField(FStringView(K), V); return V; }
static TArray<float> List(const FMJ& O, const TCHAR* K) { TArray<float> R; const TArray<FMV>* A = nullptr; if (O->TryGetArrayField(FStringView(K), A)) for (const FMV& V : *A) R.Add((float)V->AsNumber()); return R; }
static TArray<FString> Words(const FMJ& O, const TCHAR* K) { TArray<FString> R; const TArray<FMV>* A = nullptr; if (O->TryGetArrayField(FStringView(K), A)) for (const FMV& V : *A) R.Add(V->AsString()); return R; }
static FVector Three(const FMJ& O, const TCHAR* K, float D) { const TArray<float> L = List(O, K); return L.Num() > 2 ? FVector(L[0], L[1], L[2]) : FVector(D); }
static void Pairs(const FMJ& O, const TCHAR* K, TFunctionRef<void(const FString&, const FMV&)> Fn) { const FMJ* X = nullptr; if (O->TryGetObjectField(FStringView(K), X)) for (const auto& P : (*X)->Values) Fn(FString(*P.Key), P.Value); }

static FName BoneOf(const FString& N) { return N.IsEmpty() || N == TEXT("root") ? FName() : N == TEXT("l_finger0nub") ? FName(TEXT("l_finger02")) : N == TEXT("r_finger0nub") ? FName(TEXT("r_finger02")) : N == TEXT("tongue01") ? FName(TEXT("head")) : FName(*N); }
  static TSet<FString> Own;

static void ReadParts(const FMJ& O, const TCHAR* K, TArray<FPart>& Out)
{
	const TArray<FMV>* A = nullptr; if (!O->TryGetArrayField(FStringView(K), A)) return;
	for (const FMV& V : *A)
	{
		const FMJ Q = V->AsObject(); FPart P; P.Key = Int(Q, TEXT("k")); P.Old = Int(Q, TEXT("o")); const TArray<float> R = List(Q, TEXT("r")), S = List(Q, TEXT("q")), W = List(Q, TEXT("w")); if (R.Num() > 1) P.Rel = FVector2f(R[0], R[1]); if (S.Num() > 1) P.OldRel = FVector2f(S[0], S[1]);
		if (W.Num() > 5) { P.Roll = FVector2f(W[0], W[1]); P.Next = FVector2f(W[2], W[3]); P.Move = FVector2f(W[4], W[5]); }
		const TArray<FMV>* L = nullptr;
		if (Q->TryGetArrayField(FStringView(TEXT("fx")), L)) for (const FMV& X : *L) { const TArray<FMV>& E = X->AsArray(); if (E.Num() < 4) continue; FFx F; F.T = (float)E[0]->AsNumber(); F.D = (float)E[1]->AsNumber(); F.Kit = E[2]->AsString(); F.Bone = BoneOf(E[3]->AsString()); if (E.Num() > 6) { F.Ends = (int32)E[5]->AsNumber(); F.Life = (float)E[6]->AsNumber(); }
			if (E.Num() > 15) { auto G = [&E](int32 q) { return E[q]->AsNumber(); }; const FString Bn = E[7]->AsString(); F.Hang.bOn = true; F.Hang.Bone = Bn == TEXT("-") ? NAME_None : BoneOf(Bn); F.Hang.Off = FVector(G(8), G(9), G(10)); F.Hang.Turn = FQuat(G(11), G(12), G(13), G(14)).GetNormalized(); F.Hang.bPlace = G(15) > 0; }
			 P.Fx.Add(F); }
		if (Q->TryGetArrayField(FStringView(TEXT("sn")), L)) for (const FMV& X : *L) { const TArray<FMV>& E = X->AsArray(); if (E.Num() < 3) continue; FSn N; N.T = (float)E[0]->AsNumber(); N.Cue = E[1]->AsString(); N.Bone = BoneOf(E[2]->AsString()); P.Sn.Add(N); }
		Out.Add(MoveTemp(P));
	}
}

static void ReadSpell(const FString& K, const FMV& V)
{
	const FMJ O = V->AsObject(); FSpell S; S.Id = FCString::Atoi(*K); S.bMiracle = S.Id >= 2000; S.Name = Str(O, TEXT("n")); S.Kind = Str(O, TEXT("k")); S.Mp = Num(O, TEXT("mp")); S.Slots = Int(O, TEXT("slots"), 1); S.Ref = Int(O, TEXT("ref"));
	S.bOffline = Int(O, TEXT("off")) != 0; S.Bullet = Int(O, TEXT("b")); S.Effect = Int(O, TEXT("s")); ReadParts(O, TEXT("R"), S.Right); ReadParts(O, TEXT("L"), S.Left); const int32 Id = S.Id; Spells.Add(Id, MoveTemp(S));
}

static void ReadBullet(const FString& K, const FMV& V)
{
	const FMJ O = V->AsObject(); FBullet B; B.Id = FCString::Atoi(*K); B.Atk = Int(O, TEXT("atk")); B.Next = Int(O, TEXT("next"), -1); B.Pos = Int(O, TEXT("pos")); B.Follow = Int(O, TEXT("follow")); B.Num = FMath::Max(1, Int(O, TEXT("n"), 1)); B.Shooter = Int(O, TEXT("shooter")); B.Think = Int(O, TEXT("think")); B.Of = Int(O, TEXT("mat"), 6); B.How = Int(O, TEXT("how"));
	B.bEndless = Int(O, TEXT("endless")) != 0; B.bPen = Int(O, TEXT("pen")) != 0; B.bBoth = Int(O, TEXT("both")) != 0; B.bOwner = Int(O, TEXT("owner")) != 0; B.Life = Num(O, TEXT("life")); B.Dist = Num(O, TEXT("dist")); B.Gap = Num(O, TEXT("gap")); B.Ang = Num(O, TEXT("ang")); B.AngStep = Num(O, TEXT("angs")); B.Up = Num(O, TEXT("up")); B.GIn = Num(O, TEXT("gi")); B.GOut = Num(O, TEXT("go")); B.Lim = Num(O, TEXT("lim"));
	B.V0 = Num(O, TEXT("v0")); B.AccIn = Num(O, TEXT("ai")); B.AccOut = Num(O, TEXT("ao")); B.VMax = Num(O, TEXT("vmax")); B.VMin = Num(O, TEXT("vmin")); B.AccFrom = Num(O, TEXT("at")); B.Home = Num(O, TEXT("hom")); B.HomeAt = Num(O, TEXT("homat")); B.R = Num(O, TEXT("r")); B.RMax = Num(O, TEXT("rmax"), -1); B.Spread = Num(O, TEXT("spread")); B.Find = Num(O, TEXT("find"));
	B.Fx = Str(O, TEXT("fx")); B.HitFx = Str(O, TEXT("hfx")); B.Sn = Words(O, TEXT("snd")); B.HitSn = Words(O, TEXT("hsnd")); for (float S : List(O, TEXT("se"))) B.Se.Add((int32)S); const int32 Id = B.Id; Bullets.Add(Id, MoveTemp(B));
}

static void ReadEffect(const FString& K, const FMV& V)
{
	const FMJ O = V->AsObject(); FEffect E; E.Id = FCString::Atoi(*K); E.Icon = Int(O, TEXT("icon"), -1); E.State = Int(O, TEXT("state")); E.Cat = Int(O, TEXT("cat")); E.Sec = Num(O, TEXT("sec")); E.Every = Num(O, TEXT("every")); E.Hpr = Num(O, TEXT("hpr")); E.Hp = Num(O, TEXT("hp")); E.Souls = Num(O, TEXT("souls"), 1); E.Sight = Num(O, TEXT("sight")); E.Hear = Num(O, TEXT("hear"));
	E.Poison = Num(O, TEXT("poison")); E.Plague = Num(O, TEXT("plague")); E.Stam = Num(O, TEXT("stam")); E.Heal = Num(O, TEXT("heal"), 1); E.bSelf = Int(O, TEXT("self")) != 0; E.bFriend = Int(O, TEXT("friend")) != 0; E.bEnemy = Int(O, TEXT("enemy")) != 0; E.bMag = Int(O, TEXT("mag")) != 0; E.bFaith = Int(O, TEXT("faith")) != 0;
	E.Bleed = Num(O, TEXT("bleed")); E.Mpp = Num(O, TEXT("mpp")); E.Soul = Int(O, TEXT("soul")); E.bBack = Int(O, TEXT("back")) != 0; E.Cut = Three(O, TEXT("cut"), 1); E.Rate = Three(O, TEXT("rate"), 1); E.Add = Three(O, TEXT("add"), 0); const int32 Id = E.Id; Effects.Add(Id, MoveTemp(E));
}

static TMap<int32, TArray<int32>> WepSe, AtkSe; static TMap<int32, FVector> GuardIll, NpcIll;
static void LoadAils()
{
	FString Text; FMJ G; if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/status.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), G) || !G.IsValid()) { UE_LOG(LogTemp, Warning, TEXT("Ds: status.json is missing: no ailments")); return; }
	Pairs(G, TEXT("se"), [](const FString& K, const FMV& V) { const int32 Id = FCString::Atoi(*K); if (FEffect* E = Effects.Find(Id)) { const FMJ O = V->AsObject(); E->Bleed = Num(O, TEXT("bleed")); E->Mpp = Num(O, TEXT("mpp")); E->Soul = Int(O, TEXT("soul")); E->bBack = Int(O, TEXT("back")) != 0; } else ReadEffect(K, V); });
	auto Ids = [&G](const TCHAR* Nm, TMap<int32, TArray<int32>>& M) { Pairs(G, Nm, [&M](const FString& K, const FMV& V) { TArray<int32>& R = M.Add(FCString::Atoi(*K)); for (const FMV& X : V->AsArray()) R.Add((int32)X->AsNumber()); }); }; Ids(TEXT("w"), WepSe); Ids(TEXT("a"), AtkSe);
	Pairs(G, TEXT("g"), [](const FString& K, const FMV& V) { const TArray<FMV>& A = V->AsArray(); if (A.Num() > 2) GuardIll.Add(FCString::Atoi(*K), FVector(A[0]->AsNumber(), A[1]->AsNumber(), A[2]->AsNumber())); });
	Pairs(G, TEXT("npc"), [](const FString& K, const FMV& V) { const TArray<FMV>& A = V->AsArray(); if (A.Num() < 4) return; const int32 Id = FCString::Atoi(*K); if (FBeing* B = Beings.Find(Id)) B->Bleed = (float)A[0]->AsNumber(); NpcIll.Add(Id, FVector(A[2]->AsNumber(), A[3]->AsNumber(), A[1]->AsNumber())); });
	UE_LOG(LogTemp, Display, TEXT("Ds: ailments: %d weapons, %d blows, %d guards"), WepSe.Num(), AtkSe.Num(), GuardIll.Num());
}
const TArray<int32>* WepHits(int32 Wep) { return WepSe.Find(Wep); }
const TArray<int32>* BlowHits(int32 Atk) { return AtkSe.Find(Atk); }

void Load()
{
	static bool bDone = false; if (bDone) return; bDone = true; FString Text; FMJ G;
	if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/spells.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), G) || !G.IsValid()) { UE_LOG(LogTemp, Error, TEXT("Ds: spells.json could not be read")); return; }
	Pairs(G, TEXT("spell"), [](const FString& K, const FMV& V) { ReadSpell(K, V); }); Pairs(G, TEXT("bul"), [](const FString& K, const FMV& V) { ReadBullet(K, V); }); Pairs(G, TEXT("se"), [](const FString& K, const FMV& V) { ReadEffect(K, V); });
	Pairs(G, TEXT("atk"), [](const FString& K, const FMV& V) { const FMJ O = V->AsObject(); FHurt H; H.Phys = Num(O, TEXT("phys")); H.Mag = Num(O, TEXT("mag")); H.Fire = Num(O, TEXT("fire")); H.Stam = Num(O, TEXT("stam")); H.Push = Num(O, TEXT("push")); H.Lvl = Int(O, TEXT("lvl")); Hurts.Add(FCString::Atoi(*K), H); });
	Pairs(G, TEXT("body"), [](const FString& K, const FMV& V)
	{
		FEffect* E = Effects.Find(FCString::Atoi(*K)); if (!E) return; const FMJ O = V->AsObject(); E->Loop = Str(O, TEXT("sn")); const TArray<FMV>* L = nullptr; if (!O->TryGetArrayField(FStringView(TEXT("fx")), L)) return;
		for (const FMV& X : *L) { const TArray<FMV>& A = X->AsArray(); if (A.Num() > 1) E->Fx.Emplace(A[0]->AsString(), BoneOf(A[1]->AsString())); }
	});
	Pairs(G, TEXT("gear"), [](const FString& K, const FMV& V) { const FMJ O = V->AsObject(); FGear X; X.Mp = Num(O, TEXT("mp"), 1); X.Mag = Num(O, TEXT("mag"), 1); X.Mir = Num(O, TEXT("mir"), 1); X.Def = Num(O, TEXT("def"), 1); X.Mps = Num(O, TEXT("mps")); X.Below = Num(O, TEXT("below")); (K[0] == TEXT('w') ? Weps : Rings).Add(FCString::Atoi(*K.Mid(1)), X); });
	Pairs(G, TEXT("ricon"), [](const FString& K, const FMV& V) { RingIcon.Add(FCString::Atoi(*K), (int32)V->AsNumber()); });
	for (const FString& N : Words(G, TEXT("own"))) Own.Add(N);
	Pairs(G, TEXT("npc"), [](const FString& K, const FMV& V) { const TArray<FMV>& A = V->AsArray(); if (A.Num() < 6) return; FBeing X; X.Poison = (float)A[0]->AsNumber(); X.Plague = (float)A[1]->AsNumber(); X.Steal = (float)A[2]->AsNumber(); X.bSees = A[3]->AsNumber() > 0; X.bHears = A[4]->AsNumber() > 0; X.bFree = A[5]->AsNumber() > 0; Beings.Add(FCString::Atoi(*K), X); });

	TMap<int32, FDsMove>& M = Ds::Moves.FindOrAdd(TEXT("knight")); for (const auto& S : Spells) for (const TArray<FPart>* L : { &S.Value.Right, &S.Value.Left }) for (const FPart& P : *L) if (!M.Contains(P.Key)) { FDsMove X; X.Roll = P.Roll; X.Next = P.Next; X.Move = P.Move; M.Add(P.Key, X); }
	LoadAils();
	UE_LOG(LogTemp, Display, TEXT("Ds: %d spells, %d bullets, %d effects of the original"), Spells.Num(), Bullets.Num(), Effects.Num());
}

const FSpell* Find(int32 Id) { return Spells.Find(Id); }
const FBullet* Shot(int32 Id) { return Bullets.Find(Id); }
const FHurt* Hurt(int32 Id) { return Hurts.Find(Id); }
const FEffect* Effect(int32 Id) { return Effects.Find(Id); }
const FBeing& Being(const ADsFighter* V)
{
	static const FBeing None; static FBeing You, Foe; if (const ADsEnemy* E = Cast<ADsEnemy>(V)) { const FBeing* X = Beings.Find(E->NpcId); if (!X) return None; Foe = *X; Foe.Poison *= (float)E->Ngp.Regist.X; Foe.Plague *= (float)E->Ngp.Regist.Y; Foe.Bleed *= (float)E->Ngp.Regist.Z; return Foe; }
	const FVector R = Ds::BaseResist(); You.Poison = (float)R.Y; You.Plague = (float)R.Z; You.Bleed = (float)R.X; for (int32 Id : Ds::Save.Arm) if (const FDsArm* A = Ds::Arm.Find(Id)) { You.Poison += A->Poison; You.Plague += A->Plague; You.Bleed += A->Bleed; } return You;
}

static void Worn(const ADsPlayer* P, TFunctionRef<void(const FGear&)> Fn)
{
	const FDsSave& S = Ds::Save; const float Hp = P ? 100 * P->Hp / FMath::Max(1.f, P->HpMax) : 100;
	auto One = [&](const FGear* X) { if (X && (X->Below <= 0 || Hp <= X->Below)) Fn(*X); }; One(Weps.Find(S.R[S.CR])); One(Weps.Find(S.L[S.CL])); One(Rings.Find(S.Ring[0])); if (S.Ring[1] != S.Ring[0]) One(Rings.Find(S.Ring[1]));
}
float MaxMp() { float F = 1; Worn(nullptr, [&F](const FGear& X) { F *= X.Mp; }); return F; }
float Defence(const ADsPlayer* P) { float F = 1; Worn(P, [&F](const FGear& X) { F *= X.Def; }); return F; }

float Power(const ADsPlayer* P, bool bMiracle, bool bLeft)
{
	const FDsWep* W = bLeft ? P->Left() : P->Right(); float F = W ? Ds::Grip(*W, bMiracle ? 3 : 2) : 1.f;
	Worn(P, [&F, bMiracle](const FGear& X) { F *= bMiracle ? X.Mir : X.Mag; }); return F;
}

float Cost(int32 Id) { const FSpell* S = Find(Id); return S ? S->Mp : 0; }

bool Can(const ADsPlayer* P, int32 Id, bool bLeft)
{
	const FSpell* S = Find(Id); if (!P || !S || P->bDead || !S->bOffline || P->Mp < S->Mp || Has(P, 24)) return false;
	const FDsWep* W = bLeft ? P->Left() : P->Right(); return W && (S->bMiracle ? W->bMiracle : W->bMagic);
}

static TArray<UDsMagic::FStep> MovesOf(const ADsPlayer* P, const FSpell& S, bool bLeft)
{
	const TArray<FPart>& L = bLeft ? S.Left : S.Right; TArray<UDsMagic::FStep> R; bool bOwn = L.Num() > 0, bOld = bOwn; for (const FPart& X : L) { bOwn = bOwn && P->HasClip(X.Key); bOld = bOld && P->HasClip(X.Old); }
	if (bOwn || bOld) { for (int32 i = 0; i < L.Num(); ++i) { UDsMagic::FStep T; T.Clip = bOwn ? L[i].Key : L[i].Old; T.Part = i; T.Rel = bOwn ? L[i].Rel : L[i].OldRel; T.bOwn = bOwn; R.Add(T); } return R; }
	float Win = 0; for (const FPart& X : L) if (X.Rel.X >= 0) Win = X.Rel.Y - X.Rel.X;
	auto Add = [&R](int32 Clip, int32 Part, float At, float For) { UDsMagic::FStep T; T.Clip = Clip; T.Part = Part; if (At >= 0) T.Rel = FVector2f(At, At + For); R.Add(T); };
	if (S.bMiracle) { Add(6240, 0, -1, 0); Add(6340, 1, -1, 0); Add(6440, 2, 1.133f, Win); } else { const bool bL = bLeft && P->HasClip(6200) && P->HasClip(6400); Add(bL ? 6200 : 6210, 0, -1, 0); Add(bL ? 6400 : 6410, 1, 0.4f, Win); }
	return R;
}

bool Start(ADsPlayer* P, int32 Id, bool bLeft, int32* Clip, float* When)
{
	UDsMagic* M = UDsMagic::Of(P); const FSpell* S = Find(Id); if (!M || !S || P->bDead) return false;
	if (!Can(P, Id, bLeft)) { const int32 K = bLeft ? 6750 : 6760; if (P->HasClip(K)) P->Do(K, 0.1f); return false; }
	M->EndFx(P); M->Going = UDsMagic::FGoing(); M->Going.S = MovesOf(P, *S, bLeft); if (!P->HasClip(M->Going.S[0].Clip)) return false;
	M->Going.Id = Id; M->Going.bLeft = bLeft; if (Clip) *Clip = M->Going.S[0].Clip; if (When) *When = M->Going.S[0].Rel.X; M->NextMove(P); return true;
}

bool Casting(const ADsPlayer* P) { const UDsMagic* M = UDsMagic::Of(P); return M && M->Going.Id; }
void Break(ADsPlayer* P) { if (UDsMagic* M = UDsMagic::Of(P)) { M->EndFx(P, true); M->Going = UDsMagic::FGoing(); M->Volleys.RemoveAll([P](const UDsMagic::FVolley& V) { return V.P.Get() == P; }); } }

void Step(ADsPlayer* P, float Dt)
{
	UDsMagic* M = UDsMagic::Of(P); if (!M) return; float Mps = 0; Worn(P, [&Mps](const FGear& X) { Mps += X.Mps; }); if (Mps > 0 && !P->bDead) P->Mp = FMath::Min(FMath::Max(P->Mp, Ds::MaxMp()), P->Mp + Mps * Dt);
	UDsMagic::FGoing& C = M->Going; if (!C.Id) return; const FSpell* S = Find(C.Id); const UDsMagic::FStep X = C.S[C.At];
	if (!S || P->bDead || P->Cur != X.Clip) { Break(P); return; }
	const double T = P->Now(); if (!C.bOut && P->Lock.IsValid()) P->FaceTo(P->Lock->GetActorLocation(), Dt, 360);
	M->Events(P, C.T, T);
	if (X.Rel.X >= 0 && T >= X.Rel.X && C.T < X.Rel.X)
	{

		if (P->Mp < S->Mp || Has(P, 24)) { Break(P); return; } P->Mp -= S->Mp; C.bOut = true; Release(P, S->Id, C.bLeft, X.Rel.Y - X.Rel.X);
	}
	C.T = T; if (!P->Ended()) return;

	const APlayerController* PC = Cast<APlayerController>(P->GetController()); const bool bHold = PC && (C.bLeft ? DsBind::Down(PC, DsBind::EAct::LeftUse) || PC->IsInputKeyDown(EKeys::Gamepad_LeftTrigger) : DsBind::Down(PC, DsBind::EAct::Light) || DsBind::Down(PC, DsBind::EAct::Heavy) || PC->IsInputKeyDown(EKeys::Gamepad_RightShoulder));
	if (!(S->Ref == 4 && X.Rel.X >= 0 && bHold && Can(P, S->Id, C.bLeft)) && ++C.At >= C.S.Num()) { M->EndFx(P); C = UDsMagic::FGoing(); return; }
	M->NextMove(P);
}

void Release(ADsPlayer* P, int32 Id, bool bLeft, float Window)
{
	UDsMagic* M = UDsMagic::Of(P); const FSpell* S = Find(Id); if (!M || !S) return; const float Pow = Power(P, S->bMiracle, bLeft);
	UE_LOG(LogTemp, Display, TEXT("Ds: %s is let go, power %.2f"), *S->Name, Pow);
	if (S->Effect > 0) Give(P, S->Effect, P, Pow); const FBullet* B = Shot(S->Bullet); if (!B) return;
	if (B->Think) for (TActorIterator<ADsSpell> I(P->GetWorld()); I; ++I) if (I->Number == B->Id && I->Source.Get() == P) I->Destroy();
	M->Fire(P, Id, bLeft, Pow); if (B->Gap > 0 && Window > B->Gap) { UDsMagic::FVolley V; V.P = P; V.Id = Id; V.bLeft = bLeft; V.Left = Window; V.Due = B->Gap; V.Pow = Pow; M->Volleys.Add(V); }
}

static void EachOn(const ADsFighter* V, TFunctionRef<void(const FEffect&, const UDsMagic::FLast&)> Fn)
{
	const UDsMagic* M = V ? UDsMagic::Of(V) : nullptr; const UDsMagic::FLying* B = M ? M->Bodies.Find(TWeakObjectPtr<ADsFighter>(const_cast<ADsFighter*>(V))) : nullptr; if (B) for (const UDsMagic::FLast& L : B->L) if (const FEffect* E = Effect(L.Id)) Fn(*E, L);
}
bool Has(const ADsFighter* V, int32 State) { bool b = false; EachOn(V, [&b, State](const FEffect& E, const UDsMagic::FLast&) { b = b || E.State == State; }); return b; }
FVector Cut(const ADsFighter* V) { FVector R(1); EachOn(V, [&R](const FEffect& E, const UDsMagic::FLast&) { R *= E.Cut; }); return R; }
float Souls(const ADsFighter* P) { float R = Ds::Save.Ring[0] == 120 || Ds::Save.Ring[1] == 120 ? 1.2f : 1.f; EachOn(P, [&R](const FEffect& E, const UDsMagic::FLast&) { R *= E.Souls; }); return R; }
float Heal(const ADsFighter* P) { float R = 1; EachOn(P, [&R](const FEffect& E, const UDsMagic::FLast&) { R *= E.Heal; }); return R; }
float Stamina(const ADsFighter* P) { float R = 0; EachOn(P, [&R](const FEffect& E, const UDsMagic::FLast&) { R += E.Stam; }); return R; }
TArray<int32> Icons(const ADsFighter* P)
{
	TArray<int32> R; EachOn(P, [&R](const FEffect& E, const UDsMagic::FLast&) { if (E.Icon > 0) R.AddUnique(E.Icon); });

	if (P && P->IsPlayerControlled()) for (const int32 Rg : Ds::Save.Ring) if (const int32* Ic = RingIcon.Find(Rg)) R.AddUnique(*Ic);
	return R;
}
void Arm(const ADsPlayer* P, FDsBlow& B)
{
	EachOn(P, [&B](const FEffect& E, const UDsMagic::FLast& L) { const FVector A = E.Add * (E.bMag ? L.Pow : 1.f); B.Phys = float((B.Phys + A.X) * E.Rate.X); B.Mag = float((B.Mag + A.Y) * E.Rate.Y); B.Fire = float((B.Fire + A.Z) * E.Rate.Z); });
}
float Eye(const ADsFighter* Seer, const ADsFighter* V)
{
	if (Being(Seer).bSees) return 1; const bool bPerson = Seer && Seer->bPerson; float R = 1;
	EachOn(V, [&R, bPerson](const FEffect& E, const UDsMagic::FLast&) { if (E.State != 7 || bPerson) R *= FMath::Max(0.f, 1 - E.Sight / 100); }); return R;
}

bool Rise(ADsFighter* P)
{
	UDsMagic* M = UDsMagic::Of(P); if (!M || !Has(P, 69)) return false; float Part = 0; EachOn(P, [&Part](const FEffect& E, const UDsMagic::FLast&) { if (E.State == 69) Part = -E.Hpr; });
	M->Drop(P, [](const FEffect& E) { return E.State == 69; }); P->Hp = P->HpMax * Part / 100; P->ShownHp = P->Hp; UE_LOG(LogTemp, Display, TEXT("Ds: second chance used")); return true;
}

void Cure(ADsFighter* V, bool bPlague, bool bPoison)
{
	UDsMagic* M = UDsMagic::Of(V); if (!M) return; M->Drop(V, [bPlague, bPoison](const FEffect& E) { return (bPoison && E.State == 2) || (bPlague && E.State == 5); }); if (UDsMagic::FLying* B = M->Bodies.Find(V)) { if (bPoison) B->Poison = 0; if (bPlague) B->Plague = 0; }
}

static void Lure(const ADsFighter* By, const FVector& At, float LureR)
{
	for (const TWeakObjectPtr<ADsFighter>& Q : ADsFighter::All())
	{
		ADsEnemy* E = Cast<ADsEnemy>(Q.Get()); if (!E || E->GetWorld() != By->GetWorld() || E->bDead || E->bAlert || E->bDeaf || E->bAway || E->bStuck || !E->bLogic || E->GoalState == 0 || !ADsFighter::Hostile(By, E) || FVector::Dist(E->GetActorLocation(), At) > LureR * 100) continue;
		E->EventAt = At; E->EventGoal(2019, 5);
	}
}

static FVector GuardedIll = FVector::ZeroVector;
static void Lay(ADsFighter* V, int32 Id, ADsFighter* By, float Pow, bool bEvent);
void Struck(ADsFighter* V, const TArray<int32>& Se, ADsFighter* By, bool bBlocked)
{
	if (!V) return; GuardedIll = FVector::ZeroVector;
	if (bBlocked) { if (const ADsEnemy* En = Cast<ADsEnemy>(V); En && !V->bPerson) { if (const FVector* G = NpcIll.Find(En->NpcId)) GuardedIll = *G; } else if (const FVector* G = GuardIll.Find(V->GuardWep())) GuardedIll = *G; }
	for (const int32 Id : Se)
	{
		const FEffect* E = Effect(Id); if (!E) continue;
		if (!E->bBack) { if (!bBlocked || E->Poison > 0 || E->Plague > 0 || E->Bleed > 0) Give(V, Id, By); continue; }
		if (!By || By->bDead || bBlocked) continue; if (const float H = By->HpMax * E->Hpr / 100 + E->Hp; H != 0) UDsMagic::Life(By, H, nullptr);
		if (ADsPlayer* P = Cast<ADsPlayer>(By); P && P->IsPlayerControlled()) { if (E->Mpp != 0) P->Mp = FMath::Clamp(P->Mp - E->Mpp, 0.f, Ds::MaxMp()); if (E->Soul > 0) Ds::Save.Souls += E->Soul; }
	}
	GuardedIll = FVector::ZeroVector;
}
float LeftOf(const ADsFighter* V, int32 State) { float R = 0; EachOn(V, [&R, State](const FEffect& E, const UDsMagic::FLast& L) { if (E.State == State && E.Sec > 0) R = FMath::Max(R, L.Left / E.Sec); }); return R; }
FVector Filled(const ADsFighter* V)
{
	const UDsMagic* M = V ? UDsMagic::Of(V) : nullptr; const UDsMagic::FLying* B = M ? M->Bodies.Find(TWeakObjectPtr<ADsFighter>(const_cast<ADsFighter*>(V))) : nullptr; if (!B) return FVector::ZeroVector; const FBeing Me = Being(V);
	return FVector(B->Poison / FMath::Max(1.f, Me.Poison), B->Plague / FMath::Max(1.f, Me.Plague), B->Bleed / FMath::Max(1.f, Me.Bleed));
}
void Give(ADsFighter* V, int32 Id, ADsFighter* By, float Pow) { Lay(V, Id, By, Pow, false); }
void Put(ADsFighter* V, int32 Id) { Lay(V, Id, nullptr, 1, true); }
FString Says(const ADsFighter* V) { FString R; const UDsMagic* M = V ? UDsMagic::Of(V) : nullptr; const UDsMagic::FLying* B = M ? M->Bodies.Find(const_cast<ADsFighter*>(V)) : nullptr; if (B) for (const UDsMagic::FLast& L : B->L) R += FString::Printf(TEXT("%d(%.0f) "), L.Id, L.Left); return R; }
void Take(ADsFighter* V, int32 Id) { if (UDsMagic* M = V ? UDsMagic::Of(V) : nullptr) M->Drop(V, [Id](const FEffect& E) { return E.Id == Id; }); }
static void Lay(ADsFighter* V, int32 Id, ADsFighter* By, float Pow, bool bEvent)
{
	UDsMagic* M = V ? UDsMagic::Of(V) : nullptr; const FEffect* E = Effect(Id); if (!M || !E || V->bDead) return; if (!bEvent && (V == By ? !E->bSelf : By && By->Team == V->Team ? !E->bFriend : !E->bEnemy)) return;
	const FBeing Me = Being(V); if (E->State == 24 && Me.bFree) return;

	if ((E->Poison > 0 && Me.Poison >= 999) || (E->Plague > 0 && Me.Plague >= 999) || (E->Bleed > 0 && Me.Bleed >= 999)) return;

	if (!bEvent && (E->Poison > 0 || E->Plague > 0 || E->Bleed > 0))
	{
		if (Has(V, E->State)) return; UDsMagic::FLying& B = M->Bodies.FindOrAdd(V); bool bFull = false; const FVector Off = GuardedIll;
		auto Fill = [&bFull](float& Now, double By1, float Full) { if (By1 <= 0) return; Now += float(By1); if (Now >= Full) { Now = 0; bFull = true; } };
		if (E->Poison > 0) Fill(B.Poison, E->Poison - Off.X, Me.Poison); if (E->Plague > 0) Fill(B.Plague, E->Plague - Off.Y, Me.Plague); if (E->Bleed > 0) Fill(B.Bleed, E->Bleed - Off.Z, Me.Bleed); if (!bFull) return;
		UE_LOG(LogTemp, Display, TEXT("Ds: %s falls ill: effect %d, state %d"), *V->Chr, Id, E->State);
		if (V->IsPlayerControlled()) { const bool bP = E->Poison > 0, bL = E->Plague > 0; M->Told = bP ? DSW(C6128489) : bL ? DSW(80A00146) : DSW(5695CEC0); M->ToldAt = V->GetWorld()->GetTimeSeconds(); M->ToldIcon = E->Icon; DsSound::Ui(V, bP ? TEXT("sys_status_poison") : bL ? TEXT("sys_status_plagued") : TEXT("sys_status_bleeding")); }
	}
	switch (E->State)
	{
	case 10: Cure(V, false); return;
	case 13: Cure(V, true); return;
	case 14:
		for (const auto& F : E->Fx) { const bool b = V->GetMesh()->DoesSocketExist(F.Value); ADsField::Play(V, F.Key, b ? V->GetMesh()->GetSocketLocation(F.Value) : V->Chest(), FRotator(0, V->GetActorRotation().Yaw - 90, 0), V->GetMesh(), b ? F.Value : FName()); }
		if (E->Hpr > 0 && !V->IsPlayerControlled()) UDsMagic::Life(V, V->HpMax * E->Hpr / 100 * Me.Steal, By); return;
	case 16:
		if (V->IsPlayerControlled() && !DsOnline::Session() && Ds::MapName(V->GetWorld()) != TEXT("Nexus")) { ADsEvents::Settle(V->GetWorld()); DsAgain::Rested(V); Ds::Store(); ADsMode::ArriveAt = NAME_None; UGameplayStatics::OpenLevel(V, TEXT("Nexus"), true, TEXT("?Game=/Script/NexusUE.DsMode")); } return;
	case 4: case 18: case 23: case 38: case 42: return;
	default: break;
	}
	const bool bEver = E->State == 69 || E->Sec < 0; if (!bEver && E->Sec <= 0) { const float H = E->Hp * (E->bMag || E->bFaith ? Pow : 1.f) + V->HpMax * E->Hpr / 100; if (H != 0) UDsMagic::Life(V, H, By); return; }
	const float For = bEver ? 1e9f : E->Sec; if (UDsMagic::FLying* B = M->Bodies.Find(V)) if (UDsMagic::FLast* Was = B->L.FindByPredicate([Id](const UDsMagic::FLast& X) { return X.Id == Id; })) { Was->Left = For; Was->Pow = Pow; Was->By = By; return; }

	const int32 Cat = E->Cat; if (Cat && Cat != 3) M->Drop(V, [Cat](const FEffect& X) { return X.Cat == Cat; });
	UDsMagic::FLast L; L.Id = Id; L.Left = For; L.Due = E->Every; L.Pow = Pow; L.By = By; M->Show(V, L); M->Bodies.FindOrAdd(V).L.Add(MoveTemp(L));
}
}

UDsMagic* UDsMagic::Of(const UObject* O) { const UWorld* W = O ? O->GetWorld() : nullptr; return W ? W->GetSubsystem<UDsMagic>() : nullptr; }
void UDsMagic::Initialize(FSubsystemCollectionBase& C) { Super::Initialize(C); Ds::Load(); DsMagic::Load(); }
TStatId UDsMagic::GetStatId() const { RETURN_QUICK_DECLARE_CYCLE_STAT(UDsMagic, STATGROUP_Tickables); }

void UDsMagic::Life(ADsFighter* V, float Take, ADsFighter* By)
{
	if (!V || V->bDead) return; if (Take < 0) { V->Hp = FMath::Min(V->HpMax, V->Hp - Take * DsMagic::Heal(V)); return; }
	V->Hp -= Take; if (V->bNoDie && V->Hp < 1) V->Hp = 1; V->LastHurt = V->GetWorld()->GetTimeSeconds(); if (V->Hp <= 0) { V->Hp = 0; V->Die(By); }
}

static int32 DsGlowOn(ADsFighter* V, const FString& Kit, UStaticMesh* M)
{
	return DsGive::Blade(V, Kit);
}

static void DsAilShow(ADsFighter* V, int32 State, TArray<int32>& Out)
{
	USkeletalMeshComponent* M = V->GetMesh(); const FRotator R(0, V->GetActorRotation().Yaw - 90, 0); const bool bBig = !V->IsPlayerControlled() && !V->bPerson && V->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() > 130; const int32 Form = DsGive::Form(V); const FString& C = V->Chr;
	auto On = [&](const TCHAR* Kit, const TCHAR* Bn, bool bWorn = false)
	{
		const FName B = M->DoesSocketExist(Bn) ? FName(Bn) : M->DoesSocketExist(*(C + TEXT("_") + Bn)) ? FName(*(C + TEXT("_") + Bn)) : NAME_None; const FVector At = B.IsNone() ? V->Chest() : M->GetSocketLocation(B);
		if (bWorn && V->Worn().Num()) { for (USkeletalMeshComponent* W : V->Worn()) if (const int32 Nr = ADsField::Play(V, Kit, At, R, W, B)) Out.Add(Nr); }
		else if (const int32 Nr = ADsField::Play(V, Kit, At, R, M, B)) Out.Add(Nr);
	};
	switch (State)
	{
	case 2: On(bBig ? TEXT("magic_poison_cloud_status_xl_10002") : TEXT("magic_poison_cloud_status_021718"), TEXT("spine1")); break;
	case 5: On(bBig ? TEXT("magic_death_cloud_status_xl_10003") : TEXT("magic_death_cloud_status_022425"), TEXT("spine1")); break;
	case 6:
		if (C == TEXT("c3070")) On(TEXT("condition_abnormality_bleeding_bodyform_10001_3070_slug"), TEXT("spine1")); else if (C == TEXT("c3071")) On(TEXT("condition_abnormality_bleeding_bodyform_10001_3071_phosphslug"), TEXT("spine1"));
		else if (C.StartsWith(TEXT("c313")) || C == TEXT("c3120")) On(TEXT("condition_abnormality_bleeding_bodyform_200_bugbear"), TEXT("spine1")); else if (C == TEXT("c4050")) On(TEXT("condition_abnormality_bleeding_bodyform_10001_4050_flamelurker"), TEXT("spine1"));
		else if (C == TEXT("c5000") || C == TEXT("c5001")) On(TEXT("condition_abnormality_bleeding_bodyform_10001_1502_phalanx"), TEXT("spine1")); else if (Form == 1) On(TEXT("condition_abnormality_bleeding_soulform_000205"), TEXT("spine1")); else if (Form == 2) On(TEXT("condition_abnormality_bleeding_bluephantom_000206"), TEXT("spine1")); else if (Form == 3) On(TEXT("condition_abnormality_bleeding_blackphantom_000207"), TEXT("spine1"));
		else if (bBig) On(TEXT("condition_abnormality_bleeding_bodyform_10001"), TEXT("spine1")); else { On(TEXT("condition_abnormality_bleeding_bodyform_10001_bk"), TEXT("spine1")); On(TEXT("condition_abnormality_bleeding_bodyform_10001_ft"), TEXT("spine1")); }
		break;
	case 3: { int32 n = 0; for (USkeletalMeshComponent* W : V->Worn()) if (!W->ComponentHasTag(TEXT("face")) && n++ < 3) if (const int32 Nr = ADsField::Play(V, TEXT("leechmonger_abnormality_leeches_199"), V->Chest(), R, W, TEXT("spine1"))) Out.Add(Nr); break; }
	case 30: On(TEXT("player_condition_abnormality_web_000197_skinned"), TEXT("spine1"), true); break;
	case 32: On(TEXT("miracle_anti_magic_state_023313"), TEXT("spine1")); On(TEXT("anti_magic_body_embers_01"), TEXT("spine1")); break;
	case 33: On(TEXT("player_vod_attached_flies01"), TEXT("spine2")); break;
	default: break;
	}
}
void UDsMagic::Show(ADsFighter* V, FLast& L)
{
	const DsMagic::FEffect* E = DsMagic::Effect(L.Id); if (!E) return; USkeletalMeshComponent* M = V->GetMesh(); const FRotator R(0, V->GetActorRotation().Yaw - 90, 0);
	if (!E->Fx.Num()) DsAilShow(V, E->State, L.Fx);
	for (const auto& F : E->Fx)
	{
		int32 Nr = 0; if (F.Value == DsOnWeapon) { UStaticMesh* W = V->RHand ? V->RHand->GetStaticMesh().Get() : nullptr; L.On = W; if (W) Nr = DsGlowOn(V, F.Key, W); }
		else { const bool b = M->DoesSocketExist(F.Value); Nr = ADsField::Play(V, F.Key, b ? M->GetSocketLocation(F.Value) : V->Chest(), R, M, b ? F.Value : FName()); } if (Nr) L.Fx.Add(Nr);
	}
	if (!E->Loop.IsEmpty() && !L.Snd) L.Snd = DsSound::Cue(V, E->Loop, V->Chest(), M);
}
void UDsMagic::Hide(FLast& L) { for (int32& N : L.Fx) { DsGive::Unblade(N); ADsField::End(this, N); } L.Fx.Reset(); if (L.Snd) DsSound::Stop(this, L.Snd); L.Snd = 0; }
void UDsMagic::Drop(ADsFighter* V, TFunctionRef<bool(const DsMagic::FEffect&)> Which)
{
	if (FLying* Y = Bodies.Find(V)) for (int32 i = Y->L.Num() - 1; i >= 0; --i) { const DsMagic::FEffect* E = DsMagic::Effect(Y->L[i].Id); if (!E || Which(*E)) { Hide(Y->L[i]); Y->L.RemoveAt(i); } }
}

void UDsMagic::NextMove(ADsPlayer* P) { const bool bFirst = Going.At == 0 && !Going.bOut; EndFx(P); Going.T = -0.001; P->Do(Going.S[Going.At].Clip, bFirst ? 0.1f : 0.05f); }

void UDsMagic::EndFx(ADsPlayer* P, bool bAll) { for (int32 i = Going.Fx.Num() - 1; i >= 0; --i) if (bAll || Going.Fx[i].Value < 1e8f) Stop(P, i); }
void UDsMagic::Stop(ADsPlayer* P, int32 i) { int32 Nr = Going.Fx[i].Key; Going.Fx.RemoveAt(i); if (Going.Kill.Remove(Nr)) ADsField::Kill(P, Nr); else ADsField::End(P, Nr); }

void UDsMagic::Events(ADsPlayer* P, double T0, double T1)
{
	const DsMagic::FSpell* S = DsMagic::Find(Going.Id); if (!S) return; const FStep& X = Going.S[Going.At]; const TArray<DsMagic::FPart>& L = Going.bLeft ? S->Left : S->Right; USkeletalMeshComponent* M = P->GetMesh();
	for (int32 i = Going.Fx.Num() - 1; i >= 0; --i) if (T1 >= Going.Fx[i].Value) Stop(P, i);
	if (!L.IsValidIndex(X.Part)) return; const DsMagic::FPart& Q = L[X.Part]; const float Feet = P->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(); static TSet<FString> Lost;
	for (const DsMagic::FFx& F : Q.Fx) if (F.T > T0 && F.T <= T1 && !Lost.Contains(F.Kit))
	{
		const FString Bn = F.Bone.ToString(); int32 Nr = 0;
		if (Bn.StartsWith(TEXT("wp:")))
		{
			UStaticMeshComponent* C = P->RHand.Get(); if (!C || !C->GetStaticMesh()) continue; FVector Wp = FVector::ZeroVector; DsWeaponPoint(C->GetStaticMesh(), FCString::Atoi(*Bn.Mid(3)), Wp);
			Nr = ADsField::Play(P, F.Kit, C->GetComponentTransform().TransformPosition(Wp), C->GetComponentRotation(), C);
		}
		else if (F.Hang.bOn && (F.Hang.Bone.IsNone() || M->DoesSocketExist(F.Hang.Bone))) Nr = ADsField::PlayHung(P, F.Kit, F.Hang, X.Clip, F.T);
		else
		{
			const bool b = !F.Bone.IsNone() && M->DoesSocketExist(F.Bone); const FVector At = b ? M->GetSocketLocation(F.Bone) : P->GetActorLocation() - FVector(0, 0, Feet);
			Nr = ADsField::Play(P, F.Kit, At, FRotator(0, P->GetActorRotation().Yaw - 90, 0), M, b ? F.Bone : FName());
		} if (!Nr) { Lost.Add(F.Kit); continue; }
		if (F.Ends == 0) { Going.Fx.Emplace(Nr, 1e9f); if (F.Life > 0) ADsField::After(P, F.Life, [Nr](UWorld* W) { int32 N = Nr; ADsField::End(W, N); }); }
		else if (F.D > 0.05f) { Going.Fx.Emplace(Nr, F.T + F.D); if (F.Ends == 2) Going.Kill.Add(Nr); }
	}
	for (const DsMagic::FSn& N : Q.Sn) if (N.T > T0 && N.T <= T1 && (X.bOwn || N.Cue.StartsWith(TEXT("mg_"))))
	{
		const FDsHear H = DsSound::Of(P); const bool b = !N.Bone.IsNone() && M->DoesSocketExist(N.Bone); DsSound::Cue(P, N.Cue, b ? M->GetSocketLocation(N.Bone) : P->Chest(), M, 1, b ? N.Bone : FName(), &H);
	}
}

void UDsMagic::Fire(ADsPlayer* P, int32 Id, bool bLeft, float Pow)
{
	const DsMagic::FSpell* S = DsMagic::Find(Id); const DsMagic::FBullet* B = S ? DsMagic::Shot(S->Bullet) : nullptr; if (!B) return; const FName Hand(bLeft ? TEXT("l_hand") : TEXT("r_hand")); USkeletalMeshComponent* M = P->GetMesh();
	const FVector Ahead = P->GetActorForwardVector(), Src = M->DoesSocketExist(Hand) ? M->GetSocketLocation(Hand) : P->Chest() + Ahead * 60; ADsFighter* Aim = P->Lock.Get(); FVector Dir = Ahead;

	if (Aim) { const FVector To = (Aim->Chest() - Src).GetSafeNormal(); const double An = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(To | Ahead, -1.0, 1.0))); Dir = An <= B->Lim ? To : FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(Ahead, To), B->Lim / FMath::Max(1.0, An)).RotateVector(Ahead); }
	for (int32 i = 0; i < B->Num; ++i)
	{
		FVector At = Src, Off = FVector::ZeroVector, D = Dir; if (B->Ang != 0 || B->AngStep != 0) D = D.RotateAngleAxis(B->Ang + B->AngStep * i, FVector::UpVector); if (B->Up != 0) { FRotator R = D.Rotation(); R.Pitch = FMath::Clamp(R.Pitch + B->Up, -85.0, 85.0); D = R.Vector(); }
		if (B->Pos == 1)
		{
			const double An = FMath::FRand() * 2.0 * UE_DOUBLE_PI, Far = FMath::Sqrt(FMath::FRand()) * DsMagic::StormR; const FVector Me = P->GetActorLocation(), C = Me + FVector(FMath::Cos(An), FMath::Sin(An), 0) * Far; FHitResult H; FCollisionQueryParams Q(NAME_None, false, P); for (const TWeakObjectPtr<ADsFighter>& F : ADsFighter::All()) if (F.IsValid()) Q.AddIgnoredActor(F.Get());
			if (GetWorld()->LineTraceSingleByChannel(H, Me, C, ECC_Visibility, Q) || !GetWorld()->LineTraceSingleByChannel(H, C, C - FVector(0, 0, 600), ECC_Visibility, Q)) continue; At = H.ImpactPoint;
		}
		else if (B->Think) { const double An = FMath::DegreesToRadians(-90.0 + 180.0 * i / FMath::Max(1, B->Num - 1)); Off = FVector(-20, FMath::Sin(An) * DsMagic::FunnelR, 30 + FMath::Cos(An) * DsMagic::FunnelR); }
		ADsSpell::Loose(P, B->Id, At, D, Aim, Pow, Off);
	}
}

void UDsMagic::Tick(float Dt)
{ TRACE_CPUPROFILER_EVENT_SCOPE(DsMagicTick);
	Super::Tick(Dt);
	for (int32 i = Volleys.Num() - 1; i >= 0; --i)
	{
		FVolley& V = Volleys[i]; ADsPlayer* P = V.P.Get(); const DsMagic::FSpell* S = DsMagic::Find(V.Id); const DsMagic::FBullet* B = S ? DsMagic::Shot(S->Bullet) : nullptr; if (!B || B->Gap <= 0 || !P || P->bDead) { Volleys.RemoveAt(i); continue; }
		const float Rest = V.Left; V.Left -= Dt; V.Due -= Dt; while (V.Due <= 0 && V.Due + Dt <= Rest) { V.Due += B->Gap; Fire(P, V.Id, V.bLeft, V.Pow); } if (V.Left <= 0) Volleys.RemoveAt(i);
	}
	TArray<TWeakObjectPtr<ADsFighter>> Who; Bodies.GetKeys(Who);
	for (const TWeakObjectPtr<ADsFighter>& W : Who)
	{
		ADsFighter* V = W.Get(); FLying* Y = Bodies.Find(W); if (!Y) continue; if (!V || V->bDead) { for (FLast& L : Y->L) Hide(L); Bodies.Remove(W); continue; }
		for (float* K : { &Y->Poison, &Y->Plague, &Y->Bleed }) *K = FMath::Max(0.f, *K - 5 * Dt);
		TArray<TPair<float, TWeakObjectPtr<ADsFighter>>> Loss;
		for (int32 i = Y->L.Num() - 1; i >= 0; --i)
		{
			FLast& L = Y->L[i]; const DsMagic::FEffect* E = DsMagic::Effect(L.Id); if (!E || (L.Left -= Dt) <= 0) { Hide(L); Y->L.RemoveAt(i); continue; }
			if (E->State != 69 && E->Every > 0 && (E->Hpr != 0 || E->Hp != 0) && (L.Due -= Dt) <= 0) { L.Due += E->Every; Loss.Emplace((V->HpMax * E->Hpr / 100 + E->Hp) * E->Every, L.By); }

			if (E->Fx.Num() && E->Fx[0].Value == DsOnWeapon && V->RHand && L.On.Get() != V->RHand->GetStaticMesh().Get()) { for (int32& N : L.Fx) { DsGive::Unblade(N); ADsField::End(this, N); } L.Fx.Reset(); Show(V, L); }
		}
		for (const auto& X : Loss) if (!V->bDead) Life(V, X.Key, X.Value.Get() == V ? nullptr : X.Value.Get());
	}
}

ADsSpell::ADsSpell() { PrimaryActorTick.bCanEverTick = true; SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root"))); }
void ADsSpell::EndPlay(const EEndPlayReason::Type R) { if (Pic) ADsField::End(this, Pic); for (int32 N : Noise) DsSound::Stop(this, N); Super::EndPlay(R); }

static FRotator DsAlong(const FVector& D) { return FRotationMatrix::MakeFromYZ(D, FMath::Abs(D.GetSafeNormal().Z) > 0.95 ? FVector::XAxisVector : FVector::ZAxisVector).Rotator(); }

ADsSpell* ADsSpell::Loose(ADsFighter* By, int32 Bullet, const FVector& At, const FVector& Dir, ADsFighter* Aim, float InPow, const FVector& InHang)
{
	const DsMagic::FBullet* Q = DsMagic::Shot(Bullet); if (!Q || !By || !By->GetWorld()) return nullptr; const FVector D = Dir.IsNearlyZero() ? By->GetActorForwardVector() : Dir.GetSafeNormal();

	const FVector From = Q->Follow ? By->Chest() + By->GetActorRotation().RotateVector(InHang) : At; FActorSpawnParameters SP; SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ADsSpell* S = By->GetWorld()->SpawnActor<ADsSpell>(From, DsAlong(D), SP); if (!S) return nullptr;
	S->B = Q; S->Number = Bullet; S->Source = By; S->Goal = Aim; S->Side = By->TeamType; S->Pow = InPow; S->Out = From; S->Hang = InHang; S->Vel = Q->Follow ? FVector::ZeroVector : D * Q->V0 * 100;
	static const TCHAR* const Of[] = { TEXT("Iron"), TEXT("Wood"), TEXT("Wood"), TEXT("Body"), TEXT("Fire"), TEXT("Energy"), TEXT("None") }; static const TCHAR* const How[] = { TEXT("Slashing"), TEXT("Blowing"), TEXT("Piercing") }; S->Kind = FString(Of[FMath::Clamp(Q->Of, 0, 6)]) + TEXT("|") + How[FMath::Clamp(Q->How, 0, 2)] + TEXT("|Small");
	if (!Q->Fx.IsEmpty()) S->Pic = ADsField::Play(S, Q->Fx, From, S->GetActorRotation(), S->GetRootComponent());
	for (const FString& N : Q->Sn) { const int32 Nr = DsSound::Cue(S, N, From, S->GetRootComponent()); if (Nr && (N.EndsWith(TEXT("_lp")) || N.EndsWith(TEXT("_projectile")))) S->Noise.Add(Nr); }
	if (Q->Shooter > 0) DsMagic::Give(By, Q->Shooter, By, InPow);
	for (int32 E : Q->Se) if (const DsMagic::FEffect* X = DsMagic::Effect(E)) if (X->State == 38 || X->State == 39) DsMagic::Lure(By, From, X->State == 39 ? 13.f : 5.f);
	return S;
}

void ADsSpell::Reached(ADsFighter* V, const FVector& At)
{
	Met.Add(V, Age); ADsFighter* By = Source.Get();
	if (const DsMagic::FHurt* H = DsMagic::Hurt(B->Atk)) { FDsBlow W; W.Phys = H->Phys * Pow; W.Mag = H->Mag * Pow; W.Fire = H->Fire * Pow; W.Stam = H->Stam; W.Push = H->Push; W.Lvl = H->Lvl; W.Rad = B->R; W.bShot = true; W.Kind = Kind; if (const FDsAtk* A = Ds::PAtk.Find(B->Atk)) W.Of(*A);   V->Take(W, By, At); }
	for (int32 E : B->Se) if (IsValid(V) && !V->bDead) DsMagic::Give(V, E, By, Pow);
}

bool ADsSpell::Funnel()
{
	ADsFighter* By = Source.Get(); ADsFighter* Best = nullptr; double Near = B->Find * 100; if (!By) return false;
	for (const TWeakObjectPtr<ADsFighter>& Q : ADsFighter::All())
	{
		ADsFighter* V = Q.Get(); if (!V || V->GetWorld() != GetWorld() || V->bDead || V->IsHidden() || !ADsFighter::Hostile(By, V)) continue; const double D = FVector::Dist(V->Chest(), GetActorLocation()); if (D >= Near) continue;
		FHitResult H; FCollisionQueryParams P(NAME_None, false, this); P.AddIgnoredActor(By); P.AddIgnoredActor(V); if (GetWorld()->LineTraceSingleByChannel(H, GetActorLocation(), V->Chest(), ECC_Visibility, P)) continue; Near = D; Best = V;
	}
	if (!Best) return false; Loose(By, B->Next, GetActorLocation(), Best->Chest() - GetActorLocation(), Best, Pow); Destroy(); return true;
}

void ADsSpell::Over(const FVector& At, const FVector& Normal, const FHitResult* Wall, bool bHit)
{
	if (bHit) { if (ADsFighter* By = Source.Get()) By->Noise(At, 10, 0.5f, 7); if (!B->HitFx.IsEmpty()) ADsField::Play(this, B->HitFx, At, DsAlong(Normal)); for (const FString& N : B->HitSn) DsSound::Cue(this, N, At); if (Wall && B->Atk) ADsField::Hit(this, ADsField::Ground(GetWorld(), *Wall), Kind, At, Normal); }

	if (B->Next > 0 && !B->Think && Source.IsValid()) { const FVector F = GetActorRightVector().GetSafeNormal2D(); Loose(Source.Get(), B->Next, At + Normal * 4, F, Goal.Get(), Pow); } Destroy();
}

void ADsSpell::Tick(float Dt)
{
	Super::Tick(Dt); if (!B || !Source.IsValid()) { Destroy(); return; } Age += Dt; if (B->Think && Funnel()) return;
	if (B->Life >= 0 && Age >= B->Life) { Over(GetActorLocation(), FVector::UpVector, nullptr, false); return; }
	const FVector Was = GetActorLocation(); FVector Next = Was;
	if (B->Follow) Next = Source->Chest() + Source->GetActorRotation().RotateVector(Hang);
	else if (Vel.SizeSquared() > 1)
	{
		const bool bIn = FVector::Dist(Out, Was) < B->Dist * 100; double Sp = Vel.Size(); if (Age >= B->AccFrom) Sp = FMath::Clamp(Sp + (bIn ? B->AccIn : B->AccOut) * 100 * Dt, FMath::Min(Sp, B->VMin * 100.0), FMath::Max(Sp, B->VMax * 100.0)); FVector D = Vel.GetSafeNormal();

		if (B->Home > 0 && Goal.IsValid() && !Goal->bDead) { const FVector To = Goal->Chest() - Was; const FVector N = To.GetSafeNormal(); const double An = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(N | D, -1.0, 1.0))); if (FVector::Dist(Out, Was) >= B->HomeAt * 100 && An > 0.01) D = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(D, N), FMath::Min(1.0, B->Home * Dt / An)).RotateVector(D); }
		Vel = D * Sp; Vel.Z -= (bIn ? B->GIn : B->GOut) * 100 * Dt; Next = Was + Vel * Dt; SetActorRotation(DsAlong(Vel));
	}
	const float Full = B->RMax >= 0 ? B->RMax : B->R, Rad = 100 * (B->Spread > 0 ? FMath::Lerp(B->R, Full, FMath::Min(1.f, Age / B->Spread)) : B->R);
	const bool bFlies = Vel.SizeSquared() > 1; const DsMagic::FHurt* Hit = DsMagic::Hurt(B->Atk); if (Hit) ADsFighter::Sweeping().Broadcast(Source.Get(), Was, Next + FVector(0, 0, 0.1), Rad, Hit->Fire > 0);
	FHitResult H; bool bWall = false; const TArray<TWeakObjectPtr<ADsFighter>> Them = ADsFighter::All();   FCollisionQueryParams Q(NAME_None, false, this); for (const TWeakObjectPtr<ADsFighter>& P : Them) if (P.IsValid()) Q.AddIgnoredActor(P.Get());
	if (bFlies && GetWorld()->LineTraceSingleByChannel(H, Was, Next, ECC_Visibility, Q)) { bWall = true; Next = H.ImpactPoint; } SetActorLocation(Next);
	if (Hit || B->Se.Num() || bFlies) for (const TWeakObjectPtr<ADsFighter>& P : Them)
	{
		ADsFighter* V = P.Get(); if (!V || V->GetWorld() != GetWorld() || V->bDead || V->IsHidden()) continue; if (V == Source.Get() ? !B->bOwner : !B->bBoth && !DsOrder::Hurts(Side, V->TeamType)) continue;
		if (const float* Last = Met.Find(P)) { if (!B->bEndless) continue; float Gap = DsMagic::TouchGap; for (int32 E : B->Se) if (const DsMagic::FEffect* X = DsMagic::Effect(E)) if (X->Every > 0) Gap = X->Every; if (Age - *Last < Gap) continue; }
		const UCapsuleComponent* C = V->GetCapsuleComponent(); const FVector U(0, 0, C->GetScaledCapsuleHalfHeight_WithoutHemisphere()), M = V->GetActorLocation(); FVector X1, X2; FName Bn = NAME_None; if (V->Flesh.Num()) { if (!V->Touched(Was, Next, Rad, X1, Bn)) continue; } else { FMath::SegmentDistToSegmentSafe(Was, Next + FVector(0, 0, 0.01), M - U, M + U, X1, X2); if (FVector::Dist(X1, X2) > C->GetScaledCapsuleRadius() + Rad) continue; } TGuardValue<FName> Sb(ADsFighter::StruckBone, Bn);

		if (!bFlies) { FHitResult Between; if (GetWorld()->LineTraceSingleByChannel(Between, Next + FVector(0, 0, 30), V->Chest(), ECC_Visibility, Q)) continue; }
		Reached(V, X1); if (!IsValid(this)) return; if (bFlies && !B->bPen) { Over(X1, -Vel.GetSafeNormal(), nullptr, true); return; } if (!bFlies && !B->bPen && !B->bEndless && !Hit) { Destroy(); return; }
		if (!B->HitFx.IsEmpty()) ADsField::Play(this, B->HitFx, X1, GetActorRotation());
	}
	if (bWall) Over(H.ImpactPoint, H.ImpactNormal, &H, true);
}
