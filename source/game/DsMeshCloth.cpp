#include "DsMeshCloth.h"
#include "DsPieces.h"
#include "DsClothData.h"
#include "Async/Async.h"
#include "Async/ParallelFor.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/Level.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "DsSight.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "TimerManager.h"

static TAutoConsoleVariable<int32> CVarDsMeshCloth(TEXT("ds.MeshCloth"), 1, TEXT("Original Havok mesh cloth (capes, skirts, banners): 1 on, 0 the meshes as imported"));

namespace DsMC
{
	typedef TArray<TSharedPtr<FJsonValue>> FJa;

	struct FDisp
	{
		FString Name; int32 Sim = 0, Piece = -1, NSign = 1, NV = 0;
		TArray<FVector3f> Pos, Nrm, Rest; TArray<FVector4f> Tan; TArray<FVector2D> Uv0, Uv1; TArray<FColor> Col; TArray<int32> Idx;
		TArray<uint8> SB, SW, Kind, NFlag, MNum; TArray<int32> Src, MTri; TArray<float> MW;

		TArray<FMatrix44f> Bind, TriM;

		TArray<int32> BoneOf;
		bool bNFlag = false, bMmd = false;
	};

	struct FAsset
	{
		FString Id; bool bOk = false;
		TArray<FName> Bones; TArray<FTransform> Rest;

		TArray<DsCloth::FPiece> Sims; TArray<TArray<int32>> PieceBone;
		TArray<FDisp> Disp;
		int32 PieceOf(int32 SimIndex) const { for (int32 i = 0; i < Sims.Num(); ++i) if (Sims[i].SimIndex == SimIndex) return i; return -1; }
	};
	struct FEntry { FString Id, Display; };
	struct FIndex { TMap<FString, TArray<FEntry>> Meshes; };

	static TFuture<FIndex*> GIndex; static bool GStarted = false;
	struct FLoad { TFuture<TSharedPtr<FAsset>> F; TSharedPtr<FAsset> A; bool bDone = false; };
	static TMap<FString, FLoad> GAssets;

	static FString Dir() { return FPaths::ProjectContentDir() / TEXT("Ds/Data/"); }
	static double Nu(const TSharedPtr<FJsonValue>& V, double D = 0) { return V.IsValid() && V->Type == EJson::Number ? V->AsNumber() : D; }

	static FIndex* LoadIndex()
	{
		FIndex* D = new FIndex(); FString Text; TSharedPtr<FJsonObject> J;
		if (!FFileHelper::LoadFileToString(Text, *(Dir() / TEXT("mcloth_sim.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) || !J)
		{
			UE_LOG(LogTemp, Warning, TEXT("MCLOTH mcloth_sim.json missing or broken (tools/mcloth_sim.py)")); return D;
		}
		const TSharedPtr<FJsonObject>* M = nullptr;
		if (J->TryGetObjectField(TEXT("meshes"), M)) for (const auto& E : (*M)->Values)
		{
			TArray<FEntry>& L = D->Meshes.Add(E.Key);
			for (const TSharedPtr<FJsonValue>& V : E.Value->AsArray()) { const TSharedPtr<FJsonObject> O = V->AsObject(); if (O) L.Add({ O->GetStringField(TEXT("id")), O->GetStringField(TEXT("display")) }); }
		}
		UE_LOG(LogTemp, Display, TEXT("MCLOTH index: %d Unreal meshes carry mesh cloth"), D->Meshes.Num()); return D;
	}
	static FIndex* Index() { UDsMeshCloth::Warm(); return GIndex.IsValid() && GIndex.IsReady() ? GIndex.Get() : nullptr; }

	struct FRd
	{
		const uint8* B = nullptr; int64 N = 0, At = 0; bool bBad = false;
		void Pad() { At = (At + 3) & ~int64(3); }
		const uint8* Take(int64 Sz) { if (bBad || Sz < 0 || At + Sz > N) { bBad = true; return nullptr; } const uint8* P = B + At; At += Sz; Pad(); return P; }
		template<typename T> void Get(TArray<T>& Out, int32 Num)
		{
			const uint8* P = Take(int64(sizeof(T)) * Num); if (!P) return; Out.SetNumUninitialized(Num); if (Num) FMemory::Memcpy(Out.GetData(), P, sizeof(T) * Num);
		}
		void Mats(TArray<FMatrix44f>& Out, int32 Num)
		{
			TArray<float> F; Get(F, Num * 12); if (bBad) return; Out.SetNum(Num);
			for (int32 i = 0; i < Num; ++i) { const float* Q = &F[i * 12]; Out[i] = FMatrix44f(FVector3f(Q[0], Q[1], Q[2]), FVector3f(Q[3], Q[4], Q[5]), FVector3f(Q[6], Q[7], Q[8]), FVector3f(Q[9], Q[10], Q[11])); }
		}
	};

	static bool ReadDisp(const TArray<uint8>& Bin, int64 Off, int64 Size, FDisp& D)
	{
		if (Off < 0 || Size < 40 || Off + Size > Bin.Num()) return false;
		FRd R; R.B = Bin.GetData() + Off; R.N = Size; const uint8* Hb = R.Take(40); if (!Hb) return false;
		int32 H[10]; FMemory::Memcpy(H, Hb, 40);
		if (FMemory::Memcmp(Hb, "DSMC", 4) != 0 || H[1] != 1) return false;
		const int32 NV = H[2], NI = H[3], NB = H[4], NT = H[5], NM = H[6], Fl = H[7]; D.NV = NV; D.Sim = H[8];
		R.Get(D.Pos, NV); R.Get(D.Nrm, NV); R.Get(D.Tan, NV);
		TArray<FVector2f> U; R.Get(U, NV); D.Uv0.SetNum(U.Num()); for (int32 i = 0; i < U.Num(); ++i) D.Uv0[i] = FVector2D(U[i]);
		if (Fl & 1) { R.Get(U, NV); D.Uv1.SetNum(U.Num()); for (int32 i = 0; i < U.Num(); ++i) D.Uv1[i] = FVector2D(U[i]); }
		if (Fl & 2) { TArray<uint8> C; R.Get(C, NV * 4); if (!R.bBad) { D.Col.SetNum(NV); for (int32 i = 0; i < NV; ++i) D.Col[i] = FColor(C[i * 4], C[i * 4 + 1], C[i * 4 + 2], C[i * 4 + 3]); } }
		R.Get(D.Rest, NV);
		TArray<uint32> I; R.Get(I, NI); D.Idx.SetNum(I.Num()); for (int32 i = 0; i < I.Num(); ++i) D.Idx[i] = (int32)I[i];
		R.Get(D.SB, NV * 4); R.Get(D.SW, NV * 4); R.Mats(D.Bind, NB);
		R.Get(D.Kind, NV); R.Get(D.NFlag, NV); R.Get(D.MNum, NV); R.Get(D.Src, NV); R.Get(D.MTri, NM); R.Get(D.MW, NM); R.Mats(D.TriM, NT);
		if (R.bBad || D.Idx.Num() % 3) return false;
		for (int32 i : D.Idx) if (i < 0 || i >= NV) return false;
		for (int32 v = 0; v < NV; ++v)
		{
			for (int32 k = 0; k < 4; ++k) if (D.SW[v * 4 + k] && D.SB[v * 4 + k] >= NB) return false;
			if (D.Kind[v] == 2) { if (D.Src[v] < 0 || D.Src[v] + D.MNum[v] > NM) return false; D.bMmd = true; }
			if (D.Kind[v] == 1 && D.NFlag[v]) D.bNFlag = true;
		}
		for (int32 t : D.MTri) if (t < 0 || t >= NT) return false;

		double Fs = 0;
		for (int32 t = 0; t + 2 < D.Idx.Num(); t += 3)
		{
			const FVector3f& A = D.Pos[D.Idx[t]]; const FVector3f Cr = FVector3f::CrossProduct(D.Pos[D.Idx[t + 1]] - A, D.Pos[D.Idx[t + 2]] - A);
			Fs += Cr | (D.Nrm[D.Idx[t]] + D.Nrm[D.Idx[t + 1]] + D.Nrm[D.Idx[t + 2]]);
		}
		if (Fs > 0) for (int32 t = 0; t + 2 < D.Idx.Num(); t += 3) Swap(D.Idx[t + 1], D.Idx[t + 2]);
		return true;
	}

	static TSharedPtr<FAsset> LoadAsset(FString Id)
	{
		TSharedPtr<FAsset> A = MakeShared<FAsset>(); A->Id = Id; FString Text; TSharedPtr<FJsonObject> J; TArray<uint8> Bin;
		if (!FFileHelper::LoadFileToString(Text, *(Dir() / TEXT("mcloth") / (Id + TEXT(".json")))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) || !J
			|| !FFileHelper::LoadFileToArray(Bin, *(Dir() / TEXT("mcloth") / (Id + TEXT(".bin")))))
		{
			UE_LOG(LogTemp, Warning, TEXT("MCLOTH cloth %s: files missing or broken"), *Id); return A;
		}
		TMap<FName, int32> BoneIx;
		for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("bones"))) { const FName N(*V->AsString()); BoneIx.Add(N, A->Bones.Add(N)); }
		for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("rest")))
		{
			const FJa& Q = V->AsArray(); if (Q.Num() < 12) { A->Rest.Add(FTransform::Identity); continue; }
			const FMatrix M(FVector(Nu(Q[0]), Nu(Q[1]), Nu(Q[2])), FVector(Nu(Q[3]), Nu(Q[4]), Nu(Q[5])), FVector(Nu(Q[6]), Nu(Q[7]), Nu(Q[8])), FVector(Nu(Q[9]), Nu(Q[10]), Nu(Q[11])));
			A->Rest.Add(FTransform(M));
		}
		auto Cloth = [&](FName N) -> int32 { if (const int32* I = BoneIx.Find(N)) return *I; const int32 I = A->Bones.Add(N); BoneIx.Add(N, I); return I; };
		for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("sims"))) DsCloth::ReadPiece(V->AsObject(), A->Sims.AddDefaulted_GetRef());
		A->Sims.Sort([](const DsCloth::FPiece& X, const DsCloth::FPiece& Y) { return X.SimIndex < Y.SimIndex; });
		for (const DsCloth::FPiece& P : A->Sims) { TArray<int32>& L = A->PieceBone.AddDefaulted_GetRef(); for (FName N : P.Bones) L.Add(Cloth(N)); }
		for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("displays")))
		{
			const TSharedPtr<FJsonObject> O = V->AsObject(); FDisp D; D.Name = O->GetStringField(TEXT("name")); D.NSign = Nu(O->TryGetField(TEXT("nsign")), 1) < 0 ? -1 : 1;
			if (!ReadDisp(Bin, (int64)O->GetNumberField(TEXT("off")), (int64)O->GetNumberField(TEXT("size")), D)) { UE_LOG(LogTemp, Warning, TEXT("MCLOTH cloth %s display %s: broken data"), *Id, *D.Name); continue; }
			for (const TSharedPtr<FJsonValue>& B : O->GetArrayField(TEXT("bones"))) D.BoneOf.Add(Cloth(FName(*B->AsString())));
			if (D.BoneOf.Num() != D.Bind.Num()) { UE_LOG(LogTemp, Warning, TEXT("MCLOTH cloth %s display %s: bones do not fit"), *Id, *D.Name); continue; }
			D.Piece = A->PieceOf(D.Sim);
			bool bOk = D.Piece >= 0;
			if (bOk)
			{
				const DsCloth::FPiece& P = A->Sims[D.Piece];
				for (int32 v = 0; v < D.NV && bOk; ++v) if (D.Kind[v] == 1 && (D.Src[v] < 0 || D.Src[v] >= P.N)) bOk = false;
				if (D.bMmd && D.TriM.Num() * 3 > P.Tris.Num()) bOk = false;
				for (int32 t : P.Tris) if (t < 0 || t >= P.N) bOk = false;
			}
			if (!bOk) { UE_LOG(LogTemp, Warning, TEXT("MCLOTH cloth %s display %s: sim %d does not fit"), *Id, *D.Name, D.Sim); continue; }
			A->Disp.Add(MoveTemp(D));
		}

		A->Rest.SetNum(A->Bones.Num());

		for (int32 p = 0; p < A->Sims.Num(); ++p) for (DsCloth::FRefM& M : A->Sims[p].RefM) if (M.Sim >= 0)
		{
			const int32 Q = A->PieceOf(M.Sim);
			if (Q < 0 || Q >= p) { UE_LOG(LogTemp, Warning, TEXT("MCLOTH cloth %s: layered sim from sim %d that does not run before it"), *Id, M.Sim); M.Sim = -1; M.I.Reset(); continue; }
			for (const DsCloth::FMmdInf& I : M.I) if (I.Tri < 0 || I.Tri * 3 + 2 >= A->Sims[Q].Tris.Num()) { M.Sim = -1; M.I.Reset(); break; }
		}
		A->bOk = A->Disp.Num() > 0;
		return A;
	}
	static TSharedPtr<FAsset> Asset(const FString& Id)
	{
		FLoad* L = GAssets.Find(Id);
		if (!L) { L = &GAssets.Add(Id); L->F = Async(EAsyncExecution::ThreadPool, [Id]() { return LoadAsset(Id); }); }
		if (!L->bDone && L->F.IsValid() && L->F.IsReady()) { L->A = L->F.Get(); L->bDone = true; }
		return L->bDone ? L->A : nullptr;
	}

	struct FPlan
	{
		bool bOk = false;
		TArray<TSharedPtr<FAsset>> Assets;
		struct FDraw { int32 Asset = 0, Disp = 0, Mat = 0; };
		TArray<FDraw> Draw;

		TArray<TArray<int32>> MeshBone;

		struct FThin
		{
			int32 K = 0; TArray<uint16> B; TArray<uint8> W;
			void Take(const TArray<FSkelMeshSkinWeightInfo>& X, int32 Most) { K = Most; B.SetNumUninitialized(X.Num() * K); W.SetNumUninitialized(X.Num() * K); for (int32 v = 0; v < X.Num(); ++v) for (int32 k = 0; k < K; ++k) { B[v * K + k] = (uint16)X[v].Bones[k]; W[v * K + k] = X[v].Weights[k]; } }
			TArray<FSkelMeshSkinWeightInfo> Full() const { TArray<FSkelMeshSkinWeightInfo> X; if (K) X.SetNum(W.Num() / K); for (int32 v = 0; v < X.Num(); ++v) for (int32 k = 0; k < K; ++k) { X[v].Bones[k] = B[v * K + k]; X[v].Weights[k] = W[v * K + k]; } return X; }
		};
		TArray<FThin> Weights;
		int32 Hidden = 0;
	};
	static TMap<FObjectKey, TSharedPtr<FPlan>> GPlans;

	static FORCEINLINE void Frame(const FVector3f& A, const FVector3f& B, const FVector3f& C, FVector3f& U, FVector3f& V, FVector3f& N, FVector3f& O)
	{
		O = (A + B + C) / 3.f; U = A - O; V = B - O; N = FVector3f::CrossProduct(U, V).GetSafeNormal();
	}
	static FORCEINLINE FVector3f Lin(const FMatrix44f& M, const FVector3f& P)
	{
		return FVector3f(M.M[0][0], M.M[0][1], M.M[0][2]) * P.X + FVector3f(M.M[1][0], M.M[1][1], M.M[1][2]) * P.Y + FVector3f(M.M[2][0], M.M[2][1], M.M[2][2]) * P.Z;
	}
	static FORCEINLINE FVector3f Aff(const FMatrix44f& M, const FVector3f& P) { return Lin(M, P) + FVector3f(M.M[3][0], M.M[3][1], M.M[3][2]); }
}

struct UDsMeshCloth::FInst
{
	TWeakObjectPtr<USkeletalMeshComponent> Sk; TWeakObjectPtr<UStaticMeshComponent> St; TWeakObjectPtr<UObject> Mesh;
	TSharedPtr<DsMC::FPlan> Plan; TWeakObjectPtr<UProceduralMeshComponent> PM;
	bool bActive = false, bDead = false, bFailed = false, bSleep = false, bStatic = false; float Quiet = 0;
	EVisibilityBasedAnimTickOption TickWas = EVisibilityBasedAnimTickOption::AlwaysTickPose;
	FTransform ToWorld; float Dt = 0, Owed = 0;
	struct FRunA { TArray<FTransform> CS; TArray<DsCloth::FSimState> S; TArray<TArray<FVector>> RefP, RefN; TArray<TArray<FVector3f>> XC; };
	TArray<FRunA> Runs;
	struct FOut { TArray<FVector> P, N; TArray<FProcMeshTangent> T; };
	TArray<FOut> Out;
	void Reset() { Runs.Reset(); bSleep = bAway = false; Quiet = 0; }
	  bool bAway = false; void Back() { for (FRunA& R : Runs) for (DsCloth::FSimState& X : R.S) { X.bInit = false; X.O0.Reset(); X.O1.Reset(); } }
	  void Draw();
	  void Solve();
};

void UDsMeshCloth::FInst::Solve()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(DsMClothSolve);
	const DsMC::FPlan& Pl = *Plan; const double Sc = FMath::Max(0.01, (double)ToWorld.GetMaximumAxisScale()); const float Step = FMath::Min(Dt, 1.f / 30.f);
	for (int32 a = 0; a < Pl.Assets.Num(); ++a)
	{
		const DsMC::FAsset& A = *Pl.Assets[a]; FRunA& R = Runs[a];
		for (int32 p = 0; p < A.Sims.Num(); ++p) { const TArray<int32>& Pb = A.PieceBone[p]; DsCloth::Simulate(A.Sims[p], R.S[p], ToWorld, [&](int32 B, FTransform& O) { if (!Pb.IsValidIndex(B)) return false; O = R.CS[Pb[B]] * ToWorld; return true; }, R.RefP[p], R.RefN[p], Step, Sc); }
	}
}

void UDsMeshCloth::FInst::Draw()
{
	using namespace DsMC; TRACE_CPUPROFILER_EVENT_SCOPE(DsMClothDraw);
	const FPlan& Pl = *Plan;
	float Moved = 0;
	for (int32 a = 0; a < Pl.Assets.Num(); ++a)
	{
		const FAsset& A = *Pl.Assets[a]; FRunA& R = Runs[a];
		for (int32 p = 0; p < A.Sims.Num(); ++p)
		{
			const DsCloth::FPiece& P = A.Sims[p]; const TArray<int32>& Pb = A.PieceBone[p];
			TArray<FVector>& RP = R.RefP[p]; TArray<FVector>& RN = R.RefN[p]; RP.SetNum(P.Refs.Num()); RN.SetNum(P.Refs.Num());
			for (int32 k = 0; k < P.Refs.Num(); ++k)
			{
				FVector X = FVector::ZeroVector, N = FVector::ZeroVector;
				const DsCloth::FRefM* M = P.RefM.IsValidIndex(k) && P.RefM[k].Sim >= 0 ? &P.RefM[k] : nullptr;
				if (M)
				{

					const int32 Q = A.PieceOf(M->Sim); const TArray<int32>& Tr = A.Sims[Q].Tris; const TArray<FVector3f>& Xq = R.XC[Q];
					FVector3f Xf(0), Nf(0); const FVector3f Pm(M->P), Nm(M->N);
					for (const DsCloth::FMmdInf& I : M->I)
					{
						FVector3f U, V, Z, O; Frame(Xq[Tr[I.Tri * 3]], Xq[Tr[I.Tri * 3 + 1]], Xq[Tr[I.Tri * 3 + 2]], U, V, Z, O);
						const FVector3f Ax(I.X), Ay(I.Y), Az(I.Z), Ao(I.O);
						const FVector3f L = Ax * Pm.X + Ay * Pm.Y + Az * Pm.Z + Ao; const FVector3f Ln = Ax * Nm.X + Ay * Nm.Y + Az * Nm.Z;
						Xf += (U * L.X + V * L.Y + Z * L.Z + O) * I.W; Nf += (U * Ln.X + V * Ln.Y + Z * Ln.Z) * I.W;
					}
					X = FVector(Xf); N = FVector(Nf);
				}
				else
				{
					const DsCloth::FRefV& F = P.Refs[k];
					for (int32 j = F.First; j < F.First + F.Num; ++j)
					{
						const DsCloth::FInfl& I = P.Infl[j]; if (!Pb.IsValidIndex(I.Bone)) continue; const FTransform& B = R.CS[Pb[I.Bone]];
						X += B.TransformVector(I.L) + B.GetTranslation() * I.W; N += B.TransformVectorNoScale(I.N);
					}
				}
				RP[k] = ToWorld.TransformPosition(X); RN[k] = ToWorld.TransformVectorNoScale(N).GetSafeNormal();
			}

			TArray<FVector3f>& XC = R.XC[p]; const DsCloth::FSimState& Q = R.S[p]; const bool bHad = Q.bInit && Q.O1.Num() == P.N && Q.O0.Num() == P.N, bBefore = bHad && XC.Num() == P.N; XC.SetNum(P.N); const double Al = FMath::Clamp(Q.Late * 60.0, 0.0, 1.0);
			for (int32 i = 0; i < P.N; ++i)
			{
				FVector Xw; const int32 Rf = P.RefOf[i];
				if (bHad) { const FVector O = FMath::Lerp(Q.O0[i], Q.O1[i], Al); Xw = Rf >= 0 ? RP[Rf] + ToWorld.TransformVectorNoScale(O) : ToWorld.TransformPosition(O); } else Xw = Rf >= 0 ? RP[Rf] : ToWorld.TransformPosition(P.Pos[i]);
				const FVector3f Xn(ToWorld.InverseTransformPosition(Xw)); if (bBefore) Moved = FMath::Max(Moved, (Xn - XC[i]).SizeSquared()); XC[i] = Xn;
			}
			for (const FIntPoint& M : P.Move) if (XC.IsValidIndex(M.Y) && RP.IsValidIndex(M.X)) XC[M.Y] = FVector3f(ToWorld.InverseTransformPosition(RP[M.X]));
			if (!bBefore) Moved = 1e6f;
		}
	}

	if (bStatic) { Quiet = Moved < FMath::Square(0.02f) ? Quiet + Dt : 0; if (Quiet > 1.5f) bSleep = true; }

	for (int32 d = 0; d < Pl.Draw.Num(); ++d)
	{
		const FAsset& A = *Pl.Assets[Pl.Draw[d].Asset]; const FDisp& D = A.Disp[Pl.Draw[d].Disp]; const FRunA& R = Runs[Pl.Draw[d].Asset];
		const DsCloth::FPiece& P = A.Sims[D.Piece]; const TArray<FVector3f>& XC = R.XC[D.Piece]; FOut& O = Out[d];
		O.P.SetNum(D.NV); O.N.SetNum(D.NV); O.T.SetNum(D.NV);

		TArray<FMatrix44f, TInlineAllocator<64>> Bm; Bm.SetNum(D.Bind.Num());
		for (int32 k = 0; k < D.Bind.Num(); ++k) Bm[k] = D.Bind[k] * FMatrix44f(R.CS[D.BoneOf[k]].ToMatrixWithScale());

		TArray<FVector3f> VN;
		if (D.bNFlag)
		{
			VN.Init(FVector3f::ZeroVector, P.N);
			for (int32 t = 0; t + 2 < P.Tris.Num(); t += 3)
			{
				const int32 a = P.Tris[t], b = P.Tris[t + 1], c = P.Tris[t + 2];
				const FVector3f Cr = FVector3f::CrossProduct(XC[b] - XC[a], XC[c] - XC[a]); VN[a] += Cr; VN[b] += Cr; VN[c] += Cr;
			}
			const float Sg = -(float)D.NSign; for (FVector3f& N : VN) N = N.GetSafeNormal() * Sg;
		}

		TArray<FVector3f> FU, FV, FZ, FO;
		if (D.bMmd)
		{
			const int32 NT = D.TriM.Num(); FU.SetNum(NT); FV.SetNum(NT); FZ.SetNum(NT); FO.SetNum(NT);
			for (int32 t = 0; t < NT; ++t) Frame(XC[P.Tris[t * 3]], XC[P.Tris[t * 3 + 1]], XC[P.Tris[t * 3 + 2]], FU[t], FV[t], FZ[t], FO[t]);
		}
		for (int32 v = 0; v < D.NV; ++v)
		{
			const FVector3f& Lp = D.Pos[v]; const FVector3f& Ln = D.Nrm[v]; const FVector3f Lt(D.Tan[v].X, D.Tan[v].Y, D.Tan[v].Z);
			FVector3f X(0), N(0), T(0); bool bSkin = false;
			for (int32 k = 0; k < 4; ++k)
			{
				const uint8 W = D.SW[v * 4 + k]; if (!W) continue; const float Wf = W / 255.f; const FMatrix44f& M = Bm[D.SB[v * 4 + k]];
				X += Aff(M, Lp) * Wf; N += Lin(M, Ln) * Wf; T += Lin(M, Lt) * Wf; bSkin = true;
			}
			if (!bSkin) { X = Lp; N = Ln; T = Lt; }
			if (D.Kind[v] == 1)
			{

				X = XC[D.Src[v]]; if (D.NFlag[v]) N = VN[D.Src[v]];
			}
			else if (D.Kind[v] == 2)
			{

				X = N = T = FVector3f::ZeroVector;
				for (int32 j = D.Src[v]; j < D.Src[v] + D.MNum[v]; ++j)
				{
					const int32 t = D.MTri[j]; const float Wf = D.MW[j]; const FMatrix44f& M = D.TriM[t];
					const FVector3f L = Aff(M, Lp), Lnn = Lin(M, Ln), Ltt = Lin(M, Lt);
					X += (FU[t] * L.X + FV[t] * L.Y + FZ[t] * L.Z + FO[t]) * Wf;
					N += (FU[t] * Lnn.X + FV[t] * Lnn.Y + FZ[t] * Lnn.Z) * Wf;
					T += (FU[t] * Ltt.X + FV[t] * Ltt.Y + FZ[t] * Ltt.Z) * Wf;
				}
			}
			N = N.GetSafeNormal(); T = (T - N * (T | N)).GetSafeNormal();
			O.P[v] = FVector(X); O.N[v] = FVector(N); O.T[v] = FProcMeshTangent(FVector(T), D.Tan[v].W < 0);
		}
	}
}

bool UDsMeshCloth::On() { return CVarDsMeshCloth.GetValueOnGameThread() != 0; }

void UDsMeshCloth::Warm() { if (DsMC::GStarted) return; DsMC::GStarted = true; DsMC::GIndex = Async(EAsyncExecution::ThreadPool, &DsMC::LoadIndex); }

TStatId UDsMeshCloth::GetStatId() const { RETURN_QUICK_DECLARE_CYCLE_STAT(UDsMeshCloth, STATGROUP_Tickables); }

void UDsMeshCloth::Initialize(FSubsystemCollectionBase& C) { Super::Initialize(C); Warm(); }

void UDsMeshCloth::OnWorldBeginPlay(UWorld& W)
{
	Super::OnWorldBeginPlay(W);
	for (ULevel* L : W.GetLevels()) Scan(L);
	Added = FWorldDelegates::LevelAddedToWorld.AddWeakLambda(this, [this](ULevel* L, UWorld* In) { if (In == GetWorld()) Scan(L); });
}

void UDsMeshCloth::Deinitialize()
{
	FWorldDelegates::LevelAddedToWorld.Remove(Added); if (Going.Num()) { UE::Tasks::Wait(Going); Going.Reset(); }
	for (const TSharedPtr<FInst>& I : Insts)
	{
		if (!I->bActive) continue;
		if (USkeletalMeshComponent* Sk = I->Sk.Get()) for (int32 L = 0; I->Plan && L < I->Plan->Weights.Num(); ++L) Sk->ClearSkinWeightOverride(L);
		if (UStaticMeshComponent* St = I->St.Get()) St->SetVisibility(true, false);
	}
	Insts.Reset(); Known.Reset(); Super::Deinitialize();
}

void UDsMeshCloth::Watch(USkeletalMeshComponent* C)
{
	if (!C || !C->GetWorld()) return; if (UDsMeshCloth* S = C->GetWorld()->GetSubsystem<UDsMeshCloth>()) S->Add(C, nullptr);
}

void UDsMeshCloth::Add(USkeletalMeshComponent* Sk, UStaticMeshComponent* St)
{
	UObject* C = Sk ? (UObject*)Sk : (UObject*)St; if (!C || Known.Contains(FObjectKey(C))) return; Known.Add(FObjectKey(C));
	TSharedPtr<FInst> I = MakeShared<FInst>(); I->Sk = Sk; I->St = St; I->bStatic = St != nullptr; Insts.Add(I);
}

void UDsMeshCloth::Scan(ULevel* L)
{
	if (!L || !GetWorld()) return; DsMC::FIndex* X = DsMC::Index();

	if (!X) { TWeakObjectPtr<ULevel> W(L); GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, W]() { if (W.IsValid()) Scan(W.Get()); })); return; }
	int32 N = 0;
	for (AActor* A : L->Actors)
	{
		if (!A) continue; TInlineComponentArray<UStaticMeshComponent*> Cs(A);
		for (UStaticMeshComponent* S : Cs) { UStaticMesh* M = S ? S->GetStaticMesh() : nullptr; if (M && X->Meshes.Contains(UDsPieces::Named(M).ToString())) { Add(nullptr, S); ++N; } }
	}
	if (N) UE_LOG(LogTemp, Display, TEXT("MCLOTH level %s: %d props with mesh cloth"), *L->GetOuter()->GetName(), N);
}

static TSharedPtr<DsMC::FPlan> MakePlan(UObject* MeshObj, const TArray<DsMC::FEntry>& Es, bool& bWait)
{
	using namespace DsMC;
	bWait = false; TSharedPtr<FPlan> Pl = MakeShared<FPlan>(); TMap<FString, int32> AIx;
	for (const FEntry& E : Es)
	{
		TSharedPtr<FAsset> A = Asset(E.Id); if (!A) { bWait = true; continue; } if (!A->bOk) continue;
		int32 Ai = -1; if (const int32* F = AIx.Find(E.Id)) Ai = *F; else { Ai = Pl->Assets.Add(A); AIx.Add(E.Id, Ai); }
		for (int32 d = 0; d < A->Disp.Num(); ++d) if (A->Disp[d].Name == E.Display && !Pl->Draw.ContainsByPredicate([&](const FPlan::FDraw& X) { return X.Asset == Ai && X.Disp == d; })) Pl->Draw.Add({ Ai, d, 0 });
	}
	if (bWait) return nullptr;
	const FString Name = MeshObj->GetName();
	if (!Pl->Draw.Num()) { UE_LOG(LogTemp, Warning, TEXT("MCLOTH mesh %s: no cloth data could be read"), *Name); return Pl; }

	if (UStaticMesh* SM = Cast<UStaticMesh>(MeshObj))
	{

		const FBox Bb = SM->GetBoundingBox(); FBox Db(ForceInit);
		for (const FPlan::FDraw& Dr : Pl->Draw) for (const FVector3f& P : Pl->Assets[Dr.Asset]->Disp[Dr.Disp].Rest) Db += FVector(P);
		const double Tol = 1.0 + 0.01 * Bb.GetSize().Size();
		if (!Bb.IsValid || (Bb.Min - Db.Min).GetAbsMax() > Tol || (Bb.Max - Db.Max).GetAbsMax() > Tol)
		{
			UE_LOG(LogTemp, Warning, TEXT("MCLOTH prop %s: the imported piece %s is not the cloth's %s (left static)"), *Name, *Bb.ToString(), *Db.ToString()); return Pl;
		}
		Pl->bOk = true; UE_LOG(LogTemp, Display, TEXT("MCLOTH prop %s: %d cloth pieces"), *Name, Pl->Draw.Num()); return Pl;
	}

	USkeletalMesh* SK = Cast<USkeletalMesh>(MeshObj); FSkeletalMeshRenderData* RD = SK ? SK->GetResourceForRendering() : nullptr;
	if (!RD || !RD->LODRenderData.Num()) { UE_LOG(LogTemp, Warning, TEXT("MCLOTH mesh %s: no render data"), *Name); return Pl; }

	const FReferenceSkeleton& RS = SK->GetRefSkeleton();
	for (const TSharedPtr<FAsset>& A : Pl->Assets)
	{
		TArray<int32>& Mb = Pl->MeshBone.AddDefaulted_GetRef(); for (FName N : A->Bones) Mb.Add(RS.FindBoneIndex(N));
		TSet<int32> Need; for (int32 p = 0; p < A->Sims.Num(); ++p) for (int32 B : A->Sims[p].Need) if (A->PieceBone[p].IsValidIndex(B)) Need.Add(A->PieceBone[p][B]);
		for (const FPlan::FDraw& Dr : Pl->Draw) if (Pl->Assets[Dr.Asset] == A) for (int32 B : A->Disp[Dr.Disp].BoneOf) Need.Add(B);
		for (int32 B : Need) if (!Mb.IsValidIndex(B) || Mb[B] == INDEX_NONE)
		{
			UE_LOG(LogTemp, Warning, TEXT("MCLOTH mesh %s: cloth %s needs the bone %s the mesh has not got (left as imported)"), *Name, *A->Id, A->Bones.IsValidIndex(B) ? *A->Bones[B].ToString() : TEXT("?")); return Pl;
		}
	}

	int32 Found = 0, All = 0;
	for (int32 Lod = 0; Lod < RD->LODRenderData.Num(); ++Lod)
	{

	if (const FSkeletalMeshLODInfo* Li = SK->GetLODInfo(Lod); Lod && Li && Li->ScreenSize.Default * 1.2f < SK->GetBounds().SphereRadius / (3500.f * 0.36f)) break;
	FSkeletalMeshLODRenderData& Ld = RD->LODRenderData[Lod]; const FPositionVertexBuffer& Pb = Ld.StaticVertexBuffers.PositionVertexBuffer;
	const FStaticMeshVertexBuffer& Vb = Ld.StaticVertexBuffers.StaticMeshVertexBuffer; const FSkinWeightVertexBuffer& Wb = Ld.SkinWeightVertexBuffer; const int32 NV = (int32)Pb.GetNumVertices();
	if (!NV || !Pb.GetVertexData() || !Vb.GetTexCoordData() || !Wb.GetDataVertexBuffer() || !Wb.GetDataVertexBuffer()->GetWeightData() || (int32)Wb.GetNumVertices() != NV || (int32)Vb.GetNumVertices() != NV)
	{
		if (Lod) break; UE_LOG(LogTemp, Warning, TEXT("MCLOTH mesh %s: no CPU copy of its vertices (left as imported)"), *Name); return Pl;
	}
	TMultiMap<FIntVector, int32> Cell; Cell.Reserve(NV);
	auto Key = [](const FVector3f& P) { return FIntVector(FMath::RoundToInt(P.X * 10.f), FMath::RoundToInt(P.Y * 10.f), FMath::RoundToInt(P.Z * 10.f)); };
	for (int32 v = 0; v < NV; ++v) Cell.Add(Key(Pb.VertexPosition(v)), v);
	TBitArray<> Cloth(false, NV); TArray<int32> Hit; bool bWhole = true;
	for (FPlan::FDraw& Dr : Pl->Draw)
	{
		const FDisp& D = Pl->Assets[Dr.Asset]->Disp[Dr.Disp]; TMap<int32, int32> SecVotes; int32 Got = 0;
		for (int32 v = 0; v < D.NV; ++v)
		{
			const FIntVector K = Key(D.Rest[v]); bool bAny = false; const FVector2f U0((float)D.Uv0[v].X, (float)D.Uv0[v].Y);
			for (int32 dx = -1; dx <= 1; ++dx) for (int32 dy = -1; dy <= 1; ++dy) for (int32 dz = -1; dz <= 1; ++dz)
			{
				Hit.Reset(); Cell.MultiFind(K + FIntVector(dx, dy, dz), Hit);
				for (int32 u : Hit)
				{
					if ((Pb.VertexPosition(u) - D.Rest[v]).SizeSquared() > 0.0025f) continue;

					const FVector2f Uu = Vb.GetVertexUV(u, 0); if ((Uu - U0).GetAbsMax() > FMath::Max(0.004f, 0.002f * U0.GetAbsMax())) continue;
					bAny = true; if (Cloth[u]) continue; Cloth[u] = true;
					for (const FSkelMeshRenderSection& Sc : Ld.RenderSections) if ((uint32)u >= Sc.BaseVertexIndex && (uint32)u < Sc.BaseVertexIndex + Sc.NumVertices) { SecVotes.FindOrAdd(Sc.MaterialIndex)++; break; }
				}
			}
			Got += bAny ? 1 : 0;
		}
		if (!Lod) { int32 Best = 0, Bv = -1; for (const auto& S : SecVotes) if (S.Value > Bv) { Bv = S.Value; Best = S.Key; } Dr.Mat = Best; Found += Got; All += D.NV; }

		if (Lod && Got < D.NV * 98 / 100) { bWhole = false; break; }
		if (Got < D.NV * 98 / 100) { UE_LOG(LogTemp, Warning, TEXT("MCLOTH mesh %s: display %s found %d of %d vertices (left as imported)"), *Name, *D.Name, Got, D.NV); return Pl; }
	}

	if (!bWhole) break;
	TArray<FSkelMeshSkinWeightInfo> Ww; Ww.SetNum(NV); const int32 MaxInf = FMath::Min((int32)Wb.GetMaxBoneInfluences(), (int32)MAX_TOTAL_INFLUENCES);
	for (const FSkelMeshRenderSection& Sc : Ld.RenderSections) for (uint32 v = Sc.BaseVertexIndex; v < Sc.BaseVertexIndex + Sc.NumVertices && (int32)v < NV; ++v)
	{
		FSkelMeshSkinWeightInfo& W = Ww[v]; if (Cloth[v]) { Pl->Hidden += Lod == 0; continue; }
		int32 Sum = 0, Big = -1;
		for (int32 k = 0; k < MaxInf; ++k)
		{
			const uint32 Bi = Wb.GetBoneIndex(v, k); const int32 Wt = (int32)((Wb.GetBoneWeight(v, k) * 255u + 32767u) / 65535u); if (!Wt || !Sc.BoneMap.IsValidIndex(Bi)) continue;
			W.Bones[k] = Sc.BoneMap[Bi]; W.Weights[k] = (uint8)Wt; Sum += Wt; if (Big < 0 || Wt > W.Weights[Big]) Big = k;
		}
		if (Big >= 0 && Sum != 255) W.Weights[Big] = (uint8)FMath::Clamp((int32)W.Weights[Big] + 255 - Sum, 1, 255);
	}
	Pl->Weights.AddDefaulted_GetRef().Take(Ww, FMath::Max(1, MaxInf));
	}
	Pl->bOk = true;
	UE_LOG(LogTemp, Display, TEXT("MCLOTH mesh %s: %d cloth pieces, %d of %d vertices found, %d mesh vertices drawn by the cloth, on %d of %d LODs"), *Name, Pl->Draw.Num(), Found, All, Pl->Hidden, Pl->Weights.Num(), RD->LODRenderData.Num());
	return Pl;
}

void UDsMeshCloth::Tick(float Dt)
{
	using namespace DsMC;
	Super::Tick(Dt);

	{ TRACE_CPUPROFILER_EVENT_SCOPE(DsMClothWait); if (Going.Num()) { UE::Tasks::Wait(Going); Going.Reset(); } }
	FIndex* X = Index(); if (!X || !Insts.Num()) return; const bool bOn = On();
	FVector Eye = FVector::ZeroVector; bool bEye = false;
	if (APlayerController* Pc = GetWorld()->GetFirstPlayerController()) if (Pc->PlayerCameraManager) { Eye = Pc->PlayerCameraManager->GetCameraLocation(); bEye = true; }
	TArray<FInst*> Run; TArray<TSharedPtr<FInst>> Mine;
	const UGameUserSettings* Gs = GEngine ? GEngine->GetGameUserSettings() : nullptr; const int32 Md = FMath::Clamp(Gs ? Gs->GetViewDistanceQuality() : 3, 0, 3);
	static const double Rs[4] = { 0.4, 0.6, 0.85, 1.0 }, Ws[4] = { 500, 900, 1500, 2200 }; static const uint64 Ts[4] = { 3, 2, 2, 2 }; const double Reach = Rs[Md], Whole = Ws[Md]; const uint64 Turns = Ts[Md];
	for (int32 i = Insts.Num() - 1; i >= 0; --i)
	{
		FInst& I = *Insts[i]; USkeletalMeshComponent* Sk = I.Sk.Get(); UStaticMeshComponent* St = I.St.Get();
		UPrimitiveComponent* C = Sk ? (UPrimitiveComponent*)Sk : (UPrimitiveComponent*)St;
		auto Off = [&]()
		{
			if (!I.bActive) return; I.bActive = false;
			if (Sk) { for (int32 L = 0; I.Plan && L < I.Plan->Weights.Num(); ++L) Sk->ClearSkinWeightOverride(L); if (!Sk->LeaderPoseComponent.IsValid()) Sk->VisibilityBasedAnimTickOption = I.TickWas; }
			if (St) St->SetVisibility(true, false);
			if (UProceduralMeshComponent* M = I.PM.Get()) M->SetVisibility(false);
		};
		if (!C || I.bDead)
		{
			Off(); if (UProceduralMeshComponent* M = I.PM.Get()) M->DestroyComponent();
			if (C) Known.Remove(FObjectKey(C)); Insts.RemoveAtSwap(i); continue;
		}

		if (St && !I.bActive)
		{
			bool bTaken = false; for (USceneComponent* Ch : St->GetAttachChildren()) if (Cast<USkeletalMeshComponent>(Ch)) bTaken = true;
			if (bTaken) { I.bDead = true; continue; }
		}
		UObject* Mesh = Sk ? (UObject*)Sk->GetSkeletalMeshAsset() : (UObject*)St->GetStaticMesh();
		if (Mesh != I.Mesh.Get())
		{

			Off(); if (UProceduralMeshComponent* M = I.PM.Get()) M->DestroyComponent(); I.PM.Reset(); I.Plan.Reset(); I.Reset(); I.bFailed = false; I.Mesh = Mesh;
		}
		if (!Mesh || I.bFailed) continue;
		if (!I.Plan)
		{
			const TArray<FEntry>* Es = X->Meshes.Find(Mesh->GetName()); if (!Es) { I.bFailed = true; continue; }
			if (TSharedPtr<FPlan>* F = GPlans.Find(FObjectKey(Mesh))) I.Plan = *F;
			else { bool bWait = false; TSharedPtr<FPlan> P = MakePlan(Mesh, *Es, bWait); if (bWait) continue; GPlans.Add(FObjectKey(Mesh), P); I.Plan = P; }
			if (!I.Plan->bOk) { I.bFailed = true; continue; }
		}

		const double Far = bEye ? FVector::Dist(C->Bounds.Origin, Eye) : 0.0;
		bool bWant = bOn && C->IsRegistered() && Far < (I.bActive ? 3500.0 : 2500.0) * Reach && (!C->GetOwner() || !C->GetOwner()->IsHidden());
		if (Sk) bWant = bWant && Sk->IsVisible() && Sk->GetPredictedLODLevel() < I.Plan->Weights.Num();
		if (!bWant) { Off(); continue; }
		if (!I.bActive)
		{
			UProceduralMeshComponent* M = I.PM.Get();
			if (!M)
			{
				M = NewObject<UProceduralMeshComponent>(C->GetOwner() ? (UObject*)C->GetOwner() : (UObject*)C, NAME_None, RF_Transient); M->SetupAttachment(C); M->SetRelativeTransform(FTransform::Identity);
				M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetCanEverAffectNavigation(false); M->SetGenerateOverlapEvents(false);
				M->CastShadow = C->CastShadow; M->LightingChannels = C->LightingChannels;
				M->RegisterComponent(); I.PM = M;
				I.Out.SetNum(I.Plan->Draw.Num());
				for (int32 d = 0; d < I.Plan->Draw.Num(); ++d)
				{
					const FPlan::FDraw& Dr = I.Plan->Draw[d]; const FDisp& D = I.Plan->Assets[Dr.Asset]->Disp[Dr.Disp];
					TArray<FVector> P, N; TArray<FProcMeshTangent> T; P.SetNum(D.NV); N.SetNum(D.NV); T.SetNum(D.NV);
					for (int32 v = 0; v < D.NV; ++v) { P[v] = FVector(D.Rest[v]); N[v] = FVector(D.Nrm[v]); T[v] = FProcMeshTangent(FVector(D.Tan[v].X, D.Tan[v].Y, D.Tan[v].Z), D.Tan[v].W < 0); }
					static const TArray<FVector2D> NoUv;
					M->CreateMeshSection(d, P, D.Idx, N, D.Uv0, D.Uv1, NoUv, NoUv, D.Col, T, false);
					M->SetMaterial(d, Sk ? Sk->GetMaterial(Dr.Mat) : St->GetMaterial(0));
				}
			}
			if (Sk)
			{
				for (int32 L = 0; L < I.Plan->Weights.Num(); ++L) Sk->SetSkinWeightOverride(L, I.Plan->Weights[L].Full());

				if (!Sk->LeaderPoseComponent.IsValid()) { I.TickWas = Sk->VisibilityBasedAnimTickOption; Sk->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones; }
			}
			if (St) St->SetVisibility(false, false);
			M->SetVisibility(true); I.bActive = true; I.Reset();
			const int32 NA = I.Plan->Assets.Num(); I.Runs.SetNum(NA);
			for (int32 a = 0; a < NA; ++a)
			{
				const FAsset& A = *I.Plan->Assets[a]; FInst::FRunA& R = I.Runs[a]; const int32 NS = A.Sims.Num();
				R.CS.SetNum(A.Bones.Num()); R.S.SetNum(NS); R.RefP.SetNum(NS); R.RefN.SetNum(NS); R.XC.SetNum(NS);
				if (St) for (int32 b = 0; b < A.Bones.Num(); ++b) R.CS[b] = A.Rest[b];
			}
		}
		if (I.bSleep) continue;

		if (Sk && Far > 1000) { const double Tn = GetWorld()->GetTimeSeconds(); const UProceduralMeshComponent* M = I.PM.Get(); if ((Tn - Sk->GetLastRenderTimeOnScreen() > 1 && (!M || Tn - M->GetLastRenderTimeOnScreen() > 1)) || !Ds::InView(GetWorld(), Sk->Bounds.Origin, Sk->Bounds.SphereRadius)) { I.bAway = true; continue; } }
		if (I.bAway) { I.bAway = false; I.Back(); }
		if (St && Far > 1000 && !Ds::InView(GetWorld(), C->Bounds.Origin, C->Bounds.SphereRadius)) continue;
		I.Owed = FMath::Min(I.Owed + Dt, 0.1f); if (Far > Whole && (GFrameCounter + (uint64)i) % Turns) continue;

		if (Sk) for (int32 a = 0; a < I.Runs.Num(); ++a)
		{
			const TArray<int32>& Mb = I.Plan->MeshBone[a]; FInst::FRunA& R = I.Runs[a];
			for (int32 b = 0; b < Mb.Num(); ++b) R.CS[b] = Mb[b] != INDEX_NONE ? Sk->GetBoneTransform(Mb[b], FTransform::Identity) : FTransform::Identity;
		}
		I.ToWorld = C->GetComponentTransform(); I.Dt = I.Owed; I.Owed = 0; Run.Add(&I); Mine.Add(Insts[i]);
	}
	if (!Run.Num() || Dt <= 0) return;
	const double T0 = FPlatformTime::Seconds();
	ParallelFor(Run.Num(), [&](int32 k) { Run[k]->Draw(); });
	int32 Verts = 0; static const TArray<FVector2D> NoUv; static const TArray<FColor> NoC;
	for (FInst* I : Run)
	{
		UProceduralMeshComponent* M = I->PM.Get(); if (!M) continue;
		for (int32 d = 0; d < I->Out.Num(); ++d) { M->UpdateMeshSection(d, I->Out[d].P, I->Out[d].N, NoUv, NoUv, NoUv, NoUv, NoC, I->Out[d].T); Verts += I->Out[d].P.Num(); }

		const UMeshComponent* Src = I->Sk.IsValid() ? (const UMeshComponent*)I->Sk.Get() : I->St.Get(); if (!Src) continue; const int32 Nd = I->Out.Num(); UMaterialInterface* Rim = Src->GetOverlayMaterial(); const bool bMade = M->GetNumSections() >= 2 * Nd;
		for (int32 d = 0; d < Nd && d < I->Plan->Draw.Num(); ++d)
		{
			const DsMC::FPlan::FDraw& Dr = I->Plan->Draw[d]; if (UMaterialInterface* Now_ = Src->GetMaterial(I->Sk.IsValid() ? Dr.Mat : 0); Now_ && M->GetMaterial(d) != Now_) M->SetMaterial(d, Now_);
			if (!Rim) { if (bMade && M->IsMeshSectionVisible(Nd + d)) M->SetMeshSectionVisible(Nd + d, false); continue; }
			if (!bMade) { const DsMC::FDisp& D = I->Plan->Assets[Dr.Asset]->Disp[Dr.Disp]; M->CreateMeshSection(Nd + d, I->Out[d].P, D.Idx, I->Out[d].N, D.Uv0, D.Uv1, NoUv, NoUv, D.Col, I->Out[d].T, false); }
			else { if (!M->IsMeshSectionVisible(Nd + d)) M->SetMeshSectionVisible(Nd + d, true); M->UpdateMeshSection(Nd + d, I->Out[d].P, I->Out[d].N, NoUv, NoUv, NoUv, NoUv, NoC, I->Out[d].T); }
			if (M->GetMaterial(Nd + d) != Rim) M->SetMaterial(Nd + d, Rim);
		}
	}

	for (const TSharedPtr<FInst>& I : Mine) if (!I->bSleep) Going.Add(UE::Tasks::Launch(TEXT("DsMeshCloth"), [I]() { I->Solve(); }, UE::Tasks::ETaskPriority::BackgroundHigh));
	const double Now = FPlatformTime::Seconds();
	if (Now > LogAt) { LogAt = Now + 10; UE_LOG(LogTemp, Display, TEXT("MCLOTH %d meshes moving of %d watched, %d vertices, %.2f ms"), Run.Num(), Insts.Num(), Verts, (Now - T0) * 1000.0); }
}

#if !UE_BUILD_SHIPPING

static FAutoConsoleCommandWithWorld CDsBodies(TEXT("ds.Bodies"), TEXT("Lists the skeletal meshes in the picture: LOD, vertices, ball, metres"), FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W)
{
	const APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr; if (!PC || !PC->PlayerCameraManager) return; const FVector Eye = PC->PlayerCameraManager->GetCameraLocation(); struct FRow { int32 V; FString S; }; TArray<FRow> R; int32 Now = 0, Fine = 0, All = 0;
	for (TObjectIterator<USkeletalMeshComponent> It; It; ++It)
	{
		USkeletalMeshComponent* C = *It; if (C->GetWorld() != W || !C->IsRegistered()) continue; ++All; const FSkeletalMeshRenderData* D = C->GetSkeletalMeshRenderData(); if (!D || !D->LODRenderData.Num() || !C->IsVisible() || !C->WasRecentlyRendered(0.2f)) continue;
		const int32 L = FMath::Clamp(C->GetPredictedLODLevel(), 0, D->LODRenderData.Num() - 1), V = D->LODRenderData[L].GetNumVertices(), V0 = D->LODRenderData[0].GetNumVertices(); Now += V; Fine += V0;
		R.Add({ V, FString::Printf(TEXT("%s of %s LOD %d/%d %d (%d) vertices, ball %.0f (mesh %.0f) cm, %.1f m"), *C->GetSkeletalMeshAsset()->GetName(), C->GetOwner() ? *C->GetOwner()->GetName() : TEXT("-"), L, D->LODRenderData.Num(), V, V0, C->Bounds.SphereRadius, C->GetSkeletalMeshAsset()->GetBounds().SphereRadius, FVector::Dist(Eye, C->Bounds.Origin) / 100) });
	}
	R.Sort([](const FRow& A, const FRow& B) { return A.V > B.V; }); UE_LOG(LogTemp, Display, TEXT("BODIES %d of %d drawn, %d vertices (first LOD %d)"), R.Num(), All, Now, Fine); for (int32 i = 0; i < FMath::Min(40, R.Num()); ++i) UE_LOG(LogTemp, Display, TEXT("BODIES   %s"), *R[i].S);
}));
#endif
