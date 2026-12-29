#include "DsJiggle.h"
#include "DsEnemy.h"
#include "Async/Async.h"
#include "BoneContainer.h"
#include "BonePose.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

static TAutoConsoleVariable<int32> CVarDsJiggle(TEXT("ds.Jiggle"), 1, TEXT("Flesh thrown by a blow that does not make the creature reel (the original's additive hit clips): 1 on, 0 off."));

namespace DsJiggle
{

	struct FTrack { FName Bone; TArray<FQuat> Q; TArray<FVector> P, S; };
	struct FClip { FString Name; int32 N = 0; float Fps = 30; TArray<FTrack> T; float Len() const { return FMath::Max(N - 1, 1) / Fps; } };

	struct FState { FString Name; int32 By = 0; bool bLine = false; TArray<TPair<const FClip*, float>> A; };
	struct FRule { TArray<FString> Who; const FState* To = nullptr; };
	struct FPart { FString Name; FName Bone; TArray<TArray<double>> Shapes; };

	struct FArea { TArray<FString> Who; const FState* To = nullptr; FName Bone; FVector U, R; bool bOnly = false; };
	struct FBeing { TMap<FString, FClip> Clips; TMap<FString, FState> States; TArray<FRule> On[4]; TArray<FArea> Areas; TArray<FPart> Parts; TMap<FName, FTransform> Rest; bool bTold = false; };
	struct FData { TMap<FString, TUniquePtr<FBeing>> Of; };
	struct FRec { double At[2] = { 0, 0 }; FNow N[2]; };

	static TFuture<FData*> GLoad; static bool GStarted = false; static TMap<TWeakObjectPtr<const ADsFighter>, FRec> GLive; static FVector GWay = FVector::ZeroVector;

	typedef TArray<TSharedPtr<FJsonValue>> FJa;
	static const FJa& Arr(const TSharedPtr<FJsonObject>& O, const TCHAR* K) { static const FJa None; const FJa* A = nullptr; return O.IsValid() && O->TryGetArrayField(K, A) ? *A : None; }

	static FData* Load()
	{
		FData* D = new FData; FString Text; TSharedPtr<FJsonObject> J; const double T0 = FPlatformTime::Seconds(); int32 Clips = 0;
		if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/addhit.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) || !J) { UE_LOG(LogTemp, Warning, TEXT("Ds: addhit.json missing or broken, no flesh is thrown by blows")); return D; }
		for (const auto& E : J->Values)
		{
			const TSharedPtr<FJsonObject>* Oc = nullptr; if (!E.Value->TryGetObject(Oc)) continue; const TSharedPtr<FJsonObject>& O = *Oc;
			TUniquePtr<FBeing>& Up = D->Of.Add(FString(E.Key)); Up = MakeUnique<FBeing>(); FBeing& C = *Up; const TSharedPtr<FJsonObject>* Sub = nullptr;
			if (O->TryGetObjectField(TEXT("clips"), Sub)) for (const auto& X : (*Sub)->Values)
			{
				const TSharedPtr<FJsonObject> K = X.Value->AsObject(); FClip& L = C.Clips.Add(FString(X.Key)); L.Name = FString(X.Key); L.N = K->GetIntegerField(TEXT("n")); L.Fps = FMath::Max(1.f, (float)K->GetNumberField(TEXT("fps"))); ++Clips;
				for (const TSharedPtr<FJsonValue>& Tv : Arr(K, TEXT("t")))
				{
					const FJa& T = Tv->AsArray(); FTrack& R = L.T.AddDefaulted_GetRef(); R.Bone = FName(*T[0]->AsString()); const FJa &Q = T[1]->AsArray(), &P = T[2]->AsArray();
					if (Q.Num() == L.N * 4) for (int32 i = 0; i < Q.Num(); i += 4) R.Q.Add(FQuat(Q[i]->AsNumber(), Q[i + 1]->AsNumber(), Q[i + 2]->AsNumber(), Q[i + 3]->AsNumber()).GetNormalized());
					if (P.Num() == L.N * 3) for (int32 i = 0; i < P.Num(); i += 3) R.P.Add(FVector(P[i]->AsNumber(), P[i + 1]->AsNumber(), P[i + 2]->AsNumber()));
					if (T.Num() > 3) { const FJa& S = T[3]->AsArray(); if (S.Num() == L.N * 3) for (int32 i = 0; i < S.Num(); i += 3) R.S.Add(FVector(S[i]->AsNumber(), S[i + 1]->AsNumber(), S[i + 2]->AsNumber())); }
				}
			}

			if (O->TryGetObjectField(TEXT("states"), Sub)) for (const auto& X : (*Sub)->Values)
			{
				const TSharedPtr<FJsonObject> K = X.Value->AsObject(); FState& S = C.States.Add(FString(X.Key)); S.Name = FString(X.Key); S.bLine = K->HasField(TEXT("line")); const FString By = K->GetStringField(TEXT("by"));
				S.By = By == TEXT("AdditiveDamageDirOG") ? 1 : By == TEXT("AdditiveDamageHitVelocityAngleY") ? 2 : By == TEXT("AdditiveDamagedRagdollBodyIndex") ? 3 : 0;
				for (const TSharedPtr<FJsonValue>& A : Arr(K, TEXT("a"))) if (const FClip* L = C.Clips.Find(A->AsArray()[0]->AsString())) S.A.Add({ L, (float)A->AsArray()[1]->AsNumber() });
			}
			if (O->TryGetObjectField(TEXT("on"), Sub)) for (const auto& X : (*Sub)->Values)
			{
				const int32 Kind = FCString::Atoi(*FString(X.Key)); if (Kind < 1 || Kind > 3) continue;
				for (const TSharedPtr<FJsonValue>& R : X.Value->AsArray()) { FRule& U = C.On[Kind].AddDefaulted_GetRef(); const FJa& A = R->AsArray(); if (A[0]->Type == EJson::Array) for (const auto& W : A[0]->AsArray()) U.Who.Add(W->AsString()); U.To = C.States.Find(A[1]->AsString()); }
			}
			for (const TSharedPtr<FJsonValue>& X : Arr(O, TEXT("area")))
			{
				const TSharedPtr<FJsonObject> K = X->AsObject(); FArea& A = C.Areas.AddDefaulted_GetRef(); for (const auto& W : Arr(K, TEXT("who"))) A.Who.Add(W->AsString()); A.To = C.States.Find(K->GetStringField(TEXT("state"))); A.Bone = FName(*K->GetStringField(TEXT("bone"))); A.bOnly = K->GetIntegerField(TEXT("only")) != 0;
				const FJa &U = Arr(K, TEXT("u")), &Rr = Arr(K, TEXT("r")); A.U = FVector(U[0]->AsNumber(), U[1]->AsNumber(), U[2]->AsNumber()); A.R = FVector(Rr[0]->AsNumber(), Rr[1]->AsNumber(), Rr[2]->AsNumber());
			}
			for (const TSharedPtr<FJsonValue>& X : Arr(O, TEXT("bodies"))) { const FJa& A = X->AsArray(); FPart& P = C.Parts.AddDefaulted_GetRef(); P.Name = A[0]->AsString(); P.Bone = FName(*A[1]->AsString()); for (const auto& S : A[2]->AsArray()) { TArray<double>& V = P.Shapes.AddDefaulted_GetRef(); for (const auto& N : S->AsArray()) V.Add(N->AsNumber()); } }
			if (O->TryGetObjectField(TEXT("rest"), Sub)) for (const auto& X : (*Sub)->Values) { const FJa& A = X.Value->AsArray(); auto N = [&A](int32 i) { return A[i]->AsNumber(); }; if (A.Num() == 7) C.Rest.Add(FName(*FString(X.Key)), FTransform(FQuat(N(0), N(1), N(2), N(3)).GetNormalized(), FVector(N(4), N(5), N(6)))); }
		}
		UE_LOG(LogTemp, Display, TEXT("Ds: hit clips of %d creatures: %d, read in %.0f ms"), D->Of.Num(), Clips, (FPlatformTime::Seconds() - T0) * 1000); return D;
	}
	static const FData* Get() { if (!GStarted) { GStarted = true; GLoad = Async(EAsyncExecution::ThreadPool, &Load); } return GLoad.IsReady() ? GLoad.Get() : nullptr; }

	static double Off(const TArray<double>& S, const FVector& P)
	{
		auto V = [&S](int32 i) { return FVector(S[i], S[i + 1], S[i + 2]); };
		if (S.Num() == 7) return FMath::PointDistToSegment(P, V(0), V(3)) - S[6];
		if (S.Num() != 15) return 1e6;
		const FVector D = P - V(0), Q(FMath::Abs(D | V(3)) - S[12], FMath::Abs(D | V(6)) - S[13], FMath::Abs(D | V(9)) - S[14]); return Q.ComponentMax(FVector::ZeroVector).Size() + FMath::Min(Q.GetMax(), 0.);
	}

	static void Told(FBeing& C, const ADsFighter* V)
	{
		if (C.bTold) return; C.bTold = true; const USkeletalMesh* M = V->GetMesh()->GetSkeletalMeshAsset(); if (!M) return; const FReferenceSkeleton& R = M->GetRefSkeleton(); int32 Miss = 0; double Way = 0, Turn = 0; FName Bw, Bt;
		for (const auto& X : C.Rest) { const int32 I = R.FindBoneIndex(X.Key); if (I == INDEX_NONE) { ++Miss; continue; } const FTransform& T = R.GetRefBonePose()[I]; const double A = FVector::Dist(T.GetTranslation(), X.Value.GetTranslation()), B = FMath::RadiansToDegrees(T.GetRotation().AngularDistance(X.Value.GetRotation())); if (A > Way) { Way = A; Bw = X.Key; } if (B > Turn) { Turn = B; Bt = X.Key; } }
		UE_LOG(LogTemp, Display, TEXT("Ds: hit clips of %s: %d bones, %d not in %s, at rest %.2f cm (%s) and %.2f deg (%s) from the original's skeleton"), *V->Chr, C.Rest.Num(), Miss, *M->GetName(), Way, *Bw.ToString(), Turn, *Bt.ToString());
	}
}

DsJiggle::FWay::FWay(const FVector& Way) { GWay = Way; }
DsJiggle::FWay::FWay(const FVector& A0, const FVector& B0, const FVector& A1, const FVector& B1, const FVector& At)
{
	const FVector D = B1 - A1; const double U = D.SizeSquared() > 1e-4 ? FMath::Clamp(((At - A1) | D) / D.SizeSquared(), 0., 1.) : 0.; GWay = FMath::Lerp(A1 - A0, B1 - B0, U);
}
DsJiggle::FWay::~FWay() { GWay = FVector::ZeroVector; }

void DsJiggle::Hit(const ADsFighter* V, const ADsFighter* From, const FDsBlow& B, const FVector& Where, int32 Kind)
{
	if (!V || Kind < 1 || Kind > 3 || CVarDsJiggle.GetValueOnGameThread() <= 0) return;
	const FData* D = Get(); const TUniquePtr<FBeing>* Up = D ? D->Of.Find(V->Chr) : nullptr; if (!Up) return; FBeing& C = **Up; const USkeletalMeshComponent* M = V->GetMesh(); if (!M) return;

	if (const ADsEnemy* E = Cast<ADsEnemy>(V)) if (Kind == 1 && E->EventFlinch >= 0 && E->HasClip(E->EventFlinch) && !B.bCritical) return;
	Told(C, V);

	int32 Part = 0; double Best = 1e9; for (int32 i = 0; i < C.Parts.Num(); ++i) { if (!M->DoesSocketExist(C.Parts[i].Bone)) continue; FTransform T = M->GetSocketTransform(C.Parts[i].Bone); const FVector P = T.InverseTransformPosition(Where); for (const TArray<double>& S : C.Parts[i].Shapes) { const double O = Off(S, P) * T.GetScale3D().GetAbsMax(); if (O < Best) { Best = O; Part = i; } } }
	const FString Struck = C.Parts.Num() ? C.Parts[Part].Name : FString();
	for (auto I = GLive.CreateIterator(); I; ++I) if (!I.Key().IsValid()) I.RemoveCurrent();

	const FVector F = V->GetActorForwardVector().GetSafeNormal2D(), Rt = V->GetActorRightVector().GetSafeNormal2D(), To = ((From ? From->GetActorLocation() : Where) - V->GetActorLocation()).GetSafeNormal2D(); const double X = F | To, Y = Rt | To;
	const int32 Side = FMath::Abs(X) >= FMath::Abs(Y) ? (X >= 0 ? 2 : 3) : (Y > 0 ? 1 : 0);

	const FVector Way = GWay.SizeSquared2D() < 0.01 ? -To : GWay; const double Angle = Way.IsNearlyZero() ? 0. : FMath::RadiansToDegrees(FMath::Atan2(Way | Rt, -(Way | F)));
	auto Start = [&](const FState& S, int32 Layer, double Deg)
	{
		if (!S.A.Num()) return; FNow N;
		if (S.bLine)
		{

			int32 i = 0; while (i + 1 < S.A.Num() && S.A[i + 1].Value <= Deg) ++i; N.A = S.A[i].Key;
			if (i + 1 < S.A.Num() && Deg > S.A[i].Value) { N.B = S.A[i + 1].Key; N.W = float((Deg - S.A[i].Value) / FMath::Max(1e-3f, S.A[i + 1].Value - S.A[i].Value)); }
		}
		else N.A = S.A[FMath::Min(S.By == 1 ? Side : S.By == 3 ? Part : 0, S.A.Num() - 1)].Key;
		FRec& Q = GLive.FindOrAdd(V); Q.At[Layer] = V->GetWorld()->GetTimeSeconds(); Q.N[Layer] = N;
		UE_LOG(LogTemp, Display, TEXT("Ds: flesh of %s: struck on %s (%.0f cm off) from side %d, weapon went %.0f deg: %s, %s%s"), *V->Chr, C.Parts.Num() ? *Struck : TEXT("the body"), C.Parts.Num() ? Best : 0., Side, Deg, *S.Name, *N.A->Name, N.B ? *FString::Printf(TEXT(" + %.2f %s"), N.W, *N.B->Name) : TEXT(""));
	};
	if (Kind == 1) for (const FArea& A : C.Areas) if (A.To && (!A.Who.Num() || A.Who.Contains(Struck)))
	{

		const FQuat Bq = M->GetSocketTransform(A.Bone).GetRotation(); double Deg = FMath::RadiansToDegrees(FMath::Atan2(Way | Bq.RotateVector(A.U), Way | Bq.RotateVector(A.R))); if (Deg < 0) Deg += 360; Start(*A.To, 1, Deg); if (A.bOnly) return;
	}
	for (const FRule& U : C.On[Kind]) if (!U.Who.Num() || U.Who.Contains(Struck))
	{
		if (U.To) { Start(*U.To, 0, Angle); return; }
		if (FRec* Q = GLive.Find(V)) Q->N[0] = FNow();
		UE_LOG(LogTemp, Display, TEXT("Ds: flesh of %s: struck on %s (%.0f cm off): this part has no clip"), *V->Chr, *Struck, Best); return;
	}
}

bool DsJiggle::Now(const ADsFighter* V, FThrown& Out)
{
	Out = FThrown(); Get(); if (!V || !GLive.Num()) return false; FRec* R = GLive.Find(V); if (!R) return false; const double Now = V->GetWorld()->GetTimeSeconds(); bool b = false;
	for (int32 k = 0; k < 2; ++k)
	{
		FNow& N = R->N[k]; if (!N.A) continue; const double T = Now - R->At[k];
		if (T < 0 || T >= FMath::Max(N.A->Len(), N.B ? N.B->Len() : 0.f)) { N = FNow(); continue; }
		Out.L[k] = N; Out.L[k].T = float(T); b = true;
	}
	if (!b) GLive.Remove(V); return b;
}

void DsJiggle::FRun::One(FCompactPose& Pose, const FNow& N)
{
	if (!N.A) return; const FBoneContainer& BC = Pose.GetBoneContainer();
	if (BonesFor != &BC || BonesSerial != BC.GetSerialNumber()) { Ix.Reset(); BonesFor = &BC; BonesSerial = BC.GetSerialNumber(); }
	TArray<int32>* Ib = Ix.Find(N.A);
	if (!Ib) { Ib = &Ix.Add(N.A); const FReferenceSkeleton& RS = BC.GetReferenceSkeleton(); for (const FTrack& T : N.A->T) { const int32 M = RS.FindBoneIndex(T.Bone); Ib->Add(M == INDEX_NONE ? -1 : BC.MakeCompactPoseIndex(FMeshPoseBoneIndex(M)).GetInt()); } }

	auto At = [](const FClip& C, int32 t, float Sec)
	{
		const FTrack& T = C.T[t]; const float F = FMath::Clamp(Sec * C.Fps, 0.f, float(C.N - 1)); const int32 a = FMath::Min((int32)F, C.N - 1), b = FMath::Min(a + 1, C.N - 1); const float U = F - a;
		return FTransform(T.Q.Num() ? FQuat::Slerp(T.Q[a], T.Q[b], U) : FQuat::Identity, T.P.Num() ? FMath::Lerp(T.P[a], T.P[b], U) : FVector::ZeroVector, T.S.Num() ? FMath::Lerp(T.S[a], T.S[b], U) : FVector::OneVector);
	};
	const bool bTwo = N.B && N.W > 0 && N.B->T.Num() == N.A->T.Num();
	for (int32 t = 0; t < N.A->T.Num(); ++t)
	{
		if ((*Ib)[t] < 0) continue; FTransform D = At(*N.A, t, N.T); if (bTwo) { const FTransform D0 = D, D1 = At(*N.B, t, N.T); D.Blend(D0, D1, N.W); }

		FTransform& B = Pose[FCompactPoseBoneIndex((*Ib)[t])]; const FQuat Q = B.GetRotation();
		B.SetTranslation(B.GetTranslation() + Q.RotateVector(D.GetTranslation())); B.SetRotation((Q * D.GetRotation()).GetNormalized()); B.SetScale3D(B.GetScale3D() * D.GetScale3D());
	}
}
