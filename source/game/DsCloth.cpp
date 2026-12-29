#include "DsCloth.h"
#include "DsSight.h"
#include "DsClothData.h"
#include "Async/Async.h"
#include "BonePose.h"
#include "BoneContainer.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Base64.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

static TAutoConsoleVariable<int32> CVarDsCloth(TEXT("ds.Cloth"), 1, TEXT("Original Havok cloth on bones (tails, chains, tassels, hair, bags, faulds): 1 on, 0 off (bones as the clips have them)."));
static TAutoConsoleVariable<int32> CVarDsClothLog(TEXT("ds.ClothLog"), 0, TEXT("1 = once a second and body: what the cloth on bones did (greatest turn, way, change from picture to picture) and what it cost"));

namespace DsCloth
{
	struct FData { TArray<FPiece> P; TMap<FString, TArray<int32>> Chars, Meshes; };

	static TFuture<FData*> GLoad; static bool GStarted = false;

	typedef TArray<TSharedPtr<FJsonValue>> FJa;
	static double Nu(const TSharedPtr<FJsonValue>& V, double D = 0) { return V.IsValid() && V->Type == EJson::Number ? V->AsNumber() : D; }
	static bool IsNull(const TSharedPtr<FJsonValue>& V) { return !V.IsValid() || V->Type == EJson::Null; }
	static FVector V3(const FJa& A, int32 At) { return A.Num() >= At + 3 ? FVector(Nu(A[At]), Nu(A[At + 1]), Nu(A[At + 2])) : FVector::ZeroVector; }
	static FVector V3(const TSharedPtr<FJsonObject>& O, const TCHAR* K) { const FJa* A = nullptr; return O->TryGetArrayField(K, A) ? V3(*A, 0) : FVector::ZeroVector; }
	static const FJa& Arr(const TSharedPtr<FJsonObject>& O, const TCHAR* K) { static const FJa None; const FJa* A = nullptr; return O.IsValid() && O->TryGetArrayField(K, A) ? *A : None; }

}

void DsCloth::ReadPiece(const TSharedPtr<FJsonObject>& O, FPiece& P)
{
	{
		TMap<FString, int32> BoneIx;
		auto Bone = [&](const TSharedPtr<FJsonValue>& V) -> int32 { if (IsNull(V)) return -1; const FString S = V->AsString(); if (const int32* I = BoneIx.Find(S)) return *I; const int32 I = P.Bones.Add(FName(*S)); BoneIx.Add(S, I); return I; };
		P.File = O->GetStringField(TEXT("file")); P.Sim = O->GetStringField(TEXT("sim")); P.N = (int32)O->GetNumberField(TEXT("n"));
		for (const TSharedPtr<FJsonValue>& V : Arr(O, TEXT("pos"))) P.Pos.Add(V3(V->AsArray(), 0));
		P.Pos.SetNumZeroed(P.N);
		P.Fixed.Init(0, P.N);
		for (const TSharedPtr<FJsonValue>& V : Arr(O, TEXT("fixed"))) { const int32 I = (int32)Nu(V); if (P.Fixed.IsValidIndex(I)) P.Fixed[I] = 1; }
		for (const TSharedPtr<FJsonValue>& V : Arr(O, TEXT("radius"))) P.Rad.Add((float)Nu(V));
		P.Rad.SetNumZeroed(P.N);
		for (const TSharedPtr<FJsonValue>& V : Arr(O, TEXT("friction"))) P.Fric.Add((float)Nu(V));
		P.Fric.SetNumZeroed(P.N);
		P.G = V3(O, TEXT("gravity")); P.Damp = (float)O->GetNumberField(TEXT("damping")); P.Sub = FMath::Max(1, (int32)O->GetNumberField(TEXT("substeps"))); P.Iter = FMath::Max(1, (int32)O->GetNumberField(TEXT("iterations")));
		for (const TSharedPtr<FJsonValue>& V : Arr(O, TEXT("order"))) P.Order.Add((int32)Nu(V));
		O->TryGetBoolField(TEXT("adapt"), P.bAdapt); P.D0 = (float)Nu(O->TryGetField(TEXT("d0")), 200); P.D1 = (float)Nu(O->TryGetField(TEXT("d1")), 4500);

		for (const TSharedPtr<FJsonValue>& V : Arr(O, TEXT("ref")))
		{
			FRefV& R = P.Refs.AddDefaulted_GetRef(); R.First = P.Infl.Num();
			for (const TSharedPtr<FJsonValue>& W : V->AsArray()) { const FJa& A = W->AsArray(); if (A.Num() < 8) continue; FInfl& F = P.Infl.AddDefaulted_GetRef(); F.Bone = Bone(A[0]); F.L = V3(A, 1); F.W = Nu(A[4]); F.N = V3(A, 5); P.Need.AddUnique(F.Bone); }
			R.Num = P.Infl.Num() - R.First;
		}
		for (const TSharedPtr<FJsonValue>& V : Arr(O, TEXT("move"))) { const FJa& A = V->AsArray(); if (A.Num() >= 2 && !IsNull(A[0])) P.Move.Add(FIntPoint((int32)Nu(A[0]), (int32)Nu(A[1]))); }
		P.RefOf.Init(-1, P.N);
		const TSharedPtr<FJsonObject>* Cons = nullptr;
		if (O->TryGetObjectField(TEXT("cons"), Cons)) for (const auto& C : (*Cons)->Values)
		{
			const TSharedPtr<FJsonObject> S = C.Value->AsObject(); const FString T = S->GetStringField(TEXT("t")); FSet Set; Set.Id = FCString::Atoi(*C.Key);
			const FJa& L = Arr(S, TEXT("l"));
			if (T == TEXT("link") || T == TEXT("clink"))
			{
				const bool bC = T == TEXT("clink"); Set.Kind = bC ? KCLink : KLink; Set.First = P.Links.Num();
				for (const TSharedPtr<FJsonValue>& V : L)
				{
					const FJa& A = V->AsArray(); if (A.Num() < (bC ? 6 : 5)) continue; FLink K; K.A = (int32)Nu(A[0]); K.B = (int32)Nu(A[1]); K.Rest = (float)Nu(A[2]);
					if (bC) { K.Comp = (float)Nu(A[3]); K.SA = (float)Nu(A[4]); K.SB = (float)Nu(A[5]); } else { K.SA = (float)Nu(A[3]); K.SB = (float)Nu(A[4]); }
					if (K.A >= 0 && K.A < P.N && K.B >= 0 && K.B < P.N) P.Links.Add(K);
				}
				Set.Num = P.Links.Num() - Set.First;
			}
			else if (T == TEXT("stretch"))
			{
				Set.Kind = KStretch; Set.First = P.Str.Num();
				for (const TSharedPtr<FJsonValue>& V : L) { const FJa& A = V->AsArray(); if (A.Num() < 4) continue; FStr K; K.A = (int32)Nu(A[0]); K.B = (int32)Nu(A[1]); K.Rest = (float)Nu(A[2]); K.S = (float)Nu(A[3]); if (K.A >= 0 && K.A < P.N && K.B >= 0 && K.B < P.N) P.Str.Add(K); }
				Set.Num = P.Str.Num() - Set.First;
			}
			else if (T == TEXT("range"))
			{
				Set.Kind = KRange; Set.First = P.Ranges.Num(); Set.Stiff = (float)S->GetNumberField(TEXT("stiff")); Set.bNormal = S->GetBoolField(TEXT("normal"));
				for (const TSharedPtr<FJsonValue>& V : L)
				{
					const FJa& A = V->AsArray(); if (A.Num() < 5 || IsNull(A[1])) continue; FRange K; K.P = (int32)Nu(A[0]); K.Ref = (int32)Nu(A[1]); K.Max = (float)Nu(A[2]);
					K.bMin = !IsNull(A[3]); K.MinN = (float)Nu(A[3]); K.bMax = !IsNull(A[4]); K.MaxN = (float)Nu(A[4]);
					if (K.P < 0 || K.P >= P.N || K.Ref < 0 || K.Ref >= P.Refs.Num()) continue;
					P.Ranges.Add(K); P.RefOf[K.P] = K.Ref;
				}
				Set.Num = P.Ranges.Num() - Set.First;
			}
			else if (T == TEXT("planes"))
			{
				Set.Kind = KPlanes; Set.First = P.Planes.Num();
				for (const TSharedPtr<FJsonValue>& V : L) { const FJa& A = V->AsArray(); if (A.Num() < 7) continue; FBonePlane K; K.P = (int32)Nu(A[0]); K.Bone = Bone(A[1]); K.N = V3(A, 2); K.D = (float)Nu(A[5]); K.S = (float)Nu(A[6]); if (K.P >= 0 && K.P < P.N) P.Planes.Add(K); }
				Set.Num = P.Planes.Num() - Set.First;
			}
			else if (T == TEXT("bend"))
			{
				Set.Kind = KBend; Set.First = P.Bends.Num(); Set.H2 = (float)Nu(S->TryGetField(TEXT("h2"))); S->TryGetBoolField(TEXT("clamp"), Set.bClamp); S->TryGetBoolField(TEXT("rest"), Set.bRest);
				for (const TSharedPtr<FJsonValue>& V : L)
				{
					const FJa& A = V->AsArray(); if (A.Num() < 13) continue; FBend K; bool bIn = true;
					for (int32 k = 0; k < 4; ++k) { K.P[k] = (int32)Nu(A[k]); K.W[k] = (float)Nu(A[4 + k]); K.M[k] = (float)Nu(A[8 + k]); bIn &= K.P[k] >= 0 && K.P[k] < P.N; }
					K.R = (float)Nu(A[12]); if (bIn) P.Bends.Add(K);
				}
				Set.Num = P.Bends.Num() - Set.First;
			}
			else if (T == TEXT("volume"))
			{
				auto Rows = [&](const FJa& Q) { for (const TSharedPtr<FJsonValue>& V : Q) { const FJa& A = V->AsArray(); if (A.Num() < 5) continue; FVol K; K.P = (int32)Nu(A[0]); K.K = (float)Nu(A[1]); K.V = V3(A, 2); if (K.P >= 0 && K.P < P.N) P.Vol.Add(K); } };
				Set.Kind = KVolume; Set.F0 = P.Vol.Num(); Rows(Arr(S, TEXT("f"))); Set.FN = P.Vol.Num() - Set.F0; Set.First = P.Vol.Num(); Rows(L); Set.Num = P.Vol.Num() - Set.First;
			}
			else if (T == TEXT("blink"))
			{
				Set.Kind = KBLink; Set.First = P.BLinks.Num();
				for (const TSharedPtr<FJsonValue>& V : L)
				{
					const FJa& A = V->AsArray(); if (A.Num() < 8) continue; FBLink K; K.A = (int32)Nu(A[0]); K.B = (int32)Nu(A[1]); K.Min = (float)Nu(A[2]); K.Max = (float)Nu(A[3]);
					K.SMin = (float)Nu(A[4]); K.SMax = (float)Nu(A[5]); K.MA = (float)Nu(A[6]); K.MB = (float)Nu(A[7]); if (K.A >= 0 && K.A < P.N && K.B >= 0 && K.B < P.N) P.BLinks.Add(K);
				}
				Set.Num = P.BLinks.Num() - Set.First;
			}
			else continue;
			P.Sets.Add(Set);
		}
		for (const TSharedPtr<FJsonValue>& V : Arr(O, TEXT("col")))
		{
			const TSharedPtr<FJsonObject> C = V->AsObject(); FShape& Sh = P.Shapes.AddDefaulted_GetRef(); if (!C.IsValid()) continue; Sh.Bone = Bone(C->TryGetField(TEXT("bone")));
			const TSharedPtr<FJsonValue> SV = C->TryGetField(TEXT("s")); if (IsNull(SV)) continue; const TSharedPtr<FJsonObject> S = SV->AsObject(); const FString T = S->GetStringField(TEXT("t"));
			if (T == TEXT("capsule")) { Sh.Kind = 1; Sh.A = V3(S, TEXT("a")); Sh.B = V3(S, TEXT("b")); Sh.RA = (float)S->GetNumberField(TEXT("ra")); Sh.RB = (float)S->GetNumberField(TEXT("rb")); if (Sh.RA > Sh.RB) { Swap(Sh.A, Sh.B); Swap(Sh.RA, Sh.RB); } }
			else if (T == TEXT("sphere")) { Sh.Kind = 2; Sh.A = V3(S, TEXT("c")); Sh.RA = Sh.RB = (float)S->GetNumberField(TEXT("r")); }
			else if (T == TEXT("convex"))
			{
				Sh.Kind = 3; Sh.A = V3(S, TEXT("c")); Sh.RA = Sh.RB = (float)Nu(S->TryGetField(TEXT("r")), 1e6);
				for (const TSharedPtr<FJsonValue>& Te : Arr(S, TEXT("tets"))) { const FJa& Q = Te->AsArray(); if (Q.Num() != 4) continue; for (const TSharedPtr<FJsonValue>& Pl : Q) { const FJa& A = Pl->AsArray(); if (A.Num() >= 4) Sh.Pl.Add(FVector4(Nu(A[0]), Nu(A[1]), Nu(A[2]), Nu(A[3]))); } }
				if (Sh.Pl.Num() < 4) Sh.Kind = 0;
			}
			else if (T == TEXT("field"))
			{
				const FJa& M = Arr(S, TEXT("m")); TSharedPtr<FField, ESPMode::ThreadSafe> Fd = MakeShared<FField, ESPMode::ThreadSafe>(); FString H64; S->TryGetStringField(TEXT("h"), H64);
				Fd->Res = (int32)Nu(S->TryGetField(TEXT("res"))); Fd->Rim = Fd->Res + 2; Fd->S = 1.0 / FMath::Max(1e-6, Nu(S->TryGetField(TEXT("w")), 1)); Sh.A = V3(S, TEXT("c")); Sh.RA = Sh.RB = (float)S->GetNumberField(TEXT("r"));
				if (FBase64::Decode(H64, Fd->H) && Fd->Res > 0 && Fd->H.Num() == 6 * Fd->Rim * Fd->Rim && M.Num() == 3)
				{

					for (int32 i = 0; i < 3; ++i) { const FJa& A = M[i]->AsArray(); for (int32 k = 0; k < 4; ++k) Fd->M[i][k] = A.IsValidIndex(k) ? Nu(A[k]) : 0; }
					for (int32 i = 0; i < 3; ++i) for (int32 k = 0; k < 3; ++k) Fd->Inv[i][k] = Fd->M[k][i] * 1e4;
					Sh.Kind = 4; Sh.F = Fd;
				}
			}
			if (Sh.Bone < 0) Sh.Kind = 0;
		}
		for (const TSharedPtr<FJsonValue>& V : Arr(O, TEXT("masks"))) P.Mask.Add((uint32)Nu(V));
		P.Mask.SetNumZeroed(P.N);
		for (const TSharedPtr<FJsonValue>& V : Arr(O, TEXT("deform")))
		{
			const TSharedPtr<FJsonObject> D = V->AsObject(); if (!D.IsValid()) continue; FDef F; F.Bone = Bone(D->TryGetField(TEXT("bone")));
			const FJa& T = Arr(D, TEXT("tri")); const FJa& A = Arr(D, TEXT("A")); if (T.Num() < 3 || A.Num() < 3 || F.Bone < 0) continue;
			for (int32 k = 0; k < 3; ++k) F.T[k] = FMath::Clamp((int32)Nu(T[k]), 0, FMath::Max(0, P.N - 1));
			for (int32 i = 0; i < 3; ++i) F.A[i] = V3(A[i]->AsArray(), 0);
			F.L = V3(D, TEXT("l")); F.W = (float)Nu(D->TryGetField(TEXT("w")), 1); P.Def.Add(F);
		}
		P.Lock.Init(0, P.Bones.Num());
		for (int32 k = 0; k < 2; ++k) for (const TSharedPtr<FJsonValue>& V : Arr(O, k ? TEXT("lr") : TEXT("lt"))) if (const int32* I = BoneIx.Find(V->AsString())) if (P.Lock.IsValidIndex(*I)) P.Lock[*I] |= uint8(1 << k);
		for (const FShape& Sh : P.Shapes) if (Sh.Kind && Sh.Bone >= 0) P.Solid.AddUnique(Sh.Bone);
		for (const FBonePlane& K : P.Planes) if (K.Bone >= 0) P.Solid.AddUnique(K.Bone);

		P.RefM.SetNum(P.Refs.Num());
		const TSharedPtr<FJsonObject>* RM = nullptr;
		if (O->TryGetObjectField(TEXT("refm"), RM)) for (const auto& E : (*RM)->Values)
		{
			const int32 K = FCString::Atoi(*E.Key); const FJa& A = E.Value->AsArray(); if (!P.RefM.IsValidIndex(K) || A.Num() < 4) continue; FRefM& M = P.RefM[K]; M.Sim = (int32)Nu(A[0], -1);
			for (const TSharedPtr<FJsonValue>& V : A[1]->AsArray()) { const FJa& Q = V->AsArray(); if (Q.Num() < 14) continue; FMmdInf& I = M.I.AddDefaulted_GetRef(); I.Tri = (int32)Nu(Q[0]); I.W = (float)Nu(Q[1]); I.X = V3(Q, 2); I.Y = V3(Q, 5); I.Z = V3(Q, 8); I.O = V3(Q, 11); }
			M.P = V3(A[2]->AsArray(), 0); M.N = V3(A[3]->AsArray(), 0);
		}
		for (const TSharedPtr<FJsonValue>& V : Arr(O, TEXT("tris"))) P.Tris.Add((int32)Nu(V));
		P.SimIndex = (int32)Nu(O->TryGetField(TEXT("simindex")), 0);
		P.Need.Remove(-1);
	}
}

namespace DsCloth
{

	static FData* Load()
	{
		FData* D = new FData(); FString Text; TSharedPtr<FJsonObject> J;
		if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/cloth_sim.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) || !J) { UE_LOG(LogTemp, Warning, TEXT("Ds: cloth_sim.json missing or broken (tools/cloth_sim.py)")); return D; }
		for (const TSharedPtr<FJsonValue>& V : Arr(J, TEXT("pieces"))) ReadPiece(V->AsObject(), D->P.AddDefaulted_GetRef());
		for (const TCHAR* K : { TEXT("chars"), TEXT("meshes") })
		{
			TMap<FString, TArray<int32>>& Out = FCString::Strcmp(K, TEXT("chars")) == 0 ? D->Chars : D->Meshes; const TSharedPtr<FJsonObject>* M = nullptr; if (!J->TryGetObjectField(K, M)) continue;
			for (const auto& P : (*M)->Values) { TArray<int32>& L = Out.Add(P.Key); for (const TSharedPtr<FJsonValue>& V : P.Value->AsArray()) { const int32 I = (int32)Nu(V, -1); if (D->P.IsValidIndex(I)) L.Add(I); } }
		}
		UE_LOG(LogTemp, Display, TEXT("Ds: cloth pieces %d (characters %d, part meshes %d)"), D->P.Num(), D->Chars.Num(), D->Meshes.Num()); return D;
	}
	static FData* Ready() { Warm(); return GLoad.IsValid() && GLoad.IsReady() ? GLoad.Get() : nullptr; }

	static FVector OnCone(const FVector& A, const FVector& B, double Ra, double Rb, const FVector& X, double& R)
	{
		const FVector D = B - A; const double L = D.Size(), Dr = Rb - Ra; R = Rb; if (L < 1e-4 || Dr >= L) return B;
		const FVector U = D / L, E = X - A; double T = E | U; if (Dr > 0) T += (E - U * T).Size() * Dr / FMath::Sqrt(L * L - Dr * Dr);
		T = FMath::Clamp(T, 0.0, L); R = Ra + Dr * T / L; return A + U * T;
	}

	static bool FieldAt(const FField& F, const double Q[3], double C[3], double N[3])
	{
		static const int32 IA[3] = { 2, 0, 0 }, IB[3] = { 1, 2, 1 };
		const double L = FMath::Sqrt(Q[0] * Q[0] + Q[1] * Q[1] + Q[2] * Q[2]); if (L < 1e-9) return false;
		const double D[3] = { Q[0] / L, Q[1] / L, Q[2] / L }; int32 k = FMath::Abs(D[1]) >= FMath::Abs(D[0]) ? 1 : 0; if (FMath::Abs(D[2]) >= FMath::Abs(D[k])) k = 2;
		const bool bNeg = D[k] < 0; const int32 Side = 2 * k + (bNeg ? 1 : 0), a = IA[k], b = IB[k]; const double Big = FMath::Abs(D[k]);
		const int32 Pa = FMath::RoundToInt32((D[a] / Big + 1) * 32 * F.Res), Pb = FMath::RoundToInt32((D[b] / Big + 1) * 32 * F.Res), i = Pa >> 6, j = Pb >> 6; const double x = (Pa & 63) / 64.0, y = (Pb & 63) / 64.0;
		const int32 Sa = x < 0.5 ? -1 : 1, Sb = y < 0.5 ? -1 : 1; const double Ga = x < 0.5 ? x : 1 - x, Gb = y < 0.5 ? y : 1 - y; const uint8* H = F.H.GetData() + Side * F.Rim * F.Rim;
		auto V = [&](int32 p, int32 q) { return double(H[(p + 1) * F.Rim + q + 1]); }; const double H0 = V(i, j), Ha = V(i + Sa, j), Hb = V(i, j + Sb);
		const double R = 0.5 * F.S * (2 * Ga * H0 + (1 - 2 * Ga) * Ha + 2 * Gb * H0 + (1 - 2 * Gb) * Hb); for (int32 e = 0; e < 3; ++e) C[e] = D[e] * R;
		auto At = [&](int32 p, int32 q, double Hh) { FVector W; W[k] = bNeg ? -1 : 1; W[a] = (2.0 * p + 1) / F.Res - 1; W[b] = (2.0 * q + 1) / F.Res - 1; return W * (F.S * Hh / W.Size()); };
		const FVector P0 = At(i, j, H0); FVector Nn = ((At(i + Sa, j, Ha) - P0) ^ (At(i, j + Sb, Hb) - P0)).GetSafeNormal(1e-30) * (Sa * Sb * (Side == 0 || Side == 2 || Side == 5 ? -1 : 1));
		if (Nn.IsZero()) Nn = FVector(D[0], D[1], D[2]);
		for (int32 e = 0; e < 3; ++e) N[e] = Nn[e];
		return true;
	}
}

bool DsCloth::On() { return CVarDsCloth.GetValueOnAnyThread() != 0; }

void DsCloth::Warm() { if (GStarted) return; GStarted = true; GLoad = Async(EAsyncExecution::ThreadPool, &Load); }

bool DsCloth::Has(const USkeletalMesh* Mesh)
{
	const FData* D = Mesh ? Ready() : nullptr; return D && D->Meshes.Contains(Mesh->GetName());
}

void DsCloth::FRun::Reset() { for (FPieceRun& R : Runs) R.S.bInit = false; }

bool DsCloth::FRun::Bind(const USkeletalMesh* Mesh, const FString& Chr)
{
	if (bBound && Mesh == For && Chr == ForChr) return true;
	const FData* D = Ready(); if (!D) return false;
	Runs.Reset(); For = Mesh; ForChr = Chr; bBound = true; BonesFor = nullptr; BonesNum = -1; if (!Mesh) return true;
	TArray<int32> L; if (const TArray<int32>* C = Chr.IsEmpty() ? nullptr : D->Chars.Find(Chr)) L.Append(*C);
	if (const TArray<int32>* M = D->Meshes.Find(Mesh->GetName())) for (int32 I : *M) L.AddUnique(I);
	const FReferenceSkeleton& RS = Mesh->GetRefSkeleton(); int32 Missing = 0; auto In = [&](const FPiece& P, int32 B) { return P.Bones.IsValidIndex(B) && RS.FindBoneIndex(P.Bones[B]) != INDEX_NONE; };
	for (int32 I : L)
	{

		const FPiece& P = D->P[I]; bool bAll = false; for (const FDef& F : P.Def) if (In(P, F.Bone)) { bAll = true; break; } for (int32 B : P.Need) if (!In(P, B)) { bAll = false; break; }
		if (!bAll) { ++Missing; continue; }
		FPieceRun& R = Runs.AddDefaulted_GetRef(); R.D = &P;
	}
	if (L.Num()) UE_LOG(LogTemp, Display, TEXT("Ds: cloth on %s (%s): %d pieces, %d left out (bones not in this mesh)"), *Mesh->GetName(), *Chr, Runs.Num(), Missing);
	return true;
}

namespace DsCloth
{

	static void FitTurn(const double A[3][3], double R[3][3], double Eps)
	{
		double M[3][3], V[3][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
		for (int32 i = 0; i < 3; ++i) for (int32 j = 0; j < 3; ++j) { M[i][j] = A[0][i] * A[0][j] + A[1][i] * A[1][j] + A[2][i] * A[2][j]; R[i][j] = 0; }
		for (int32 It = 0; It < 20; ++It)
		{
			int32 p = 0, q = 1; double Off = FMath::Abs(M[0][1]); if (FMath::Abs(M[0][2]) > Off) { p = 0; q = 2; Off = FMath::Abs(M[0][2]); } if (FMath::Abs(M[1][2]) > Off) { p = 1; q = 2; Off = FMath::Abs(M[1][2]); }
			if (Off <= 1e-13 * (M[0][0] + M[1][1] + M[2][2])) break;
			const double Th = (M[q][q] - M[p][p]) / (2 * M[p][q]), T = (Th < 0 ? -1.0 : 1.0) / (FMath::Abs(Th) + FMath::Sqrt(Th * Th + 1)), C = 1 / FMath::Sqrt(T * T + 1), Sn = T * C;
			for (int32 k = 0; k < 3; ++k) { const double a = M[k][p], b = M[k][q]; M[k][p] = C * a - Sn * b; M[k][q] = Sn * a + C * b; }
			for (int32 k = 0; k < 3; ++k) { const double a = M[p][k], b = M[q][k]; M[p][k] = C * a - Sn * b; M[q][k] = Sn * a + C * b; }
			for (int32 k = 0; k < 3; ++k) { const double a = V[k][p], b = V[k][q]; V[k][p] = C * a - Sn * b; V[k][q] = Sn * a + C * b; }
		}
		for (int32 e = 0; e < 3; ++e)
		{
			const double L = FMath::Sqrt(FMath::Max(0.0, M[e][e])) + Eps;
			for (int32 i = 0; i < 3; ++i) { const double Av = (A[i][0] * V[0][e] + A[i][1] * V[1][e] + A[i][2] * V[2][e]) / L; for (int32 j = 0; j < 3; ++j) R[i][j] += Av * V[j][e]; }
		}
	}
}

void DsCloth::Simulate(const FPiece& P, FSimState& S, const FTransform& ToWorld, TFunctionRef<bool(int32, FTransform&)> Bone, const TArray<FVector>& RefP, const TArray<FVector>& RefN, float Step, double Sc)
{
	if (P.N <= 0) return;

	if (S.bInit && S.RP.Num() != RefP.Num()) S.bInit = false;
	if (S.bInit) for (const FIntPoint& M : P.Move) if (S.X.IsValidIndex(M.Y) && RefP.IsValidIndex(M.X) && FVector::DistSquared(S.X[M.Y], RefP[M.X]) > FMath::Square(200.0 * Sc)) { S.bInit = false; break; }

	TArray<FTransform> Now; TArray<uint8> Got; Now.SetNum(P.Bones.Num()); Got.Init(0, P.Bones.Num());
	for (const int32 B : P.Solid) if (Now.IsValidIndex(B)) Got[B] = Bone(B, Now[B]) ? 1 : 0;
	if (!S.bInit)
	{
		S.X.SetNum(P.N); S.V.Init(FVector::ZeroVector, P.N);
		for (int32 i = 0; i < P.N; ++i) S.X[i] = P.RefOf[i] >= 0 ? RefP[P.RefOf[i]] : ToWorld.TransformPosition(P.Pos[i]);
		for (const FIntPoint& M : P.Move) if (S.X.IsValidIndex(M.Y) && RefP.IsValidIndex(M.X)) S.X[M.Y] = RefP[M.X];
		S.RP = RefP; S.RN = RefN; S.Bt = S.Bs = Now; S.At = ToWorld; S.Late = 0; S.O1.Reset(); S.bInit = true;
	}

	auto Note = [&](const TArray<FVector>& Rp, const FTransform& Tw)
	{
		S.O0 = S.O1; S.O1.SetNum(P.N); for (int32 i = 0; i < P.N; ++i) S.O1[i] = P.RefOf[i] >= 0 ? Tw.InverseTransformVectorNoScale(S.X[i] - Rp[P.RefOf[i]]) : Tw.InverseTransformPosition(S.X[i]);
		if (S.O0.Num() != P.N) S.O0 = S.O1;
	};
	if (!S.O1.Num()) Note(RefP, ToWorld);
	constexpr double Frame = 1.0 / 60.0;
	const double Before = S.Late, Since = Before + FMath::Max(0.f, Step); const int32 Nf = FMath::Clamp(FMath::FloorToInt32(Since / Frame + 1e-3), 0, 4), Sub = P.Sub; S.Late = FMath::Clamp(Since - Nf * Frame, 0.0, Frame);
	const double H = Frame / Sub, Keep = P.Damp >= 1 ? 0.0 : FMath::Pow(1.0 - P.Damp, H);

	const double Soft = P.bAdapt ? FMath::Pow(double(Sub), -1.725) : 1.0; const bool bLate = P.bAdapt && Sub > 1;

	struct FW { FVector A = FVector::ZeroVector, B = FVector::ZeroVector; FTransform T, Back; TArray<FVector4, TInlineAllocator<8>> Pl; bool bOn = false; };
	TArray<FW, TInlineAllocator<16>> W; W.SetNum(P.Shapes.Num());

	if (S.Bt.Num() != Now.Num()) S.Bt = Now; if (S.Bs.Num() != Now.Num()) S.Bs = Now;
	TArray<FTransform> Bt = S.Bs, Goal = Now; TArray<FVector> Mid, MidN, Was, X0;
	for (int32 f = 0; f < Nf; ++f)
	{

		const double T1 = Step > 0 ? FMath::Clamp(((f + 1) * Frame - Before) / Step, 0.0, 1.0) : 1.0; const bool bEnd = T1 > 1.0 - 1e-6; X0 = S.X;
		if (!bEnd)
		{
			Mid.SetNum(RefP.Num()); MidN.SetNum(RefN.Num());
			for (int32 k = 0; k < RefP.Num(); ++k) { Mid[k] = FMath::Lerp(S.RP[k], RefP[k], T1); MidN[k] = FMath::Lerp(S.RN[k], RefN[k], T1).GetSafeNormal(); }
		}
		const TArray<FVector>& Rp = bEnd ? RefP : Mid; const TArray<FVector>& Rn = bEnd ? RefN : MidN;
		for (const int32 B : P.Solid) if (Goal.IsValidIndex(B) && Got[B]) { if (bEnd) Goal[B] = Now[B]; else Goal[B].Blend(S.Bt[B], Now[B], T1); }

		auto Move = [&](double T)
		{
			for (int32 k = 0; k < P.Shapes.Num(); ++k) { FW& O = W[k]; const int32 B = P.Shapes[k].Bone; O.bOn = P.Shapes[k].Kind && Bt.IsValidIndex(B) && Got[B]; if (O.bOn) O.T = Bt[B]; }
			for (const int32 B : P.Solid) if (Bt.IsValidIndex(B) && Got[B]) { if (T < 1.0 - 1e-6) Bt[B].Blend(S.Bs[B], Goal[B], T); else Bt[B] = Goal[B]; }
			for (int32 k = 0; k < P.Shapes.Num(); ++k)
			{
				const FShape& Sh = P.Shapes[k]; FW& O = W[k]; if (!O.bOn) continue; const FTransform& B = Bt[Sh.Bone]; O.Back = B.Inverse() * O.T; O.T = B; O.A = B.TransformPosition(Sh.A); O.B = B.TransformPosition(Sh.B); O.Pl.Reset();
				for (const FVector4& Q : Sh.Pl) { const FVector Nb(Q.X, Q.Y, Q.Z); const FVector Nw = B.TransformVectorNoScale(Nb); const FVector On = B.TransformPosition(-Nb * Q.W); O.Pl.Add(FVector4(Nw.X, Nw.Y, Nw.Z, -(Nw | On))); }
			}
		};

		auto Touch = [&](int32 i, const FW& O, const FVector& C, const FVector& N, double Want)
		{
			FVector& X = S.X[i]; const double D = (X - C) | N; if (D >= Want) return; X += N * (Want - D);
			const FVector Go = X - Was[i] - (C - O.Back.TransformPosition(C)); Was[i] += (Go - N * (Go | N)) * P.Fric[i];
		};
		auto Collide = [&]()
		{
			for (int32 i = 0; i < P.N; ++i)
			{
				if (P.Fixed[i] || !P.Mask[i]) continue; const double Rr0 = P.Rad[i] * Sc; const FVector& X = S.X[i];
				for (int32 k = 0; k < W.Num() && k < 32; ++k)
				{
					if (!(P.Mask[i] & (1u << k)) || !W[k].bOn) continue; const FShape& Shp = P.Shapes[k]; const FW& O = W[k];
					if (Shp.Kind == 1 || Shp.Kind == 2)
					{
						double R = Shp.RA * Sc; const FVector C = Shp.Kind == 1 ? OnCone(O.A, O.B, Shp.RA * Sc, Shp.RB * Sc, X, R) : O.A; const FVector D = X - C; const double L = D.Size();
						if (L < R + Rr0 && L > 1e-6) { const FVector N = D / L; Touch(i, O, C + N * R, N, Rr0); }
					}
					else if (Shp.Kind == 3)
					{

						if (FVector::DistSquared(X, O.A) >= FMath::Square(Shp.RA * Sc + Rr0)) continue; auto At = [&](const FVector4& Q) { return Q.X * X.X + Q.Y * X.Y + Q.Z * X.Z + Q.W; };
						for (int32 q = 0; q + 3 < O.Pl.Num(); q += 4)
						{
							const double D0 = At(O.Pl[q]); if (D0 > Rr0) break; if (At(O.Pl[q + 1]) > 0 || At(O.Pl[q + 2]) > 0 || At(O.Pl[q + 3]) > 0) continue;
							const FVector N(O.Pl[q].X, O.Pl[q].Y, O.Pl[q].Z), Go = (X - O.A).GetSafeNormal(); const double Up = N | Go; Touch(i, O, Up > 1e-3 ? X - Go * (D0 / Up) : X - N * D0, N, Rr0); break;
						}
					}
					else if (Shp.Kind == 4)
					{

						if (FVector::DistSquared(X, O.A) >= FMath::Square(Shp.RA * Sc + Rr0)) continue;
						const FField& F = *Shp.F; const FVector Lo = O.T.InverseTransformPosition(X); double Q[3], C[3], N[3]; for (int32 r = 0; r < 3; ++r) Q[r] = F.M[r][0] * Lo.X + F.M[r][1] * Lo.Y + F.M[r][2] * Lo.Z + F.M[r][3];
						if (!FieldAt(F, Q, C, N)) continue;
						FVector Cb, Nb; for (int32 r = 0; r < 3; ++r) { Cb[r] = F.Inv[r][0] * (C[0] - F.M[0][3]) + F.Inv[r][1] * (C[1] - F.M[1][3]) + F.Inv[r][2] * (C[2] - F.M[2][3]); Nb[r] = F.Inv[r][0] * N[0] + F.Inv[r][1] * N[1] + F.Inv[r][2] * N[2]; }
						Touch(i, O, O.T.TransformPosition(Cb), O.T.TransformVectorNoScale(Nb.GetSafeNormal()), Rr0);
					}
				}
			}
		};
		auto Solve = [&](const FSet& St, double Hard)
		{
			switch (St.Kind)
			{
			case KLink: case KCLink:

				for (int32 j = St.First; j < St.First + St.Num; ++j)
				{
					const FLink& K = P.Links[j]; const FVector D = S.X[K.B] - S.X[K.A]; const double L = D.Size(); if (L < 1e-6) continue; double Want = K.Rest * Sc;
					if (St.Kind == KCLink) { if (L > K.Rest * Sc) Want = K.Rest * Sc; else if (L < K.Comp * Sc) Want = K.Comp * Sc; else continue; }
					const FVector F = D * ((L - Want) / L * Soft); S.X[K.A] += F * K.SA; S.X[K.B] += F * K.SB;
				}
				break;
			case KBLink:

				for (int32 j = St.First; j < St.First + St.Num; ++j)
				{
					const FBLink& K = P.BLinks[j]; const FVector D = S.X[K.B] - S.X[K.A]; const double L = D.Size(); if (L < 1e-6) continue;
					const FVector F = D * ((K.SMax * FMath::Max(0.0, L - K.Max * Sc) - K.SMin * FMath::Max(0.0, K.Min * Sc - L)) / L * Soft); S.X[K.A] += F * K.MA; S.X[K.B] += F * K.MB;
				}
				break;
			case KStretch:

				for (int32 j = St.First; j < St.First + St.Num; ++j)
				{
					const FStr& K = P.Str[j]; if (P.Fixed[K.B]) continue; const FVector D = S.X[K.B] - S.X[K.A]; const double L = D.Size(); const double Rl = K.Rest * Sc;
					if (L > Rl && L > 1e-6) S.X[K.B] -= D * (((L - Rl) / L) * K.S * Soft);
				}
				break;
			case KRange:

				for (int32 j = St.First; j < St.First + St.Num; ++j)
				{
					const FRange& K = P.Ranges[j]; if (P.Fixed[K.P]) continue; const double Kf = St.Stiff * Hard; FVector D = S.X[K.P] - Rp[K.Ref]; const FVector D0 = D;
					const double L = D.Size(), Mx = K.Max * Sc; if (L > Mx && L > 1e-6) D += D * ((Mx - L) * Kf / L);
					if (St.bNormal)
					{
						const FVector& N = Rn[K.Ref]; double Dn = D | N; if (K.bMin && Dn < K.MinN * Sc) { D += N * (K.MinN * Sc - Dn); Dn = K.MinN * Sc; }
						if (K.bMax && Dn > K.MaxN * Sc) D -= N * (Dn - K.MaxN * Sc);
					}
					S.X[K.P] += D - D0; if (bLate) Was[K.P] += D - D0;
				}
				break;
			case KPlanes:

				for (int32 j = St.First; j < St.First + St.Num; ++j)
				{
					const FBonePlane& K = P.Planes[j]; if (P.Fixed[K.P] || !Bt.IsValidIndex(K.Bone) || !Got[K.Bone]) continue; const FTransform& B = Bt[K.Bone];
					const FVector N = B.TransformVectorNoScale(K.N); const double Dd = (S.X[K.P] - B.TransformPosition(-K.N * K.D)) | N;
					if (Dd < 0) { const FVector F = N * (-Dd * K.S * Hard); S.X[K.P] += F; if (bLate) Was[K.P] += F; }
				}
				break;
			case KBend:

				for (int32 j = St.First; j < St.First + St.Num; ++j)
				{
					const FBend& K = P.Bends[j]; const FVector &A = S.X[K.P[0]], &B = S.X[K.P[1]], &C = S.X[K.P[2]], &D = S.X[K.P[3]];
					FVector Bd = A * K.W[0] + B * K.W[1] + C * K.W[2] + D * K.W[3];
					if (St.bRest)
					{
						const FVector E = D - C, N1 = E ^ (A - C), N2 = (B - C) ^ E; const double L1 = N1.Size(), L2 = N2.Size(), Le = E.SizeSquared();
						if (Le > 1e-9 && L1 > 1e-9 && L2 > 1e-9)
						{
							const double Hh = K.R * L1 * L2 / Le / Sc; if (St.bClamp && Hh * Hh > St.H2 * Sc * Sc) continue; Bd += (N1 / L1 + N2 / L2).GetSafeNormal() * Hh;
						}
					}
					Bd *= Soft; for (int32 k = 0; k < 4; ++k) S.X[K.P[k]] += Bd * K.M[k];
				}
				break;
			case KVolume:
				if (St.FN > 0)
				{

					FVector C = FVector::ZeroVector; double Aa[3][3] = { { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 } }, R[3][3];
					for (int32 j = St.F0; j < St.F0 + St.FN; ++j) C += S.X[P.Vol[j].P] * P.Vol[j].K;
					for (int32 j = St.F0; j < St.F0 + St.FN; ++j) { const FVol& K = P.Vol[j]; const FVector D = (S.X[K.P] - C) * K.K; for (int32 a = 0; a < 3; ++a) for (int32 b = 0; b < 3; ++b) Aa[a][b] += D[a] * K.V[b]; }
					FitTurn(Aa, R, 1.1920929e-7 * 1e4);
					for (int32 j = St.First; j < St.First + St.Num; ++j)
					{
						const FVol& K = P.Vol[j]; if (P.Fixed[K.P]) continue; const FVector V = K.V * Sc; FVector& X = S.X[K.P];
						X += (C + FVector(R[0][0] * V.X + R[0][1] * V.Y + R[0][2] * V.Z, R[1][0] * V.X + R[1][1] * V.Y + R[1][2] * V.Z, R[2][0] * V.X + R[2][1] * V.Y + R[2][2] * V.Z) - X) * (K.K * Soft);
					}
				}
				break;
			default: break;
			}
		};
		for (int32 s = 0; s < Sub; ++s)
		{

			const double Tp = (s + 1.0) / Sub;
			for (const FIntPoint& M : P.Move) if (S.X.IsValidIndex(M.Y) && Rp.IsValidIndex(M.X)) S.X[M.Y] = FMath::Lerp(X0[M.Y], Rp[M.X], Tp);
			Move(Tp); Was = S.X;
			for (int32 i = 0; i < P.N; ++i) if (!P.Fixed[i]) S.X[i] += (S.V[i] * Keep + P.G * H) * H;
			const double Hard = bLate && s < Sub - 1 ? 0.0 : 1.0;
			for (int32 it = 0; it < P.Iter; ++it)
			{
				bool bCol = false;
				for (const int32 Id : P.Order)
				{
					if (Id < 0) { Collide(); bCol = true; continue; }
					for (const FSet& St : P.Sets) if (St.Id == Id && (Hard > 0 || (St.Kind != KRange && St.Kind != KPlanes))) Solve(St, Hard);
				}
				if (!bCol) Collide();
			}
			for (int32 i = 0; i < P.N; ++i) S.V[i] = P.Fixed[i] ? FVector::ZeroVector : (S.X[i] - Was[i]) / H;
		}
		S.Bs = Goal; FTransform Tw = ToWorld; if (!bEnd) Tw.Blend(S.At, ToWorld, T1); Note(Rp, Tw);
	}
	S.RP = RefP; S.RN = RefN; S.Bt = MoveTemp(Now); S.At = ToWorld;

	const double Al = S.Late / Frame; S.Out.SetNum(P.N);
	for (int32 i = 0; i < P.N; ++i) { const FVector O = FMath::Lerp(S.O0[i], S.O1[i], Al); S.Out[i] = P.RefOf[i] >= 0 ? RefP[P.RefOf[i]] + ToWorld.TransformVectorNoScale(O) : ToWorld.TransformPosition(O); }
	for (const FIntPoint& M : P.Move) if (S.Out.IsValidIndex(M.Y) && RefP.IsValidIndex(M.X)) S.Out[M.Y] = RefP[M.X];
}

void DsCloth::FRun::Look(const USkeletalMeshComponent* C)
{
	if (!C || !Runs.Num()) return; const UWorld* W = C->GetWorld(); const APlayerController* Pc = W ? W->GetFirstPlayerController() : nullptr; const APlayerCameraManager* Cam = Pc ? Pc->PlayerCameraManager.Get() : nullptr;
	Far = Cam ? (float)FMath::Max(0.0, FVector::Dist(C->Bounds.Origin, Cam->GetCameraLocation())) : 0.f; bSeen = !Cam || (C->WasRecentlyRendered(1.f) && Ds::InView(W, C->Bounds.Origin, C->Bounds.SphereRadius));
}

void DsCloth::FRun::Step(FCompactPose& Pose, const FTransform& ToWorld, float Dt)
{
	if (!Runs.Num() || !On() || Dt < 0) return; const bool bLog = CVarDsClothLog.GetValueOnAnyThread() != 0; const double T0 = FPlatformTime::Seconds();
	bool bAny = false; for (FPieceRun& R : Runs) { R.bAwake = Far < FMath::Max(R.D->D0, 1000.f) || (bSeen && Far < R.D->D1); if (!R.bAwake) R.S.bInit = false; bAny |= R.bAwake; } if (!bAny) return;
	const FBoneContainer& BC = Pose.GetBoneContainer();
	if (BonesFor != &BC || BonesSerial != BC.GetSerialNumber() || BonesNum != Pose.GetNumBones())
	{
		BonesFor = &BC; BonesSerial = BC.GetSerialNumber(); BonesNum = Pose.GetNumBones(); const FReferenceSkeleton& RS = BC.GetReferenceSkeleton();
		for (FPieceRun& R : Runs)
		{
			R.Bone.SetNum(R.D->Bones.Num());
			for (int32 i = 0; i < R.D->Bones.Num(); ++i) { const int32 M = RS.FindBoneIndex(R.D->Bones[i]); R.Bone[i] = M == INDEX_NONE ? -1 : BC.MakeCompactPoseIndex(FMeshPoseBoneIndex(M)).GetInt(); }
			R.bBones = true; for (int32 B : R.D->Need) if (R.Bone[B] < 0) { R.bBones = false; break; }
		}
	}

	const float Step = FMath::Min(Dt, 1.f / 15.f);

	const double Sc = FMath::Max(0.01, (double)ToWorld.GetMaximumAxisScale());
	FCSPose<FCompactPose> Cs; Cs.InitPose(Pose); bool bWrote = false;
	for (FPieceRun& R : Runs)
	{
		const FPiece& P = *R.D; if (!R.bBones || !R.bAwake || P.N <= 0) continue;
		auto Bt = [&](int32 B) -> FTransform { return Cs.GetComponentSpaceTransform(FCompactPoseBoneIndex(R.Bone[B])) * ToWorld; };

		R.RefP.SetNum(P.Refs.Num()); R.RefN.SetNum(P.Refs.Num());
		for (int32 k = 0; k < P.Refs.Num(); ++k)
		{
			FVector X = FVector::ZeroVector, N = FVector::ZeroVector; const FRefV& F = P.Refs[k];
			for (int32 j = F.First; j < F.First + F.Num; ++j)
			{
				const FInfl& I = P.Infl[j]; const FTransform& B = Cs.GetComponentSpaceTransform(FCompactPoseBoneIndex(R.Bone[I.Bone]));
				X += B.TransformVector(I.L) + B.GetTranslation() * I.W; N += B.TransformVectorNoScale(I.N);
			}
			R.RefP[k] = ToWorld.TransformPosition(X); R.RefN[k] = ToWorld.TransformVectorNoScale(N).GetSafeNormal();
		}
		DsCloth::Simulate(P, R.S, ToWorld, [&](int32 B, FTransform& Out) { if (!R.Bone.IsValidIndex(B) || R.Bone[B] < 0) return false; Out = Bt(B); return true; }, R.RefP, R.RefN, Step, Sc);
		if (bLog)
		{
			if (R.Went.Num() != P.N) R.Went.Init(FBox(ForceInit), P.N);
			for (int32 i = 0; i < P.N; ++i) if (!P.Fixed[i] && P.RefOf[i] >= 0) R.Went[i] += ToWorld.InverseTransformVectorNoScale(R.S.Out[i] - R.RefP[P.RefOf[i]]);
		}

		TArray<FBoneTransform, TInlineAllocator<64>> Out;
		for (int32 d = 0; d < P.Def.Num(); )
		{
			const int32 Of = P.Def[d].Bone; FVector Ax[2] = { FVector::ZeroVector, FVector::ZeroVector }, O = FVector::ZeroVector; double Sum = 0;
			for (; d < P.Def.Num() && P.Def[d].Bone == Of; ++d)
			{
				const FDef& F = P.Def[d]; if (R.Bone[Of] < 0) continue; FVector Q[3]; for (int32 k = 0; k < 3; ++k) Q[k] = ToWorld.InverseTransformPosition(R.S.Out[F.T[k]]);
				const FVector C = (Q[0] + Q[1] + Q[2]) / 3.0; const FVector Fr[3] = { Q[0] - C, Q[1] - C, (Q[0] - C) ^ (Q[1] - C) };
				for (int32 k = 0; k < 2; ++k) Ax[k] += (Fr[0] * F.A[0][k] + Fr[1] * F.A[1][k] + Fr[2] * F.A[2][k]) * F.W;
				O += (Fr[0] * F.L.X + Fr[1] * F.L.Y + Fr[2] * F.L.Z + C) * F.W; Sum += F.W;
			}
			if (R.Bone[Of] < 0 || Sum <= 0) continue;
			const FVector Y = Ax[1].GetSafeNormal(), Z = (Ax[0] ^ Y).GetSafeNormal(); if (Y.IsNearlyZero() || Z.IsNearlyZero()) continue; const FVector X = Y ^ Z;
			const FCompactPoseBoneIndex Bi(R.Bone[Of]); const FTransform Was = Cs.GetComponentSpaceTransform(Bi); FTransform T(FMatrix(X, Y, Z, O)); T.SetScale3D(Was.GetScale3D());

			const uint8 Lk = P.Lock.IsValidIndex(Of) ? P.Lock[Of] : 0; if (Lk & 1) T.SetTranslation(Was.GetTranslation()); if (Lk & 2) T.SetRotation(Was.GetRotation());
			if (bLog)
			{
				const FQuat Df = (Was.GetRotation().Inverse() * T.GetRotation()).GetNormalized(); const float Tu = (float)FMath::RadiansToDegrees(Df.GetAngle() > PI ? 2 * PI - Df.GetAngle() : Df.GetAngle()), Mv = (float)FVector::Dist(T.GetTranslation(), Was.GetTranslation());
				if (R.Off.Num() != P.Bones.Num()) R.Off.Init(FQuat::Identity, P.Bones.Num());
				const float Jk = (float)FMath::RadiansToDegrees(R.Off[Of].AngularDistance(Df)); R.Off[Of] = Df; if (Tu > R.Turn) { R.Turn = Tu; R.Most = P.Bones[Of]; } R.Move = FMath::Max(R.Move, Mv); R.Jerk = FMath::Max(R.Jerk, Jk);
			}
			if (!Out.ContainsByPredicate([&](const FBoneTransform& E) { return E.BoneIndex == Bi; })) Out.Add(FBoneTransform(Bi, T));
		}
		if (Out.Num()) { Out.Sort(FCompareBoneTransformIndex()); Cs.SafeSetCSBoneTransforms(Out); bWrote = true; }
	}
	if (bWrote) FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(Cs), Pose);
	if (!bLog) return; Spent += FPlatformTime::Seconds() - T0; ++Steps; Told += Dt; if (Told < 1) return;
	FString Txt; for (FPieceRun& R : Runs) if (R.bAwake && R.bBones) { double Way = 0; for (const FBox& B : R.Went) if (B.IsValid) Way = FMath::Max(Way, B.GetSize().Size()); R.Went.Reset(); Txt += FString::Printf(TEXT(" | %s %s %.1f deg %.1f cm, %.2f a picture, flesh went %.2f cm"), *R.D->Sim, *R.Most.ToString(), R.Turn, R.Move, R.Jerk, Way); R.Turn = R.Move = R.Jerk = 0; }
	UE_LOG(LogTemp, Display, TEXT("Ds: cloth log %s: %d steps, %.3f ms each, camera %.0f cm%s"), *ForChr, Steps, Spent * 1000 / Steps, Far, *Txt); Told = 0; Spent = 0; Steps = 0;
}
