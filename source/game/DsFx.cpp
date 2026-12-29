#include "DsFx.h"
#include "DsEcho.h"
#include "DsField.h"
#include "DsLook.h"
#include "EngineUtils.h"
#include "DsData.h"
#include "DsPlayer.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

UDsQuad::UDsQuad() { PrimaryComponentTick.bCanEverTick = true; SetCollisionEnabled(ECollisionEnabled::NoCollision); CastShadow = false; SetCanEverAffectNavigation(false); SetGenerateOverlapEvents(false); }

UDsQuad* UDsQuad::Make(AActor* On, const TCHAR* Tex, int32 Cols, int32 Rows, float Fps, float Cell, const FLinearColor& Col, float W, float H, const FVector& At, const FRotator& Rot, bool bFaceCamera, bool bAdd)
{
	UDsQuad* Q = NewObject<UDsQuad>(On); Q->SetupAttachment(On->GetRootComponent()); Q->RegisterComponent(); Q->bFace = bFaceCamera; Q->Base = Col;
	Q->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"))); Q->SetRelativeLocationAndRotation(At, Rot); Q->SetRelativeScale3D(FVector(W / 100, H / 100, 1));
	UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, bAdd ? TEXT("/Game/Ds/fx/M_fx_add.M_fx_add") : TEXT("/Game/Ds/fx/M_fx_alpha.M_fx_alpha")); UTexture2D* T = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Ds/fx/T_fx_%s.T_fx_%s"), Tex, Tex));
	if (!M || !T) { UE_LOG(LogTemp, Warning, TEXT("Ds: effect picture %s is missing"), Tex); Q->SetVisibility(false); return Q; }
	Q->Mat = UMaterialInstanceDynamic::Create(M, Q); Q->Mat->SetTextureParameterValue(TEXT("Tex"), T); Q->Mat->SetVectorParameterValue(TEXT("Grid"), FLinearColor(Cols, Rows, Fps, Fps > 0 ? FMath::Frac(Cell) : Cell)); Q->Mat->SetVectorParameterValue(TEXT("Col"), Col); Q->SetMaterial(0, Q->Mat);
	return Q;
}

void UDsQuad::Tint(const FLinearColor& C) { if (Mat) Mat->SetVectorParameterValue(TEXT("Col"), C); }

void UDsQuad::TickComponent(float Dt, ELevelTick T, FActorComponentTickFunction* F)
{
	Super::TickComponent(Dt, T, F); Life += Dt; Roll += Spin * Dt;
	const bool bSeen = Life < 0.5f || WasRecentlyRendered(0.3f); PrimaryComponentTick.TickInterval = bSeen ? 0.f : 0.1f; if (!bSeen && !(Pulse > 0 || K < 1)) return;
	if (bFace) if (const APlayerController* PC = GetWorld()->GetFirstPlayerController()) if (PC->PlayerCameraManager)
	{

		const FRotationMatrix R(PC->PlayerCameraManager->GetCameraRotation()); const FVector Z = -R.GetUnitAxis(EAxis::X); const FVector X = R.GetUnitAxis(EAxis::Y).RotateAngleAxis(Roll, Z); SetWorldRotation(FRotationMatrix::MakeFromXZ(X, Z).Rotator());
	}
	if (Pulse > 0 || K < 1) { FLinearColor C = Base; const float S = K * (1 - Pulse * (0.5f + 0.5f * FMath::Sin(Life * Rate))); C.A *= S; Tint(C); }
}

ADsMessage::ADsMessage() { PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.TickInterval = 0.5f; RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); }

FString ADsMessage::Words(int32 Id)
{
	if (Id >= 100000000) return DsEcho::Words(Id);
	static TMap<int32, FString> All;
	if (!All.Num())
	{
		TArray<FString> L; FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/messages.txt")));
		for (const FString& S : L) { FString A, B; if (S.Split(TEXT("="), &A, &B)) All.Add(FCString::Atoi(*A), B.Replace(TEXT("\\n"), TEXT("\n"))); }
	}
	const FString* F = All.Find(Id); return F ? *F : FString();
}

void ADsMessage::Init(int32 InId)
{
	Id = InId; FHitResult H; FCollisionQueryParams Q; Q.AddIgnoredActor(this); const FVector A = GetActorLocation();
	if (GetWorld()->LineTraceSingleByChannel(H, A + FVector(0, 0, 120), A - FVector(0, 0, 250), ECC_Visibility, Q)) { SetActorLocation(H.ImpactPoint + H.ImpactNormal * 2); SetActorRotation(FRotationMatrix::MakeFromZX(H.ImpactNormal, GetActorForwardVector()).Rotator()); }
	FRandomStream R(Id); const int32 Lines = 3;
	for (int32 J = 0; J < Lines; ++J)
	{
		const int32 N = 5 + R.RandRange(0, 3);
		for (int32 I = 0; I < N; ++I)
		{
			const FVector At((J - (Lines - 1) * 0.5f) * -24, (I - (N - 1) * 0.5f) * 17 + R.FRandRange(-2.f, 2.f), 0.5f);
			UDsQuad* G = UDsQuad::Make(this, TEXT("glyphs"), 5, 5, 0, R.RandRange(0, 24), FLinearColor(6.f, 1.5f, 0.35f, 0.9f), 23, 23, At, FRotator(0, 90 + R.FRandRange(-6.f, 6.f), 0), false); G->Pulse = 0.35f; G->Rate = 1.3f + R.FRandRange(0.f, 0.5f);
		}
	}
}

void ADsMessage::Tick(float Dt)
{
	Super::Tick(Dt); const APlayerController* PC = GetWorld()->GetFirstPlayerController(); if (!PC || !PC->PlayerCameraManager) return; const bool bNear = FVector::Dist(PC->PlayerCameraManager->GetCameraLocation(), GetActorLocation()) < 7500;
	if (bNear && !Fx) Fx = ADsField::Play(this, TEXT("bloodwords01"), GetActorLocation() + FVector(0, 0, 6), GetActorRotation()); else if (!bNear) ADsField::End(this, Fx);
}

ADsFog::ADsFog()
{
	PrimaryActorTick.bCanEverTick = true; RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box")); Box->SetupAttachment(RootComponent); Box->SetCollisionProfileName(TEXT("BlockAll")); Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);

}

void ADsFog::Init(float W, float H, bool InStay)
{

	bStay = InStay; Wide = W; Tall = H; Box->SetBoxExtent(FVector(15, W / 2, H / 2)); Box->SetRelativeLocation(FVector(0, 0, H / 2));
}

void ADsFog::Light()
{
	ADsField* F = nullptr; for (TActorIterator<ADsField> I(GetWorld()); I; ++I) F = *I; if (!F) return; Field = F; bLooked = true;
	const int32 G = F->Gate(GetActorLocation(), Wide); if (G < 0) { UE_LOG(LogTemp, Warning, TEXT("Ds: no original fog door near %s"), *GetActorLocation().ToString()); return; }
	const ADsField::FGate& D = F->Gates[G]; const FVector Was = GetActorLocation(); SetActorLocationAndRotation(D.At, D.Front.Rotation()); Box->SetBoxExtent(FVector(15, FMath::Max(Wide, D.W) / 2, FMath::Max(Tall, D.H) / 2)); Box->SetRelativeLocation(FVector(0, 0, FMath::Max(Tall, D.H) / 2)); Wide = FMath::Max(Wide, D.W);
	Door = F->Open(G); F->Show(Door, bSeen); LitAt = GetWorld()->GetTimeSeconds();

	ADsLook* Lo = ADsLook::Get(GetWorld()); const float Fg = Lo ? Lo->PartFog(D.At) : 0; const TArray<ADsLook::FPart>& Tab = ADsLook::Parts(D.Range); const bool bParts = Fg > 0 && Tab.Num() > 0; Bright = D.Cd * ADsLook::Scale; Share.Reset();
	for (int32 k = 0; k < (bParts ? Tab.Num() : 1); ++k)
	{
		UPointLightComponent* C = NewObject<UPointLightComponent>(this); C->SetMobility(EComponentMobility::Movable); C->SetupAttachment(RootComponent); if (bParts) { C->bUseInverseSquaredFalloff = false; C->LightFalloffExponent = Tab[k].E; } C->RegisterComponent(); C->SetRelativeLocation(FVector(0, 0, D.LampZ)); if (!bParts) C->SetIntensityUnits(ELightUnits::Candelas);
		C->SetLightColor(FLinearColor(D.Col), true); C->SetAttenuationRadius(D.Range * (bParts ? Tab[k].R : 1.f)); C->SetCastShadows(false); if (bParts) C->SetVolumetricScatteringIntensity(Fg * Tab[k].F); Lamp.Add(C); Share.Add(bParts ? Tab[k].W : 1.f); if (bParts && !k) Lo->Also(C, 1 / FMath::Max(1e-6f, Tab[0].W), D.Range, 1, Bright * Tab[0].W, TEXT("fog_door"));
	}
	Shine(bSeen ? 1 : 0);
	UE_LOG(LogTemp, Display, TEXT("Ds: fog door %s, %.0f x %.0f cm, %.0f cm from where it was"), *D.Name, D.W, D.H, FVector::Dist(Was, D.At));
}

void ADsFog::Shine(float Much) { for (int32 k = 0; k < Lamp.Num(); ++k) if (Lamp[k]) Lamp[k]->SetIntensity(Bright * Share[k] * Much); }

void ADsFog::Enter(ADsPlayer* P)
{
	if (T >= 0 || bGone || !P) return; const FVector D = GetActorForwardVector(), L = P->GetActorLocation() - GetActorLocation(); const float S = (L | D) > 0 ? -1.f : 1.f; const FVector Y = GetActorRightVector();
	Who = P; T = 0; From = P->GetActorLocation(); const float Side = FMath::Clamp((float)(L | Y), -Wide / 2 + 60, Wide / 2 - 60); To = GetActorLocation() + D * S * 130 + Y * Side; To.Z = From.Z; P->bHeld = true; P->SetActorRotation(FRotator(0, (D * S).Rotation().Yaw, 0)); if (P->HasClip(7410)) P->Play(7410, 0.15f); else P->Play(200, 0.15f, true, 0.8f);
	Box->IgnoreActorWhenMoving(P, true); P->GetCapsuleComponent()->IgnoreActorWhenMoving(this, true); Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore); if (Field.IsValid()) Field->Walk(Door, true);
}

void ADsFog::Tick(float Dt)
{
	Super::Tick(Dt);
	if (T >= 0)
	{
		ADsPlayer* P = Who.Get(); T += Dt / 1.8f;
		if (P && !P->bDead) { FVector At = FMath::Lerp(From, To, FMath::Min(1.f, T)); At.Z = P->GetActorLocation().Z; P->SetActorLocation(At, false); }
		if (T >= 1) { T = -1; bPassed = true; Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Block); if (Field.IsValid()) Field->Walk(Door, false); if (P) { P->bHeld = false; P->GetCapsuleComponent()->IgnoreActorWhenMoving(this, false); Box->IgnoreActorWhenMoving(P, false); } if (!bStay) Vanish(); }
	}
	if (!bLooked) Light();
	if (Dim > 0) { Dim = FMath::Max(0.f, Dim - Dt / 1.5f); Shine(Dim); }
	if (bGone) { if (K == 1 && Field.IsValid()) Field->Stop(Door); K -= Dt / 1.5f; Box->SetCollisionEnabled(ECollisionEnabled::NoCollision); Shine(FMath::Max(0.f, K)); if (K <= -0.2f) Destroy(); }
}

void ADsFog::Set(bool bShow, bool bBlock)
{
	Box->SetCollisionEnabled(bBlock ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);

	const bool bDie = !bShow && bSeen && Field.IsValid() && Door >= 0 && GetWorld()->GetTimeSeconds() - LitAt > 3.0; bSeen = bShow;
	if (bShow) bThins = false; else if (bThins) return;
	if (bDie) { Field->Stop(Door); Dim = 1; bThins = true; return; }
	Dim = -1; if (Field.IsValid()) { if (bShow) Field->Again(Door); Field->Show(Door, bShow); } Shine(bShow ? 1 : 0);
}
