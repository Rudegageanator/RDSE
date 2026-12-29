#include "DsData.h"
#include "DsGuest.h"
#include "DsOnline.h"
#include "DsCleanBody.h"
#include "DsCleanLib.h"
#include "DsFogPage.h"
#include "DsMenu.h"
#include "DsMagic.h"
#include "DsWords.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Animation/AnimSequence.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/SkeletalMeshComponent.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/PackageName.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"

namespace Ds
{
TMap<int32, FDsNpc> Npc; TMap<int32, FDsAtk> Atk, PAtk; TMap<int32, TMap<int32, FDsBeh>> NBeh, PBeh; TMap<int32, FDsShot> Shot; TMap<FString, TMap<int32, int32>> Alias; TMap<FString, TMap<int32, FDsMove>> Moves; TMap<int32, FDsSp> Sp; TMap<int32, FDsNgp> Ngp;
TMap<int32, TArray<FDsLot>> Lots; TMap<int32, FDsWep> Wep; TMap<int32, FDsArm> Arm; TMap<int32, FDsGood> Good; TMap<int32, FDsRing> Ring; TArray<FDsClass> Classes; TArray<FDsSale> Shop; TMap<int32, int32> GoodShot;
TMap<FString, FDsMapData> Maps; FDsSave Save; FDsLua Lua; TMap<int32, TPair<FString, FString>> Minds;
static TMap<int32, TArray<float>> Curves;
typedef TSharedPtr<FJsonObject> FJ; typedef TSharedPtr<FJsonValue> FV;

static float F(const FJ& O, const TCHAR* K, float D = 0) { double V; return O->TryGetNumberField(FStringView(K), V) ? (float)V : D; }
static int32 I(const FJ& O, const TCHAR* K, int32 D = 0) { double V; return O->TryGetNumberField(FStringView(K), V) ? (int32)V : D; }
static FString S(const FJ& O, const TCHAR* K) { FString V; O->TryGetStringField(FStringView(K), V); return V; }
static const TArray<FV>* Arr(const FJ& O, const TCHAR* K) { const TArray<FV>* A = nullptr; return O->TryGetArrayField(FStringView(K), A) ? A : nullptr; }
static TArray<int32> Ints(const FJ& O, const TCHAR* K) { TArray<int32> R; if (const TArray<FV>* A = Arr(O, K)) for (const FV& V : *A) R.Add((int32)V->AsNumber()); return R; }
static FVector Vec(const FJ& O, const TCHAR* K) { FVector R = FVector::ZeroVector; if (const TArray<FV>* A = Arr(O, K)) for (int32 i = 0; i < A->Num() && i < 3; ++i) R[i] = (*A)[i]->AsNumber(); return R; }
static FVector2f Win(const FJ& O, const TCHAR* K) { const FVector V = Vec(O, K); return Arr(O, K) ? FVector2f(V.X, V.Y) : FVector2f(-1, -1); }
static void Each(const FJ& O, const TCHAR* K, TFunctionRef<void(const FString&, const FV&)> Fn) { const FJ* X = nullptr; if (O->TryGetObjectField(FStringView(K), X)) for (const auto& P : (*X)->Values) Fn(FString(*P.Key), P.Value); }

static TMap<int32, TPair<int32, bool>> GuardX[2];   using FDsTimes = TMap<FString, TMap<int32, TArray<FVector2f>>>; static FDsTimes WeakX, FirmX, SoftX, HoldX; struct FDsPushRow { float T = 0, Dec = 0; bool bAll = false; }; static TMap<int32, FDsPushRow> PushX[2];
void GuardRules(int32 Row, FDsAtk& A, bool bPc) { if (const TPair<int32, bool>* X = GuardX[bPc].Find(Row)) { A.Cancel = X->Key; A.bNoGuard = X->Value; } if (const FDsPushRow* P = PushX[bPc].Find(Row)) { A.PushT = P->T; A.PushDec = P->Dec; A.bPushAll = P->bAll; } }
static bool InTimes(const FDsTimes& Of, const FString& Chr, int32 Clip, float Time)
{
	const TMap<int32, TArray<FVector2f>>* M = Of.Find(Chr); if (!M || Clip < 0) return false; const TArray<FVector2f>* W = M->Find(Clip); if (!W) if (const TMap<int32, int32>* Al = Alias.Find(Chr)) if (const int32* K = Al->Find(Clip)) W = M->Find(*K);
	if (W) for (const FVector2f& X : *W) if (Time >= X.X && Time <= X.Y) return true; return false;
}
int32 GuardFloor(int32 Lvl, int32 Mot, bool bTwo) { const int32 T = Lvl == 4 ? (Mot == 47 ? 130 : Mot == 48 ? 140 : 200) : Lvl == 6 || Lvl == 7 ? (Mot == 47 ? 115 : Mot == 48 ? 125 : 155) : -1000; return bTwo ? T - 20 : T; }
bool Weak(const FString& Chr, int32 Clip, float Time) { return InTimes(WeakX, Chr, Clip, Time); }
bool Firm(const FString& Chr, int32 Clip, float Time) { return InTimes(FirmX, Chr, Clip, Time); }
bool Soft(const FString& Chr, int32 Clip, float Time) { return InTimes(SoftX, Chr, Clip, Time); }

struct FDsNoiseAt { int32 Row = 0; float In = 0, Out = 0; }; static TMap<FString, TMap<int32, FDsNoiseAt>> NoiseX; static TSet<int32> LoudX; static TArray<FString> SeeX;
int32 NoiseRow(const FString& Chr, int32 Clip, float Time) { const TMap<int32, FDsNoiseAt>* M = NoiseX.Find(Chr); const FDsNoiseAt* N = M ? M->Find(Clip) : nullptr; return N && Time >= N->In && Time <= N->Out ? N->Row : 0; }

FVector2f NoiseSize(int32 Row) { static const FVector2f Q[6] = { { 0, 0 }, { 0.5f, 2 }, { 6, 2 }, { 7, 2 }, { 10, 2 }, { 8, 2 } }; return Q[Row >= 0 && Row < 6 ? Row : 0]; }
bool Clanks(int32 Armour) { return LoudX.Contains(Armour); }

static void Lines(const FString& D, const TCHAR* File, TArray<FString>& L)
{
	FFileHelper::LoadFileToStringArray(L, *(D + File)); TArray<FString> O; if (!FFileHelper::LoadFileToStringArray(O, *(D + TEXT("odd.txt")))) return;
	const bool bWin = FString(File) == TEXT("aiwin.txt"); for (const FString& X : O) if (bWin ? X.StartsWith(TEXT("win ")) : !X.StartsWith(TEXT("win ")) && !X.StartsWith(TEXT("same "))) L.Add(bWin ? X.Mid(4) : X);
}
static void ReadSenses()
{
	TArray<FString> W; int32 N = 0;
	for (const FString& X : SeeX)
	{
		X.ParseIntoArrayWS(W); FDsNpc* P = W.Num() >= 16 ? Npc.Find(FCString::Atoi(*W[1])) : nullptr; if (!P) continue; auto Fl = [&W](int32 i) { return FCString::Atof(*W[i]); }; auto Nr = [&W](int32 i) { return FCString::Atoi(*W[i]); }; ++N;
		P->Eye = Fl(2); P->EyeUp = Fl(3); P->EyeSide = Fl(4); P->Nose = Fl(5); P->Cut = Fl(6); P->Start = Fl(7); P->SeeFor = Fl(8) / 30; P->HearFor = Fl(9) / 30; P->ToCaution = Nr(10); P->ToFind = Nr(11); P->CautionGoal = Nr(12); P->FindGoal = Nr(13); P->Smash = Nr(14); P->IdleLife = Fl(15); P->WallHome = W.Num() > 16 ? Fl(16) : 0;
	}
	UE_LOG(LogTemp, Display, TEXT("Ds: %d with senses, %d with clips that can be heard"), N, NoiseX.Num()); SeeX.Empty();
}
bool NoTurn(const FString& Chr, int32 Clip, float Time, const FVector2f& One) { const TMap<int32, TArray<FVector2f>>* M = HoldX.Find(Chr); return M && M->Contains(Clip) ? InTimes(HoldX, Chr, Clip, Time) : FDsMove::In(One, Time); }

static FDsAtk ReadAtk(const FJ& O)
{
	FDsAtk A; A.Phys = F(O, TEXT("phys")); A.Mag = F(O, TEXT("mag")); A.Fire = F(O, TEXT("fire")); A.Stam = F(O, TEXT("stam")); A.CP = F(O, TEXT("cp")); A.CM = F(O, TEXT("cm")); A.CF = F(O, TEXT("cf")); A.CS = F(O, TEXT("cs"));
	A.Push = F(O, TEXT("push")); A.Rad = F(O, TEXT("rad")); A.Lvl = I(O, TEXT("lvl")); A.Poise = I(O, TEXT("poise")); A.Rep = F(O, TEXT("rep")); A.CRep = F(O, TEXT("crep")); A.RDef = F(O, TEXT("rdef")); A.CSa = F(O, TEXT("csa")); { const TArray<TSharedPtr<FJsonValue>>* H; if (O->TryGetArrayField(TEXT("h"), H)) for (const auto& V : *H) { const auto& Q = V->AsArray(); A.Shape.Add(FVector(Q[0]->AsNumber(), Q[1]->AsNumber(), Q[2]->AsNumber())); } }
	return A;
}

static FDsPlace ReadPlace(const FJ& O)
{
	FDsPlace P; P.Name = S(O, TEXT("n")); if (P.Name.IsEmpty()) P.Name = S(O, TEXT("part")); P.Npc = I(O, TEXT("npc")); P.Ent = I(O, TEXT("ent")); P.Talk = I(O, TEXT("talk")); P.Stay = I(O, TEXT("stay")); P.Pos = Vec(O, TEXT("pos")); P.Dim = Vec(O, TEXT("dim")); P.Yaw = F(O, TEXT("yaw")); P.Lots = Ints(O, TEXT("lots")); P.Shape = I(O, TEXT("shape")); return P;
}

static void ReadThink(const FJ& O, FDsNpc& N)
{
	const FJ* T = nullptr;
	if (O->TryGetObjectField(FStringView(TEXT("think")), T) && (*T)->Values.Num()) { const FJ& Q = *T; N.Eye = F(Q, TEXT("eye")); N.EyeX = F(Q, TEXT("ex")); N.Ear = F(Q, TEXT("ear")); N.Start = F(Q, TEXT("start")); N.Home = F(Q, TEXT("home")); N.MaxHome = F(Q, TEXT("maxhome")); N.BatHome = F(Q, TEXT("bathome"), N.BatHome); N.Near = F(Q, TEXT("near")); N.Mid = F(Q, TEXT("mid")); N.Far = F(Q, TEXT("far")); N.Out = F(Q, TEXT("out")); N.Forget = F(Q, TEXT("forget")); }
}

static void ReadNpc(const FString& K, const FJ& O)
{
	FDsNpc N; N.Id = FCString::Atoi(*K); N.Name = S(O, TEXT("nm")); N.Var = I(O, TEXT("var")); N.Goal = I(O, TEXT("goal")); N.Aoff = I(O, TEXT("aoff")); N.Team = I(O, TEXT("team")); N.Souls = I(O, TEXT("soul")); N.Hp = F(O, TEXT("hp"), 1); N.Stam = F(O, TEXT("stam"), 100); N.StamRec = F(O, TEXT("stamrec"), 10); N.Turn = F(O, TEXT("turn"), 180); N.DefKind[0] = F(O, TEXT("dsl")); N.DefKind[1] = F(O, TEXT("dbl")); N.DefKind[2] = F(O, TEXT("dth"));
	N.H = F(O, TEXT("h"), 1.5f); N.R = F(O, TEXT("r"), 0.4f); N.Def = F(O, TEXT("dp")); N.DefM = F(O, TEXT("dm")); N.DefF = F(O, TEXT("df")); N.GP = F(O, TEXT("gp")); N.GM = F(O, TEXT("gm")); N.GF = F(O, TEXT("gf")); N.GS = F(O, TEXT("gs")); N.Poise = F(O, TEXT("poise")); N.PoiseT = F(O, TEXT("poiset")); N.Sp = Ints(O, TEXT("sp")); N.Lots = Ints(O, TEXT("lots")); N.Mask = Ints(O, TEXT("mask")); N.ClearSp = I(O, TEXT("clearsp"));
	ReadThink(O, N); Npc.Add(N.Id, N);
}

static void ReadWep(const FString& K, const FJ& O)
{
	FDsWep W; W.Id = FCString::Atoi(*K); W.Name = S(O, TEXT("name")); W.Img = S(O, TEXT("img")); W.Model = I(O, TEXT("model")); W.Cat = I(O, TEXT("cat")); W.Mot = I(O, TEXT("mot")); W.Two = I(O, TEXT("two")); W.One = I(O, TEXT("one")); W.Var = I(O, TEXT("var"));
	W.Wt = F(O, TEXT("wt")); W.Phys = F(O, TEXT("phys")); W.Mag = F(O, TEXT("mag")); W.Fire = F(O, TEXT("fire")); W.St = F(O, TEXT("st")); W.GP = F(O, TEXT("gp")); W.GM = F(O, TEXT("gm")); W.GF = F(O, TEXT("gf")); W.GS = F(O, TEXT("gs")); W.Sa = F(O, TEXT("poise")); W.Rep = F(O, TEXT("rep")); W.GRep = F(O, TEXT("grep"));
	const TCHAR* C[4] = { TEXT("cS"), TEXT("cD"), TEXT("cM"), TEXT("cF") }; const TCHAR* R[4] = { TEXT("rS"), TEXT("rD"), TEXT("rM"), TEXT("rF") }; for (int32 i = 0; i < 4; ++i) { W.C[i] = F(O, C[i]); W.R[i] = F(O, R[i]); }
	W.Grow = I(O, TEXT("qwc")); W.bGuard = I(O, TEXT("guard")) != 0; W.bParry = I(O, TEXT("parry")) != 0; W.bMagic = I(O, TEXT("magic")) != 0; W.bMiracle = I(O, TEXT("mir")) != 0; W.bRight = I(O, TEXT("right")) != 0; W.bLeft = I(O, TEXT("left")) != 0; Wep.Add(W.Id, W);
}

static void ReadBeh(const FJ& G, const TCHAR* K, TMap<int32, TMap<int32, FDsBeh>>& Out)
{
	Each(G, K, [&Out](const FString& A, const FV& V)
	{
		TMap<int32, FDsBeh>& M = Out.Add(FCString::Atoi(*A));
		for (const auto& P : V->AsObject()->Values) { const TArray<FV>& X = P.Value->AsArray(); FDsBeh B; B.Atk = (int32)X[0]->AsNumber(); B.Stam = X[1]->AsNumber(); if (X.Num() > 2) B.Ref = (int32)X[2]->AsNumber(); M.Add(FCString::Atoi(*FString(*P.Key)), B); }
	});
}

static void ReadMoves(const FString& K, const FJ& G)
{

	const bool bP = K[0] == 'a'; const int32 Base = bP ? FCString::Atoi(*K.Mid(1)) * 10000 : 0; TMap<int32, FDsMove>& M = Moves.FindOrAdd(bP ? FString(TEXT("knight")) : K);
	for (const auto& P : G->Values)
	{
		const FJ O = P.Value->AsObject(); FDsMove X;
		auto L = [&O](const TCHAR* N, TArray<FDsHit>& Out) { if (const TArray<FV>* A = Arr(O, N)) for (const FV& H : *A) { const TArray<FV>& Q = H->AsArray(); FDsHit T; T.S = Q[0]->AsNumber(); T.E = Q[1]->AsNumber(); T.J = (int32)Q[2]->AsNumber(); Out.Add(T); } };
		L(TEXT("hit"), X.Hits); L(TEXT("shot"), X.Shots); X.Inv = Win(O, TEXT("inv")); X.Roll = Win(O, TEXT("roll")); X.Next = Win(O, TEXT("next")); X.Move = Win(O, TEXT("move")); X.Parry = Win(O, TEXT("parry")); X.Hold = Win(O, TEXT("hold")); X.Guard = Win(O, TEXT("guard"));
		M.Add(Base + FCString::Atoi(*FString(*P.Key)), X);
	}
}

static TMap<FString, TMap<int32, FDsPair>> Duos;
const FDsPair* PairOf(const FString& C, int32 K) { const TMap<int32, FDsPair>* M = K >= 10000 ? Duos.Find(C) : nullptr; return M ? M->Find(K) : nullptr; }
static void ReadPairs(const FString& D)
{
	TArray<FString> Ls, W; int32 N = 0; FFileHelper::LoadFileToStringArray(Ls, *(D + TEXT("pairs.txt")));
	auto Nr = [&W](int32 I) { return FCString::Atof(*W[I]); }; auto Two = [&Nr](int32 I) { return FVector2f(Nr(I), Nr(I + 1)); };
	for (const FString& L : Ls)
	{
		if (L.StartsWith(TEXT("S "))) continue; L.ParseIntoArrayWS(W);
		if (W.Num() >= 12 && W[0] == TEXT("A")) { FDsMove& X = Moves.FindOrAdd(TEXT("knight")).Add(FCString::Atoi(*W[1])); X.Inv = Two(2); X.Roll = Two(4); X.Next = Two(6); X.Move = Two(8); X.Hold = Two(10); }
		else if (W.Num() >= 15 && W[0] == TEXT("V"))
		{
			const int32 K = FCString::Atoi(*W[2]); FDsPair P; P.Of = FCString::Atoi(*W[3]); P.At = Two(4); P.Yaw = Nr(6); P.Hurt = Nr(7); P.Free = Nr(8); P.Limp = Nr(9); P.Dead = Nr(10); Duos.FindOrAdd(W[1]).Add(K, P); ++N;
			FDsMove& X = Moves.FindOrAdd(W[1]).Add(K); X.Move = Two(11); X.Ai = Two(13);
		}
	}
	UE_LOG(LogTemp, Display, TEXT("Ds: %d halves of paired moves"), N);
}

static void ReadMap(const FString& K, const FJ& O, const FString& D)
{
	FDsMapData& M = Maps.Add(K);
	if (const TArray<FV>* A = Arr(O, TEXT("enemies"))) for (const FV& X : *A) M.Enemies.Add(ReadPlace(X->AsObject()));
	if (const TArray<FV>* A = Arr(O, TEXT("treasure"))) for (const FV& X : *A) M.Treasure.Add(ReadPlace(X->AsObject()));
	if (const TArray<FV>* A = Arr(O, TEXT("points"))) for (const FV& X : *A) M.Points.Add(ReadPlace(X->AsObject()));
	if (const TArray<FV>* A = Arr(O, TEXT("dummies"))) for (const FV& X : *A) M.Dummies.Add(ReadPlace(X->AsObject()));
	const FString Nav = D + TEXT("nav_") + K + TEXT(".bin"); TArray<uint8> B; if (!FPaths::FileExists(Nav) || !FFileHelper::LoadFileToArray(B, *Nav)) return;
	int32 NV, NT; FMemory::Memcpy(&NV, B.GetData(), 4); FMemory::Memcpy(&NT, B.GetData() + 4, 4); M.V.SetNum(NV); M.Tri.SetNum(NT);
	FMemory::Memcpy(M.V.GetData(), B.GetData() + 8, NV * 12); FMemory::Memcpy(M.Tri.GetData(), B.GetData() + 8 + NV * 12, NT * 24);
	for (const FDsMapData::FTri& T : M.Tri) { const FVector C = FVector(M.V[T.I[0]] + M.V[T.I[1]] + M.V[T.I[2]]) / 3; double W = 0; for (int32 v : T.I) W = FMath::Max(W, FVector::Dist(C, FVector(M.V[v]))); M.Mid.Add(C); M.Wide.Add(float(W) + 1); }

	M.Door.SetNumZeroed(NT * 6); M.DoorW.Init(0, NT * 3);
	for (int32 t = 0; t < NT; ++t) for (int32 j = 0; j < 3; ++j)
	{
		const int32 n = M.Tri[t].N[j]; if (!M.Tri.IsValidIndex(n)) continue; const FVector A(M.V[M.Tri[t].I[j]]), E(M.V[M.Tri[t].I[(j + 1) % 3]]); const double L = FVector::Dist(A, E); FVector3f* O = &M.Door[(t * 3 + j) * 2]; double W = 0; FVector C[3]; for (int32 k = 0; k < 3; ++k) C[k] = FVector(M.V[M.Tri[n].I[k]]);
		if (L > 0.1)
		{
			const FVector U = (E - A) / L; double S[3], Off[3]; for (int32 k = 0; k < 3; ++k) { S[k] = (C[k] - A) | U; Off[k] = FVector::Dist(C[k] - A, U * S[k]); }
			for (int32 k = 0; k < 3; ++k) { const int32 m = (k + 1) % 3; if (Off[k] > 10 || Off[m] > 10) continue; const double Lo = FMath::Max(0.0, FMath::Min(S[k], S[m])), Hi = FMath::Min(L, FMath::Max(S[k], S[m])); if (Hi - Lo > W) { W = Hi - Lo; O[0] = FVector3f(A + U * Lo); O[1] = FVector3f(A + U * Hi); } }
		}
		if (W <= 0) { double D = 1e18; for (int32 v : M.Tri[t].I) for (const FVector& Q : C) { const double X = FVector::DistSquared(FVector(M.V[v]), Q); if (X < D) { D = X; O[0] = O[1] = FVector3f((FVector(M.V[v]) + Q) / 2); } } }
		M.DoorW[t * 3 + j] = float(W);
	}
}

TMap<int32, FDsPerson> People; TMap<FString, FDsPerson> PeopleAt; TMap<int32, TPair<FDsLot, int32>> Fixed; static TMap<int32, FIntPoint> Judge; static TMap<int32, int32> Kills; static int32 DieBody = -60;

static void ReadPeople(const FString& D)
{
	FString Text; FJ G; if (!FFileHelper::LoadFileToString(Text, *(D + TEXT("ppl.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), G)) { UE_LOG(LogTemp, Error, TEXT("Ds: ppl.json could not be read")); return; }
	Each(G, TEXT("people"), [](const FString& K, const FV& V)
	{
		FString Sc, Id = K; K.Split(TEXT("/"), &Sc, &Id); const FJ O = V->AsObject(); FDsPerson P; P.Ent = FCString::Atoi(*Id); P.Name = S(O, TEXT("nm")); P.Npc = I(O, TEXT("npc")); P.Talk = I(O, TEXT("talk")); P.Team = I(O, TEXT("team")); P.Team = P.Team == 3 ? -1 : P.Team; P.bFemale = I(O, TEXT("female")) != 0; P.Idle = I(O, TEXT("idle")); P.Stay = I(O, TEXT("stay"), -1); P.Flinch = I(O, TEXT("hurt"), -1); P.Draw = I(O, TEXT("draw")); P.Head = S(O, TEXT("head"));
		const TArray<int32> St = Ints(O, TEXT("stat")), Ar = Ints(O, TEXT("arm")); if (St.Num() == 8) { P.bBody = true; for (int32 i = 0; i < 8; ++i) P.Stat[i] = St[i]; } for (int32 i = 0; i < 4 && i < Ar.Num(); ++i) P.Arm[i] = Ar[i]; P.Right = I(O, TEXT("right")); P.Left = I(O, TEXT("left")); P.End = F(O, TEXT("end"), 1);
		auto V3 = [&O](const TCHAR* N, FVector& Q) { if (const TArray<FV>* A = Arr(O, N)) Q = FVector((*A)[0]->AsNumber(), (*A)[1]->AsNumber(), (*A)[2]->AsNumber()); }; V3(TEXT("atk"), P.Atk); V3(TEXT("cut"), P.Cut); V3(TEXT("dfn"), P.Dfn);
		if (P.bBody) { FDsNpc N; N.Id = P.Npc; N.Name = P.Name; N.Var = -1; N.Goal = I(O, TEXT("goal")); { const int32 T = I(O, TEXT("team")); N.Team = T == 10 ? 7 : T == -1 ? 2 : T; }   N.Souls = I(O, TEXT("souls")); N.Hp = F(O, TEXT("hp"), 1); N.Stam = 120; N.StamRec = 35; N.Turn = 400; N.H = 1.8f; N.R = 0.34f; N.Mid = 3.5f; N.Home = F(O, TEXT("home"), 65); N.MaxHome = N.Home + 10; N.Lots = Ints(O, TEXT("lots")); ReadThink(O, N);   Npc.Add(N.Id, N); }
		if (Sc.IsEmpty()) People.Add(P.Ent, P); else PeopleAt.Add(Sc + TEXT("/") + Id, P);
	});

	{ TMap<FString, FString> Heads; for (const auto& X : PeopleAt) if (!X.Value.Head.IsEmpty() && !X.Value.Name.IsEmpty()) Heads.Add(X.Value.Name, X.Value.Head); for (auto& X : PeopleAt) if (X.Value.Head.IsEmpty()) if (const FString* H = Heads.Find(X.Value.Name)) X.Value.Head = *H; for (auto& X : People) if (X.Value.Head.IsEmpty()) if (const FString* H = Heads.Find(X.Value.Name)) X.Value.Head = *H; }
	Each(G, TEXT("judge"), [](const FString& K, const FV& V) { Judge.Add(FCString::Atoi(*K), FIntPoint((int32)V->AsArray()[0]->AsNumber(), (int32)V->AsArray()[1]->AsNumber())); }); Each(G, TEXT("kill"), [](const FString& K, const FV& V) { Kills.Add(FCString::Atoi(*K), (int32)V->AsNumber()); }); DieBody = I(G, TEXT("die"), -60);
	Each(G, TEXT("fixed"), [](const FString& K, const FV& V) { const TArray<FV>& A = V->AsArray(); FDsLot L; L.Cat = (int32)A[0]->AsNumber(); L.Id = (int32)A[1]->AsNumber(); L.Num = FMath::Max(1, (int32)A[2]->AsNumber()); Fixed.Add(FCString::Atoi(*K), { L, (int32)A[3]->AsNumber() }); });
	UE_LOG(LogTemp, Display, TEXT("Ds: %d people, %d tendency tests, %d kills that count, %d fixed drops"), People.Num() + PeopleAt.Num(), Judge.Num(), Kills.Num(), Fixed.Num());
}

int32 WorldOf(const FString& Map)
{
	static const TCHAR* W[5] = { TEXT("Boletaria"), TEXT("Stonefang"), TEXT("Latria"), TEXT("Storms"), TEXT("Valley") };
	for (int32 i = 0; i < 5; ++i)
	{
		if (!Map.StartsWith(W[i])) continue;
		const FString Rest = Map.Mid(FCString::Strlen(W[i]));
		if (Rest.IsEmpty() || Rest.IsNumeric()) return i;
	}
	return -1;
}
FString ScopeOf(const FString& Map) { static const TCHAR* W[5] = { TEXT("Boletaria"), TEXT("Stonefang"), TEXT("Latria"), TEXT("Storms"), TEXT("Valley") }; const int32 X = WorldOf(Map); return X >= 0 ? FString(W[X]) : Map; }
const FDsPerson* Person(int32 Ent, const UObject* Where)
{
	const UWorld* Wd = Where ? Where->GetWorld() : nullptr;
	if (const FDsPerson* P = PeopleAt.Find(ScopeOf(MapName(Wd)) + TEXT("/") + FString::FromInt(Ent))) return P;
	return People.Find(Ent);
}
bool Tendency(int32 T, const FString& Map) { const FIntPoint* J = Judge.Find(T); const int32 W = WorldOf(Map); return J && (W >= 0 ? Save.Tend[W] >= J->X && Save.Tend[W] <= J->Y : Map == TEXT("Nexus") && J->X <= -200 && J->Y >= 200); }
static void Lean(const FString& Map, int32 By, const TCHAR* Why) { const int32 W = WorldOf(Map); if (W < 0 || !By) return; Save.Wait[W] += By; UE_LOG(LogTemp, Display, TEXT("Ds: tendency of %s %+d (%s), %d now and %+d waiting"), *Map, By, Why, Save.Tend[W], Save.Wait[W]); }
void Killed(int32 Id, const FString& Map) { if (const int32* K = Kills.Find(Id)) Lean(Map, *K, TEXT("kill")); }
void DiedInBody(const FString& Map) { Lean(Map, DieBody, TEXT("death in body form")); }

void Arrived()
{
	for (int32 i = 0; i < 5; ++i) { Save.Tend[i] = FMath::Clamp(Save.Tend[i] + Save.Wait[i], -200, 200); Save.Wait[i] = 0; } Save.Own = FMath::Clamp(Save.Own + Save.OwnWait, -200, 200); Save.OwnWait = 0;
	static int32 Test = 9999; static const bool bTest = FParse::Value(FCommandLine::Get(), TEXT("DsTend="), Test); if (bTest) Save.Tend[0] = Test;
}

void Load()
{
	if (Npc.Num()) return;
	const FString D = FPaths::ProjectContentDir() / TEXT("Ds/Data/"); FString Text; FJ G;
	if (!FFileHelper::LoadFileToString(Text, *(D + TEXT("game.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), G)) { UE_LOG(LogTemp, Error, TEXT("Ds: game.json could not be read")); return; }
	if (const TArray<FV>* A = Arr(G, TEXT("classes"))) for (const FV& V : *A) { const FJ O = V->AsObject(); FDsClass C; C.Name = S(O, TEXT("name")); const TArray<int32> St = Ints(O, TEXT("stat")); for (int32 i = 0; i < 8; ++i) C.Stat[i] = St[i]; Each(O, TEXT("gear"), [&C](const FString& K, const FV& X) { C.Gear.Add(K, (int32)X->AsNumber()); }); Classes.Add(C); }
	Each(G, TEXT("npc"), [](const FString& K, const FV& V) { ReadNpc(K, V->AsObject()); });
	Each(G, TEXT("atk"), [](const FString& K, const FV& V) { Atk.Add(FCString::Atoi(*K), ReadAtk(V->AsObject())); });
	Each(G, TEXT("patk"), [](const FString& K, const FV& V) { PAtk.Add(FCString::Atoi(*K), ReadAtk(V->AsObject())); });
	ReadBeh(G, TEXT("nbeh"), NBeh); ReadBeh(G, TEXT("pbeh"), PBeh);
	Each(G, TEXT("bullet"), [](const FString& K, const FV& V) { const FJ O = V->AsObject(); FDsShot B; B.Atk = I(O, TEXT("atk")); B.Next = I(O, TEXT("next"), -1); B.Life = F(O, TEXT("life")); B.Dist = F(O, TEXT("dist")); B.GIn = F(O, TEXT("gi")); B.GOut = F(O, TEXT("go")); B.V0 = F(O, TEXT("v0")); B.R = F(O, TEXT("r")); const TArray<FV>* SE = nullptr; if (O->TryGetArrayField(FStringView(TEXT("se")), SE)) for (const FV& X : *SE) B.Se.Add((int32)X->AsNumber()); Shot.Add(FCString::Atoi(*K), B); });
	Each(G, TEXT("alias"), [](const FString& K, const FV& V) { TMap<int32, int32>& M = Alias.FindOrAdd(K); for (const auto& P : V->AsObject()->Values) M.Add(FCString::Atoi(*P.Key), (int32)P.Value->AsNumber()); });
	Each(G, TEXT("sp"), [](const FString& K, const FV& V) { const FJ O = V->AsObject(); FDsSp P; P.Fire = F(O, TEXT("fire")); P.Mag = F(O, TEXT("mag")); P.Phys = F(O, TEXT("phys")); P.Fx = I(O, TEXT("fx")); P.Info = I(O, TEXT("info")); Sp.Add(FCString::Atoi(*K), P); });
	Each(G, TEXT("ngp"), [](const FString& K, const FV& V) { const FJ O = V->AsObject(); FDsNgp P; P.Hp = F(O, TEXT("hp"), 1); P.Stam = F(O, TEXT("stamina_atk"), 1); P.Souls = F(O, TEXT("souls"), 1); P.Atk = FVector(F(O, TEXT("atk_phys"), 1), F(O, TEXT("atk_mag"), 1), F(O, TEXT("atk_fire"), 1)); P.Def = FVector(F(O, TEXT("def_phys"), 1), F(O, TEXT("def_mag"), 1), F(O, TEXT("def_fire"), 1));
		P.Mp = F(O, TEXT("mp"), 1); P.StamMax = F(O, TEXT("stam_max"), 1); P.AtkRate = FVector(F(O, TEXT("atkrate_phys"), 1), F(O, TEXT("atkrate_mag"), 1), F(O, TEXT("atkrate_fire"), 1)); P.Regist = FVector(F(O, TEXT("regist_poison"), 1), F(O, TEXT("regist_plague"), 1), F(O, TEXT("regist_blood"), 1)); Ngp.Add(FCString::Atoi(*K), P); });
	Each(G, TEXT("gbeh"), [](const FString& K, const FV& V) { GoodShot.Add(FCString::Atoi(*K), (int32)V->AsNumber()); });
	Each(G, TEXT("moves"), [](const FString& K, const FV& V) { ReadMoves(K.Len() > 3 && K[0] != 'c' && K[0] != 'a' && K.Right(4).IsNumeric() ? TEXT("c") + K.Right(4) : K, V->AsObject()); });
	{ TArray<FString> O, W; int32 N = 0; FFileHelper::LoadFileToStringArray(O, *(D + TEXT("odd.txt"))); for (const FString& X : O) if (X.StartsWith(TEXT("same "))) { X.ParseIntoArrayWS(W); if (W.Num() == 3 && !Moves.Contains(W[1])) if (const TMap<int32, FDsMove>* M = Moves.Find(W[2])) { const TMap<int32, FDsMove> C = *M; Moves.Add(W[1], C); ++N; } } UE_LOG(LogTemp, Display, TEXT("Ds: %d creatures take the timings of another"), N); }
	{
		TArray<FString> Ls, W; Lines(D, TEXT("thinkx.txt"), Ls);
		for (const FString& X : Ls)
		{
			X.ParseIntoArrayWS(W); auto Nr = [&W](int32 i) { return FCString::Atoi(*W[i]); };
			if (W.Num() >= 8 && W[0] == TEXT("npc")) { if (FDsNpc* P = Npc.Find(Nr(1))) { P->Think = Nr(2); P->BatHome = FCString::Atof(*W[3]); P->Weight = Nr(4); for (int32 i = 0; i < 3; ++i) P->Gait[i] = Nr(5 + i); } }
			else if (W.Num() >= 2 && W[0] == TEXT("see")) SeeX.Add(X);
			else if (W.Num() >= 6 && W[0] == TEXT("noise")) { FDsNoiseAt& Q = NoiseX.FindOrAdd(W[1] == TEXT("c0000") ? FString(TEXT("knight")) : W[1]).FindOrAdd(Nr(2)); Q.Row = Nr(3); Q.In = FCString::Atof(*W[4]); Q.Out = FCString::Atof(*W[5]); }
			else if (W.Num() >= 2 && W[0] == TEXT("loud")) for (int32 i = 1; i < W.Num(); ++i) LoudX.Add(Nr(i));
			else if (W.Num() >= 15 && W[0] == TEXT("move")) { FDsGait& Q = Gaits.Add(Nr(1)); Q.Stay = Nr(2); for (int32 i = 0; i < 4; ++i) { Q.Walk[i] = Nr(3 + i); Q.Dash[i] = Nr(7 + i); Q.Turn[i] = Nr(11 + i); } }
		}
		UE_LOG(LogTemp, Display, TEXT("Ds: %d walking sets"), Gaits.Num());
	}
	{

		TArray<FString> Ls, W; int32 N = 0; Lines(D, TEXT("fightx.txt"), Ls);
		for (const FString& X : Ls)
		{
			X.ParseIntoArrayWS(W); if (W.Num() < 4) continue; const int32 A = FCString::Atoi(*W[1]), B = FCString::Atoi(*W[2]); ++N;
			if (W[0] == TEXT("atk") || W[0] == TEXT("patk")) { const bool bPc = W[0][0] == 'p'; GuardX[bPc].Add(A, { B, W[3] != TEXT("0") }); if (FDsAtk* Q = (bPc ? PAtk : Atk).Find(A)) GuardRules(A, *Q, bPc); }
			else if (W[0] == TEXT("type")) { TMap<int32, FDsBeh>* V = PBeh.Find(A); if (FDsBeh* H = V ? V->Find(B) : nullptr) H->Type = FCString::Atoi(*W[3]); }
			else if (W[0] == TEXT("npc") && W.Num() >= 7) { if (FDsNpc* P = Npc.Find(A)) { P->GuardLv = B; P->PushCut = FCString::Atof(*W[3]) / 100; P->PushGuard = FCString::Atof(*W[4]) / 100; P->PoiseUp = FCString::Atof(*W[5]); P->bNoHurt0 = W[6] != TEXT("0"); } }
			else if (W[0] == TEXT("fall")) { for (int32 i = 3; i < W.Num(); ++i) if (FDsNpc* P = Npc.Find(FCString::Atoi(*W[i]))) P->FallCut = (float)A; }
			else if ((W[0] == TEXT("push") || W[0] == TEXT("ppush")) && W.Num() >= 5) { const bool bPc = W[0][1] == 'p'; const FDsPushRow P{ FCString::Atof(*W[1]), FCString::Atof(*W[2]), W[3] != TEXT("0") }; for (int32 i = 4; i < W.Num(); ++i) { const int32 Row = FCString::Atoi(*W[i]); PushX[bPc].Add(Row, P); if (FDsAtk* Q = (bPc ? PAtk : Atk).Find(Row)) GuardRules(Row, *Q, bPc); } }
			else if (W[0] == TEXT("slot") && W.Num() >= 5) { TMap<int32, FDsMove>* M = Moves.Find(W[1]); if (FDsMove* Mo = M ? M->Find(B) : nullptr) { const int32 k = FCString::Atoi(*W[3]); if (Mo->Hits.IsValidIndex(k)) Mo->Hits[k].Slot = FMath::Clamp(FCString::Atoi(*W[4]), 0, 3); } }
			else if ((W[0] == TEXT("weak") || W[0] == TEXT("firm") || W[0] == TEXT("soft") || W[0] == TEXT("hold")) && W.Num() >= 5) { const bool bP = W[1][0] == 'a'; (W[0][0] == 'w' ? WeakX : W[0][0] == 'f' ? FirmX : W[0][0] == 'h' ? HoldX : SoftX).FindOrAdd(bP ? FString(TEXT("knight")) : W[1]).FindOrAdd((bP ? FCString::Atoi(*W[1].Mid(1)) * 10000 : 0) + B).Add(FVector2f(FCString::Atof(*W[3]), FCString::Atof(*W[4]))); }
		}
		UE_LOG(LogTemp, Display, TEXT("Ds: %d fight numbers"), N);
	}
	ReadPairs(D);
	{ TArray<FString> Ls, W; int32 N = 0; Lines(D, TEXT("aiwin.txt"), Ls); for (const FString& X : Ls) { X.ParseIntoArrayWS(W); if (W.Num() < 4) continue; const bool bP = W[0][0] == 'a'; TMap<int32, FDsMove>* M = Moves.Find(bP ? FString(TEXT("knight")) : W[0]); FDsMove* Mo = M ? M->Find((bP ? FCString::Atoi(*W[0].Mid(1)) * 10000 : 0) + FCString::Atoi(*W[1])) : nullptr; if (Mo) { Mo->Ai = FVector2f(FCString::Atof(*W[2]), FCString::Atof(*W[3])); ++N; } }
	UE_LOG(LogTemp, Display, TEXT("Ds: %d clips with the mind's own attack window"), N); }
	Each(G, TEXT("lots"), [](const FString& K, const FV& V) { TArray<FDsLot>& L = Lots.Add(FCString::Atoi(*K)); for (const FV& X : V->AsArray()) { const TArray<FV>& A = X->AsArray(); FDsLot T; T.Cat = (int32)A[0]->AsNumber(); T.Id = (int32)A[1]->AsNumber(); T.Num = (int32)A[2]->AsNumber(); T.W = (int32)A[3]->AsNumber(); L.Add(T); } });
	Each(G, TEXT("wep"), [](const FString& K, const FV& V) { ReadWep(K, V->AsObject()); });
	Each(G, TEXT("arm"), [](const FString& K, const FV& V) { const FJ O = V->AsObject(); FDsArm A; A.Id = FCString::Atoi(*K); A.Name = S(O, TEXT("name")); A.Img = S(O, TEXT("img")); A.Slot = I(O, TEXT("slot")); A.Model = I(O, TEXT("model")); A.Sex = I(O, TEXT("sex"), 3); A.Wt = F(O, TEXT("wt")); A.Phys = F(O, TEXT("phys")); A.Mag = F(O, TEXT("mag")); A.Fire = F(O, TEXT("fire")); A.Slash = F(O, TEXT("slash")); A.Blow = F(O, TEXT("blow")); A.Thrust = F(O, TEXT("thrust")); A.Bleed = F(O, TEXT("bleed")); A.Poison = F(O, TEXT("poison")); A.Plague = F(O, TEXT("plague")); Arm.Add(A.Id, A); });
	Each(G, TEXT("ring"), [](const FString& K, const FV& V) { const FJ O = V->AsObject(); FDsRing R; R.Id = FCString::Atoi(*K); R.Name = S(O, TEXT("name")); R.Img = S(O, TEXT("img")); R.Desc = S(O, TEXT("desc")); R.Info = S(O, TEXT("info")); Ring.Add(R.Id, R); });
	Each(G, TEXT("goods"), [](const FString& K, const FV& V) { const FJ O = V->AsObject(); FDsGood R; R.Id = FCString::Atoi(*K); R.Name = S(O, TEXT("name")); R.Img = S(O, TEXT("img")); R.Desc = S(O, TEXT("desc")); R.Info = S(O, TEXT("info")); R.Type = I(O, TEXT("type")); R.Anim = I(O, TEXT("anim")); R.Ref = I(O, TEXT("ref")); R.Max = I(O, TEXT("max"), 99); R.Wt = F(O, TEXT("wt")); R.bUse = I(O, TEXT("use")) != 0; Each(O, TEXT("fx"), [&R](const FString& A, const FV& X) { R.Fx.Add(A, X->AsNumber()); }); Good.Add(R.Id, R); });
	if (const FDsGood* Bl = Good.Find(9997); Bl && !Good.Contains(9994)) { FDsGood R = *Bl; R.Id = 9994; R.Name = TEXT("Orange Eye Stone"); R.Img = TEXT("orangeeyestone"); R.Info = TEXT("Leave a guide's sign where you have beaten the demon"); R.Desc = TEXT("An eye stone for those who know the way.\n\nIn soul form, and only where the demon of your own world is slain, it leaves an orange soul sign. Whoever still has that demon before them can call you as an orange phantom. When the demon falls, you get your body back."); Good.Add(9994, R); }
	{
		TArray<FString> Ls, W; Lines(D, TEXT("fightx.txt"), Ls);
		for (const FString& X : Ls)
		{
			if (X.StartsWith(TEXT("wep "))) { X.ParseIntoArrayWS(W); for (int32 i = 4; i < W.Num(); ++i) if (FDsWep* Q = Wep.Find(FCString::Atoi(*W[i]))) { Q->GuardLv = FCString::Atoi(*W[1]); Q->PushGuard = FCString::Atof(*W[2]) / 100; Q->PushBack = FCString::Atof(*W[3]) / 100; } }
			else if (X.StartsWith(TEXT("arm "))) { X.ParseIntoArrayWS(W); for (int32 i = 2; i < W.Num(); ++i) if (FDsArm* Q = Arm.Find(FCString::Atoi(*W[i]))) Q->PushCut = FCString::Atof(*W[1]) / 100; }
		}
	}
	if (const TArray<FV>* Sh = Arr(G, TEXT("shop"))) for (const FV& V : *Sh) { const TArray<FV>& A = V->AsArray(); FDsSale T; T.Row = (int32)A[0]->AsNumber(); T.Type = (int32)A[1]->AsNumber(); T.Id = (int32)A[2]->AsNumber(); T.Price = (int32)A[3]->AsNumber(); T.Left = (int32)A[4]->AsNumber(); if (T.Type == 3) T.Type = DsGoods; Shop.Add(T); }
	Each(G, TEXT("curve"), [](const FString& K, const FV& V) { TArray<float>& C = Curves.Add(FCString::Atoi(*K)); for (const FV& X : V->AsArray()) C.Add(X->AsNumber()); });
	Each(G, TEXT("maps"), [&D](const FString& K, const FV& V) { ReadMap(K, V->AsObject(), D); });
	ReadPeople(D); ReadSenses();
	FString Script; FFileHelper::LoadFileToString(Script, *(D + TEXT("ai.lua")));
	{ FString More; TArray<FString> L, W; if (FFileHelper::LoadFileToString(More, *(D + TEXT("minds.lua"))) && FFileHelper::LoadFileToStringArray(L, *(D + TEXT("minds.txt")))) { Script += TEXT("\n") + More; for (const FString& X : L) { X.ParseIntoArrayWS(W); if (W.Num() == 3) Minds.Add(FCString::Atoi(*W[0]), { W[1], W[2] }); } } }
	const bool bOk = Lua.Load(Script);
	UE_LOG(LogTemp, Display, TEXT("Ds: %d creatures, %d weapons, %d items, %d move sets, scripts %s (%d goals) %s"), Npc.Num(), Wep.Num(), Good.Num(), Moves.Num(), bOk ? TEXT("ok") : TEXT("FAILED"), Lua.Goals.Num(), *Lua.Error); UE_LOG(LogTemp, Display, TEXT("Ds: %d kinds of creatures with a mind of their own"), Minds.Num());
}

FString SaveFile() { static FString N; static const bool b = FParse::Value(FCommandLine::Get(), TEXT("TestSave="), N); return FPaths::ProjectSavedDir() / (b ? N + TEXT(".json") : FString(TEXT("ds_progress.json"))); }
static FString Join(const TArray<int32>& A) { return FString::JoinBy(A, TEXT(","), [](int32 V) { return FString::FromInt(V); }); }
static TArray<int32> Split(const FString& T) { TArray<FString> P; T.ParseIntoArray(P, TEXT(",")); TArray<int32> R; for (const FString& X : P) R.Add(FCString::Atoi(*X)); return R; }

static void FirstSpells() { const FDsClass* K = Classes.IsValidIndex(Save.Class) ? &Classes[Save.Class] : nullptr; if (!K) return; for (const TCHAR* N : { TEXT("equip_Spell_01"), TEXT("equip_Spell_02") }) if (const int32* V = K->Gear.Find(N)) if (*V > 0) { Save.Known.Add(*V); Save.Mem.Add(*V); } Save.Spell = Save.Mem.Num() ? Save.Mem[0] : 0; }

void Store()
{
	static const bool bTest = !FCString::Strifind(FCommandLine::Get(), TEXT("-TestSave=")) && (FParse::Param(FCommandLine::Get(), TEXT("MenuShots")) || FParse::Param(FCommandLine::Get(), TEXT("MenuKeys")) || FParse::Param(FCommandLine::Get(), TEXT("IntroShots")) || FParse::Param(FCommandLine::Get(), TEXT("HudShots")) || FCString::Strifind(FCommandLine::Get(), TEXT("-Tour="))); if (bTest) return;
	if (DsFogPage::Building()) return;
	const FDsSave& V = Save; if (!V.bStarted || DsOnline::Away()) return;
	FJ O = MakeShared<FJsonObject>(); O->SetBoolField(TEXT("soulform"), V.bSoulForm); O->SetNumberField(TEXT("class"), V.Class); O->SetNumberField(TEXT("souls"), V.Souls); O->SetStringField(TEXT("stat"), Join(TArray<int32>(V.Stat, 8)));
	TArray<int32> G; for (const auto& P : V.Goods) { G.Add(P.Key); G.Add(P.Value); } O->SetStringField(TEXT("goods"), Join(G)); O->SetStringField(TEXT("weps"), Join(V.Weps)); O->SetStringField(TEXT("arms"), Join(V.Arms)); O->SetStringField(TEXT("rings"), Join(V.Rings)); O->SetStringField(TEXT("belt"), Join(V.Belt)); O->SetStringField(TEXT("known"), Join(V.Known)); O->SetStringField(TEXT("mem"), Join(V.Mem));
	auto Flat = [](const TMap<int32, int32>& From) { TArray<int32> Two; for (const auto& One : From) { Two.Add(One.Key); Two.Add(One.Value); } return Join(Two); };
	O->SetStringField(TEXT("boxweps"), Join(V.BoxWeps)); O->SetStringField(TEXT("boxarms"), Join(V.BoxArms)); O->SetStringField(TEXT("boxrings"), Join(V.BoxRings)); O->SetStringField(TEXT("boxgoods"), Flat(V.BoxGoods)); O->SetStringField(TEXT("wear"), Flat(V.Wear)); O->SetStringField(TEXT("sold"), Flat(V.Sold));
	const TArray<int32> Worn = { V.R[0], V.R[1], V.L[0], V.L[1], V.CR, V.CL, V.Arm[0], V.Arm[1], V.Arm[2], V.Arm[3], V.Ring[0], V.Ring[1], V.Spell, V.At };
	O->SetStringField(TEXT("worn"), Join(Worn)); O->SetStringField(TEXT("taken"), FString::Join(V.Taken.Array(), TEXT("|"))); O->SetStringField(TEXT("stainmap"), V.StainMap);
	const TArray<int32> At = { (int32)V.StainPos.X, (int32)V.StainPos.Y, (int32)V.StainPos.Z }; O->SetStringField(TEXT("stainpos"), Join(At)); O->SetNumberField(TEXT("stainsouls"), V.StainSouls); O->SetNumberField(TEXT("hp"), V.Hp); O->SetNumberField(TEXT("mp"), V.Mp);
	O->SetNumberField(TEXT("gender"), V.Gender); O->SetStringField(TEXT("face"), V.Face.Text()); O->SetNumberField(TEXT("voice"), V.Voice); O->SetNumberField(TEXT("walk"), V.Walk); O->SetStringField(TEXT("name"), DsWords::En(V.Name));
	TArray<int32> Fl = V.Flags.Array(), Cn; Fl.Sort(); for (const auto& P : V.Counts) { Cn.Add(P.Key); Cn.Add(P.Value); } O->SetStringField(TEXT("flags"), Join(Fl)); O->SetStringField(TEXT("counts"), Join(Cn));
	TArray<int32> Tn(V.Tend, 5); Tn.Append(V.Wait, 5); Tn.Add(V.Own); Tn.Add(V.OwnWait); O->SetStringField(TEXT("tendency"), Join(Tn));
	if (!V.Deal.IsEmpty()) { O->SetStringField(TEXT("deal"), V.Deal); O->SetStringField(TEXT("dealgive"), Join(V.DealGive)); O->SetStringField(TEXT("dealget"), Join(V.DealGet)); }
	O->SetNumberField(TEXT("clears"), V.Clears); O->SetNumberField(TEXT("clearstate"), V.ClearState); O->SetBoolField(TEXT("clearitem"), V.bClearItem); O->SetNumberField(TEXT("goodends"), V.GoodEnds); O->SetNumberField(TEXT("badends"), V.BadEnds);
	O->SetStringField(TEXT("map"), V.Map); O->SetStringField(TEXT("arrive"), V.Arrive); const TArray<int32> Pl = { FMath::RoundToInt32(V.Place.X), FMath::RoundToInt32(V.Place.Y), FMath::RoundToInt32(V.Place.Z), FMath::RoundToInt32(V.Place.W) }; O->SetStringField(TEXT("place"), Join(Pl));
	FString T; FJsonSerializer::Serialize(O.ToSharedRef(), TJsonWriterFactory<>::Create(&T)); FFileHelper::SaveStringToFile(T, *SaveFile());
}

void Restore()
{

	if (FParse::Param(FCommandLine::Get(), TEXT("FreshSave")) || DsFogPage::Building()) return;
	FString T; FJ O; if (Save.bStarted || !FFileHelper::LoadFileToString(T, *SaveFile()) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(T), O)) return;
	FDsSave& V = Save; V = FDsSave(); V.bStarted = true; O->TryGetBoolField(FStringView(TEXT("soulform")), V.bSoulForm); V.Class = I(O, TEXT("class"), 1); V.Souls = I(O, TEXT("souls"));
	const TArray<int32> St = Split(S(O, TEXT("stat"))), G = Split(S(O, TEXT("goods"))), W = Split(S(O, TEXT("worn"))), P = Split(S(O, TEXT("stainpos")));
	for (int32 i = 0; i < 8 && i < St.Num(); ++i) V.Stat[i] = St[i];
	for (int32 i = 0; i + 1 < G.Num(); i += 2) V.Goods.Add(G[i], G[i + 1]);
	V.Weps = Split(S(O, TEXT("weps"))); V.Arms = Split(S(O, TEXT("arms"))); V.Rings = Split(S(O, TEXT("rings"))); V.Belt = Split(S(O, TEXT("belt"))); V.Known = Split(S(O, TEXT("known"))); V.Mem = Split(S(O, TEXT("mem")));
	V.BoxWeps = Split(S(O, TEXT("boxweps"))); V.BoxArms = Split(S(O, TEXT("boxarms"))); V.BoxRings = Split(S(O, TEXT("boxrings")));
	auto Pairs = [&O](const TCHAR* K, TMap<int32, int32>& To) { const TArray<int32> Two = Split(S(O, K)); for (int32 i = 0; i + 1 < Two.Num(); i += 2) To.Add(Two[i], Two[i + 1]); }; Pairs(TEXT("boxgoods"), V.BoxGoods); Pairs(TEXT("wear"), V.Wear); Pairs(TEXT("sold"), V.Sold);
	if (W.Num() >= 14) { V.R[0] = W[0]; V.R[1] = W[1]; V.L[0] = W[2]; V.L[1] = W[3]; V.CR = W[4]; V.CL = W[5]; for (int32 i = 0; i < 4; ++i) V.Arm[i] = W[6 + i]; V.Ring[0] = W[10]; V.Ring[1] = W[11]; V.Spell = W[12]; V.At = W[13]; } if (!O->HasField(TEXT("known"))) FirstSpells();
	V.Map = S(O, TEXT("map")); V.Arrive = S(O, TEXT("arrive")); if (const TArray<int32> Pl = Split(S(O, TEXT("place"))); Pl.Num() == 4) V.Place = FVector4(Pl[0], Pl[1], Pl[2], Pl[3]);
	TArray<FString> Tk; S(O, TEXT("taken")).ParseIntoArray(Tk, TEXT("|")); V.Taken.Append(Tk); V.StainMap = S(O, TEXT("stainmap")); if (P.Num() == 3) V.StainPos = FVector(P[0], P[1], P[2]); V.StainSouls = I(O, TEXT("stainsouls")); V.Hp = F(O, TEXT("hp"), -1); V.Mp = F(O, TEXT("mp"), -1);
	V.Gender = I(O, TEXT("gender")); if (!V.Face.Read(S(O, TEXT("face")))) V.Face.Take(V.Gender, 0); V.Voice = I(O, TEXT("voice")); V.Walk = I(O, TEXT("walk")); V.Name = S(O, TEXT("name")); if (V.Name.IsEmpty()) V.Name = DsWords::En(DSWX(E7F8F158, ccct));
	V.Flags.Append(Split(S(O, TEXT("flags")))); { FString Un; if (FParse::Value(FCommandLine::Get(), TEXT("Unflag="), Un, false)) for (const int32 X : Split(Un)) V.Flags.Remove(X); }   const TArray<int32> Cn = Split(S(O, TEXT("counts"))); for (int32 i = 0; i + 1 < Cn.Num(); i += 2) V.Counts.Add(Cn[i], Cn[i + 1]);
	const TArray<int32> Tn = Split(S(O, TEXT("tendency"))); if (Tn.Num() == 12) { for (int32 i = 0; i < 5; ++i) { V.Tend[i] = Tn[i]; V.Wait[i] = Tn[5 + i]; } V.Own = Tn[10]; V.OwnWait = Tn[11]; }
	V.Deal = S(O, TEXT("deal")); V.DealGive = Split(S(O, TEXT("dealgive"))); V.DealGet = Split(S(O, TEXT("dealget")));
	V.Clears = I(O, TEXT("clears")); V.ClearState = I(O, TEXT("clearstate")); O->TryGetBoolField(FStringView(TEXT("clearitem")), V.bClearItem); V.GoodEnds = I(O, TEXT("goodends")); V.BadEnds = I(O, TEXT("badends"));
}

float NgpFactor() { static const float T[7] = { 0.f, 1.f, 1.07f, 1.10f, 1.14f, 1.19f, 1.25f }; const int32 C = Save.Clears; return C < 0 ? 0.f : C <= 6 ? T[C] : 1.25f; }

void NewCycle()
{
	FDsSave& V = Save;

	TArray<int32> Keep; for (int32 F : V.Flags) if (F >= 991000 && F < 992000) Keep.Add(F);   V.Flags.Empty(); V.Flags.Append(Keep); V.Counts.Empty(); V.Taken.Empty(); V.Sold.Empty();

	V.StainMap.Empty(); V.StainSouls = 0; V.bSoulForm = true; V.Hp = V.Mp = -1;
}

void Begin(int32 C, bool bStore)
{
	Save = FDsSave(); Save.bStarted = true; Save.Class = C; const FDsClass& K = Classes[C]; for (int32 i = 0; i < 8; ++i) Save.Stat[i] = K.Stat[i];
	auto G = [&K](const TCHAR* N) { const int32* V = K.Gear.Find(N); return V ? *V : 0; };
	FirstSpells(); Save.R[0] = G(TEXT("equip_Wep_Right")); Save.R[1] = G(TEXT("equip_Subwep_Right")); Save.L[0] = G(TEXT("equip_Wep_Left")); Save.L[1] = G(TEXT("equip_Subwep_Left"));
	for (int32 W : { Save.R[0], Save.R[1], Save.L[0], Save.L[1] }) if (W) Save.Weps.Add(W);
	const TCHAR* A[4] = { TEXT("equip_Helm"), TEXT("equip_Armer"), TEXT("equip_Gaunt"), TEXT("equip_Leg") };
	for (int32 i = 0; i < 4; ++i) { const int32 Id = G(A[i]); if (Arm.Contains(Id) && Id != 101700 && Id != 201700 && Id != 301500 && Id != 401500  ) { Save.Arm[i] = Id; Save.Arms.Add(Id); } }
	for (int32 i = 1; i <= 10; ++i)
	{
		const int32 Id = G(*FString::Printf(TEXT("item_%02d"), i)), N = G(*FString::Printf(TEXT("itemNum_%02d"), i));
		if (Id && N) Give(DsGoods, Id, N);
	}

	for (const auto& Am : { TPair<const TCHAR*, const TCHAR*>(TEXT("equip_Arrow"), TEXT("arrowNum")), TPair<const TCHAR*, const TCHAR*>(TEXT("equip_Bolt"), TEXT("boltNum")) }) if (const int32 Id = G(Am.Key), N = G(Am.Value); Id > 0 && N > 0) Give(DsWeapon, Id, N);
	if (bStore) Store();
}

float Curve(int32 Row, float X)
{
	const TArray<float>* C = Curves.Find(Row); if (!C) return 0;
	const TArray<float>& V = *C; X = FMath::Clamp(X, V[0], V[4]);
	for (int32 i = 0; i < 4; ++i) if (X <= V[i + 1])
	{
		float T = V[i + 1] > V[i] ? (X - V[i]) / (V[i + 1] - V[i]) : 1; const float A = V[10 + i];
		T = A > 0 ? FMath::Pow(T, A) : 1 - FMath::Pow(1 - T, -A); return FMath::Lerp(V[5 + i], V[6 + i], T);
	}
	return V[9];
}

static bool Wears(int32 R) { return Save.Ring[0] == R || Save.Ring[1] == R; }

float FullHp() { return Curve(100, Save.Stat[DsVit]); }
float MaxHp() { const float H = Curve(100, Save.Stat[DsVit]); return Save.bSoulForm ? H * (Wears(113) ? 0.75f : 0.5f) : H; }
float MaxMp() { return Curve(101, Save.Stat[DsWil]) * DsMagic::MaxMp(); }

float MaxStam() { const float E = Save.Stat[DsEnd]; return E <= 13 ? 71 + 2 * E : FMath::Min(160.f, 97 + (E - 13) * 63.f / 27); }
int32 LevelCost() { const double N = Save.Level() + 81; return (int32)FMath::FloorToDouble((FMath::Max(0.0, (N - 92) * 0.02) + 0.1) * N * N + 1.5); }
float Burden() { float W = 0; for (int32 Id : { Save.R[0], Save.R[1], Save.L[0], Save.L[1] }) if (const FDsWep* X = Wep.Find(Id)) W += X->Wt; for (int32 Id : Save.Arm) if (const FDsArm* X = Arm.Find(Id)) W += X->Wt; return W; }

float MaxBurden() { return (29 + Save.Stat[DsEnd]) * (Wears(100) ? 1.5f : 1.f); }

float MaxItemBurden() { return 70.f + 2 * Save.Stat[DsVit]; }
float WeightOf(int32 C, int32 Id) { if (C == DsWeapon) { const FDsWep* W = Wep.Find(Id); return W ? W->Wt : 0; } if (C == DsArmour) { const FDsArm* A = Arm.Find(Id); return A ? A->Wt : 0; } const FDsGood* G = C == DsGoods ? Good.Find(Id) : nullptr; return G ? G->Wt : 0; }
float Carried() { float W = 0; for (const int32 I : Save.Weps) W += WeightOf(DsWeapon, I); for (const int32 I : Save.Arms) W += WeightOf(DsArmour, I); for (const auto& G : Save.Goods) W += WeightOf(DsGoods, G.Key) * G.Value; return W; }

int32 Discovery() { return 4 * Save.Stat[DsLuc] - 1 + (Save.Ring[0] == 9962 || Save.Ring[1] == 9962 ? 50 : 0); }

FVector BaseDefence()
{
	float All = 0; for (int32 V : Save.Stat) All += V; auto R = [](float X) { return (float)FMath::RoundToInt(Curve(102, X)); };
	return FVector(R(All), R(0.8f * All + 1.6f * Save.Stat[DsFai]), R(0.8f * All + 1.6f * Save.Stat[DsEnd]));
}
FVector BaseResist() { return FVector(FMath::RoundToInt(Curve(112, Save.Stat[DsEnd])), FMath::RoundToInt(Curve(110, Save.Stat[DsEnd])), FMath::RoundToInt(Curve(111, Save.Stat[DsLuc]))); }

float Hurt(float A, float D)
{
	if (A <= 0) return 0; auto Sq = [](float X) { return X * X; }; const float R = D > 0 ? A / D : 8.f;
	const float V = R <= 0.12f ? 90.f : R < 1 ? 90 - 30 * Sq((R - 0.12f) / 0.88f) : R <= 2.5f ? 30 + 30 * Sq((R - 2.5f) / 1.5f) : R < 8 ? 10 + 20 * Sq((R - 8) / 5.5f) : 10.f; return A * (1 - V / 100);
}

float Grip(const FDsWep& W, int32 I, bool bBoth)
{
	const int32 Q = Save.Stat[I == 0 ? DsStr : I == 1 ? DsDex : I == 2 ? DsMag : DsFai], V = I == 0 && bBoth ? Q * 3 / 2 : Q;
	if (W.R[I] > 0 && V < W.R[I]) { const float P = FMath::Min(20.f, 100 * (1 - V / W.R[I])) - 20; return (100 - 80.f / 399 * (400 - P * P)) / 100; }
	return W.C[I] > 0 ? 1 + W.C[I] / 100 * Curve(W.Grow, (float)V) / 100 : 1.f;
}
FVector Rating(const FDsWep& W, bool bBoth)
{
	auto Two = [&W, bBoth](int32 I) { const float X = Grip(W, I, bBoth), Y = Grip(W, I + 1, bBoth); return X < 1 || Y < 1 ? FMath::Min(X, Y) : X + Y - 1; }; const float Hand = Two(0), Mind = Two(2); return FVector(W.Phys * Hand, W.Mag * Mind, W.Fire * Mind);
}
int32 Hits(int32 Id) { const FDsWep* W = Wep.Find(Id > 0 ? Id : 100300); if (!W) return 0; const FVector R = Rating(*W); return FMath::FloorToInt32(R.X + R.Y + R.Z); }
FDsLot Roll(int32 Lot)
{
	FDsLot N; const TArray<FDsLot>* L = Lots.Find(Lot); if (!L) return N;
	int32 T = 0; for (const FDsLot& X : *L) T += X.W; int32 R = FMath::RandRange(1, FMath::Max(1, T));
	for (const FDsLot& X : *L) { R -= X.W; if (R <= 0) return X; }
	return N;
}
FString NameOf(int32 C, int32 Id) { auto Said = [](const FString& T) { return DsWords::Foreign() ? DsWords::Of(T) : T; }; if (C == DsWeapon && Wep.Contains(Id)) return Said(Wep[Id].Name); if (C == DsArmour && Arm.Contains(Id)) return Said(Arm[Id].Name); if (C == DsRing && Ring.Contains(Id)) return Said(Ring[Id].Name); if (C == DsGoods && Good.Contains(Id)) return Said(Good[Id].Name); return FString(); }
FString Lore(int32 C, int32 Id)
{
	if (C == DsGoods) { const FDsGood* G = Good.Find(Id); return G ? G->Desc : FString(); } if (C == DsRing) { const FDsRing* R = Ring.Find(Id); return R ? R->Desc : FString(); } if (C != DsWeapon && C != DsArmour) return FString();

	static TArray<FString> Words; static TMap<int32, int32> Of[2]; static bool bRead = false;
	if (!bRead)
	{
		bRead = true; FString T; FJ J; if (!FFileHelper::LoadFileToString(T, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/captions.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(T), J)) UE_LOG(LogTemp, Warning, TEXT("Ds: captions.json could not be read"));
		for (int32 K = 0; K < 2; ++K) if (const TArray<FV>* A = J ? Arr(J, K ? TEXT("arm") : TEXT("wep")) : nullptr) for (const FV& V : *A) { const TArray<FV>& L = V->AsArray(); for (int32 i = 1; i < L.Num(); ++i) Of[K].Add((int32)L[i]->AsNumber(), Words.Num()); Words.Add(L[0]->AsString()); }
	}
	const int32* W = Of[C == DsArmour].Find(Id); return W ? Words[*W] : FString();
}
FString ImgOf(int32 C, int32 Id) { if (C == DsWeapon && Wep.Contains(Id)) return Wep[Id].Img; if (C == DsArmour && Arm.Contains(Id)) return Arm[Id].Img; if (C == DsRing && Ring.Contains(Id)) return Ring[Id].Img; if (C == DsGoods && Good.Contains(Id)) return Good[Id].Img; return FString(); }
void Give(int32 C, int32 Id, int32 N)
{
	if (C == DsWeapon) { const FDsWep* A = Wep.Find(Id); int32 M = 1; if (A && (A->Cat == 13 || A->Cat == 14)) { M = 99; for (int32 X : Save.Weps) M -= X == Id; M = FMath::Min(M, N); } for (int32 i = 0; i < M; ++i) Save.Weps.Add(Id); }   else if (C == DsArmour) Save.Arms.Add(Id); else if (C == DsRing) Save.Rings.Add(Id);
	else if (C == DsGoods)
	{
		const FDsGood* G = Good.Find(Id); int32& V = Save.Goods.FindOrAdd(Id); V = FMath::Min(V + N, G ? FMath::Max(1, G->Max) : 99);
		if (G && DsMenuUse::Belt(G) && Save.Belt.Num() < 5) Save.Belt.AddUnique(Id);
	}
}

FVector OnTri(const FDsMapData& M, int32 I, const FVector& P)
{
	const FVector A(M.V[M.Tri[I].I[0]]), B(M.V[M.Tri[I].I[1]]), C(M.V[M.Tri[I].I[2]]); if (((B - A) ^ (C - A)).SizeSquared() > 4) return FMath::ClosestPointOnTriangleToPoint(P, A, B, C);
	FVector Q = FMath::ClosestPointOnSegment(P, A, B); for (const FVector& R : { FMath::ClosestPointOnSegment(P, B, C), FMath::ClosestPointOnSegment(P, C, A) }) if (FVector::DistSquared(R, P) < FVector::DistSquared(Q, P)) Q = R; return Q;
}

static int32 TriAt(const FDsMapData& M, const FVector& P)
{
	int32 B = -1; double D = 1e18;
	for (int32 i = 0; i < M.Tri.Num(); ++i)
	{
		const FVector& C = M.Mid[i]; if (FMath::Abs(C.Z - P.Z) > 900 || FVector::DistSquared2D(C, P) > 9e6) continue;
		const FVector Q = OnTri(M, i, P);
		const double X = FVector::DistSquared2D(Q, P) + FMath::Square(Q.Z - P.Z) * 2; if (X < D) { D = X; B = i; }
	}
	return B;
}

struct FDsStep { double F; int32 T; bool operator<(const FDsStep& O) const { return F < O.F; } };
bool Route(const FDsMapData& M, const FVector& A, const FVector& B, TArray<FVector>& Out)
{
	Out.Reset(); const int32 S0 = TriAt(M, A), S1 = TriAt(M, B); if (S0 < 0 || S1 < 0) return false;
	if (S0 == S1) { Out.Add(B); return true; }
	TMap<int32, int32> From; TMap<int32, double> Cost; TArray<FDsStep> Q; Q.HeapPush({ 0, S0 }); Cost.Add(S0, 0); From.Add(S0, -1); int32 Steps = 0; bool bOk = false;
	while (Q.Num() && ++Steps < 4000)
	{
		FDsStep C; Q.HeapPop(C); if (C.T == S1) { bOk = true; break; }
		const double G = Cost[C.T];
		for (int32 n : M.Tri[C.T].N) if (n >= 0) { const double N = G + FVector::Dist(M.Mid[C.T], M.Mid[n]); const double* O = Cost.Find(n); if (!O || N < *O) { Cost.Add(n, N); From.Add(n, C.T); Q.HeapPush({ N + FVector::Dist(M.Mid[n], M.Mid[S1]), n }); } }
	}
	if (!bOk) return false;
	TArray<int32> Path; for (int32 T = S1; T >= 0; T = From[T]) Path.Insert(T, 0);
	for (int32 i = 0; i + 1 < Path.Num(); ++i)
	{
		const FDsMapData::FTri& T = M.Tri[Path[i]]; FVector P = M.Mid[Path[i + 1]];
		for (int32 e = 0; e < 3; ++e) if (T.N[e] == Path[i + 1]) { const FVector U(M.V[T.I[e]]), V(M.V[T.I[(e + 1) % 3]]); const FVector Last = Out.Num() ? Out.Last() : A; const FVector C = FMath::ClosestPointOnSegment(Last, U, V); P = C + (((U + V) / 2) - C).GetClampedToMaxSize(60); }
		Out.Add(P);
	}
	Out.Add(B); return true;
}

int32 Real(const FString& C, int32 K) { if (C == TEXT("knight")) { const TMap<int32, FDsMove>* M = Moves.Find(C); if (M && M->Contains(K)) return K; const TMap<int32, int32>* A = Alias.Find(C); const int32* R = A ? A->Find(K) : nullptr; return R ? *R : K; } if (C.Len() && C[0] == 'c') if (const TMap<int32, int32>* A = Alias.Find(C)) for (int32 N = 0; N < 2; ++N) if (const int32* R = A->Find(K)) K = *R; else break; return K; }
const FDsMove* MoveOf(const FString& C, int32 K)
{
	const TMap<int32, FDsMove>* M = Moves.Find(C); if (!M) return nullptr; if (const FDsMove* X = M->Find(K)) return X;
	const TMap<int32, int32>* A = Alias.Find(C); const int32* R = A ? A->Find(K) : nullptr; return R && *R != K ? M->Find(*R) : nullptr;
}
FString PlaceName(const FString& M) { return M == TEXT("Nexus") ? DSW(75798B88) : M == TEXT("Tutorial") ? DSW(6EC8D8E8) : M == TEXT("Boletaria") ? DSW(D610C279) : M == TEXT("TutorialDragon") ? DSW(7ACD68FA) : TEXT(""); }
FString MapName(const UWorld* W) { FString N = W ? UWorld::RemovePIEPrefix(W->GetMapName()) : FString(); N.RemoveFromStart(TEXT("Clean_"));   return N; }
TMap<int32, FDsGait> Gaits;
int32 BlockAt(const FString& Map, const FVector& Place)
{
	static TMap<FString, TArray<TPair<FVector, int32>>> All; static bool bRead = false;
	if (!bRead) { bRead = true; TArray<FString> Ls, W; FFileHelper::LoadFileToStringArray(Ls, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/blocks.txt"))); for (const FString& X : Ls) { X.ParseIntoArrayWS(W); if (W.Num() >= 5) All.FindOrAdd(W[0]).Emplace(FVector(FCString::Atod(*W[1]), FCString::Atod(*W[2]), FCString::Atod(*W[3])), FCString::Atoi(*W[4])); } }
	int32 B = 0; double Best = 1e18; if (const TArray<TPair<FVector, int32>>* L = All.Find(Map)) for (const auto& P : *L) { const double D = FVector::DistSquared(P.Key, Place); if (D < Best) { Best = D; B = P.Value; } } return B;
}

static int32 PathOffset(EUpgPath P)
{
	switch (P)
	{
	case UpNormal: return 0; case UpQuality: return 11; case UpMercury: return 21; case UpSharp: return 31;
	case UpFatal: return 41; case UpCrescent: return 51; case UpDragon: return 61; case UpCrushing: return 71;
	case UpBlessed: return 81; case UpSticky: return 91; default: return 0;
	}
}

static int32 BaseId(int32 WepId) { return (WepId / 100) * 100; }
static int32 CurrentLevel(int32 WepId) { const int32 Off = WepId % 100; if (Off <= 10) return Off; return ((Off % 10) == 0) ? 0 : (Off % 10); }
static EUpgPath CurrentPath(int32 WepId)
{
	const int32 Off = WepId % 100;
	if (Off <= 10) return UpNormal;
	if (Off <= 15) return UpQuality; if (Off <= 25) return UpMercury; if (Off <= 35) return UpSharp;
	if (Off <= 45) return UpFatal; if (Off <= 55) return UpCrescent; if (Off <= 65) return UpDragon;
	if (Off <= 75) return UpCrushing; if (Off <= 85) return UpBlessed; if (Off <= 95) return UpSticky;
	return UpNormal;
}

FString PathName(EUpgPath P)
{
	static const TCHAR* N[] = { TEXT("Normal"), DSWX(3BA9460B, w1), DSWX(ABB0B220, w1), DSWX(47ADD61D, w1), DSWX(B7B54232, w1), DSWX(B3B2FD4F, w1), DSWX(5A59783D, w1), DSWX(C65E9F6F, w1), DSWX(CA60E452, w1), DSWX(617C6487, w1) };
	return (int32)P < UpCount ? N[(int32)P] : TEXT("Unknown");
}

static int32 StoneForPath(EUpgPath P, int32 Level)
{

	const int32 Tier = (P == UpNormal) ? (Level <= 3 ? 0 : Level <= 6 ? 1 : Level <= 9 ? 2 : 3) : (Level <= 2 ? 0 : Level <= 4 ? 1 : 2);
	switch (P)
	{
	case UpNormal: { static const int32 S[] = { 2000, 2001, 2002, 2003 }; return S[FMath::Clamp(Tier, 0, 3)]; }
	case UpQuality: { static const int32 S[] = { 2012, 2013, 2014 }; return S[FMath::Clamp(Tier, 0, 2)]; }
	case UpMercury: { static const int32 S[] = { 2024, 2025, 2026 }; return S[FMath::Clamp(Tier, 0, 2)]; }
	case UpSharp: { static const int32 S[] = { 2021, 2022, 2023 }; return S[FMath::Clamp(Tier, 0, 2)]; }
	case UpFatal: { static const int32 S[] = { 2027, 2028, 2029 }; return S[FMath::Clamp(Tier, 0, 2)]; }
	case UpCrescent: { static const int32 S[] = { 2051, 2052, 2053 }; return S[FMath::Clamp(Tier, 0, 2)]; }
	case UpDragon: { static const int32 S[] = { 2033, 2034, 2035 }; return S[FMath::Clamp(Tier, 0, 2)]; }
	case UpCrushing: { static const int32 S[] = { 2015, 2016, 2017 }; return S[FMath::Clamp(Tier, 0, 2)]; }
	case UpBlessed: { static const int32 S[] = { 2048, 2049, 2050 }; return S[FMath::Clamp(Tier, 0, 2)]; }
	case UpSticky: { static const int32 S[] = { 2042, 2043, 2044 }; return S[FMath::Clamp(Tier, 0, 2)]; }
	default: return 2000;
	}
}

static int32 StonesNeeded(EUpgPath P, int32 Level)
{
	if (P == UpNormal) return Level <= 3 ? 1 : Level <= 6 ? 1 : Level <= 9 ? 1 : 1;
	return Level <= 2 ? 1 : Level <= 4 ? 1 : 1;
}

static int32 SoulCost(EUpgPath P, int32 Level)
{
	if (P == UpNormal)
	{
		static const int32 C[] = { 0, 200, 400, 650, 1000, 1500, 2200, 3000, 4000, 5500, 8000 };
		return (Level >= 1 && Level <= 10) ? C[Level] : 0;
	}
	static const int32 C[] = { 0, 1500, 2500, 4000, 6000, 10000 };
	return (Level >= 1 && Level <= 5) ? C[Level] : 0;
}

FUpgCost UpgradeCost(int32 WepId, EUpgPath Path, int32 ToLevel)
{
	FUpgCost R;
	R.Souls = SoulCost(Path, ToLevel);
	R.Stone = StoneForPath(Path, ToLevel);
	R.StoneNum = StonesNeeded(Path, ToLevel);
	return R;
}

int32 UpgradeResult(int32 WepId, EUpgPath Path, int32 ToLevel)
{
	const int32 Base = BaseId(WepId);
	if (Path == UpNormal) return Base + ToLevel;
	return Base + PathOffset(Path) + ToLevel - 1 + 1;
}

bool CanUpgrade(int32 WepId, EUpgPath Path, int32 ToLevel)
{
	const int32 Result = UpgradeResult(WepId, Path, ToLevel);
	if (!Wep.Contains(Result)) return false;
	const FUpgCost Cost = UpgradeCost(WepId, Path, ToLevel);
	if (Save.Souls < Cost.Souls) return false;
	const int32* Have = Save.Goods.Find(Cost.Stone);
	if (!Have || *Have < Cost.StoneNum) return false;
	return true;
}

bool DoUpgrade(int32 WepId, EUpgPath Path, int32 ToLevel)
{
	if (!CanUpgrade(WepId, Path, ToLevel)) return false;
	const FUpgCost Cost = UpgradeCost(WepId, Path, ToLevel);
	const int32 Result = UpgradeResult(WepId, Path, ToLevel);
	Save.Souls -= Cost.Souls;
	Save.Goods[Cost.Stone] -= Cost.StoneNum;
	if (Save.Goods[Cost.Stone] <= 0) Save.Goods.Remove(Cost.Stone);
	for (int32& W : Save.Weps) if (W == WepId) { W = Result; break; }
	for (int32 i = 0; i < 2; ++i) { if (Save.R[i] == WepId) Save.R[i] = Result; if (Save.L[i] == WepId) Save.L[i] = Result; }
	Store();
	return true;
}

TArray<TPair<EUpgPath, int32>> AvailableUpgrades(int32 WepId)
{
	TArray<TPair<EUpgPath, int32>> R;
	const EUpgPath CurPath = CurrentPath(WepId);
	const int32 CurLvl = CurrentLevel(WepId);
	const int32 Base = BaseId(WepId);
	if (CurPath == UpNormal && CurLvl < 10)
	{
		const int32 Next = CurLvl + 1;
		if (Wep.Contains(Base + Next)) R.Add({ UpNormal, Next });
	}
	if (CurPath == UpNormal && CurLvl >= 3)
	{
		for (int32 P = 1; P < UpCount; ++P)
		{
			const int32 ResultId = Base + PathOffset((EUpgPath)P) + 1;
			if (Wep.Contains(ResultId)) R.Add({ (EUpgPath)P, 1 });
		}
	}
	if (CurPath != UpNormal && CurLvl < 5)
	{
		const int32 Next = CurLvl + 1;
		const int32 ResultId = Base + PathOffset(CurPath) + Next;
		if (Wep.Contains(ResultId)) R.Add({ CurPath, Next });
	}
	return R;
}

}

UDsFiles* UDsFiles::Get(const UObject* O) { const UWorld* W = O ? O->GetWorld() : nullptr; return W && W->GetGameInstance() ? W->GetGameInstance()->GetSubsystem<UDsFiles>() : nullptr; }

static UObject* DsGet(const FSoftObjectPath& P) { UObject* O = DsCleanBody::On() ? DsCleanBody::Make(P.ToString()) : nullptr; return O ? O : P.TryLoad(); }
void UDsFiles::Initialize(FSubsystemCollectionBase& C)
{
	Super::Initialize(C); Ds::Load(); Ds::Restore(); Sets.Reserve(256);
	IAssetRegistry& R = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get(); R.ScanPathsSynchronous({ TEXT("/Game/Ds") });
	TArray<FAssetData> L; R.GetAssetsByPath(TEXT("/Game/Ds"), L, true);
	for (const FAssetData& A : L)
	{
		TArray<FString> P; A.PackagePath.ToString().ParseIntoArray(P, TEXT("/"));
		Where.Add((A.AssetClassPath.GetAssetName().ToString() + TEXT(":") + (P.Num() > 3 && P[2] == TEXT("obj") ? P[3] : P.Num() > 2 ? P[2] : FString()) + TEXT("/") + A.AssetName.ToString()).ToLower(), A.ToSoftObjectPath());
	}
	DsCleanBody::List(Where); if (!FPackageName::DoesPackageExist(TEXT("/Game/Ds/gobo/T_brazier_gobo_01_cubegobo"))) DsCleanLib::Things(Where);
	UE_LOG(LogTemp, Display, TEXT("Ds: %d original files found"), Where.Num());
}

const TMap<int32, TObjectPtr<UAnimSequence>>& UDsFiles::Clips(const FString& Name)
{
	if (const FDsClips* S = Sets.Find(Name)) return S->M;
	FDsClips& S = Sets.Add(Name); const FString Pre = (TEXT("animsequence:") + Name + TEXT("/")).ToLower();
	for (const auto& P : Where) if (P.Key.StartsWith(Pre))
	{
		const FString T = P.Key.Right(8); if (T[0] != 'a' || T[3] != '_' || P.Key.Contains(TEXT("/pair_"))) continue;
		if (UAnimSequence* A = Cast<UAnimSequence>(DsGet(P.Value))) S.M.Add(FCString::Atoi(*T.Mid(1, 2)) * 10000 + FCString::Atoi(*T.Mid(4)), A);
	}
	for (const auto& P : Where) if (P.Key.StartsWith(Pre) && P.Key.Contains(TEXT("/pair_"))) { const FString T = P.Key.Right(8); if (UAnimSequence* A = Cast<UAnimSequence>(DsGet(P.Value))) S.M.Add(FCString::Atoi(*T.Mid(1, 2)) * 10000 + FCString::Atoi(*T.Mid(4)), A); }

	if (const TMap<int32, int32>* Al = Ds::Alias.Find(Name.ToLower())) for (int32 Pass = 0; Pass < 2; ++Pass) for (const auto& X : *Al) if (!S.M.Contains(X.Key)) { UAnimSequence* A = nullptr; if (const TObjectPtr<UAnimSequence>* R = S.M.Find(X.Value)) A = R->Get(); if (A) S.M.Add(X.Key, A); }
	UE_LOG(LogTemp, Display, TEXT("Ds: %s has %d moves"), *Name, S.M.Num()); return S.M;
}

static int32 DsStyleKey(const FString& Key) { const FString T = Key.Right(9); return T.Len() == 9 && T[0] == 'a' && T[1] == '2' && T[4] == '_' && T.Mid(2, 2).IsNumeric() && T.Mid(5).IsNumeric() ? FCString::Atoi(*T.Mid(1, 3)) * 10000 + FCString::Atoi(*T.Mid(5)) : -1; }
void UDsFiles::StyleB(bool bAll)
{
	Clips(TEXT("knight")); FDsClips* S = Sets.Find(TEXT("knight")); if (!S) return; int32 N = 0;
	for (const auto& P : Where) if (P.Key.StartsWith(TEXT("animsequence:knight/")))
	{
		const int32 K = DsStyleKey(P.Key), M = K % 10000; if (K < 0 || S->M.Contains(K) || (!bAll && (K >= 2030000 || (M != 0 && M != 9 && M != 200 && M != 300)))) continue;
		if (UAnimSequence* A = Cast<UAnimSequence>(DsGet(P.Value))) { S->M.Add(K, A); ++N; }
	}
	if (N) UE_LOG(LogTemp, Display, TEXT("Ds: movement style B: %d more moves"), N);
}

template<class T> static T* DsFind(TMap<FString, FSoftObjectPath>& Where, TMap<FString, TObjectPtr<UObject>>& Cache, const FString& K)
{
	const FString L = K.ToLower(); if (const TObjectPtr<UObject>* O = Cache.Find(L)) return Cast<T>(O->Get());
	const FSoftObjectPath* P = Where.Find(L); T* O = P ? Cast<T>(DsGet(*P)) : nullptr; Cache.Add(L, O);

	if (!O) { static const bool bTell = FCString::Strifind(FCommandLine::Get(), TEXT("-Tour=")) != nullptr; if (bTell) UE_LOG(LogTemp, Display, TEXT("Ds: NOT THERE %s"), *L); }
	return O;
}
TSharedPtr<FStreamableHandle> UDsFiles::Preload(const TArray<FString>& Kinds)
{
	if (!UAssetManager::IsInitialized()) return nullptr; TSet<FSoftObjectPath> L;
	if (Ds::Save.bStarted && Ds::Save.Walk == 1) { const FDsClips* Me = Sets.Find(TEXT("knight")); for (const auto& P : Where) if (P.Key.StartsWith(TEXT("animsequence:knight/"))) if (const int32 Key = DsStyleKey(P.Key); Key >= 0 && !(Me && Me->M.Contains(Key))) L.Add(P.Value); }
	for (const FString& K : Kinds)
	{
		const FString Body = (TEXT("skeletalmesh:") + K + TEXT("/") + (K == TEXT("knight") ? FString(TEXT("char_moves")) : K + TEXT("_moves"))).ToLower(); if (!Cache.Contains(Body)) if (const FSoftObjectPath* P = Where.Find(Body)) L.Add(*P);
		if (Sets.Contains(K)) continue; const FString Pre = (TEXT("animsequence:") + K + TEXT("/")).ToLower();
		for (const auto& P : Where) if (P.Key.StartsWith(Pre)) { const FString T = P.Key.Right(8); if (T.Len() == 8 && T[0] == 'a' && T[3] == '_') L.Add(P.Value); }
	}
	if (DsCleanBody::On()) for (auto It = L.CreateIterator(); It; ++It) if (It->ToString().Contains(TEXT("/dsclean/"))) It.RemoveCurrent();
	if (!L.Num()) return nullptr; UE_LOG(LogTemp, Display, TEXT("Ds: %d files of %d kinds of creature load ahead"), L.Num(), Kinds.Num());
	return UAssetManager::GetStreamableManager().RequestAsyncLoad(L.Array(), FStreamableDelegate(), FStreamableManager::AsyncLoadHighPriority);
}

static void DsBodyLods(const FString& D, USkeletalMesh* M)
{
	if (!M || M->GetLODNum() < 2) return; static TMap<FString, TArray<float>> Q;
	if (!Q.Num())
	{
		TArray<FString> Ls, W; FFileHelper::LoadFileToStringArray(Ls, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/bodylod.txt"))); Q.Add(TEXT("-"));
		for (const FString& L : Ls) if (L.ParseIntoArrayWS(W) > 1 && !L.StartsWith(TEXT("#"))) { TArray<float>& A = Q.Add(W[0]); for (int32 i = 1; i < W.Num(); ++i) A.Add(FCString::Atof(*W[i])); }
	}
	const TArray<float>* A = Q.Find(D); if (!A) return; const float R = M->GetBounds().SphereRadius / 100;
	for (int32 L = 1; L < M->GetLODNum() && L <= A->Num(); ++L) if (FSkeletalMeshLODInfo* I = M->GetLODInfo(L)) { I->ScreenSize = FPerPlatformFloat((*A)[L - 1] * R); I->LODHysteresis = 0.02f * I->ScreenSize.Default; }
}
bool UDsFiles::Has(const FString& D, const FString& N) const { return Where.Contains(TEXT("skeletalmesh:") + D.ToLower() + TEXT("/") + N.ToLower()); }
USkeletalMesh* UDsFiles::Skin(const FString& D, const FString& N) { USkeletalMesh* M = DsFind<USkeletalMesh>(Where, Cache, TEXT("skeletalmesh:") + D + TEXT("/") + N); DsBodyLods(D, M); return M; }
UStaticMesh* UDsFiles::Solid(const FString& D, const FString& N) { return DsFind<UStaticMesh>(Where, Cache, TEXT("staticmesh:") + D + TEXT("/") + N); }
UTexture2D* UDsFiles::Pic(const FString& N)
{
	if (N.IsEmpty()) return nullptr; UTexture2D* T = DsFind<UTexture2D>(Where, Cache, TEXT("texture2d:ui/") + N); if (!T) return UiTex(TEXT("pics/") + N.ToLower());
	if (T && T->IsStreamable() && !T->bForceMiplevelsToBeResident) { T->bForceMiplevelsToBeResident = true; T->WaitForStreaming(); }
	return T;
}

UTexture2D* UDsFiles::UiTex(const FString& RelPath)
{
	if (RelPath.IsEmpty()) return nullptr;
	if (TObjectPtr<UTexture2D>* Cached = TexCache.Find(RelPath)) return Cached->Get();

	const FString DdsBase = FPaths::Combine(FPaths::GetPath(FPaths::GetPath(FPaths::GetPath(FPaths::GetPath(FPaths::ProjectDir())))), TEXT("data/textures_dds/ui/textures"));
	const FString PngBase = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Ds/ui"));

	TArray<uint8> Raw;
	FString Path = FPaths::Combine(PngBase, RelPath + TEXT(".png"));
	if (const FString Jpg = FPaths::Combine(PngBase, RelPath + TEXT(".jpg")); !FPaths::FileExists(Path) && FPaths::FileExists(Jpg)) Path = Jpg;
	if (!FFileHelper::LoadFileToArray(Raw, *Path))
	{
		Path = FPaths::Combine(DdsBase, RelPath + TEXT(".dds"));
		if (!FFileHelper::LoadFileToArray(Raw, *Path))
		{

			if (!RelPath.Contains(TEXT("/")) && FPaths::FileExists(PngBase / TEXT("pics") / RelPath.ToLower() + TEXT(".png"))) { UTexture2D* Lo = UiTex(TEXT("pics/") + RelPath.ToLower()); TexCache.Add(RelPath, Lo); return Lo; }
			if (!RelPath.Contains(TEXT("/"))) if (UTexture2D* As = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Ds/ui/%s.%s"), *RelPath, *RelPath), nullptr, LOAD_NoWarn | LOAD_Quiet)) { TexCache.Add(RelPath, As); return As; }
			UE_LOG(LogTemp, Warning, TEXT("Ds: UiTex not found: %s"), *RelPath);
			TexCache.Add(RelPath, nullptr);
			return nullptr;
		}
	}

	IImageWrapperModule& Img = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
	EImageFormat Fmt = Path.EndsWith(TEXT(".dds")) ? EImageFormat::DDS : Path.EndsWith(TEXT(".jpg")) ? EImageFormat::JPEG : EImageFormat::PNG;
	TSharedPtr<IImageWrapper> Wrap = Img.CreateImageWrapper(Fmt);
	if (!Wrap.IsValid() || !Wrap->SetCompressed(Raw.GetData(), Raw.Num()))
	{
		UE_LOG(LogTemp, Warning, TEXT("Ds: UiTex decode fail: %s"), *RelPath);
		TexCache.Add(RelPath, nullptr);
		return nullptr;
	}

	TArray<uint8> Rgba;
	if (!Wrap->GetRaw(ERGBFormat::BGRA, 8, Rgba))
	{
		UE_LOG(LogTemp, Warning, TEXT("Ds: UiTex BGRA fail: %s"), *RelPath);
		TexCache.Add(RelPath, nullptr);
		return nullptr;
	}

	const int32 W = Wrap->GetWidth(), H = Wrap->GetHeight();
	UTexture2D* Tex = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8);
	if (!Tex) { TexCache.Add(RelPath, nullptr); return nullptr; }
	if (RelPath.StartsWith(TEXT("menu/")) && !RelPath.EndsWith(TEXT("water"))) { Tex->AddressX = TA_Clamp; Tex->AddressY = TA_Clamp; }

	void* Dst = Tex->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
	FMemory::Memcpy(Dst, Rgba.GetData(), Rgba.Num());
	Tex->GetPlatformData()->Mips[0].BulkData.Unlock(); Tex->GetPlatformData()->Mips[0].BulkData.SetBulkDataFlags(BULKDATA_SingleUse);
	Tex->UpdateResource();
	Tex->AddToRoot();

	TexCache.Add(RelPath, Tex);
	UE_LOG(LogTemp, Display, TEXT("Ds: UiTex loaded %s (%dx%d)"), *RelPath, W, H);
	return Tex;
}
UTexture2D* UDsFiles::Tex(const FString& Name)
{
	const FString N = Name.ToLower(), K = TEXT("texture2d:t/") + N; if (Name.IsEmpty()) return nullptr; if (Where.Contains(K) || Cache.Contains(K)) return DsFind<UTexture2D>(Where, Cache, K);

	UTexture2D* T = Cast<UTexture2D>(DsCleanLib::Picture(TEXT("/Game/Ds/T/") + N + TEXT(".") + N)); if (!T && N == TEXT("cc_white")) T = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
	if (!T) return DsFind<UTexture2D>(Where, Cache, K);   Cache.Add(K, T); return T;
}
UStaticMesh* UDsFiles::Weapon(int32 Model)
{
	const FString K = FString::Printf(TEXT("staticmesh:wp/wp_a_%04d_"), Model); for (const auto& P : Where) if (P.Key.StartsWith(K)) return DsFind<UStaticMesh>(Where, Cache, FString(P.Key)); return nullptr;
}
USkeletalMesh* UDsFiles::Armour(int32 Model, int32 Slot, int32 Sex, bool bFemale)
{
	static const TCHAR* S[4] = { TEXT("_helm"), TEXT("_body"), TEXT("_arms"), TEXT("_legs") }; const bool bF = Sex == 2 || (Sex != 1 && bFemale);
	for (const TCHAR* G : { bF ? TEXT("f") : TEXT("m"), bF ? TEXT("m") : TEXT("f") })
	{
		const FString K = FString::Printf(TEXT("skeletalmesh:armor/%s_%04d_"), G, Model);
		for (const auto& P : Where) if (P.Key.StartsWith(K) && P.Key.EndsWith(S[Slot])) return DsFind<USkeletalMesh>(Where, Cache, FString(P.Key));
	}
	return nullptr;
}

UMaterialInterface* UDsFiles::LevelSurface(const FString& Name)
{
	static const TCHAR* Parts[] = { TEXT("Boletaria"), TEXT("Boletaria12"), TEXT("Boletaria13"), TEXT("Boletaria14"), TEXT("Stonefang21"), TEXT("Stonefang22"), TEXT("Stonefang23"), TEXT("Latria31"), TEXT("Latria32"), TEXT("Latria33"),
		TEXT("Storms41"), TEXT("Storms42"), TEXT("Storms43"), TEXT("Valley51"), TEXT("Valley52"), TEXT("Valley53"), TEXT("Tutorial"), TEXT("TutorialDragon"), TEXT("Nexus"), TEXT("NexusDeep") };

	static const TMap<FString, FString> Cut = { { TEXT("cmn_sos_t1_floor_adj__dest_rubble_dd0601a1"), TEXT("cmn_sos_t1_floor_adjudicator_dest_rubble_dd0601a1") }, { TEXT("obj_gen_masterwood_ab_cap_sft_5c30c385"), TEXT("obj_gen_masterwood_beam_ab_cap_sft_5c30c385") }, { TEXT("obj_gen_masterwood_eam_ab_sft_d35896d8"), TEXT("obj_gen_masterwood_beam_ab_sft_d35896d8") } };
	if (const FString* C = Cut.Find(Name)) return LevelSurface(*C);
	const FString Map = Ds::MapName(GetGameInstance()->GetWorld()), Key = TEXT("level:") + Map + TEXT(":") + Name.ToLower(); if (const TObjectPtr<UObject>* O = Cache.Find(Key)) return Cast<UMaterialInterface>(O->Get());
	UMaterialInterface* M = nullptr;
	for (int32 Pass = 0; Pass < 2 && !M; ++Pass) for (const TCHAR* P : Parts)
	{
		if (FString(P).StartsWith(Map) != (Pass == 0)) continue; const FString Path = FString::Printf(TEXT("/Game/%s/MI/%s"), P, *Name); if (!FPackageName::DoesPackageExist(Path)) continue;
		M = LoadObject<UMaterialInterface>(nullptr, *(Path + TEXT(".") + Name)); if (M) break;
	}
	if (!M) for (const TCHAR* K : { TEXT("materialinstanceconstant:mi/"), TEXT("material:mi/") }) if (const FSoftObjectPath* W = Where.Find(K + Name.ToLower())) { M = Cast<UMaterialInterface>(W->TryLoad()); if (M) break; }
	if (!M) M = DsCleanLib::Surface(TEXT("/Game/Ds/MI/") + Name + TEXT(".") + Name);

	if (!M && Name.Len() > 9 && Name[Name.Len() - 9] == '_') { bool bHex = true; for (int32 k = Name.Len() - 8; k < Name.Len(); ++k) bHex &= FChar::IsHexDigit(Name[k]); if (bHex) M = LevelSurface(Name.LeftChop(9)); }
	if (!M) UE_LOG(LogTemp, Warning, TEXT("Ds: no level surface is called %s"), *Name);
	Cache.Add(Key, M); return M;
}

void UDsFiles::Dress(UMeshComponent* Comp, const FString& Model)
{
	DsCleanLib::Stored(Comp);

	struct FRow { FString World, Path; FBox Box; }; static TMultiMap<FString, FRow> Rows; static bool bRead = false;
	if (!bRead)
	{
		bRead = true; TArray<FString> L; FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/objmat.txt")));
		for (const FString& S : L)
		{
			TArray<FString> W; S.ParseIntoArrayWS(W); if (W.Num() < 10 || W[0].StartsWith(TEXT("#"))) continue; FRow R; R.World = W[2]; R.Path = W[3];
			const FVector O(FCString::Atod(*W[4]), FCString::Atod(*W[5]), FCString::Atod(*W[6])), Z(FCString::Atod(*W[7]), FCString::Atod(*W[8]), FCString::Atod(*W[9])); R.Box = FBox(O, O + Z); Rows.Add((W[0] + TEXT("|") + W[1]).ToLower(), R);
		}
		UE_LOG(LogTemp, Display, TEXT("Ds: %d surfaces of moving objects have their own formula"), Rows.Num());
	}
	if (!Comp || !Rows.Num()) return; const FString Map = Ds::MapName(Comp->GetWorld()); const TArray<FName> Names = Comp->GetMaterialSlotNames(); const FVector At = Comp->GetComponentLocation();
	for (int32 i = 0; i < Names.Num(); ++i)
	{
		TArray<FRow> H; Rows.MultiFind((Model + TEXT("|") + Names[i].ToString()).ToLower(), H); const FRow* Best = nullptr; double D0 = TNumericLimits<double>::Max();
		for (const FRow& R : H) { if (!R.World.StartsWith(Map) && !Map.StartsWith(R.World)) continue; const double D = R.Box.ComputeSquaredDistanceToPoint(At); if (D < D0) { D0 = D; Best = &R; } }
		if (!Best) continue; const FString Key = TEXT("own:") + Best->Path; UMaterialInterface* M = nullptr;
		if (const TObjectPtr<UObject>* O = Cache.Find(Key)) M = Cast<UMaterialInterface>(O->Get()); else { M = LoadObject<UMaterialInterface>(nullptr, *(Best->Path + TEXT(".") + FPaths::GetBaseFilename(Best->Path))); Cache.Add(Key, M); }
		if (M) Comp->SetMaterial(i, M);
	}
}

void UDsFiles::ApplyMaterials(USkeletalMeshComponent* Comp)
{
	if (!Comp || !Comp->GetSkeletalMeshAsset()) return;
	const TArray<FSkeletalMaterial>& Mats = Comp->GetSkeletalMeshAsset()->GetMaterials();
	for (int32 i = 0; i < Mats.Num(); ++i)
	{
		const FString SlotName = Mats[i].MaterialSlotName.ToString().ToLower();

		const FString MIKey = TEXT("materialinstanceconstant:mi/") + SlotName;
		UMaterialInterface* MI = DsFind<UMaterialInterface>(Where, Cache, MIKey);
		if (!MI)
		{

			const FString MatKey = TEXT("material:mi/") + SlotName;
			MI = DsFind<UMaterialInterface>(Where, Cache, MatKey);
		}
		if (MI)
		{
			Comp->SetMaterial(i, MI);
			continue;
		}

		const FString ColKey = TEXT("texture2d:t/") + SlotName + TEXT("_col");
		UTexture2D* Col = DsFind<UTexture2D>(Where, Cache, ColKey);
		if (Col)
		{
			UMaterialInstanceDynamic* Dyn = UMaterialInstanceDynamic::Create(Comp->GetMaterial(i), Comp);
			if (Dyn)
			{
				Dyn->SetTextureParameterValue(TEXT("BaseColor"), Col);
				Dyn->SetTextureParameterValue(TEXT("Texture"), Col);

				const FString NmlKey = TEXT("texture2d:t/") + SlotName + TEXT("_nml");
				UTexture2D* Nml = DsFind<UTexture2D>(Where, Cache, NmlKey);
				if (Nml) Dyn->SetTextureParameterValue(TEXT("Normal"), Nml);
				Comp->SetMaterial(i, Dyn);
			}
		}
	}
}
