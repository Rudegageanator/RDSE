#include "DsSlime.h"
#include "DsCleanLib.h"
#include "DsFighter.h"
#include "DsSight.h"
#include "CanvasItem.h"
#include "Components/DecalComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"

static const float GSpan = 6000; static TWeakObjectPtr<ADsSlime> GSlime;

ADsSlime::ADsSlime() { PrimaryActorTick.bCanEverTick = true; RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); }

void ADsSlime::Here(ADsFighter* F)
{
	UWorld* W = F->GetWorld(); ADsSlime* S = GSlime.Get(); const FVector At = F->GetMesh()->DoesSocketExist(TEXT("core_head")) ? F->GetMesh()->GetSocketLocation(TEXT("core_head")) : F->GetActorLocation();
	if (!S || S->GetWorld() != W)
	{
		const bool bPh = F->Chr == TEXT("c5001"); if (!bPh) return;
		S = W->SpawnActor<ADsSlime>(); GSlime = S; const FVector Mid(At.X, At.Y, F->GetActorLocation().Z); S->SetActorLocation(Mid);
		S->Map = UKismetRenderingLibrary::CreateRenderTarget2D(S, 1024, 1024, RTF_R16f, FLinearColor::Black); S->Puff = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Ds/fxp/T_smoke_whispy04_6x6_pfx.T_smoke_whispy04_6x6_pfx")); S->Blob = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Ds/fxp/T_default_pfx.T_default_pfx"));
		UMaterialInterface* M = DsCleanLib::Own(TEXT("/Game/Ds/fxp/M_slime.M_slime")); if (!M || !S->Map) { UE_LOG(LogTemp, Warning, TEXT("Ds: no slime layer")); return; }
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, S); D->SetTextureParameterValue(TEXT("Map"), S->Map); D->SetVectorParameterValue(TEXT("Mid"), FLinearColor(Mid.X, Mid.Y, 0, GSpan));
		S->Layer = NewObject<UDecalComponent>(S); S->Layer->SetupAttachment(S->RootComponent); S->Layer->SetDecalMaterial(D); S->Layer->DecalSize = FVector(400, GSpan / 2, GSpan / 2); S->Layer->RegisterComponent(); S->Layer->SetWorldLocationAndRotation(Mid, FRotator(-90, 0, 0)); S->Layer->SetFadeScreenSize(0);
		UE_LOG(LogTemp, Display, TEXT("Ds: slime floor at %s"), *Mid.ToCompactString());
	}

	const APlayerController* Pc = W->GetFirstPlayerController(); if (Pc && Pc->PlayerCameraManager && FVector::DistSquared(Pc->PlayerCameraManager->GetCameraLocation(), S->GetActorLocation()) > 12000.0 * 12000.0) { S->Who.Remove(F); return; }
	FWho& H = S->Who.FindOrAdd(F); const double Now = W->GetTimeSeconds(); const FVector2D P(At.X, At.Y); if (H.Seen <= 0) { H.Was = P; H.Seen = Now; } const float Dt = float(Now - H.Seen); H.Seen = Now; const bool bBig = F->Chr == TEXT("c5001");

	H.Debt += Dt * (bBig ? 15 : 2); while (H.Debt >= 1) { H.Debt -= 1; FVector2D O(0, 0); if (bBig) { const float A = FMath::FRand() * UE_TWO_PI, R = 385 * FMath::Sqrt(FMath::FRand()); O = FVector2D(FMath::Cos(A), FMath::Sin(A)) * R; } S->Dabs.Add({ bBig ? P + O : O, Now, bBig ? 4.f : 2.f, bBig, !bBig, FMath::FRandRange(0.f, 0.57f), F }); }
	if (!bBig) { H.Way += FVector2D::Distance(P, H.Was) * 0.08f; H.Was = P; while (H.Way >= 1) { H.Way -= 1; S->Dabs.Add({ P + FVector2D(FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(-120.f, 120.f)), Now, 3, false, false, FMath::FRandRange(0.f, 0.38f), nullptr }); } }
}

void ADsSlime::Tick(float Dt)
{
	Super::Tick(Dt); const double Now = GetWorld()->GetTimeSeconds(); if (!Map || Now - Painted < 1 / 30.0) return; Painted = Now; Dabs.RemoveAllSwap([Now](const FDab& D) { return Now - D.Born >= D.Life || (D.bLocal && !D.Of.IsValid()); }); if (Dabs.IsEmpty()) { if (!bClean) UKismetRenderingLibrary::ClearRenderTarget2D(this, Map); bClean = true; return; }

	if (const APlayerController* Pc = GetWorld()->GetFirstPlayerController(); Pc && Pc->PlayerCameraManager)
	{
		const FVector Off = Pc->PlayerCameraManager->GetCameraLocation() - GetActorLocation(); bool bOn = FMath::Max(FMath::Abs(Off.X), FMath::Abs(Off.Y)) < GSpan / 2 + 800 && FMath::Abs(Off.Z) < 1500;

		if (!bOn && Now - Looked > 0.3)
		{
			Looked = Now; bClear = false; const FVector Eye = Pc->PlayerCameraManager->GetCameraLocation(); FCollisionQueryParams Q(NAME_None, false); for (const auto& Fi : ADsFighter::All()) if (Fi.IsValid()) Q.AddIgnoredActor(Fi.Get());
			for (auto It = Who.CreateConstIterator(); It && !bClear; ++It) if (const ADsFighter* A = Cast<ADsFighter>(It.Key().Get())) if (const FVector P = A->GetActorLocation(); Ds::InView(GetWorld(), P, 300)) for (const double Z : { 70.0, -60.0 }) if (!GetWorld()->LineTraceTestByChannel(Eye, P + FVector(0, 0, Z), ECC_Visibility, Q)) { bClear = true; break; }
		}
		bOn = bOn || bClear;
		if (!bOn) return;
	}
	bClean = false;

	static const float T[] = { 0, .05f, .1f, .2f, .3f, .4f, .5f, .6f, .7f, .8f, .9f, .95f, 1 }, Left[] = { 105, 147, 202, 263, 307, 341, 350, 339, 312, 257, 177, 138, 117 }, With[] = { 206, 243, 277, 331, 370, 393, 400, 391, 366, 324, 267, 233, 214 }, Big[] = { 104, 161, 211, 295, 354, 389, 400, 387, 350, 289, 205, 153, 125 };
	UKismetRenderingLibrary::ClearRenderTarget2D(this, Map, FLinearColor::Black); UCanvas* C = nullptr; FVector2D Sz; FDrawToRenderTargetContext Ctx; UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(this, Map, C, Sz, Ctx); const FVector2D Mid(GetActorLocation());

	TArray<FCanvasUVTri> Of[2]; auto Put = [&Of](int32 L, const FVector2D& P, double W, const FVector2D& Uv, double S, const FLinearColor& Co)
	{
		const FVector2D Pc(P.X + W, P.Y + W), Uc(Uv.X + S, Uv.Y + S); FCanvasUVTri Q; Q.V0_Color = Q.V1_Color = Q.V2_Color = Co; Q.V0_Pos = P; Q.V0_UV = Uv;
		Q.V1_Pos = FVector2D(Pc.X, P.Y); Q.V1_UV = FVector2D(Uc.X, Uv.Y); Q.V2_Pos = Pc; Q.V2_UV = Uc; Of[L].Add(Q); Q.V1_Pos = Pc; Q.V1_UV = Uc; Q.V2_Pos = FVector2D(P.X, Pc.Y); Q.V2_UV = FVector2D(Uv.X, Uc.Y); Of[L].Add(Q);
	};
	for (const FDab& D : Dabs)
	{
		const float U = float((Now - D.Born) / D.Life); int32 k = 0; while (k + 2 < 13 && T[k + 1] < U) ++k; const float* L = D.bBig ? Big : D.bLocal ? With : Left; const float W = FMath::Lerp(L[k], L[k + 1], (U - T[k]) / (T[k + 1] - T[k])) / GSpan * Sz.X; FVector2D P = D.P; if (D.bLocal) P += FVector2D(D.Of->GetActorLocation()); P = ((P - Mid) / GSpan + 0.5) * Sz.X - FVector2D(W, W) * 0.5;
		if (P.X > Sz.X || P.Y > Sz.Y || P.X + W < 0 || P.Y + W < 0) continue;
		if (D.bBig) Put(0, P, W, FVector2D::ZeroVector, 1, FLinearColor::White); else { const int32 F = int32(D.Frame * 36 + float(Now - D.Born) * (D.bLocal ? 18 : 12)) % 36; Put(1, P, W, FVector2D(F % 6, F / 6) / 6, 1 / 6.0, FLinearColor(10, 10, 10, 1)); }
	}
	for (int32 L = 0; L < 2; ++L) if (UTexture2D* Pic = L ? Puff.Get() : Blob.Get(); C && Pic && Pic->GetResource() && Of[L].Num())
	{
		FCanvasTriangleItem It(FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector, Pic->GetResource()); It.TriangleList = MoveTemp(Of[L]); It.BlendMode = SE_BLEND_Translucent; C->DrawItem(It);
	}
	UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this, Ctx);
}
