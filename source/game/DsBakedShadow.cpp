#include "DsBakedShadow.h"
#include "DsCleanLib.h"
#include "Components/LocalLightComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/Texture2D.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstance.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

static TAutoConsoleVariable<int32> CVarDsBakedShadow(TEXT("ds.BakedShadow"), 1, TEXT("Original baked lamp shadow maps: 0 off, 1 lamps without a moving shadow (CastShadow 0), 2 every lamp with a map. Read when a map's lamps are made."));

namespace
{
	struct FEntry { FString Key, Gobo; bool bApply = false; float TanH = 1.f, Near = 1.f, Far = 10.f; FVector Pos = FVector::ZeroVector, Dir = FVector::ForwardVector, AY = FVector::ZeroVector, AZ = FVector::ZeroVector; };
	FVector Vec(const TSharedPtr<FJsonObject>& O, const TCHAR* K)
	{
		const TArray<TSharedPtr<FJsonValue>>* A; if (!O->TryGetArrayField(K, A) || A->Num() < 3) return FVector::ZeroVector;
		return FVector((*A)[0]->AsNumber(), (*A)[1]->AsNumber(), (*A)[2]->AsNumber());
	}
	const TMap<FString, TArray<FEntry>>& Table()
	{
		static TMap<FString, TArray<FEntry>> T; static bool bRead = false; if (bRead) return T; bRead = true;
		FString Text; TSharedPtr<FJsonObject> J;
		if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/bshadow.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) || !J) { UE_LOG(LogTemp, Warning, TEXT("Ds: bshadow.json missing (python tools/bshadow_export.py)")); return T; }
		const TArray<TSharedPtr<FJsonValue>>* L; if (!J->TryGetArrayField(TEXT("lamps"), L)) return T;
		for (const TSharedPtr<FJsonValue>& V : *L)
		{
			const TSharedPtr<FJsonObject> O = V->AsObject(); if (!O) continue;
			double Cone = 0, N = 1, F = 0; O->TryGetNumberField(TEXT("cone_full_deg"), Cone); O->TryGetNumberField(TEXT("near_m"), N); O->TryGetNumberField(TEXT("far_m"), F);
			if (Cone <= 0) Cone = 90;   if (Cone >= 179 || F <= N) continue;
			FEntry E; E.Key = O->GetStringField(TEXT("key")); O->TryGetStringField(TEXT("gobo"), E.Gobo); E.bApply = O->GetStringField(TEXT("mode")) == TEXT("apply");
			E.TanH = FMath::Tan(FMath::DegreesToRadians(Cone * 0.5)); E.Near = N; E.Far = F; E.Pos = Vec(O, TEXT("pos_cm")); E.Dir = Vec(O, TEXT("dir")).GetSafeNormal(); E.AY = Vec(O, TEXT("ay")); E.AZ = Vec(O, TEXT("az"));
			T.FindOrAdd(O->GetStringField(TEXT("name"))).Add(E);
		}
		return T;
	}
}

bool DsBakedShadow::Apply(UObject* Outer, ULocalLightComponent* C, const FString& Name, const FVector& P, const FVector& Right, const FVector& Up)
{
	const int32 Mode = CVarDsBakedShadow.GetValueOnGameThread(); if (!C || Mode <= 0) return false;
	const TArray<FEntry>* Es = Table().Find(Name); if (!Es) return false;
	const FVector Aim = (!Right.IsNearlyZero() && !Up.IsNearlyZero()) ? (Right ^ Up).GetSafeNormal() : C->GetForwardVector();

	const FEntry* B = nullptr; double BestS = -1e30;
	for (const FEntry& E : *Es) { const double S = (E.Dir | Aim) * 1e6 - FVector::Dist(E.Pos, P); if ((E.Dir | Aim) > 0.99 && S > BestS) { BestS = S; B = &E; } }
	if (!B || (!B->bApply && Mode < 2)) return false;
	const FString Pic = FString::Printf(TEXT("/Game/Ds/bshadow/T_%s.T_%s"), *B->Key, *B->Key); UTexture2D* Tex = Cast<UTexture2D>(DsCleanLib::Loose(Pic)); if (!Tex) Tex = LoadObject<UTexture2D>(nullptr, *Pic);
	UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ds/bshadow/M_bshadow.M_bshadow"));
	if (!Tex || !M) { UE_LOG(LogTemp, Warning, TEXT("Ds: baked shadow %s missing (bash tools/bshadow_ue.sh)"), *B->Key); return false; }
	const FVector R = (Right.IsNearlyZero() ? B->AY : Right).GetSafeNormal(), U = (Up.IsNearlyZero() ? B->AZ : Up).GetSafeNormal(), F = (R ^ U).GetSafeNormal();
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, Outer); auto V = [&](const TCHAR* K, const FVector& Q, float W = 0.f) { D->SetVectorParameterValue(K, FLinearColor(Q.X, Q.Y, Q.Z, W)); };
	V(TEXT("O"), P); V(TEXT("AR"), R); V(TEXT("AU"), U); V(TEXT("AF"), F);
	D->SetVectorParameterValue(TEXT("Lens"), FLinearColor(B->TanH, B->Near, B->Far, 2.f));
	D->SetTextureParameterValue(TEXT("Baked"), Tex);
	UTexture* G = nullptr; if (UMaterialInstance* Old = Cast<UMaterialInstance>(C->LightFunctionMaterial)) Old->GetTextureParameterValue(FHashedMaterialParameterInfo(TEXT("Gobo")), G);
	if (!G && !B->Gobo.IsEmpty()) G = LoadObject<UTexture>(nullptr, *FString::Printf(TEXT("/Game/Ds/gobo/T_%s.T_%s"), *B->Gobo, *B->Gobo));
	if (G) D->SetTextureParameterValue(TEXT("Gobo"), G);
	C->bAllowMegaLights = false;
	C->SetLightFunctionMaterial(D); C->SetLightFunctionFadeDistance(1e7f); C->SetLightFunctionDisabledBrightness(1.f); C->MarkRenderStateDirty();
	return true;
}
