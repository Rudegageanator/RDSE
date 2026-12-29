#include "DsWall.h"
#include "DsField.h"
#include "DsFighter.h"
#include "DsPlayer.h"
#include "DsData.h"
#include "DsFx.h"
#include "DsSound.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

ADsSpark::ADsSpark()
{
	PrimaryActorTick.bCanEverTick = true; RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Lamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("Lamp")); Lamp->SetupAttachment(RootComponent); Lamp->SetMobility(EComponentMobility::Movable); Lamp->SetIntensityUnits(ELightUnits::Candelas); Lamp->SetLightColor(FLinearColor(1, 0.5f, 0.2f), true); Lamp->SetAttenuationRadius(260); Lamp->SetCastShadows(false); Lamp->SetIntensity(0);
}

void ADsSpark::Add(uint8 Kind, const FVector& P, const FVector& V, float Max, float W, const FLinearColor& C)
{

	const bool bMist = Kind == 2; UDsQuad* Q = UDsQuad::Make(this, bMist ? TEXT("sp_mist") : Kind == 1 ? TEXT("sp_flash") : TEXT("l5_dot"), bMist ? 2 : 1, bMist ? 2 : 1, 0, bMist ? FMath::RandRange(0, 3) : 0, FLinearColor(0, 0, 0, 0), W, W, P, FRotator::ZeroRotator, Kind != 0, !bMist); Q->SetCastShadow(false); Keep.Add(Q);
	if (!bMist && Q->Mat) if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ds/fx/M_fx_flat.M_fx_flat"))) { UTexture* T = nullptr; Q->Mat->GetTextureParameterValue(FName(TEXT("Tex")), T); Q->Mat = UMaterialInstanceDynamic::Create(M, Q); Q->Mat->SetTextureParameterValue(TEXT("Tex"), T); Q->Mat->SetVectorParameterValue(TEXT("Grid"), FLinearColor(1, 1, 0, 0)); Q->SetMaterial(0, Q->Mat); }
	Q->Roll = FMath::FRandRange(0.f, 360.f); Bits.Add({ Q, P, V, 0, Max, W, Kind, C });
}

void ADsSpark::Warm(UWorld* W)
{

	for (const TCHAR* N : { TEXT("T_fx_sp_mist"), TEXT("T_fx_sp_flash"), TEXT("T_fx_l5_dot"), TEXT("M_fx_flat"), TEXT("M_fx_alpha"), TEXT("M_fx_add") }) if (UObject* O = LoadObject<UObject>(nullptr, *FString::Printf(TEXT("/Game/Ds/fx/%s.%s"), N, N))) O->AddToRoot();
}

void ADsSpark::At(UWorld* W, const FVector& P, const FVector& Off, const FVector& Along, const FString& On, bool bFull)
{
	const APlayerController* PC = W->GetFirstPlayerController(); if (PC && PC->PlayerCameraManager && FVector::Dist(PC->PlayerCameraManager->GetCameraLocation(), P) > 4000) return;
	ADsSpark* S = W->SpawnActor<ADsSpark>(P + Off * 1.5, FRotator::ZeroRotator); if (!S) return; auto R = [](float A, float B) { return FMath::FRandRange(A, B); }; const bool bWood = On == TEXT("wood");

	const FLinearColor Hot(0.965f * 16, 0.37f * 16, 0.127f * 16, 1); const int32 N = bWood ? 0 : bFull ? 25 : 5, M = bWood ? 0 : bFull ? FMath::RandRange(20, 30) : 6;
	for (int32 I = 0; I < N; ++I) S->Add(0, FVector::ZeroVector, (Off + FMath::VRand() * 1.1).GetSafeNormal() * R(150, 620), R(0.05f, 0.25f), R(0.5f, 1.3f), Hot);
	for (int32 I = 0; I < M; ++I) S->Add(0, FVector::ZeroVector, (Along * 1.3 + Off * 0.55 + FMath::VRand() * 0.55).GetSafeNormal() * R(250, 900), R(0.2f, 0.45f), R(0.5f, 1.3f), Hot);
	if (bFull && !bWood) S->Add(1, Off * 2, FVector::ZeroVector, 0.1f, R(22, 34), FLinearColor(7, 5.2f, 3.6f, 1));
	if (bFull || FMath::FRand() < 0.3f) for (int32 I = 0, K = bFull ? 5 : 1; I < K; ++I) S->Add(2, FMath::VRand() * 3, Off * R(15, 45) + FMath::VRand() * 14, R(0.5f, 1.3f), R(16, 34), bWood ? FLinearColor(0.10f, 0.07f, 0.045f, 0.35f) : FLinearColor(0.10f, 0.095f, 0.085f, 0.35f));
	S->Bright = bWood ? 0 : bFull ? 3.f : 1.2f; S->Tick(0);
}

void ADsSpark::Tick(float Dt)
{
	Super::Tick(Dt); Age += Dt; Lamp->SetIntensity(Bright * FMath::Max(0.f, 1 - Age / 0.22f)); FVector Eye = GetActorLocation() + FVector(0, 0, 100); if (const APlayerController* PC = GetWorld()->GetFirstPlayerController()) if (PC->PlayerCameraManager) Eye = PC->PlayerCameraManager->GetCameraLocation();
	for (int32 I = Bits.Num() - 1; I >= 0; --I)
	{
		FBit& B = Bits[I]; B.T += Dt; if (B.T >= B.Max) { Keep.Remove(B.Q); B.Q->DestroyComponent(); Bits.RemoveAtSwap(I); continue; } const float T = B.T / B.Max; FLinearColor C = B.C;
		if (B.Kind == 0)
		{
			B.V *= FMath::Exp(-4 * Dt); B.V.Z -= 660 * Dt; B.P += B.V * Dt; B.Q->SetRelativeLocation(B.P); const FVector X = B.V.GetSafeNormal(), Z = (Eye - B.Q->GetComponentLocation()).GetSafeNormal(); B.Q->SetWorldRotation(FRotationMatrix::MakeFromXZ(X, Z).Rotator()); B.Q->SetRelativeScale3D(FVector(FMath::Clamp(B.V.Size() * 0.028, 2.0, 18.0) / 100, B.W * 1.6f / 100, 1)); C.A = FMath::Min(1.f, (1 - T) * 1.6f); C.G *= 1 - 0.5f * T; C.B *= 1 - 0.7f * T;
		}
		else if (B.Kind == 1) C.A = (1 - T);
		else { B.V *= FMath::Exp(-3 * Dt); B.P += B.V * Dt; B.Q->SetRelativeLocation(B.P); const float S = B.W * (0.6f + 1.1f * T) / 100; B.Q->SetRelativeScale3D(FVector(S, S, 1)); C.A *= FMath::Min(1.f, T * 10) * FMath::Square(1 - T); }
		B.Q->Tint(C);
	}
	if (!Bits.Num() && Age > 0.25f) Destroy();
}

static FString DsMade(const FHitResult& H)
{
	const UPrimitiveComponent* C = H.GetComponent(); if (!C) return TEXT("stone"); int32 Sec = 0; const UMaterialInterface* M = H.FaceIndex >= 0 ? C->GetMaterialFromCollisionFaceIndex(H.FaceIndex, Sec) : nullptr; if (!M) M = C->GetMaterial(0);
	FString N = M ? M->GetName().ToLower() : FString(); if (const UStaticMeshComponent* S = Cast<UStaticMeshComponent>(C)) if (S->GetStaticMesh()) N += TEXT(" ") + S->GetStaticMesh()->GetName().ToLower();
	for (const TCHAR* K : { TEXT("iron"), TEXT("metal"), TEXT("steel"), TEXT("chain"), TEXT("bronze"), TEXT("gate_bar"), TEXT("portcullis") }) if (N.Contains(K)) return TEXT("metal");
	for (const TCHAR* K : { TEXT("wood"), TEXT("plank"), TEXT("barrel"), TEXT("crate"), TEXT("beam"), TEXT("timber"), TEXT("table"), TEXT("chair"), TEXT("palette"), TEXT("pallet"), TEXT("cart"), TEXT("tree") }) if (N.Contains(K)) return TEXT("wood");
	return TEXT("stone");
}

FString ADsFighter::WallSound(const FString& On) const { return On == TEXT("wood") ? TEXT("hit_wood_slash_light") : On == TEXT("metal") ? TEXT("hit_iron_slash_light") : TEXT("hit_stone_slash_light"); }

FString ADsPlayer::WallSound(const FString& On) const
{
	const FDsWep* W = bLeft ? Left() : Right(); const int32 Id = Cur % 10000 % 1000; const bool bHard = Id >= 300 && Id < 320, bStab = W && (W->Mot == 27 || W->Mot == 36); auto Own = [&On](const TCHAR* K) { return FString(K) + TEXT("_") + On; };
	if (W) switch (W->Mot)
	{
	case 20: return Own(Id >= 300 && Id < 320 ? TEXT("dagger_hit_env_pierce") : TEXT("dagger_hit_env_slash")); case 25: return Own(TEXT("sword_large_slash_hit")); case 26: case 28: return Own(TEXT("vls_slash_hit")); case 30: return Own(TEXT("axe_slash_hit"));
	case 33: return Own(W->Img.Contains(TEXT("club")) ? TEXT("club_slash_hit") : TEXT("hammer_slash_hit")); case 35: return Own(W->Img.Contains(TEXT("club")) ? TEXT("club_great_slash_hit") : TEXT("hammer_large_blunt_hit")); case 42: return On == TEXT("metal") ? TEXT("fist_hit_stone") : Own(TEXT("fist_hit"));
	}
	return FString(On == TEXT("metal") ? TEXT("hit_iron") : On == TEXT("wood") ? TEXT("hit_wood") : TEXT("hit_stone")) + (bStab ? TEXT("_stab") : bHard && On != TEXT("metal") ? TEXT("_slash_heavy") : TEXT("_slash_light"));
}

bool ADsPlayer::Bounces() const { const int32 Id = Cur % 10000; return Id >= 3000 && Id < 4000 && Id != 3200 && Id != 3201 && Id != 3400 && Cur / 10000 == Family() && !bTwo; }

bool ADsFighter::Walls(const TArray<FSeg>& Seg)
{

	const UStaticMeshComponent* Arm2 = bLeft ? LHand : RHand; if (!Arm2 || !Arm2->GetStaticMesh() || !Seg.Num() || !Mv || (Chr == TEXT("knight") && Cur / 10000 == 0)) return false;
	const FVector A = Seg[0].A, B = Seg[0].B, Me = Chest(); const double Len = FVector::Dist(A, B); if (Len < 15) return false; FCollisionQueryParams Q(NAME_None, true, this); Q.bReturnFaceIndex = true; for (const TWeakObjectPtr<ADsFighter>& P : Everyone) if (P.IsValid()) Q.AddIgnoredActor(P.Get());
	FHitResult H; bool bMet = GetWorld()->LineTraceSingleByChannel(H, Me, A, ECC_Visibility, Q); if (!bMet) bMet = GetWorld()->LineTraceSingleByChannel(H, A, B, ECC_Visibility, Q); if (!bMet || !H.GetActor() || Cast<APawn>(H.GetActor())) return false;
	const bool bFloor = H.ImpactNormal.Z > 0.6f; const double Deep = FVector::Dist(H.ImpactPoint, B), Now2 = GetWorld()->GetTimeSeconds(); if (Deep < (bFloor ? 3 : 6)) return false; const bool bNew = WallCur != Cur || WallWin != Window || Now2 - WallAt > 0.6; if (!bNew && Now2 - WallAt < 0.03) return false;
	FVector Along = Prev.Num() ? B - Prev[0].B : GetActorForwardVector(); Along = FVector::VectorPlaneProject(Along, H.ImpactNormal).GetSafeNormal(); const FString On = DsMade(H); const FString Gr = ADsField::Ground(GetWorld(), H); if (bNew) ADsField::Hit(this, Gr, Kind(), H.ImpactPoint, H.ImpactNormal); else if ((Gr.StartsWith(TEXT("stone")) || Gr == TEXT("metal")) && Kind().StartsWith(TEXT("Iron"))) ADsField::Play(this, TEXT("physmat_master_wpn_metal_xsm_directional"), H.ImpactPoint, FRotationMatrix::MakeFromYX(H.ImpactNormal, Along).Rotator());
	if (bNew) { UE_LOG(LogTemp, Display, TEXT("Ds: %s's weapon meets %s (%s), move %d%s"), *Chr, *On, *H.GetActor()->GetName(), Cur, Bounces() && !bFloor ? TEXT(", bounces") : TEXT("")); DsSound::Cue(this, WallSound(On), H.ImpactPoint); }
	WallAt = Now2; WallCur = Cur; WallWin = Window; if (bFloor || !Bounces()) return false;
	const int32 Fam = Cur / 10000 * 10000; if (!HasClip(Fam + 3200)) return false; Do(Fam + 3200, 0.05f); return true;
}
