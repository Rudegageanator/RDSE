#include "DsBlood.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DsCleanLib.h"
#include "DsFighter.h"
#include "DsMagic.h"
#include "DsField.h"
#include "Engine/Texture.h"
#include "HAL/IConsoleManager.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	TAutoConsoleVariable<int32> CvBlood(TEXT("ds.Blood"), 1, TEXT("Blood on bodies, armour and weapons."));
	struct FWear { TWeakObjectPtr<UMeshComponent> C; int32 I = 0; TStrongObjectPtr<UMaterialInterface> Own; TWeakObjectPtr<UMaterialInstanceDynamic> M; };
	struct FBled { float T = 7, Hold = 0, Keep = 0, Now = 0, Put = -1, Look = 0, Fix = -1, Soot = 0, Web = 0, Fire = 0, Cover = -1, Wet = 0, Dry = 9, Look2 = 0; bool bRain = false; bool bOn = false; TArray<FWear> W; };
	TMap<TWeakObjectPtr<ADsFighter>, FBled> GBled;
	constexpr float Long = 7;

	float Part(float X, float X0, float V0, float S0, float X1, float V1, float S1)
	{
		const float H = X1 - X0, U = FMath::Clamp((X - X0) / H, 0.f, 1.f), U2 = U * U, U3 = U2 * U;
		return (2 * U3 - 3 * U2 + 1) * V0 + (U3 - 2 * U2 + U) * H * S0 + (3 * U2 - 2 * U3) * V1 + (U3 - U2) * H * S1;
	}
	float Course(float T) { return T < 1 ? Part(T, 0, 0, 1, 1, 1, 0) : T < 3 ? 1.f : T < Long ? Part(T, 3, 1, 0, Long, 0, -0.25f) : 0.f; }
	float Wounds(float Gone) { return Part(Gone, 0, 0, 0, 1, 1, 0); }

	bool Real(UMaterialInterface* M, UTexture*& T) { T = nullptr; return M->GetTextureParameterValue(FName(TEXT("GlowMsk")), T) && T && !T->GetName().Contains(TEXT("charring")); }

	void Dress(ADsFighter* F, FBled& B)
	{
		static const FName Rich(TEXT("M_char_wpglow")), Msk(TEXT("GlowMsk")); static const TSet<FName> Plain = { FName(TEXT("M_char")), FName(TEXT("M_skin")), FName(TEXT("M_head")), FName(TEXT("M_face")), FName(TEXT("M_char_cut")) }, Wide = { Rich, FName(TEXT("M_skin_wpglow")), FName(TEXT("M_head_wpglow")), FName(TEXT("M_face_wpglow")), FName(TEXT("M_char_cut_wpglow")) };
		B.W.RemoveAll([](const FWear& X) { UMeshComponent* C = X.C.Get(); return !C || !X.M.IsValid() || C->GetMaterial(X.I) != X.M.Get(); });
		TInlineComponentArray<UMeshComponent*> Every(F); int32 New = 0;
		for (UMeshComponent* C : Every)
		{
			if (!C->IsVisible() || !(C->IsA<USkeletalMeshComponent>() || C->IsA<UProceduralMeshComponent>() || C->IsA<UStaticMeshComponent>())) continue; const TArray<FName> Slots = C->GetMaterialSlotNames();
			for (int32 i = 0; i < C->GetNumMaterials(); ++i)
			{
				UMaterialInterface* Old = C->GetMaterial(i); const UMaterial* Base = Old ? Old->GetMaterial() : nullptr; if (!Base || (!Plain.Contains(Base->GetFName()) && !Wide.Contains(Base->GetFName()))) continue;
				UMaterialInstanceDynamic* Mi = Cast<UMaterialInstanceDynamic>(Old); if (Mi && B.W.ContainsByPredicate([&](const FWear& X) { return X.M.Get() == Mi && X.C.Get() == C && X.I == i; })) continue;
				UTexture* T = nullptr; const bool bRich = Wide.Contains(Base->GetFName()); UMaterialInterface* Hot = nullptr;
				if (!bRich || !Real(Old, T))
				{
					FString N = Old->GetName().ToLower(); if (N.RemoveFromStart(TEXT("mid_"))) { int32 At = 0; if (N.FindLastChar(TEXT('_'), At) && N.Mid(At + 1).IsNumeric()) N.LeftInline(At); }
					auto Ask = [](const FString& X) { const FString Q = X + TEXT("_blood"); return DsCleanLib::Surface(TEXT("/Game/Ds/MI/") + Q + TEXT(".") + Q); }; Hot = Ask(N); if (!Hot && Slots.IsValidIndex(i) && !Slots[i].IsNone()) Hot = Ask(Slots[i].ToString().ToLower()); if (!Hot || !Hot->GetMaterial() || !Real(Hot, T) || (!bRich && Hot->GetMaterial()->GetName() != Base->GetName() + TEXT("_wpglow"))) continue;
					if (!bRich)
					{
						Mi = UMaterialInstanceDynamic::Create(Hot->GetMaterial(), C); Mi->K2_CopyMaterialInstanceParameters(Old);
						Mi->SetScalarParameterValue(FName(TEXT("GlowK")), 0.f);
						C->SetMaterial(i, Mi);
					}
				}
				if (!Mi) Mi = C->CreateDynamicMaterialInstance(i); if (!Mi) continue;
				for (const TCHAR* K : { TEXT("WetDark"), TEXT("WetShine") }) { float V = 1; if (Hot && Hot->GetScalarParameterValue(FName(K), V)) Mi->SetScalarParameterValue(FName(K), V); } Mi->SetTextureParameterValue(Msk, T); FWear& X = B.W.AddDefaulted_GetRef(); X.C = C; X.I = i; X.Own.Reset(Old); X.M = Mi; ++New;
			}
		}
		#if !UE_BUILD_SHIPPING
		if (!B.bOn) for (UMeshComponent* C : Every) if (C->IsVisible()) for (int32 i = 0; i < C->GetNumMaterials(); ++i) if (const UMaterialInterface* M = C->GetMaterial(i)) if (M->GetMaterial() && Plain.Contains(M->GetMaterial()->GetFName())) UE_LOG(LogTemp, Display, TEXT("Ds: blood misses %s %d %s"), *C->GetName(), i, *M->GetName());
#endif
		if (New) { B.Put = -1; UE_LOG(LogTemp, Display, TEXT("Ds: blood on %s, %d surfaces, %d new"), *F->Chr, B.W.Num(), New); }
	}

	void Clean(FBled& B)
	{
		static const FName Burns(TEXT("dsburn")), Fire(TEXT("FireBlend")), Blood(TEXT("BloodBlend"));
		for (FWear& X : B.W) if (UMeshComponent* C = X.C.Get()) if (UMaterialInstanceDynamic* M = X.M.Get())
		{
			float V = 0; M->SetScalarParameterValue(Blood, 0.f); M->SetScalarParameterValue(FName(TEXT("ScorchBlend")), 0.f); M->SetScalarParameterValue(FName(TEXT("WebBlend")), 0.f); M->SetScalarParameterValue(FName(TEXT("WetBlend")), 0.f); if (C->GetMaterial(X.I) != M || C->ComponentHasTag(Burns) || (M->GetScalarParameterValue(Fire, V) && V > 0)) continue; C->SetMaterial(X.I, X.Own.Get());
		}
		B.W.Reset(); B.bOn = false; B.Put = -1;
	}
}

void DsBlood::Splash(ADsFighter* F)
{
	if (!F || CvBlood.GetValueOnGameThread() <= 0) return; FBled& B = GBled.FindOrAdd(F); B.Keep = B.Now; B.Hold = B.T; B.T = 0;
}

void DsBlood::Scorch(ADsFighter* F) { if (F && CvBlood.GetValueOnGameThread() > 0) GBled.FindOrAdd(F).Fire = 3; }

void DsBlood::Force(ADsFighter* F, float V) { if (F) GBled.FindOrAdd(F).Fix = V; }

void DsBlood::Tick(ADsFighter* F, float Dt, bool bLeave)
{
	if (F->IsHidden()) return; FBled* B = GBled.Find(F); const float Life = F->HpMax > 0 ? FMath::Clamp(F->Hp / F->HpMax, 0.f, 1.f) : 1.f; const bool bWeb = DsMagic::Has(F, 30); const bool bNewRain = !B && (GFrameCounter + F->GetUniqueID()) % 40 == 0 && F->WasRecentlyRendered(1.f) && ADsField::InRain(F, F->Chest() + FVector(0, 0, 60)); if (!B && Life > 0.95f && !bWeb && !bNewRain) return;
	if (CvBlood.GetValueOnGameThread() <= 0) { if (B) { Clean(*B); GBled.Remove(F); } return; }
	if (!B) { for (auto It = GBled.CreateIterator(); It; ++It) if (!It.Key().IsValid()) It.RemoveCurrent(); B = &GBled.Add(F); }
	const float A = Wounds(1 - Life);
	if (B->T < Long) { B->T += Dt; const float X = Course(B->T); if (B->T < B->Hold) B->Now = FMath::Max3(X, B->Keep, A); else { B->Hold = 0; B->Now = FMath::Max(X, A); B->Keep = B->Now; } } else B->Now = A;
	if (B->Fix >= 0) B->Now = B->Fix;
	if (bNewRain) B->bRain = true; if ((B->Look2 -= Dt) <= 0) { B->Look2 = 0.7f; B->bRain = ADsField::InRain(F, F->Chest() + FVector(0, 0, 60)); } if (B->bRain) { B->Dry = 0; B->Wet = FMath::Min(1.f, B->Wet + 2 * Dt); } else if ((B->Dry += Dt) > 5) B->Wet = FMath::Max(0.f, B->Wet - 0.1f * Dt);
	B->Fire -= Dt; const float Left = 0.6f * Wounds(1 - Life); if (B->Fire > 0) B->Soot = FMath::Min(1.f, B->Soot + 2 * Dt); else B->Soot = FMath::Max(FMath::Min(B->Soot, Left), B->Soot - 0.1f * Dt); B->Web = bWeb ? FMath::Min(1.f, B->Web + 2 * Dt) : FMath::Max(0.f, B->Web - 0.4f * Dt);
#if !UE_BUILD_SHIPPING
	static TMap<TWeakObjectPtr<ADsFighter>, float> Told; if (float& L = Told.FindOrAdd(F); (L += Dt) > 0.5f) { L = 0; UE_LOG(LogTemp, Display, TEXT("Ds: blood of %s %.2f, %.1f s since the blow, life %.2f, %d surfaces, soot %.2f, web %.2f, wet %.2f"), *F->Chr, B->Now, B->T, Life, B->W.Num(), B->Soot, B->Web, B->Wet); }
#endif
	if (bLeave) return;
	if (B->Now < 0.002f && B->Soot < 0.002f && B->Web < 0.002f && B->Fire <= 0 && B->Wet < 0.002f) { if (B->bOn) Clean(*B); if (Life > 0.95f && B->T >= Long && B->Fix < 0) GBled.Remove(F); return; }
	if ((B->Look -= Dt) <= 0) { B->Look = 1; if (!F->IsPlayerControlled() && !F->WasRecentlyRendered(1.f)) return; Dress(F, *B); B->bOn = true; }
	const float Cover = B->Soot + 7 * B->Web + 50 * B->Wet; if (!B->bOn || (B->Put >= 0 && FMath::Abs(B->Now - B->Put) < 0.004f && FMath::Abs(Cover - B->Cover) < 0.004f)) return; B->Put = B->Now; B->Cover = Cover; static const FName Blood(TEXT("BloodBlend")), Soot(TEXT("ScorchBlend")), Web(TEXT("WebBlend")), Wet(TEXT("WetBlend"));
	for (const FWear& X : B->W) if (UMaterialInstanceDynamic* M = X.M.Get()) { M->SetScalarParameterValue(Blood, B->Now); M->SetScalarParameterValue(Soot, B->Soot); M->SetScalarParameterValue(Web, B->Web); M->SetScalarParameterValue(Wet, B->Wet); }
}
