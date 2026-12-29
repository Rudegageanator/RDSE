#include "DsScope.h"
#include "DsBind.h"
#include "DsData.h"
#include "DsPlayer.h"
#include "Camera/CameraTypes.h"
#include "CanvasItem.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace DsScope
{
	static bool bUp = false; static float Wide = 1; static bool bGone = false; static TWeakObjectPtr<ADsPlayer> Who;

	static void Leave(ADsPlayer* P, bool bOut)
	{
		if (Who.Get() != P) { Who = P; bGone = false; } if (!P || bGone == bOut) return; bGone = bOut;
		TInlineComponentArray<UPrimitiveComponent*> All(P); for (UPrimitiveComponent* C : All) C->SetOwnerNoSee(bOut);
	}

	void Hold(bool bOn) { if (bOn && !bUp) { Wide = 1; UE_LOG(LogTemp, Display, TEXT("Ds: looks through the telescope")); } bUp = bOn; }
	bool Up() { return bUp; }

	bool View(ADsPlayer* P, FMinimalViewInfo& V, float Dt)
	{
		const bool bOn = bUp && P && !P->bDead && !P->bMenu; Leave(P, bOn); if (!bOn) return false;
		if (const APlayerController* PC = ::Cast<APlayerController>(P->GetController()))
		{
			const bool bOut = DsBind::Down(PC, DsBind::EAct::ZoomOut), bIn = DsBind::Down(PC, DsBind::EAct::ZoomIn), bRolls = PC->WasInputKeyJustPressed(EKeys::MouseScrollDown) || PC->WasInputKeyJustPressed(EKeys::MouseScrollUp);
			const float Held = (PC->IsInputKeyDown(EKeys::Gamepad_DPad_Down) || (bOut && !bRolls) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::Gamepad_DPad_Up) || (bIn && !bRolls) ? 1.f : 0.f);
			const float Notch = !bRolls ? 0.f : (DsBind::Hit(PC, DsBind::EAct::ZoomOut) ? 1.f : 0.f) - (DsBind::Hit(PC, DsBind::EAct::ZoomIn) ? 1.f : 0.f);
			Wide = FMath::Clamp(Wide + Held * 3 * Dt + Notch * 0.2f, 0.f, 1.f);
		}
		const FRotator Look(V.Rotation.Pitch, V.Rotation.Yaw, 0); const UCapsuleComponent* Cap = P->GetCapsuleComponent();
		const FVector Mid = P->GetActorLocation() + FVector(0, 0, 153 - Cap->GetScaledCapsuleHalfHeight()), Eye = Mid + FRotationMatrix(FRotator(0, Look.Yaw, 0)).GetUnitAxis(EAxis::Y) * 26 - Look.Vector() * 60;
		FHitResult Hit; const FCollisionQueryParams Q(SCENE_QUERY_STAT(DsScope), false, P);
		V.Location = P->GetWorld()->SweepSingleByChannel(Hit, Mid, Eye, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(10), Q) ? Hit.Location : Eye;
		V.Rotation = Look; V.FOV = FMath::RadiansToDegrees(2 * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(FMath::Lerp(10.f, 25.f, Wide)) / 2) * V.AspectRatio));
		P->SetActorRotation(FRotator(0, Look.Yaw, 0));   return true;
	}

	void Draw(ADsPlayer* P, UCanvas* C)
	{
		if (!bUp || !P || !C || P->bDead || P->bMenu) return;
		UDsFiles* F = UDsFiles::Get(P); UTexture2D* T = F ? F->UiTex(TEXT("hud_telescopeoverlay")) : nullptr; if (!T || !T->GetResource()) return;
		const float W = C->SizeX, H = C->SizeY, M = FMath::Min(W, H * 16.f / 9.f), N = M * 9.f / 16.f, L = (W - M) / 2, A = (H - N) / 2;
		auto Dark = [C](float X, float Y, float Tw, float Th) { if (Tw < 0.5f || Th < 0.5f) return; FCanvasTileItem I(FVector2D(X, Y), FVector2D(Tw, Th), FLinearColor::Black); I.BlendMode = SE_BLEND_Opaque; C->DrawItem(I); };
		Dark(0, 0, L, H); Dark(L + M, 0, W - L - M, H); Dark(0, 0, W, A); Dark(0, A + N, W, H - A - N);
		FCanvasTileItem I(FVector2D(L, A), T->GetResource(), FVector2D(M, N), FLinearColor::White); I.BlendMode = SE_BLEND_Translucent; C->DrawItem(I);
	}
}
