#include "DsLowEnd.h"
#include "DsMenu.h"
#include "Engine/World.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CoreDelegates.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/PackageName.h"
#include "Containers/Ticker.h"
#include "UObject/UObjectIterator.h"
#include "UObject/ObjectKey.h"
#include "UObject/Package.h"

namespace
{
	bool GOn = false;
	bool GStarted = false;

	int32 GMenu = -1;
	bool GInit = false;

	TMap<FObjectKey, TWeakObjectPtr<UStaticMesh>> GTwin;

	UStaticMesh* TwinOf(UStaticMesh* M)
	{
		if (!M) return nullptr;
		if (const TWeakObjectPtr<UStaticMesh>* F = GTwin.Find(FObjectKey(M))) return F->Get();
		UStaticMesh* T = nullptr;
		const FString Pkg = M->GetOutermost()->GetName();
		if (Pkg.StartsWith(TEXT("/Game/")) && !Pkg.StartsWith(TEXT("/Game/LowEnd/")))
		{
			const FString Low = TEXT("/Game/LowEnd/") + Pkg.Mid(6);
			if (FPackageName::DoesPackageExist(Low))
			{
				T = LoadObject<UStaticMesh>(nullptr, *(Low + TEXT(".") + M->GetName()));
				if (!T) UE_LOG(LogTemp, Warning, TEXT("Ds: low end twin %s did not load"), *Low);
			}
		}
		GTwin.Add(FObjectKey(M), T);
		return T;
	}

	void Start()
	{
		if (GStarted) return;
		GStarted = true;
		DsLowEnd::ApplySettings();
		FWorldDelegates::OnWorldInitializedActors.AddLambda([](const FActorsInitializedParams&) { DsLowEnd::ApplySettings(); DsLowEnd::SwapMeshes(); });
		FWorldDelegates::LevelAddedToWorld.AddLambda([](ULevel*, UWorld*) { DsLowEnd::SwapMeshes(); });
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float) { DsLowEnd::SwapMeshes(); return true; }), 2.0f);
		UE_LOG(LogTemp, Display, TEXT("Ds: low end profile on"));
	}

	struct FDsLowEndAuto
	{
		FDsLowEndAuto()
		{
			FCoreDelegates::OnPostEngineInit.AddLambda([]
			{
				bool bIni = false;
				GConfig->GetBool(TEXT("DsLowEnd"), TEXT("Enabled"), bIni, GGameUserSettingsIni);

				int32 Menu = 0;
				GConfig->GetInt(TEXT("DsMenu"), TEXT("LowEnd"), Menu, GGameUserSettingsIni);
				GInit = true;
				GOn = FParse::Param(FCommandLine::Get(), TEXT("DsLowEnd")) || bIni || Menu != 0 || GMenu > 0 || DsOpt::LowEnd != 0;
				if (GOn) Start();
			});

			DsOpt::LowEndHook = [](bool bOn)
			{
				const int32 Was = GMenu; GMenu = bOn ? 1 : 0;
				if (GOn) { DsLowEnd::ApplySettings(); return; }
				if (GInit && bOn && Was != 1) UE_LOG(LogTemp, Display, TEXT("Ds: low end profile chosen, used from the next start"));
			};
		}
	} GDsLowEndAuto;
}

bool DsLowEnd::IsOn() { return GOn; }

void DsLowEnd::ApplySettings()
{
	if (!GOn) return;
	TArray<FString> Lines;
	GConfig->GetSection(TEXT("DsLowEnd"), Lines, GScalabilityIni);
	static bool bTold = false;
	for (const FString& S : Lines)
	{
		FString K, V;
		if (!S.Split(TEXT("="), &K, &V)) continue;
		K.TrimStartAndEndInline(); V.TrimStartAndEndInline();
		if (K.IsEmpty() || K.StartsWith(TEXT(";"))) continue;

		if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(*K)) { if (!((C->GetString() == V || (V.IsNumeric() && C->GetFloat() == FCString::Atof(*V))) && (uint32(C->GetFlags()) & uint32(ECVF_SetByMask)) == uint32(ECVF_SetByCode))) C->Set(*V, ECVF_SetByCode); }
		else if (!bTold) UE_LOG(LogTemp, Warning, TEXT("Ds: low end setting %s is not a console variable"), *K);
	}

	if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(TEXT("ds.BakedShadow"))) C->Set(0, ECVF_SetByCode);
	if (!bTold) UE_LOG(LogTemp, Display, TEXT("Ds: low end settings %d"), Lines.Num());
	bTold = true;
}

int32 DsLowEnd::SwapMeshes()
{
	if (!GOn) return 0;
	int32 N = 0;
	for (TObjectIterator<UStaticMeshComponent> It; It; ++It)
	{
		UStaticMeshComponent* C = *It;
		if (!IsValid(C) || C->IsTemplate()) continue;
		UWorld* W = C->GetWorld();
		if (!W || !W->IsGameWorld()) continue;
		UStaticMesh* T = TwinOf(C->GetStaticMesh());
		if (!T) continue;

		const bool bReg = C->IsRegistered();
		if (bReg) C->UnregisterComponent();
		C->SetStaticMesh(T);
		if (bReg) C->RegisterComponent();
		++N;
	}
	if (N) UE_LOG(LogTemp, Verbose, TEXT("Ds: low end twins %d"), N);
	return N;
}
