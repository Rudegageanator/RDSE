#include "DsEye.h"
#include "DsField.h"
#include "DsData.h"
#include "DsLook.h"
#include "Components/PostProcessComponent.h"
#include "Containers/Ticker.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarDsArriveEye(TEXT("ds.ArriveEye"), 1, TEXT("After an arrival in the Nexus the eye gets used to the dark as in the original: 1 on, 0 off."));
namespace DsEyeIn
{
	constexpr float Lo = 5.5f, Hi = 15.f, Middle = 0.5f * (Lo + Hi), Rest = 1.f / 1024;
	static TWeakObjectPtr<UPostProcessComponent> Helper; static TWeakObjectPtr<UWorld> Place; static float Since = 0, Lin = 0; static bool bOn = false;

	static float Haze(float T)
	{
		static const float K[][2] = { { 0, 15.8f }, { 0.05f, 13.7f }, { 0.1f, 10.9f }, { 0.2f, 7.68f }, { 0.3f, 5.01f }, { 0.4f, 2.47f }, { 0.5f, 0.938f }, { 0.6f, 0.625f }, { 0.7f, 0.375f }, { 0.8f, 0.152f }, { 0.9f, 0.0284f }, { 0.95f, 0.00629f }, { 1, 0.00155f } };
		const float S = T / 3; if (S >= 1) return 0; int32 i = 0; while (i < 11 && K[i + 1][0] < S) ++i; return FMath::Lerp(K[i][1], K[i + 1][1], (S - K[i][0]) / (K[i + 1][0] - K[i][0]));
	}

	static float Bias(UWorld* W)
	{
		static const IConsoleVariable* Def = IConsoleManager::Get().FindConsoleVariable(TEXT("r.DefaultFeature.AutoExposure.Bias")); float B = Def ? Def->GetFloat() : 1.f, Top = -1e9f;
		for (TActorIterator<APostProcessVolume> I(W); I; ++I) if (I->bEnabled && I->bUnbound && I->Settings.bOverride_AutoExposureBias && I->Priority >= Top) { Top = I->Priority; B = I->Settings.AutoExposureBias; } return B;
	}
	static bool Step(float)
	{
		UWorld* W = Place.Get(); UPostProcessComponent* C = Helper.Get(); if (!W || !C) { ADsField::Self = Rest; return bOn = false; }
		const float Dt = W->IsPaused() ? 0.f : W->GetDeltaSeconds(), Ev = FMath::Log2(Lin), Cov = FMath::Min(1.f, Haze(Since) * 0.15f), Nit = 1000 * FMath::Exp2(FMath::Min(Middle, Ev) - 10) * Cov, To = FMath::Clamp(FMath::Log2(FMath::Max(Nit, 1e-3f) / 0.18f), Lo, Hi);
		Since += Dt; Lin += (FMath::Exp2(To) - Lin) * (1 - FMath::Exp(-Dt * (To > Ev ? 3.f : 1.f))); const float Now = FMath::Log2(Lin); static const IConsoleVariable* On = IConsoleManager::Get().FindConsoleVariable(TEXT("ds.ArriveEye")); const bool bOff = On && On->GetInt() == 0;
		if (bOff || (Since > 3 && Now < Lo + 0.01f)) { UE_LOG(LogTemp, Display, TEXT("Ds: the eye is used to the Nexus again %.1f s after the arrival"), Since); C->DestroyComponent(); ADsField::Self = Rest; return bOn = false; }

		C->Settings.AutoExposureBias = Bias(W) + Lo - Now; ADsField::Self = Rest * FMath::Exp2(FMath::Min(0.f, Middle - Now)) * (1 + 0.35f * Cov);
		static double Said = 0; if (const double T = FPlatformTime::Seconds(); T - Said > 0.25) { Said = T; UE_LOG(LogTemp, Display, TEXT("Ds: the eye in the Nexus: %.2f s after the arrival EV %.2f, asked for %.2f, the hall shows %.3f of its light"), Since, Now, To, FMath::Exp2(Lo - Now)); }
		return true;
	}
}

void DsEye::Arrive(APawn* Me)
{
	using namespace DsEyeIn;
	UWorld* W = Me ? Me->GetWorld() : nullptr; if (!W || !Me->IsPlayerControlled()) return; const FString Map = Ds::MapName(W); if ((Map != TEXT("Nexus") && Map != TEXT("NexusDeep")) || ADsLook::Get(W)) return;
	if (!ADsField::bSelfSet) ADsField::Self = Rest; if (Map != TEXT("Nexus") || ADsField::bSelfSet) return;
	UPostProcessComponent* C = NewObject<UPostProcessComponent>(Me); C->bUnbound = true; C->Priority = 2000; C->Settings.bOverride_AutoExposureBias = true; C->Settings.AutoExposureBias = Bias(W); C->RegisterComponent();
	if (UPostProcessComponent* Old = Helper.Get()) Old->DestroyComponent(); Helper = C; Place = W; Since = 0; Lin = FMath::Exp2(Lo);
	if (!bOn) { bOn = true; FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&Step)); }
}
