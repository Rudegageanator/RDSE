#include "DsShade.h"
#include "DsMenu.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/LocalLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/Light.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UObject/UObjectIterator.h"

TStatId UDsShade::GetStatId() const { RETURN_QUICK_DECLARE_CYCLE_STAT(UDsShade, STATGROUP_Tickables); }

bool UDsShade::Throws(const ULocalLightComponent* L)
{
	if (!L || L->CastShadows) return L != nullptr;
	if (DsOpt::Rays() || !L->GetWorld()) return false;
	const UDsShade* S = L->GetWorld()->GetSubsystem<UDsShade>(); return L->ComponentTags.Contains(TEXT("rayshade")) || (S && S->Held.Contains(const_cast<ULocalLightComponent*>(L)));
}

void UDsShade::Tick(float Dt)
{ TRACE_CPUPROFILER_EVENT_SCOPE(DsShadeTick);
	if ((Clock -= Dt) > 0) return;
	Clock = 0.2f;
	if (DsOpt::Rays())
	{
		for (const auto& X : Held) if (ULocalLightComponent* L = X.Get()) L->SetCastShadows(true);
		Held.Empty(); return;
	}
	const APlayerController* PC = GetWorld()->GetFirstPlayerController(); if (!PC || !PC->PlayerCameraManager) return;
	static int32 Most = 64; static float Least = 0.3f; static const bool bRead = FParse::Value(FCommandLine::Get(), TEXT("DsShadeMost="), Most) | FParse::Value(FCommandLine::Get(), TEXT("DsShadeLeast="), Least);
	const UGameUserSettings* G = GEngine ? GEngine->GetGameUserSettings() : nullptr; const int32 Sq = FMath::Clamp(G ? G->GetShadowQuality() : 3, 0, 3); static const int32 Tops[4] = { 12, 28, 48, 64 }; static const float Floors[4] = { 0.6f, 0.45f, 0.3f, 0.3f }; const int32 Top = FMath::Min(Most, Tops[Sq]); const float Floor = FMath::Max(Least, Floors[Sq]);
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation(); struct FRow { float S; ULocalLightComponent* L; bool bHeld; }; TArray<FRow> Rows;
	for (TObjectIterator<ULocalLightComponent> It; It; ++It)
	{
		ULocalLightComponent* L = *It; if (L->GetWorld() != GetWorld() || !L->IsRegistered() || !Cast<ALight>(L->GetOwner())) continue;
		const bool bHeld = Held.Contains(L); if (!bHeld && !L->CastShadows) continue;
		if (!L->GetVisibleFlag() || L->Intensity <= 0) continue;
		Rows.Add({ float(L->AttenuationRadius / FMath::Max(1.0, FVector::Dist(L->GetComponentLocation(), Eye))) * (bHeld ? 1.f : 1.25f), L, bHeld });
	}
	Rows.Sort([](const FRow& A, const FRow& B) { return A.S > B.S; });
	for (int32 I = 0; I < Rows.Num(); ++I)
	{
		const bool bOn = I < Top && Rows[I].S > Floor; if (bOn != Rows[I].bHeld) continue;
		Rows[I].L->SetCastShadows(bOn); if (bOn) Held.Remove(Rows[I].L); else Held.Add(Rows[I].L);
	}
	if (Told != Rows.Num() / 50) { Told = Rows.Num() / 50; int32 N = 0; for (const FRow& X : Rows) N += X.S > Floor; UE_LOG(LogTemp, Display, TEXT("Ds: %d lamps would throw a shadow, %d do"), Rows.Num(), FMath::Min(Top, N)); }
}
