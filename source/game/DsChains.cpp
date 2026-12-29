#include "DsChains.h"
#include "DsCleanBody.h"
#include "DsFighter.h"
#include "DsPieces.h"
#include "DsRagdoll.h"
#include "DsSound.h"
#include "Components/CapsuleComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"

static TAutoConsoleVariable<int32> CVarDsChains(TEXT("ds.Chains"), 1, TEXT("Hanging chains and ropes swing when touched: 1 on, 0 off."));
static TAutoConsoleVariable<int32> CVarDsChainLog(TEXT("ds.ChainLog"), 0, TEXT("1 = log the lower end of every moving chain twice a second."));
static TAutoConsoleVariable<int32> CVarDsChainHit(TEXT("ds.ChainHit"), 1, TEXT("What a blow does to a hanging chain: 1 the original's rule, 0 half of the blade's speed (as until 24 Dec)."));
static TAutoConsoleVariable<float> CVarDsChainPush(TEXT("ds.ChainPush"), 300, TEXT("The most a limb can push a chain's link, cm/s (ASSUMED: a brisk run; the original's own number was not found)"));

namespace
{
	struct FChainAt { FVector P; FString Key; FName Master; float R = 5, Lin = 0, Ang = 0, Cone = 45; FString Hit, Slide; };
	const TMap<FString, TArray<FChainAt>>& ChainTable()
	{
		static TMap<FString, TArray<FChainAt>> T; static bool bRead = false; if (bRead) return T; bRead = true; TArray<FString> L;
		if (!FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/chains.txt")))) { UE_LOG(LogTemp, Warning, TEXT("Ds: chains.txt is missing")); return T; }
		for (const FString& S : L)
		{
			TArray<FString> W; if (S.StartsWith(TEXT("#")) || S.ParseIntoArrayWS(W) < 12) continue;
			FChainAt A; A.P = FVector(FCString::Atod(*W[1]), FCString::Atod(*W[2]), FCString::Atod(*W[3])); A.Key = W[4]; A.Master = FName(*W[5]); A.R = FCString::Atof(*W[6]); A.Lin = FCString::Atof(*W[7]); A.Ang = FCString::Atof(*W[8]); A.Cone = FCString::Atof(*W[9]);
			if (W[10] != TEXT("-")) A.Hit = W[10]; if (W[11] != TEXT("-")) A.Slide = W[11]; T.FindOrAdd(W[0]).Add(A);
		}
		return T;
	}

	const double ChainNear = 2.0;
	const float ChainStep = 1.f / 240;

	const float HitFrom = 40, SlideFrom = 20;
}

struct UDsChains::FChain
{
	TWeakObjectPtr<UPoseableMeshComponent> K; FString Name; FChainAt D;
	int32 First = 0; TArray<int32> Bone;
	TArray<FTransform> Rest;
	TArray<FVector> X, V, Shown; TArray<float> L;
	float Len = 0; bool bAwake = false; double Touched = -9, Slid = -9, HitAt = -9, SlideAt = -9, Struck = -9; TWeakObjectPtr<ADsFighter> By; float Still = 0; int32 SlideId = 0;
	  TArray<TPair<TWeakObjectPtr<UStaticMeshComponent>, FTransform>> Ends;
};

TStatId UDsChains::GetStatId() const { RETURN_QUICK_DECLARE_CYCLE_STAT(UDsChains, STATGROUP_Tickables); }

void UDsChains::OnWorldBeginPlay(UWorld& W)
{
	Super::OnWorldBeginPlay(W);
	for (ULevel* L : W.GetLevels()) Scan(L);
	Added = FWorldDelegates::LevelAddedToWorld.AddWeakLambda(this, [this](ULevel* L, UWorld* In) { if (In == GetWorld()) Scan(L); });
	OnBlow = ADsFighter::Sweeping().AddUObject(this, &UDsChains::Blow);
}

void UDsChains::Deinitialize()
{
	FWorldDelegates::LevelAddedToWorld.Remove(Added); ADsFighter::Sweeping().Remove(OnBlow); All.Reset(); Done.Reset(); Bodies.Reset(); Blades.Reset(); Super::Deinitialize();
}

void UDsChains::Scan(ULevel* L)
{
	const TMap<FString, TArray<FChainAt>>& T = ChainTable(); if (!L || T.IsEmpty() || !CVarDsChains.GetValueOnGameThread()) return; int32 Made = 0, Bare = 0; TSet<FString> Missing;
	for (AActor* A : L->Actors)
	{
		if (!A) continue; TArray<UStaticMeshComponent*> Cs; A->GetComponents(Cs);
		for (UStaticMeshComponent* S : Cs)
		{
			UStaticMesh* M = S ? S->GetStaticMesh() : nullptr; const TArray<FChainAt>* At = M ? T.Find(UDsPieces::Named(M).ToString()) : nullptr; if (!At || Done.Contains(S)) continue;
			const FVector P = S->GetComponentLocation(); const FChainAt* Hit = At->FindByPredicate([&P](const FChainAt& Q) { return FVector::Dist(Q.P, P) <= ChainNear; }); if (!Hit) continue;
			USkeletalMesh* SK = DsCleanBody::Load<USkeletalMesh>(*FString::Printf(TEXT("/Game/Ds/prop/%s/SK_%s.SK_%s"), *Hit->Key, *Hit->Key, *Hit->Key)); if (!SK) { Missing.Add(Hit->Key); continue; }
			const FReferenceSkeleton& Ref = SK->GetRefSkeleton(); const int32 Mast = Ref.FindBoneIndex(Hit->Master); if (Mast == INDEX_NONE) { Missing.Add(Hit->Key + TEXT(" (master joint)")); continue; }
			UPoseableMeshComponent* K = NewObject<UPoseableMeshComponent>(A, NAME_None, RF_Transient); K->SetSkinnedAssetAndUpdate(SK); K->SetupAttachment(S); K->SetRelativeTransform(FTransform::Identity); K->SetCollisionEnabled(ECollisionEnabled::NoCollision); K->SetCastShadow(S->CastShadow);

			const TArray<FSkeletalMaterial>& Sm = SK->GetMaterials(); for (int32 i = 0; i < Sm.Num(); ++i) { const int32 j = S->GetMaterialIndex(Sm[i].MaterialSlotName); UMaterialInterface* Q = S->GetMaterial(j != INDEX_NONE ? j : FMath::Min(i, S->GetNumMaterials() - 1)); if (Q) K->SetMaterial(i, Q); else ++Bare; }
			K->RegisterComponent(); UDsPieces::Copy(S, K);
			TSharedPtr<FChain> C = MakeShared<FChain>(); C->K = K; C->Name = Hit->Key; C->D = *Hit; C->D.R *= S->GetComponentScale().X;
			TArray<FTransform> Cs2; for (int32 i = 0; i < Ref.GetNum(); ++i) { const int32 Up = Ref.GetParentIndex(i); Cs2.Add(Up == INDEX_NONE ? Ref.GetRefBonePose()[i] : Ref.GetRefBonePose()[i] * Cs2[Up]); }
			for (int32 i = Mast; i < Ref.GetNum(); ++i) if (i == Mast || (C->Bone.Num() && Ref.GetParentIndex(i) == C->Bone.Last())) { C->Bone.Add(i); C->Rest.Add(Cs2[i] * S->GetComponentTransform()); }
			if (C->Bone.Num() < 3) { K->DestroyComponent(); Missing.Add(Hit->Key + TEXT(" (joints)")); continue; }
			for (const FTransform& Q : C->Rest) C->X.Add(Q.GetLocation()); { const FVector E = C->X.Last(), F = C->X.Last(1); C->X.Add(E + (E - F)); }
			for (int32 i = 0; i + 1 < C->X.Num(); ++i) { C->L.Add(FMath::Max(1.f, (float)FVector::Dist(C->X[i], C->X[i + 1]))); C->Len += C->L.Last(); } C->V.SetNumZeroed(C->X.Num()); C->Shown = C->X;
			S->SetVisibility(false, false); S->SetCastShadow(false); S->SetCollisionEnabled(ECollisionEnabled::NoCollision); Done.Add(S); All.Add(C); ++Made;
		}
	}

	static const FName Cuff(TEXT("o4010_shackles_ceiling_singleshackle")); int32 Cuffs = 0;
	if (Made) for (AActor* A : L->Actors)
	{
		if (!A) continue; TArray<UStaticMeshComponent*> Cs; A->GetComponents(Cs);
		for (UStaticMeshComponent* S : Cs) if (S && S->GetStaticMesh() && UDsPieces::Named(S->GetStaticMesh()) == Cuff && !Done.Contains(S)) for (const TSharedPtr<FChain>& C : All) if (FVector::Dist(C->X.Last(), S->GetComponentLocation()) < 30 && FVector::Dist2D(C->X.Last(), S->GetComponentLocation()) < 12)
		{ S->SetMobility(EComponentMobility::Movable); S->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->Ends.Add({ S, S->GetComponentTransform().GetRelativeTransform(C->Rest.Last()) }); Done.Add(S); ++Cuffs; break; }
	}
	if (Made || Missing.Num()) UE_LOG(LogTemp, Display, TEXT("Ds: chains: %s: %d hang loose, %d cuffs on them, %d slots without a surface, missing: %s"), *L->GetOuter()->GetName(), Made, Cuffs, Bare, *FString::Join(Missing.Array(), TEXT(" ")));
}

void UDsChains::Pose(FChain& C)
{
	UPoseableMeshComponent* K = C.K.Get(); if (!K || !K->GetSkinnedAsset()) return; const FReferenceSkeleton& Ref = K->GetSkinnedAsset()->GetRefSkeleton(); if (K->BoneSpaceTransforms.Num() != Ref.GetNum()) return;
	const FTransform W = K->GetComponentTransform(); FTransform Up = FTransform::Identity; { int32 i = Ref.GetParentIndex(C.Bone[0]); while (i != INDEX_NONE) { Up = Up * Ref.GetRefBonePose()[i]; i = Ref.GetParentIndex(i); } } Up = Up * W;
	const int32 N = C.Bone.Num(); FVector E = C.Rest[N - 1].GetLocation() * 2 - C.Rest[N - 2].GetLocation();
	for (int32 i = 0; i < N; ++i)
	{
		const FVector D0 = (i + 1 < N ? C.Rest[i + 1].GetLocation() : E) - C.Rest[i].GetLocation(), D1 = C.X[i + 1] - C.X[i]; FTransform T = C.Rest[i]; T.SetLocation(C.X[i]);
		if (!D0.IsNearlyZero() && !D1.IsNearlyZero()) T.SetRotation((FQuat::FindBetweenVectors(D0, D1) * C.Rest[i].GetRotation()).GetNormalized());
		K->BoneSpaceTransforms[C.Bone[i]] = T.GetRelativeTransform(Up); Up = T;
	}
	K->RefreshBoneTransforms(); for (const auto& E2 : C.Ends) if (UStaticMeshComponent* S = E2.Key.Get()) S->SetWorldTransform(E2.Value * Up);
}

void UDsChains::Blow(ADsFighter* By, const FVector& A, const FVector& B, float R, bool bFire)
{
	if (!By || By->GetWorld() != GetWorld() || !All.Num() || R > 100) return;
	FBlades& Bl = Blades.FindOrAdd(By); if (Bl.Frame != GFrameCounter) { if (Bl.Frame + 1 == GFrameCounter) Bl.Was = Bl.Is; else Bl.Was.Reset(); Bl.Is.Reset(); Bl.Frame = GFrameCounter; } const int32 n = Bl.Is.Add({ A, B });
	const float Dt = FMath::Max(0.004f, GetWorld()->GetDeltaSeconds());
	for (const TSharedPtr<FChain>& P : All)
	{
		FChain& C = *P; if (!C.K.IsValid() || FMath::PointDistToSegment(C.X[0], A, B) > C.Len + 60) continue;   const double Now = GetWorld()->GetTimeSeconds(); if (C.By == By && Now - C.Struck < 0.4) continue; bool bMet = false; FVector Where, Push = FVector::ZeroVector; float Speed = 0; int32 On = 1; double Best = 1e9;
		for (int32 i = 1; i + 1 < C.X.Num(); ++i)
		{
			FVector Q, S; FMath::SegmentDistToSegmentSafe(C.X[i], C.X[i + 1], A, B, Q, S); if (FVector::DistSquared(Q, S) > FMath::Square(C.D.R + FMath::Min(R, 15.f))) continue;
			const double u = FVector::Dist(A, B) > 1 ? FVector::Dist(A, S) / FVector::Dist(A, B) : 0; FVector Go = Bl.Was.IsValidIndex(n) ? (S - FMath::Lerp(Bl.Was[n].A, Bl.Was[n].B, u)) / Dt : (C.X[i] - By->GetActorLocation()).GetSafeNormal2D() * 300; Go = Go.GetClampedToMaxSize(CVarDsChainHit.GetValueOnGameThread() ? 2500 : 900);
			  const double Off = FVector::DistSquared(Q, S); bMet = true; if (Off < Best) { Best = Off; Where = Q; Speed = Go.Size(); Push = Go; On = i; }
		}
		if (!bMet) continue; if (CVarDsChainHit.GetValueOnGameThread() == 0) { const FVector G = Push.GetSafeNormal(); for (int32 k : { On, On + 1 }) { const double Miss = (Push - C.V[k]) | G; if (Miss > 0) C.V[k] += G * Miss * 0.5; } }
		else
		{

			const double Sp = FMath::Min(2500., 120. + (By->SweepLvl >= 2 ? 0.4 * Speed : 0.)); const int32 Nl = C.X.Num() - 1; TArray<FVector, TInlineAllocator<64>> Dv; Dv.SetNumZeroed(Nl);
			const FVector Hitp = Where - Push.GetSafeNormal() * C.D.R;   for (int32 i = 0; i < Nl; ++i) { const FVector D = C.X[i] - Hitp; const double d = D.Size(); if (d > 0.1 && d < 50) Dv[i] = D / d * Sp * d / 50; }
			for (int32 k = 1; k <= Nl; ++k) C.V[k] += k < Nl ? (Dv[k - 1] + Dv[k]) * 0.5 : Dv[k - 1];
			if (CVarDsChainLog.GetValueOnGameThread()) UE_LOG(LogTemp, Display, TEXT("Ds: chain %s struck by %s at level %d, blade %.0f cm/s: %.0f cm/s"), *C.Name, *By->Chr, By->SweepLvl, Speed, Sp);
		} C.Struck = Now; C.By = By; C.bAwake = true; C.Still = 0; C.Touched = Now;
		if (Speed > HitFrom && Now - C.HitAt > 0.4 && !C.D.Hit.IsEmpty()) DsSound::Cue(this, C.D.Hit, Where); if (Speed > HitFrom) C.HitAt = Now;
	}
}

void UDsChains::Tick(float Dt)
{
	Super::Tick(Dt); UWorld* W = GetWorld(); if (!W || !All.Num() || Dt <= 0) return; TRACE_CPUPROFILER_EVENT_SCOPE(DsChains);
	All.RemoveAll([](const TSharedPtr<FChain>& C) { return !C->K.IsValid(); }); if (!CVarDsChains.GetValueOnGameThread()) return; const double Now = W->GetTimeSeconds(); Dt = FMath::Min(Dt, 1.f / 15);
	struct FCap { FVector A0, B0, A1, B1; float R; FBox X; }; TArray<FCap> Caps; TArray<ADsFighter*> Who; for (TActorIterator<ADsFighter> It(W); It; ++It) if (!It->IsHidden()) Who.Add(*It);
	const bool bLog = CVarDsChainLog.GetValueOnGameThread() && Now - LogAt > 0.5; if (bLog) LogAt = Now;
	for (const TSharedPtr<FChain>& P : All)
	{
		FChain& C = *P; const int32 N = C.X.Num(); Caps.Reset(); FBox Room(C.X); Room = Room.ExpandBy(C.D.R + 4);
		for (ADsFighter* F : Who)
		{
			const FVector O = F->GetActorLocation(); const UCapsuleComponent* Cp = F->GetCapsuleComponent(); if (!Cp || !F->GetMesh()) continue; const float Rad = Cp->GetScaledCapsuleRadius(), Hh = Cp->GetScaledCapsuleHalfHeight(); const float Wide = FMath::Max(Rad, 60.f);
			if (!Room.Intersect(FBox(O - FVector(Wide, Wide, Hh), O + FVector(Wide, Wide, Hh + 20)))) continue;
			FBody& B = Bodies.FindOrAdd(F);
			if (!B.bRead)
			{
				B.bRead = true; UPhysicsAsset* PA = DsRagdoll::Build(F->Chr, F->GetMesh());
				if (PA) for (const USkeletalBodySetup* S : PA->SkeletalBodySetups)
				{
					if (!S) continue; auto Box = [&B, S](const FVector& Mid, const FQuat& Q, const FVector& Half) { const int32 a = Half.X > Half.Y ? (Half.X > Half.Z ? 0 : 2) : (Half.Y > Half.Z ? 1 : 2); const float r = (Half[(a + 1) % 3] + Half[(a + 2) % 3]) * 0.5f; FVector D(0); D[a] = FMath::Max(0., Half[a] - r); D = Q.RotateVector(D); B.S.Add({ S->BoneName, Mid - D, Mid + D, r }); };
					for (const FKSphylElem& E : S->AggGeom.SphylElems) { const FVector D = E.Rotation.RotateVector(FVector(0, 0, E.Length * 0.5f)); B.S.Add({ S->BoneName, E.Center - D, E.Center + D, E.Radius }); }
					for (const FKSphereElem& E : S->AggGeom.SphereElems) B.S.Add({ S->BoneName, E.Center, E.Center, E.Radius });
					for (const FKBoxElem& E : S->AggGeom.BoxElems) Box(E.Center, E.Rotation.Quaternion(), FVector(E.X, E.Y, E.Z) * 0.5);
					for (const FKConvexElem& E : S->AggGeom.ConvexElems) Box(E.ElemBox.GetCenter(), FQuat::Identity, E.ElemBox.GetExtent());
				}
			}
			if (B.Frame != GFrameCounter)
			{
				TArray<FVector> Is; for (const FShape& S : B.S) { const FTransform T = F->GetMesh()->GetSocketTransform(S.Bone); Is.Add(T.TransformPosition(S.A)); Is.Add(T.TransformPosition(S.B)); }
				if (!B.S.Num()) { Is.Add(O - FVector(0, 0, FMath::Max(0.f, Hh - Rad))); Is.Add(O + FVector(0, 0, FMath::Max(0.f, Hh - Rad))); }
				B.Was = B.Frame + 1 == GFrameCounter && B.Is.Num() == Is.Num() ? B.Is : Is; B.Is = MoveTemp(Is); B.Frame = GFrameCounter;
			}
			for (int32 i = 0; i + 1 < B.Is.Num(); i += 2) { FCap Q{ B.Was[i], B.Was[i + 1], B.Is[i], B.Is[i + 1], (B.S.Num() ? B.S[i / 2].R : Rad * 0.7f) + C.D.R, FBox(ForceInit) }; Q.X += Q.A0; Q.X += Q.B0; Q.X += Q.A1; Q.X += Q.B1; Q.X = Q.X.ExpandBy(Q.R); if (Q.X.Intersect(Room)) Caps.Add(Q); }
		}
		if (!C.bAwake)
		{

			for (const FCap& Q : Caps) { for (int32 i = 0; i + 1 < N && !C.bAwake; ++i) { FVector a, b; FMath::SegmentDistToSegmentSafe(C.X[i], C.X[i + 1], Q.A1, Q.B1, a, b); if (FVector::DistSquared(a, b) < Q.R * Q.R) C.bAwake = true; } if (C.bAwake) break; }
			if (!C.bAwake) continue; C.Still = 0;
		}

		const int32 Steps = FMath::Clamp(FMath::CeilToInt(Dt / ChainStep), 1, 16); const float h = Dt / Steps, Keep = FMath::Exp(-(C.D.Lin + C.D.Ang) * h);   const float Rub = FMath::Min(0.3f, 4 * h); const float Bend = FMath::Cos(FMath::DegreesToRadians(C.D.Cone));
		TArray<FVector, TInlineAllocator<64>> Old, Dir; TArray<double, TInlineAllocator<64>> Dg, Of, Rt; Old.SetNum(N); Dir.SetNum(N); Dg.SetNum(N); Of.SetNum(N); Rt.SetNum(N); float Hit = 0, Slide = 0; FVector HitP = C.X[0], SlideP = C.X[0]; bool bTouch = false; struct FMet { int32 i; FVector G; double Go; }; TArray<FMet, TInlineAllocator<64>> Met;

		auto Links = [&]()
		{
			const int32 M = N - 1; for (int32 i = 0; i < M; ++i) { const FVector D = C.X[i + 1] - C.X[i]; const double l = D.Size(); Dir[i] = l > 1e-4 ? D / l : FVector(0, 0, -1); Rt[i] = l - C.L[i]; Dg[i] = i ? 2 : 1; if (i) Of[i] = -(Dir[i - 1] | Dir[i]); }
			for (int32 i = 1; i < M; ++i) { const double q = Of[i] / Dg[i - 1]; Dg[i] = FMath::Max(1e-3, Dg[i] - q * Of[i]); Rt[i] -= q * Rt[i - 1]; }
			for (int32 i = M - 1; i >= 0; --i) { Rt[i] = (Rt[i] - (i + 1 < M ? Of[i + 1] * Rt[i + 1] : 0)) / Dg[i]; }
			for (int32 i = 0; i < M; ++i) { const FVector D = Dir[i] * FMath::Clamp(Rt[i], -C.L[i] * 4., C.L[i] * 4.); if (i) C.X[i] += D; C.X[i + 1] -= D; }
		};
		for (int32 s = 0; s < Steps; ++s)
		{
			Met.Reset(); const TArray<FVector, TInlineAllocator<64>> Vw(C.V);
			for (int32 i = 1; i < N; ++i) { const FVector Nb = i + 1 < N ? (C.V[i - 1] + C.V[i + 1]) * 0.5 : C.V[i - 1]; Dir[i] = C.V[i] + (Nb - C.V[i]) * (i + 1 < N ? Rub : 0); }
			for (int32 i = 1; i < N; ++i) { C.V[i] = Dir[i] * Keep; C.V[i].Z += W->GetGravityZ() * h; }
			for (int32 i = 0; i < N; ++i) { Old[i] = C.X[i]; if (i) C.X[i] += C.V[i] * h; }
			const double t0 = double(s) / Steps, t1 = double(s + 1) / Steps;
			for (int32 k = 0; k < 3; ++k)
			{
				Links();
				for (int32 i = 1; i + 1 < N; ++i) { const double a = C.L[i - 1], b = C.L[i], Min = FMath::Sqrt(a * a + b * b + 2 * a * b * Bend); const FVector D = C.X[i + 1] - C.X[i - 1]; const double l = D.Size(); if (l >= Min || l < 1e-3) continue; const FVector G = D * ((Min - l) / l); if (i > 1) { C.X[i - 1] -= G * 0.25; C.X[i + 1] += G * 0.25; C.X[i] += FVector::ZeroVector; } else C.X[i + 1] += G * 0.5; }
				if (k < 2) for (const FCap& Q : Caps)
				{
					const FVector A = FMath::Lerp(Q.A0, Q.A1, t1), B = FMath::Lerp(Q.B0, Q.B1, t1);
					for (int32 i = 0; i + 1 < N; ++i)
					{
						FVector a, b; FMath::SegmentDistToSegmentSafe(C.X[i], C.X[i + 1], A, B, a, b); FVector D = a - b; double l = D.Size(); if (l >= Q.R) continue; if (l < 0.1) { D = a - (Q.A1 + Q.B1) * 0.5; D.Z = 0; l = D.Size(); if (l < 0.1) { D = FVector(1, 0, 0); l = 1; } }
						const FVector G = D / l; const double t = FMath::Clamp(FVector::Dist(a, C.X[i]) / C.L[i], 0., 1.), w0 = i ? 1 : 0, Sum = (1 - t) * (1 - t) * w0 + t * t; if (Sum < 0.05) continue;
						const double u = FVector::Dist(A, B) > 0.1 ? FVector::Dist(b, A) / FVector::Dist(A, B) : 0; const FVector Bv = FMath::Lerp(Q.A1 - Q.A0, Q.B1 - Q.B0, u) * (t1 - t0), Lv = FMath::Lerp(C.X[i] - Old[i], C.X[i + 1] - Old[i + 1], t), Rel = Lv - Bv; const double Close = -(Rel | G); FVector Along = Rel + G * Close;
						Met.Add({ i, G, FMath::Min((double)CVarDsChainPush.GetValueOnGameThread(), (Bv | G) / h) });   if (!k) { bTouch = true; if (Close / h > Hit) { Hit = Close / h; HitP = a; } if (Along.Size() / h > Slide) { Slide = Along.Size() / h; SlideP = a; } }

						const FVector Mv = (G * FMath::Min(3., FMath::Min(l, Q.R) < Q.R ? Q.R - FMath::Min(l, (double)Q.R) : 0.) - Along * 0.15) / Sum; if (i) C.X[i] += Mv * (1 - t); C.X[i + 1] += Mv * t;
					}
				}
			}
			Links(); for (int32 i = 1; i < N; ++i) C.V[i] = ((C.X[i] - Old[i]) / h).GetClampedToMaxSize(1200);

			for (const FMet& Q : Met) for (int32 k : { Q.i, Q.i + 1 }) if (k) { const double Over = (C.V[k] | Q.G) - FMath::Max3(Q.Go, Vw[k] | Q.G, 0.); if (Over > 0) C.V[k] -= Q.G * Over; }

			if (Met.Num() && CVarDsChainHit.GetValueOnGameThread()) { double Lim = 0; for (const FVector& v : Vw) Lim = FMath::Max(Lim, v.Size()); for (const FMet& Q : Met) Lim = FMath::Max(Lim, Q.Go); Lim += FMath::Abs(W->GetGravityZ()) * h; for (int32 i = 1; i < N; ++i) C.V[i] = C.V[i].GetClampedToMaxSize(Lim); }
			C.V[0] = FVector::ZeroVector;
		}

		{ FCollisionQueryParams Qp(SCENE_QUERY_STAT(DsChains), false, C.K->GetOwner()); for (int32 i = 2; i < N; ++i) { if (FVector::DistSquared(C.Shown[i], C.X[i]) < 0.25) continue; FHitResult H; if (W->LineTraceSingleByObjectType(H, C.Shown[i], C.X[i], FCollisionObjectQueryParams(ECC_WorldStatic), Qp) && !H.bStartPenetrating) { C.X[i] = H.ImpactPoint + H.ImpactNormal; const double Vn = C.V[i] | H.ImpactNormal; if (Vn < 0) C.V[i] -= H.ImpactNormal * Vn * 1.2; } } }
		float Fast = 0; for (int32 i = 0; i < N; ++i) { if (C.X[i].ContainsNaN()) { for (int32 k = 0; k < N; ++k) { C.X[k] = k + 1 < N ? C.Rest[k].GetLocation() : C.Rest.Last().GetLocation() * 2 - C.Rest.Last(1).GetLocation(); C.V[k] = FVector::ZeroVector; } UE_LOG(LogTemp, Warning, TEXT("Ds: chain %s lost its place, hung up again"), *C.Name); break; } Fast = FMath::Max(Fast, (float)C.V[i].Size()); }

		if (bTouch)
		{
			if (Now - C.Touched > 0.25 && Hit > HitFrom) { if (!C.D.Hit.IsEmpty() && Now - C.HitAt > 0.4) DsSound::Cue(this, C.D.Hit, HitP); C.HitAt = Now; }
			if (Slide > SlideFrom) { if (Now - C.Slid > 0.25 && Now - C.SlideAt > 0.8 && !C.D.Slide.IsEmpty()) {   C.SlideId = DsSound::Cue(this, C.D.Slide.EndsWith(TEXT("_cc")) ? C.D.Slide + (Slide < 100 ? TEXT("_soft") : Slide < 250 ? TEXT("_medium") : TEXT("_hard")) : C.D.Slide, SlideP); C.SlideAt = Now; } C.Slid = Now; }
			C.Touched = Now;
		}
		else if (C.SlideId && Now - C.Slid > 3) { DsSound::Stop(this, C.SlideId, 0.3f); C.SlideId = 0; }
		C.Still = Fast < 1.5f && !Caps.Num() ? C.Still + Dt : 0; Pose(C); C.Shown = C.X; if (C.Still > 0.8f) { C.bAwake = false; for (FVector& v : C.V) v = FVector::ZeroVector; }
		if (bLog || (!C.bAwake && CVarDsChainLog.GetValueOnGameThread())) { const FVector E = C.X.Last() - (C.Rest.Last().GetLocation() * 2 - C.Rest.Last(1).GetLocation()); float Worst = 0; for (int32 i = 0; i + 1 < N; ++i) Worst = FMath::Max(Worst, FMath::Abs((float)FVector::Dist(C.X[i], C.X[i + 1]) - C.L[i])); UE_LOG(LogTemp, Display, TEXT("Ds: chain %s at %.0f %.0f: lower end off by %.1f %.1f %.1f cm, fastest %.0f cm/s, bodies %d, touch %d, stretch %.2f cm%s"), *C.Name, C.D.P.X, C.D.P.Y, E.X, E.Y, E.Z, Fast, Caps.Num(), bTouch, Worst, C.bAwake ? TEXT("") : TEXT(", at rest")); }
	}
	for (auto It = Bodies.CreateIterator(); It; ++It) if (!It->Key.IsValid() || It->Value.Frame + 600 < GFrameCounter) It.RemoveCurrent();
	for (auto It = Blades.CreateIterator(); It; ++It) if (!It->Key.IsValid()) It.RemoveCurrent();
}
