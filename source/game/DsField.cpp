#include "DsField.h"
#include "DsPrint.h"
#include "DsFxField.h"
#include "DsCleanLib.h"
#include "DsEnemy.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "DsFilm.h"
#include "DsGive.h"
#include "DsFighter.h"
#include "Components/StaticMeshComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "RenderingThread.h"
#include "TextureResource.h"
#include "RHICommandList.h"
#include "GameFramework/Pawn.h"
#include "Materials/Material.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/ScopeExit.h"
#include "Algo/BinarySearch.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "DsLook.h"
#include "DsData.h"
#include "DsMagic.h"
#include "DsParts.h"
#include "Engine/DecalActor.h"
#include "Engine/Level.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/MemoryReader.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Engine/SkeletalMesh.h"
#include "Async/MappedFileHandle.h"
#include "Async/ParallelFor.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include <atomic>

struct FDsDense { FString Nm, Tex; float Kps = 15; TArray<float> Born; TArray<uint32> First; TArray<FVector3f> Rgb; TArray<int16> Q; TArray<uint8> W, O; };

float ADsField::Self = 1 / 1024.f; bool ADsField::bSelfSet = false; float ADsField::Lit = 1; float ADsField::Cap = 1e6f; float ADsField::Within = 12000; int32 ADsField::Shown = 0; float ADsField::Grow = 0;

ADsField::ADsField() { PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.TickGroup = TG_PostUpdateWork; RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); }

FVector DsPelvisDown(const USkeletalMeshComponent* Body);

static FVector DsPelvisFront(const USkeletalMeshComponent* Sk)
{
	const USkeletalMeshComponent* Body = Cast<USkeletalMeshComponent>(Sk->GetAttachParent()); if (!Body || Body->GetBoneIndex(TEXT("pelvis")) == INDEX_NONE) Body = Sk;
	const FTransform T = Body->GetSocketTransform(TEXT("pelvis")); return T.GetLocation() + DsPelvisDown(Body) * 600;
}
static float DsPelvisDelay(const FVector& P, const FVector& Front) { return FMath::Sqrt(FMath::Clamp(float(FVector::Dist(P, Front)) / 100.f - 5.f, 0.f, 4.f)); }

static const TArray<int32>& DsBoneVerts(USkeletalMeshComponent* Sk, FSkeletalMeshLODRenderData& Ld, FSkinWeightVertexBuffer& Wb, FName Bone);

static bool DsPartFrame(USkeletalMeshComponent* Sk, FName Part, const FVector& Hand, FVector& P, FQuat& Q)
{
	if (!Sk || Part.IsNone() || !Sk->GetSkeletalMeshRenderData()) return false; FSkeletalMeshLODRenderData& Ld = Sk->GetSkeletalMeshRenderData()->LODRenderData[0]; FSkinWeightVertexBuffer& Wb = *Sk->GetSkinWeightBuffer(0); const TArray<int32>& O = DsBoneVerts(Sk, Ld, Wb, Part); if (O.Num() < 2) return false;
	static TMap<TPair<const void*, FName>, FIntPoint> Ends; const TPair<const void*, FName> Key(Sk->GetSkeletalMeshAsset(), Part); FIntPoint* E = Ends.Find(Key);
	if (!E) { const FPositionVertexBuffer& Pb = Ld.StaticVertexBuffers.PositionVertexBuffer; FVector3f C(0); for (int32 V : O) C += Pb.VertexPosition(V); C /= O.Num(); int32 A = O[0]; for (int32 V : O) if ((Pb.VertexPosition(V) - C).SizeSquared() > (Pb.VertexPosition(A) - C).SizeSquared()) A = V; int32 B = O[0]; for (int32 V : O) if ((Pb.VertexPosition(V) - Pb.VertexPosition(A)).SizeSquared() > (Pb.VertexPosition(B) - Pb.VertexPosition(A)).SizeSquared()) B = V; E = &Ends.Add(Key, FIntPoint(A, B)); }
	FVector Pa = Sk->GetComponentTransform().TransformPosition(FVector(USkinnedMeshComponent::GetSkinnedVertexPosition(Sk, E->X, Ld, Wb))), Pz = Sk->GetComponentTransform().TransformPosition(FVector(USkinnedMeshComponent::GetSkinnedVertexPosition(Sk, E->Y, Ld, Wb)));
	if (FVector::DistSquared(Pz, Hand) < FVector::DistSquared(Pa, Hand)) Swap(Pa, Pz); const FVector Y = (Pz - Pa).GetSafeNormal(); if (Y.IsNearlyZero()) return false; P = Pa; Q = FRotationMatrix::MakeFromYZ(Y, FMath::Abs(Y.Z) > 0.98 ? FVector::XAxisVector : FVector::UpVector).ToQuat(); return true;
}
  static TMap<FString, float> GFxSize;
static void DsReadEm(const TArray<FString>& W, ADsField::FEm& E)
{
	int32 I = 2; auto F = [&]() { return W.IsValidIndex(I) ? FCString::Atof(*W[I++]) : 0.f; }; auto V = [&](FVector3f& P, FVector3f& Q) { P.X = F(); Q.X = F(); P.Y = F(); Q.Y = F(); P.Z = F(); Q.Z = F(); };
	E.Tex = W[1]; if (E.Tex.StartsWith(TEXT("&"))) { E.bFog = true; E.Tex = E.Tex.Mid(1); } if (E.Tex.StartsWith(TEXT("%"))) { E.bDist = true; E.Tex = E.Tex.Mid(1); }   if (E.Tex.StartsWith(TEXT("@"))) E.Mdl = E.Tex.Mid(1); E.Cols = F(); E.Rows = F(); E.bLit = F() > 0; E.Add = F(); E.bFace = F() > 0; E.N = F(); E.L0 = F(); E.L1 = F(); V(E.A0, E.A1); V(E.V0, E.V1); E.S0 = F(); E.S1 = F(); E.F0 = F(); E.F1 = F(); E.G0 = F(); E.G1 = F(); E.Q0 = F(); E.Q1 = F(); E.Na = F(); E.Nb = F(); E.Soft = F(); E.D0 = F(); E.D1 = F(); E.Drag = FMath::Max(0.05f, F()); E.Msh = F(); E.Far = F(); E.Gap = F();
	const int32 N = F(); for (int32 K = 0; K < N; ++K) { ADsField::FKey Q; Q.T = F(); Q.W = F(); Q.H = F(); Q.Op = F(); Q.Rgb.X = F(); Q.Rgb.Y = F(); Q.Rgb.Z = F(); Q.Move.X = F(); Q.Move.Y = F(); Q.Move.Z = F(); E.K.Add(Q); }
	if (I < W.Num()) { E.bCard = F() > 0; E.bBoth = F() > 0; const int32 B2 = F(); for (int32 K = 0; K < B2; ++K) { const float X = F(), Y = F(); E.By.Add(FVector2f(X, Y)); } }
	if (E.bFog) E.bLit = true;

	if (E.bFog && E.K.Num()) { float M = E.K[0].Op * E.K[0].T + E.K.Last().Op * (1 - E.K.Last().T); for (int32 k = 0; k + 1 < E.K.Num(); ++k) M += (E.K[k].Op + E.K[k + 1].Op) * 0.5f * (E.K[k + 1].T - E.K[k].T); E.Dens = M > 1e-6f ? E.Add / M : 0; }

	{ float Mv = 0; for (const ADsField::FKey& Q : E.K) Mv = FMath::Max(Mv, Q.Move.Size()); if (E.K.Num() >= 3 && Mv < 1.5f && ((E.V0 + E.V1) * 0.5f).Size() * FMath::Max(0.1f, E.L0) > 30) E.Drag = 1e4f; }
}

struct FDsGale { float Rate[3] = { 1, 1, 1 }, A[3][9] = {}, U[3][9] = {}, Top = 0; };
static TArray<FDsGale>& DsGales() { static TArray<FDsGale> All; return All; }
static float GGaleV[3] = { 4, 10, 25 }, GGaleT[9] = { 0, .1f, .2f, .35f, .5f, .65f, .8f, .9f, 1 };
static TArray<TPair<const FDsFxField*, int32>> GWinds;

void ADsField::FEm::Fourth(uint64 Key)
{
	static TMap<uint64, int32> Of; static bool bRead = false;
	if (!bRead)
	{
		bRead = true; TArray<FString> L; const FString File = FPaths::ProjectContentDir() / TEXT("Ds/Data/fxwind.txt"); if (!FParse::Param(FCommandLine::Get(), TEXT("NoWind")) && FPaths::FileExists(File)) FFileHelper::LoadFileToStringArray(L, *File);
		for (const FString& X : L)
		{
			TArray<FString> W; X.ParseIntoArrayWS(W); if (W.Num() < 4) continue;
			if (W[0] == TEXT("S")) for (int32 k = 0; k < 3; ++k) GGaleV[k] = FCString::Atof(*W[1 + k]);
			if (W[0] == TEXT("A")) for (int32 k = 0; k < 8 && k + 1 < W.Num(); ++k) GGaleT[k + 1] = FCString::Atof(*W[1 + k]);
			if (W[0] != TEXT("W") || W.Num() < 2 + 3 * 17) continue;
			FDsGale G; int32 q = 2; for (int32 v = 0; v < 3; ++v) { G.Rate[v] = FMath::Max(1.f, FCString::Atof(*W[q++])); for (int32 k = 1; k < 9; ++k) { G.A[v][k] = FCString::Atof(*W[q++]); G.U[v][k] = FCString::Atof(*W[q++]); G.Top = FMath::Max(G.Top, FMath::Abs(G.A[v][k]) / GGaleV[v]); } }
			Of.Add(FParse::HexNumber64(*W[1]), DsGales().Add(G));
		}
		UE_LOG(LogTemp, Display, TEXT("Ds: %d effect layers go with the wind"), Of.Num());
	}
	if (const int32* G = Of.Find(Key)) Gale = *G;
}

static FVector DsBlow(const FDsGale& G, const FVector& Wd, float T, float* Rate = nullptr)
{
	const float V = float(Wd.Size()); if (V < 0.05f) { if (Rate) *Rate = 1; return FVector::ZeroVector; }
	int32 a = 0, b = 1; float u = 0, m = 1; if (V <= GGaleV[0]) { b = 0; m = V / GGaleV[0]; } else if (V >= GGaleV[2]) { a = b = 2; m = V / GGaleV[2]; } else { a = V < GGaleV[1] ? 0 : 1; b = a + 1; u = (V - GGaleV[a]) / (GGaleV[b] - GGaleV[a]); }
	if (Rate) *Rate = 1 + (FMath::Lerp(G.Rate[a], G.Rate[b], u) - 1) * m; int32 k = 0; while (k < 7 && GGaleT[k + 1] < T) ++k; const float s = FMath::Clamp((T - GGaleT[k]) / FMath::Max(1e-3f, GGaleT[k + 1] - GGaleT[k]), 0.f, 1.f);
	auto At = [&](const float (&Q)[3][9]) { return FMath::Lerp(FMath::Lerp(Q[a][k], Q[a][k + 1], s), FMath::Lerp(Q[b][k], Q[b][k + 1], s), u) * m; }; return Wd * (At(G.A) / V) + FVector(0, 0, At(G.U));
}

static FVector DsWindAt(const FVector& P)
{
	const TPair<const FDsFxField*, int32>* Best = nullptr; double Far = 1e30; for (const auto& X : GWinds) { const FDsFxField::FPlace& B = X.Key->Boxes[X.Value]; const double D = FBox(B.Centre - B.Size * 0.5, B.Centre + B.Size * 0.5).ComputeSquaredDistanceToPoint(P); if (D < Far) { Far = D; Best = &X; } }
	FVector W = FVector::ZeroVector; if (Best) Best->Key->WindAt(P, Best->Value, W); return W * 0.01;
}

static void DsWinds(const FString& Map)
{
	FDsFxField::UnloadAll(); GWinds.Reset(); for (const FDsFxField& F : FDsFxField::All()) if (F.Kind == TEXT("wind")) for (int32 b = 0; b < F.Boxes.Num(); ++b) if (F.Boxes[b].Level.StartsWith(Map) && F.Load()) GWinds.Emplace(&F, b);
	UE_LOG(LogTemp, Display, TEXT("Ds: WIND %s has %d wind fields"), *Map, GWinds.Num());
}

void ADsField::FEm::Shade(const FString& Set, const TArray<FString>& Row)
{
	auto Nr = [](const FString& K) { const FTCHARToUTF8 U(*K); uint64 H = 0xcbf29ce484222325ull; for (int32 i = 0; i < U.Length(); ++i) H = (H ^ uint8(U.Get()[i])) * 0x100000001b3ull; return H; };
	const uint64 Hr = Row.Num() > 46 && Row[0] == TEXT("E") ? Nr(FString::Printf(TEXT("%s|%s|%s|%s|%s,%s,%s,%s,%s,%s|%s,%s,%s"), *Set, *Row[1], *Row[8], *Row[9], *Row[10], *Row[11], *Row[12], *Row[13], *Row[14], *Row[15], *Row[44], *Row[45], *Row[46])) : 0;
	if (Hr && !bFog && Mdl.IsEmpty()) { Second(Hr); Third(Hr); Fourth(Hr); }
	if (!bLit || bDist || !Mdl.IsEmpty()) return;
	static TMap<uint64, FVector2f> Own; static TMap<FString, FVector2f> Pic; static TMap<uint64, float> Slab;
	if (!Own.Num())
	{
		TArray<FString> L; FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/fxlit.txt")));
		for (const FString& X : L) { TArray<FString> W; X.ParseIntoArray(W, TEXT(" ")); if (W.Num() == 3 && W[0] == TEXT("F")) Slab.Add(FParse::HexNumber64(*W[1]), FCString::Atof(*W[2])); if (W.Num() < 4) continue; const FVector2f V(FCString::Atof(*W[2]), FCString::Atof(*W[3])); if (W[0] == TEXT("L")) Own.Add(FParse::HexNumber64(*W[1]), V); else if (W[0] == TEXT("T")) Pic.Add(W[1], V); }
		if (!Own.Num()) Own.Add(0, FVector2f(-0.45f, 1)); UE_LOG(LogTemp, Display, TEXT("Ds: %d layers of smoke, dust and blood know how they take their light, %d pictures, %d layers of fog"), Own.Num(), Pic.Num(), Slab.Num());
	}
	const FVector2f* V = nullptr;
	if (bFog) { if (const float* F = Slab.Find(Hr)) Thick = *F; return; }
	if (Hr) V = Own.Find(Hr);
	else if (!Set.IsEmpty()) V = Own.Find(Nr(Set));
	if (!V) V = Pic.Find(Tex); if (!V) return; Kp = V->X; Tx = int32(V->Y); if (Tx > 3) { bLit = false; Tx = 3; }
}

void ADsField::FEm::Second(uint64 Key)
{
	struct FTwo { FString T; int32 K = 0; float W[10] = {}; }; static TMap<uint64, FTwo> All; static bool bRead = false;
	if (!bRead)
	{
		bRead = true; TArray<FString> L; if (!FParse::Param(FCommandLine::Get(), TEXT("OldOne")) && FPackageName::DoesPackageExist(TEXT("/Game/Ds/fxp/M_fxp_self2"))) FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/fxtwo.txt")));
		for (const FString& X : L) { TArray<FString> W; X.ParseIntoArray(W, TEXT(" ")); if (W.Num() < 14 || W[0] != TEXT("W")) continue; FTwo& T = All.Add(FParse::HexNumber64(*W[1])); T.T = W[2]; T.K = FCString::Atoi(*W[3]); for (int32 k = 0; k < 10; ++k) T.W[k] = FCString::Atof(*W[4 + k]); }
		UE_LOG(LogTemp, Display, TEXT("Ds: %d effect layers join a second picture to their first"), All.Num());
	}
	if (const FTwo* T = All.Find(Key)) { Join = T->K; Tex2 = T->T; FMemory::Memcpy(Win, T->W, sizeof(Win)); }
}

static bool DsKeeps(const FString& Map, const FVector& At)
{
	if (Map == TEXT("Nexus") || Map == TEXT("NexusDeep")) return true;
	static TArray<TPair<FString, FVector4>> K; static bool bRead = false;
	if (!bRead) { bRead = true; TArray<FString> L; FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/lampfall.txt"))); for (const FString& X : L) if (X.StartsWith(TEXT("K "))) { TArray<FString> W; X.ParseIntoArray(W, TEXT(" ")); if (W.Num() > 5) K.Add({ W[1], FVector4(FCString::Atod(*W[2]), FCString::Atod(*W[3]), FCString::Atod(*W[4]), FCString::Atod(*W[5])) }); } }
	for (const auto& Q : K) if (Q.Key == Map && FVector::Dist(At, FVector(Q.Value)) < Q.Value.W && FMath::Abs(At.Z - Q.Value.Z) < 3000) return true;
	return false;
}

struct FDsTurn { int32 Kind = 0, Src = 0, Sign = 1; bool bLocal = false; float Len = 0; FVector3f Fade = FVector3f(0); TArray<FVector3f> A, B; };
static TArray<FDsTurn>& DsTurns() { static TArray<FDsTurn> All; return All; }
void ADsField::FEm::Third(uint64 Key)
{
	static TMap<uint64, int32> Of; static bool bRead = false;
	if (!bRead)
	{
		bRead = true; TArray<FString> L; if (!FParse::Param(FCommandLine::Get(), TEXT("OldTurn"))) FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/fxturn.txt")));
		for (const FString& X : L)
		{
			TArray<FString> W; X.ParseIntoArray(W, TEXT(" ")); if (W.Num() < 11 || W[0] != TEXT("T")) continue; auto G = [&W](int32 k) { return FCString::Atof(*W[k]); };
			FDsTurn T; T.Kind = int32(G(2)); T.Src = int32(G(3)); T.bLocal = G(4) > 0; T.Sign = int32(G(5)); T.Len = G(6); T.Fade = FVector3f(G(7), G(8), G(9)); const int32 Many = int32(G(10));
			for (int32 k = 0; k < Many && 16 + k * 6 < W.Num(); ++k) { const int32 q = 11 + k * 6; T.A.Add(FVector3f(G(q), G(q + 1), G(q + 2))); T.B.Add(FVector3f(G(q + 3), G(q + 4), G(q + 5))); } if (Many > T.A.Num()) continue;
			Of.Add(FParse::HexNumber64(*W[1]), DsTurns().Add(MoveTemp(T)));
		}
		UE_LOG(LogTemp, Display, TEXT("Ds: %d effect layers know how their pictures stand in the world"), Of.Num());
	}
	if (const int32* T = Of.Find(Key)) Turn = *T;
}

static bool DsMoreEm(const TArray<FString>& W, TArray<ADsField::FEm>& Ems)
{
	if (Ems.Num() && W[0] == TEXT("Bo") && W.Num() > 4)
	{
		ADsField::FEm& B = Ems.Last(); B.Lay = 5; B.BoltN = FMath::Min(17, FCString::Atoi(*W[1])); if (B.BoltN < 2) { B.BoltStep = FCString::Atof(*W[2]); B.BoltOff = FCString::Atof(*W[3]); B.BoltBow = FCString::Atof(*W[4]); return true; }
		B.Bolt.Reset(); for (int32 q = 2; q + 2 < W.Num(); q += 3) B.Bolt.Emplace(FCString::Atof(*W[q]), FCString::Atof(*W[q + 1]), FCString::Atof(*W[q + 2])); B.Bolt.SetNum(B.Bolt.Num() / B.BoltN * B.BoltN); if (!B.Bolt.Num()) B.Lay = 0; return true;
	}
	if (!Ems.Num() || W[0].Len() != 1) return false; ADsField::FEm& E = Ems.Last();
	if (W[0] == TEXT("S")) { E.bGround = true; return true; }
	if (W[0] == TEXT("U") && W.Num() > 6) { auto G = [&W](int32 q) { return FCString::Atof(*W[q]); }; E.Ra = FVector3f(G(1), G(2), G(3)); E.Rb = FVector3f(G(4), G(5), G(6)); return true; }
	if (W[0] == TEXT("T") && W.Num() > 2 && W[2].Len() == 1024) { E.MaskUp = FCString::Atof(*W[1]); E.Mask.SetNumUninitialized(512); for (int32 q = 0; q < 512; ++q) E.Mask[q] = uint8(FParse::HexDigit(W[2][q * 2]) * 16 + FParse::HexDigit(W[2][q * 2 + 1])); return true; }
	return false;
}

void ADsField::Init(const FString& Map)
{
	DsWinds(Map);

	bDustOn = !FParse::Param(FCommandLine::Get(), TEXT("OldDust")) && FPaths::FileExists(FPaths::ProjectContentDir() / TEXT("Ds/Data/look_") + Map + TEXT(".txt")) && LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ds/fxp/M_fxp_dust.M_fxp_dust")) != nullptr;
	TArray<FString> L; FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/fxp.txt"))); int32 Base = 0; { TArray<FString> More; if (FFileHelper::LoadFileToStringArray(More, *(FPaths::ProjectContentDir() / TEXT("Ds/Data") / (TEXT("fxp_") + Map + TEXT(".txt"))))) { L.Add(TEXT("@more")); L.Append(More); } } FString Cur; TSet<FString> Fire; TArray<FVector> Flames;
	for (const FString& S : L)
	{
		TArray<FString> W; S.ParseIntoArray(W, TEXT(" ")); if (!W.Num()) continue; int32 I = 2; auto F = [&]() { return W.IsValidIndex(I) ? FCString::Atof(*W[I++]) : 0.f; }; auto V = [&](FVector3f& P, FVector3f& Q) { P.X = F(); Q.X = F(); P.Y = F(); Q.Y = F(); P.Z = F(); Q.Z = F(); };
		if (W[0] == TEXT("C")) Cur = W[1];
		else if (W[0] == TEXT("@more")) Base = Meshes.Num();
		else if (W[0] == TEXT("E"))
		{
			FEm E; DsReadEm(W, E); E.Shade(Cur, W); if (E.Msh >= 0) E.Msh += Base;
			if (E.Tex.StartsWith(TEXT("fire"))) Fire.Add(Cur); Conf.FindOrAdd(Cur).Add(Ems.Add(E));
		}
		else if (W[0] == TEXT("St") && Ems.Num()) Ems.Last().Stride = F();
		else if (W[0] == TEXT("Vs") && Ems.Num()) { FEm& E = Ems.Last(); E.Vs.X = F(); E.Vs.Y = F(); E.Vs.Z = F(); E.bStays = true; }
		else if (W[0] == TEXT("Ag") && Ems.Num()) { FEm& E = Ems.Last(); const int32 Na = F(); for (int32 q = 0; q < Na; ++q) { const float X = F(), Y = F(); E.Ages.Add(FVector2f(X, Y)); } }
		else if ((W[0] == TEXT("Ao") || W[0] == TEXT("Aw")) && Ems.Num()) { TArray<FVector2f>& Q = W[0] == TEXT("Ao") ? Ems.Last().Ao : Ems.Last().Aw; const int32 Na = F(); for (int32 q = 0; q < Na; ++q) { const float X = F(), Y = F(); Q.Add(FVector2f(X, Y)); } }
		else if (W[0] == TEXT("Sw") && Ems.Num()) { FEm& E = Ems.Last(); E.SweepH = F(); const int32 Ns = F(); float Top = 0; for (int32 q = 0; q < Ns; ++q) { const float Sa = F(), Sb = F(), Sc = F(), Sd = F(); E.Sweep.Add(FVector4f(Sa, Sb, Sc, Sd)); Top = FMath::Max(Top, Sb); } E.SweepK = Top / FMath::Max(1e-3f, E.Sweep[0].Y); for (FVector4f& Q : E.Sweep) Q.Y /= Top; E.N = FMath::Min(2500, FMath::RoundToInt(E.N * E.SweepK)); }
		else if (W[0] == TEXT("Z")) Ems.Last().Axis = FCString::Atoi(*W[1]);
		else if (DsMoreEm(W, Ems)) {}
		else if (W[0] == TEXT("R") && W.Num() > 24)
		{

			FRain R; R.Part = W[1]; R.Kind = F(); R.E.Tex = W[3]; I = 4; R.E.Cols = F(); R.E.Rows = F(); R.E.bLit = F() > 0; R.E.Add = F(); R.N = F(); R.Rate = F(); R.E.L0 = F(); R.E.L1 = F(); R.D0 = F(); R.D1 = F(); R.Hx = F(); R.Hy = F(); R.Fall = F(); R.O0 = F(); R.O1 = F(); R.E.Na = F(); R.E.Nb = F(); R.E.Soft = F(); R.E.S0 = F(); R.E.S1 = F();
			const int32 Nk = F(); for (int32 K = 0; K < Nk; ++K) { FKey Q; Q.T = F(); Q.W = F(); Q.H = F(); Q.Op = F(); Q.Rgb.X = F(); Q.Rgb.Y = F(); Q.Rgb.Z = F(); Q.Move = FVector3f::ZeroVector; R.E.K.Add(Q); } if (R.E.K.Num() && R.N > 0) { int32 Nth = 0; for (const FRain& X : Rains) if (X.Part == R.Part && X.E.Tex == R.E.Tex) ++Nth; R.E.Shade(FString::Printf(TEXT("R|%s|%s|%d"), *R.Part, *R.E.Tex, Nth), W); R.P.SetNum(R.N); Rains.Add(MoveTemp(R)); }
		}
		else if (W[0] == TEXT("M")) { I = 1; TArray<FVector3f> Q; while (I + 2 < W.Num()) { const float X = F(), Y = F(), Z = F(); Q.Add(FVector3f(X, Y, Z)); } Meshes.Add(Q); }
		else if (W[0] == TEXT("D"))
		{

			FEm E; E.Tex = W[1]; E.bDust = true; E.bLit = true; E.N = F(); const float Sz = F(); FKey Q; Q.T = 0; Q.W = Q.H = Sz; Q.Rgb.X = F(); Q.Rgb.Y = F(); Q.Rgb.Z = F(); Q.Op = F(); Q.Move = FVector3f::ZeroVector; E.Far = F(); E.A1.X = F(); E.A1.Y = F(); E.A1.Z = F(); E.A0 = -E.A1; E.L0 = E.L1 = 5; E.D0 = 75; E.D1 = 100; E.K.Add(Q); E.Shade(FString(), W); Conf.FindOrAdd(Cur).Add(Ems.Add(E));
		}
		else if (W[0] == TEXT("O") && W[2] == Map) { I = 3; FGate Da; Da.Name = W[1]; auto G = [&]() { const float X = F(), Y = F(), Z = F(); return FVector(X, Y, Z); }; Da.At = G(); Da.Front = G(); Da.W = F(); Da.H = F(); Da.Cd = F(); Da.Col = G(); Da.Range = F(); Da.LampZ = F(); Gates.Add(Da); }
		else if (W[0] == TEXT("P") && W[1] == Map)
		{
			I = 3; FSpot P; auto G = [&]() { const float X = F(), Y = F(), Z = F(); return FVector(X, Y, Z); }; P.At = G(); P.X = G(); P.Y = G(); P.Z = G(); P.Seed = Spots.Num() * 7919 + 13; P.bKeep = DsKeeps(Map, P.At); if (UDsParts* Pa = GetWorld()->GetSubsystem<UDsParts>()) Pa->RoomsOfFx(W[2], P.At, P.Rooms);
			if (Fire.Contains(W[2])) Flames.Add(P.At);
			if (const TArray<int32>* C = Conf.Find(W[2])) for (int32 E : *C) { P.Em = E; P.Reach = FMath::Max(Ems[E].A0.GetAbsMax(), Ems[E].A1.GetAbsMax()) * 1.5f + 200; if (Ems[E].Msh >= 0) P.Reach += Ems[E].Far; for (const FKey& Q : Ems[E].K) P.Reach = FMath::Max(P.Reach, Q.Move.Size() + Q.W); P.Wind = FVector::ZeroVector; P.bBlow = !P.bKeep || Fire.Contains(W[2]); if (Ems[E].Gale >= 0 && P.bBlow) { const FVector3f Lo = (Ems[E].A0 + Ems[E].A1) * 0.5f; P.Wind = DsWindAt(P.At + P.X * Lo.X + P.Y * Lo.Y + P.Z * Lo.Z); P.bWide = (Ems[E].A1 - Ems[E].A0).GetAbsMax() > 600; P.Reach += DsGales()[Ems[E].Gale].Top * (P.Wind.Size() + (P.bWide ? 5 : 0)); } P.Seed += 101; Spots.Add(P); }
		}
	}
	LoadPlay(); LoadLate(Map);
	{

		TArray<FString> Ed; FFileHelper::LoadFileToStringArray(Ed, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/fx_edits.txt"))); TSet<int32> Done; GFxSize.Reset();
		for (const FString& S : Ed)
		{
			TArray<FString> W; S.ParseIntoArrayWS(W); if (W.Num() < 9) continue; float V[8]; for (int k = 0; k < 8; ++k) V[k] = FCString::Atof(*W[k + 1]);
			if (V[0] != 1) GFxSize.Add(W[0], V[0]);
			TArray<FString> Keys; if (const FKit* K = Kits.Find(W[0])) { for (const auto& X : K->Fx) Keys.Add(X.Key); } else Keys.Add(TEXT("g:") + W[0]);
			for (const FString& Ky : Keys) if (const TArray<int32>* C = Conf.Find(Ky)) for (int32 Ei : *C) if (Ems.IsValidIndex(Ei) && !Done.Contains(Ei))
			{
				Done.Add(Ei); FEm& E = Ems[Ei];
				for (FKey& Q : E.K) { Q.Rgb.X *= V[1] * V[4]; Q.Rgb.Y *= V[2] * V[4]; Q.Rgb.Z *= V[3] * V[4]; Q.Op *= V[5]; }
				E.N = FMath::Max(0, FMath::RoundToInt(E.N * V[6])); E.Rate *= V[6]; E.PerM *= V[6]; for (FVector2f& Bn : E.Born) Bn.Y *= V[6];
				E.L0 *= V[7]; E.L1 *= V[7];
			}
		}
		if (Ed.Num()) UE_LOG(LogTemp, Display, TEXT("Ds: %d effects edited in the editor (Data/fx_edits.txt), %d parts changed"), Ed.Num(), Done.Num());
	}

	int32 Gone = 0; for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It) if (const UMaterialInterface* M = It->GetStaticMeshComponent()->GetMaterial(0)) if (M->GetName().StartsWith(TEXT("M_flame")))
		for (const FVector& F : Flames) if (FVector::Dist2D(F, It->GetActorLocation()) < 120 && FMath::Abs(F.Z - It->GetActorLocation().Z) < 220) { It->SetActorHiddenInGame(true); ++Gone; break; }
	UE_LOG(LogTemp, Display, TEXT("Ds: effect layers %d of %d kinds, stand-in flames removed %d"), Spots.Num(), Ems.Num(), Gone);
}

int32 ADsField::Gate(const FVector& Near, float W) const
{
	int32 Best = -1; double Far = 1500; for (int32 i = 0; i < Gates.Num(); ++i) { const double Q = FVector::Dist(Gates[i].At, Near); if (Q < Far) { Far = Q; Best = i; } } return Best;
}

FVector ADsField::Day(const FVector& O, int32 Nq)
{
	const FIntVector Cell(FMath::FloorToInt(O.X / 200), FMath::FloorToInt(O.Y / 200), FMath::FloorToInt(O.Z / 200)); if (const FVector* V = Days.Find(Cell)) return *V;
	const ADsLook* Lk = ADsLook::Get(GetWorld()); if (!Lk) return FVector(0); int32 See = 0; FCollisionQueryParams Qp(NAME_None, false); for (const auto& F : ADsFighter::All()) if (F.IsValid()) Qp.AddIgnoredActor(F.Get());
	for (int32 q = 0; q < Nq; ++q) { const float Zq = (q + 0.5f) / Nq, Rq = FMath::Sqrt(1 - Zq * Zq), Aq = q * 2.39996f; if (!GetWorld()->LineTraceTestByChannel(O, O + FVector(Rq * FMath::Cos(Aq), Rq * FMath::Sin(Aq), Zq) * 15000, ECC_Visibility, Qp)) ++See; }
	return Days.Add(Cell, Lk->SkyAt(O) * FMath::Min(1.0, 4.0 * See / Nq));
}

int32 ADsField::Open(int32 G)
{
	if (!Gates.IsValidIndex(G)) return -1; const int32 Nr = Doors.Add(Gates[G]); FSpot P; { const ADsLook* Lk = ADsLook::Get(GetWorld()); P.bPlain = !Lk || Lk->PartFog(Gates[G].At) <= 0; } P.At = Gates[G].At; P.Y = Gates[G].Front; P.Z = FVector::UpVector; P.X = FVector::CrossProduct(P.Z, P.Y) * -1; P.Seed = Nr * 7919 + 77; P.Door = Nr;

	FVector Lt[2] = { FVector(0), FVector(0) };
	if (const ADsLook* Lk = P.bPlain || !bDustOn ? ADsLook::Get(GetWorld()) : nullptr) for (int32 s = 0; s < 2; ++s)
	{
		const FVector O = P.At + P.Y * (s ? 350 : -350) + FVector(0, 0, FMath::Min(Gates[G].H * 0.5f, 400.f)); int32 See = 0; const int32 Nq = 128; FCollisionQueryParams Qp(SCENE_QUERY_STAT(DsDoorSky), false);
		for (int32 q = 0; q < Nq; ++q) { const float Zq = (q + 0.5f) / Nq, Rq = FMath::Sqrt(1 - Zq * Zq), Aq = q * 2.39996f; if (!GetWorld()->LineTraceTestByChannel(O, O + FVector(Rq * FMath::Cos(Aq), Rq * FMath::Sin(Aq), Zq) * 15000, ECC_Visibility, Qp)) ++See; }
		Lt[s] = Lk->SkyAt(O) * FMath::Min(1.0, 4.0 * See / Nq);   UE_LOG(LogTemp, Display, TEXT("Ds: fog door %s %s sees %d of %d of the sky"), *Gates[G].Name, s ? TEXT("front") : TEXT("back"), See, Nq);
	}
	if (const TArray<int32>* C = Conf.Find(Gates[G].Name)) for (int32 E : *C) { P.Em = E; P.Amb = Ems[E].bBoth || !Ems[E].By.Num() ? (Lt[0] + Lt[1]) / 2 : Lt[Ems[E].By.Last().X > 0]; P.Reach = FMath::Max(Gates[G].W, Gates[G].H) + 300; P.Seed += 101; Spots.Add(P); }
	return Nr;
}

static FORCEINLINE float DsSheet(float F) { const float R = FMath::RoundToFloat(F), E = FMath::Max(R, 1.f) * 0.001f; return FMath::Abs(F - R) < E ? R + E : F; }

static FORCEINLINE float Rnd(uint32& S) { S ^= S << 13; S ^= S >> 17; S ^= S << 5; return (S & 0xFFFFFF) / float(0x1000000); }

static FVector DsFieldGo(const TArray<TPair<float, FVector>>& K, double T) { if (!K.Num()) return FVector::ZeroVector; if (T <= K[0].Key) return K[0].Value; for (int32 k = 0; k + 1 < K.Num(); ++k) if (T < K[k + 1].Key) return FMath::Lerp(K[k].Value, K[k + 1].Value, (T - K[k].Key) / FMath::Max(0.001f, K[k + 1].Key - K[k].Key)); return K.Last().Value; }
static float DsFieldAt(const TArray<FVector2f>& K, double T) { if (!K.Num()) return 1; if (T <= K[0].X) return K[0].Y; for (int32 k = 0; k + 1 < K.Num(); ++k) if (T < K[k + 1].X) return FMath::Lerp(K[k].Y, K[k + 1].Y, float(T - K[k].X) / FMath::Max(0.001f, K[k + 1].X - K[k].X)); return K.Last().Y; }

static FQuat DsFieldEye(const UWorld* W, const FVector& At, const FQuat& Else) { const APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr; if (!PC || !PC->PlayerCameraManager) return Else; const FVector D = (PC->PlayerCameraManager->GetCameraLocation() - At).GetSafeNormal(); return D.IsNearlyZero() ? Else : FRotationMatrix::MakeFromYZ(D, FMath::Abs(D.Z) > 0.95 ? FVector::XAxisVector : FVector::ZAxisVector).ToQuat(); }

const TArray<int32>* ADsField::Masked(USkeletalMeshComponent* Sk, int32 Em)
{
	const TPair<const void*, int32> Key(Sk->GetSkeletalMeshAsset(), Em); if (const TArray<int32>* Had = MaskV.Find(Key)) return Had;
	TArray<int32>& R = MaskV.Add(Key); const FEm& E = Ems[Em]; FStaticMeshVertexBuffer& Vb = Sk->GetSkeletalMeshRenderData()->LODRenderData[0].StaticVertexBuffers.StaticMeshVertexBuffer; const int32 Nv = Vb.GetNumVertices();
	const bool bRead = Vb.GetTexCoordData() != nullptr && Vb.GetTangentData() != nullptr && Vb.GetNumTexCoords() > 0;
	for (int32 v = 0; bRead && v < Nv; ++v)
	{
		const FVector2f Uv = Vb.GetVertexUV(v, 0); const int32 x = FMath::Clamp(int32(FMath::Frac(Uv.X) * 64), 0, 63), y = FMath::Clamp(int32(FMath::Frac(Uv.Y) * 64), 0, 63), b = y * 64 + x;
		if (!(E.Mask[b >> 3] & (0x80 >> (b & 7)))) continue; if (E.MaskUp > -1 && Vb.VertexTangentZ(v).Z <= E.MaskUp) continue; R.Add(v);
	}
	UE_LOG(LogTemp, Display, TEXT("Ds: births by mask on %s: %d of %d corners"), *Sk->GetSkeletalMeshAsset()->GetName(), R.Num(), Nv); if (!R.Num()) for (int32 v = 0; v < Nv; ++v) R.Add(v);
	return &R;
}

int32 ADsField::Num(const FSpot& S, const FEm& E) const { if (S.Live) if (const FLive* L = Lives.Find(S.Live)) if (L->bStaged) return FMath::Min(60000, FMath::CeilToInt32(E.N * L->StageN * L->StageL)); return E.In ? FMath::Clamp(S.SkTop, 1, FMath::Max(1, E.N)) : E.N; }

float ADsField::Down(const FVector& P, float Up, float Dn, const FCollisionQueryParams& Q) const
{
	float Z = -1e9f; for (const ECollisionChannel Ch : { ECC_Visibility, ECC_Pawn }) { FHitResult H; if (!GetWorld()->LineTraceSingleByChannel(H, P + FVector(0, 0, Up), P - FVector(0, 0, Dn), Ch, Q) || H.bStartPenetrating) continue; Z = Z < -1e8f ? float(H.ImpactPoint.Z) : FMath::Min(Z, float(H.ImpactPoint.Z)); } return Z;
}

void ADsField::Ground(const FLive& L)
{
	FCollisionQueryParams Q(NAME_None, false); for (const auto& Fi : ADsFighter::All()) if (Fi.IsValid()) Q.AddIgnoredActor(Fi.Get());
	TArray<float>& G = *L.Gnd; G.Reserve(289); while (G.Num() < 289 && GndLeft-- > 0) { const int32 k = G.Num(); G.Add(Down(L.At + FVector((k % 17 - 8) * 40, (k / 17 - 8) * 40, 0), 300, 325, Q)); }
}

float ADsField::GroundAt(const FLive& L, const FVector& P)
{
	const TArray<float>& G = *L.Gnd; const double X = (P.X - L.At.X) / 40 + 8, Y = (P.Y - L.At.Y) / 40 + 8; const int32 Ix = FMath::FloorToInt32(X), Iy = FMath::FloorToInt32(Y); const float U = float(X - Ix), V = float(Y - Iy); float Z = 0, Sum = 0, Lo = 1e9f, Hi = -1e9f, Near = -1e9f, Most = -1;
	for (int32 k = 0; k < 4; ++k) { const int32 Cx = Ix + (k & 1), Cy = Iy + (k >> 1); if (Cx < 0 || Cy < 0 || Cx > 16 || Cy > 16 || Cy * 17 + Cx >= G.Num()) continue; const float H = G[Cy * 17 + Cx], Wt = ((k & 1) ? U : 1 - U) * ((k >> 1) ? V : 1 - V) + 1e-4f; if (Wt > Most) { Most = Wt; Near = H; } if (H < -1e8f) continue; Z += H * Wt; Sum += Wt; Lo = FMath::Min(Lo, H); Hi = FMath::Max(Hi, H); }
	return Near < -1e8f || Sum <= 0.25f ? -1e9f : Hi - Lo > 60 ? Near : Z / Sum;
}

void ADsField::Slope(const FLive& L)
{
	const FVector At = L.At; const FIntPoint C(FMath::FloorToInt32(At.X / 40), FMath::FloorToInt32(At.Y / 40)); int32 Left = 220; FCollisionQueryParams Q(NAME_None, false); bool bAsked = false;
	for (int32 R = 0; R <= 15 && Left > 0; ++R) for (int32 y = -R; y <= R && Left > 0; ++y) for (int32 x = -R; x <= R; x += (FMath::Abs(y) == R || R == 0) ? 1 : 2 * R)
	{
		if (x * x + y * y > 230) continue; const FIntPoint K(C.X + x, C.Y + y); const FVector2f* Had = Slopes.Find(K); if (Had && (Had->X > -1e8f || FMath::Abs(Had->Y - float(At.Z)) < 100)) continue;
		if (!bAsked) { bAsked = true; for (const auto& Fi : ADsFighter::All()) if (Fi.IsValid()) Q.AddIgnoredActor(Fi.Get()); }
		const FVector P((K.X + 0.5) * 40, (K.Y + 0.5) * 40, At.Z); Slopes.Add(K, FVector2f(Down(P, 250, 450, Q), float(At.Z))); if (--Left <= 0) break;
	}
}

float ADsField::SlopeAt(const FVector& P) const
{
	const double X = P.X / 40 - 0.5, Y = P.Y / 40 - 0.5; const int32 Ix = FMath::FloorToInt32(X), Iy = FMath::FloorToInt32(Y); const float U = float(X - Ix), V = float(Y - Iy); float Z = 0, Sum = 0, Lo = 1e9f, Hi = -1e9f;
	for (int32 k = 0; k < 4; ++k) if (const FVector2f* H = Slopes.Find(FIntPoint(Ix + (k & 1), Iy + (k >> 1)))) if (H->X > -1e8f) { const float Wt = ((k & 1) ? U : 1 - U) * ((k >> 1) ? V : 1 - V) + 1e-4f; Z += H->X * Wt; Sum += Wt; Lo = FMath::Min(Lo, H->X); Hi = FMath::Max(Hi, H->X); }
	if (Sum <= 0.25f) return -1e9f; if (Hi - Lo > 90) { const FVector2f* H = Slopes.Find(FIntPoint(FMath::FloorToInt32(P.X / 40), FMath::FloorToInt32(P.Y / 40))); return H ? H->X : -1e9f; } return Z / Sum;
}

void ADsField::Below(FLive& L) const
{
	FHitResult H; FCollisionQueryParams Q(NAME_None, false); for (const auto& Fi : ADsFighter::All()) if (Fi.IsValid()) Q.AddIgnoredActor(Fi.Get());
	if (GetWorld()->LineTraceSingleByChannel(H, L.Past.Last().P + FVector(0, 0, 60), L.Past.Last().P - FVector(0, 0, 1500), ECC_Visibility, Q)) L.Floor = H.ImpactPoint.Z;
}

static const TArray<float>& DsCornerArea(const USkeletalMesh* Sm, const FSkeletalMeshLODRenderData& Ld)
{
	static TMap<TWeakObjectPtr<const USkeletalMesh>, TArray<float>> Had; const TWeakObjectPtr<const USkeletalMesh> Key(Sm); const int32 Nv = int32(Ld.GetNumVertices()); if (const TArray<float>* Hv = Had.Find(Key)) if (!Hv->Num() || Hv->Num() == Nv) return *Hv;
	TArray<float>& R = Had.FindOrAdd(Key); R.Reset(); const FRawStaticIndexBuffer16or32Interface* Ix = Ld.MultiSizeIndexContainer.IsIndexBufferValid() ? Ld.MultiSizeIndexContainer.GetIndexBuffer() : nullptr; const FPositionVertexBuffer& Pb = Ld.StaticVertexBuffers.PositionVertexBuffer; const int32 Ni = Ix ? Ix->Num() : 0;
	if (Ni < 3 || Nv < 3 || int32(Pb.GetNumVertices()) < Nv || !Pb.GetVertexData()) { UE_LOG(LogTemp, Warning, TEXT("Ds: the surface of %s cannot be read: births by number"), Sm ? *Sm->GetName() : TEXT("?")); return R; }
	R.Init(0.f, Nv); for (int32 t = 0; t + 2 < Ni; t += 3) { const int32 a = int32(Ix->Get(t)), b = int32(Ix->Get(t + 1)), c = int32(Ix->Get(t + 2)); if (a >= Nv || b >= Nv || c >= Nv) continue; const FVector3f Pa = Pb.VertexPosition(a); const float Q = FVector3f::CrossProduct(Pb.VertexPosition(b) - Pa, Pb.VertexPosition(c) - Pa).Size(); R[a] += Q; R[b] += Q; R[c] += Q; }
	double Sum = 0; for (float& Vr : R) { Sum += Vr; Vr = float(Sum); } if (Sum <= 0) R.Reset(); return R;
}

struct FDsMark { FString Nm; float Live = 1; TArray<FVector4f> P; };
static TArray<FDsMark> GDsMarks;

static const TArray<int32>& DsMarkCorners(const USkeletalMesh* Sm, const FSkeletalMeshLODRenderData& Ld, int32 Mark)
{
	static TMap<TPair<TWeakObjectPtr<const USkeletalMesh>, int32>, TArray<int32>> Had; const TPair<TWeakObjectPtr<const USkeletalMesh>, int32> Key(Sm, Mark); if (const TArray<int32>* Hv = Had.Find(Key)) return *Hv;
	TArray<int32>& R = Had.Add(Key); const FPositionVertexBuffer& Pb = Ld.StaticVertexBuffers.PositionVertexBuffer; const int32 Nv = int32(Pb.GetNumVertices()); const TArray<FVector4f>& Pl = GDsMarks[Mark].P; if (Nv < 1 || !Pb.GetVertexData()) return R;
	auto Cell = [](const FVector3f& Vp) { return FIntVector(FMath::FloorToInt(Vp.X / 5), FMath::FloorToInt(Vp.Y / 5), FMath::FloorToInt(Vp.Z / 5)); }; TMap<FIntVector, TArray<int32>> Grid; for (int32 v = 0; v < Nv; ++v) Grid.FindOrAdd(Cell(Pb.VertexPosition(v))).Add(v);
	int32 Got = 0; double Off = 0; R.Init(-1, Pl.Num());
	for (int32 q = 0; q < Pl.Num(); ++q)
	{
		const FVector3f To(Pl[q].X, Pl[q].Y, Pl[q].Z); const FIntVector Ce = Cell(To); float Best = 25;
		for (int32 k = 0; k < 27; ++k) if (const TArray<int32>* Gr = Grid.Find(Ce + FIntVector(k % 3 - 1, k / 3 % 3 - 1, k / 9 - 1))) for (int32 v : *Gr) { const float Dq = FVector3f::DistSquared(Pb.VertexPosition(v), To); if (Dq < Best) { Best = Dq; R[q] = v; } }
		if (R[q] >= 0) { ++Got; Off += FMath::Sqrt(Best); }
	}
	UE_LOG(LogTemp, Display, TEXT("Ds: places painted for %s on %s: %d of %d found, %.2f cm off on the average, %.1f %% of the births live"), *GDsMarks[Mark].Nm, Sm ? *Sm->GetName() : TEXT("?"), Got, Pl.Num(), Got ? Off / Got : 0.0, GDsMarks[Mark].Live * 100); return R;
}

static FVector3f DsSkinNormal(const USkeletalMeshComponent* Sk, const FSkeletalMeshLODRenderData& Ld, const FSkinWeightVertexBuffer& Wb, int32 Vx)
{
	int32 Se = 0, Vi = 0; Ld.GetSectionFromVertexIndex(Vx, Se, Vi); if (!Ld.RenderSections.IsValidIndex(Se) || !Sk->GetSkeletalMeshAsset() || uint32(Vx) >= Ld.StaticVertexBuffers.StaticMeshVertexBuffer.GetNumVertices()) return FVector3f(0, 0, 1); const FSkelMeshRenderSection& Sc = Ld.RenderSections[Se];
	const USkinnedMeshComponent* Lead = Sk->LeaderPoseComponent.Get(); const TArray<FTransform>& Cs = (Lead ? Lead : static_cast<const USkinnedMeshComponent*>(Sk))->GetComponentSpaceTransforms(); const TArray<FMatrix44f>& Rb = Sk->GetSkeletalMeshAsset()->GetRefBasesInvMatrix(); const TArray<int32>& Lm = Sk->GetLeaderBoneMap();
	const FVector4f Nz = Ld.StaticVertexBuffers.StaticMeshVertexBuffer.VertexTangentZ(Vx); const FVector3f Nr(Nz.X, Nz.Y, Nz.Z); FVector3f O(0, 0, 0);
	for (uint32 k = 0; k < Wb.GetMaxBoneInfluences(); ++k)
	{
		const float We = float(Wb.GetBoneWeight(Vx, k)) / 65535.f; if (We <= 0) continue; const int32 Bm = Wb.GetBoneIndex(Vx, k); if (!Sc.BoneMap.IsValidIndex(Bm)) continue; const int32 Mb = Sc.BoneMap[Bm], Bn = Lead ? (Lm.IsValidIndex(Mb) ? Lm[Mb] : INDEX_NONE) : Mb;
		if (Rb.IsValidIndex(Mb) && Cs.IsValidIndex(Bn)) O += FVector3f(FMatrix44f(Rb[Mb] * FMatrix44f(Cs[Bn].ToMatrixWithScale())).TransformVector(Nr)) * We;
	}
	return O.GetSafeNormal(1e-6f, FVector3f(0, 0, 1));
}

static FVector3f DsNoise(const FVector3f& P, uint32 Kind)
{
	const FVector3f F0(FMath::FloorToFloat(P.X), FMath::FloorToFloat(P.Y), FMath::FloorToFloat(P.Z)), F = P - F0, W = F * F * (FVector3f(3) - F * 2); const int32 X = int32(F0.X), Y = int32(F0.Y), Z = int32(F0.Z); FVector3f R(0);
	for (int32 k = 0; k < 8; ++k)
	{
		uint32 H = uint32(X + (k & 1)) * 73856093u ^ uint32(Y + (k >> 1 & 1)) * 19349663u ^ uint32(Z + (k >> 2)) * 83492791u ^ Kind; H ^= H >> 15; H *= 0x2c1b3c6du; H ^= H >> 12; H *= 0x297a2d39u; H ^= H >> 15; uint32 H2 = H * 2654435761u; H2 ^= H2 >> 13; uint32 H3 = H2 * 2246822519u; H3 ^= H3 >> 14;
		R += FVector3f(float(H >> 8), float(H2 >> 8), float(H3 >> 8)) * ((k & 1 ? W.X : 1 - W.X) * (k & 2 ? W.Y : 1 - W.Y) * (k & 4 ? W.Z : 1 - W.Z) / 8388608.f);
	}
	return R - FVector3f(1);
}
static FVector3f DsFlowAt(const float* Q, const FVector& At, double T)
{
	const FVector3d P(At.X / 100, At.Z / 100, At.Y / 100); const FVector3f A = DsNoise(FVector3f(FVector3d(P.X, Q[1] * (P.Y - Q[2] * T), P.Z) * Q[0]), 11u) * Q[3]; const FVector3f M = DsNoise(FVector3f(FVector3d(P.X - A.X, Q[1] * (P.Y - Q[5] * T - A.Y), P.Z - A.Z) * Q[4]), 97u);
	const float Sp = FMath::Pow(M.GetAbsMax(), Q[9]); const FVector3f D = FVector3f(-M.Y * M.X, M.X * M.X + M.Z * M.Z, -M.Y * M.Z).GetSafeNormal(1e-7f, FVector3f(0, 1, 0)); return FVector3f(Q[6] * D.X, Q[8] * D.Z, Q[7] * D.Y) * Sp + FVector3f(0, 0, Q[10]);
}

int32 ADsField::Sized(int32 Em, const USkeletalMeshComponent* Sk)
{
	if (!Ems.IsValidIndex(Em) || Ems[Em].PerA <= 0 || !Ems[Em].bSkin || !Sk || !Sk->GetSkeletalMeshAsset() || !Sk->GetSkeletalMeshRenderData()) return Em; const TPair<int32, TWeakObjectPtr<const USkeletalMesh>> Key(Em, Sk->GetSkeletalMeshAsset()); if (const int32* Had = SizedEms.Find(Key)) return *Had;
	const TArray<float>& Ar = DsCornerArea(Sk->GetSkeletalMeshAsset(), Sk->GetSkeletalMeshRenderData()->LODRenderData[0]); if (!Ar.Num()) return Em; FEm X = Ems[Em]; const float M2 = Ar.Last() / 60000.f; X.Rate = FMath::Min(X.PerA * M2, X.CapA); const float Longest = X.bFlow ? 0.8f : X.L1; X.N = FMath::Clamp(FMath::CeilToInt32(X.Rate * Longest) + 2, 2, X.bFlow ? 40000 : FMath::Max(2, X.MostA));
	const int32 Ix = Ems.Add(MoveTemp(X)); SizedEms.Add(Key, Ix); UE_LOG(LogTemp, Display, TEXT("Ds: %s on %s, %.2f m2: %.1f births a second, %d places"), *Ems[Ix].Tex, *Sk->GetSkeletalMeshAsset()->GetName(), M2, Ems[Ix].Rate, Ems[Ix].N); return Ix;
}

static TAutoConsoleVariable<int32> CvFlowList(TEXT("ds.FlowList"), 1, TEXT("1 = only the living specks of the wisps are worked out, 0 = every place"));
void ADsField::SkinSpots(FSpot& S, const FEm& E)
{
	const int32 N = E.N;
	if (E.bSkin && S.Live) if (const FLive* Lv = Lives.Find(S.Live)) if (USkeletalMeshComponent* Sk = Lv->Skin.Get()) if (Sk->GetSkeletalMeshAsset() && Sk->GetSkeletalMeshRenderData())
	{
		FSkeletalMeshLODRenderData& Ld = Sk->GetSkeletalMeshRenderData()->LODRenderData[0]; FSkinWeightVertexBuffer& Wb = *Sk->GetSkinWeightBuffer(0); const int32 Nv = Ld.GetNumVertices(); const double Age = Now - Lv->Start;
		if (S.SkK.Num() != N) { S.SkK.Init(-1, N); S.SkV.Init(-1, N); S.SkP.Init(FVector3f(0, 0, -1e6f), N); S.SkN.Init(FVector3f(0, 0, 0), N); S.SkD.Init(0.f, N); S.SkS.Init(1.f, N); S.SkW.Init(FNear(), N); S.SkA.Reset(); S.SkT = 0; }
		const FVector FrontAt = E.bPelvis ? DsPelvisFront(Sk) : FVector::ZeroVector; const FWay* Wn = E.bPelvis && Ways.IsValidIndex(E.Way) && Ways[E.Way].At.Num() == Ways[E.Way].K && Ways[E.Way].K > 0 ? &Ways[E.Way] : nullptr; const FVector Hip = E.bPelvis ? Sk->GetSocketLocation(TEXT("pelvis")) : FVector::ZeroVector;
		const TArray<float>* Area = Nv > 0 && !E.bByNr ? &DsCornerArea(Sk->GetSkeletalMeshAsset(), Ld) : nullptr; if (Area && Area->Num() != Nv) Area = nullptr; const TArray<int32>* Paint = Nv > 0 && GDsMarks.IsValidIndex(E.Mark) ? &DsMarkCorners(Sk->GetSkeletalMeshAsset(), Ld, E.Mark) : nullptr;

		auto Lift = [&](int32 I) { if (!E.bNor || S.SkP[I].Z < -1e5f || S.SkV[I] < 0) return; const FVector3f Nw(Sk->GetComponentTransform().TransformVectorNoScale(FVector(DsSkinNormal(Sk, Ld, Wb, S.SkV[I])))); const float Of = FMath::Lerp(E.NorS.X, E.NorS.Y, FMath::Pow(FMath::FRand(), E.NorP)); if (E.bHome) { S.SkN[I] = Nw * Of + FVector3f(FMath::FRandRange(E.A0.X, E.A1.X), FMath::FRandRange(E.A0.Y, E.A1.Y), FMath::FRandRange(E.A0.Z, E.A1.Z)); return; } S.SkP[I] += Nw * (Of * Lv->Size); S.SkN[I] = Nw * FMath::FRandRange(E.NorR.X, E.NorR.Y); };
		if (E.In)
		{

			if (S.SkB.Num() != N) { S.SkB.Init(-1e6f, N); S.SkNo = 0; S.SkTop = 0; }
			const FTransform Ct = Sk->GetComponentTransform(); const int64 Wished = int64(FMath::Max(0.0, Lv->Stop >= 0 ? FMath::Min(Age, Lv->Stop) : Age) * E.Rate);
			auto LifeOf = [&](int32 I) { uint32 H = (S.Seed ^ (I * 7001u + S.SkK[I] * 911u)) | 1; for (int32 k = 0; k < 3; ++k) Rnd(H); return E.Lasts(Rnd(H)); };
			TArray<int32, TInlineAllocator<256>> Room; for (int32 I = 0; I < S.SkTop; ++I) { if (S.SkK[I] >= 0 && Age >= S.SkB[I] + LifeOf(I)) { S.SkK[I] = -1; S.SkP[I].Z = -1e6f; } if (S.SkK[I] < 0) Room.Add(I); }
			while (S.SkTop > 0 && S.SkK[S.SkTop - 1] < 0) --S.SkTop; int32 Rn = 0; auto Place = [&]() -> int32 { while (Rn < Room.Num()) { const int32 q = Room[Rn++]; if (q < S.SkTop) return q; } return S.SkTop < N ? S.SkTop++ : -1; };
			S.SkNo = FMath::Max(S.SkNo, int64((Age - E.L1) * E.Rate)); const int64 To = FMath::Min(Wished, S.SkNo + 12000);
			if (Nv > 0 && Wb.GetNumVertices() > 0 && Sk->IsVisible()) for (; S.SkNo < To; ++S.SkNo)
			{
				const double Tb = (S.SkNo + 0.5) / E.Rate, Fr = E.InR.X + E.InR.Y * Tb; const int32 Vx = Area ? FMath::Clamp(int32(Algo::UpperBound(*Area, FMath::FRand() * Area->Last())), 0, Nv - 1) : FMath::RandRange(0, Nv - 1);
				const FVector At = Ct.TransformPosition(FVector(USkinnedMeshComponent::GetSkinnedVertexPosition(Sk, Vx, Ld, Wb))); const double Far = FVector::Dist(At, Lv->At), X = FMath::FRand() * Far; if (X < Fr + E.InE.X || X > Fr + E.InE.Y || (E.In == 2 && E.InR.Y < 0 && Far > Fr - 0.2 * E.InR.Y)) continue;
				const int32 I = Place(); if (I < 0) continue; S.SkK[I] = int32(S.SkNo & 0x7fffffff); S.SkB[I] = float(Tb); S.SkV[I] = Vx; S.SkS[I] = 1; S.SkP[I] = FVector3f((E.In == 2 ? At : Lv->At + (At - Lv->At) * (X / FMath::Max(1.0, Far))) - S.At); S.SkD[I] = E.InR.Y != 0 ? float((Far - E.InR.X) / E.InR.Y) : 0.f; if (E.bFlat) S.SkN[I] = FVector3f(Ct.TransformVectorNoScale(FVector(DsSkinNormal(Sk, Ld, Wb, Vx))));
			}
			else S.SkNo = To;
			if (E.In == 2 && Nv > 0 && S.SkTop > 0) ParallelFor(FMath::DivideAndRoundUp(S.SkTop, 128), [&](int32 Pn) { for (int32 I = Pn * 128; I < FMath::Min(S.SkTop, (Pn + 1) * 128); ++I) if (S.SkK[I] >= 0 && S.SkV[I] >= 0 && S.SkV[I] < Nv) { S.SkP[I] = FVector3f(Ct.TransformPosition(FVector(USkinnedMeshComponent::GetSkinnedVertexPosition(Sk, S.SkV[I], Ld, Wb))) - S.At); if (E.bFlat) S.SkN[I] = FVector3f(Ct.TransformVectorNoScale(FVector(DsSkinNormal(Sk, Ld, Wb, S.SkV[I])))); } });
			return;
		}
		TArray<int32> Goes; const float Gone = S.FlowAt >= 0 ? float(FMath::Clamp(Now - S.FlowAt, 0.0, 0.1)) : 0.f; S.FlowAt = Now;
		TArray<int32> Walk; const bool bWalk = CvFlowList.GetValueOnGameThread() > 0 && E.bFlow && !E.In && !E.bChild && E.Rate > 0 && E.PerM <= 0 && !Lv->bStaged && !Paint && Area && Lv->SkBone.IsNone() && !E.Mask.Num() && !E.bPelvis && !E.Edge();
		if (bWalk != S.bSkA) { S.bSkA = bWalk; S.SkA.Reset(); S.SkT = 0; if (bWalk) for (int32& Q : S.SkK) Q = -1; }
		if (bWalk)
		{
			TRACE_CPUPROFILER_EVENT_SCOPE(DsWispList);
			const double Rt = E.Rate * Lv->StageN; const int32 T1 = FMath::FloorToInt32((Lv->Stop >= 0 ? FMath::Min(Age, Lv->Stop) : Age) * Rt) + 1; int32 Kept = 0;
			for (int32 I : S.SkA) if (S.SkK[I] >= T1 - N && Age - S.SkK[I] / Rt < S.SkD[I]) { S.SkA[Kept++] = I; Goes.Add(I); }
			S.SkA.SetNum(Kept, EAllowShrinking::No); for (int32 Kn = FMath::Max3(S.SkT, T1 - N, T1 - FMath::CeilToInt32(0.2 * Rt) - 2); Kn < T1; ++Kn) if (Kn >= 0) Walk.Add(Kn % N);
			S.SkT = T1;
		}
		if (bWalk && Nv > 0 && Wb.GetNumVertices() > 0 && Sk->IsVisible())
		{
			TRACE_CPUPROFILER_EVENT_SCOPE(DsWispBorn);
			const FTransform Ct = Sk->GetComponentTransform(); const uint32 Sd = S.Seed ^ 0x9E3779B9u; const float Most = Area->Last();
			ParallelFor(FMath::DivideAndRoundUp(Walk.Num(), 48), [&](int32 Pn)
			{
				for (int32 w = Pn * 48; w < FMath::Min(Walk.Num(), (Pn + 1) * 48); ++w)
				{
					const int32 I = Walk[w]; int32 K; double Bt; float Lf; S.SkP[I].Z = -1e6f; S.SkD[I] = 0; if (!Birth(S, E, *Lv, I, K, Bt, Lf) || Bt > Age) continue; S.SkK[I] = K; if (Age - Bt > 0.2) continue;
					uint32 Hv = (Sd + uint32(K) * 2654435761u) | 1; Rnd(Hv); Rnd(Hv); const int32 Vx = FMath::Clamp(int32(Algo::UpperBound(*Area, Rnd(Hv) * Most)), 0, Nv - 1); S.SkV[I] = Vx;
					S.SkP[I] = FVector3f(Ct.TransformPosition(FVector(USkinnedMeshComponent::GetSkinnedVertexPosition(Sk, Vx, Ld, Wb))) - S.At);
					if (E.bNor && !E.bHome) S.SkP[I] += FVector3f(Ct.TransformVectorNoScale(FVector(DsSkinNormal(Sk, Ld, Wb, Vx)))) * (FMath::Lerp(E.NorS.X, E.NorS.Y, FMath::Pow(Rnd(Hv), E.NorP)) * Lv->Size);
					const FVector3f Vf = DsFlowAt(E.Fl, S.At + FVector(S.SkP[I]), Now); S.SkN[I] = Vf * (100 * E.Fl[11]); S.SkD[I] = Vf.Size() * E.Fl[12];
				}
			}, Walk.Num() < 96 ? EParallelForFlags::ForceSingleThread : EParallelForFlags::None);
			const double Rt = E.Rate * Lv->StageN; for (int32 I : Walk) if (S.SkP[I].Z > -1e5f && Age - S.SkK[I] / Rt < S.SkD[I]) S.SkA.Add(I);
		}
		else if (!bWalk && Nv > 0 && Wb.GetNumVertices() > 0) for (int32 Wi = 0; Wi < N; ++Wi)
		{
			const int32 I = Wi; int32 K; double Bt; float Lf; if (!Birth(S, E, *Lv, I, K, Bt, Lf) || Bt > Age) continue;

			if (E.bPelvis && S.SkK[I] == K && S.SkV[I] >= 0 && S.SkV[I] < Nv) { if (Age - Bt < S.SkD[I] + E.PelLag) { const FVector Wp = Sk->GetComponentTransform().TransformPosition(FVector(USkinnedMeshComponent::GetSkinnedVertexPosition(Sk, S.SkV[I], Ld, Wb))); S.SkP[I] = FVector3f(Wp - S.At); S.SkD[I] = DsPelvisDelay(Wp, FrontAt);   if (Wn && Age - Bt > S.SkD[I] + E.PelLag - 0.1) NearWays(*Wn, FVector3f(Wp - Hip), S.SkW[I]); } continue; }
			if (S.SkK[I] == K && E.bFlow) { if (Age - Bt < S.SkD[I]) Goes.Add(I); continue; }
			if (S.SkK[I] == K) { if (E.bFlat && !E.bStay && S.SkV[I] >= 0 && S.SkV[I] < Nv && S.SkP[I].Z > -1e5f) S.SkN[I] = FVector3f(Sk->GetComponentTransform().TransformVectorNoScale(FVector(DsSkinNormal(Sk, Ld, Wb, S.SkV[I])))); if ((E.bNor ? !E.bStay : !E.Edge()) && S.SkV[I] >= 0 && S.SkV[I] < Nv && S.SkP[I].Z > -1e5f) S.SkP[I] = FVector3f(Sk->GetComponentTransform().TransformPosition(FVector(USkinnedMeshComponent::GetSkinnedVertexPosition(Sk, S.SkV[I], Ld, Wb))) - S.At); continue; }
			S.SkK[I] = K; S.SkV[I] = -1; S.SkP[I] = FVector3f(0, 0, -1e6f); if (E.bFlow) S.SkD[I] = 0; if (Age - Bt > (E.bPelvis ? 1.5 : 0.2)) continue;

			if (!Sk->IsVisible()) continue;

			const TArray<int32>* Only = Lv->SkBone.IsNone() ? (E.Mask.Num() ? Masked(Sk, S.Em) : nullptr) : &DsBoneVerts(Sk, Ld, Wb, Lv->SkBone); if (Only && !Only->Num()) continue;

			if (Paint) { if (!Paint->Num() || FMath::FRand() >= GDsMarks[E.Mark].Live) continue; const int32 Pk = FMath::RandRange(0, Paint->Num() - 1), Pv = (*Paint)[Pk]; if (Pv < 0 || Pv >= Nv) continue; S.SkS[I] = GDsMarks[E.Mark].P[Pk].W; S.SkP[I] = FVector3f(Sk->GetComponentTransform().TransformPosition(FVector(USkinnedMeshComponent::GetSkinnedVertexPosition(Sk, Pv, Ld, Wb))) - S.At); S.SkV[I] = Pv; Lift(I); continue; }

			auto Draw = [&]() -> int32
			{
				if (!Area) return Only ? (*Only)[FMath::RandRange(0, Only->Num() - 1)] : FMath::RandRange(0, Nv - 1);
				if (!Only) return FMath::Clamp(int32(Algo::UpperBound(*Area, FMath::FRand() * Area->Last())), 0, Nv - 1);
				float Sm = 0; int32 Bv = (*Only)[FMath::RandRange(0, Only->Num() - 1)]; for (int32 q = 0; q < 12; ++q) { const int32 Cv = (*Only)[FMath::RandRange(0, Only->Num() - 1)]; if (Cv < 0 || Cv >= Nv) continue; const float Aw = (*Area)[Cv] - (Cv > 0 ? (*Area)[Cv - 1] : 0.f); Sm += Aw; if (Sm > 0 && FMath::FRand() * Sm < Aw) Bv = Cv; } return Bv;
			};
			for (int32 Try = 0; Try < (E.Edge() ? 8 : 1); ++Try) { const int32 Vx = Draw(); const FVector At = Sk->GetComponentTransform().TransformPosition(FVector(USkinnedMeshComponent::GetSkinnedVertexPosition(Sk, Vx, Ld, Wb))); if (E.Edge() && FMath::Abs(FVector::Dist(At, Lv->At) - (E.R0 + E.Rv * Age)) > FMath::Max(8.f, FMath::Abs(E.Rv) * 0.1f)) continue; S.SkP[I] = FVector3f(At - S.At); S.SkV[I] = Vx; if (E.bPelvis) { S.SkD[I] = DsPelvisDelay(At, FrontAt); if (Wn) NearWays(*Wn, FVector3f(At - Hip), S.SkW[I]); } Lift(I); break; }
			if (E.bFlow && S.SkP[I].Z > -1e5f) { const FVector3f Vf = DsFlowAt(E.Fl, S.At + FVector(S.SkP[I]), Now); S.SkN[I] = Vf * (100 * E.Fl[11]); S.SkD[I] = Vf.Size() * E.Fl[12]; }
		}
		TRACE_CPUPROFILER_EVENT_SCOPE(DsWispMove);
		if (Goes.Num() && Gone > 0) ParallelFor(FMath::DivideAndRoundUp(Goes.Num(), 64), [&](int32 Pn) { for (int32 k = Pn * 64; k < FMath::Min(Goes.Num(), (Pn + 1) * 64); ++k) { const int32 I = Goes[k]; S.SkN[I] = DsFlowAt(E.Fl, S.At + FVector(S.SkP[I]), Now) * (100 * E.Fl[11]); S.SkP[I] += S.SkN[I] * (Gone * Lv->Size); } });
	}
}

void ADsField::DustFor(FSpot& S, const FEm& E)
{
	const ADsLook* Lk = ADsLook::Get(GetWorld()); if (!Lk) return; FLive* L = S.Live ? Lives.Find(S.Live) : nullptr; TSharedPtr<FDsDust>& Du = L ? L->Dust : S.Dust; FBox& Bx = L ? L->DustBox : S.DustBox; FVector From = S.At + FVector(0, 0, 30);
	if (!Du.IsValid()) Du = MakeShared<FDsDust>(); if (E.bFog && !Du->bFog) { Du->bFog = true; Du->N.Reset(); }
	if (E.bDust) {   const APlayerController* PC = GetWorld()->GetFirstPlayerController(); if (PC && PC->PlayerCameraManager) From = PC->PlayerCameraManager->GetCameraLocation(); const double G = 200; const FVector M(FMath::GridSnap(From.X, G), FMath::GridSnap(From.Y, G), FMath::GridSnap(From.Z, G)); Bx = FBox(M - FVector(FMath::Min(E.Far, 800.f) * 0.6), M + FVector(FMath::Min(E.Far, 800.f) * 0.6)); }
	else if (L && L->bOn && FVector::DistSquared(S.At, L->DustAt) > FMath::Square(150.0)) { L->DustAt = S.At; Bx = FBox(ForceInit); }
	if (!Bx.IsValid) Bx = FBox(S.At - FVector(40, 40, 0), S.At + FVector(40, 40, 80));
	if (!Du->N.Num() || (DustLeft > 0 && !(Du->Box.ExpandBy(30).IsInsideOrOn(Bx.Min) && Du->Box.ExpandBy(30).IsInsideOrOn(Bx.Max)))) { --DustLeft; Lk->DustMake(Bx.ExpandBy(Bx.GetSize() * 0.15 + FVector(15)), From, *Du); }
	if (Now - Du->Told > 0.066) { Du->Told = Now; Lk->DustNow(*Du); }
	if (L) S.Dust = Du;
}

void ADsField::DustSeen(FSpot& S, const FBox3f& Bs)
{
	if (!Bs.IsValid || Ems[S.Em].bDust) return; const FBox W(S.At + FVector(Bs.Min), S.At + FVector(Bs.Max)); if (FLive* L = S.Live ? Lives.Find(S.Live) : nullptr) L->DustBox += W; else S.DustBox += W;
}

bool ADsField::Ready(FSpot& S)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(DsFieldReady);
	const FEm& E = Ems[S.Em]; UDsQuads* M = S.C.Get();
	{ static const bool bNoDist = FParse::Param(FCommandLine::Get(), TEXT("NoDist")); if (bNoDist && E.bDist) return false; }
	{ static TArray<FString> Skip; static bool bRead = false; if (!bRead) { bRead = true; FString V; if (FParse::Value(FCommandLine::Get(), TEXT("FxSkip="), V)) V.ParseIntoArray(Skip, TEXT(","), true); } for (const FString& K : Skip) if (E.Tex.Contains(K)) return false; }
	if (!M)
	{
		M = NewObject<UDsQuads>(this); M->SetupAttachment(RootComponent); S.C = M;
		const bool b2 = E.Two() && !S.bKeep; UMaterialInterface* Mt = b2 ? LoadObject<UMaterialInterface>(nullptr, E.bDist ? TEXT("/Game/Ds/fxp/M_fxp_distort2.M_fxp_distort2") : Dusty(S, E) ? TEXT("/Game/Ds/fxp/M_fxp_dust2.M_fxp_dust2") : E.bLit ? TEXT("/Game/Ds/fxp/M_fxp_lit2.M_fxp_lit2") : TEXT("/Game/Ds/fxp/M_fxp_self2.M_fxp_self2"))
			: LoadObject<UMaterialInterface>(nullptr, E.bDist ? TEXT("/Game/Ds/fxp/M_fxp_distort.M_fxp_distort") : Dusty(S, E) ? TEXT("/Game/Ds/fxp/M_fxp_dust.M_fxp_dust") : E.bLit ? TEXT("/Game/Ds/fxp/M_fxp_lit.M_fxp_lit") : TEXT("/Game/Ds/fxp/M_fxp_self.M_fxp_self")); UTexture2D* T = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Ds/fxp/T_%s.T_%s"), *E.Tex, *E.Tex));
		if (!Mt || !T) UE_LOG(LogTemp, Warning, TEXT("Ds: effect picture %s is missing"), *E.Tex);
		if (Mt) { UMaterialInstanceDynamic* D2 = UMaterialInstanceDynamic::Create(Mt, M); if (T) D2->SetTextureParameterValue(TEXT("Tex"), T); D2->SetVectorParameterValue(TEXT("Grid"), FLinearColor(E.Cols, E.Rows, E.Na, E.Nb)); float Sf = E.Soft > 0 ? E.Soft : 2; if (E.bFog && Dusty(S, E)) {   float Dg = 0; for (const FKey& Q : E.K) Dg = FMath::Max(Dg, FMath::Sqrt(Q.W * Q.W + Q.H * Q.H)); Sf = FMath::Clamp(E.Thick > 0 ? E.Thick * 100 : -E.Thick * Dg, 10.f, 1000.f); } D2->SetScalarParameterValue(TEXT("Soft"), Sf);
			if (b2) { if (UTexture2D* T2 = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Ds/fxp/T_%s.T_%s"), *E.Tex2, *E.Tex2))) D2->SetTextureParameterValue(TEXT("Tex2"), T2); else UE_LOG(LogTemp, Warning, TEXT("Ds: effect picture %s is missing"), *E.Tex2); D2->SetVectorParameterValue(TEXT("Two"), FLinearColor(E.Win[0], E.Win[1], E.Join, E.Win[8] != 0 || E.Win[9] != 0)); D2->SetVectorParameterValue(TEXT("Org"), FLinearColor(E.Win[2], E.Win[3], E.Win[8], E.Win[9])); }
			if (S.Door >= 0 || S.Live) D2->SetVectorParameterValue(TEXT("Amb"), FLinearColor(S.Amb)); M->SetMaterial(0, D2); }
		M->RegisterComponent(); M->SetWorldTransform(FTransform(S.At));
	}
	if (E.bDist) if (UMaterialInstanceDynamic* Dm = Cast<UMaterialInstanceDynamic>(M->GetMaterial(0))) { const ADsLook* Lk = ADsLook::Get(GetWorld()); Dm->SetScalarParameterValue(TEXT("Bend"), (Lk && Lk->Try.Contains(TEXT("bend"))) ? Lk->Try[TEXT("bend")] : 1.f); }
	if (Dusty(S, E)) DustFor(S, E); SkinSpots(S, E); return true;
}

float GDsFlame[8] = { 0.3f, 0.3f, 0.25f, 0.9f, 0.7f, 1.15f, 1.7f, 1.f };
struct FDsBladeFire { FString Kit, Nm; int32 K = 0, M = 0; float Loop = 1; TArray<float> Life; TArray<int16> P; TArray<uint8> Wh; TArray<uint16> Op; };
static const TArray<FDsBladeFire>& DsBladeFires()
{
	static TArray<FDsBladeFire> All; static bool bRead = false; if (bRead) return All; bRead = true; TArray<uint8> B; if (!FFileHelper::LoadFileToArray(B, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/bladefire.bin")), FILEREAD_Silent) || B.Num() < 8 || FMemory::Memcmp(B.GetData(), "DSBF", 4) != 0) return All;
	int64 O = 4; bool bOk = true; auto Get = [&](void* To, int64 N) { if (N < 0 || O + N > B.Num()) { bOk = false; return; } FMemory::Memcpy(To, B.GetData() + O, N); O += N; }; auto Word = [&]() { uint8 N = 0; Get(&N, 1); ANSICHAR X[256] = {}; if (bOk) Get(X, N); return FString(ANSI_TO_TCHAR(X)); };
	uint32 Nb = 0; Get(&Nb, 4); for (uint32 b = 0; b < Nb && bOk; ++b)
	{
		FDsBladeFire F; F.Kit = Word(); F.Nm = Word(); Get(&F.K, 4); Get(&F.M, 4); Get(&F.Loop, 4); if (!bOk || F.K < 1 || F.M < 2 || int64(F.K) * F.M * 10 > B.Num()) { bOk = false; break; } const int32 N = F.K * F.M;
		F.Life.SetNumUninitialized(F.K); Get(F.Life.GetData(), int64(F.K) * 4); F.P.SetNumUninitialized(N * 3); Get(F.P.GetData(), int64(N) * 6); F.Wh.SetNumUninitialized(N * 2); Get(F.Wh.GetData(), int64(N) * 2); F.Op.SetNumUninitialized(N); Get(F.Op.GetData(), int64(N) * 2); if (bOk) All.Add(MoveTemp(F));
	}
	if (!bOk) { All.Reset(); UE_LOG(LogTemp, Warning, TEXT("Ds: bladefire.bin is not whole")); } return All;
}

struct FDsKnot { FDsCorner C; FVector P = FVector::ZeroVector; double Bt = 0; float U = 0, Half = 0; bool bOn = false; };
static void DsBand(const TArray<FDsKnot>& Knots, FDsCorner* Va, int32 Np, double Gap, const FVector& At, const FVector& Eye, const ADsField::FEm* Still, uint32 Seed, float Sheet)
{
	const int32 N = Knots.Num(); for (int32 I = 0; I < N; ++I) FMemory::Memzero(Va + I * 4, 4 * sizeof(FDsCorner));
	TArray<int32> L; TArray<FVector> Side;
	for (int32 p = 0; p < Np; ++p)
	{
		L.Reset(); for (int32 I = p; I < N; I += Np) if (Knots[I].bOn) L.Add(I); if (L.Num() < 2) continue;
		L.Sort([&Knots](int32 A, int32 B) { return Knots[A].Bt > Knots[B].Bt; }); const int32 M = L.Num(); Side.SetNumUninitialized(M);
		float Fr = Sheet; if (Still) { uint32 H = (Seed ^ (p * 747796405u + 0x5BD1E995u)) | 1; for (int32 k = 0; k < 3; ++k) Rnd(H); Fr = FMath::FloorToFloat(Still->First(Rnd(H))) + 0.01f; }
		for (int32 k = 0; k < M; ++k)
		{
			const FVector Way = Knots[L[FMath::Max(0, k - 1)]].P - Knots[L[FMath::Min(M - 1, k + 1)]].P, S = FVector::CrossProduct((At + Knots[L[k]].P - Eye).GetSafeNormal(), Way).GetSafeNormal(); Side[k] = S.IsNearlyZero() && k ? Side[k - 1] : S; if (k && (Side[k] | Side[k - 1]) < 0) Side[k] = -Side[k];
		}
		for (int32 k = 0; k + 1 < M; ++k)
		{
			const FDsKnot &A = Knots[L[k]], &B = Knots[L[k + 1]]; if (A.Bt - B.Bt > Gap || FVector::DistSquared(A.P, B.P) < 0.0001) continue; FDsCorner* const V = Va + L[k] * 4; const float Fl = FMath::FloorToFloat(FMath::Min(A.U, B.U) + 1e-3f);
			for (int32 c = 0; c < 4; ++c) { const bool r = c == 1 || c == 2, d = c >= 2; const FDsKnot& Q = r ? B : A; V[c] = Q.C; V[c].P = FVector3f(Q.P + Side[r ? k + 1 : k] * (d ? -Q.Half : Q.Half)); V[c].A = FVector2f(FMath::Max(0.f, Q.U - Fl), d ? 1.f : 0.f); V[c].B = A.C.B; if (Fr >= 0) V[c].B.X = Fr; }
		}
	}
}

#if !UE_BUILD_SHIPPING
static std::atomic<uint64> GFillT[16384], GFillN[16384]; static uint64 GFillFrom = 0;
#endif
void ADsField::Fill(const FSpot& S, const FVector& Eye, const FRotationMatrix& View, FSheet& Sh) const
{
#if !UE_BUILD_SHIPPING
	struct FFillT { int32 Em; uint64 C0; ~FFillT() { if (Em >= 0 && Em < 16384) { GFillT[Em] += FPlatformTime::Cycles64() - C0; ++GFillN[Em]; } } } FillT{ S.Em, FPlatformTime::Cycles64() };
#endif
	const FEm& E = Ems[S.Em]; const bool bFew = S.bSkA && E.bFlow; const int32 N = bFew ? S.SkA.Num() : Num(S, E); const FDsDust* const Du = Dusty(S, E) && S.Dust.IsValid() && S.Dust->N.Num() ? S.Dust.Get() : nullptr; const float Kn = E.Kn(), Bu = E.Bulge();

	const bool bStrip = E.Lay == 4 && !bFew; TArray<FDsKnot> Knots; if (bStrip) Knots.SetNum(N);
	const int32 Sub = E.Lay == 5 ? (E.BoltStep > 0 ? 10 : E.BoltN - 1) : Du && !E.bFog && E.Lay != 3 && E.Lay != 4 && E.Tx < 2 && FMath::Abs(E.Kp) > 0.4f ? 4 : 1, Cn = Sub * 4; Sh.N = N * Sub; Sh.V.SetNumUninitialized(N * Cn, EAllowShrinking::No); FDsCorner* const Va = Sh.V.GetData();
	const FVector VR = View.GetUnitAxis(EAxis::Y), VU = View.GetUnitAxis(EAxis::Z); std::atomic<int32> Seen{0}; const bool bOld = E.bFog || S.Door >= 0 || !bDustOn || S.bKeep;
	const FDsTurn* const Tr = E.Turn >= 0 && !S.bKeep && E.Lay != 4 ? &DsTurns()[E.Turn] : nullptr; const bool bFlies = Tr && Tr->Src == 1;
	const FDsGale* const Ga = E.Gale >= 0 && S.bBlow && S.Door < 0 && !E.bCard && GWinds.Num() ? &DsGales()[E.Gale] : nullptr; const FVector Wd0 = !Ga ? FVector::ZeroVector : S.Live ? DsWindAt(S.At) : S.Wind;
	const FLive* const Lv0 = S.Live ? Lives.Find(S.Live) : nullptr; const FDsBladeFire* const Bf = Lv0 && DsBladeFires().IsValidIndex(E.Fire) ? &DsBladeFires()[E.Fire] : nullptr;
	FBlow Bw0; const FBlow* Blow = nullptr; if (Lv0 && (E.Sweep.Num() || Bf)) { const double Ag = Now - Lv0->Start, Lm = FMath::Max(0.05, double(E.L1) * 1.1); Bw0.T0 = FMath::Max(0.0, Ag - Lm); Bw0.Dt = FMath::Max(1e-5, (Ag - Bw0.T0) / 32); for (int32 k = 0; k < 33; ++k) Bw0.V[k] = Blown(*Lv0, Bw0.T0 + k * Bw0.Dt); Blow = &Bw0; }
	const bool bFireTx = E.Tex.StartsWith(TEXT("fire"));
	auto Tie = [&](int32 I, const FDsCorner& C, const FVector& W, float T, float Wd, float Ht, double Bt)
	{
		FDsKnot& Q = Knots[I]; Q.C = C; Q.P = W; Q.Bt = Bt; Q.U = E.Strip.X * T + E.Strip.Y; Q.Half = Wd * 0.5f;
		if (E.Strip.Z != 0 && Lv0) { Q.U += E.Strip.Z * float(Where(*Lv0, Bt, -1).D / 100); Q.Half = FMath::Lerp(Wd, Ht, 1 - FMath::Square(1 - FMath::Clamp(Q.U, 0.f, 1.f))) * 0.5f; }
		Q.bOn = true;
	};
	const int32 Lump = 256; ParallelFor(FMath::DivideAndRoundUp(N, Lump), [&](int32 Part) { int32 Mine = 0; for (int32 Nj = Part * Lump; Nj < FMath::Min(N, (Part + 1) * Lump); ++Nj)
	{
		const int32 I = bFew ? S.SkA[Nj] : Nj; FDsCorner* const V4 = Va + (int64(Nj) - I) * Cn;
		FMemory::Memzero(V4 + I * Cn, Cn * sizeof(FDsCorner));
		int32 Kb = 0, Kw = -1, Bi = 0; float Loose = 1; double Bt = 0; FQuat Qorg = FQuat::Identity; FVector Porg = FVector::ZeroVector; float Life = 1, T = 0; uint32 H; const FLive* const Lv = Lv0;
		if (Lv && E.Lay == 3)
		{

			const double Age = Now - Lv->Start, La = E.L1, T0 = double(I) / N, T1 = double(I + 1) / N; if (Age - T0 * La <= 0) continue; const FVector P0 = Where(*Lv, FMath::Max(0.0, Age - T0 * La), -1).P, P1 = Where(*Lv, FMath::Max(0.0, Age - T1 * La), -1).P; if (FVector::DistSquared(P0, P1) < 0.01) continue;
			auto Key = [&E](float At) { int32 k = 0; while (k + 2 < E.K.Num() && E.K[k + 1].T < At) ++k; const FKey& Ka = E.K[k]; const FKey& Kb2 = E.K[FMath::Min(k + 1, E.K.Num() - 1)]; const float V = Kb2.T > Ka.T ? FMath::Clamp((At - Ka.T) / (Kb2.T - Ka.T), 0.f, 1.f) : 0; return FVector2D(FMath::Lerp(Ka.W, Kb2.W, V), FMath::Lerp(Ka.Op, Kb2.Op, V)); };
			const FVector2D K0 = Key(float(T0)), K1 = Key(float(T1)); const FVector Way = (P0 - P1).GetSafeNormal(); FVector3f Col = E.K[0].Rgb; float Dim = Sh.Fade; if (Du) { FDsDust::FHere He; Du->At(P0, He); Col *= FDsDust::On(He, FVector3f((Eye - P0).GetSafeNormal()), Kn) * FDsDust::Up; } else if (E.bLit) Dim *= Lit; else { Col *= Self; const float Mx = Col.GetMax(); if (Mx > Cap) Col *= Cap / Mx; }
			const FVector S0 = FVector::CrossProduct((P0 - Eye).GetSafeNormal(), Way).GetSafeNormal() * K0.X * 0.5 * Lv->Size * Lv->Wide, S1 = FVector::CrossProduct((P1 - Eye).GetSafeNormal(), Way).GetSafeNormal() * K1.X * 0.5 * Lv->Size * Lv->Wide;
			for (int32 c = 0; c < 4; ++c) { const int32 q = I * 4 + c; const bool r = c == 1 || c == 2, d = c >= 2; V4[q].P = FVector3f((r ? P1 : P0) - S.At + (d ? -1.0 : 1.0) * (r ? S1 : S0)); V4[q].A = FVector2f((r ? T1 : T0) * La * 0.5 * E.Cols, d); V4[q].B = FVector2f(0, E.Add); V4[q].C2 = FVector2f(Col.X, Col.Y); V4[q].D = FVector2f(Col.Z, (r ? K1.Y : K0.Y) * Dim); }
			++Mine; continue;
		}
		if (E.Lay == 5)
		{
			if (!Lv) continue; const double Ag = Now - Lv->Start; FVector Kn5[17], Sd5[17]; float Fl5[17]; double U1 = 1; uint32 Hb = 1;
			if (E.BoltStep > 0)
			{
				const double Dn = Where(*Lv, Ag, -1).D; const int32 J = FMath::FloorToInt32(Dn / E.BoltStep) - I; if (J < 0) continue; const double Da = J * double(E.BoltStep); Life = E.L1; T = float((Ag - (J ? Where(*Lv, -1, Da).T : 0.0)) / Life); U1 = FMath::Min(1.0, (Dn - Da) / E.BoltStep); if (T < 0 || T >= 1 || U1 < 0.02) continue;
				uint32 Hs = (S.Seed * 747796405u + 977u) | 1; Hb = (uint32(J) * 2654435761u ^ S.Seed * 40503u) | 1; for (int32 k = 0; k < 3; ++k) { Rnd(Hs); Rnd(Hb); } FVector Ua, Ub; (Where(*Lv, -1, Da + E.BoltStep * U1).P - Where(*Lv, -1, Da).P).GetSafeNormal().FindBestAxisVectors(Ua, Ub);
				const double Ao = Rnd(Hs) * UE_TWO_PI, Ab = Rnd(Hb) * UE_TWO_PI; const FVector Off = (Ua * FMath::Cos(Ao) + Ub * FMath::Sin(Ao)) * E.BoltOff, Bend = (Ua * FMath::Cos(Ab) + Ub * FMath::Sin(Ab)) * (E.BoltBow * Rnd(Hb));
				for (int32 k = 0; k <= Sub; ++k) { const double Fk = U1 * k / Sub; Kn5[k] = Where(*Lv, -1, Da + Fk * E.BoltStep).P - S.At + (Off + Bend * (4 * Fk * (1 - Fk))) * Lv->Size; }
			}
			else
			{
				if (!Birth(S, E, *Lv, I, Kb, Bt, Life, Blow)) continue; T = float((Ag - Bt) / Life); if (T < 0 || T >= 1) continue; Hb = (S.Seed ^ (I * 40503u + Kb * 2246822519u)) | 1; for (int32 k = 0; k < 3; ++k) Rnd(Hb);
				const FPast Wh = Where(*Lv, Bt, -1); const int32 Sp = FMath::Min(int32(Rnd(Hb) * (E.Bolt.Num() / E.BoltN)), E.Bolt.Num() / E.BoltN - 1) * E.BoltN; for (int32 k = 0; k <= Sub; ++k) Kn5[k] = Wh.P - S.At + Wh.Q.RotateVector(S.Off + FVector(E.Bolt[Sp + k]) * Lv->Size);
			}
			int32 K = 0; while (K + 1 < E.K.Num() && E.K[K + 1].T < T) ++K; const FKey& Pk = E.K[K]; const FKey& Qk = E.K[FMath::Min(K + 1, E.K.Num() - 1)]; const float Uk = Qk.T > Pk.T ? FMath::Clamp((T - Pk.T) / (Qk.T - Pk.T), 0.f, 1.f) : 0;
			FVector3f Col = FMath::Lerp(Pk.Rgb, Qk.Rgb, Uk); float Dim = FMath::Lerp(Pk.Op, Qk.Op, Uk) * Sh.Fade; if (E.bLit) Dim *= Lit; else { Col *= Self; const float Mx = Col.GetMax(); if (Mx > Cap) Col *= Cap / Mx; }
			const int32 Cells = FMath::Max(1, E.Cols * E.Rows); const float Half = FMath::Lerp(Pk.W, Qk.W, Uk) * 0.5f * Lv->Size * Lv->Wide, Cell = FMath::Fmod(FMath::FloorToFloat(Rnd(Hb) * Cells + E.F0 * T * Life), float(Cells));
			for (int32 k = 0; k <= Sub; ++k) { const FVector Wy = Kn5[FMath::Min(Sub, k + 1)] - Kn5[FMath::Max(0, k - 1)], Sc = FVector::CrossProduct((S.At + Kn5[k] - Eye).GetSafeNormal(), Wy.GetSafeNormal()), Sx = Sc.GetSafeNormal(); Fl5[k] = FMath::SmoothStep(0.06f, 0.35f, float(Sc.Size())); Sd5[k] = Sx.IsNearlyZero() && k ? Sd5[k - 1] : Sx; if (k && (Sd5[k] | Sd5[k - 1]) < 0) Sd5[k] = -Sd5[k]; }
			for (int32 k = 0; k < Sub; ++k) for (int32 c = 0; c < 4; ++c) { FDsCorner& Vc = V4[I * Cn + k * 4 + c]; const bool r = c == 1 || c == 2, d = c >= 2; const int32 j = r ? k + 1 : k; Vc.P = FVector3f(Kn5[j] + Sd5[j] * (d ? -Half : Half)); Vc.A = FVector2f(float(U1 * j / Sub), d); Vc.B = FVector2f(Cell + 0.01f, E.Add); Vc.C2 = FVector2f(Col.X, Col.Y); Vc.D = FVector2f(Col.Z, Dim * Fl5[j]); }
			++Mine; continue;
		}
		if (Lv) { if (!Birth(S, E, *Lv, I, Kb, Bt, Life, Blow)) continue; if (E.bFlow) { if (!S.SkD.IsValidIndex(I) || S.SkK[I] != Kb || S.SkD[I] <= 0) continue; Life = S.SkD[I]; } const double Bn = Bt; if (Bf) { double Lp = Bt / Bf->Loop + (S.Live & 15) * 0.37; Lp -= FMath::FloorToDouble(Lp); Bi = FMath::Min(int32(Lp * Bf->K), Bf->K - 1); Life = Bf->Life[Bi]; if (Blow && E.Sweep.Num()) { const FVector4f Qs = E.Swept(float(Blow->At(Bt).Size())); Life *= Qs.Z; Loose = E.Sweep[0].Y / FMath::Max(1e-4f, Qs.Y); } } else WayOf(E, I, Bt, Life);
			if (E.bPelvis && S.SkW.IsValidIndex(I) && S.SkW[I].K[0] >= 0 && Ways.IsValidIndex(E.Way)) { const FWay& Wy = Ways[E.Way]; const FNear& Nw = S.SkW[I]; uint32 Hl = (S.Seed ^ (I * 747796405u)) | 1; for (int32 k = 0; k < 3; ++k) Rnd(Hl); if (Rnd(Hl) >= Wy.Lit) continue; double Bw = 0; float Lw = 0; for (int32 k = 0; k < 4; ++k) if (Nw.K[k] >= 0) { Bw += Wy.Born[Nw.K[k]] * Nw.W[k]; Lw += Wy.Life[Nw.K[k]] * Nw.W[k]; } Bt = Bw + FMath::Min(Bn, 0.1); Life = FMath::Max(0.01f, Lw); }
			if (E.bPelvis && S.SkD.IsValidIndex(I)) Bt += S.SkD[I]; T = float((Now - Lv->Start - Bt) / Life); if (T < 0 || T >= 1) continue; H = (S.Seed ^ (I * 40503u + Kb * 2246822519u)) | 1; }
		else
		{
		H = (S.Seed + I * 2654435761u) | 1; for (int32 k = 0; k < 3; ++k) Rnd(H); Life = FMath::Max(0.05f, FMath::Lerp(E.L0, E.L1, Rnd(H))); const float Ph = Rnd(H); const double At = Now / (Life * E.Gap) + Ph; const uint32 Turn = (uint32)FMath::FloorToInt64(At); T = float(At - Turn) * E.Gap; if (T >= 1 || Now - T * Life < S.Since) continue;

		if (S.Door >= 0 && Doors.IsValidIndex(S.Door) && Doors[S.Door].Stop >= 0 && At - Ph > 0 && Turn > (uint32)FMath::FloorToInt64(Doors[S.Door].Stop / (Life * E.Gap) + Ph)) continue;
		H = (S.Seed ^ (I * 40503u + Turn * 2246822519u)) | 1;
		}
	 for (int32 k = 0; k < 3; ++k) Rnd(H);
		float Tw = T, Gr = 1; FVector Gd = FVector::ZeroVector, Gf = Gd; if (Ga) { FVector Wh0 = Wd0; if (S.bWide && !Lv) { uint32 Hq = H; const float Qx = Rnd(Hq), Qy = Rnd(Hq), Qz = Rnd(Hq); Wh0 = DsWindAt(S.At + S.X * FMath::Lerp(E.A0.X, E.A1.X, Qx) + S.Y * FMath::Lerp(E.A0.Y, E.A1.Y, Qy) + S.Z * FMath::Lerp(E.A0.Z, E.A1.Z, Qz)); } Gd = DsBlow(*Ga, Wh0, T, &Gr); Tw = T * Gr; if (Tw >= 1) continue; Gf = Gd - DsBlow(*Ga, Wh0, FMath::Max(0.f, T - 0.02f)); }
		int32 K = 0; while (K + 1 < E.K.Num() && E.K[K + 1].T < Tw) ++K; const FKey& P = E.K[K]; const FKey& Q = E.K[FMath::Min(K + 1, E.K.Num() - 1)]; const float U = Q.T > P.T ? FMath::Clamp((Tw - P.T) / (Q.T - P.T), 0.f, 1.f) : 0; FVector3f Mw = FMath::Lerp(P.Move, Q.Move, U); if (Gr > 1.001f) { int32 Km = 0; while (Km + 1 < E.K.Num() && E.K[Km + 1].T < T) ++Km; const FKey& Pm = E.K[Km]; const FKey& Qm = E.K[FMath::Min(Km + 1, E.K.Num() - 1)]; Mw = FMath::Lerp(Pm.Move, Qm.Move, Qm.T > Pm.T ? FMath::Clamp((T - Pm.T) / (Qm.T - Pm.T), 0.f, 1.f) : 0); }
		const float R[6] = { Rnd(H), Rnd(H), Rnd(H), Rnd(H), Rnd(H), Rnd(H) }; FVector3f St(FMath::Lerp(E.A0.X, E.A1.X, R[0]), FMath::Lerp(E.A0.Y, E.A1.Y, R[1]), FMath::Lerp(E.A0.Z, E.A1.Z, R[2])); if (Meshes.IsValidIndex(E.Msh) && Meshes[E.Msh].Num()) St = Meshes[E.Msh][int32(R[0] * 9973) % Meshes[E.Msh].Num()] + FVector3f(R[1] - 0.5f, R[2] - 0.5f, 0) * 12; const FVector3f Ve(FMath::Lerp(E.V0.X, E.V1.X, R[3]), FMath::Lerp(E.V0.Y, E.V1.Y, R[4]), FMath::Lerp(E.V0.Z, E.V1.Z, R[5]));
		const float Big = FMath::Lerp(E.S0, E.S1, Rnd(H)), Fr = E.First(Rnd(H)), Fps = FMath::Lerp(E.F0, E.F1, Rnd(H)), Spin = FMath::Lerp(E.Q0, E.Q1, Rnd(H)), Ro = Rnd(H), Sec = T * Life; float Op = FMath::Lerp(P.Op, Q.Op, U) * Sh.Fade, Wd = FMath::Lerp(P.W, Q.W, U) * Big, Ht = FMath::Lerp(P.H, Q.H, U) * Big; FVector3f Rgb = FMath::Lerp(P.Rgb, Q.Rgb, U); FVector W, Fly = FVector::ZeroVector; if (E.bFlow && E.Fo.Num()) { const FVector2f Sw = E.Shown(Life, T); Op = Sw.X * Sh.Fade; Ht = Sw.Y * Big / FMath::Max(0.1f, (E.S0 + E.S1) * 0.5f); }
		if (E.bDust)
		{

			const float Sp = E.Far; const FVector Dr(FMath::Sin(Now * 0.11f + R[3] * 9) * 18, FMath::Cos(Now * 0.09f + R[4] * 9) * 18, FMath::Sin(Now * 0.07f + R[5] * 9) * 12);
			FVector C(R[0] * 2 * Sp, R[1] * 2 * Sp, R[2] * 2 * Sp); for (int32 a = 0; a < 3; ++a) { double X = FMath::Fmod(C[a] + Dr[a] - Eye[a], 2.0 * Sp); if (X < 0) X += 2 * Sp; C[a] = Eye[a] - Sp + X; }
			const FVector Lo = C - S.At; if (FMath::Abs(Lo | S.X) > E.A1.X || FMath::Abs(Lo | S.Y) > E.A1.Y || FMath::Abs(Lo | S.Z) > E.A1.Z) continue;
			const float Ds = FVector::Dist(C, Eye); Op *= FMath::Clamp(Ds / 100 - 0.5f, 0.f, 1.f) * FMath::Clamp((Sp - Ds) / 200, 0.f, 1.f) * FMath::Min(1.f, 4 * T * (1 - T) * 2); W = Lo;
		}
		else
		{
			const FVector3f Vm = (E.V0 + E.V1) * 0.5f; const float G = (1 - FMath::Exp(-E.Drag * Sec)) / E.Drag; const FVector3f Lo = St + Mw + (Ve - Vm) * E.Vs * G; W = S.X * Lo.X + S.Y * Lo.Y + S.Z * Lo.Z; if (bFlies) { const FVector3f Wy = (Q.T > P.T ? (Q.Move - P.Move) / ((Q.T - P.T) * Life) : FVector3f(0)) + (Ve - Vm) * FMath::Exp(-E.Drag * Sec); Fly = S.X * Wy.X + S.Y * Wy.Y + S.Z * Wy.Z; } if (E.bCard) W = Eye + View.GetUnitAxis(EAxis::X) * 35 - S.At;
		}
		if (Lv && E.bSkin && S.SkP.IsValidIndex(I) && S.SkP[I].Z < -1e5f) continue;
		bool bNear = false;
		if (Bf)
		{
			const FPast Wh = Where(*Lv, Bt, -1); const int32 Mm = Bf->M; const float Sf = FMath::Clamp(T, 0.f, 1.f) * (Mm - 1); const int32 Sa = FMath::Min(int32(Sf), Mm - 2), Row = Bi * Mm; const float Su = Sf - Sa;
			auto Pt = [Bf, Row](int32 k) { const int16* q = Bf->P.GetData() + (Row + k) * 3; return FVector3f(q[0], q[1], q[2]) * 0.01f; }; const FVector3f P0 = Pt(0), Pa = Pt(Sa), Pb2 = Pt(Sa + 1); FVector3f Bs = P0;
			if (Loose < 0.999f) { uint32 Hl = (uint32(Kb) * 747796405u ^ S.Seed) | 1; for (int32 k = 0; k < 3; ++k) Rnd(Hl); if (Rnd(Hl) >= Loose) Bs.Z = -12.f - 58.f * Rnd(Hl); }
			const float Along = (Bs.Z + 12.f) / -58.f, Taper = 1 - 0.75f * FMath::SmoothStep(0.7f, 1.02f, Along); FVector Tip = FVector(0, 0, -1); Bs.X *= Taper; Bs.Y *= Taper;
			if (const int32 Ne = Lv->Edge.Num() / 2) { const int32 Ex = Ne > 1 ? int32((uint32(Kb) * 2654435761u >> 8) % uint32(Ne)) : 0; const FVector3f &Ea = Lv->Edge[Ex * 2], &Eb = Lv->Edge[Ex * 2 + 1]; Tip = FVector(Eb - Ea).GetSafeNormal(); Bs = Ea + (Eb - Ea) * Along + FVector3f(Bs.X * Lv->Thick.X, Bs.Y * Lv->Thick.Y, 0); }
			Tip = Wh.Q.RotateVector(Tip); auto Way = [&](const FVector3f& Dv) { return FVector(Dv.X * GDsFlame[1] * Taper, Dv.Y * GDsFlame[1] * Taper, Dv.Z * GDsFlame[2] * Taper) + Tip * (FMath::Abs(Dv.Z) * GDsFlame[3]); };
			const FVector Gone = Way(FMath::Lerp(Pa, Pb2, Su) - P0) * (E.Sweep.Num() ? 1.6 : 1.0); const float Out = float(FVector::VectorPlaneProject(Gone + Wh.Q.RotateVector(FVector(P0.X * Lv->Thick.X, P0.Y * Lv->Thick.Y, 0)), Tip).Size());
			W = Wh.P - S.At + Wh.Q.RotateVector(S.Off + FVector(Bs) * Lv->Size) + Gone * Lv->Size; Fly = Way(Pb2 - Pa); Qorg = Wh.Q; Porg = Wh.P - S.At;
			const float Fast = Blow ? FMath::SmoothStep(2.f, 8.f, float(Blow->At(Bt).Size())) : 0.f, Sz = Lv->Size * Lv->Wide * 0.05f * (0.5f + 0.5f * Taper); const uint8* const Q0 = Bf->Wh.GetData() + (Row + Sa) * 2; Wd = FMath::Lerp(float(Q0[0]), float(Q0[2]), Su) * Sz; Ht = FMath::Lerp(float(Q0[1]), float(Q0[3]), Su) * Sz;
			Op = FMath::Lerp(float(Bf->Op[Row + Sa]), float(Bf->Op[Row + Sa + 1]), Su) / 65535.f * Sh.Fade * FMath::Lerp(GDsFlame[0], 1.5f, Fast);
			if (!E.bLava) {} else if (E.Sweep.Num()) { const FVector3f Red(24000.f * GDsFlame[4], 900.f * GDsFlame[4], 40.f * GDsFlame[4]); Op *= FMath::Lerp(0.35f + 0.65f * Taper, 1.f, Fast); Rgb = FMath::Lerp(Red, Rgb, Fast); Wd *= FMath::Lerp(1.15f * GDsFlame[5], 1.f, Fast); Ht *= FMath::Lerp(1.15f * GDsFlame[5], 1.f, Fast); }
			else { const float Heat = FMath::Clamp(1.25f - 0.75f * T * GDsFlame[6] - 0.16f * Out * GDsFlame[6], 0.f, 1.f), Hh = FMath::Lerp(Heat, 1.f, Fast * 0.75f); Rgb.Y *= FMath::Lerp(0.12f, 1.f, Hh); Rgb.Z *= FMath::Lerp(0.05f, 1.f, Hh); }
		}
		else if (Lv)
		{

			FPast Wh = E.bWith && !E.Sweep.Num() ? Lv->Past.Last() : Where(*Lv, Bt, -1); Wh.P += Wh.Q.RotateVector(S.Off); OnFloor(S, E, *Lv, Wh.P); Qorg = Wh.Q; Porg = Wh.P - S.At; FVector3f Lo(0, 0, 0), Lb(0, 0, 0), Pb(0, 0, 0); const bool bOwn = Ways.IsValidIndex(E.Way) && Ways[E.Way].De.IsValid(); if (!bOwn && !Trip(S, E, I, Kb, T, Life, Lo, &Wh.Q)) continue; if (bOwn) {} else if (E.bAlong || bFlies) Trip(S, E, I, Kb, FMath::Max(0.f, T - 0.02f), Life, Lb, &Wh.Q); else Lb = Lo; if (E.bSkin && !Lv->SkBone.IsNone()) { FVector3f Le; if (Trip(S, E, I, Kb, 0.f, Life, Le, &Wh.Q)) { Lo -= Le; Lb -= Le; } }
			if (bOwn)
			{

				const FDsDense& De = *Ways[E.Way].De; double Bw; float Lw; const int32 Kp = WayOf(E, I, Bw, Lw); const int64 A0 = De.First[Kp]; const int32 Nk = int32(De.First[Kp + 1] - A0); const float F = FMath::Clamp(T, 0.f, 1.f) * (Nk - 1); const int32 a = FMath::Min(int32(F), Nk - 2); const float u = F - a;
				auto Pt = [&De, A0, Nk](int32 k) { const int16* q = De.Q.GetData() + (A0 + FMath::Clamp(k, 0, Nk - 1)) * 3; return FVector3f(q[0], q[1], q[2]) * 0.1f; }; const FVector3f P0 = Pt(a - 1), P1 = Pt(a), P2 = Pt(a + 1), P3 = Pt(a + 2);
				Lo = (P1 * 2 + (P2 - P0) * u + (P0 * 2 - P1 * 5 + P2 * 4 - P3) * (u * u) + (P1 * 3 - P0 - P2 * 3 + P3) * (u * u * u)) * 0.5f; Lb = Lo;
				Wd = Ht = FMath::Lerp(float(De.W[A0 + a]), float(De.W[A0 + a + 1]), u) * 0.075f; Op = FMath::Lerp(float(De.O[A0 + a]), float(De.O[A0 + a + 1]), u) / 255.f * Sh.Fade; Rgb = De.Rgb[Kp];
			}
			else if (Ways.IsValidIndex(E.Way) && Ways[E.Way].K > 0 && Ways[E.Way].M > 1)
			{

				const FWay& Wy = Ways[E.Way]; double Bw = Bt; float Lw; const int32 Kp = WayOf(E, I, Bw, Lw); Kw = Kp; const float* V = Wy.V.GetData() + Kp * Wy.M * 9; if ((Kp + 1) * Wy.M * 9 > Wy.V.Num()) continue;
				auto At = [&](float Tt, int32 c) { const float F = Wy.Share(Tt) * (Wy.M - 1); const int32 a = FMath::Min(int32(F), Wy.M - 2); const float u = F - a; return FMath::Lerp(V[a * 9 + c], V[(a + 1) * 9 + c], u); };
				Lo = FVector3f(At(T, 0), At(T, 1), At(T, 2)); const float Tb = FMath::Max(0.f, T - 0.02f); Lb = FVector3f(At(Tb, 0), At(Tb, 1), At(Tb, 2)); if (E.Upright() && !E.bSkin && Lv->Edge.Num() < 2) { const FVector3f Pn(At(0, 0), At(0, 1), At(0, 2)); auto Dn = [&](const FVector3f& Pt, float Tt) { const FVector3f Fx = E.World(Pn, Pt - Pn, Tt * Life); return FVector3f(Wh.Q.UnrotateVector(FVector(Fx))) - Fx; }; Lo += Dn(Lo, T); Lb += Dn(Lb, Tb); }
				Wd = At(Tw, 3); Ht = At(Tw, 4); Op = At(Tw, 5) * Sh.Fade; Rgb = FVector3f(At(Tw, 6), At(Tw, 7), At(Tw, 8));
				if (Wy.Row > 1 || Wy.Kin.IsValidIndex(Kp))
				{
					FWoven Nw; if (Wy.Row > 1) Weave(Wy, I, Bt, Nw); else { const uint32 Hk = (uint32(I) ^ S.Seed) * 2654435761u, Hl = (Hk ^ (Hk >> 15)) * 2246822519u; float Ra = float(Hk >> 8) / 16777216.f, Rb = float(Hl >> 8) / 16777216.f; if (Ra + Rb > 1) { Ra = 1 - Ra; Rb = 1 - Rb; } Nw.N = 3; Nw.K[0] = Kp; Nw.K[1] = Wy.Kin[Kp].X; Nw.K[2] = Wy.Kin[Kp].Y; Nw.W[0] = 1 - Ra - Rb; Nw.W[1] = Ra; Nw.W[2] = Rb; } float O[9] = {}, Q3[3] = {}; for (int32 k = 0; k < Nw.N; ++k) { V = Wy.V.GetData() + Nw.K[k] * Wy.M * 9; for (int32 c = 0; c < 9; ++c) O[c] += At(T, c) * Nw.W[k]; for (int32 c = 0; c < 3; ++c) Q3[c] += At(Tb, c) * Nw.W[k]; }
					Lo = FVector3f(O[0], O[1], O[2]); Lb = FVector3f(Q3[0], Q3[1], Q3[2]); Wd = O[3]; Ht = O[4]; Op = O[5] * Sh.Fade; Rgb = FVector3f(O[6], O[7], O[8]);
				}
				if (E.bPelvis && S.SkW.IsValidIndex(I) && S.SkW[I].K[0] >= 0)
				{

					const FNear& Nw = S.SkW[I]; float O[9] = {}, Q3[3] = {}; for (int32 k = 0; k < 4; ++k) if (Nw.K[k] >= 0) { V = Wy.V.GetData() + Nw.K[k] * Wy.M * 9; for (int32 c = 0; c < 9; ++c) O[c] += At(T, c) * Nw.W[k]; for (int32 c = 0; c < 3; ++c) Q3[c] += At(Tb, c) * Nw.W[k]; }
					Lo = FVector3f(O[0], O[1], O[2]); Lb = FVector3f(Q3[0], Q3[1], Q3[2]); Wd = O[3]; Ht = O[4]; Op = O[5] * Sh.Fade; Rgb = FVector3f(O[6], O[7], O[8]); bNear = true;
				}
			}
			if (E.Mark >= 0 && S.SkS.IsValidIndex(I)) Op *= S.SkS[I];
			if (E.bChild && Spots.IsValidIndex(S.Par)) { const FSpot& Pa = Spots[S.Par]; const FEm& Pe = Ems[Pa.Em]; int32 Pk; double Pt; float Pl; if (Birth(Pa, Pe, *Lv, I % FMath::Max(1, Pe.N), Pk, Pt, Pl)) Trip(Pa, Pe, I % FMath::Max(1, Pe.N), Pk, FMath::Clamp(float((Bt - Pt) / Pl), 0.f, 1.f), Pl, Pb, &Wh.Q, true); }
			if (E.bHome || E.bFlow) { Lo = Lb = FVector3f(0, 0, 0); } if (E.bFlow) Pb = FVector3f(0, 0, 0);
			float Wy1 = 0, Wy0 = 0; if (E.bNor && !E.bHome && !E.bFlow) { if (E.bNorY) { Wy1 = Lo.Y; Wy0 = Lb.Y; Lo.Y = Lb.Y = 0; } else { Wy1 = E.NorWay(T); Wy0 = E.NorWay(FMath::Max(0.f, T - 0.02f)); } } else if (E.bHome) { Wy1 = E.NorWay(T); Wy0 = E.NorWay(FMath::Max(0.f, T - 0.02f)); }
			if (E.bSkin && !bNear) { uint32 Hs = (S.Seed ^ (I * 2654435761u + Kb * 977u)) | 1; for (int32 k = 0; k < 3; ++k) Rnd(Hs); const float An = Rnd(Hs) * UE_TWO_PI, Ca = FMath::Cos(An), Sa = FMath::Sin(An); if (!Lv->SkBone.IsNone()) { Lo = FVector3f(Lo.X * Ca - Lo.Z * Sa, Lo.Y, Lo.X * Sa + Lo.Z * Ca); Lb = FVector3f(Lb.X * Ca - Lb.Z * Sa, Lb.Y, Lb.X * Sa + Lb.Z * Ca); } else { Lo = FVector3f(Lo.X * Ca - Lo.Y * Sa, Lo.X * Sa + Lo.Y * Ca, Lo.Z); Lb = FVector3f(Lb.X * Ca - Lb.Y * Sa, Lb.X * Sa + Lb.Y * Ca, Lb.Z); } }
			const FVector L3 = FVector(Lo + Pb) * Lv->Size; W = (E.bSkin && S.SkP.IsValidIndex(I) ? FVector(S.SkP[I]) + (Lv->SkBone.IsNone() ? FVector(Lo) : Wh.Q.RotateVector(FVector(Lo))) * Lv->Size : Wh.P - S.At + Wh.Q.RotateVector(L3)); if (E.bNor && S.SkN.IsValidIndex(I)) W += FVector(S.SkN[I]) * (Wy1 * Lv->Size); if (bNear) Fly = FVector(Lo - Lb); else if (E.bFlow) Fly = S.SkN.IsValidIndex(I) ? FVector(S.SkN[I]) : FVector::ZeroVector; else if (E.bNor && (E.bAlong || bFlies)) Fly = FVector(Lo - Lb) + (S.SkN.IsValidIndex(I) ? FVector(S.SkN[I]) * (Wy1 - Wy0) : FVector::ZeroVector); else if (E.bAlong || bFlies) Fly = Wh.Q.RotateVector(FVector(Lo - Lb)); Wd *= Lv->Size * Lv->Wide; Ht *= Lv->Size * Lv->Wide;
			if (E.bStays && !bOwn && (E.bAlong || bFlies)) { FVector3f Fa, Fb; if (Trip(S, E, I, Kb, T, Life, Fa, &Wh.Q, false, true) && Trip(S, E, I, Kb, FMath::Max(0.f, T - 0.02f), Life, Fb, &Wh.Q, false, true)) Fly = Wh.Q.RotateVector(FVector(Fa - Fb)); }
			if (E.bGround && Lv->bSlope) { FVector3f Lz(0, 0, 0); Trip(S, E, I, Kb, 0.f, Life, Lz, &Wh.Q); const float Gz = SlopeAt(Wh.P + Wh.Q.RotateVector(FVector(Lz) * Lv->Size)); if (Gz < -1e8f) continue; W.Z += Gz - Wh.P.Z; }
			else if (E.bChild && Lv->Gnd.IsValid()) { const FVector Po = Wh.P + Wh.Q.RotateVector(FVector(Pb) * Lv->Size); const float Gz = GroundAt(*Lv, Po); if (Gz < -1e8f) continue; W.Z += Gz - Po.Z; }
			else if (E.bGround && Lv->Floor > -1e8f) { FVector3f Lz(0, 0, 0); Trip(S, E, I, Kb, 0.f, Life, Lz, &Wh.Q); W.Z += Lv->Floor + 1 - (Wh.P.Z + Wh.Q.RotateVector(FVector(Lz) * Lv->Size).Z); }
			if (Lv->FadeR >= 0 && FVector::DistSquared(S.At + W, Lv->FadeC) > FMath::Square(Lv->FadeR)) continue;
			if (E.bCard) W = Eye + View.GetUnitAxis(EAxis::X) * 35 - S.At;
		}
		if (Lv && E.Ao.Num()) Op *= DsFieldAt(E.Ao, Now - Lv->Start); if (Lv && E.Aw.Num()) { const float Kw2 = DsFieldAt(E.Aw, Now - Lv->Start); Wd *= Kw2; Ht *= Kw2; }
		if (Ga) { W += Gd; if (!Fly.IsZero()) Fly += Lv ? Gf : Gf / FMath::Max(1e-3f, 0.02f * Life); }
		FVector Sweep(0); float SweepV = 0; if (Lv && E.Sweep.Num()) { const FVector Bv = Blow ? Blow->At(Bt) : Blown(*Lv, Bt); SweepV = float(Bv.Size()); Sweep = Bv; Op *= E.Swept(SweepV).W; W += Bv * (12.0 * Sec); }
		else if (Bf) { Sweep = Blow->At(Bt); SweepV = float(Sweep.Size()); }
		if (E.In == 2 && Lv && S.SkD.IsValidIndex(I)) { const float Rm = FMath::Max(0.f, S.SkD[I] - float(Now - Lv->Start)), Z = Sec / FMath::Max(1e-3f, Sec + Rm), Zs = Z * Z * (3 - 2 * Z); Op *= Zs; Rgb *= Zs; }
		if (E.Smooth.X > 0)
		{
			const float Heat = FMath::Clamp(1.2f - E.Smooth.Z * T, 0.f, 1.f), Red = Rgb.GetMax(); Wd *= E.Smooth.X * (1.12f - 0.3f * T); Ht *= E.Smooth.X * (1.12f - 0.3f * T); Op *= E.Smooth.Y * FMath::SmoothStep(0.f, 0.12f, T) * FMath::Lerp(0.55f, 1.f, Heat);
			Rgb = FVector3f(Red * FMath::Lerp(0.55f, 1.f, Heat), Red * FMath::Lerp(0.02f, 0.3f, Heat * Heat), Red * FMath::Lerp(0.f, 0.03f, Heat * Heat * Heat));
		}
		if (E.Pull > 0) W += (Eye - S.At - W).GetSafeNormal() * E.Pull;
		if (E.Add > 0 && !E.bDist && !E.bFog)
		{

			const float Z = FMath::Max(10.f, float((S.At + W - Eye) | View.GetUnitAxis(EAxis::X))); const float Mn = 2.f * Z * Wide * Px;
			if (Wd < Mn) { Op *= Wd / Mn; Wd = Mn; } if (Ht < Mn) { Op *= Ht / Mn; Ht = Mn; }
		}
		if (Op < 0.0005f) continue;

		if (E.Na > 0 && !E.bCard && !E.bDist) { const float Zf = float((S.At + W - Eye) | View.GetUnitAxis(EAxis::X)) + 0.75f * (FMath::Abs(Wd) + FMath::Abs(Ht)); if (CvFlowList.GetValueOnAnyThread() > 0 && Zf * 0.01f * E.Na + E.Nb <= 0) continue; }

		if (E.bFog && Du)
		{

			const float De = E.Dens * Op, Zm = FMath::Max(0.1f, float((S.At + W - Eye) | View.GetUnitAxis(EAxis::X)) * 0.01f), Th = E.Thick > 0 ? E.Thick : FMath::Min(10.f, -E.Thick * 0.01f * FMath::Sqrt(Wd * Wd + Ht * Ht)); if (De <= 1e-7f) continue;
			Rgb *= Sh.Fade / De * FDsDust::Up; Rgb *= Du->Fog(S.At + W, FVector3f((S.At + W - Eye).GetSafeNormal())); Op = (1 - FMath::Exp(-0.3f * De * Th * FMath::Min(1.f, Th * 0.5f / ((Zm + 3.3274f) * 0.0989f)))) / 0.3f;   if (Op < 0.0005f) continue;
		}
		else if (E.bFog) { static const double Nn = 10 + 9.5, Ff = 6000, Ss = 32, Oo = (Ff - Nn * FMath::Exp2(64 / Ss)) / (Ff - Nn), Bb = (1 - Oo) / Nn; const double Z = FMath::Max(10.0, (S.At + W - Eye) | View.GetUnitAxis(EAxis::X)); const double Slice = (Z * Bb + Oo) * UE_LN2 / (Ss * Bb); Op = FMath::Min(1.f, Op * FMath::Max(1.f, float(FMath::Min(Wd, Ht) / Slice))); }
		if (E.bDist) {}   else if (Du) {}   else if (E.bLit) { const float Mx = Rgb.GetMax(); if (Mx > 1 && bOld) { Rgb /= Mx; Op = FMath::Min(1.f, Op * FMath::Min(Mx, 4.f)); } Op *= Lit; } else { Rgb *= Self; const float Mx = Rgb.GetMax(); if (Mx > Cap) Rgb *= Cap / Mx; }
		FVector X = VR, Y = VU; if (!E.bFace) { X = S.X; Y = S.Y; }
		else if (E.bFog || S.Door >= 0) { const FVector Vw = (S.At + W - Eye).GetSafeNormal(); const FVector Xh = FVector::CrossProduct(FVector::UpVector, Vw).GetSafeNormal(); if (!Xh.IsNearlyZero()) { X = Xh; Y = FVector::CrossProduct(Vw, X); } }
		else { float Tn = FMath::DegreesToRadians(Spin * Sec); if (Wd == Ht && E.Cols > 1 && !bFireTx) Tn += Ro * UE_TWO_PI; if (Tn != 0) { const float Cs = FMath::Cos(Tn), Sn = FMath::Sin(Tn); X = VR * Cs + VU * Sn; Y = VU * Cs - VR * Sn; } else if (bFireTx) { Y = FVector(0, 0, 1); } }
		if ((!Tr || !Tr->Kind) && (E.bAlong || (bNear && Ht > Wd * 1.02f)) && !Fly.IsNearlyZero(0.001)) { const FVector Vw = (S.At + W - Eye).GetSafeNormal(); const FVector Fl = FVector::VectorPlaneProject(Fly, Vw); if (Fl.SizeSquared() > 1e-8) { Y = Fl.GetSafeNormal(); X = FVector::CrossProduct(Vw, Y); Ht = FMath::Max(Wd, Ht * float(Fl.Size() / Fly.Size())); } }
		if (E.Lay == 1 || E.Lay == 2)
		{
			const FQuat Tu = E.bLocal ? (Lv ? Lv->Past.Last().Q : FQuat(FRotationMatrix::MakeFromXY(S.X, S.Y))) : FQuat::Identity; const FVector Vw = (S.At + W - Eye).GetSafeNormal(); X = Tu.RotateVector(E.LayX); if (E.Lay == 1) { const FVector Nn = Tu.RotateVector(E.LayN); Y = FVector::CrossProduct(Nn, X); if (E.bThin) Op *= FMath::Square(float(Nn | Vw)); } else { Y = FVector::CrossProduct(Vw, X).GetSafeNormal(); }
		}
		if (Tr)
		{

			auto Loc = [&](const FVector3f& Vc) { return !Tr->bLocal ? FVector(Vc) : Lv ? Qorg.RotateVector(FVector(Vc)) : S.X * Vc.X + S.Y * Vc.Y + S.Z * Vc.Z; }; uint32 Hd = ((uint32)(Ro * 16777215.f) * 2654435761u + 0x51ED270Bu) | 1; Rnd(Hd); const float R0 = Rnd(Hd), R1 = Rnd(Hd);
			const FVector Vw = (S.At + W - Eye).GetSafeNormal(); FVector Da = FVector::ZeroVector, Db = Da; if (!Tr->Fade.IsZero()) Op *= 1 - FMath::Abs(float(Loc(Tr->Fade) | View.GetUnitAxis(EAxis::X)));
			if (Tr->Kind == 6 && Tr->A.Num()) { const FVector3f& An = Tr->A[FMath::Min(int32(R0 * Tr->A.Num()), Tr->A.Num() - 1)]; const float Ts = FMath::DegreesToRadians(Spin * Sec), Cs = FMath::Cos(Ts), Sn = FMath::Sin(Ts), Ca = An.X * Cs - An.Y * Sn, Sa = An.Y * Cs + An.X * Sn; X = VR * Ca + VU * Sa; Y = VU * Ca - VR * Sa; }
			else if (Tr->Kind)
			{
				if (Tr->Src == 1) Da = Db = Fly.GetSafeNormal(); else if (Tr->Src == 2) Da = Db = (W - Porg).GetSafeNormal(); else if (Tr->A.Num()) { const int32 k = Tr->Src == 3 && Kw >= 0 ? Kw % Tr->A.Num() : FMath::Min(int32(R0 * Tr->A.Num()), Tr->A.Num() - 1); Da = Loc(Tr->A[k]); Db = Loc(Tr->B[k]); }
				if (Tr->Sign < 0 || (Tr->Sign == 0 && R1 < 0.5f)) { Da = -Da; Db = -Db; }
				if (Tr->Kind == 3) { X = Da; Y = Db; }
				else
				{
					const bool bSx = Tr->Kind == 1 || Tr->Kind == 4; FVector Ds = bSx ? Da : Db; if (Tr->Kind >= 4) { Ds -= Vw * (Ds | Vw); const float Pj = float(Ds.Size()); if (Tr->Len > 0) { float& Lg = bSx ? Wd : Ht; const float Sh2 = bSx ? Ht : Wd; if (Lg > Sh2) Lg = Sh2 + (Lg - Sh2) * FMath::Min(1.6f, Pj * Tr->Len); } if (Pj < 0.02f) Ds = bSx ? VR : VU; else Ds /= Pj; }
					FVector Dt = bSx ? FVector::CrossProduct(Vw, Ds) : FVector::CrossProduct(Ds, Vw); if (!Dt.Normalize(1e-6)) continue;   X = bSx ? Ds : Dt; Y = bSx ? Dt : Ds;
				}
			}
			if (Op < 0.0005f) continue;
		}
		if (SweepV > 1) { const FVector Vw = (S.At + W - Eye).GetSafeNormal(), Fl = FVector::VectorPlaneProject(Sweep, Vw); const float Pj = float(Fl.Size()); if (Pj > 0.05f) { const FVector Yo = Y.GetSafeNormal() * FMath::Max(0.f, Ht), Yn = (Yo + Fl * ((E.Sweep.Num() ? E.SweepH : 1.67f) * ((Yo | Fl) < 0 ? -1 : 1))); Y = Yn.GetSafeNormal(); X = FVector::CrossProduct(Vw, Y).GetSafeNormal(); if (!E.Sweep.Num()) Op *= float(Yo.Size() / FMath::Max(1e-3, Yn.Size())); Ht = float(Yn.Size()); } }
		if (E.bFlat && S.SkN.IsValidIndex(I) && !S.SkN[I].IsNearlyZero(1e-4f)) { const FVector Nn = FVector(S.SkN[I]).GetSafeNormal(); FVector Ta, Tb2; Nn.FindBestAxisVectors(Ta, Tb2); const float Ra = Ro * UE_TWO_PI, Cs = FMath::Cos(Ra), Sn = FMath::Sin(Ra); X = Ta * Cs + Tb2 * Sn; Y = Tb2 * Cs - Ta * Sn; }
		X *= Wd * 0.5f; Y *= Ht * 0.5f; if (E.bCard) { X = VR * (Wide * 40); Y = VU * (Wide * 23); } float Frame = FMath::IsNearlyZero(Fps) ? FMath::FloorToFloat(Fr) + 0.01f : FMath::Fmod(Fr + Fps * Tw * Life + 1000.f * E.Cols * E.Rows, float(E.Cols * E.Rows)); bool bFu = false, bFv = false;
		if (E.bFog || S.Door >= 0)
		{

			uint32 Hw = ((uint32)(Ro * 16777215.f) * 2654435761u + 0x68E31DA4u) | 1; const float Half = (E.Cols * E.Rows - 1) * 0.5f; const float Pk = FMath::Max(FMath::Abs(E.F0), FMath::Abs(E.F1));
			const float SpMax = Pk > 0 ? Pk * 360.f / (UE_TWO_PI * Half) : 0.f; const float Sp = FMath::Lerp(SpMax / 3, SpMax, Rnd(Hw)), Ph = Rnd(Hw) * 360.f; bFu = Rnd(Hw) < 0.5f; bFv = Rnd(Hw) < 0.5f;
			Frame = FMath::Min(Half * 2 - 0.001f, Half + Half * FMath::Sin(FMath::DegreesToRadians(Ph + Sp * Sec)));
		}
		FVector2f Cell(0, 0);
		if (E.Two() && !S.bKeep)
		{

			uint32 Hw = ((uint32)(Ro * 16777215.f) * 2654435761u + 0x3C6EF35Fu) | 1; Rnd(Hw); const bool bRun = E.Win[8] != 0 || E.Win[9] != 0;
			for (int32 k = 0; k < 2; ++k) { int32 Wn = bRun ? int32(Rnd(Hw) * 63.99f) : FMath::Min(int32(E.Win[4 + k]) - 1, int32(Rnd(Hw) * E.Win[4 + k])); const int32 Mi = int32(E.Win[6 + k]); if (Mi == 1 || (Mi == 2 && Rnd(Hw) < 0.5f)) Wn += 64; Cell[k] = float(4 * Wn + 1); }
		}
		if (Du && !E.bFog)
		{

			FDsDust::FHere He; Du->At(S.At + W, He); const FVector To = Eye - S.At - W; const FVector3f Nq(To.GetSafeNormal()), Xn(X.GetSafeNormal() * Bu), Yn(Y.GetSafeNormal() * Bu); FDsCorner* O = V4 + I * Cn;
			auto Lit3 = [&](float u, float v) { return Rgb * FDsDust::On(He, Bu > 0 && (u != 0 || v != 0) ? (Nq + Xn * u + Yn * v).GetSafeNormal() : Nq, Kn) * FDsDust::Up; };
			auto Put = [&](FDsCorner& C, float u, float v, const FVector3f& Q3) { C.P = FVector3f(W + X * u + Y * v); C.A = FVector2f(((u > 0) != bFu) ? 1.f : 0.f, ((v < 0) != bFv) ? 1.f : 0.f); if (u == 0) C.A.X = 0.5f; if (v == 0) C.A.Y = 0.5f; C.A += Cell; C.B = FVector2f(DsSheet(Frame), E.Add); C.C2 = FVector2f(Q3.X, Q3.Y); C.D = FVector2f(Q3.Z, Op); };
			static const float Cu[4] = { -1, 1, 1, -1 }, Cv[4] = { 1, 1, -1, -1 };
			if (Sub == 1 || float(X.Size()) < 0.03f * float(To.Size()) * Wide) { if (Bu > 0) for (int32 c = 0; c < 4; ++c) Put(O[c], Cu[c], Cv[c], Lit3(Cu[c], Cv[c])); else { const FVector3f Q3 = Lit3(0, 0); for (int32 c = 0; c < 4; ++c) Put(O[c], Cu[c], Cv[c], Q3); } }
			else
			{
				FVector3f G[9]; for (int32 g = 0; g < 9; ++g) G[g] = Lit3(float(g % 3 - 1), float(g / 3 - 1));
				for (int32 q = 0; q < 4; ++q) { const float Mu = q & 1 ? 0.5f : -0.5f, Mv = q & 2 ? 0.5f : -0.5f; for (int32 c = 0; c < 4; ++c) { const float u = Mu + Cu[c] * 0.5f, v = Mv + Cv[c] * 0.5f; Put(O[q * 4 + c], u, v, G[(FMath::RoundToInt(v) + 1) * 3 + FMath::RoundToInt(u) + 1]); } }
			}
			if (bStrip) Tie(I, O[0], W, T, Wd, Ht, Bt);
			++Mine; continue;
		}
		for (int32 c = 0; c < 4; ++c) { const int32 q = I * 4 + c; const bool r = c == 1 || c == 2, d = c >= 2; V4[q].P = FVector3f(W + (r ? X : -X) + (d ? -Y : Y)); V4[q].A = FVector2f(r != bFu, d != bFv) + Cell; V4[q].B = FVector2f(DsSheet(Frame), E.bFog && Du ? 0.f : E.Add); V4[q].C2 = FVector2f(Rgb.X, Rgb.Y); V4[q].D = FVector2f(Rgb.Z, Op); }
		if (bStrip) Tie(I, V4[I * 4], W, T, Wd, Ht, Bt);
		++Mine;
	} Seen += Mine; }, N <= Lump * 2);
	if (bStrip) DsBand(Knots, Va, E.bChild && Spots.IsValidIndex(S.Par) ? FMath::Max(1, Ems[Spots[S.Par].Em].N) : 1, E.Rate > 0 ? 2.5 / E.Rate : 0.15, S.At, Eye, FMath::IsNearlyZero(E.F0) && E.Strip.W <= 0 ? &E : nullptr, S.Seed, E.Strip.W > 0 && Lv0 ? FMath::Min(E.Strip.W * float(Now - Lv0->Start), E.Cols * E.Rows - 1.f) : -1.f);
	{
		static FString Fd; static const bool bFd = FParse::Value(FCommandLine::Get(), TEXT("FxDebug="), Fd); static double FdAt = 0;
		static float Fk = 0; static const bool bFs = FParse::Value(FCommandLine::Get(), TEXT("FxShow="), Fk); if (bFd && bFs && E.Tex.Contains(Fd)) for (int32 q = 0; q < Sh.N * 4; ++q) if (Va[q].D.Y > 0) { Va[q].C2 *= Fk; Va[q].D.X *= Fk; }
		static int32 FdN = 0; static int32 FdMin = 0; static const bool bFm = FParse::Value(FCommandLine::Get(), TEXT("FxDebugN="), FdMin); if (bFd && E.Tex.Contains(Fd) && N >= FdMin && (bFm ? FdN++ % 20 == 0 : Seen > 0 && FdN < 60)) { if (!bFm) ++FdN; float Mo = 0, Mr = 0; double Sx = 0; FVector Pc(0); int32 Pn = 0; for (int32 q = 0; q < Sh.N * 4; q += 4) { if (Va[q].D.Y > 0) { Pc += FVector(Va[q].P); ++Pn; Mr += 0; } Sx += 0; Mo = FMath::Max(Mo, float(Va[q].D.Y)); Mr = FMath::Max(Mr, float(FMath::Max(Va[q].C2.X, FMath::Max(Va[q].C2.Y, Va[q].D.X)))); Sx += Va[q].D.Y; }
			UE_LOG(LogTemp, Display, TEXT("Ds: FXDEBUG %s n %d drawn %d maxop %.4f maxrgb %.4f opsum %.2f self %.6f at %s mid %s"), *E.Tex, N, int32(Seen), Mo, Mr, Sx, Self, *S.At.ToString(), *(Pn ? Pc / Pn : FVector::ZeroVector).ToString()); }
	}
	Sh.Seen = Seen; Sh.Box = FBox3f(ForceInit); if (Du) for (int32 q = 0; q < Sh.N * 4; q += 4) if (Va[q].D.Y > 0) Sh.Box += Va[q].P;
}

#if !UE_BUILD_SHIPPING
void ADsField::FillTold(bool bStart) const
{
	if (bStart) { for (int32 i = 0; i < 16384; ++i) { GFillT[i] = 0; GFillN[i] = 0; } GFillFrom = GFrameCounter; return; }
	const double Fr = FMath::Max<double>(1, double(GFrameCounter - GFillFrom)); TArray<int32> L; double All = 0, Runs = 0; for (int32 i = 0; i < FMath::Min(16384, Ems.Num()); ++i) if (GFillN[i]) { L.Add(i); All += FPlatformTime::ToMilliseconds64(GFillT[i]) / Fr; Runs += GFillN[i] / Fr; }
	L.Sort([](int32 A, int32 B) { return GFillT[A] > GFillT[B]; }); UE_LOG(LogTemp, Display, TEXT("Ds: FILL %.2f ms a frame in all threads, %.1f layers a frame, %d kinds, %.0f frames"), All, Runs, L.Num(), Fr);
	for (int32 k = 0; k < FMath::Min(30, L.Num()); ++k) { const int32 i = L[k]; const FEm& E = Ems[i]; int32 Places = 0, Nn = 0, Du = 0; bool bLive = false; for (const FSpot& S : Spots) if (S.Em == i && S.Live >= 0) { ++Places; Nn = Num(S, E); bLive |= S.Live > 0; Du += Dusty(S, E); } const double Ms = FPlatformTime::ToMilliseconds64(GFillT[i]); UE_LOG(LogTemp, Display, TEXT("Ds: FILL %6.3f ms  %5.1f a frame  %7.1f us each  N %5d  %6.0f ns a piece  places %d%s%s%s%s way %d  %s"), Ms / Fr, GFillN[i] / Fr, Ms * 1000 / GFillN[i], Nn, Ms * 1e6 / GFillN[i] / FMath::Max(1, Nn), Places, bLive ? TEXT(" live") : TEXT(""), Du ? TEXT(" dust") : TEXT(""), E.bFog ? TEXT(" fog") : TEXT(""), E.Gale >= 0 ? TEXT(" wind") : TEXT(""), E.Way, *E.Tex); }
}
#endif

bool ADsField::One(const FSpot& S, const FEm& E, int32 I, FVector& P, float& T) const
{
	int32 Kb = 0; double Bt = 0; float Life = 1; FVector3f Lo(0, 0, 0); const FLive* Lv = S.Live ? Lives.Find(S.Live) : nullptr;
	if (Lv) { if (!Birth(S, E, *Lv, I, Kb, Bt, Life)) return false; T = float((Now - Lv->Start - Bt) / Life); FPast Wh = Where(*Lv, Bt, -1); if (T < 0 || T >= 1 || !Trip(S, E, I, Kb, T, Life, Lo, &Wh.Q)) return false; OnFloor(S, E, *Lv, Wh.P); P = Wh.P + Wh.Q.RotateVector(S.Off + FVector(Lo) * Lv->Size); return true; }
	uint32 H = (S.Seed + I * 2654435761u) | 1; for (int32 k = 0; k < 3; ++k) Rnd(H); Life = FMath::Max(0.05f, FMath::Lerp(E.L0, E.L1, Rnd(H))); const double At = Now / (Life * E.Gap) + Rnd(H); Kb = FMath::FloorToInt64(At) & 0xFFFFF; T = float(At - FMath::FloorToDouble(At)) * E.Gap; if (T >= 1 || Now - T * Life < S.Since || !Trip(S, E, I, Kb, T, Life, Lo)) return false; P = S.At + S.X * Lo.X + S.Y * Lo.Y + S.Z * Lo.Z; return true;
}

void ADsField::Push(const FSpot& S, float Dt)
{
	const FEm& E = Ems[S.Em]; const int32 N = FSea::N; for (int32 I = 0; I < E.N; ++I)
	{
		FVector P; float T; if (!One(S, E, I, P, T)) continue; int32 K = 0; while (K + 1 < E.K.Num() && E.K[K + 1].T < T) ++K; const FKey& A0 = E.K[K]; const FKey& A1 = E.K[FMath::Min(K + 1, E.K.Num() - 1)]; const float U = A1.T > A0.T ? FMath::Clamp((T - A0.T) / (A1.T - A0.T), 0.f, 1.f) : 0, R = FMath::Max(FMath::Lerp(A0.W, A1.W, U) * 0.5f, FSea::Cell * 1.2f) / FSea::Cell, Op = FMath::Lerp(A0.Op, A1.Op, U);
		const float Cx = float(P.X / FSea::Cell - Sea.X), Cy = float(P.Y / FSea::Cell - Sea.Y); if (Cx < R + 2 || Cy < R + 2 || Cx > N - R - 3 || Cy > N - R - 3) continue; if (Sea.P1.Num() != N * N) { Sea.H.SetNumZeroed(N * N); Sea.V.SetNumZeroed(N * N); Sea.P0.SetNumZeroed(N * N); Sea.P1.SetNumZeroed(N * N); } Sea.bLive = true; Sea.Calm = 0;
		for (int32 y = FMath::FloorToInt(Cy - R); y <= Cy + R + 1; ++y) for (int32 x = FMath::FloorToInt(Cx - R); x <= Cx + R + 1; ++x) { const float D2 = (FMath::Square(x - Cx) + FMath::Square(y - Cy)) / (R * R); if (D2 < 1) { const float Q = Op * FMath::Square(1 - D2); Sea.P1[y * N + x] = FMath::Min(1.f, Sea.P1[y * N + x] + Q); } }
	}
}

void ADsField::Waves(float Dt)
{
	const int32 N = FSea::N; const APlayerController* PC = GetWorld()->GetFirstPlayerController(); const APawn* Pw = PC ? PC->GetPawn() : nullptr; if (!Pw) return;
	if (!SeaTex) { SeaTex = LoadObject<UTextureRenderTarget2D>(nullptr, TEXT("/Game/Ds/water/RT_wave.RT_wave")); SeaAt = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Ds/water/MPC_wave.MPC_wave")); }
	UMaterialParameterCollectionInstance* Mc = SeaAt ? GetWorld()->GetParameterCollectionInstance(SeaAt) : nullptr; if (!SeaTex || !Mc) return;
	auto Tell = [&](float On) { Mc->SetVectorParameterValue(TEXT("WavA"), FLinearColor((Sea.X - 0.5f) * FSea::Cell, (Sea.Y - 0.5f) * FSea::Cell, N * FSea::Cell, On)); };
	FVector Mid = Pw->GetActorLocation(); ADsFilm::Body(GetWorld(), Mid);
	const int32 Nx = FMath::FloorToInt(Mid.X / FSea::Cell / 16) * 16 - N / 2, Ny = FMath::FloorToInt(Mid.Y / FSea::Cell / 16) * 16 - N / 2;
	if (!Sea.bLive) { Sea.X = Nx; Sea.Y = Ny; return; }
	if (Nx != Sea.X || Ny != Sea.Y)
	{
		const int32 Dx = Nx - Sea.X, Dy = Ny - Sea.Y; for (TArray<float>* Ar : { &Sea.H, &Sea.V, &Sea.P0, &Sea.P1 }) { TArray<float> Q; Q.SetNumZeroed(N * N); for (int32 y = 0; y < N; ++y) for (int32 x = 0; x < N; ++x) { const int32 Sx = x + Dx, Sy = y + Dy; if (Sx >= 0 && Sy >= 0 && Sx < N && Sy < N) Q[y * N + x] = (*Ar)[Sy * N + Sx]; } *Ar = MoveTemp(Q); } Sea.X = Nx; Sea.Y = Ny;
	}

	constexpr float St = 1 / 60.f, Cw = 0.7f, Soft = 1.7f; const float K = FMath::Square(Cw / (FSea::Cell / 100)); Sea.Left = FMath::Min(Sea.Left + Dt, 4.0 * St); bool bRan = false; float Top = 0; static TArray<float> Hn; Hn.SetNumUninitialized(N * N);
	while (Sea.Left >= St)
	{
		Sea.Left -= St; FMemory::Memcpy(Hn.GetData(), Sea.H.GetData(), N * N * sizeof(float));
		static const TArray<float> Rim = [] { TArray<float> R; R.SetNumUninitialized(FSea::N * FSea::N); for (int32 y = 0; y < FSea::N; ++y) for (int32 x = 0; x < FSea::N; ++x) R[y * FSea::N + x] = FMath::Lerp(0.9f, 1.f, FMath::Min(1.f, FMath::Min(FMath::Min(x, y), FMath::Min(FSea::N - 1 - x, FSea::N - 1 - y)) / 12.f)); return R; }();
		static TArray<float> Pu; const bool bPush = !bRan; if (bPush) { Pu.SetNumUninitialized(N * N); const float* A1 = Sea.P1.GetData(); const float* A0 = Sea.P0.GetData(); float* O = Pu.GetData(); for (int32 i = 0; i < N * N; i += 4) { const VectorRegister4Float U = VectorLoad(A1 + i), W = VectorLoad(A0 + i); VectorStore(VectorMultiply(VectorSetFloat1(0.01f), VectorSubtract(VectorMultiply(U, U), VectorMultiply(W, W))), O + i); } }
		const float* H = Sea.H.GetData(); float* V = Sea.V.GetData(); float* O = Hn.GetData(); const float* Ri = Rim.GetData(); const float* Pq = Pu.GetData(); VectorRegister4Float Tp = VectorZeroFloat();
		const VectorRegister4Float Vk = VectorSetFloat1(St * K), Vs = VectorSetFloat1(1 - St * Soft), Vt = VectorSetFloat1(St), Four = VectorSetFloat1(4.f), Hi = VectorSetFloat1(0.04f), Lo = VectorSetFloat1(-0.04f);
		for (int32 y = 1; y < N - 1; ++y)
		{
			int32 x = 1; for (; x + 4 <= N - 1; x += 4)
			{
				const int32 i = y * N + x; const VectorRegister4Float Hc = VectorLoad(H + i), Bow = VectorSubtract(VectorAdd(VectorAdd(VectorLoad(H + i - 1), VectorLoad(H + i + 1)), VectorAdd(VectorLoad(H + i - N), VectorLoad(H + i + N))), VectorMultiply(Four, Hc)), Vn = VectorMultiplyAdd(Vk, Bow, VectorMultiply(Vs, VectorLoad(V + i))); VectorStore(Vn, V + i);
				VectorRegister4Float Z = VectorMultiplyAdd(Vt, Vn, Hc); if (bPush) Z = VectorAdd(Z, VectorAdd(VectorAdd(VectorLoad(Pq + i - 1), VectorLoad(Pq + i + 1)), VectorAdd(VectorLoad(Pq + i - N), VectorLoad(Pq + i + N))));
				Z = VectorMin(Hi, VectorMax(Lo, VectorMultiply(Z, VectorLoad(Ri + i)))); VectorStore(Z, O + i); Tp = VectorMax(Tp, VectorAbs(Z));
			}
			for (; x < N - 1; ++x)
			{
				const int32 i = y * N + x; const float Vn = V[i] + St * (K * (H[i - 1] + H[i + 1] + H[i - N] + H[i + N] - 4 * H[i]) - Soft * V[i]); V[i] = Vn; O[i] = FMath::Clamp((H[i] + St * Vn + (bPush ? Pq[i - 1] + Pq[i + 1] + Pq[i - N] + Pq[i + N] : 0.f)) * Ri[i], -0.04f, 0.04f); Top = FMath::Max(Top, FMath::Abs(O[i]));
			}
		}
		{ float Tq[4]; VectorStore(Tp, Tq); Top = FMath::Max(Top, FMath::Max(FMath::Max(Tq[0], Tq[1]), FMath::Max(Tq[2], Tq[3]))); }
		Swap(Sea.H, Hn); if (!bRan) Sea.P0 = Sea.P1; bRan = true;
	}
	FMemory::Memzero(Sea.P1.GetData(), N * N * sizeof(float)); if (!bRan) return; Sea.Calm += Dt; if (Top < 2e-5f && Sea.Calm > 1) { Sea.bLive = false; for (TArray<float>* Ar : { &Sea.H, &Sea.V, &Sea.P0 }) FMemory::Memzero(Ar->GetData(), N * N * sizeof(float)); Tell(0); return; }
	TArray<FFloat16> Out; Out.SetNumZeroed(N * N * 2);
	{
		const float* H = Sea.H.GetData(); const float Q = 100 / (2 * FSea::Cell);
		for (int32 y = 1; y < N - 1; ++y) for (int32 x = 1; x < N - 1; x += 4) { const int32 i = y * N + x, Nk = FMath::Min(4, N - 1 - x); float T8[8]; for (int32 k = 0; k < Nk; ++k) { T8[k * 2] = (H[i + k + 1] - H[i + k - 1]) * Q; T8[k * 2 + 1] = (H[i + k + N] - H[i + k - N]) * Q; } if (Nk == 4) FPlatformMath::WideVectorStoreHalf(reinterpret_cast<uint16*>(&Out[i * 2]), T8); else for (int32 k = 0; k < Nk * 2; ++k) Out[i * 2 + k] = T8[k]; }
	}
	FTextureRenderTargetResource* Rs = SeaTex->GameThread_GetRenderTargetResource(); if (!Rs) return;
	ENQUEUE_RENDER_COMMAND(DsWaves)([Rs, Out = MoveTemp(Out)](FRHICommandListImmediate& Cmd)
	{
		FRHITexture* Tx = Rs->GetRenderTargetTexture(); if (!Tx) return; Cmd.Transition(FRHITransitionInfo(Tx, ERHIAccess::Unknown, ERHIAccess::CopyDest)); Cmd.UpdateTexture2D(Tx, 0, FUpdateTextureRegion2D(0, 0, 0, 0, FSea::N, FSea::N), FSea::N * 4, reinterpret_cast<const uint8*>(Out.GetData())); Cmd.Transition(FRHITransitionInfo(Tx, ERHIAccess::CopyDest, ERHIAccess::SRVMask));
	});
	Tell(1);
}

void ADsField::DrawModel(FSpot& S, bool bShow)
{
	const FEm& E = Ems[S.Em]; UInstancedStaticMeshComponent* M = S.Im.Get(); if (!bShow) { if (M && M->IsVisible()) M->SetVisibility(false); return; }
	if (!M)
	{
		UStaticMesh* Mo = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Ds/fxm/SM_%s.SM_%s"), *E.Mdl, *E.Mdl)); if (!Mo) return;
		M = NewObject<UInstancedStaticMeshComponent>(this); M->SetupAttachment(RootComponent); M->SetStaticMesh(Mo); M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetCastShadow(false); M->bVisibleInRayTracing = false; M->SetAffectDistanceFieldLighting(false); if (E.Ra.X >= 0) M->SetNumCustomDataFloats(3); M->RegisterComponent(); M->SetWorldTransform(FTransform(S.At)); S.Im = M;
	}
	if (!M->IsVisible()) M->SetVisibility(true); TArray<FTransform> X; TArray<FVector3f> Own; const FLive* Lv = S.Live ? Lives.Find(S.Live) : nullptr; const FVector O = M->GetComponentLocation();
	const bool bOnSkin = E.bSkin && Lv && Lv->Skin.IsValid(); if (bOnSkin) SkinSpots(S, E);
	for (int32 I = 0; I < E.N; ++I)
	{
		int32 Kb = 0; double Bt = 0; float Life = 1, T = 0; const float* Wv = nullptr; int32 Wm = 0; const FWay* Wq = nullptr; if (Lv) { if (!Birth(S, E, *Lv, I, Kb, Bt, Life)) continue; const int32 Wk = WayOf(E, I, Bt, Life); if (Wk >= 0 && Ways[E.Way].M > 1 && (Wk + 1) * Ways[E.Way].M * 9 <= Ways[E.Way].V.Num()) { Wq = &Ways[E.Way]; Wm = Wq->M; Wv = Wq->V.GetData() + Wk * Wm * 9; } T = float((Now - Lv->Start - Bt) / Life); }
		else { uint32 H = (S.Seed + I * 2654435761u) | 1; for (int32 k = 0; k < 3; ++k) Rnd(H); Life = FMath::Max(0.05f, FMath::Lerp(E.L0, E.L1, Rnd(H))); const double At = Now / (Life * E.Gap) + Rnd(H); Kb = FMath::FloorToInt64(At) & 0xFFFFF; T = float(At - FMath::FloorToDouble(At)) * E.Gap; if (Now - T * Life < S.Since) continue; }
		if (T < 0 || T >= 1) continue;
		FPast Wh; if (Lv) { Wh = E.bWith && !E.Sweep.Num() ? Lv->Past.Last() : Where(*Lv, Bt, -1); Wh.P += Wh.Q.RotateVector(S.Off); OnFloor(S, E, *Lv, Wh.P); } const float Sz = Lv ? Lv->Size : 1;
		if (bOnSkin && (!S.SkP.IsValidIndex(I) || S.SkP[I].Z < -1e5f)) continue;
		auto Col = [&](float At, int32 c) { const float F = (Wq ? Wq->Share(At) : FMath::Clamp(At, 0.f, 1.f)) * (Wm - 1); const int32 a = FMath::Min(int32(F), Wm - 2); return FMath::Lerp(Wv[a * 9 + c], Wv[(a + 1) * 9 + c], F - a); };
		auto Place = [&](float At) { FVector3f Lo(0, 0, 0); if (Wv) Lo = FVector3f(Col(At, 0), Col(At, 1), Col(At, 2)); else Trip(S, E, I, Kb, At, Life, Lo, Lv ? &Wh.Q : nullptr); if (E.bGround && Lv && !bOnSkin && Lv->Floor > -1e8f) { FVector3f Lz(0, 0, 0); Trip(S, E, I, Kb, 0.f, Life, Lz, &Wh.Q); FVector Pw = Wh.P + Wh.Q.RotateVector(FVector(Lo) * Sz); Pw.Z += Lv->Floor + 1 - (Wh.P.Z + Wh.Q.RotateVector(FVector(Lz) * Sz).Z); return Pw; } if (bOnSkin) return S.At + FVector(S.SkP[I]) + (FVector(Lo) + (E.bNor && S.SkN.IsValidIndex(I) ? FVector(S.SkN[I]) * E.NorWay(At) : FVector::ZeroVector)) * Sz; return Lv ? Wh.P + Wh.Q.RotateVector(FVector(Lo) * Sz) : S.At + S.X * Lo.X + S.Y * Lo.Y + S.Z * Lo.Z; };
		float Tp = T; FVector P = Place(T); if (!Wv && Lv && Lv->Floor > -1e8f && P.Z < Lv->Floor && Place(0).Z >= Lv->Floor) {   float A0 = 0, A1 = T; for (int32 k = 0; k < 9; ++k) { const float Am = (A0 + A1) / 2; (Place(Am).Z < Lv->Floor ? A1 : A0) = Am; } Tp = A0; P = Place(Tp); }
		int32 K = 0; while (K + 1 < E.K.Num() && E.K[K + 1].T < T) ++K; const FKey& Ka = E.K[K]; const FKey& Kc = E.K[FMath::Min(K + 1, E.K.Num() - 1)]; const float U = Kc.T > Ka.T ? FMath::Clamp((T - Ka.T) / (Kc.T - Ka.T), 0.f, 1.f) : 0;
		uint32 H = (S.Seed ^ (I * 52711u + Kb * 8191u)) | 1; for (int32 k = 0; k < 4; ++k) Rnd(H); const float Big = FMath::Lerp(E.S0, E.S1, Rnd(H)) * Sz, Turn = FMath::DegreesToRadians(FMath::Lerp(E.Q0, E.Q1, Rnd(H)) * Tp * Life) * (Rnd(H) < 0.5f ? -1 : 1), Yaw = Rnd(H) * UE_TWO_PI;
		const FVector Any = FVector(Rnd(H) * 2 - 1, Rnd(H) * 2 - 1, Rnd(H) * 2 - 1).GetSafeNormal(0.001, FVector::ZAxisVector), Ax = E.Axis == 1 ? FVector::XAxisVector : E.Axis == 2 ? FVector::YAxisVector : E.Axis == 3 ? FVector::ZAxisVector : Any;
		FQuat Q = FQuat(Ax, Yaw); if (Turn != 0) Q = FQuat(E.Axis ? Ax : FVector(Any.Y, Any.Z, Any.X), Turn) * Q; if (Lv) { if (!(E.Fixed & 1)) Q = Wh.Q * Q; } else Q = FQuat(FRotationMatrix::MakeFromXY(S.X, S.Y)) * Q;
		if (Wq && Wq->bTurn) Q = (Lv ? Wh.Q : FQuat(FRotationMatrix::MakeFromXY(S.X, S.Y))) * FQuat(FVector(Wv[4], Wv[13], Wv[22]).GetSafeNormal(0.001, FVector::ZAxisVector), FMath::DegreesToRadians(Col(T, 3))) * FQuat(Wv[31], Wv[40], Wv[49], Wv[58]).GetNormalized();
		X.Add(FTransform(Q, P - O, Wv ? FVector(Col(T, 6), Col(T, 7), Col(T, 8)) * Sz : FVector(FMath::Lerp(Ka.Rgb, Kc.Rgb, U)) * Big)); if (E.Ra.X >= 0) Own.Add(FMath::Lerp(E.Ra, E.Rb, Rnd(H)));
	}
	const int32 Was = M->GetInstanceCount(); if (Was != X.Num()) { M->ClearInstances(); M->AddInstances(X, false, false); } else if (X.Num()) M->BatchUpdateInstancesTransforms(0, X, false, true, true); for (int32 k = 0; k < Own.Num() && k < M->GetInstanceCount(); ++k) for (int32 a = 0; a < 3; ++a) M->SetCustomDataValue(k, a, Own[k][a], k + 1 == Own.Num() && a == 2); Shown += X.Num();
}

void ADsField::RoomsSeen()
{
	const UDsParts* Pa = GetWorld()->GetSubsystem<UDsParts>(); static const bool bAll = FParse::Param(FCommandLine::Get(), TEXT("FxAllRooms"));   if (!Pa || bAll || Pa->ZoneTurn() == RoomTurn) return; const ADsLook* Lk = ADsLook::Get(GetWorld()); if (const FString M = Ds::MapName(GetWorld()); !Lk && (M == TEXT("Storms") || M == TEXT("Latria"))) return; RoomTurn = Pa->ZoneTurn(); int32 N = 0, Out = 0;
	for (FSpot& S : Spots) if (S.Rooms.Num()) { bool bOn = Lk && Lk->PartFog(S.At) <= 0;   for (const int16 r : S.Rooms) if (Pa->RoomOn(r)) { bOn = true; break; } S.bOut = !bOn; ++N; Out += S.bOut; }
	if (N) UE_LOG(LogTemp, Display, TEXT("Ds: zone %s: %d effect layers stand in rooms, %d of them out"), *Pa->ZoneName(), N, Out);
}

#if !UE_BUILD_SHIPPING
static TAutoConsoleVariable<int32> CvFxArea(TEXT("ds.FxArea"), 0, TEXT("1 = tells the area on the screen of the largest effect layers"));
struct FFxArea { FString Name; int32 All = 0, On = 0, Faint = 0; double Pix = 0, FaintPix = 0, Zs = 0, Ws = 0, Hs = 0; float Most = 0, Light = 0; };
static TArray<FFxArea> GFxArea;
#endif
void ADsField::Tick(float Dt)
{
#if !UE_BUILD_SHIPPING
	Audit();
#endif
	DsPrint::Tick(GetWorld());
	AirTick();
	Super::Tick(Dt); Now += Dt; for (int32 i = 0; i < Due.Num(); ) if (Due[i].At <= Now) { const TFunction<void(UWorld*)> Do = MoveTemp(Due[i].Do); Due.RemoveAt(i); Do(GetWorld()); } else ++i; { TRACE_CPUPROFILER_EVENT_SCOPE(DsFieldLive); TickLive(Dt); } const APlayerController* PC = GetWorld()->GetFirstPlayerController(); if (!PC || !PC->PlayerCameraManager) return; Shown = 0; DustLeft = 6; Wide = FMath::Tan(FMath::DegreesToRadians(PC->PlayerCameraManager->GetFOVAngle() * 0.5f)); if (GEngine && GEngine->GameViewport) { FVector2D Vs; GEngine->GameViewport->GetViewportSize(Vs); if (Vs.X > 0) Px = 1.f / float(Vs.X); }
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation(); const FRotationMatrix View(PC->PlayerCameraManager->GetCameraRotation()); const FVector Fw = View.GetUnitAxis(EAxis::X); const float Cone = FMath::Cos(FMath::DegreesToRadians(PC->PlayerCameraManager->GetFOVAngle() * 0.5f + 12));
	static const bool bEvery = FParse::Param(FCommandLine::Get(), TEXT("FxEvery"));   const float Clock = GetWorld()->GetTimeSeconds(); int32 Rest = 0; Todo.Reset(); Drawn.Reset();
	RoomsSeen(); { TRACE_CPUPROFILER_EVENT_SCOPE(DsFieldLoop); for (FSpot& S : Spots)
	{
		const FEm& E = Ems[S.Em]; if (S.Live < 0 || E.bGhost) continue; if (S.Live) { if (const FLive* L = Lives.Find(S.Live))
			{
				S.Amb = L->Amb; if (L->Stop >= 0 && E.Out >= 0) { if (Now - L->Start - L->Stop >= E.Out) { continue; } }

				if (L->bOn && !E.bSkin) { S.At = L->At + L->Past.Last().Q.RotateVector(S.Off); if (UDsQuads* Mo = S.C.Get()) Mo->SetWorldLocation(S.At); }
			} else continue; }
		const FVector To = S.At - Eye; const float Ds = To.Size(); float Far = S.Reach; if (S.Live && !E.bWith) if (const FLive* L = Lives.Find(S.Live)) if (L->bOn) Far += FVector::Dist(S.At, Where(*L, FMath::Max(0.0, Now - L->Start - E.L1), -1).P); const float Near = FMath::Max(0.f, Ds - Far) / 100; float Fade = FMath::Clamp((E.D1 - Near) / FMath::Max(0.1f, E.D1 - E.D0), 0.f, 1.f);
		if (S.Door >= 0)
		{

			const FGate& G = Doors[S.Door]; float Dm = float((Eye - G.At) | G.Front) / 100; if (E.bBoth) Dm = FMath::Abs(Dm); Fade = G.bShow && !G.bGone && Ds < 15000 ? 1 : 0;

			if (E.bCard && !G.bWalk) Fade = 0;
			if (E.bCard) { const FVector O = Eye - G.At; if (FMath::Abs(O | S.X) > G.W / 2 || O.Z < 0 || O.Z > G.H) Fade = 0; }
			if (E.By.Num()) { if (!E.bBoth && (E.By.Last().X > 0) != (Dm > 0)) Fade = 0; float V = Dm <= E.By[0].X ? E.By[0].Y : E.By.Last().Y; for (int32 k = 0; k + 1 < E.By.Num(); ++k) if (Dm >= E.By[k].X && Dm <= E.By[k + 1].X) V = FMath::Lerp(E.By[k].Y, E.By[k + 1].Y, (Dm - E.By[k].X) / FMath::Max(0.01f, E.By[k + 1].X - E.By[k].X)); Fade *= V; }

			if (G.Stop >= 0 && Now - G.Stop > E.L1 * FMath::Max(1.f, E.Gap) + 0.5f) Fade = 0;
		}
		else if (S.Live && E.By.Num()) { const float Dm = Ds / 100; float V = Dm <= E.By[0].X ? E.By[0].Y : E.By.Last().Y; for (int32 k = 0; k + 1 < E.By.Num(); ++k) if (Dm >= E.By[k].X && Dm <= E.By[k + 1].X) V = FMath::Lerp(E.By[k].Y, E.By[k + 1].Y, (Dm - E.By[k].X) / FMath::Max(0.01f, E.By[k + 1].X - E.By[k].X)); Fade *= V; }
		if (S.Live && S.Al.Num()) if (const FLive* L = Lives.Find(S.Live)) Fade *= DsFieldAt(S.Al, Now - L->Start);
		if (S.Live && E.Out > 0) if (const FLive* L = Lives.Find(S.Live)) if (L->Stop >= 0) Fade *= FMath::Clamp(1.f - float(Now - L->Start - L->Stop) / E.Out, 0.f, 1.f);

		if (Fade > 0 && Ds > Far) { const float Off = FMath::Asin(FMath::Clamp(Far / Ds, 0.f, 1.f)); const float An = FMath::Acos(FMath::Clamp(float((To | Fw) / Ds), -1.f, 1.f)); if (An - Off > FMath::Acos(Cone)) Fade = 0; }
#if !UE_BUILD_SHIPPING
		if (bLook && S.Live > 0) Fade = 1;
#endif
		if (S.bOut) Fade = 0;
		if (!E.Mdl.IsEmpty()) { DrawModel(S, Fade > 0); continue; }
		if (E.Tex == TEXT("~")) { if (Near < E.D0 && !S.bOut) Push(S, Dt); continue; }
		UDsQuads* M = S.C.Get(); if (Fade <= 0) { if (M) { if (Near > E.D1 + 20 || (S.Door >= 0 && Doors[S.Door].Stop >= 0 && Now - Doors[S.Door].Stop > E.L1 * FMath::Max(1.f, E.Gap) + 0.5f)) { M->DestroyComponent(); S.C.Reset(); } } continue; }
		if (!M) S.Fresh = Now;

		bool bLasts = !S.Live; if (S.Live > 0) if (const FLive* L = Lives.Find(S.Live)) bLasts = L->bLoop && L->Stop < 0 && !L->bFront && !L->bStaged && Now - L->Start > 1.0;
		if (M && bLasts && S.Door < 0 && !E.bCard && !bEvery) { const bool bSeen = Now - S.Fresh < 0.5 || Clock - M->GetLastRenderTimeOnScreen() < 0.3f; const double Gap = (!bSeen ? 0.3 : Ds < 1500 || Near < 3 ? 0.0 : Near < 25 ? 1 / 30.0 : Near < 120 ? 0.05 : 0.08) * (0.8 + 0.4 * ((S.Seed >> 4) & 255) / 255.0); if (Now - S.Done < Gap - 0.002) { ++Rest; Drawn.Add(M); continue; } }
		S.Done = Now; if (Ready(S)) { Todo.Add({ int32(&S - Spots.GetData()), nullptr, Fade, S.C.Get() }); Drawn.Add(S.C.Get()); }
	} }
	if (Rains.Num()) { TRACE_CPUPROFILER_EVENT_SCOPE(DsFieldRain); Raining(Dt, Eye, View); }
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(DsFieldFill);
		for (int32 F0 = 0; F0 < Todo.Num(); F0 += 64)
		{
			const int32 Nn = FMath::Min(64, Todo.Num() - F0); if (Sheets.Num() < Nn) Sheets.SetNum(Nn);
			ParallelFor(Nn, [&](int32 i) { const FTodo& J = Todo[F0 + i]; FSheet& Sh = Sheets[i]; Sh.Fade = J.Fade; if (J.R) FillRain(*J.R, Eye, View, Sh); else Fill(Spots[J.Spot], Eye, View, Sh); J.M->Take(Sh.V.GetData(), Sh.N); }, Nn < 4 ? EParallelForFlags::ForceSingleThread : EParallelForFlags::Unbalanced);
#if !UE_BUILD_SHIPPING
			for (int32 i = 0; i < Nn; ++i) if (Todo[F0 + i].Spot >= 0) AuditSee(Spots[Todo[F0 + i].Spot], Sheets[i]);
			if (CvFxArea.GetValueOnGameThread() > 0) for (int32 i = 0; i < Nn; ++i)
			{
				const FTodo& J = Todo[F0 + i]; const FSheet& Sh1 = Sheets[i]; const FEm& Em1 = J.R ? J.R->E : Ems[Spots[J.Spot].Em]; FFxArea Fa; Fa.Name = Em1.Tex; Fa.All = Sh1.N; const FVector3f Off(J.R ? FVector::ZeroVector : Spots[J.Spot].At - Eye);
				for (int32 q = 0; q < Sh1.N; ++q)
				{
					const FDsCorner* V = Sh1.V.GetData() + q * 4; if (V[0].D.Y <= 0) continue; const float Z = FMath::Max(10.f, float(FVector((V[0].P + V[2].P) * 0.5f + Off) | View.GetUnitAxis(EAxis::X))), S1 = 1 / (2 * Z * Wide * Px), Ar = FVector3f::Dist(V[0].P, V[1].P) * FVector3f::Dist(V[0].P, V[3].P) * S1 * S1, Bright = V[0].D.Y * (Em1.bLit ? 1.f : FMath::Max3(V[0].C2.X, V[0].C2.Y, V[0].D.X));
					Fa.Zs += Z; Fa.Ws += FVector3f::Dist(V[0].P, V[1].P); Fa.Hs += FVector3f::Dist(V[0].P, V[3].P); ++Fa.On; Fa.Pix += Ar; Fa.Most = FMath::Max(Fa.Most, Ar); if (V[0].D.Y < 0.004f) { ++Fa.Faint; Fa.FaintPix += Ar; } Fa.Light = FMath::Max(Fa.Light, Bright);
				}
				GFxArea.Add(Fa);
			}
#endif
			if (bDustOn) for (int32 i = 0; i < Nn; ++i) if (const FTodo& J = Todo[F0 + i]; J.Spot >= 0) DustSeen(Spots[J.Spot], Sheets[i].Box);
		}
	}
	{ TRACE_CPUPROFILER_EVENT_SCOPE(DsFieldSend); UDsQuads::Send(Drawn); for (const UDsQuads* M : Drawn) Shown += M->Quads(); }
#if !UE_BUILD_SHIPPING
	if (static double Said = 0; GFxArea.Num() && Now - Said > 1.0) { Said = Now; GFxArea.Sort([](const FFxArea& P1, const FFxArea& P2) { return P1.Pix > P2.Pix; }); for (int32 i = 0; i < FMath::Min(8, GFxArea.Num()); ++i) { const FFxArea& Fa = GFxArea[i]; UE_LOG(LogTemp, Display, TEXT("Ds: FXAREA %s: %d of %d drawn, %.2f million pixels, largest %.0f, faint %d with %.2f million, brightest %.4f, mean %.0f cm away, %.2f x %.2f cm, one pixel %.7f of %.3f"), *Fa.Name, Fa.On, Fa.All, Fa.Pix / 1e6, Fa.Most, Fa.Faint, Fa.FaintPix / 1e6, Fa.Light, Fa.Zs / FMath::Max(1, Fa.On), Fa.Ws / FMath::Max(1, Fa.On), Fa.Hs / FMath::Max(1, Fa.On), Px, Wide); } }
	GFxArea.Reset();
#endif
	if (Now - FxTold > 10) { FxTold = Now; UE_LOG(LogTemp, Display, TEXT("Ds: effects: %d layers worked out this frame, %d at rest, %d pictures"), Todo.Num(), Rest, Shown); }
	for (int32 I = Marks.Num() - 1; I >= 0; --I)
	{
		FMark& M = Marks[I]; const float T = float(Now - M.Start); UDecalComponent* C = M.C.Get(); if (!C || !M.K.Num() || T >= M.K.Last().X) { if (C) C->DestroyComponent(); Marks.RemoveAt(I); continue; }
		int32 K = 0; while (K + 1 < M.K.Num() && M.K[K + 1].X < T) ++K; const FVector2f A0 = M.K[K], A1 = M.K[FMath::Min(K + 1, M.K.Num() - 1)]; if (UMaterialInstanceDynamic* Mi = M.Mi.Get()) Mi->SetScalarParameterValue(TEXT("Al"), A1.X > A0.X ? FMath::Lerp(A0.Y, A1.Y, FMath::Clamp((T - A0.X) / (A1.X - A0.X), 0.f, 1.f)) : A0.Y);
	}
	{ TRACE_CPUPROFILER_EVENT_SCOPE(DsFieldRest); DrawTrails(Eye, View); Waves(Dt); }
}

void ADsField::RainPartNow()
{

	if (const UDsParts* Pa = GetWorld()->GetSubsystem<UDsParts>()) if (const FString K = Pa->Here(); !K.IsEmpty()) { if (K == RainPart) return; RainPart = K; int32 Nr = 0; for (const FRain& R : Rains) if (R.Part == RainPart) ++Nr; UE_LOG(LogTemp, Display, TEXT("Ds: now in %s: %d layers of rain"), *RainPart, Nr); return; }
	const APlayerController* PC = GetWorld()->GetFirstPlayerController(); const APawn* Pw = PC ? PC->GetPawn() : nullptr; if (!Pw) return; FCollisionQueryParams Q(NAME_None, false); for (const auto& Fi : ADsFighter::All()) if (Fi.IsValid()) Q.AddIgnoredActor(Fi.Get());
	FHitResult H; if (!GetWorld()->LineTraceSingleByChannel(H, Pw->GetActorLocation(), Pw->GetActorLocation() - FVector(0, 0, 5000), ECC_Visibility, Q)) return; const AActor* A0 = H.GetActor(); const ULevel* Lv = A0 ? A0->GetLevel() : nullptr; if (!Lv) return;
	TArray<FString> W; Lv->GetOutermost()->GetName().ParseIntoArray(W, TEXT("/")); if (W.Num() < 2 || W[1] == RainPart) return;

	if (Lv == GetWorld()->PersistentLevel && !Rains.ContainsByPredicate([&W](const FRain& R) { return R.Part == W[1]; })) return;
	RainPart = W[1]; int32 Nr = 0; for (const FRain& R : Rains) if (R.Part == RainPart) ++Nr; UE_LOG(LogTemp, Display, TEXT("Ds: now in %s: %d layers of rain"), *RainPart, Nr);
}

float ADsField::RainLid(const FString& World, double X, double Y)
{
	static FString Had; static TArray<FVector3f> V; static TMap<FIntPoint, TArray<int32>> Net; const double Ce = 200;
	if (Had != World)
	{
		Had = World; V.Reset(); Net.Reset(); TArray<uint8> B; int32 N = 0; if (FFileHelper::LoadFileToArray(B, *(FPaths::ProjectContentDir() / TEXT("Ds/Data") / (TEXT("rainblock_") + World + TEXT(".bin"))), FILEREAD_Silent) && B.Num() >= 4) FMemory::Memcpy(&N, B.GetData(), 4);
		if (N > 0 && B.Num() >= 4 + N * 36) { V.SetNumUninitialized(N * 3); FMemory::Memcpy(V.GetData(), B.GetData() + 4, N * 36); }
		for (int32 i = 0; i + 2 < V.Num(); i += 3) for (int32 x = FMath::FloorToInt32(FMath::Min3(V[i].X, V[i + 1].X, V[i + 2].X) / Ce); x <= FMath::FloorToInt32(FMath::Max3(V[i].X, V[i + 1].X, V[i + 2].X) / Ce); ++x) for (int32 y = FMath::FloorToInt32(FMath::Min3(V[i].Y, V[i + 1].Y, V[i + 2].Y) / Ce); y <= FMath::FloorToInt32(FMath::Max3(V[i].Y, V[i + 1].Y, V[i + 2].Y) / Ce); ++y) Net.FindOrAdd(FIntPoint(x, y)).Add(i);
		UE_LOG(LogTemp, Display, TEXT("Ds: %d triangles keep the rain of %s out"), V.Num() / 3, *World);
	}
	float Z = -1e9f; if (const TArray<int32>* L = Net.Find(FIntPoint(FMath::FloorToInt32(X / Ce), FMath::FloorToInt32(Y / Ce)))) for (int32 i : *L)
	{
		const FVector3f &A = V[i], &B = V[i + 1], &C = V[i + 2]; const double D = double(B.Y - C.Y) * (A.X - C.X) + double(C.X - B.X) * (A.Y - C.Y); if (FMath::Abs(D) < 1e-3) continue;
		const double U = (double(B.Y - C.Y) * (X - C.X) + double(C.X - B.X) * (Y - C.Y)) / D, W = (double(C.Y - A.Y) * (X - C.X) + double(A.X - C.X) * (Y - C.Y)) / D, Q = 1 - U - W; if (U < 0 || W < 0 || Q < 0) continue; Z = FMath::Max(Z, float(U * A.Z + W * B.Z + Q * C.Z));
	}
	return Z;
}

const ADsField::FRoof* ADsField::Roof(const FVector& P, const FCollisionQueryParams& Q)
{
	const FIntPoint Ce(FMath::FloorToInt32(P.X / 50), FMath::FloorToInt32(P.Y / 50)); if (const FRoof* Had = Roofs.Find(Ce)) return Had; if (RoofBudget <= 0) return nullptr; --RoofBudget;
	FRoof R; const FVector Up(Ce.X * 50.0 + 25, Ce.Y * 50.0 + 25, P.Z); FHitResult H; if (GetWorld()->LineTraceSingleByChannel(H, Up + FVector(0, 0, 15000), Up - FVector(0, 0, 6000), ECC_Visibility, Q)) { R.Z = H.ImpactPoint.Z; R.N = FVector3f(H.ImpactNormal); } else R.Z = -1e9f; R.Lid = RainLid(Ds::MapName(GetWorld()), Up.X, Up.Y); return &Roofs.Add(Ce, R);
}

void ADsField::Raining(float Dt, const FVector& Eye, const FRotationMatrix& View)
{
	if (Now - RainAt > 0.5) { RainAt = Now; RainPartNow(); if (const ADsLook* Lk = ADsLook::Get(GetWorld())) RainAmb = Lk->SkyAt(Eye); if (Roofs.Num() > 60000) Roofs.Reset(); }
	RoofBudget = 250; const float Dts = FMath::Min(Dt, 0.1f); const FVector Fw = View.GetUnitAxis(EAxis::X), Rt = View.GetUnitAxis(EAxis::Y), Up = View.GetUnitAxis(EAxis::Z); FCollisionQueryParams Q(NAME_None, false); for (const auto& Fi : ADsFighter::All()) if (Fi.IsValid()) Q.AddIgnoredActor(Fi.Get());

	const bool bGusts = Rains.ContainsByPredicate([this](const FRain& R) { return R.Kind == 2 && R.Part == RainPart; }); if (!bGusts) Gusts.Reset(); else { Gusts.RemoveAll([this](const FGust& G) { return G.End < Now; }); if (Gusts.Num() < 7 && Rnd(RainSeed) < 2 * Dts) { FGust G; const float a = Rnd(RainSeed), b = Rnd(RainSeed), d = Rnd(RainSeed); G.P = Eye + Fw * FMath::Lerp(200.f, 1000.f, a) + Rt * (b * 2 - 1) * 684 * Wide / 1.0264f; G.End = Now + FMath::Lerp(1.06f, 3.95f, d); Gusts.Add(G); } }
	for (FRain& R : Rains)
	{
		const bool bHere = R.Part == RainPart; UDsQuads* M = R.C.Get(); if (!bHere) { if (M) { bool bAny = false; for (const FDrop& D0 : R.P) if (Now - D0.T0 < D0.Life) { bAny = true; break; } if (!bAny) { M->DestroyComponent(); R.C.Reset(); } else ReadyRain(R, Eye); } continue; }
		R.Debt = FMath::Min(R.Debt + R.Rate * Dts, (double)R.N); int32 Tries = FMath::CeilToInt32(R.Debt); const float Hor = R.Hx * Wide / 1.0264f, Ver = R.Hy * Wide / 1.0264f;
		static TArray<FHitResult> DropHits; int32 Hn = 0; DropHits.Reset(); if (R.Kind == 1 && R.Debt >= 1 && Tries > 0)
		{
			TArray<FVector, TInlineAllocator<256>> Dirs; int32 Free = 0; for (const FDrop& D0 : R.P) Free += Now - D0.T0 >= D0.Life; for (int32 k = 0; k < FMath::Min(Tries, Free); ++k) { const float b = Rnd(RainSeed), d = Rnd(RainSeed); Dirs.Add(Fw + Rt * (b * 2 - 1) * Wide + Up * (d * 2 - 1) * Wide * 0.5625); }
			DropHits.SetNum(Dirs.Num()); const UWorld* Wo = GetWorld(); ParallelFor(FMath::DivideAndRoundUp(Dirs.Num(), 8), [&](int32 Pn) { for (int32 k = Pn * 8; k < FMath::Min(Dirs.Num(), Pn * 8 + 8); ++k) Wo->LineTraceSingleByChannel(DropHits[k], Eye, Eye + Dirs[k] * 6000, ECC_Visibility, Q); }, Dirs.Num() < 16 ? EParallelForFlags::ForceSingleThread : EParallelForFlags::None);
		}
		for (int32 q = 0; q < R.N && R.Debt >= 1 && Tries > 0; ++q)
		{
			FDrop& D0 = R.P[(R.Next + q) % R.N]; if (Now - D0.T0 < D0.Life) continue; --Tries; R.Debt -= 1; const float a = Rnd(RainSeed), b = Rnd(RainSeed), d = Rnd(RainSeed); FVector P;
			if (R.Kind == 0) { P = Eye + Fw * FMath::Lerp(R.D0, R.D1, a) + Rt * (b * 2 - 1) * Hor + Up * (d * 2 - 1) * Ver; const FRoof* Rf = Roof(P, Q); if (!Rf || P.Z < Rf->Z || P.Z < Rf->Lid) continue; }
			else if (R.Kind == 1) { if (Hn >= DropHits.Num()) break; const FHitResult& H = DropHits[Hn++]; if (!H.bBlockingHit) continue; const FVector Dir = H.TraceEnd - H.TraceStart; P = H.ImpactPoint; const FRoof* Rf = Roof(P, Q); if (!Rf || P.Z < Rf->Z - 40 - 50 * (1 - Rf->N.Z) || P.Z < Rf->Lid - 30) continue; if (P.Z > Rf->Z + 60 + 50 * (1 - FMath::Max(Rf->N.Z, 0.f))) { FVector In = H.ImpactNormal; if (FVector::DotProduct(In, Dir) < 0) In = -In; const FRoof* Rb = Roof(P + In.GetSafeNormal2D() * 45, Q); if (!Rb || Rb->Z < P.Z - 40) continue; } }
			else { if (!Gusts.Num()) continue; const FGust& G = Gusts[int32(a * 9973) % Gusts.Num()]; const float An = b * UE_TWO_PI, Ra = FMath::Sqrt(d) * 200; P = G.P + FVector(FMath::Cos(An) * Ra, FMath::Sin(An) * Ra, 0); const FRoof* Rf = Roof(P, Q); if (!Rf || Rf->Z < -1e8f || Rf->Z < Rf->Lid - 30) continue; const FVector2f Df(float(P.X - (FMath::FloorToDouble(P.X / 50) * 50 + 25)), float(P.Y - (FMath::FloorToDouble(P.Y / 50) * 50 + 25))); P.Z = Rf->Z - (Rf->N.Z > 0.3f ? (Df.X * Rf->N.X + Df.Y * Rf->N.Y) / Rf->N.Z : 0.f); }
			D0.P = P; D0.T0 = Now - Rnd(RainSeed) * Dts; D0.Life = FMath::Lerp(R.E.L0, R.E.L1, Rnd(RainSeed)); const float o = Rnd(RainSeed); D0.Op = o < 0.5f ? FMath::Lerp(R.O0, 1.f, o * 2) : FMath::Lerp(1.f, R.O1, o * 2 - 1); D0.Sz = FMath::Lerp(R.E.S0, R.E.S1, Rnd(RainSeed));
		}
		R.Next = (R.Next + 97) % R.N; if (R.Debt > 1) R.Debt = FMath::Min(R.Debt, 1.0);
		ReadyRain(R, Eye);
	}
}

void ADsField::ReadyRain(FRain& R, const FVector& Eye)
{
	const FEm& E = R.E; UDsQuads* M = R.C.Get(); if (!M)
	{
		M = NewObject<UDsQuads>(this); M->SetupAttachment(RootComponent); R.C = M;
		UMaterialInterface* Mt = LoadObject<UMaterialInterface>(nullptr, E.bLit ? (bDustOn ? TEXT("/Game/Ds/fxp/M_fxp_dust.M_fxp_dust") : TEXT("/Game/Ds/fxp/M_fxp_lit.M_fxp_lit")) : TEXT("/Game/Ds/fxp/M_fxp_self.M_fxp_self")); UTexture2D* T = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Ds/fxp/T_%s.T_%s"), *E.Tex, *E.Tex)); if (!T) UE_LOG(LogTemp, Warning, TEXT("Ds: effect picture %s is missing"), *E.Tex);
		if (Mt) { UMaterialInstanceDynamic* D2 = UMaterialInstanceDynamic::Create(Mt, M); if (T) D2->SetTextureParameterValue(TEXT("Tex"), T); D2->SetVectorParameterValue(TEXT("Grid"), FLinearColor(E.Cols, E.Rows, E.Na, E.Nb)); D2->SetScalarParameterValue(TEXT("Soft"), E.Soft > 0 ? E.Soft : 2); M->SetMaterial(0, D2); }
		M->RegisterComponent();
	}
	if (UMaterialInstanceDynamic* Mi = Cast<UMaterialInstanceDynamic>(M->GetMaterial(0))) Mi->SetVectorParameterValue(TEXT("Amb"), FLinearColor(RainAmb));
	if (bDustOn && E.bLit) if (const ADsLook* Lk = ADsLook::Get(GetWorld())) { if (!R.Dust.IsValid()) R.Dust = MakeShared<FDsDust>(); if (!R.Dust->N.Num() || FVector::DistSquared(R.Dust->Box.GetCenter(), Eye) > FMath::Square(150.0)) Lk->DustMake(FBox(Eye - FVector(50), Eye + FVector(50)), Eye, *R.Dust); if (Now - R.Dust->Told > 0.066) { R.Dust->Told = Now; Lk->DustNow(*R.Dust); } }
	M->SetWorldLocation(Eye); Todo.Add({ -1, &R, 1.f, M }); Drawn.Add(M);
}

void ADsField::FillRain(const FRain& R, const FVector& Eye, const FRotationMatrix& View, FSheet& Sh) const
{
	const FEm& E = R.E; const int32 N = R.N; Sh.N = N; Sh.V.SetNumUninitialized(N * 4, EAllowShrinking::No); FDsCorner* const V4 = Sh.V.GetData(); const FVector Fw = View.GetUnitAxis(EAxis::X); const bool bDu = E.bLit && R.Dust.IsValid() && R.Dust->N.Num() > 0; FDsDust::FHere He; if (bDu) R.Dust->At(Eye, He); const float Kn = E.Kn();
	for (int32 I = 0; I < N; ++I)
	{
		FMemory::Memzero(V4 + I * 4, 4 * sizeof(FDsCorner)); const FDrop& Dp = R.P[I]; const float Age = float(Now - Dp.T0); if (Age >= Dp.Life || Dp.Life <= 0) continue;
		const float T = FMath::Clamp(Age / Dp.Life, 0.f, 0.999f); int32 K = 0; while (K + 1 < E.K.Num() && E.K[K + 1].T < T) ++K; const FKey& P = E.K[K]; const FKey& Q = E.K[FMath::Min(K + 1, E.K.Num() - 1)]; const float U = Q.T > P.T ? FMath::Clamp((T - P.T) / (Q.T - P.T), 0.f, 1.f) : 0;
		float Wd = FMath::Lerp(P.W, Q.W, U) * Dp.Sz, Ht = FMath::Lerp(P.H, Q.H, U) * Dp.Sz, Op = FMath::Lerp(P.Op, Q.Op, U) * Dp.Op; FVector3f Rgb = FMath::Lerp(P.Rgb, Q.Rgb, U); FVector W = Dp.P - Eye; if (R.Kind == 0) W.Z -= R.Fall * Age;
		const double Z = W | Fw; if (Z < 10) continue; const float Mn = 2.f * float(Z) * Wide * Px; if (Wd < Mn) { Op *= Wd / Mn; Wd = Mn; } if (Ht < Mn) { Op *= Ht / Mn; Ht = Mn; }
		if (bDu) { Rgb *= FDsDust::On(He, FVector3f(-W.GetSafeNormal()), Kn) * FDsDust::Up; } else if (E.bLit) { const float Mx = Rgb.GetMax(); if (Mx > 1) { Rgb /= Mx; Op = FMath::Min(1.f, Op * FMath::Min(Mx, 4.f)); } Op *= Lit; } else { Rgb *= Self; const float Mx = Rgb.GetMax(); if (Mx > Cap) Rgb *= Cap / Mx; } if (Op < 0.0005f) continue;
		const FVector Vw = W.GetSafeNormal(); FVector X = FVector::CrossProduct(FVector::UpVector, Vw).GetSafeNormal(); if (X.IsNearlyZero()) X = View.GetUnitAxis(EAxis::Y); FVector Y = FVector::CrossProduct(Vw, X); float Frame = float(uint32(I * 7919u) % uint32(FMath::Max(1, E.Cols * E.Rows))) + 0.01f;
		if (R.Kind) { Frame = FMath::Min(T * E.Cols * E.Rows, float(E.Cols * E.Rows) - 0.01f); W += Y * (Ht * 0.28); }
		X *= Wd * 0.5f; Y *= Ht * 0.5f; for (int32 c = 0; c < 4; ++c) { const int32 q = I * 4 + c; const bool r = c == 1 || c == 2, d = c >= 2; V4[q].P = FVector3f(W + (r ? X : -X) + (d ? -Y : Y)); V4[q].A = FVector2f(r, d); V4[q].B = FVector2f(DsSheet(Frame), E.Add); V4[q].C2 = FVector2f(Rgb.X, Rgb.Y); V4[q].D = FVector2f(Rgb.Z, Op); }
	}
}

struct FDsClipFx { float T; FString Kit; FName Bone; ADsField::FHang Hang; };
static TMap<TPair<TCHAR, int32>, int32> GStuff; static TMap<int32, ADsField::FFly> GFly; static TMap<FString, TArray<FDsClipFx>> GClip; struct FDsShakeDef { float S = 1; FVector Ra, Rf, Ta, Tf; float MinR = 5, MaxR = 35, Exp = 1; }; static TMap<FString, FDsShakeDef> GShakeDef; struct FDsShakeOn { FDsShakeDef D; TWeakObjectPtr<USceneComponent> On; FName Bone; FVector At; double T0 = 0; float Len = 0.2f; FVector Ph; }; static TArray<FDsShakeOn> GShakes; struct FDsEdge { bool bHuge = false; float Mult = 0; FVector Half; TArray<FVector> E; }; static TMap<FString, FDsEdge> GEdge; static TMap<FString, TArray<FVector2f>> GSwing;
int32 ADsField::Stuff(TCHAR Kind, int32 Id) { const int32* V = GStuff.Find(TPair<TCHAR, int32>(Kind, Id)); return V ? *V : 59; }
const ADsField::FFly* ADsField::Fly(int32 B2) { return GFly.Find(B2); }

FString ADsField::Named(int32 Sfx)
{
	switch (Sfx)
	{
	case 30: return TEXT("creature_fx_ordinary_arrow_000030"); case 304: return TEXT("arrow_fx_fire_arrow_projectile_000304"); case 334: return TEXT("arrow_land_impact_fx_fire_arrow_000334"); case 601: case 22614: return TEXT("creature_fx_flaming_bottle_000601"); case 22634: return TEXT("item_flame_bottle_landing_molotove_022634");
	case 16031: return TEXT("magic_homing_soul_arrow_funnel_body_020605"); case 20605: return TEXT("magic_homing_soul_arrow_funnel_body_020605"); case 20606: return TEXT("magic_homing_soul_arrow_funnel_bullet_020606"); case 20607: return TEXT("magic_homing_soul_arrow_funnel_landing_020607"); case 20707: return TEXT("soul_ray_cast_body_020707_01"); case 20708: return TEXT("magic_soul_ray_land_impact_020708"); case 20808: return TEXT("magic_demon_prank_body_020808"); case 21313: return TEXT("magic_flametoss_projectile_f021313"); case 21314: return TEXT("magic_flametoss_impact_f021314"); case 21414: return TEXT("magic_ignite_projectile_effect_021414"); case 21515: return TEXT("magic_firespray_projectile_f021515"); case 21516: return TEXT("magic_firespray_impact_f021516"); case 21616: return TEXT("magic_fireball_projectile_f021616"); case 21617: return TEXT("magic_fireball_impact_f021617"); case 21717: return TEXT("magic_poison_cloud_body_021717"); case 21818: return TEXT("magic_acid_cloud_corrosion_body_021818"); case 22323: return TEXT("magic_firestorm_main_body_022323_v2"); case 22424: return TEXT("magic_death_cloud_body_022424");   case 20505: return TEXT("soul_arrow_cast_body_020505_01"); case 20506: return TEXT("magic_soul_arrow_landing_impact_020506"); case 15005: return TEXT("creature_fx_hoplite_spear_15005"); case 15006: return TEXT("creature_phalanx_spear_landing_015006"); case 15001: return TEXT("015001"); case 15008: return TEXT("015008");
	}
	switch (Sfx) { case 12110: case 12114: case 12116: case 12118: return TEXT("stonefang_flying_rock"); case 12113: case 12115: case 12117: case 12119: return TEXT("stonefang_flying_rock_impact"); case 14012: return TEXT("late_14012"); case 15060: return TEXT("late_15060"); case 15062: return TEXT("late_15062"); case 15090: return TEXT("late_15090"); case 99927: return TEXT("late_99927"); case 306: return TEXT("late_306"); case 93003: return TEXT("arrow_fx_ordinary_arrow_projectile_000300"); case 305: return TEXT("arrow_fx_poisonous_arrow_projectile_000305"); case 307: return TEXT("late_307"); case 335: return TEXT("arrow_land_impact_fx_poison_arrow_000335"); case 336: return TEXT("arrow_land_impact_fx_bamboo_arrow_000336"); case 14028: return TEXT("arrow_land_impact_fx_white_skeleton_swordsman_soul_arrow_014028"); case 94106: case 92100: return TEXT("arrow_fx_barista_arrow_094106"); default: break; }
	if (Sfx >= 300 && Sfx <= 308) return TEXT("arrow_fx_ordinary_arrow_projectile_000300"); if (Sfx >= 310 && Sfx <= 313) return TEXT("arrow_fx_ordinary_thick_arrow_projectile_000310"); if (Sfx >= 330 && Sfx <= 338) return TEXT("arrow_land_impact_fx_ordinary_arrow_000330"); if (Sfx >= 340 && Sfx <= 343) return TEXT("arrow_land_impact_fx_ordinary_thick_arrow_000340");
	return FString();
}

static FString DsGroundWord(const FString& Nm, bool& bGot)
{
	static const TPair<const TCHAR*, const TCHAR*> Words[] = { { TEXT("vod_blood_swamp"), TEXT("blood_ankle") }, { TEXT("02_blood_swamp"), TEXT("blood_ankle") }, { TEXT("blood_swamp"), TEXT("chimera_swamp") }, { TEXT("vod_swamp"), TEXT("poison_swamp") }, { TEXT("vod_mud_binding"), TEXT("wood") }, { TEXT("swamp"), TEXT("swamp") },
		{ TEXT("lava_cooled"), TEXT("") }, { TEXT("lava"), TEXT("lava") }, { TEXT("water_glowy"), TEXT("shining_water") }, { TEXT("roof"), TEXT("") }, { TEXT("snow"), TEXT("snow") }, { TEXT("carpet"), TEXT("cloth") }, { TEXT("rotten"), TEXT("rotted_wood") },
		{ TEXT("trash_pile"), TEXT("earth") }, { TEXT("puddle"), TEXT("water_ankle") }, { TEXT("water"), TEXT("water_ankle") }, { TEXT("room_blood"), TEXT("blood_ankle") }, { TEXT("portcullis"), TEXT("metal") }, { TEXT("iron"), TEXT("metal") }, { TEXT("metal"), TEXT("metal") }, { TEXT("steel"), TEXT("metal") }, { TEXT("chain"), TEXT("metal") }, { TEXT("bronze"), TEXT("metal") }, { TEXT("wood"), TEXT("wood") }, { TEXT("plank"), TEXT("wood") }, { TEXT("barrel"), TEXT("wood") }, { TEXT("crate"), TEXT("wood") }, { TEXT("beam"), TEXT("wood") }, { TEXT("timber"), TEXT("wood") }, { TEXT("pallet"), TEXT("wood") }, { TEXT("palette"), TEXT("wood") }, { TEXT("cart"), TEXT("wood") }, { TEXT("table"), TEXT("wood") }, { TEXT("tree"), TEXT("wood") }, { TEXT("cobble"), TEXT("") }, { TEXT("stone"), TEXT("") }, { TEXT("brick"), TEXT("") }, { TEXT("rock"), TEXT("") }, { TEXT("grass"), TEXT("grass") }, { TEXT("gravel"), TEXT("gravel") }, { TEXT("sand"), TEXT("sand") }, { TEXT("mud"), TEXT("mud") }, { TEXT("dirt"), TEXT("earth") }, { TEXT("ground"), TEXT("earth") }, { TEXT("soil"), TEXT("earth") }, { TEXT("cloth"), TEXT("cloth") }, { TEXT("banner"), TEXT("cloth") } };
	for (const auto& Wd : Words) if (Nm.Contains(Wd.Key)) { bGot = true; return Wd.Value; } return FString();
}
bool ADsField::Felt(const UStaticMesh* M)
{
	if (!M) return false; for (const FStaticMaterial& Sm : M->GetStaticMaterials()) if (Sm.MaterialInterface) { bool b = false; if (!DsGroundWord(Sm.MaterialInterface->GetName().ToLower(), b).IsEmpty()) return true; } bool b = false; return !DsGroundWord(M->GetName().ToLower(), b).IsEmpty();
}

bool ADsField::Feet(const UWorld* W, FHitResult& H, const FVector& A, const FVector& B, const FCollisionQueryParams& Q)
{
	static const FName Tag(TEXT("feet")); const bool b = W->LineTraceSingleByChannel(H, A, B, ECC_Visibility, Q); FHitResult G; if (!W->LineTraceSingleByChannel(G, A, B, ECC_GameTraceChannel1, Q) || !G.GetComponent() || !G.GetComponent()->ComponentHasTag(Tag)) return b;
	if (b && G.ImpactPoint.Z < H.ImpactPoint.Z - 15) return b; H = G; return true;
}

FString ADsField::Ground(const UWorld* W, const FHitResult& H)
{
	FString N2[2]; if (UPrimitiveComponent* C = H.GetComponent()) { int32 Part = 0; const UMaterialInterface* Mt = H.FaceIndex >= 0 ? C->GetMaterialFromCollisionFaceIndex(H.FaceIndex, Part) : nullptr; if (!Mt) Mt = C->GetMaterial(0); if (Mt) N2[0] = Mt->GetName().ToLower(); if (const UStaticMeshComponent* Sm = Cast<UStaticMeshComponent>(C)) if (Sm->GetStaticMesh()) N2[1] = Sm->GetStaticMesh()->GetName().ToLower(); }
	FString R; bool bGot = false; for (const FString& Nm : N2) if (!bGot) R = DsGroundWord(Nm, bGot); if (!R.IsEmpty()) return R;
	FCollisionQueryParams Q(NAME_None, false); const FVector P = H.ImpactPoint + H.ImpactNormal * 20; return W->LineTraceTestByChannel(P, P + FVector(0, 0, 6000), ECC_Visibility, Q) ? TEXT("stone_indoor") : TEXT("stone_outdoor");
}

static bool DsFloorUnder(const ADsFighter* F, const FVector& At, FHitResult& H) { FCollisionQueryParams Q(NAME_None, true, F); Q.bReturnFaceIndex = true; for (const auto& P : ADsFighter::All()) if (P.IsValid()) Q.AddIgnoredActor(P.Get()); return ADsField::Feet(F->GetWorld(), H, At + FVector(0, 0, 50), At - FVector(0, 0, 90), Q); }

void ADsField::Step(ADsFighter* F, const FString& Cue, FName Bone)
{
	if (!F || !Of(F)) return; const bool bFall = Cue.Contains(TEXT("bodyfall")) || Cue.Contains(TEXT("falldown")), bKnee = Cue.Contains(TEXT("knee")); if (!bFall && !bKnee && !Cue.Contains(TEXT("_fs_")) && !Cue.EndsWith(TEXT("_foot"))) return; if (Cue.Contains(TEXT("foley")) && !bFall) return; if (!bFall && !bKnee && DsGive::Feet(F->Chr)) return;
	const APlayerController* PC = F->GetWorld()->GetFirstPlayerController(); if (!PC || !PC->PlayerCameraManager || FVector::DistSquared(PC->PlayerCameraManager->GetCameraLocation(), F->GetActorLocation()) > FMath::Square(3000.)) return;
	const FVector At = !Bone.IsNone() && F->GetMesh()->DoesSocketExist(Bone) ? F->GetMesh()->GetSocketLocation(Bone) : F->GetActorLocation() - FVector(0, 0, F->GetSimpleCollisionHalfHeight() - 10); FHitResult H; if (!DsFloorUnder(F, At, H)) return;
	const FString G = Ground(F->GetWorld(), H); if (!bFall && !bKnee) DsPrint::Step(F, Bone, H, G); FString K; const bool bHard = Cue.Contains(TEXT("run")) || Cue.Contains(TEXT("jump")) || Cue.Contains(TEXT("plant")) || Cue.Contains(TEXT("land")) || Cue.Contains(TEXT("roll")); const bool bWet = G == TEXT("water_ankle") || G == TEXT("blood_ankle") || G == TEXT("shining_water") || G.EndsWith(TEXT("swamp"));
	if (bFall && !bWet) K = F->Chr == TEXT("c1030") ? TEXT("body_dust_burst_xl_01") : F->Chr == TEXT("c2020") ? TEXT("body_dust_burst_lg_01") : TEXT("body_dust_burst_med_01"); else if (bKnee && !bWet) K = TEXT("knee_dust_burst_med_01");
	else if (G.StartsWith(TEXT("stone"))) K = TEXT("footstep_") + G; else if (bWet) K = G == TEXT("blood_ankle") ? FString(TEXT("footstep_blood_ankle_deep")) : G == TEXT("water_ankle") ? FString(TEXT("footstep_water_puddle")) : TEXT("footstep_") + G; else if (G == TEXT("wood")) K = TEXT("footstep_wood"); else if (G == TEXT("rotted_wood")) K = TEXT("footstep_wood_rotten"); else if (G == TEXT("mud") || G == TEXT("snow") || G == TEXT("lava")) K = TEXT("footstep_") + G; else if (G == TEXT("earth") || G == TEXT("gravel") || G == TEXT("sand") || G == TEXT("grass")) K = TEXT("footstep_earth"); else return;
	if (K.StartsWith(TEXT("footstep"))) K += bHard ? TEXT("_dry_hard") : TEXT("_dry_soft"); Play(F, K, H.ImpactPoint, FRotator(0, F->GetActorRotation().Yaw - 90, 0));
}

void ADsField::Clip(ADsFighter* F, double T0, double T1, int32 Key)
{
	if (!F || T1 <= T0) return; if (ADsField* Me = Of(F); Me && Me->RoomBlows.Num()) Me->RoomHit(F->Chr + FString::FromInt(Key), T0, T1); if (const TArray<FVector2f>* Sw = GSwing.Find(F->Chr + FString::FromInt(Key))) for (const FVector2f& X : *Sw) if (T1 >= X.X && T0 <= X.X + X.Y) { DsGive::Swing(F, float(X.X + X.Y - T1)); if (ADsField* Me = Of(F)) Me->Trail(F, float(T1 - T0)); }
	const TArray<FDsClipFx>* L = GClip.Find(F->Chr + FString::FromInt(Key)); if (!L && Key < 10000 && F->StabFam > 0) L = GClip.Find(F->Chr + FString::FromInt(F->StabFam * 10000 + Key));   if (F->StabFam > 0 && Key < 10000 && T0 <= 0.05) UE_LOG(LogTemp, Display, TEXT("Ds: stabbed %s clip %d with weapon kind %d: %d blood events"), *F->Chr, Key, F->StabFam, L ? L->Num() : -1); if (!L) return; USkeletalMeshComponent* M = F->GetMesh();
	for (const FDsClipFx& X : *L) if (X.T >= T0 && X.T < T1) { if (X.Kit[0] == '@') { F->Give(X.Kit); continue; }
		if (X.Hang.bOn && !(X.Kit.StartsWith(TEXT("decal:")) && F->IsPlayerControlled() && Ds::Save.bSoulForm) && (X.Hang.Bone.IsNone() || M->DoesSocketExist(X.Hang.Bone))) { PlayHung(F, X.Kit, X.Hang, Key, X.T); continue; }
		if (X.Kit.StartsWith(TEXT("shake:"))) { TArray<FString> Q; X.Kit.ParseIntoArray(Q, TEXT(":")); if (Q.Num() < 3) continue; const FDsShakeDef* Sd = GShakeDef.Find(Q[1]); if (!Sd) continue; FDsShakeOn S; S.D = *Sd; S.Len = FMath::Max(0.05f, FCString::Atof(*Q[2])); S.T0 = F->GetWorld()->GetTimeSeconds(); S.Bone = !X.Bone.IsNone() && M->DoesSocketExist(X.Bone) ? X.Bone : NAME_None; S.On = M; S.At = S.Bone.IsNone() ? F->GetActorLocation() : M->GetSocketLocation(S.Bone); S.Ph = FVector(FMath::FRand(), FMath::FRand(), FMath::FRand()) * 2 * PI; GShakes.Add(S); continue; } if (X.Kit.StartsWith(TEXT("decal:")) && F->IsPlayerControlled() && Ds::Save.bSoulForm) continue;
		FName Bn = X.Bone; if (!Bn.IsNone() && !M->DoesSocketExist(Bn) && X.Bone.ToString().StartsWith(TEXT("VFX_Blood"))) Bn = TEXT("chest");
		if (const FString Bs = Bn.ToString(); Bs.StartsWith(TEXT("dmy")) && Bs.Len() > 3 && FChar::IsDigit(Bs[3])) if (const ADsEnemy* En = ::Cast<ADsEnemy>(F)) if (const auto* Pt = En->Dmy.Find(FCString::Atoi(*Bs + 3))) {   const FVector Dp = M->GetSocketTransform(Pt->Key).TransformPositionNoScale(Pt->Value); const int32 Nd = Play(F, X.Kit, Dp, FRotator(0, F->GetActorRotation().Yaw - 90, 0)); static const bool bDmyLog = FParse::Param(FCommandLine::Get(), TEXT("ClipLog")); if (bDmyLog) UE_LOG(LogTemp, Display, TEXT("Ds: %s gives off %s in clip %d at %.3f s on %s, %s: %d"), *F->Chr, *X.Kit, Key, X.T, *Bs, *Dp.ToCompactString(), Nd); continue; }
		const bool bB = !Bn.IsNone() && M->DoesSocketExist(Bn); FVector At = bB ? M->GetSocketLocation(Bn) : F->RHand && F->RHand->GetStaticMesh() ? F->RHand->Bounds.Origin : F->GetActorLocation(); FHitResult H; if (DsFloorUnder(F, FVector(At.X, At.Y, F->GetActorLocation().Z - F->GetSimpleCollisionHalfHeight()), H)) At = FVector(At.X, At.Y, bB ? At.Z : H.ImpactPoint.Z); const int32 Nr = Play(F, X.Kit, At, FRotator(0, F->GetActorRotation().Yaw - 90, 0), bB ? M : nullptr, bB ? Bn : NAME_None); static const bool bClipLog = FParse::Param(FCommandLine::Get(), TEXT("ClipLog")); if (bClipLog) UE_LOG(LogTemp, Display, TEXT("Ds: %s gives off %s in clip %d at %.3f s on %s, %s: %d"), *F->Chr, *X.Kit, Key, X.T, bB ? *Bn.ToString() : TEXT("-"), *At.ToCompactString(), Nr); }
}

ADsField::FHang ADsField::Hung(const FString& Row)
{
	static TMap<FString, FHang> All; static bool bRead = false;
	if (!bRead)
	{
		bRead = true; TArray<FString> L; if (!FParse::Param(FCommandLine::Get(), TEXT("OldHang"))) FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/fxframe.txt")));
		for (const FString& S : L)
		{

			TArray<FString> W; S.ParseIntoArray(W, TEXT(" ")); if (W.Num() < 14 || W[0] != TEXT("A")) continue; auto G = [&W](int32 q) { return FCString::Atod(*W[q]); };
			FHang H; H.bOn = true; H.Bone = W[6] == TEXT("-") ? NAME_None : FName(*W[6]); H.Off = FVector(G(7), G(8), G(9)); H.Turn = FQuat(G(10), G(11), G(12), G(13)).GetNormalized(); H.bPlace = W.IsValidIndex(14); All.Add(FString::Join(TArrayView<const FString>(W.GetData() + 1, 5), TEXT(" ")), H);
		}
		UE_LOG(LogTemp, Display, TEXT("Ds: %d effects of clips with a place and a turn of their own"), All.Num());
	}
	const FHang* H = All.Find(Row); return H ? *H : FHang();
}

static void DsDecal(UWorld* W, const FString& Obj, const FVector& At, const FQuat& Tu);
int32 ADsField::PlayHung(ADsFighter* F, const FString& Kit, const FHang& H, int32 Clip, double T)
{
	USkeletalMeshComponent* M = F ? F->GetMesh() : nullptr; if (!M) return 0; const bool bB = !H.Bone.IsNone(); const FTransform B = bB ? M->GetSocketTransform(H.Bone) : M->GetComponentTransform();
	const FVector At = B.TransformPositionNoScale(H.Off * M->GetComponentScale().X); const FQuat Q = (H.bPlace ? M->GetComponentQuat() : B.GetRotation()) * H.Turn; int32 Nr = 0;
	if (Kit.StartsWith(TEXT("decal:"))) DsDecal(F->GetWorld(), Kit.Mid(6), At, Q); else { Nr = Play(F, Kit, At, Q.Rotator(), M, H.Bone); if (ADsField* Me = Nr ? Of(F) : nullptr) { if (H.bPlace) Me->Upright.Add(Nr, Q); if (FLive* L = Me->Lives.Find(Nr)) { L->Feet = M->GetComponentLocation().Z; L->bFeet = true; } } }
	  static const bool bClipLog = FParse::Param(FCommandLine::Get(), TEXT("ClipLog"));
	if (bClipLog) { const FVector U = Q.GetAxisZ(), A = Q.GetAxisY(); UE_LOG(LogTemp, Display, TEXT("Ds: %s gives off %s in clip %d at %.3f s on %s, %s: %d, up %.3f %.3f %.3f ahead %.3f %.3f %.3f body %.1f %.1f %.1f yaw %.1f"), *F->Chr, *Kit, Clip, T, bB ? *H.Bone.ToString() : TEXT("-"), *At.ToCompactString(), Nr, U.X, U.Y, U.Z, A.X, A.Y, A.Z, M->GetComponentLocation().X, M->GetComponentLocation().Y, M->GetComponentLocation().Z, M->GetComponentRotation().Yaw); }
	return Nr;
}

static constexpr int32 GDots = 1500; static constexpr float GLump = 8;
void ADsField::Trail(ADsFighter* F, float Dt)
{
	const bool bMan = F->Chr == TEXT("knight"); const FDsEdge* G = bMan ? nullptr : GEdge.Find(F->Chr); UStaticMeshComponent* Held = nullptr;
	if (bMan)
	{
		Held = F->Cur % 10000 >= 5000 && F->Cur % 10000 < 5300 ? F->LHand : F->RHand; if (!Held || !Held->GetStaticMesh() || !Held->IsVisible()) return; const FString Nm = Held->GetStaticMesh()->GetName().ToLower(); G = GEdge.Find(Nm);
		if (!G) { TArray<FVector3f> Es; float Mu = 0; FVector3f Th(2, 2, 1); if (!DsGive::EdgesOf(Nm, Es, Mu, Th) || Es.Num() < 2) return; FDsEdge& N = GEdge.Add(Nm); N.bHuge = false; N.Mult = Mu; N.Half = FVector(Th.X, Th.Z, Th.Y); for (const FVector3f& Q : Es) N.E.Add(FVector(Q)); G = &N; }
	}
	if (!G || G->E.Num() < 2 || (!bMan && !F->Reach.Num())) return; FBlade* Bd = Blades.FindByPredicate([F](const FBlade& X) { return X.Of == F; });
	if (!Bd) { Bd = Blades.FindByPredicate([this](const FBlade& X) { return !X.Of.IsValid() || Now - X.Last > 1; }); if (!Bd) Bd = &Blades.AddDefaulted_GetRef(); const TWeakObjectPtr<UProceduralMeshComponent> Keep = Bd->bHuge == G->bHuge ? Bd->C : nullptr; *Bd = FBlade(); Bd->C = Keep; Bd->Of = F; Bd->bHuge = G->bHuge; Bd->Dots.Init({ FVector::ZeroVector, -9, 0 }, GDots); }
	const FName Bn = bMan ? NAME_None : F->Reach[0].Key; const FTransform T = bMan ? FTransform(Held->GetComponentQuat(), Held->GetComponentLocation()) : FTransform(F->GetMesh()->GetBoneQuaternion(Bn), F->GetMesh()->GetBoneLocation(Bn)); TArray<FVector> Is; for (const FVector& E : G->E) Is.Add(T.TransformPosition(E));
	if (Now - Bd->Last > 0.1 || Bd->Was.Num() != Is.Num()) { Bd->Was = Is; static TSet<FString> Told; if (!Told.Contains(F->Chr)) { Told.Add(F->Chr); UE_LOG(LogTemp, Display, TEXT("Ds: trail of %s: edge %s to %s, %.2f"), *F->Chr, *G->E[0].ToString(), *G->E[1].ToString(), G->Mult); } }
	Bd->Debt += Dt * 1e5 * G->Mult / GLump; const TArray<int32>* Cf = Conf.Find(G->bHuge ? TEXT("g:sword_swing_huge") : TEXT("g:sword_swing")); if (!Cf || !Cf->Num()) return; const FEm& E = Ems[Cf->Last()];
	for (; Bd->Debt >= 1; Bd->Debt -= 1)
	{
		const int32 K = FMath::RandRange(0, Is.Num() / 2 - 1) * 2; const double Ba = FMath::FRand(), U = FMath::FRand(); const FVector J(FMath::FRandRange(-1.0, 1.0) * G->Half.X, FMath::FRandRange(-1.0, 1.0) * G->Half.Y, FMath::FRandRange(-1.0, 1.0) * G->Half.Z);
		Bd->Dots[Bd->Next] = { FMath::Lerp(FMath::Lerp(Bd->Was[K], Bd->Was[K + 1], U), FMath::Lerp(Is[K], Is[K + 1], U), Ba) + T.TransformVectorNoScale(J), Now - Dt * (1 - Ba), FMath::FRandRange(E.L0, E.L1) }; Bd->Next = (Bd->Next + 1) % GDots;
	}
	Bd->Was = Is; Bd->Last = Now; Bd->At = T.GetLocation();
}

void ADsField::DrawTrails(const FVector& Eye, const FRotationMatrix& View)
{
	static const TArray<FColor> NoC; static const TArray<FProcMeshTangent> NoT; const FVector VR = View.GetUnitAxis(EAxis::Y), VU = View.GetUnitAxis(EAxis::Z);
	static const float Test = [] { float V = 1; FParse::Value(FCommandLine::Get(), TEXT("-TrailTest="), V); return V; }();
	for (FBlade& Bl : Blades)
	{
		UProceduralMeshComponent* M = Bl.C.Get(); const double Ds = FVector::Dist(Bl.At, Eye) / 100; const bool bOn = Now - Bl.Last < 0.2 && Ds < 100; if (!bOn) { if (M && M->IsVisible()) M->SetVisibility(false); continue; }
		const TArray<int32>* Cf = Conf.Find(Bl.bHuge ? TEXT("g:sword_swing_huge") : TEXT("g:sword_swing")); if (!Cf || !Cf->Num()) return; const FEm& E = Ems[Cf->Last()]; const bool bNew = !M;
		if (bNew)
		{
			M = NewObject<UProceduralMeshComponent>(this); M->SetupAttachment(RootComponent); M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->CastShadow = false; M->bVisibleInRayTracing = false; M->SetAffectDistanceFieldLighting(false); M->bUseAsyncCooking = true; M->RegisterComponent(); Bl.C = M;
			UMaterialInstanceDynamic* Mi = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ds/fxp/M_fxp_self.M_fxp_self")), M); if (UTexture2D* Tx = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Ds/fxp/T_%s.T_%s"), *E.Tex, *E.Tex))) Mi->SetTextureParameterValue(TEXT("Tex"), Tx); Mi->SetVectorParameterValue(TEXT("Grid"), FLinearColor(1, 1, 0, 1)); Mi->SetScalarParameterValue(TEXT("Soft"), 2); M->SetMaterial(0, Mi);
		}

		const float Dim = float(Ds < 3 ? FMath::Lerp(0.24, 0.43, FMath::Clamp((Ds - 1.5) / 1.5, 0.0, 1.0)) : FMath::Lerp(0.43, 1.0, FMath::Clamp((Ds - 3) / 3, 0.0, 1.0))) * GLump;
		M->SetVisibility(true); M->SetWorldTransform(FTransform(Bl.At)); Pos.Init(FVector::ZeroVector, GDots * 4); Nor.Init(FVector::UpVector, GDots * 4); A.Init(FVector2D::ZeroVector, GDots * 4); B = C2 = D = A; int32 Seen = 0;
		for (int32 I = 0; I < GDots; ++I)
		{
			const FDot& X = Bl.Dots[I]; const float T = X.Life > 0 ? float((Now - X.Born) / X.Life) : 2; if (T < 0 || T >= 1) continue; int32 K = 0; while (K + 1 < E.K.Num() && E.K[K + 1].T < T) ++K; const FKey& P = E.K[K]; const FKey& Q = E.K[FMath::Min(K + 1, E.K.Num() - 1)]; const float U = Q.T > P.T ? FMath::Clamp((T - P.T) / (Q.T - P.T), 0.f, 1.f) : 0;
			const float Wd = FMath::Lerp(P.W, Q.W, U) * 0.5f, Ht = FMath::Lerp(P.H, Q.H, U) * 0.5f, Op = FMath::Lerp(P.Op, Q.Op, U) * Dim; FVector3f Rgb = FMath::Lerp(P.Rgb, Q.Rgb, U) * Self * Test; const float Mx = Rgb.GetMax(); if (Mx > Cap) Rgb *= Cap / Mx; const FVector W = X.P - Bl.At; ++Seen;
			for (int32 c = 0; c < 4; ++c) { const int32 q = I * 4 + c; const bool r = c == 1 || c == 2, d = c >= 2; Pos[q] = W + VR * (r ? Wd : -Wd) + VU * (d ? -Ht : Ht); A[q] = FVector2D(r, d); B[q] = FVector2D(0, E.Add); C2[q] = FVector2D(Rgb.X, Rgb.Y); D[q] = FVector2D(Rgb.Z, Op); }
		}
		Shown += Seen; if (bNew) { TArray<int32> Ix; for (int32 I = 0; I < GDots; ++I) Ix.Append({ I * 4, I * 4 + 1, I * 4 + 2, I * 4, I * 4 + 2, I * 4 + 3 }); M->CreateMeshSection(0, Pos, Ix, Nor, A, B, C2, D, NoC, NoT, false); } else M->UpdateMeshSection(0, Pos, Nor, A, B, C2, D, NoC, NoT);
	}
}

void ADsField::Struck(ADsFighter* V, ADsFighter* By, const FString& Blow, const FVector& At, const FVector& From, bool bBlocked)
{
	if (!V || Blow.IsEmpty()) return; const FVector N2 = (From - V->GetActorLocation()).GetSafeNormal2D(); if (bBlocked) { Hit(V, TEXT("armour56"), Blow, At, N2); return; }
	Hit(V, FString::Printf(TEXT("armour%d"), V->Made()), Blow, At, N2); const FString Who = V->Chr == TEXT("knight") ? TEXT("blood0") : TEXT("blood") + V->Chr.Mid(1); const ADsField* F = Of(V); Hit(V, F && F->Hits.Contains(Who + TEXT("|") + Blow) ? Who : TEXT("blood0"), Blow, At, N2);
}

static const TArray<int32>& DsBoneVerts(USkeletalMeshComponent* Sk, FSkeletalMeshLODRenderData& Ld, FSkinWeightVertexBuffer& Wb, FName Bone)
{
	static TMap<TPair<const void*, FName>, TArray<int32>> Cache; const TPair<const void*, FName> Key(Sk->GetSkeletalMeshAsset(), Bone); if (const TArray<int32>* F = Cache.Find(Key)) return *F;
	TArray<int32>& O = Cache.Add(Key); const int32 Bi = Sk->GetBoneIndex(Bone);

	if (Bi == INDEX_NONE) { const TArray<FSkeletalMaterial>& Ms = Sk->GetSkeletalMeshAsset()->GetMaterials(); for (const FSkelMeshRenderSection& Sc : Ld.RenderSections) if (Ms.IsValidIndex(Sc.MaterialIndex) && (Ms[Sc.MaterialIndex].MaterialSlotName.ToString().Contains(Bone.ToString()) || (Ms[Sc.MaterialIndex].MaterialInterface && Ms[Sc.MaterialIndex].MaterialInterface->GetName().Contains(Bone.ToString())))) for (uint32 V = Sc.BaseVertexIndex; V < Sc.BaseVertexIndex + Sc.NumVertices; ++V) O.Add(int32(V));
		UE_LOG(LogTemp, Display, TEXT("Ds: %d vertices in the part %s"), O.Num(), *Bone.ToString()); if (!O.Num()) for (const FSkelMeshRenderSection& Sc : Ld.RenderSections) UE_LOG(LogTemp, Display, TEXT("Ds:   section mat %d slot %s mat %s verts %d"), Sc.MaterialIndex, Ms.IsValidIndex(Sc.MaterialIndex) ? *Ms[Sc.MaterialIndex].MaterialSlotName.ToString() : TEXT("?"), Ms.IsValidIndex(Sc.MaterialIndex) && Ms[Sc.MaterialIndex].MaterialInterface ? *Ms[Sc.MaterialIndex].MaterialInterface->GetName() : TEXT("?"), Sc.NumVertices); return O; }
	for (const FSkelMeshRenderSection& Sc : Ld.RenderSections) for (uint32 V = Sc.BaseVertexIndex; V < Sc.BaseVertexIndex + Sc.NumVertices; ++V)
	{
		int32 Best = -1; uint16 Bw = 0; for (uint32 Inf = 0; Inf < Wb.GetMaxBoneInfluences(); ++Inf) { const uint16 W = Wb.GetBoneWeight(V, Inf); if (W > Bw) { Bw = W; Best = Wb.GetBoneIndex(V, Inf); } }
		if (Best >= 0 && Sc.BoneMap.IsValidIndex(Best) && Sc.BoneMap[Best] == Bi) O.Add(int32(V));
	}
	UE_LOG(LogTemp, Display, TEXT("Ds: %d vertices follow %s"), O.Num(), *Bone.ToString()); return O;
}

void ADsField::NearWays(const FWay& Wy, const FVector3f& P, FNear& O) const
{
	float Dq[4] = { 1e18f, 1e18f, 1e18f, 1e18f }; O = FNear(); for (int32 K = 0; K < Wy.K; ++K) { const float Q = FVector3f::DistSquared(Wy.At[K], P); if (Q >= Dq[3]) continue; int32 j = 3; while (j > 0 && Q < Dq[j - 1]) { Dq[j] = Dq[j - 1]; O.K[j] = O.K[j - 1]; --j; } Dq[j] = Q; O.K[j] = K; }
	float S = 0; for (int32 j = 0; j < 4; ++j) if (O.K[j] >= 0) S += O.W[j] = 1 / FMath::Max(1.f, Dq[j]); for (float& W : O.W) W /= FMath::Max(S, 1e-9f);
}

void ADsField::Weave(const FWay& Wy, int32 I, double Bt, FWoven& O)
{
	const int32 Sd = Wy.Side, Al = Wy.Row / Sd, Rows = Wy.K / Wy.Row; const double Sp = Wy.Born[Wy.K - 1] - Wy.Born[0]; double Ph = FMath::Max(0.0, Bt - (Wy.bAged ? Wy.Born[0] : 0.f));
	if (Wy.bAged) Ph = FMath::Min(Ph, Sp); else { Ph = FMath::Fmod(Ph, 2 * Sp); if (Ph > Sp) Ph = 2 * Sp - Ph; }
	const double S = Ph / Sp * (Rows - 1); const int32 a = FMath::Clamp(int32(S), 0, Rows - 2); const float u = FMath::Clamp(float(S - a), 0.f, 1.f);
	uint32 H = (uint32(I) ^ uint32(FMath::Max(0.0, Bt) * 7919.0)) * 2654435761u; const float X = float(H >> 8) / 16777216.f * (Al - 1); const int32 b = FMath::Clamp(int32(X), 0, Al - 2); const float v = X - b;
	H = (H ^ (H >> 15)) * 2246822519u; const float Y = float(H >> 8) / 16777216.f * Sd; const int32 c = FMath::Clamp(int32(Y), 0, Sd - 1); const float w = Y - c; O.N = 0;
	const bool bMix = Sd > 1 && !Wy.bApart; for (int32 k = 0; k < (bMix ? 8 : 4); ++k) { const int32 c2 = bMix && (k & 4) ? (c + 1) % Sd : c; O.K[O.N] = ((a + ((k & 2) >> 1)) * Al + b + (k & 1)) * Sd + c2; O.W[O.N] = ((k & 2) ? u : 1 - u) * ((k & 1) ? v : 1 - v) * (bMix ? ((k & 4) ? w : 1 - w) : 1.f); ++O.N; }
}

void ADsField::Kinship(FWay& Wy)
{
	const int32 K = Wy.K, M = Wy.M; if (K < 8 || M < 4 || Wy.V.Num() < K * M * 9) return; Wy.Kin.SetNum(K); const int32 At[3] = { M / 4, M / 2, M - 1 };
	auto P = [&Wy, M](int32 k, int32 m) { const float* V = Wy.V.GetData() + (k * M + m) * 9; return FVector3f(V[0], V[1], V[2]); };
	for (int32 k = 0; k < K; ++k)
	{
		float D[2] = { 1e30f, 1e30f }; int32 B[2] = { k, k };
		for (int32 q = 0; q < K; ++q) if (q != k) { float S = FMath::Square((Wy.Born[q] - Wy.Born[k]) * 400) + FMath::Square((Wy.Life[q] - Wy.Life[k]) * 60); for (const int32 m : At) S += FVector3f::DistSquared(P(q, m), P(k, m)); if (S < D[0]) { D[1] = D[0]; B[1] = B[0]; D[0] = S; B[0] = q; } else if (S < D[1]) { D[1] = S; B[1] = q; } }
		Wy.Kin[k] = FIntPoint(B[0], B[1]);
	}
}

int32 ADsField::WayOf(const FEm& E, int32 I, double& Bt, float& Life) const
{
	if (Ways.IsValidIndex(E.Way) && Ways[E.Way].De.IsValid()) { const FDsDense& De = *Ways[E.Way].De; const int32 Nd = De.Born.Num(), K = E.N == Nd ? FMath::Min(I, Nd - 1) : int32(int64(I) * Nd / FMath::Max(1, E.N)) % Nd; Bt = De.Born[K]; Life = FMath::Max(0.01f, float(De.First[K + 1] - De.First[K] - 1) / De.Kps); return K; }

	if (!Ways.IsValidIndex(E.Way)) return -1; const FWay& Wy = Ways[E.Way]; if (Wy.K <= 0 || Wy.Born.Num() < Wy.K) return -1;
	if (Wy.Flow > 0) { const int32 N2 = FMath::Max(1, 2 * Wy.K - 2); int32 q = int32(FMath::Fmod(FMath::Max(0.0, Bt) / Wy.Flow, double(N2))); if (q >= Wy.K) q = N2 - q; q = FMath::Clamp(q, 0, Wy.K - 1); Life = FMath::Max(0.01f, Wy.Life[q]); return q; }
	if (Wy.Row > 1) { FWoven Nw; Weave(Wy, I, Bt, Nw); int32 q = 0; float L = 0; for (int32 k = 0; k < Nw.N; ++k) { L += Wy.Life[Nw.K[k]] * Nw.W[k]; if (Nw.W[k] > Nw.W[q]) q = k; } Life = FMath::Max(0.01f, L); return Nw.K[q]; }
	if (Wy.bSteady) { const int32 K = int32((uint32(I) * 2654435761u >> 7) % uint32(Wy.K)); Life = FMath::Max(0.01f, Wy.Life[K]); return K; }
	if (Wy.bAged) { const int32 Hw = FMath::Max(6, Wy.K / 80); const uint32 Hb = ((uint32(I) * 40503u) ^ uint32(FMath::Max(0.0, Bt) * 1009.0)) * 2654435761u; const int32 K = FMath::Clamp(int32(Algo::LowerBound(Wy.Born, float(Bt))) - Hw + int32((Hb >> 7) % uint32(2 * Hw + 1)), 0, Wy.K - 1); Life = FMath::Max(0.01f, Wy.Life[K]); return K; }
	const int32 N = FMath::Max(E.N, 1); const int32 K = FMath::Clamp(int32(int64(I) * Wy.K / N), 0, Wy.K - 1); const double Own = double(K) * N / Wy.K;
	Bt = Wy.Born[K] + (I - Own) / 40000.0; Life = FMath::Max(0.01f, Wy.Life[K]); return K;
}

static const TArray<TSharedPtr<FDsDense>>& DsDense()
{
	static TArray<TSharedPtr<FDsDense>> All; static bool bRead = false; if (bRead) return All; bRead = true; TArray<uint8> B; if (!FFileHelper::LoadFileToArray(B, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/fxways.bin")), FILEREAD_Silent)) { UE_LOG(LogTemp, Warning, TEXT("Ds: Ds/Data/fxways.bin is not there: effects miss their ways")); return All; }
	int64 O = 0; bool bOk = true; auto Get = [&](void* To, int64 N) { if (N < 0 || O + N > B.Num()) { bOk = false; return; } FMemory::Memcpy(To, B.GetData() + O, N); O += N; }; auto Word = [&]() { uint8 N = 0; Get(&N, 1); ANSICHAR X[256] = {}; if (bOk) Get(X, N); return FString(ANSI_TO_TCHAR(X)); };
	char Mg[4] = {}; uint32 Nb = 0; Get(Mg, 4); Get(&Nb, 4); if (FMemory::Memcmp(Mg, "DSW1", 4) != 0) return All;
	for (uint32 b = 0; b < Nb && bOk; ++b)
	{
		TSharedPtr<FDsDense> D = MakeShared<FDsDense>(); D->Nm = Word(); D->Tex = Word(); uint32 K = 0; Get(&K, 4); Get(&D->Kps, 4); if (!bOk || K > (1u << 22)) break;
		D->Born.SetNumUninitialized(K); Get(D->Born.GetData(), int64(K) * 4); D->First.SetNumUninitialized(K + 1); Get(D->First.GetData(), (int64(K) + 1) * 4); D->Rgb.SetNumUninitialized(K); Get(D->Rgb.GetData(), int64(K) * 12); if (!bOk) break;
		const int64 N = D->First[K]; if (N * 8 > B.Num()) break; D->Q.SetNumUninitialized(N * 3); Get(D->Q.GetData(), N * 6); D->W.SetNumUninitialized(N); Get(D->W.GetData(), N); D->O.SetNumUninitialized(N); Get(D->O.GetData(), N); if (bOk && K) All.Add(D);
	}
	if (!bOk) UE_LOG(LogTemp, Warning, TEXT("Ds: fxways.bin is not whole")); return All;
}

struct FDsPathRec { FString Nm, Tex; int32 Nth = -1, M = 0; bool bSteady = false, bEarly = false, bTurn = false, bAged = false; float Flow = 0; TArray<float> Born, Life, V; TArray<FVector3f> At; float Lit = 1; TConstArrayView<float> Laid;   };
static FArchive& operator<<(FArchive& Ar, FDsPathRec& R) { Ar << R.Nm << R.Tex << R.Nth << R.M << R.bSteady << R.bEarly << R.bTurn << R.bAged << R.Born << R.Life << R.V << R.At << R.Lit; return Ar; }

static void DsStreams(TFunctionRef<void(FDsPathRec&)> Each)
{
	TArray<FString> L; const FString Src = FPaths::ProjectContentDir() / TEXT("Ds/Data/fxstream.txt"); if (FParse::Param(FCommandLine::Get(), TEXT("NoStream")) || !FPaths::FileExists(Src) || !FFileHelper::LoadFileToStringArray(L, *Src)) return; TArray<FDsPathRec> All;
	for (const FString& S : L)
	{
		TArray<FString> W; S.ParseIntoArrayWS(W); if (W.Num() < 3) continue; const TCHAR C = W[0][0];
		if (C == TCHAR('P') && W.Num() > 5) { FDsPathRec& R = All.AddDefaulted_GetRef(); FString Tl; if (!W[1].Split(TEXT("#"), &R.Nm, &Tl)) R.Nm = W[1]; else R.Nth = FCString::Atoi(*Tl); R.Tex = W[2]; R.M = FCString::Atoi(*W[4]); R.Flow = FCString::Atof(*W[5]); }
		else if (C == TCHAR('p') && All.Num()) { FDsPathRec& R = All.Last(); R.Born.Add(0); R.Life.Add(FCString::Atof(*W[1])); for (int32 q = 2; q < W.Num(); ++q) R.V.Add(FCString::Atof(*W[q])); }
	}
	for (FDsPathRec& R : All) if (R.M > 1 && R.Flow > 0 && R.V.Num() == R.Born.Num() * R.M * 9) Each(R);
	UE_LOG(LogTemp, Display, TEXT("Ds: %d layers stream behind what flies"), All.Num());
}

static bool DsReadPaths(TFunctionRef<void(FDsPathRec&)> Each)
{
	const FString Src = FPaths::ProjectContentDir() / TEXT("Ds/Data/fxpath.txt"), Bin = FPaths::ProjectSavedDir() / TEXT("DsCache/fxpath.bin"); IFileManager& Fm = IFileManager::Get();
	const int64 Size = Fm.FileSize(*Src); if (Size < 0) { UE_LOG(LogTemp, Warning, TEXT("Ds: Ds/Data/fxpath.txt is not there: effects miss their ways")); return false; } int64 Time = Fm.GetTimeStamp(*Src).GetTicks(); const uint32 Magic = 0x50465344u, Ver = 4;

	static IMappedFileHandle* Whole = nullptr; static IMappedFileRegion* Lie = nullptr;
	auto Kept = [&]() -> bool
	{
		if (!Lie) { FOpenMappedResult Op = FPlatformFileManager::Get().GetPlatformFile().OpenMappedEx(*Bin); if (!Op.HasValue()) return false; Whole = Op.StealValue().Release(); Lie = Whole ? Whole->MapRegion() : nullptr; if (!Lie || !Lie->GetMappedPtr()) { delete Lie; delete Whole; Lie = nullptr; Whole = nullptr; return false; } }
		const uint8* const B = Lie->GetMappedPtr(); FMemoryReaderView Ar(TArrayView<const uint8>(B, (int32)FMath::Min<int64>(Lie->GetMappedSize(), MAX_int32))); uint32 Mg = 0, Vr = 0; int64 Sz = -1, Tm = -1; int32 N = -1; Ar << Mg << Vr << Sz << Tm << N; TArray<FDsPathRec> All;
		bool bOk = !Ar.IsError() && Mg == Magic && Vr == Ver && Sz == Size && Tm == Time && N >= 0 && N < (1 << 24); if (bOk) All.SetNum(N);
		for (int32 i = 0; i < N && bOk; ++i) { FDsPathRec& R = All[i]; Ar << R.Nm << R.Tex << R.Nth << R.M << R.bSteady << R.bEarly << R.bTurn << R.bAged << R.Born << R.Life; int32 Nv = 0; Ar << Nv; const int64 At = Ar.Tell(); if (Ar.IsError() || Nv < 0 || At + int64(Nv) * 4 > Ar.TotalSize()) { bOk = false; break; } R.Laid = TConstArrayView<float>((const float*)(B + At), Nv); Ar.Seek(At + int64(Nv) * 4); Ar << R.At << R.Lit; bOk = !Ar.IsError(); }
		if (!bOk || Ar.Tell() != Ar.TotalSize()) { delete Lie; delete Whole; Lie = nullptr; Whole = nullptr; return false; }
		for (FDsPathRec& R : All) Each(R); return true;
	};
	if (Kept()) return true;
	TArray<FDsPathRec> All;
	{
		TArray<FString> Pl; if (!FFileHelper::LoadFileToStringArray(Pl, *Src)) return false; int32 Wi = -1;
		for (const FString& S : Pl)
		{
			TArray<FString> W; S.ParseIntoArray(W, TEXT(" ")); if (W.Num() < 2) continue;
			if (W[0].Equals(TEXT("P"), ESearchCase::CaseSensitive) && W.Num() >= 5) {   FDsPathRec& R = All.AddDefaulted_GetRef(); R.Nm = W[1]; { FString Hd, Tl; if (R.Nm.Split(TEXT("#"), &Hd, &Tl)) { R.Nm = Hd; R.Nth = FCString::Atoi(*Tl); } }
				R.Tex = W[2]; R.M = FCString::Atoi(*W[4]); R.bSteady = W.Num() > 5 && W[5] == TEXT("steady"); R.bEarly = W.Num() > 5 && W[5] == TEXT("early"); R.bAged = W.Num() > 5 && W[5] == TEXT("aged"); R.bTurn = W.Num() > 5 && W.Last() == TEXT("turn"); if (W.Num() > 6 && W[5] == TEXT("near")) R.Lit = FCString::Atof(*W[6]); Wi = All.Num() - 1; }
			else if (W[0].Equals(TEXT("a"), ESearchCase::CaseSensitive) && Wi >= 0 && W.Num() >= 4) All[Wi].At.Add(FVector3f(FCString::Atof(*W[1]), FCString::Atof(*W[2]), FCString::Atof(*W[3])));
			else if (W[0].Equals(TEXT("p"), ESearchCase::CaseSensitive) && Wi >= 0) { FDsPathRec& Wy = All[Wi]; Wy.Born.Add(FCString::Atof(*W[1])); Wy.Life.Add(W.IsValidIndex(2) ? FCString::Atof(*W[2]) : 0.f); for (int32 q = 3; q < W.Num(); ++q) Wy.V.Add(FCString::Atof(*W[q])); }
		}
	}
	Fm.MakeDirectory(*FPaths::GetPath(Bin), true);
	if (TUniquePtr<FArchive> Ar = TUniquePtr<FArchive>(Fm.CreateFileWriter(*Bin)))
	{
		uint32 Mg = Magic, Vr = Ver; int64 Sz = Size, Tm = Time; int32 N = All.Num(); *Ar << Mg << Vr << Sz << Tm << N; for (FDsPathRec& R : All) *Ar << R;
		const bool bOk = Ar->Close(); Ar.Reset(); if (!bOk) Fm.Delete(*Bin, false, false, true); else UE_LOG(LogTemp, Display, TEXT("Ds: fxpath.txt parsed once, %d records kept in %s"), N, *Bin);
		if (bOk && Kept()) return true;
	}
	for (FDsPathRec& R : All) Each(R); return true;
}

void ADsField::FarDoors(const UDsParts* Pa, const FVector& Eye)
{
	for (FGate& G : Doors) { bool b = false; if (FVector::DistSquared(G.At, Eye) > FMath::Square(5000.0)) { if (!G.bAsked) { G.bAsked = true; Pa->Beside(G.At, 500, G.Near); } b = G.Near.Num() && !Pa->AnyDrawn(G.Near); } G.bGone = b; }
}
void ADsField::SmoothFire()
{
	struct FHow { const TCHAR* Set; const TCHAR* Tex; float Big, Op, Cool; };
	static const FHow How[] = {
		{ TEXT("magic_flametoss_projectile_effect_021313"), TEXT("gradient_circle"), 3.f, 0.16f, 1.35f },
		{ TEXT("magic_fireball_body_effect_021616"), TEXT("gradient_circle"), 2.6f, 0.26f, 1.35f },
		{ TEXT("magic_fireball_body_effect_021616"), TEXT("fire03"), 1.5f, 0.6f, 1.f },
		{ TEXT("magic_firespray_projectile_effect_021515"), TEXT("gradient_circle"), 3.4f, 0.14f, 1.35f },
		{ TEXT("magic_ignite_projectile_effect_021414"), TEXT("fire03"), 2.5f, 0.11f, 1.6f },
		{ TEXT("magic_ignite_projectile_effect_021414"), TEXT("speckle"), 1.8f, 0.08f, 1.6f },
		{ nullptr, nullptr, 0, 0, 0 } };
	for (const FHow& H : How) if (H.Tex) if (const TArray<int32>* C = Conf.Find(FString(TEXT("g:")) + H.Set)) for (int32 I : *C) if (Ems.IsValidIndex(I) && Ems[I].Tex.StartsWith(H.Tex) && !Ems[I].bWith) Ems[I].Smooth = FVector4f(H.Big, H.Op, H.Cool, 1);
	const TArray<int32>* Comet = Conf.Find(TEXT("g:flametoss_projectile_01_2x16")); FKit* Ball = Kits.Find(TEXT("magic_fireball_projectile_f021616"));
	if (Comet && Comet->Num() && Ball && !Conf.Contains(TEXT("g:own_fireball_tail")))
	{
		FEm E = Ems[(*Comet)[0]]; for (FKey& K : E.K) { K.W *= 0.95f; K.H *= 3.f; K.Op *= 0.9f; } const int32 Ix = Ems.Add(E); Conf.Add(TEXT("g:own_fireball_tail")).Add(Ix); Ball->Fx.Add({ TEXT("g:own_fireball_tail"), FVector(0, -178, 0) });
	}
}

void ADsField::LoadPlay()
{

	GClip.Reset(); GSwing.Reset(); GStuff.Reset(); GFly.Reset(); GShakeDef.Reset(); GEdge.Reset();
	TArray<FString> L; FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/fxg.txt"))); { TArray<FString> More; if (FFileHelper::LoadFileToStringArray(More, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/fxmore.txt")))) L.Append(More); More.Reset(); if (FFileHelper::LoadFileToStringArray(More, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/fxg_impact.txt")))) L.Append(More); More.Reset(); if (FFileHelper::LoadFileToStringArray(More, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/fxg_tk.txt")))) L.Append(More); More.Reset(); if (FFileHelper::LoadFileToStringArray(More, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/fxg_all.txt")))) L.Append(More); More.Reset(); if (FFileHelper::LoadFileToStringArray(More, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/fxg_late.txt")))) L.Append(More);       More.Reset(); if (FFileHelper::LoadFileToStringArray(More, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/fxg_scene.txt")))) L.Append(More); More.Reset(); if (FFileHelper::LoadFileToStringArray(More, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/fxg_magic.txt")))) L.Append(More); More.Reset(); if (FFileHelper::LoadFileToStringArray(More, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/fxg_blood.txt")))) L.Append(More); More.Reset(); if (FFileHelper::LoadFileToStringArray(More, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/fxg_shake.txt")))) L.Append(More); } FString Cur; FKit* Kit = nullptr; int32 Nr = 0; TSet<FString> Pics;
	for (const FString& S : L)
	{
		TArray<FString> W; S.ParseIntoArray(W, TEXT(" ")); if (!W.Num()) continue; int32 I = 1; auto F = [&]() { return W.IsValidIndex(I) ? FCString::Atof(*W[I++]) : 0.f; };
		if (W[0] == TEXT("C")) Cur = W[1];
		else if (W[0] == TEXT("E")) { FEm E; DsReadEm(W, E); E.Shade(Cur, W); E.bPlay = true; if (E.Mdl.IsEmpty()) { if (E.Tex != TEXT("~")) Pics.Add(E.Tex); if (E.Join) Pics.Add(E.Tex2); } else if (UObject* Mo = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Ds/fxm/SM_%s.SM_%s"), *E.Mdl, *E.Mdl))) Warm.AddUnique(Mo); Conf.FindOrAdd(Cur).Add(Ems.Add(E)); ++Nr; }
		else if (W[0] == TEXT("G")) { FEm& E = Ems.Last(); E.Rate = F(); E.PerM = F(); E.bAlong = F() > 0; E.bSkin = F() > 0; E.bChild = F() > 0; E.bGhost = F() > 0; E.R0 = F(); E.Rv = F(); const int32 N = F(); for (int32 K = 0; K < N; ++K) { const float X = F(), Y = F(); E.Born.Add(FVector2f(X, Y * E.SweepK)); } E.bParent = F() > 0; }
		else if (W[0] == TEXT("St") && Ems.Num()) Ems.Last().Stride = F();
		else if (W[0] == TEXT("Vs") && Ems.Num()) { FEm& E = Ems.Last(); E.Vs.X = F(); E.Vs.Y = F(); E.Vs.Z = F(); E.bStays = true; }
		else if (W[0] == TEXT("Ag") && Ems.Num()) { FEm& E = Ems.Last(); const int32 Na = F(); for (int32 q = 0; q < Na; ++q) { const float X = F(), Y = F(); E.Ages.Add(FVector2f(X, Y)); } }
		else if ((W[0] == TEXT("Ao") || W[0] == TEXT("Aw")) && Ems.Num()) { TArray<FVector2f>& Q = W[0] == TEXT("Ao") ? Ems.Last().Ao : Ems.Last().Aw; const int32 Na = F(); for (int32 q = 0; q < Na; ++q) { const float X = F(), Y = F(); Q.Add(FVector2f(X, Y)); } }
		else if (W[0] == TEXT("Sw") && Ems.Num()) { FEm& E = Ems.Last(); E.SweepH = F(); const int32 Ns = F(); float Top = 0; for (int32 q = 0; q < Ns; ++q) { const float Sa = F(), Sb = F(), Sc = F(), Sd = F(); E.Sweep.Add(FVector4f(Sa, Sb, Sc, Sd)); Top = FMath::Max(Top, Sb); } E.SweepK = Top / FMath::Max(1e-3f, E.Sweep[0].Y); for (FVector4f& Q : E.Sweep) Q.Y /= Top; E.N = FMath::Min(2500, FMath::RoundToInt(E.N * E.SweepK)); }
		else if (W[0] == TEXT("Z")) Ems.Last().Axis = FCString::Atoi(*W[1]);
		else if (W[0] == TEXT("In") && Ems.Num()) { FEm& E = Ems.Last(); E.In = uint8(F()); E.InR.X = F(); E.InR.Y = F(); E.InE.X = F(); E.InE.Y = F(); const int32 Nq = F(); for (int32 q = 0; q < Nq; ++q) E.LifeQ.Add(F()); if (E.LifeQ.Num() > 1) { E.L0 = E.LifeQ[0]; E.L1 = E.LifeQ.Last(); } if (!E.bSkin || E.Rate <= 0) E.In = 0; }
		else if (W[0] == TEXT("Ar") && Ems.Num()) { FEm& E = Ems.Last(); E.PerA = F(); E.CapA = F(); E.MostA = F(); }
		else if (W[0] == TEXT("Fo") && Ems.Num() && W.Num() > 8) { FEm& E = Ems.Last(); E.FoL = F(); E.FoU = F(); E.Fo.Reset(); while (I < W.Num()) E.Fo.Add(F()); if (E.Fo.Num() != E.FoL + E.FoU + 2 * E.FoL * E.FoU) E.Fo.Reset(); }
		else if (W[0] == TEXT("Fl") && Ems.Num() && W.Num() > 13) { FEm& E = Ems.Last(); E.bFlow = true; for (float& X : E.Fl) X = F(); }
		else if (W[0] == TEXT("On") && Ems.Num()) { FEm& E = Ems.Last(); E.bNor = true; E.NorS.X = F(); E.NorS.Y = F(); E.NorP = F(); E.NorR.X = F(); E.NorR.Y = F(); { const int32 Md = F(); E.bStay = (Md & 1) != 0; E.bHome = (Md & 2) != 0; E.bNorY = (Md & 4) != 0; E.bFlat = (Md & 8) != 0; E.Pull = F(); } const int32 Nk = F(); for (int32 q = 0; q < Nk; ++q) { const float X = F(), Y = F(); E.NorK.Add(FVector2f(X, Y)); } }
		else if (W[0] == TEXT("Mp") && Ems.Num()) { TArray<FVector3f> Q; while (I + 2 < W.Num()) { const float X = F(), Y = F(), Z = F(); Q.Add(FVector3f(X, Y, Z)); } Ems.Last().Msh = Meshes.Add(MoveTemp(Q)); }
		else if (DsMoreEm(W, Ems)) {}
		else if (W[0] == TEXT("Y")) { FEm& E = Ems.Last(); E.bWith = F() > 0; E.Out = F(); }
		else if (W[0] == TEXT("X")) { FEm& E = Ems.Last(); E.Lay = F(); if (E.Lay == 4) { E.Strip.X = F(); E.Strip.Y = F(); E.Strip.Z = F(); E.Strip.W = F(); continue; } auto G = [&]() { const float X = F(), Y = F(), Z = F(); return FVector(X, Y, Z).GetSafeNormal(); }; E.LayN = G(); E.LayX = G(); E.bLocal = F() > 0; E.bThin = F() > 0; }
		else if (W[0] == TEXT("K")) Kit = &Kits.Add(W[1]);
		else if (W[0] == TEXT("F") && Kit) { I = 2; const float X = F(), Y = F(), Z = F(); Kit->Fx.Add({ W[1], FVector(X, Y, Z) }); }
		else if (W[0] == TEXT("P") && Kit && W.Num() > 1)
		{
			I = 2; auto Keys = [&]() { TArray<FVector2f> R; const int32 N = F(); for (int32 K = 0; K < N; ++K) { const float X = F(), Y = F(); R.Add(FVector2f(X, Y)); } return R; };
			if (W[1] == TEXT("turn")) { const float X = F(), Y = F(), Z = F(), Q = F(); Kit->Turn = FQuat(X, Y, Z, Q).GetNormalized(); } else if (W[1] == TEXT("face")) Kit->bEye = true; else if (W[1] == TEXT("body")) Kit->bBody = true; else if (W[1] == TEXT("size")) Kit->Sz = Keys(); else if (W[1] == TEXT("any")) { const float X = F(), Y = F(); Kit->Any = FVector2f(X, Y); } else if (W[1] == TEXT("alpha") && Kit->Fx.Num()) Kit->Al.Add(Kit->Fx.Num() - 1, Keys());
		}
		else if (W[0] == TEXT("I") && Kit) { I = 2; auto G = [&]() { const float X = F(), Y = F(), Z = F(); return FVector(X, Y, Z); }; FKitMark P; P.Kind = W[1]; P.P = G(); P.S = G(); P.Z = G(); P.X = G(); const int32 N = F(); for (int32 K = 0; K < N; ++K) { const float X = F(), Y = F(); P.K.Add(FVector2f(X, Y)); } Kit->M.Add(P); }
		else if (W[0] == TEXT("L") && Kit) { FKitLamp P; auto G = [&]() { const float X = F(), Y = F(), Z = F(); return FVector(X, Y, Z); }; P.P = G(); P.Cd = F(); P.Col = G(); P.R = F(); { const int32 Fl = F(); P.bWave = (Fl & 1) != 0; P.Ref = Fl & 2 ? (Fl & 4 ? 5.f : Fl & 8 ? 12.15f : 7.f) : 0.f; } const int32 N = F(); for (int32 K = 0; K < N; ++K) { const float X = F(), Y = F(); P.K.Add(FVector2f(X, Y)); } Kit->L.Add(P); }
		else if (W[0] == TEXT("Lc") && Kit && Kit->L.Num()) { const int32 N = F(); for (int32 K = 0; K < N; ++K) { const float Tx = F(), Hr = F(), Hg = F(), Hb = F(); Kit->L.Last().Hue.Emplace(Hr, Hg, Hb, Tx); } }
		else if (W[0] == TEXT("LO") && Kit && Kit->L.Num()) { const int32 N = F(); for (int32 K = 0; K < N; ++K) { const float T = F(), X = F(), Y = F(), Z = F(); Kit->L.Last().Go.Add({ T, FVector(X, Y, Z) }); } }
		else if (W[0] == TEXT("LM") && Kit && Kit->L.Num()) { auto Keys = [&]() { TArray<FVector2f> R; const int32 N = F(); for (int32 K = 0; K < N; ++K) { const float X = F(), Y = F(); R.Add(FVector2f(X, Y)); } return R; }; Kit->L.Last().Up = Keys(); Kit->L.Last().Wide = Keys(); }
		else if (W[0] == TEXT("N") || W[0] == TEXT("A")) { const TCHAR Kd = W[0][0]; const int32 Id = F(); GStuff.Add(TPair<TCHAR, int32>(Kd, Id), (int32)F()); }
		else if (W[0] == TEXT("B")) { const int32 Id = F(); FFly Y; Y.Sfx = F(); Y.HitSfx = F(); Y.AccIn = F(); Y.AccOut = F(); Y.VMax = F(); Y.VMin = F(); Y.Up = F(); Y.Of = F(); Y.How = F(); GFly.Add(Id, Y); }
		else if (W[0] == TEXT("Jt") && W.Num() > 4) GSwing.FindOrAdd(W[1] + W[2]).Add(FVector2f(FCString::Atof(*W[3]), FCString::Atof(*W[4])));
		else if (W[0] == TEXT("Be") && W.Num() > 12) { FDsEdge& G = GEdge.Add(W[1]); G.bHuge = W[2] == TEXT("1"); G.Mult = FCString::Atof(*W[3]); auto V = [&W](int32 q) { return FVector(FCString::Atof(*W[q]), FCString::Atof(*W[q + 1]), FCString::Atof(*W[q + 2])); }; G.Half = V(4); for (int32 q = 7; q + 2 < W.Num(); q += 3) G.E.Add(V(q)); }
		else if (W[0] == TEXT("Sk") && W.Num() > 17) { FDsShakeDef& Sd = GShakeDef.Add(W[1]); auto G = [&W](int32 q) { return FCString::Atof(*W[q]); }; Sd.S = G(2); Sd.Ra = FVector(G(3), G(4), G(5)); Sd.Rf = FVector(G(6), G(7), G(8)); Sd.Ta = FVector(G(9), G(10), G(11)); Sd.Tf = FVector(G(12), G(13), G(14)); Sd.MinR = G(15); Sd.MaxR = G(16); Sd.Exp = G(17); }
		else if (W[0] == TEXT("V") && W.Num() > 5) GClip.FindOrAdd(W[1] + W[2]).Add({ FCString::Atof(*W[3]), W[4], W[5] == TEXT("-") ? NAME_None : FName(*W[5]), Hung(FString::Join(TArrayView<const FString>(W.GetData() + 1, 5), TEXT(" "))) });
		else if (W[0] == TEXT("H")) { TArray<FString> X; for (int32 K = 2; K < W.Num(); ++K) X.Add(W[K]); Hits.Add(W[1], X); }
	}

	{ TArray<FString> Fr; int32 Got = 0, Not = 0; if (!FParse::Param(FCommandLine::Get(), TEXT("OldHang"))) FFileHelper::LoadFileToStringArray(Fr, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/fxframe.txt")));
	  for (const FString& S : Fr) if (S.StartsWith(TEXT("W "))) { TArray<FString> W; S.ParseIntoArray(W, TEXT(" ")); if (W.Num() < 7) continue; const TArray<int32>* Cf = Conf.Find(TEXT("g:") + W[1]); const int32 Ix = FCString::Atoi(*W[2]); if (!Cf || !Cf->IsValidIndex(Ix) || Ems[(*Cf)[Ix]].Tex != W[3]) { ++Not; UE_LOG(LogTemp, Warning, TEXT("Ds: %s has no layer %d with the picture %s"), *W[1], Ix, *W[3]); continue; } FEm& E = Ems[(*Cf)[Ix]]; E.Fixed = FCString::Atoi(*W[4]); E.FixAt = FCString::Atof(*W[5]); E.Fall.Reset(); for (int32 q = 7; q + 1 < W.Num(); q += 2) E.Fall.Add(FVector2f(FCString::Atof(*W[q]), FCString::Atof(*W[q + 1]))); ++Got; }
	  UE_LOG(LogTemp, Display, TEXT("Ds: %d effect layers keep a part of their way upright whichever way they are turned, %d rows without their layer"), Got, Not); }

	{ int32 Got = 0; auto Take = [&](FDsPathRec& Rc)
		{ const int32 Was = Got; ON_SCOPE_EXIT { if (Got == Was) UE_LOG(LogTemp, Warning, TEXT("Ds: the measured ways of %s#%d %s have no layer"), *Rc.Nm, Rc.Nth, *Rc.Tex); }; const TArray<int32>* Cf = Conf.Find(Rc.Nm); if (!Cf) Cf = Conf.Find(TEXT("g:") + Rc.Nm); if (Cf) for (int32 Ix : *Cf) if (Ems.IsValidIndex(Ix) && Ems[Ix].Tex == Rc.Tex && Ems[Ix].Way < 0 && (Rc.Nth < 0 || Cf->IndexOfByKey(Ix) == Rc.Nth))
		  { if (Rc.Nm.StartsWith(TEXT("player_death_"))) Ems[Ix].bPelvis = true; else if (Rc.Nm == TEXT("player_warp_in_skinned")) { Ems[Ix].bPelvis = true; Ems[Ix].Pull = 31; } else if (Rc.Nm.StartsWith(TEXT("player_archstone_")) && Rc.Nm.EndsWith(TEXT("teleport_skinned"))) { Ems[Ix].bPelvis = true; Ems[Ix].Pull = 31; Ems[Ix].PelLag = Rc.Nm.Contains(TEXT("shard")) ? 0.f : 1.12f; } Ems[Ix].Way = Ways.Num(); FWay& Wy = Ways.AddDefaulted_GetRef(); Wy.M = Rc.M; Wy.bSteady = Rc.bSteady; Wy.bAged = Rc.bAged; Wy.bEarly = Rc.bEarly; Wy.bTurn = Rc.bTurn && Rc.M >= 7; Wy.K = Rc.Born.Num(); Wy.Born = MoveTemp(Rc.Born); Wy.Life = MoveTemp(Rc.Life); if (Rc.Laid.Num()) Wy.V = Rc.Laid; else { Wy.Own = MoveTemp(Rc.V); Wy.V = Wy.Own; } Wy.At = MoveTemp(Rc.At); Wy.Lit = Rc.Lit; Wy.Flow = Rc.Flow; if ((Wy.bSteady || (Wy.bAged && Wy.At.Num() == 1)) && Wy.K > 32 && Wy.Born[0] == Wy.Born[1]) { int32 Rw = 1; while (Rw < Wy.K && Wy.Born[Rw] == Wy.Born[0]) ++Rw; bool bOk = Wy.K % Rw == 0 && Wy.K / Rw >= 8 && Rw >= 4; for (int32 k = Rw; k < Wy.K && bOk; ++k) bOk = k % Rw ? Wy.Born[k] == Wy.Born[k - 1] : Wy.Born[k] > Wy.Born[k - 1]; if (bOk && Wy.At.Num() == 1) { const int32 Sd = FMath::RoundToInt(Wy.At[0].X); if (Sd > 1 && Rw % Sd == 0 && Rw / Sd > 1) { Wy.Side = Sd; Wy.bApart = Wy.At[0].Y > 0; } } if (bOk) Wy.Row = Rw; } else if (!Wy.bSteady && !Wy.bAged && !Wy.bTurn && Wy.At.Num() == 1 && Wy.At[0].X < 0) Kinship(Wy); ++Got; break; } };
	  Ems.Reserve(Ems.Num() + 2048); DsStreams(Take); const bool bHave = DsReadPaths(Take);
	  if (bHave) UE_LOG(LogTemp, Display, TEXT("Ds: %d effect layers fly their measured own ways"), Got); }

	{
		GDsMarks.Reset(); TArray<FString> Ml; FFileHelper::LoadFileToStringArray(Ml, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/skinmark.txt"))); int32 Nl = 0, Nn = 0;
		for (const FString& S : Ml)
		{
			TArray<FString> W; S.ParseIntoArray(W, TEXT(" ")); if (W.Num() < 2 || W[0] == TEXT("#")) continue;
			if (W[0] == TEXT("M") && W.Num() > 3) { FDsMark& Dm = GDsMarks.AddDefaulted_GetRef(); Dm.Nm = W[1]; Dm.Live = FCString::Atof(*W[3]); Dm.P.Reserve(FCString::Atoi(*W[2])); }
			else if (W[0] == TEXT("L") && W.Num() > 3) { const TArray<int32>* Cf = Conf.Find(TEXT("g:") + W[1]); const int32 Ix = FCString::Atoi(*W[2]), Mk = GDsMarks.IndexOfByPredicate([&W](const FDsMark& Dm) { return Dm.Nm == W[3]; }); if (Cf && Cf->IsValidIndex(Ix) && Mk >= 0) { Ems[(*Cf)[Ix]].Mark = Mk; ++Nl; } }
			else if (W[0] == TEXT("N")) { if (const TArray<int32>* Cf = Conf.Find(TEXT("g:") + W[1])) for (int32 Ix : *Cf) { Ems[Ix].bByNr = true; ++Nn; } }
			else if (GDsMarks.Num() && W.Num() == 4) GDsMarks.Last().P.Add(FVector4f(FCString::Atof(*W[0]), FCString::Atof(*W[1]), FCString::Atof(*W[2]), FCString::Atof(*W[3])));
		}
		UE_LOG(LogTemp, Display, TEXT("Ds: %d effect layers are born on painted places of a body, %d on triangles by number"), Nl, Nn);
	}
	if (const TArray<FDsBladeFire>& Bl = DsBladeFires(); Bl.Num())
	{
		int32 Got = 0; auto At = [&Bl](const TCHAR* K, const TCHAR* N) { return Bl.IndexOfByPredicate([K, N](const FDsBladeFire& X) { return X.Kit == K && X.Nm == N; }); };
		for (const TCHAR* Kt : { TEXT("turpentine"), TEXT("black_turpentine") }) for (int32 n = 1; n <= 5; ++n) if (const TArray<int32>* Cf = Conf.Find(FString::Printf(TEXT("g:%s_size%d"), Kt, n)))
		{
			int32 Mn = 0; for (int32 Ix : *Cf) { FEm& E = Ems[Ix]; int32 F = -1; if (Kt[0] == TCHAR('t') && E.Tex.StartsWith(TEXT("fire_drip"))) for (FKey& Q : E.K) { Q.Rgb.Y *= 0.4f; Q.Rgb.Z *= 0.3f; } if (E.Tex.StartsWith(TEXT("storm_ruler"))) F = At(TEXT("turpentine"), Mn++ ? TEXT("fire_main_ulr") : TEXT("fire_main")); else if (E.Tex.StartsWith(TEXT("fire03"))) F = At(Kt, TEXT("detail_fire")); if (F < 0) continue; E.Fire = F; E.bLava = Kt[0] == TCHAR('t'); E.bAlong = true; E.Pull = 4.9f; ++Got; }
		}
		int32 Em0 = -1; if (const TArray<int32>* Cf = Conf.Find(TEXT("g:black_turpentine_size3"))) for (int32 Ix : *Cf) if (Ems[Ix].Tex.StartsWith(TEXT("embers"))) Em0 = Ix;
		if (Em0 >= 0) for (int32 n = 1; n <= 5; ++n) if (TArray<int32>* Cf = Conf.Find(FString::Printf(TEXT("g:turpentine_size%d"), n)))
		{
			FEm E = Ems[Em0]; E.Born.Reset(); E.PerM = 0; E.Rate = 34.f + 12.f * n; E.L0 = 0.35f; E.L1 = 1.1f; E.N = FMath::CeilToInt32(E.Rate * E.L1) + 2; E.bChild = false; E.bFace = true; E.Turn = -1; E.Gale = -1; E.Lay = 0; E.Way = -1; E.Fixed = 0; E.bGround = false; E.bLit = false; E.bAlong = true; E.Drag = 1.6f; E.A0 = FVector3f(-2.5f, -1.2f, -68.9f); E.A1 = FVector3f(2.5f, 1.2f, -20.f); E.V0 = FVector3f(-45, -45, -10); E.V1 = FVector3f(45, 45, 60); E.S0 = 0.6f; E.S1 = 1.5f; E.Add = 1;
			E.K.Reset(); for (int32 k = 0; k <= 8; ++k) { const float t = k / 8.f; FKey Q; Q.T = t; Q.W = 1.3f * (1 - 0.5f * t); Q.H = 2.2f * (1 - 0.5f * t); Q.Op = t < 0.1f ? 0.5f : 1.f - 0.9f * t; Q.Rgb = FVector3f(42000, FMath::Lerp(13000.f, 5200.f, t), FMath::Lerp(1500.f, 500.f, t)); Q.Move = FVector3f(0, 0, 38 * t * (1 + 0.5f * t)); E.K.Add(Q); }
			Cf->Add(Ems.Add(E));
		}
		UE_LOG(LogTemp, Display, TEXT("Ds: %d layers of burning blades fly as one flame"), Got);
	}
	for (const TSharedPtr<FDsDense>& Dn : DsDense())
	{
		const TArray<int32>* Cf = Conf.Find(Dn->Nm); if (!Cf) Cf = Conf.Find(TEXT("g:") + Dn->Nm); if (!Cf) continue;
		for (int32 Ix : *Cf) if (Ems.IsValidIndex(Ix) && Ems[Ix].Tex == Dn->Tex) { Ems[Ix].Way = Ways.Num(); Ways.AddDefaulted_GetRef().De = Dn; UE_LOG(LogTemp, Display, TEXT("Ds: %s: each of its %d particles (%d drawn) on its own way"), *Dn->Nm, Dn->Born.Num(), Ems[Ix].N); break; }
	}

	for (const FString& P : Pics) if (UTexture2D* T = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Ds/fxp/T_%s.T_%s"), *P, *P))) { Warm.Add(T); if (!T->NeverStream) Sharp.Add(T); } else UE_LOG(LogTemp, Warning, TEXT("Ds: effect picture %s is missing"), *P);
	SmoothFire();
	UE_LOG(LogTemp, Display, TEXT("Ds: %d layers of fight effects, %d sets, %d kinds of blow, %d pictures that come in steps"), Nr, Kits.Num(), Hits.Num(), Sharp.Num());
}

void ADsField::After(const UObject* In, double Wait, TFunction<void(UWorld*)> Do) { if (ADsField* F = Of(In)) F->Due.Add({ F->Now + Wait, MoveTemp(Do) }); }
ADsField* ADsField::Of(const UObject* In) { const UWorld* W = In ? In->GetWorld() : nullptr; if (!W) return nullptr; static TWeakObjectPtr<ADsField> Last; if (Last.IsValid() && Last->GetWorld() == W) return Last.Get(); for (TActorIterator<ADsField> I(W); I; ++I) { Last = *I; return *I; } return nullptr; }
FRotator ADsField::ShakeAt(const UObject* In, const FVector& Cam)
{

	const UWorld* W = In ? In->GetWorld() : nullptr; if (!W || !GShakes.Num()) return FRotator::ZeroRotator; const double Now = W->GetTimeSeconds(); FVector R = FVector::ZeroVector;
	for (int32 I = GShakes.Num() - 1; I >= 0; --I)
	{
		FDsShakeOn& S = GShakes[I]; const double T = Now - S.T0; if (T < 0 || T > S.Len || !S.On.IsValid() && S.Bone != NAME_None) { GShakes.RemoveAtSwap(I); continue; }
		if (USceneComponent* O = S.On.Get()) if (!S.Bone.IsNone()) S.At = O->GetSocketLocation(S.Bone);
		const float Dm = FVector::Dist(Cam, S.At) / 100.f, X = S.D.MaxR > S.D.MinR ? FMath::Clamp((Dm - S.D.MinR) / (S.D.MaxR - S.D.MinR), 0.f, 1.f) : (Dm <= S.D.MinR ? 0.f : 1.f);
		const float Wt = S.D.S * FMath::Pow(1 - X, FMath::Max(S.D.Exp, 0.01f)) * (1 - float(T) / S.Len); if (Wt <= 0) continue;
		for (int32 A = 0; A < 3; ++A) R[A] += Wt * S.D.Ra[A] * FMath::Sin(2 * PI * S.D.Rf[A] * T + S.Ph[A]);
	}
	return FRotator(R.X, R.Y, R.Z);
}
int32 ADsField::Play(const UObject* In, const FString& Kit, const FVector& At, const FRotator& Rot, USceneComponent* On, FName Sock, float Size) { ADsField* F = Of(In); return F ? F->Start(Kit, At, Rot, On, Sock, Size) : 0; }
void ADsField::Hush(const UObject* In, const FVector& At, float R, bool bGone)
{
	if (ADsField* F = Of(In)) for (FSpot& S : F->Spots) if (S.Live == (bGone ? 0 : -2) && S.Door < 0 && FVector::Dist(S.At, At) < R) { S.Live = bGone ? -2 : 0; if (bGone) { if (UInstancedStaticMeshComponent* M = S.Im.Get()) M->SetVisibility(false); } }
}
int32 ADsField::Wait(const UObject* In, const FString& Cfg, const FVector& At, bool bOn)
{
	ADsField* F = Of(In); const TArray<int32>* C = F ? F->Conf.Find(Cfg) : nullptr; if (!C) return 0; int32 N = 0;
	for (FSpot& S : F->Spots) if (S.Door < 0 && S.Live <= 0 && S.Live != -1 && FVector::DistSquared(S.At, At) < 9 && C->Contains(S.Em))
	{
		++N; if (bOn) { if (S.Live == -3) { S.Live = 0; S.Since = F->Now; } continue; } S.Live = -3; if (UInstancedStaticMeshComponent* M = S.Im.Get()) M->SetVisibility(false);
	}
	return N;
}
void ADsField::Kill(const UObject* In, int32& Nr) { if (ADsField* F = Nr ? Of(In) : nullptr) if (FLive* L = F->Lives.Find(Nr)) { L->Stop = L->Stop < 0 ? F->Now - L->Start : L->Stop; L->Ends = -1; } Nr = 0; }
void ADsField::End(const UObject* In, int32& Nr) { if (ADsField* F = Nr ? Of(In) : nullptr) if (FLive* L = F->Lives.Find(Nr)) if (L->Stop < 0) L->Stop = F->Now - L->Start; Nr = 0; }

void ADsField::Hit(const UObject* In, const FString& On, const FString& Blow, const FVector& At, const FVector& Normal)
{
	ADsField* F = Of(In); if (!F) return; const TArray<FString>* L = F->Hits.Find(On + TEXT("|") + Blow); if (int32 Cut = INDEX_NONE; !L && Blow.StartsWith(TEXT("b")) && Blow.FindChar(TEXT('|'), Cut)) { L = F->Hits.Find(On + TEXT("|") + Blow.Left(Cut)); if (!L) L = F->Hits.Find(On + TEXT("|") + Blow.Mid(Cut + 1)); }   if (!L) return;
	const FVector Y = Normal.GetSafeNormal(); const FRotator R = FRotationMatrix::MakeFromYZ(Y, FMath::Abs(Y.Z) > 0.95 ? FVector::XAxisVector : FVector::ZAxisVector).Rotator(); for (const FString& K : *L) F->Start(K, At, R, nullptr, NAME_None, 1);
}

static void DsDecal(UWorld* W, const FString& Obj, const FVector& At, const FQuat& Tu)
{
	static TSharedPtr<FJsonObject> J; if (!J) { FString S; FFileHelper::LoadFileToString(S, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/fxdecal.json"))); TSharedRef<TJsonReader<>> R = TJsonReaderFactory<>::Create(S); if (!FJsonSerializer::Deserialize(R, J) || !J) J = MakeShared<FJsonObject>(); }
	static TArray<TWeakObjectPtr<AActor>> Kept; const TArray<TSharedPtr<FJsonValue>>* Bx = nullptr; if (!W || !J->TryGetArrayField(Obj, Bx)) { UE_LOG(LogTemp, Warning, TEXT("Ds: no decal object %s"), *Obj); return; }
	for (const auto& Bv : *Bx)
	{
		const auto& B = Bv->AsArray(); if (B.Num() < 16) continue; auto F = [&](int32 i) { return (float)B[i]->AsNumber(); }; auto V3 = [&](int32 i) { return FVector(F(i), F(i + 1), F(i + 2)); };
		const FString M = B[0]->AsString(); const FString Mp = FString::Printf(TEXT("/Game/Ds/dcl/MI_%s.MI_%s"), *M, *M); UMaterialInterface* Mi = LoadObject<UMaterialInterface>(nullptr, *Mp, nullptr, LOAD_NoWarn | LOAD_Quiet); if (!Mi) Mi = DsCleanLib::Surface(Mp); if (!Mi) { UE_LOG(LogTemp, Warning, TEXT("Ds: decal %s missing"), *M); continue; }
		const FRotator Rt = FRotationMatrix::MakeFromXY(Tu.RotateVector(V3(10)), Tu.RotateVector(V3(7))).Rotator(); ADecalActor* D = W->SpawnActor<ADecalActor>(At + Tu.RotateVector(V3(13)), Rt); if (!D) continue; if (B.Num() > 16) D->SetLifeSpan(F(16));   D->SetActorRotation(Rt); UDecalComponent* C = D->GetDecal(); C->SetDecalMaterial(Mi);
		C->DecalSize = FVector(F(3) * 50 * 4 / 3, F(2) * 50, F(1) * 50); C->SetDecalColor(FLinearColor(FMath::RoundToFloat(F(1) * 100) * 128, FMath::RoundToFloat(F(2) * 100) * 128, FMath::RoundToFloat(F(3) * 100) * 128, 1)); C->MarkRenderStateDirty(); UE_LOG(LogTemp, Display, TEXT("Ds: blood decal %s at %s fwd %s size %s"), *M, *D->GetActorLocation().ToString(), *D->GetActorForwardVector().ToString(), *C->DecalSize.ToString());
		Kept.Add(D); while (Kept.Num() > 32) { if (AActor* O = Kept[0].Get()) O->Destroy(); Kept.RemoveAt(0); }
	}
}
int32 ADsField::Start(const FString& Name, const FVector& At, const FRotator& Rot0, USceneComponent* On, FName Sock, float Size00)
{
	if (const float* Es = GFxSize.Find(Name)) Size00 *= *Es;
	if (Name.StartsWith(TEXT("decal:"))) { DsDecal(GetWorld(), Name.Mid(6), At, FQuat::Identity); return 0; }
	FKit Solo; const FKit* Kit = Kits.Find(Name); if (!Kit) { if (!Conf.Contains(TEXT("g:") + Name)) { UE_LOG(LogTemp, Warning, TEXT("Ds: no original effect called %s"), *Name); return 0; } Solo.Fx.Add({ TEXT("g:") + Name, FVector::ZeroVector }); Kit = &Solo; }
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController()) if (PC->PlayerCameraManager)
	{

		const FVector Cam = PC->PlayerCameraManager->GetCameraLocation(); double Best = FVector::Dist(Cam, On ? On->GetComponentLocation() : At);
		if (!On) for (const auto& Fx : Kit->Fx) Best = FMath::Min(Best, FVector::Dist(Cam, At + Rot0.RotateVector(Fx.Value * Size00)));
#if !UE_BUILD_SHIPPING
		if (!bLook)
#endif
		if (Best > Within) return 0;
	}
	const bool bBody = Kit->bBody && On; const FRotator Rot = Kit->bEye ? DsFieldEye(GetWorld(), At, Rot0.Quaternion()).Rotator() : bBody ? (On->GetComponentQuat() * Kit->Turn).Rotator() : Kit->Turn.Equals(FQuat::Identity) ? Rot0 : (Rot0.Quaternion() * Kit->Turn).Rotator(); const float Size0 = Size00 * (Kit->Any.Y > Kit->Any.X ? FMath::FRandRange(Kit->Any.X, Kit->Any.Y) : 1.f), Size = Size0 * DsFieldAt(Kit->Sz, 0); float Most = 1; for (const FVector2f& K : Kit->Sz) Most = FMath::Max(Most, K.Y / FMath::Max(0.01f, Kit->Sz[0].Y));
	const int32 Nr = NextLive++; FLive L; L.Start = Now; L.Size = Size; L.Size0 = Size0; L.Wide = Grow > 0 && Size > 0 ? Grow / Size : 1; L.Sz = Kit->Sz; L.bEye = Kit->bEye; L.bBody = bBody; L.At = At; L.Rot = Rot.Quaternion(); L.On = On; L.Sock = Sock; L.bOn = On != nullptr; if (On) { const FTransform T = On->GetSocketTransform(Sock); L.Off = T.InverseTransformPosition(At); L.Rot = bBody ? Kit->Turn : T.GetRotation().Inverse() * L.Rot; } L.Skin = Cast<USkeletalMeshComponent>(On); if (Name == TEXT("015012") || Name == TEXT("015013")) L.SkBone = TEXT("c5010_arms");   if (!L.Skin.IsValid() && On && On->GetOwner()) L.Skin = On->GetOwner()->FindComponentByClass<USkeletalMeshComponent>();
	{ FVector Sp = At; FQuat Sq = Rot.Quaternion(); if (On && DsPartFrame(L.Skin.Get(), L.SkBone, On->GetSocketLocation(Sock), Sp, Sq)) L.At = Sp; L.Past.Add({ 0, Sp, Sq, 0 }); }
	for (const auto& Fx : Kit->Fx) if (const TArray<int32>* C = Conf.Find(Fx.Key))
	{
		if (Fx.Key.StartsWith(TEXT("g:flamelurker_")) && Fx.Key.EndsWith(TEXT("_fire")) && !Fx.Key.Contains(TEXT("cinematic"))) L.bStaged = true; if (Fx.Key == TEXT("g:fools_idol_teleport_out")) L.bFront = true;
		int32 Par = -1; for (int32 Em0 : *C)
		{
			const int32 Em = Sized(Em0, L.Skin.Get());
			const FEm& E = Ems[Em]; if (E.bSkin && !L.Skin.IsValid()) continue; if (bOnlySwing && !E.bParent && !E.bChild) continue; FSpot P; P.At = At + Rot.RotateVector(Fx.Value * Size); P.X = Rot.RotateVector(FVector::XAxisVector); P.Y = Rot.RotateVector(FVector::YAxisVector); P.Z = Rot.RotateVector(FVector::ZAxisVector); P.Em = Em; P.Live = Nr; if (E.bFog) { const ADsLook* Lk = ADsLook::Get(GetWorld()); P.bPlain = !Lk || Lk->PartFog(At) <= 0; } if (const TArray<FVector2f>* Al = Kit->Al.Find(int32(&Fx - Kit->Fx.GetData()))) P.Al = *Al; P.Off = Fx.Value * Size; P.Seed = FMath::Rand() * 7919 + Em * 101 + 7; P.Par = E.bChild ? Par : -1;
			P.Reach = FMath::Max(E.A0.GetAbsMax(), E.A1.GetAbsMax()) * 1.5f + FMath::Max(E.V0.GetAbsMax(), E.V1.GetAbsMax()) * 0.5f + 300; for (const FKey& Q : E.K) P.Reach = FMath::Max(P.Reach, Q.Move.Size() + Q.W); P.Reach *= Size * Most; if (E.Gale >= 0) P.Reach += DsGales()[E.Gale].Top * DsWindAt(P.At).Size(); int32 Ix = Spots.IndexOfByPredicate([](const FSpot& X) { return X.Live == -1; }); if (Ix >= 0) Spots[Ix] = P; else Ix = Spots.Add(P); if (E.bParent) Par = Ix;
			L.bHold = bHoldParent; if (E.bParent && L.bHold) L.bLoop = true;
			if (E.bPelvis) L.Ends = FMath::Max(L.Ends, 6.5);
			bool bFront = false; if (E.bSkin && E.Edge() && E.Rv != 0 && E.Rate > 0 && !E.Born.Num() && L.Skin.IsValid())
			{

				const FBoxSphereBounds Bd = L.Skin->Bounds; const double Dc = FVector::Dist(Bd.Origin, L.At), Far = Dc + Bd.SphereRadius, Near = FMath::Max(0.0, Dc - Bd.SphereRadius);
				const double Te = E.Rv > 0 ? (Far - E.R0) / E.Rv : (E.R0 - Near) / -E.Rv; L.Ends = FMath::Max(L.Ends, FMath::Max(0.0, Te) + E.L1); bFront = true;
			}
			if (bFront) {} else if (E.Rate > 0 || E.PerM > 0 || E.Tail() > 0) { if (!E.bChild) L.bLoop = true; } else if (E.Born.Num()) L.Ends = FMath::Max(L.Ends, (double)E.Born.Last().X); L.Ends = FMath::Max(L.Ends, (E.Born.Num() ? (double)E.Born.Last().X : 0.0) + E.L1);
		}
	}
	double Extra = 0; for (const FSpot& P : Spots) if (P.Live == Nr && Ems[P.Em].bChild) Extra = FMath::Max(Extra, (double)Ems[P.Em].L1); L.Ends += Extra + 0.1;
	for (const FKitMark& K : Kit->M)
	{
		UMaterialInterface* Mt = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Ds/dcl/MI_mark_%s.MI_mark_%s"), *K.Kind, *K.Kind), nullptr, LOAD_NoWarn | LOAD_Quiet); if (!Mt) Mt = DsCleanLib::Surface(FString::Printf(TEXT("/Game/Ds/dcl/MI_mark_%s.MI_mark_%s"), *K.Kind, *K.Kind)); if (!Mt) continue; if (Marks.Num() > 60) { if (UDecalComponent* O = Marks[0].C.Get()) O->DestroyComponent(); Marks.RemoveAt(0); }
		UDecalComponent* C = NewObject<UDecalComponent>(this); C->SetupAttachment(RootComponent); UMaterialInstanceDynamic* Mi = UMaterialInstanceDynamic::Create(Mt, C); C->SetDecalMaterial(Mi); C->DecalSize = FVector(K.S.Z * 2 / 3, K.S.Y / 2, K.S.X / 2) * Size; C->SortOrder = K.Kind.StartsWith(TEXT("glow")) ? 901 : 900; C->RegisterComponent(); C->SetWorldLocationAndRotation(At + Rot.RotateVector(K.P * Size), FRotationMatrix::MakeFromXZ(Rot.RotateVector(K.Z), Rot.RotateVector(K.X)).Rotator()); Marks.Add({ C, Mi, K.K, Now });
	}
	for (const FKitLamp& K : Kit->L)
	{
		FKitLamp K2 = K; K2.bFull = Name == TEXT("more_core_head_lamp"); if (K2.bFull) K2.Cd *= 8;

		static const TArray<ADsLook::FPart> Whole = { ADsLook::FPart() }; const TArray<ADsLook::FPart>& Tab = ADsLook::Parts(K.R); ADsLook* Lo = ADsLook::Get(GetWorld()); const float Fg = Lo ? Lo->PartFog(At) : 0; float Pk = K.K.Num() ? 0.f : 1.f; for (const FVector2f& V : K.K) Pk = FMath::Max(Pk, V.Y); Pk *= K.Cd * ADsLook::Scale * (K.Ref > 0 && Lo ? FMath::Exp2(FMath::Clamp((float)Lo->EvNow, 5.f, 12.f) - K.Ref) : 1.f); const bool bParts = (Fg > 0 || Name.Contains(TEXT("turpentine"))) && Tab.Num() > 0; for (const ADsLook::FPart& Pt : bParts ? Tab : Whole)
		{
			UPointLightComponent* Li = NewObject<UPointLightComponent>(this); Li->SetMobility(EComponentMobility::Movable); Li->SetupAttachment(RootComponent); if (bParts) { Li->bUseInverseSquaredFalloff = false; Li->LightFalloffExponent = Pt.E; } else Li->IntensityUnits = ELightUnits::Candelas; Li->RegisterComponent(); Li->SetWorldLocation(At + Rot.RotateVector(K.P)); Li->SetLightColor(FLinearColor(K.Col), true); Li->SetAttenuationRadius(K.R * Pt.R); Li->SetCastShadows(K2.bFull); ADsLook::Everybody(Li); Li->SetIntensity(0);
			FKitLamp K3 = K2; if (bParts) { K3.Cd *= Pt.W; K3.R *= Pt.R; for (FVector2f& V : K3.Wide) V.Y *= Pt.R; Li->SetVolumetricScatteringIntensity(K.bFog ? Fg * Pt.F : 0.f); if (Lo && &Pt == Tab.GetData()) Lo->Also(Li, 1 / FMath::Max(1e-6f, Pt.W), K.R, K.bFog ? 1.f : 0.f, Pk * Pt.W, TEXT("kit"));   } L.Lamps.Add({ Li, K3 });
		}
		if (K.K.Num() && K.K.Last().X > 9e5f) { L.bLoop = true; L.Ends = FMath::Max(L.Ends, 0.5); } else if (K.K.Num()) L.Ends = FMath::Max(L.Ends, (double)K.K.Last().X);
	}
	for (const FSpot& P : Spots) if (P.Live == Nr && Ems[P.Em].bLit && !Dusty(P, Ems[P.Em])) { L.Amb = Day(At + FVector(0, 0, 30), 24); break; }
	for (const FSpot& P : Spots) if (P.Live == Nr && !Ems[P.Em].Mdl.IsEmpty()) { FHitResult H; FCollisionQueryParams Q(NAME_None, false); for (const auto& Fi : ADsFighter::All()) if (Fi.IsValid()) Q.AddIgnoredActor(Fi.Get()); if (GetWorld()->LineTraceSingleByChannel(H, At + Rot.RotateVector(FVector::YAxisVector) * 15 + FVector(0, 0, 10), At - FVector(0, 0, 1500), ECC_Visibility, Q)) L.Floor = H.ImpactPoint.Z; break; }
	for (const FSpot& P : Spots) if (P.Live == Nr && Ems[P.Em].bGround) L.bGround = true; for (const FSpot& P : Spots) if (P.Live == Nr && Ems[P.Em].bGround) { if (L.Floor < -1e8f) Below(L); break; }
	L.bSlope = L.bGround && Name.EndsWith(TEXT("_blaze")); if (Name.EndsWith(TEXT("_live")) && Name.Contains(TEXT("_dragon_impact_"))) { TSharedPtr<TArray<float>>& G = Gnds.FindOrAdd(FIntVector(At)); if (!G) G = MakeShared<TArray<float>>(); L.Gnd = G; } Lives.Add(Nr, L); if (L.bStaged || L.bFront) Phase(Lives[Nr], Nr);
#if !UE_BUILD_SHIPPING
	if (bLook) AuditAdd(Nr, Name);
#endif
	return Nr;
}

void ADsField::Phase(FLive& L, int32 Nr)
{
	const ADsFighter* Who = L.On.IsValid() ? Cast<ADsFighter>(L.On->GetOwner()) : nullptr; if (!Who) return;
	if (L.bStaged)
	{

		const FString Has = DsMagic::Says(Who); const int32 St = Has.Contains(TEXT("5002(")) ? 3 : Has.Contains(TEXT("5001(")) ? 2 : 1; const float Bn = St == 3 ? 1.5f : St == 2 ? 1.2f : 1.f, Bl = St == 3 ? 2.5f : St == 2 ? 1.5f : 1.f;
		if (Bn != L.StageN) { L.StageN = Bn; L.StageL = Bl; UE_LOG(LogTemp, Display, TEXT("Ds: fire %d of %s: stage %d"), Nr, *Who->GetName(), St); for (FSpot& S : Spots) if (S.Live == Nr) { if (UDsQuads* M = S.C.Get()) M->DestroyComponent(); S.C.Reset(); } }
	}
	if (L.bFront)
	{

		static TArray<FVector2f> Out; static bool bRead = false;
		if (!bRead) { bRead = true; TArray<FString> Ls; FFileHelper::LoadFileToStringArray(Ls, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/bossfade.txt"))); for (const FString& X : Ls) { TArray<FString> W; X.ParseIntoArray(W, TEXT(" ")); if (W.Num() < 7 || W[0] != TEXT("c5060")) continue; int32 q = 5; for (int32 s = 0; s < 2 && W.IsValidIndex(q); ++s) { const int32 Nk = FCString::Atoi(*W[q++]); for (int32 k = 0; k < Nk && q + 3 < W.Num(); ++k, q += 4) if (s == 1) Out.Add(FVector2f(FCString::Atof(*W[q]), FCString::Atof(*W[q + 1]) * 100)); } } }
		FVector Ce; FRotator Rc; FName Bn; if (Out.Num() && Who->FadeCentre(Ce, Rc, Bn)) { L.FadeC = Ce; L.FadeR = DsFieldAt(Out, Now - L.Start); }
	}
}

void ADsField::TickLive(float Dt)
{
	if (const double Wall = FPlatformTime::Seconds(); Wall > SharpAt)
	{
		SharpAt = Wall + 2; static const IConsoleVariable* const PoolMb = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Streaming.PoolSize")); const bool bWant = PoolMb && PoolMb->GetInt() >= 1800; int32 NSwitched = 0;
		for (const TWeakObjectPtr<UTexture2D>& T : Sharp) if (T.IsValid() && bool(T->bForceMiplevelsToBeResident) != bWant) { T->bForceMiplevelsToBeResident = bWant; ++NSwitched; } if (NSwitched) UE_LOG(LogTemp, Display, TEXT("Ds: %d effect pictures %s"), NSwitched, bWant ? TEXT("stay whole") : TEXT("come in steps"));
	}
	const bool bPhase = Now - PhaseAt > 0.25; if (bPhase) PhaseAt = Now;
	GndLeft = 320; FVector LampEye = FVector::ZeroVector; if (const APlayerController* Pe = GetWorld()->GetFirstPlayerController()) if (Pe->PlayerCameraManager) LampEye = Pe->PlayerCameraManager->GetCameraLocation(); TArray<int32> Gone; for (auto& It : Lives)
	{
		if (It.Value.Gnd.IsValid() && It.Value.Gnd->Num() < 289 && GndLeft > 0) Ground(It.Value);
		if (It.Value.bGround && It.Value.bOn && bPhase && It.Value.Stop < 0) Below(It.Value);
		if (It.Value.bFront || (It.Value.bStaged && bPhase)) Phase(It.Value, It.Key);
		FLive& L = It.Value; const double Age = Now - L.Start; if (L.Sz.Num()) L.Size = L.Size0 * DsFieldAt(L.Sz, Age); if (L.bOn)
		{
			if (const USceneComponent* C = L.On.Get()) { const FTransform T = C->GetSocketTransform(L.Sock); const FVector P = T.TransformPosition(L.Off); const double Way = L.Past.Last().D + FVector::Dist(P, L.Past.Last().P); if (L.Stop < 0) { FVector Sp = P; FQuat Sq = L.bEye ? DsFieldEye(GetWorld(), P, T.GetRotation() * L.Rot) : L.bBody ? C->GetComponentQuat() * L.Rot : T.GetRotation() * L.Rot; if (Upright.Num()) if (const FQuat* Up = Upright.Find(It.Key)) Sq = *Up; if (!L.SkBone.IsNone()) DsPartFrame(L.Skin.Get(), L.SkBone, T.GetLocation(), Sp, Sq); L.At = Sp; L.Past.Add({ Age, Sp, Sq, Way }); if (L.Past.Num() > 1 && L.Past[0].T < Age - 12) L.Past.RemoveAt(0); } }
			else if (L.Stop < 0) L.Stop = Age;
			if (L.bSlope && L.Stop < 0) Slope(L);
		}
		const ADsLook* Eye = L.Lamps.Num() ? ADsLook::Get(GetWorld()) : nullptr; for (const auto& P : L.Lamps) if (UPointLightComponent* Li = P.Key.Get())
		{
			const FKitLamp& K = P.Value; float Br = 1; if (K.K.Num()) { Br = Age >= K.K.Last().X ? K.K.Last().Y : K.K[0].Y; for (int32 k = 0; k + 1 < K.K.Num(); ++k) if (Age >= K.K[k].X && Age < K.K[k + 1].X) Br = FMath::Lerp(K.K[k].Y, K.K[k + 1].Y, float(Age - K.K[k].X) / FMath::Max(0.001f, K.K[k + 1].X - K.K[k].X)); }
			else if (!L.bLoop) Br = FMath::Max(0.f, 1 - float(Age) / 0.15f);
			if (K.bWave) Br *= K.bFull ? FMath::Max(0.f, 1.f + 1.6f * FMath::PerlinNoise1D(float(Now) * 2.f + It.Key * 7.3f)) : 0.8f + 0.35f * FMath::PerlinNoise1D(float(Now) * 2.5f + It.Key * 7.3f); if (L.Stop >= 0) Br *= FMath::Max(0.f, 1 - float(Age - L.Stop) / 0.5f); Li->SetIntensity(K.Cd * (K.Ref > 0 && Eye ? FMath::Exp2(FMath::Clamp(Eye->PartFog(L.At) > 0 ? (float)Eye->EvNow : (float)Eye->At(L.At).Min, 5.f, 12.f) - K.Ref) : 1.f) * ADsLook::Scale * FMath::Max(0.f, Br)); if (K.Hue.Num()) { int32 h = 0; while (h + 1 < K.Hue.Num() && K.Hue[h + 1].W < Age) ++h; const FVector4f &Ha = K.Hue[h], &Hb = K.Hue[FMath::Min(h + 1, K.Hue.Num() - 1)]; const float Hu = Hb.W > Ha.W ? FMath::Clamp((float(Age) - Ha.W) / (Hb.W - Ha.W), 0.f, 1.f) : 0; Li->SetLightColor(FLinearColor(FMath::Lerp(Ha.X, Hb.X, Hu), FMath::Lerp(Ha.Y, Hb.Y, Hu), FMath::Lerp(Ha.Z, Hb.Z, Hu)), true); } if (K.Wide.Num()) Li->SetAttenuationRadius(FMath::Max(10.f, DsFieldAt(K.Wide, Age))); const FVector Kp = K.Go.Num() ? K.P + DsFieldGo(K.Go, Age) : K.P; if (K.Up.Num()) Li->SetWorldLocation(L.At + L.Rot.RotateVector(Kp) + FVector(0, 0, DsFieldAt(K.Up, Age))); if (L.bOn) { const FVector To = L.At + L.Past.Last().Q.RotateVector(Kp); const double Off = FMath::Max(0.1, (FVector::Dist(To, LampEye) - K.R) * 0.003); if (FVector::DistSquared(To, Li->GetComponentLocation()) > Off * Off) Li->SetWorldLocation(To); } else if (K.Go.Num() && !K.Up.Num()) Li->SetWorldLocation(L.At + L.Rot.RotateVector(Kp));
		}
		if ((!L.bLoop && Age > L.Ends) || (L.Stop >= 0 && Age > L.Stop + L.Ends)) Gone.Add(It.Key);
	}
	if (Gone.Num())
	{

		for (FSpot& S : Spots) if (S.Live && Gone.Contains(S.Live)) { if (UDsQuads* M = S.C.Get()) M->DestroyComponent(); S.C.Reset(); if (UInstancedStaticMeshComponent* M = S.Im.Get()) M->DestroyComponent(); S.Im.Reset(); S.Live = -1; S.SkP.Empty(); S.SkK.Empty(); S.SkV.Empty(); } while (Spots.Num() && Spots.Last().Live == -1) Spots.Pop(EAllowShrinking::No);
		for (int32 G : Gone) { for (const auto& P : Lives[G].Lamps) if (UPointLightComponent* Li = P.Key.Get()) Li->DestroyComponent(); Lives.Remove(G); Upright.Remove(G); }
	}
}

bool ADsField::Birth(const FSpot& S, const FEm& E, const FLive& L, int32 I, int32& K, double& At, float& Life, const FBlow* Blow) const
{
	if (!Birth0(S, E, L, I, K, At, Life)) return false;
	if (E.Ages.Num()) { const float Sh = DsFieldAt(E.Ages, At); if (Sh <= 0) return false; if (Sh < 1) { uint32 Ha = (uint32(K) * 3266489917u ^ S.Seed * 74207u) | 1; for (int32 k = 0; k < 3; ++k) Rnd(Ha); if (Rnd(Ha) >= Sh) return false; } }
	if (E.Sweep.Num()) { const FVector4f Q = E.Swept(float((Blow ? Blow->At(At) : Blown(L, At)).Size())); uint32 Hq = (uint32(K) * 2246822519u ^ S.Seed * 60493u) | 1; for (int32 k = 0; k < 3; ++k) Rnd(Hq); if (Rnd(Hq) >= Q.Y) return false; Life *= Q.Z; }
	if (L.Spawn >= 1 || E.bParent) return true;
	uint32 H = (uint32(K) * 2654435761u ^ S.Seed * 40503u) | 1; for (int32 k = 0; k < 3; ++k) Rnd(H); return Rnd(H) < L.Spawn;
}
bool ADsField::Birth0(const FSpot& S, const FEm& E, const FLive& L, int32 I, int32& K, double& At, float& Life) const
{
	if (E.In) { if (!S.SkB.IsValidIndex(I) || !S.SkK.IsValidIndex(I) || S.SkK[I] < 0) return false; K = S.SkK[I]; At = S.SkB[I]; uint32 H = (S.Seed ^ (I * 7001u + K * 911u)) | 1; for (int32 k = 0; k < 3; ++k) Rnd(H); Life = E.Lasts(Rnd(H)); return true; }
	const double Age = Now - L.Start, Till = L.Stop >= 0 ? FMath::Min(Age, L.Stop) : Age; K = I; const int32 N = FMath::Max(1, L.bStaged ? Num(S, E) : E.N);

	double Pt1 = 0; const bool bOne = E.bChild && E.Rate <= 0 && E.Born.Num() > 1 && Spots.IsValidIndex(S.Par) && Ems[Spots[S.Par].Em].N == 1; if (bOne) { int32 Pk1; float Pl1; if (!Birth(Spots[S.Par], Ems[Spots[S.Par].Em], L, 0, Pk1, Pt1, Pl1)) return false; }
	if (E.bChild && !bOne && Spots.IsValidIndex(S.Par))
	{
		const FSpot& Pa = Spots[S.Par]; const FEm& Pe = Ems[Pa.Em]; const int32 Np = FMath::Max(1, Pe.N), Per = FMath::Max(1, FMath::DivideAndRoundUp(E.N, Np)); int32 Pk; double Pt; float Pl; if (!Birth(Pa, Pe, L, I % Np, Pk, Pt, Pl)) return false;
		uint32 H = (S.Seed + I * 2654435761u + Pk * 977u) | 1; for (int32 k = 0; k < 3; ++k) Rnd(H); const double F = (I / Np + Rnd(H)) / Per; K = Pk * 64 + I / Np; At = E.Rate > 0 ? Pt + F * Pl : E.Born.Num() > 1 && E.Born.Last().X - E.Born[0].X < 0.01f ? FMath::Max(Pt, (double)E.Born[0].X) : Pt + (E.Born.Num() ? E.Born.Last().X : 0) * F;
		if (E.Rate > 0)
		{

			const int32 J = I / Np; const double Tp = FMath::Min(Till - Pt, (double)Pl) * E.Rate; if (Tp < J) return false; const int64 M = J + int64(Per) * FMath::FloorToInt64((Tp - J) / Per); At = Pt + M / E.Rate; K = int32(uint32(Pk) * 2654435761u ^ uint32(M));
		}
		if (L.Stop >= 0 && At > L.Stop) return false;
		H = (S.Seed ^ (I * 7001u + K * 911u)) | 1; for (int32 k = 0; k < 3; ++k) Rnd(H); Life = FMath::Max(0.02f, FMath::Lerp(E.L0, E.L1, Rnd(H))); return true;
	}
	if (E.PerM > 0 && E.Rate > 0)
	{

		auto Sum = [&](const FPast& P) { return P.D / 100 * E.PerM + P.T * E.Rate; }; const TArray<FPast>& P = L.Past; const double Full = P.Last().D / 100 * E.PerM + Till * E.Rate; const int32 T = FMath::FloorToInt32(Full) + 1; K = T - 1 - ((T - 1 - I) % N + N) % N; if (K < 0) return false;
		if (K >= Sum(P.Last())) At = P.Last().T + (K - Sum(P.Last())) / E.Rate; else if (K <= Sum(P[0])) At = P[0].T; else { int32 Ia = 0, Ib = P.Num() - 1; while (Ib - Ia > 1) { const int32 M = (Ia + Ib) / 2; if (Sum(P[M]) <= K) Ia = M; else Ib = M; } At = FMath::Lerp(P[Ia].T, P[Ib].T, (K - Sum(P[Ia])) / FMath::Max(1e-6, Sum(P[Ib]) - Sum(P[Ia]))); }
	}
	else if (E.PerM > 0)
	{
		const int32 T = FMath::FloorToInt32(L.Past.Last().D / 100 * E.PerM); K = T - 1 - ((T - 1 - I) % N + N) % N; if (K < 0) return false; At = Where(L, -1, (K + 0.5) / E.PerM * 100).T; if (At < 0) return false;
	}
	else if (E.Rate > 0) { const double Rt = E.Rate * L.StageN; const int32 T = FMath::FloorToInt32(Till * Rt) + 1; K = T - 1 - ((T - 1 - I) % N + N) % N; if (K < 0) return false; At = K / Rt; }
	else
	{

		if (!E.Born.Num()) return false; const TArray<FVector2f>& Bn = E.Born; const double Tail = E.Slope();
		auto Sum = [&](double X) { if (X >= Bn.Last().X) return Bn.Last().Y + (X - Bn.Last().X) * Tail; if (X < Bn[0].X) return 0.0; int32 k = 0; { int32 Hi = Bn.Num(); while (Hi - k > 1) { const int32 Md = (k + Hi) / 2; if (Bn[Md].X <= X) k = Md; else Hi = Md; } } return k + 1 < Bn.Num() ? FMath::Lerp((double)Bn[k].Y, (double)Bn[k + 1].Y, (X - Bn[k].X) / FMath::Max(1e-6, (double)(Bn[k + 1].X - Bn[k].X))) : (double)Bn[k].Y; };
		const int32 T = FMath::FloorToInt32(Sum(Till) + 0.5); K = T - 1 - ((T - 1 - I) % N + N) % N; if (K < 0) return false; const double Q = K + 0.5;
		if (Q > Bn.Last().Y) At = Tail > 0 ? Bn.Last().X + (Q - Bn.Last().Y) / Tail : Bn.Last().X; else { int32 k = 0, Hi = Bn.Num() - 1; while (k < Hi) { const int32 Md = (k + Hi) / 2; if (Bn[Md].Y >= Q) Hi = Md; else k = Md + 1; } At = k ? FMath::Lerp((double)Bn[k - 1].X, (double)Bn[k].X, (Q - Bn[k - 1].Y) / FMath::Max(0.001, (double)(Bn[k].Y - Bn[k - 1].Y))) : (double)Bn[k].X; }   if (bOne) At = FMath::Max(At, Pt1); if (L.Stop >= 0 && At > L.Stop) return false;
	}
	uint32 H = (S.Seed ^ (I * 7001u + K * 911u)) | 1; for (int32 k = 0; k < 3; ++k) Rnd(H); Life = FMath::Max(0.02f, FMath::Lerp(E.L0, E.L1, Rnd(H))) * L.StageL; if (E.bParent && L.bHold) Life = 1e7f; return true;
}

FVector ADsField::Blown(const FLive& L, double At) const
{
	if (L.Past.Num() < 2 || At <= 0) return FVector::ZeroVector; FVector Mid(0, 0, -42); if (L.Edge.Num()) { FVector3f Sm(0, 0, 0); for (const FVector3f& Q : L.Edge) Sm += Q; Mid = FVector(Sm / L.Edge.Num()); }
	const double Dt = 1.0 / 60; const FPast Pn = Where(L, At, -1), Po = Where(L, FMath::Max(0.0, At - Dt), -1); return (Pn.P + Pn.Q.RotateVector(Mid) - Po.P - Po.Q.RotateVector(Mid)) * (0.01 / Dt);
}

ADsField::FPast ADsField::Where(const FLive& L, double At, double Dist) const
{
	const TArray<FPast>& P = L.Past; if (P.Num() == 1) return P[0]; if (Dist >= 0 && Dist < P[0].D) return { -1, P[0].P, P[0].Q, 0 };
	int32 Ia = 0, Ib = P.Num() - 1; while (Ib - Ia > 1) { const int32 M = (Ia + Ib) / 2; if ((Dist >= 0 ? P[M].D : P[M].T) <= (Dist >= 0 ? Dist : At)) Ia = M; else Ib = M; }
	const double X0 = Dist >= 0 ? P[Ia].D : P[Ia].T, X1 = Dist >= 0 ? P[Ib].D : P[Ib].T, U = X1 > X0 ? FMath::Clamp(((Dist >= 0 ? Dist : At) - X0) / (X1 - X0), 0.0, 1.0) : 0; return { FMath::Lerp(P[Ia].T, P[Ib].T, U), FMath::Lerp(P[Ia].P, P[Ib].P, U), FQuat::Slerp(P[Ia].Q, P[Ib].Q, U), FMath::Lerp(P[Ia].D, P[Ib].D, U) };
}

bool ADsField::Trip(const FSpot& S, const FEm& E, int32 I, int32 Kb, float T, float Life, FVector3f& Lo, const FQuat* Qw, bool bNoEdge, bool bFree) const
{
	uint32 H = (S.Seed ^ (I * 31337u + Kb * 6007u)) | 1; for (int32 k = 0; k < 3; ++k) Rnd(H); int32 K = 0; while (K + 1 < E.K.Num() && E.K[K + 1].T < T) ++K; if (!E.K.Num()) return false; const FKey& P = E.K[K]; const FKey& Q = E.K[FMath::Min(K + 1, E.K.Num() - 1)]; const float U = Q.T > P.T ? FMath::Clamp((T - P.T) / (Q.T - P.T), 0.f, 1.f) : 0;
	const float R[6] = { Rnd(H), Rnd(H), Rnd(H), Rnd(H), Rnd(H), Rnd(H) }; const FVector3f St(FMath::Lerp(E.A0.X, E.A1.X, R[0]), FMath::Lerp(E.A0.Y, E.A1.Y, R[1]), FMath::Lerp(E.A0.Z, E.A1.Z, R[2])), Ve(FMath::Lerp(E.V0.X, E.V1.X, R[3]), FMath::Lerp(E.V0.Y, E.V1.Y, R[4]), FMath::Lerp(E.V0.Z, E.V1.Z, R[5])), Vm = (E.V0 + E.V1) * 0.5f;
	FVector3f Sp = Meshes.IsValidIndex(E.Msh) && Meshes[E.Msh].Num() ? Meshes[E.Msh][int32(R[0] * 9973) % Meshes[E.Msh].Num()] : St; bool bWorld = false; if (const FLive* Lv = bNoEdge ? nullptr : Lives.Find(S.Live)) if (Lv->Edge.Num() >= 2)
	{
		bWorld = Qw != nullptr;

		const int32 Ne = Lv->Edge.Num() / 2, Ix = int32((uint32)(I * 2654435761u) % (uint32)Ne); const FVector3f Ea = Lv->Edge[Ix * 2], Eb = Lv->Edge[Ix * 2 + 1]; const float Sh = (St.Z + 14.9f) / (-54.f);
		Sp = Ea + (Eb - Ea) * Sh + FVector3f(St.X, St.Y, 0);
	}
	const FVector3f Dr = FMath::Lerp(P.Move, Q.Move, U) + (Ve - Vm) * (bFree ? FVector3f(1, 1, 1) : E.Vs) * ((1 - FMath::Exp(-E.Drag * T * Life)) / E.Drag); Lo = Sp + (bWorld ? FVector3f(Qw->UnrotateVector(FVector(Dr))) : Dr); if (Qw && !bWorld && !E.bSkin && E.Upright()) { const FVector3f Fx = E.World(Sp, Dr, T * (E.L0 + E.L1) * 0.5f); Lo += FVector3f(Qw->UnrotateVector(FVector(Fx))) - Fx; }   return true;
}

void ADsField::OnFloor(const FSpot& S, const FEm& E, const FLive& L, FVector& P) const { if (L.bFeet && ((E.Fixed | (E.bChild && Spots.IsValidIndex(S.Par) ? Ems[Spots[S.Par].Em].Fixed : 0)) & 4)) P.Z = L.Feet; }

FVector3f ADsField::FEm::World(const FVector3f& Birth, const FVector3f& Since, float Sec) const
{
	FVector3f Fx = Fixed & 1 ? Birth : FVector3f(0, 0, FixAt); if (Fixed & 2) return Fx + Since; if (Fall.Num() < 2) return Fx;
	int32 k = 0; while (k + 2 < Fall.Num() && Fall[k + 1].X < Sec) ++k; const FVector2f& Ka = Fall[k]; const FVector2f& Kb = Fall[k + 1]; Fx.Z += Ka.Y + (Kb.Y - Ka.Y) * FMath::Max(0.f, (Sec - Ka.X) / FMath::Max(1e-4f, Kb.X - Ka.X)); return Fx;
}

void ADsField::Around(const FVector& P, float R) const
{
	for (const FSpot& S : Spots) if (const double Way = FVector::Dist(S.At, P); Way < R + S.Reach && Ems.IsValidIndex(S.Em)) { const FEm& E = Ems[S.Em]; const FKey* K = E.K.Num() ? &E.K[E.K.Num() / 2] : nullptr; UE_LOG(LogTemp, Display, TEXT("Ds: AROUND placed %s at %s, %.0f cm away, reach %.0f, lit %d add %.2f, %.0f of them, size %.2f, colour %.3g %.3g %.3g, live %d, stored %.4g %.4g %.4g"), *E.Tex, *S.At.ToCompactString(), Way, S.Reach, (int32)E.bLit, E.Add, (float)E.N, K ? K->W : 0.f, K ? K->Rgb.X : 0.f, K ? K->Rgb.Y : 0.f, K ? K->Rgb.Z : 0.f, S.Live, S.Amb.X, S.Amb.Y, S.Amb.Z); }
}
FString ADsField::Sounding() const { float T = 0; for (float V : Sea.H) T = FMath::Max(T, FMath::Abs(V)); return FString::Printf(TEXT("waves %d, highest %.2f mm, from %d %d cm"), Sea.bLive, T * 1000, Sea.X * 4, Sea.Y * 4); }

void ADsField::Edges(const UObject* In, int32 Nr, const TArray<FVector3f>& E, float Spawn, FVector2f Thick) { if (ADsField* F = Nr ? Of(In) : nullptr) if (FLive* L = F->Lives.Find(Nr)) { L->Edge = E; L->Spawn = FMath::Clamp(Spawn, 0.f, 1.f); L->Thick = FVector2f(Thick.X / 3.5f, Thick.Y); } }
bool ADsField::bOnlySwing = false; bool ADsField::bHoldParent = false;
bool ADsField::Knows(const UObject* In, const FString& Kit) { const ADsField* F = Of(In); return F && (F->Kits.Contains(Kit) || F->Conf.Contains(TEXT("g:") + Kit)); }
bool ADsField::Alive(const UObject* In, int32 Nr) { const ADsField* F = Nr ? Of(In) : nullptr; const FLive* L = F ? F->Lives.Find(Nr) : nullptr; return L && L->Stop < 0; }
