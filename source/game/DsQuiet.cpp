#include "Containers/Ticker.h"
#include "DsEnemy.h"
#include "DsFighter.h"
#include "DsPlayer.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformTime.h"
#include "Misc/CoreDelegates.h"
#include "UObject/GarbageCollection.h"
#include "UObject/UObjectArray.h"
#include "UObject/UObjectGlobals.h"

namespace DsQuiet
{
	TAutoConsoleVariable<int32> CvQuiet(TEXT("ds.Quiet"), 1, TEXT("1 = the clean-up of memory waits for a quiet moment and the pictures are looked through at an even pace, 0 = as before."));
	double QLast = 0, QStill = 0; int32 QCount = 0; FVector QAt = FVector::ZeroVector; FRotator QEye = FRotator::ZeroRotator;

	bool Busy(const UWorld* W, double Now)
	{
		const APlayerController* PC = W->HasBegunPlay() ? W->GetFirstPlayerController() : nullptr; const ADsPlayer* P = PC ? Cast<ADsPlayer>(PC->GetPawn()) : nullptr;
		if (!P || P->bDead || W->IsPaused()) return false;
		FVector E; FRotator R; PC->GetPlayerViewPoint(E, R); if (!E.Equals(QAt, 2) || !R.Equals(QEye, 0.05)) { QAt = E; QEye = R; QStill = Now; }
		if (Now - QStill < 0.6) return true;
		for (const TWeakObjectPtr<ADsFighter>& F : ADsFighter::All()) if (const ADsEnemy* V = Cast<ADsEnemy>(F.Get()); V && V->GetWorld() == W && V->bAlert && !V->bDead && FVector::DistSquared(V->GetActorLocation(), P->GetActorLocation()) < FMath::Square(4000.0)) return true;
		return false;
	}

	bool Turn(float Dt)
	{
		static bool bAsked = false; if (!bAsked) { bAsked = true; QLast = FPlatformTime::Seconds(); FCoreUObjectDelegates::GetPostGarbageCollect().AddLambda([]
		{
			const double Now = FPlatformTime::Seconds(); const int32 N = GUObjectArray.GetObjectArrayNumMinusAvailable(); UE_LOG(LogTemp, Display, TEXT("Ds: QUIET memory cleaned after %.0f s, still for %.1f s, %d objects, %d more than last time"), Now - QLast, Now - QStill, N, N - QCount); QLast = Now; QCount = N;
		}); }
		if (!GEngine || CvQuiet.GetValueOnGameThread() <= 0) return true;
		static float Mean = 0.016f, Wait = 0; Mean += (FMath::Clamp(Dt, 0.004f, 0.1f) - Mean) * 0.05f;
		static bool bRoom = true;
		if ((Wait += Dt) > 1)
		{
			Wait = 0; bRoom = FPlatformMemory::GetStats().AvailablePhysical > (1500ull << 20);
			if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Streaming.FramesForFullUpdate"))) { const int32 N = FMath::Clamp(FMath::RoundToInt(0.25f / Mean), 5, 30), H = C->GetInt(); if (FMath::Abs(N - H) > H / 6) C->Set(N, ECVF_SetByCode); }
		}
		const UWorld* W = GEngine->GetCurrentPlayWorld(); const double Now = FPlatformTime::Seconds(); if (!W || !bRoom || IsIncrementalPurgePending()) return true;
		if (Busy(W, Now) && Now - QLast < 900 && GUObjectArray.GetObjectArrayNumMinusAvailable() - QCount < 150000) GEngine->DelayGarbageCollection();
		return true;
	}

	struct FQuietAuto { FQuietAuto() { FCoreDelegates::OnPostEngineInit.AddLambda([] { if (!IsRunningCommandlet()) FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&Turn)); }); } } GQuietAuto;
}
