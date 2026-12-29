#include "DsRest.h"
#include "DsEvents.h"
#include "DsFighter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace DsRest
{
	void Still(UPrimitiveComponent* C, bool bStill)
	{
		const EShadowCacheInvalidationBehavior W = bStill ? EShadowCacheInvalidationBehavior::Rigid : EShadowCacheInvalidationBehavior::Auto; if (!C || C->ShadowCacheInvalidationBehavior == W) return;
		C->ShadowCacheInvalidationBehavior = W; C->MarkRenderStateDirty();
	}
	bool bOn = true;
	struct FBody { TWeakObjectPtr<AActor> A; bool bThing = false, bRest = false; int32 Still = 0; };
	static TArray<FBody> All; static TWeakObjectPtr<UWorld> Had; static double Next = 0; static int32 Was = -1;

	static void Set(FBody& B, bool bRest)
	{
		B.bRest = bRest; AActor* A = B.A.Get(); if (!A) return; TInlineComponentArray<USkeletalMeshComponent*> L(A);
		for (USkeletalMeshComponent* C : L) if (C->PrimaryComponentTick.bCanEverTick && C->IsComponentTickEnabled() == bRest) C->SetComponentTickEnabled(!bRest);
		if (B.bThing) for (USkeletalMeshComponent* C : L) Still(C, bRest);
	}

	void Step(UWorld* W)
	{
		if (!W) return; if (Had.Get() != W) { All.Reset(); Had = W; Next = 0; Was = -1; }
		const double Now = W->GetRealTimeSeconds();
		if (Now >= Next)
		{
			Next = Now + 1; TMap<AActor*, FBody> Old; for (const FBody& B : All) if (AActor* A = B.A.Get()) Old.Add(A, B); All.Reset();
			auto Add = [&Old](AActor* A, bool bThing) { if (!IsValid(A)) return; if (const FBody* B = Old.Find(A)) All.Add(*B); else { FBody N; N.A = A; N.bThing = bThing; All.Add(N); } };
			for (const TWeakObjectPtr<ADsFighter>& F : ADsFighter::All()) if (F.IsValid() && F->GetWorld() == W) Add(F.Get(), false);
			for (TActorIterator<ADsObj> I(W); I; ++I) if (I->FindComponentByClass<USkeletalMeshComponent>()) Add(*I, true);
		}
		int32 N = 0;
		for (FBody& B : All)
		{
			AActor* A = B.A.Get(); if (!A) continue; const bool bIdle = bOn && !A->IsActorTickEnabled(); bool bRest = false;
			if (bIdle && B.bThing) bRest = ++B.Still > 8;
			else if (bIdle) { const ADsFighter* F = static_cast<const ADsFighter*>(A); bRest = !F->bDead && F->GetMesh() && (!F->GetMesh()->IsVisible() || A->IsHidden()); }
			if (!bIdle) B.Still = 0;
			if (bRest != B.bRest) Set(B, bRest); N += bRest;
		}
		if (FMath::Abs(N - Was) > 20) { Was = N; UE_LOG(LogTemp, Display, TEXT("Ds: %d of %d bodies and things rest"), N, All.Num()); }
	}
}
