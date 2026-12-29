#include "DsVram.h"
#include "Containers/Ticker.h"
#include "ContentStreaming.h"
#include "DsCleanLib.h"
#include "DsFogPage.h"
#include "DsMenu.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CoreDelegates.h"

void DsGridWithoutLook(UWorld* W);

#if PLATFORM_WINDOWS
#include "DynamicRHI.h"
#include "RHIGlobals.h"
#include "ID3D12DynamicRHI.h"
#include "Windows/AllowWindowsPlatformTypes.h"
#include <dxgi1_6.h>
#include "Windows/HideWindowsPlatformTypes.h"

bool DsVram::Ask(int64& Budget, int64& Used)
{
	static IDXGIAdapter3* A = nullptr; static bool bTried = false;
	if (!bTried)
	{
		bTried = true; if (!GDynamicRHI || GDynamicRHI->GetInterfaceType() != ERHIInterfaceType::D3D12) return false; ID3D12Device* D = GetID3D12DynamicRHI()->RHIGetDevice(0); void* H = FPlatformProcess::GetDllHandle(TEXT("dxgi.dll")); if (!D || !H) return false;
		using FMake = HRESULT(WINAPI*)(UINT, REFIID, void**); FMake Make = (FMake)FPlatformProcess::GetDllExport(H, TEXT("CreateDXGIFactory2")); IDXGIFactory4* F = nullptr; if (!Make || FAILED(Make(0, __uuidof(IDXGIFactory4), (void**)&F)) || !F) return false;
		if (FAILED(F->EnumAdapterByLuid(D->GetAdapterLuid(), __uuidof(IDXGIAdapter3), (void**)&A))) A = nullptr; F->Release();
	}
	if (!A) return false; DXGI_QUERY_VIDEO_MEMORY_INFO I = {};
#if !UE_BUILD_SHIPPING
	static bool bHeld = !FParse::Param(FCommandLine::Get(), TEXT("RenderOffscreen")); if (!bHeld) { bHeld = true; if (SUCCEEDED(A->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &I))) { const HRESULT Hr = A->SetVideoMemoryReservation(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, I.AvailableForReservation); UE_LOG(LogTemp, Display, TEXT("Ds: VRAM reserved %llu MB of %llu MB: %x"), I.AvailableForReservation >> 20, I.Budget >> 20, (uint32)Hr); } }
#endif
	if (FAILED(A->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &I)) || !I.Budget) return false; Budget = int64(I.Budget >> 20); if (const int32 Gb = DsOpt::VramGb()) Budget = FMath::Min<int64>(Budget, Gb * 970); if (DsFogPage::Building() && DsFogPage::Narrow()) Budget = FMath::Min<int64>(Budget, 6500); Used = int64(I.CurrentUsage >> 20); return true;
}
#else
bool DsVram::Ask(int64&, int64&) { return false; }
#endif

namespace
{
	TAutoConsoleVariable<int32> CvVram(TEXT("ds.Vram"), 3, TEXT("While the graphics card is full: 1 = pictures nobody asks for leave it, 2 = shapes nobody shows leave it, 3 = both, 0 = nothing."));
	int32 Asked = 0  , Given = 0  ; float Rest = 0; int64 Over = 0; int32 Short = 0; double Leapt = -100;

	TAutoConsoleVariable<float> CvRoom(TEXT("ds.VramRoom"), 0.15f, TEXT("Share of the card that the pictures nobody looks at leave free for the next rooms; 0 = as before."));
	TAutoConsoleVariable<int32> CvLeap(TEXT("ds.VramLeap"), 1, TEXT("After a jump the pictures make room for the shapes of the new place: 0 = on cards under 10 GB, 1 = on every card that is nearly full."));
	bool Turn(float Dt)
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(DsVramTurn);
		if (UWorld* W = GEngine ? GEngine->GetCurrentPlayWorld() : nullptr) DsGridWithoutLook(W);
		if (static IConsoleVariable* Dn = IConsoleManager::Get().FindConsoleVariable(TEXT("r.FidelityFX.FSR.UseSSRExperimentalDenoiser"))) if (const UGameUserSettings* G = GEngine ? GEngine->GetGameUserSettings() : nullptr; G && DsOpt::AaNow() == 4)
		{
			static bool bLight = false; const bool bWant = G->GetReflectionQuality() <= 1; if (bWant ? Dn->GetInt() != 0 : bLight) Dn->Set(bWant ? 0 : 1, ECVF_SetByCode); bLight = bWant;
		}
		const bool bNews = (Rest += Dt) >= (Over > 0 || Short > 0 ? 0.5f : 2.f);
		if (CvVram.GetValueOnGameThread() & 2) if (UWorld* W = GEngine ? GEngine->GetCurrentPlayWorld() : nullptr) if (const APlayerController* PC = W->HasBegunPlay() ? W->GetFirstPlayerController() : nullptr) { FVector E; FRotator R; PC->GetPlayerViewPoint(E, R); DsCleanLib::Lean(W, E, Over, bNews); }
		if (UWorld* W = GEngine ? GEngine->GetCurrentPlayWorld() : nullptr) if (const APlayerController* PC = W->HasBegunPlay() ? W->GetFirstPlayerController() : nullptr)
		{
			static FVector Was = FVector::ZeroVector; static TWeakObjectPtr<UWorld> In; FVector E; FRotator R; PC->GetPlayerViewPoint(E, R); if (In.Get() == W && FVector::DistSquared(E, Was) > FMath::Square(4000.0)) { Leapt = FPlatformTime::Seconds(); Rest = 10; } In = W; Was = E;
		}
		if (!(CvVram.GetValueOnGameThread() & 2)) DsCleanLib::Whole();
		if (!bNews) return true; Rest = 0; static IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Streaming.PoolSize")); if (!C) return false;
		const int32 Now = C->GetInt(); if (Now != Given) { Asked = Now; Given = Now; }   if (Asked < 300) return true; int64 B = 0, U = 0; const bool bAsk = DsVram::Ask(B, U); Over = bAsk ? U - (B - FMath::Max<int64>(300, B / 20)) : 0;
		const IRenderAssetStreamingManager& R = IStreamingManager::Get().GetRenderAssetStreamingManager(); const int32 Need = int32(R.GetRequiredPoolSize() >> 20); int32 To = Asked;
		if (CvVram.GetValueOnGameThread() & 1 && bAsk && Need > 0)
		{

			const float Sh = CvRoom.GetValueOnGameThread(); const int64 Room = FMath::Max<int64>(300, B / 20), Calm = Sh > 0 ? FMath::Max<int64>(Room, int64(B * Sh)) : Room; const int32 Least = DsOpt::VramGb() ? FMath::Min(Asked, 300) : FMath::Min(Asked, Need + Need / 10 + 200), Easy = Sh > 0 ? FMath::Min(Asked, Need + Need / 2 + 600) : Least;
			if (U > B - Room) To = FMath::Max<int64>(Least, Now - (U - (B - Calm))); else if (U > B - Calm) To = FMath::Max<int64>(FMath::Min(Now, Easy), Now - (U - (B - Calm))); else if (U < B - (Sh > 0 ? Calm + Room : Room * 3)) To = FMath::Min(Asked, Now + 150); else To = FMath::Max(Least, FMath::Min(Now, Asked));
			const int32 Want = FMath::Min(Asked, Need + Need / 10 + 200); const int64 Free = B - Room - 150 - U; if (To < Want && Free > 0) To = FMath::Min<int64>(Want, FMath::Max(To, Now) + FMath::Clamp<int64>(Free, 20, 250)); Short = FMath::Max(0, Want - To);
			const double Ago = FPlatformTime::Seconds() - Leapt; const bool bFull = CvLeap.GetValueOnGameThread() > 0 && (U > B || GDemotedLocalMemorySize > (64ull << 20));
			if ((Ago < 1.5 && (B < 10000 || CvLeap.GetValueOnGameThread() > 0) && U > B - 3200) || (Ago < 8 && bFull)) { To = FMath::Min(Now, 300); Short = 1; }
		}
		if (To != Now) { C->SetWithCurrentPriority(To); Given = To; }
		if (static IConsoleVariable* P = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage")); P && bAsk)
		{
			static int32 Less = 0; static float Base = 100; static double Next = 0, Easy2 = 0; const double T = FPlatformTime::Seconds(); const int32 Gb = DsOpt::VramGb(), Was = Less; if (!Gb || DsFogPage::Building() || DsOpt::AaNow() >= 4) Less = 0;
			else if (U <= B) { if (U > B - 900 || !Less) Easy2 = T; else if (T - Easy2 > 25) { Less -= 5; Easy2 = T; Next = T + 4; } }
			else { Easy2 = T; if (T > Next && To <= 700 && DsOpt::Render - Less > 50) { Less += U > B + 700 ? 10 : 5; Less = FMath::Min(Less, DsOpt::Render - 50); Next = T + 4; } }
			if (!Was && Less) Base = P->GetFloat() > 0 ? P->GetFloat() : 100;
			if (Was || Less) { const float Pc = Less ? FMath::Max(50.f, Base - Less) : Base; if (!FMath::IsNearlyEqual(P->GetFloat(), Pc)) { P->SetWithCurrentPriority(Pc); UE_LOG(LogTemp, Display, TEXT("Ds: VRAM limit %d GB, %lld MB in use: drawn at %.0f %%"), Gb, U, Pc); } }
		}
#if !UE_BUILD_SHIPPING
		UE_LOG(LogTemp, Display, TEXT("Ds: VRAM now %lld of %lld MB, %llu MB pushed out by Windows, pool %d, picture %.1f ms"), U, B, (uint64)GDemotedLocalMemorySize >> 20, To, FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
#endif
		static float Said = 0; static int32 Last = 0; Said += 2; if (Said >= 10 && (FMath::Abs(To - Last) > 100 || Said >= 60)) { Said = 0; Last = To; UE_LOG(LogTemp, Display, TEXT("Ds: VRAM %lld of %lld MB in use, pictures ask for %d MB, pool %d MB (settings %d)"), U, B, Need, To, Asked); }
		return true;
	}
	struct FVramAuto { FVramAuto() { FCoreDelegates::OnPostEngineInit.AddLambda([] { if (!IsRunningCommandlet()) FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&Turn)); }); } } GVramAuto;
}
