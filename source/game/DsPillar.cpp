#include "DsPillar.h"
#include "DsCleanLib.h"
#include "DsCleanBody.h"
#include "DsData.h"
#include "DsEnemy.h"
#include "DsField.h"
#include "DsFiles2.h"
#include "DsPieces.h"
#include "Animation/AnimSequence.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{

	const double Shaft = 46.4, Tall = 700, Foot = 60, FootTall = 100;

	bool Meets(const FTransform& T, const FVector& A, const FVector& B, float R)
	{
		const FVector P = T.InverseTransformPositionNoScale(A), Q = T.InverseTransformPositionNoScale(B); FVector X, Y; FMath::SegmentDistToSegmentSafe(P, Q, FVector(0, 0, Shaft), FVector(0, 0, Tall - Shaft), X, Y);
		if (FVector::DistSquared(X, Y) <= FMath::Square(Shaft + R)) return true;
		const FBox Bx(FVector(-Foot, -Foot, 0), FVector(Foot, Foot, FootTall)); for (int32 k = 0; k <= 8; ++k) if (Bx.ComputeSquaredDistanceToPoint(FMath::Lerp(P, Q, k / 8.0)) <= R * R) return true;
		return false;
	}

	FTransform Place(const TArray<FString>& W, int32 i)
	{
		auto V = [&](int32 k) { return FVector(FCString::Atod(*W[k]), FCString::Atod(*W[k + 2]), FCString::Atod(*W[k + 1])); };
		return FTransform(FRotationMatrix::MakeFromXZ(V(i), V(i + 3)).ToQuat(), FVector(FCString::Atod(*W[i + 9]), FCString::Atod(*W[i + 10]), FCString::Atod(*W[i + 11])));
	}
}

void UDsPillars::OnWorldBeginPlay(UWorld& W)
{
	Super::OnWorldBeginPlay(W); TArray<FString> Ls, F; FFileHelper::LoadFileToStringArray(Ls, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/pillar.txt"))); const FString Map = Ds::MapName(&W);
	for (const FString& L : Ls)
	{
		F.Reset(); L.ParseIntoArrayWS(F); if (F.Num() == 3 && F[0] == TEXT("S")) { Sounds.Emplace(F[1], FCString::Atof(*F[2])); continue; } if (F.Num() < 34 || F[0] != TEXT("P") || F[1] != Map) continue;
		FPillar P; P.Piece = F[2]; P.At = FVector(FCString::Atod(*F[3]), FCString::Atod(*F[4]), FCString::Atod(*F[5])); P.bBosses = F[6] == TEXT("b"); P.Key = F[7]; P.Clip = F[8]; P.Fall = Place(F, 9); P.Fx = F[21]; P.Dust = Place(F, 22); All.Add(P);
	}
	if (!All.Num()) return; for (ULevel* L : W.GetLevels()) Scan(L);
	Added = FWorldDelegates::LevelAddedToWorld.AddWeakLambda(this, [this](ULevel* L, UWorld* In) { if (In == GetWorld()) Scan(L); });
	Swung = ADsFighter::Sweeping().AddWeakLambda(this, [this](ADsFighter* By, const FVector& A, const FVector& B, float R, bool) { Sweep(By, A, B, R); });
}

void UDsPillars::Deinitialize() { FWorldDelegates::LevelAddedToWorld.Remove(Added); ADsFighter::Sweeping().Remove(Swung); All.Reset(); Blows.Reset(); Keep.Reset(); Super::Deinitialize(); }

void UDsPillars::Scan(ULevel* L)
{
	if (!L) return; int32 Found = 0, Bare = 0;
	for (AActor* A : L->Actors)
	{
		if (!A) continue; TArray<UStaticMeshComponent*> Cs; A->GetComponents(Cs);
		for (UStaticMeshComponent* S : Cs)
		{
			const UStaticMesh* M = S ? S->GetStaticMesh() : nullptr; if (!M) continue; const FVector At = S->GetComponentLocation(); FPillar* P = All.FindByPredicate([&At](const FPillar& X) { return !X.Still.IsValid() && !X.bGone && FVector::DistSquared(X.At, At) < 4; });
			if (!P || UDsPieces::Named(M).ToString() != P->Piece) continue; P->Still = S; ++Found;

			UCapsuleComponent* C = NewObject<UCapsuleComponent>(A, NAME_None, RF_Transient); C->SetupAttachment(S); C->InitCapsuleSize(Shaft, Tall / 2); C->SetRelativeLocation(FVector(0, 0, Tall / 2));
			UBoxComponent* B = NewObject<UBoxComponent>(A, NAME_None, RF_Transient); B->SetupAttachment(S); B->SetBoxExtent(FVector(Foot, Foot, FootTall / 2), false); B->SetRelativeLocation(FVector(0, 0, FootTall / 2));
			for (UPrimitiveComponent* X : { static_cast<UPrimitiveComponent*>(C), static_cast<UPrimitiveComponent*>(B) }) { X->SetCollisionObjectType(ECC_Destructible); X->SetCollisionResponseToAllChannels(ECR_Ignore); X->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block); X->SetCollisionEnabled(ECollisionEnabled::QueryOnly); X->SetCanEverAffectNavigation(false); X->SetHiddenInGame(true); X->RegisterComponent(); P->Body.Add(X); }
			const FString D = TEXT("/Game/Ds/prop/") + P->Key + TEXT("/"); USkeletalMesh* K = DsCleanBody::Load<USkeletalMesh>(*(D + TEXT("SK_") + P->Key + TEXT(".SK_") + P->Key)); UAnimSequence* Q = DsCleanBody::Load<UAnimSequence>(*(D + P->Clip + TEXT(".") + P->Clip));
			if (!K || !Q) { UE_LOG(LogTemp, Warning, TEXT("Ds: the fallen pillar %s is not imported (tools/pillar_ue.sh)"), *P->Key); continue; } Keep.Add(K); Keep.Add(Q); P->Seq = Q;
			USkeletalMeshComponent* G = NewObject<USkeletalMeshComponent>(A, NAME_None, RF_Transient); G->SetSkeletalMesh(K); G->SetupAttachment(S); G->SetRelativeTransform(P->Fall.GetRelativeTransform(S->GetComponentTransform())); G->SetCollisionEnabled(ECollisionEnabled::NoCollision); G->SetVisibility(false); G->SetCastShadow(false); G->SetComponentTickEnabled(false);
			G->BoundsScale = 2;   G->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPose;
			const TArray<FSkeletalMaterial>& Sm = K->GetMaterials(); for (int32 i = 0; i < Sm.Num(); ++i) { const int32 j = S->GetMaterialIndex(Sm[i].MaterialSlotName); UMaterialInterface* X = j != INDEX_NONE ? S->GetMaterial(j) : UDsFiles::Get(A)->LevelSurface(Sm[i].MaterialSlotName.ToString()); if (X) G->SetMaterial(i, X); else ++Bare; }
			G->RegisterComponent(); DsCleanLib::Stored(G); UDsPieces::Copy(S, G); P->Fallen = G;
		}
	}
	int32 Off = 0;
	for (AActor* A : L->Actors)
	{
		if (!A) continue; TInlineComponentArray<UStaticMeshComponent*> Cs(A);
		for (UStaticMeshComponent* S : Cs)
		{
			const UStaticMesh* M = S->GetStaticMesh(); if (!M) continue; const FString N = UDsPieces::Named(M).ToString(); if (!N.Contains(TEXT("vanguard"))) continue;
			if (All.ContainsByPredicate([&N](const FPillar& X) { return X.Key == N; })) { S->SetVisibility(false, true); S->SetHiddenInGame(true, true); S->SetCastShadow(false); S->SetCollisionEnabled(ECollisionEnabled::NoCollision); ++Off; continue; }
			if (!N.Contains(TEXT("vanguard_back_pillar_03"))) continue; const FVector C = S->Bounds.Origin; for (FPillar& P : All) if (FVector::Dist2D(C, P.At) < 120) P.Twins.AddUnique(S);
		}
	}
	if (Off) UE_LOG(LogTemp, Display, TEXT("Ds: %d broken pillars that the map keeps switched off are not drawn"), Off);
	if (Found) UE_LOG(LogTemp, Display, TEXT("Ds: %d pillars that a creature's blow brings down stand in the level (%d surfaces missing)"), Found, Bare);
}

void UDsPillars::Sweep(ADsFighter* By, const FVector& A, const FVector& B, float R)
{
	const ADsEnemy* E = ::Cast<ADsEnemy>(By); if (!E || E->GetWorld() != GetWorld()) return;
	FBlow& W = Blows.FindOrAdd(By); if (W.Frame != GFrameCounter) { W.Was = W.Frame + 1 == GFrameCounter ? W.Is : TArray<TPair<FVector, FVector>>(); W.Is.Reset(); W.Frame = GFrameCounter; } const int32 i = W.Is.Emplace(A, B); const TPair<FVector, FVector> Old = W.Was.IsValidIndex(i) ? W.Was[i] : W.Is[i];
	for (FPillar& P : All)
	{
		const UStaticMeshComponent* S = P.bGone ? nullptr : P.Still.Get(); if (!S || (P.bBosses && !E->bBoss) || FVector::DistSquared2D(P.At, A) > FMath::Square(2500.0)) continue;
		for (int32 k = 0; k <= 4; ++k) if (Meets(S->GetComponentTransform(), FMath::Lerp(Old.Key, A, k / 4.0), FMath::Lerp(Old.Value, B, k / 4.0), R)) { Break(P, By); break; }
	}
}

void UDsPillars::Break(FPillar& P, const ADsFighter* By)
{
	P.bGone = true; for (const TWeakObjectPtr<UPrimitiveComponent>& X : P.Body) if (UPrimitiveComponent* C = X.Get()) C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	USkeletalMeshComponent* G = P.Fallen.Get(); if (UStaticMeshComponent* S = P.Still.Get()) { P.Solid = S->GetCollisionEnabled(); P.bShade = S->CastShadow; S->SetCollisionEnabled(ECollisionEnabled::NoCollision); if (G) { S->SetVisibility(false, false); S->SetCastShadow(false); } }
	for (const TWeakObjectPtr<UStaticMeshComponent>& T : P.Twins) if (UStaticMeshComponent* X = T.Get()) { X->SetVisibility(false, true); X->SetCastShadow(false); X->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
	if (G) { G->SetVisibility(true); G->SetCastShadow(true); G->SetComponentTickEnabled(true); G->PlayAnimation(P.Seq.Get(), false); }
	ADsField::Play(this, P.Fx, P.Dust.GetLocation(), P.Dust.Rotator()); if (Sounds.Num()) { const TPair<FString, float>& X = Sounds[FMath::RandRange(0, Sounds.Num() - 1)]; DsSnd::Asset(this, TEXT("/Game/Ds/brk/snd/") + X.Key + TEXT(".") + X.Key, P.At + FVector(0, 0, 240), X.Value, 6000); }
	UE_LOG(LogTemp, Display, TEXT("Ds: the pillar %s at %s falls: struck by %s (%d) in move %d at %.2f s"), *P.Key, *P.At.ToCompactString(), By ? *By->Chr : TEXT("-"), By ? By->Ent : 0, By ? By->Cur : -1, By ? By->Now() : 0.f);
}

void UDsPillars::Anew()
{
	Blows.Reset(); int32 N = 0;
	for (FPillar& P : All) if (P.bGone)
	{
		P.bGone = false; ++N; for (const TWeakObjectPtr<UPrimitiveComponent>& X : P.Body) if (UPrimitiveComponent* C = X.Get()) C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		if (USkeletalMeshComponent* G = P.Fallen.Get()) { G->Stop(); G->SetVisibility(false); G->SetCastShadow(false); G->SetComponentTickEnabled(false); }
		if (UStaticMeshComponent* S = P.Still.Get()) { S->SetCollisionEnabled(P.Solid); S->SetVisibility(true, false); S->SetCastShadow(P.bShade); }
		for (const TWeakObjectPtr<UStaticMeshComponent>& T : P.Twins) if (UStaticMeshComponent* X = T.Get()) { X->SetVisibility(true, true); X->SetCastShadow(true); }
	}
	if (N) UE_LOG(LogTemp, Display, TEXT("Ds: %d fallen pillars stand again"), N);
}

void UDsPillars::Knock(int32 I) { if (All.IsValidIndex(I) && !All[I].bGone) Break(All[I], nullptr); }

void UDsPillars::Tell() const
{
	for (const FPillar& P : All)
	{
		int32 Up = 0, Moved = 0, N = 0; const USkeletalMeshComponent* G = P.Fallen.Get();
		if (G) if (const USkeletalMesh* M = G->GetSkeletalMeshAsset()) { const TArray<FTransform>& T = G->GetComponentSpaceTransforms(); const TArray<FMatrix44f>& Iv = M->GetRefBasesInvMatrix(); N = T.Num(); for (int32 i = 1; i < N && i < Iv.Num(); ++i) { const FVector Was(Iv[i].Inverse().GetOrigin()), Is = T[i].GetLocation(); Moved += FVector::Dist(Was, Is) > 20; Up += Is.Z > Was.Z - 20 && Was.Z > 300; } }
		UE_LOG(LogTemp, Display, TEXT("Ds: TOUR pillar %s at %s: %s, %d pieces, %d moved, %d still up, clip at %.2f of %.2f s, playing %d, shown %d"), *P.Key, *P.At.ToCompactString(), P.bGone ? TEXT("fallen") : P.Still.IsValid() ? TEXT("stands") : TEXT("not in the level"), N, Moved, Up, G ? G->GetPosition() : -1.f, P.Seq.IsValid() ? P.Seq->GetPlayLength() : -1.f, G ? G->IsPlaying() : 0, G ? G->IsVisible() : 0);
	}
}
