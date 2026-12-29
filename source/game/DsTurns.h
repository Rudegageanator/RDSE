#pragma once

#include "CoreMinimal.h"
#include "Components/MeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ObjectKey.h"
#include "UObject/UObjectHash.h"
#include "UObject/WeakObjectPtr.h"

struct FDsTurns
{
	void Tick(float Dt) { Span += (FMath::Clamp(Dt, 0.002f, 0.1f) - Span) * 0.1f; Parts = FMath::Clamp(FMath::RoundToInt(0.1f / Span), 1, 16); Step = (Step + 1) % Parts; }
	bool Mine(const UMeshComponent* C) const { const UObject* O = C->GetOwner(); return (O ? O : C)->GetUniqueID() % uint32(Parts) == uint32(Step); }

	bool Fresh(const UMeshComponent* C) const { return !Had.Contains(FObjectKey(C)); }

	bool Same(const UMeshComponent* C, const FVector& A, const FVector& D) const { const FHad* H = Had.Find(FObjectKey(C)); return H && H->M == Wears(C) && H->A.Equals(A, 0.003 * H->A.GetAbsMax() + 1e-6) && H->D.Equals(D, 0.004); }
	void Note(const UMeshComponent* C, const FVector& A, const FVector& D) { Had.Add(FObjectKey(C), FHad{ A, D, Wears(C) }); }

	void Gather(const UWorld* W)
	{
		if (At < All.Num()) return;
		TArray<UObject*> L; GetObjectsOfClass(UMeshComponent::StaticClass(), L, true, RF_ClassDefaultObject, EInternalObjectFlags::Garbage);
		All.Reset(L.Num()); for (UObject* O : L) All.Emplace(O); At = 0; Of = W;
		for (auto I = Had.CreateIterator(); I; ++I) if (!I.Key().ResolveObjectPtr()) I.RemoveCurrent();
	}

	template <class F> void Go(double Ms, F&& Do)
	{
		const double T0 = FPlatformTime::Seconds();
		while (At < All.Num())
		{
			const int32 To = FMath::Min(All.Num(), At + 24);
			for (; At < To; ++At) if (UMeshComponent* C = Cast<UMeshComponent>(All[At].Get()); C && C->GetWorld() == Of && C->IsRegistered()) Do(C);
			if (Ms > 0 && (FPlatformTime::Seconds() - T0) * 1000 > Ms) return;
		}
	}

private:
	struct FHad { FVector A, D; uint32 M = 0; };
	static uint32 Wears(const UMeshComponent* C) { uint32 H = 0; for (int32 k = 0; k < C->GetNumMaterials(); ++k) H = HashCombineFast(H, PointerHash(C->GetMaterial(k))); return H; }
	TArray<FWeakObjectPtr> All; TMap<FObjectKey, FHad> Had; const UWorld* Of = nullptr; int32 At = 0, Parts = 6, Step = 0; float Span = 0.016f;
};
