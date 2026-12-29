#include "DsPrint.h"
#include "DsFighter.h"
#include "DsGive.h"
#include "DsData.h"
#include "DsCleanLib.h"
#include "Components/DecalComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/StrongObjectPtr.h"
#include "Engine/World.h"
#include "Engine/Texture.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarPrints(TEXT("ds.Footprints"), 1, TEXT("footprints"));

struct FDsFoot { float Wet = 0; bool bBlood = false; double At = -100, Last = -100; };
struct FDsPrintMark { TWeakObjectPtr<UDecalComponent> C; FLinearColor Col; double Born = 0; float A = 1; bool bSoft = false; };
static TMap<TWeakObjectPtr<ADsFighter>, TStaticArray<FDsFoot, 2>> GFeet; static TArray<FDsPrintMark> GPrints; static double GPrintNext = 0;

struct FDsSole { const TCHAR* Soft[2]; const TCHAR* Wet[2]; const TCHAR* Blood[2]; float SoftSize, HardSize; int32 Way; };

static const FDsSole* DsSoleOf(const ADsFighter* F)
{
	static const FDsSole Boot = { { TEXT("8010_fluted01"), TEXT("8010_fluted01_right") }, { TEXT("0000_main_wet_l"), TEXT("0000_main_wet_r") }, { TEXT("0000_main_blood_l"), TEXT("0000_main_blood_r") }, 0.45f, 0.4f, 0 };
	static const FDsSole Bare = { { TEXT("0000_main_barefoot_l"), TEXT("0000_main_barefoot_r") }, { TEXT("0000_main_wet_barefoot_l"), TEXT("0000_main_wet_barefoot_r") }, { TEXT("0000_main_blood_barefoot_l"), TEXT("0000_main_blood_barefoot_r") }, 0.4f, 0.4f, 0 };
	static const FDsSole Giant = { { TEXT("0000_main_barefoot_l"), TEXT("0000_main_barefoot_r") }, { TEXT("0000_main_wet_barefoot_l"), TEXT("0000_main_wet_barefoot_r") }, { TEXT("0000_main_blood_barefoot_l"), TEXT("0000_main_blood_barefoot_r") }, 0.65f, 0.65f, 0 };
	static const FDsSole Bones = { { TEXT("skeleton_barefoot_l"), TEXT("skeleton_barefoot_r") }, { TEXT("skeleton_wet_barefoot_l"), TEXT("skeleton_wet_barefoot_r") }, { TEXT("skeleton_blood_barefoot_l"), TEXT("skeleton_blood_barefoot_r") }, 0.4f, 0.4f, 0 };
	static const FDsSole Silver = { { TEXT("skeleton_barefoot_l"), TEXT("skeleton_barefoot_r") }, { TEXT("skeleton_wet_barefoot_l"), TEXT("skeleton_wet_barefoot_r") }, { TEXT("skeleton_blood_barefoot_l"), TEXT("skeleton_blood_barefoot_r") }, 0.4f, 0.4f, 2 };
	static const FDsSole Van = { { TEXT("vanguard_barefoot_l"), TEXT("vanguard_barefoot_r") }, { TEXT("vanguard_wet_barefoot_l"), TEXT("vanguard_wet_barefoot_r") }, { TEXT("vanguard_blood_barefoot_l"), TEXT("vanguard_blood_barefoot_r") }, 1.8f, 1.8f, 1 };
	static const FDsSole Judge = { { TEXT("vanguard_barefoot_l"), TEXT("adjudicator_barefoot_r") }, { TEXT("adjudicator_wet_barefoot_l"), TEXT("adjudicator_wet_barefoot_r") }, { TEXT("adjudicator_blood_barefoot_l"), TEXT("adjudicator_blood_barefoot_r") }, 1.8f, 1.8f, 1 };
	const FString& C = F->Chr; if (C == TEXT("knight")) { const int32 L = F->IsPlayerControlled() ? Ds::Save.Arm[3] : -1; return L == 0 || L == 401500 ? &Bare : &Boot; }
	if (C == TEXT("c2010") || C == TEXT("c2020") || C == TEXT("c2080")) return &Boot; if (C == TEXT("c2000") || C == TEXT("c2100") || C == TEXT("c2110")) return &Bare; if (C == TEXT("c2101")) return &Giant;
	if (C == TEXT("c4020") || C == TEXT("c4022")) return &Bones; if (C == TEXT("c4021")) return &Silver; if (C == TEXT("c1030")) return &Van; if (C == TEXT("c5040")) return &Judge; return nullptr;
}

static void DsPrintPut(ADsFighter* F, const FString& Kind, int32 Side, float Size, int32 Way, const FHitResult& H, float A, bool bSoft)
{
	static TMap<FString, TStrongObjectPtr<UMaterialInterface>> Had; UMaterialInterface* M = nullptr; if (const auto* X = Had.Find(Kind)) M = X->Get(); if (!M) { M = DsCleanLib::Surface(FString::Printf(TEXT("/Game/Ds/dcl/MI_dcl_ft_%s.MI_dcl_ft_%s"), *Kind, *Kind)); if (!M) return; UMaterialInstanceDynamic* Mi = UMaterialInstanceDynamic::Create(M, GetTransientPackage()); Mi->SetVectorParameterValue(TEXT("Ang"), FLinearColor(0, 0, 0, 0)); M = Mi; Had.Add(Kind, TStrongObjectPtr<UMaterialInterface>(M)); }
	{ TArray<UTexture*> Tx; M->GetUsedTextures(Tx); for (UTexture* T : Tx) if (T && T->IsStreamable()) T->SetForceMipLevelsToBeResident(20.f); }
	const double R = Side; FVector X, Y, P;
	if (Way == 0) { const double S = Side ? -1 : 1; X = FVector(0.9848, 0.1736 * S, 0); Y = FVector(0.1736 * S, -0.9848, 0); P = FVector(S, 8, 20); }
	else if (Way == 1 && !Side) { X = FVector(0.7982, -0.6024, 0); Y = FVector(-0.6024, -0.7982, 0); P = FVector(46.94, -14.5, 20); }
	else if (Way == 1) { X = FVector(-0.7948, -0.6069, 0); Y = FVector(-0.6069, 0.7948, 0); P = FVector(25.64, 3.67, 20); }
	else { X = FVector(-1, 0, 0); Y = FVector(0, 1, 0); P = FVector(Side ? 11 : -11, -18, 20); }
	P.Z -= Size * 50;
	const FVector N = H.ImpactNormal.GetSafeNormal(), Fw = FVector::VectorPlaneProject(F->GetActorForwardVector(), N).GetSafeNormal(); const FQuat Q = FRotationMatrix::MakeFromZY(N, Fw).ToQuat();
	const FVector Z = Q.RotateVector(FVector::UpVector), Yw = Q.RotateVector(Y); static TWeakObjectPtr<AActor> Holder; if (!Holder.IsValid() || Holder->GetWorld() != F->GetWorld()) Holder = F->GetWorld()->SpawnActor<AActor>(); if (!Holder.IsValid()) return; UDecalComponent* C = NewObject<UDecalComponent>(Holder.Get()); if (!C) return; C->SetDecalMaterial(M); C->DecalSize = FVector(Size * 50 * 4 / 3, Size * 50, Size * 50); C->SortOrder = 890; const float K = FMath::RoundToFloat(Size * 100) * 128; const FLinearColor Col(K, K, K, A);
	C->SetWorldLocationAndRotation(H.ImpactPoint + Q.RotateVector(P), FRotationMatrix::MakeFromXY(Z, Yw).Rotator()); C->SetDecalColor(Col); C->RegisterComponentWithWorld(F->GetWorld()); (void)R; (void)X;
#if !UE_BUILD_SHIPPING
	{ FString Tx; TArray<FMaterialParameterInfo> In; TArray<FGuid> Id; M->GetAllTextureParameterInfo(In, Id); for (const auto& Q1 : In) { UTexture* T1 = nullptr; M->GetTextureParameterValue(Q1, T1); Tx += Q1.Name.ToString() + TEXT("=") + GetNameSafe(T1) + (T1 ? FString::Printf(TEXT("(%.0fx%.0f) "), T1->GetSurfaceWidth(), T1->GetSurfaceHeight()) : FString(TEXT(" "))); }
	UE_LOG(LogTemp, Display, TEXT("Ds: print %s of %s at %s, size %.2f, strength %.2f, master %s, render %d reg %d, box %s, turn %s, %s"), *Kind, *F->Chr, *C->GetComponentLocation().ToCompactString(), Size, A, *GetNameSafe(M->GetMaterial()), C->DecalSize.X > 0 && C->IsVisible(), C->IsRegistered(), *C->DecalSize.ToCompactString(), *C->GetComponentRotation().ToCompactString(), *Tx); }
#endif
	GPrints.Add({ C, Col, F->GetWorld()->GetTimeSeconds(), A, bSoft }); while (GPrints.Num() > 120) { if (UDecalComponent* O = GPrints[0].C.Get()) O->DestroyComponent(); GPrints.RemoveAt(0); }
}

bool DsPrint::Step(ADsFighter* F, FName Bone, const FHitResult& H, const FString& G)
{
	if (!F || !CVarPrints.GetValueOnGameThread() || DsGive::Form(F) > 0) return false; const FDsSole* S = DsSoleOf(F); if (!S) return false; const FString B = Bone.ToString(); const int32 Side = B.StartsWith(TEXT("r_")) || B.Contains(TEXT("_r_")) ? 1 : 0;
	const double Now = F->GetWorld()->GetTimeSeconds(); FDsFoot& T = GFeet.FindOrAdd(F)[Side]; const bool bBlood = G.StartsWith(TEXT("blood")), bWet = bBlood || G.StartsWith(TEXT("water")) || G == TEXT("shining_water") || G.EndsWith(TEXT("swamp"));
	if (bWet) { T.Wet = FMath::Min(1.f, T.Wet + 2 * float(FMath::Min(Now - T.Last, 0.5))); T.At = Now; T.bBlood = bBlood; } T.Last = Now;
	const float Wet = FMath::Clamp(T.Wet - 0.1f * float(FMath::Max(0.0, Now - T.At - 5)), 0.f, 1.f); if (!bWet && Wet <= 0) T.Wet = 0;
	const bool bSoft = G == TEXT("earth") || G == TEXT("grass") || G == TEXT("gravel") || G == TEXT("snow") || G == TEXT("ice") || G == TEXT("sand") || G == TEXT("mud");
#if !UE_BUILD_SHIPPING
	static TAutoConsoleVariable<int32> CvTry(TEXT("ds.FootTry"), 0, TEXT("1 soft ground, 2 wet feet, 3 bloody feet")); if (const int32 Tr = CvTry.GetValueOnGameThread()) { if (Tr == 1) { DsPrintPut(F, S->Soft[Side], Side, S->SoftSize, S->Way, H, 1, true); return false; } DsPrintPut(F, Tr == 3 ? S->Blood[Side] : S->Wet[Side], Side, S->HardSize, S->Way, H, 1, false); return true; }
#endif
	if (bSoft) DsPrintPut(F, S->Soft[Side], Side, S->SoftSize, S->Way, H, 1, true);
	else if (!bWet && Wet > 0.02f) DsPrintPut(F, T.bBlood ? S->Blood[Side] : S->Wet[Side], Side, S->HardSize, S->Way, H, Wet, false);
	return !bWet && Wet > 0.02f;
}

void DsPrint::Tick(UWorld* W)
{
	if (!W || !GPrints.Num()) return; const double Now = W->GetTimeSeconds(); if (Now < GPrintNext && GPrintNext - Now < 1) return; GPrintNext = Now + 0.1;
	for (int32 i = GPrints.Num() - 1; i >= 0; --i)
	{
		FDsPrintMark& M = GPrints[i]; UDecalComponent* C = M.C.Get(); const float T = float(Now - M.Born), A = M.bSoft ? FMath::Clamp((15 - T) / 5, 0.f, 1.f) : M.A - T / 10; if (!C || A <= 0 || T < -1) { if (C) C->DestroyComponent(); GPrints.RemoveAt(i); continue; }
		if (FMath::Abs(M.Col.A - A) > 0.01f) { M.Col.A = A; C->SetDecalColor(M.Col); }
	}
	for (auto It = GFeet.CreateIterator(); It; ++It) if (!It.Key().IsValid()) It.RemoveCurrent();
}

void DsPrint::Clear() { for (const FDsPrintMark& M : GPrints) if (UDecalComponent* C = M.C.Get()) C->DestroyComponent(); GPrints.Reset(); GFeet.Reset(); }
