#pragma once
#include "CoreMinimal.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace Ds
{

	inline bool InView(const UWorld* W, const FVector& C, double R)
	{
		const APlayerController* Pc = W ? W->GetFirstPlayerController() : nullptr; const APlayerCameraManager* Cm = Pc ? Pc->PlayerCameraManager.Get() : nullptr; if (!Cm) return true;
		const FVector To = C - Cm->GetCameraLocation(); const double D = To.Size(); if (D < R + 100) return true;
		FVector2D S(1920, 1080); if (GEngine && GEngine->GameViewport) GEngine->GameViewport->GetViewportSize(S); const double As = S.Y > 0 ? S.X / S.Y : 16.0 / 9;
		const double Th = FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(double(Cm->GetFOVAngle()), 5.0, 160.0) * 0.5)) * FMath::Max(1.0, As * 9 / 16), Half = FMath::Atan(Th * FMath::Sqrt(1 + 1 / (As * As)));
		return FMath::Acos(FMath::Clamp((To / D) | Cm->GetCameraRotation().Vector(), -1.0, 1.0)) < Half + FMath::Asin(FMath::Min(1.0, R / D));
	}
}
