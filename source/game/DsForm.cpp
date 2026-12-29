#include "DsForm.h"
#include "DsCleanLib.h"
#include "Components/MeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/StrongObjectPtr.h"

namespace DsForm
{
	struct FMade { TStrongObjectPtr<UMaterialInstanceDynamic> M; FLinearColor Col; };
	static TMap<int32, FMade> GMade; static TSet<const UMaterialInterface*> GRims; static float GShine = 1;
	static FString Row(EWho Who, int32 Form) { return FString::Printf(TEXT("form_%s%d"), Who == EWho::Player ? TEXT("player") : Who == EWho::People ? TEXT("people") : TEXT("creature"), Form); }
	bool Known(EWho Who, int32 Form) { return Form > 0 && DsCleanLib::Numbers(Row(Who, Form), TEXT("Col")).Num() > 2; }
	static UMaterialInterface* Ember()
	{
		if (const FMade* F = GMade.Find(1000)) return F->M.Get(); UMaterialInterface* Own = DsCleanLib::Own(TEXT("/Game/Ds/fxp/M_soulform.M_soulform")); UMaterialInstanceDynamic* D = Own ? UMaterialInstanceDynamic::Create(Own, GetTransientPackage()) : nullptr; if (!D) return Rim(EWho::People, 2); FMade& F = GMade.Add(1000); F.M.Reset(D); F.Col = FLinearColor(0.88f, 0.3f, 0.035f); GRims.Add(D);
		for (const TCHAR* P : { TEXT("Fre"), TEXT("Ctl") }) { const TArray<float>& V = DsCleanLib::Numbers(Row(EWho::People, 2), P); if (V.Num() > 2) D->SetVectorParameterValue(P, FLinearColor(V[0], V[1], V[2])); } D->SetVectorParameterValue(TEXT("Col"), F.Col * GShine); return D;
	}
	UMaterialInterface* Rim(EWho Who, int32 Form)
	{
		if (Form == 9) return Ember(); if (Form <= 0) return nullptr; const int32 Key = (int32)Who * 16 + Form; if (const FMade* F = GMade.Find(Key)) return F->M.Get();
		UMaterialInterface* Own = DsCleanLib::Own(TEXT("/Game/Ds/fxp/M_soulform.M_soulform")); if (!Own) return nullptr;
		const FString K = Row(Who, Form); const TArray<float>& C = DsCleanLib::Numbers(K, TEXT("Col")); if (C.Num() < 3) return Form == 1 ? Own : nullptr;
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Own, GetTransientPackage()); if (!D) return Own; FMade& F = GMade.Add(Key); F.M.Reset(D); F.Col = FLinearColor(C[0], C[1], C[2]); GRims.Add(D);
		for (const TCHAR* P : { TEXT("Fre"), TEXT("Ctl") }) { const TArray<float>& V = DsCleanLib::Numbers(K, P); if (V.Num() > 2) D->SetVectorParameterValue(P, FLinearColor(V[0], V[1], V[2])); }
		D->SetVectorParameterValue(TEXT("Col"), F.Col * GShine); UE_LOG(LogTemp, Display, TEXT("Ds: the look of %s: edge %.3f %.3f %.3f"), *K, C[0], C[1], C[2]); return D;
	}
	float Shining() { return GShine; }
	UMaterialInstanceDynamic* Ghost(int32 Form, FLinearColor& Col)
	{
		UMaterialInterface* Own = DsCleanLib::Own(TEXT("/Game/Ds/fxp/M_soulform.M_soulform")); UMaterialInstanceDynamic* D = Own ? UMaterialInstanceDynamic::Create(Own, GetTransientPackage()) : nullptr; if (!D) return nullptr;
		FString K = Row(EWho::People, Form); if (DsCleanLib::Numbers(K, TEXT("Col")).Num() < 3) K = Row(EWho::People, Form == 5 ? 3 : 1); const TArray<float>& C = DsCleanLib::Numbers(K, TEXT("Col")); Col = C.Num() > 2 ? FLinearColor(C[0], C[1], C[2]) : FLinearColor(0.4f, 0.4f, 0.4f);
		for (const TCHAR* P : { TEXT("Fre"), TEXT("Ctl") }) { const TArray<float>& V = DsCleanLib::Numbers(K, P); if (V.Num() > 2) D->SetVectorParameterValue(P, FLinearColor(V[0], V[1], V[2])); }
		D->SetVectorParameterValue(TEXT("Col"), FLinearColor::Black); return D;
	}
	bool Dark(const UMeshComponent* C) { const UMaterialInterface* M = C ? C->GetOverlayMaterial() : nullptr; return M && GRims.Contains(M); }
	void Shine(float F) { if (FMath::IsNearlyEqual(F, GShine, 0.004f * FMath::Max(GShine, 0.01f))) return; GShine = F; for (auto& P : GMade) if (P.Value.M) P.Value.M->SetVectorParameterValue(TEXT("Col"), P.Value.Col * F); }
}
