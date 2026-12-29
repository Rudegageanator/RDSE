#include "DsMenu.h"
#include "DsBind.h"
#include "DsGuest.h"
#include "DsOnline.h"
#include "DsEcho.h"
#include "DsFogPage.h"
#include "RHIGlobals.h"
#include "DsEvents.h"
#include "DsHelp.h"
#include "DsMagic.h"
#include "DsPages.h"
#include "DsPlayer.h"
#include "DsSound.h"
#include "DsStatue.h"
#include "DsTrade.h"
#include "DsWords.h"
#include "CoreGlobals.h"
#include "CanvasItem.h"
#include "RenderUtils.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/GameViewportClient.h"
#include "HAL/IConsoleManager.h"
#include "RHI.h"
#include "RHIStats.h"
#include "Engine/Texture2D.h"
#include "UObject/UObjectIterator.h"
#include "Containers/Ticker.h"
#include "GenericPlatform/GenericApplication.h"
#include "SystemSettings.h"
#include "UnrealEngine.h"

namespace DsOpt
{
	int32 bHud = 1, bHudStatus = 1, bHudEquip = 1, bHudSouls = 1, bHudFinds = 1, bHudEnemy = 1, bHudAil = 1, bBacking = 1, bHelmet = 1, bInvert = 0, bAuto = 1, Sens = 10, Volume = 100, Tex = 3, Blur = 50, LowEnd = 0;

	int32 Aniso = 0, Render = 100, Bright = 0, Fov = 0, ShowFps = 0, VolFog = -1, Aa = -1, Prompts = 0, Shaders = 1, Rumble = 2, Vram = 0, Scale = 1, Gen = 0, Ray = 1;
	static bool Knows(const TCHAR* N) { return IConsoleManager::Get().FindConsoleVariable(N) != nullptr; }
	bool CanRay() { return GetRayTracingMode() != ERayTracingMode::Disabled; }
	bool Rays() { return Ray != 0 && CanRay(); }
	bool Traces() { static const bool bCmdLow = FParse::Param(FCommandLine::Get(), TEXT("DsLowEnd")); const UGameUserSettings* G = GEngine ? GEngine->GetGameUserSettings() : nullptr; return Rays() && !LowEnd && !bCmdLow && (!G || G->GetGlobalIlluminationQuality() >= 3 || G->GetReflectionQuality() >= 3); }
	bool HasFsr() { static const bool b = Knows(TEXT("r.FidelityFX.FSR.Enabled")); return b; }
	bool HasDlss() { static const bool b = Knows(TEXT("r.NGX.DLSS.Enable")) && IsRHIDeviceNVIDIA() && GRHIAdapterName.Contains(TEXT("RTX")); return b; }
	static int32 GenNv() { static const int32 n = !Knows(TEXT("r.Streamline.DLSSG.Enable")) || !IsRHIDeviceNVIDIA() ? 0 : GRHIAdapterName.Contains(TEXT("RTX 50")) ? 3 : GRHIAdapterName.Contains(TEXT("RTX 40")) ? 1 : 0; return n; }
	int32 GenMost() { static const int32 n = GenNv() > 0 ? GenNv() : Knows(TEXT("r.FidelityFX.FI.Enabled")) ? 1 : 0; return n; }
	static int32 GenOk = 0; static bool bGenAsks = false;
	static void Cv0(const TCHAR* N, int32 V, EConsoleVariableFlags By) { if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(N)) C->Set(V, By); }
	void GenNote(const TCHAR* What)
	{
		const FString F = FPaths::ProjectSavedDir() / TEXT("framegen.txt"); FString Old, S; FFileHelper::LoadFileToString(Old, *F); if (Old.Len() > 12000) Old = Old.Right(8000);
		auto Cv = [](const TCHAR* N) { const IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(N); return V ? V->GetString() : FString(TEXT("-")); };
		S += FString::Printf(TEXT("%s  %s\r\n  card %s, driver %s (%s), hdr possible %d\r\n"), *FDateTime::Now().ToString(), What, *GRHIAdapterName, *GRHIAdapterUserDriverVersion, *GRHIAdapterDriverDate, GRHISupportsHDROutput);
		S += FString::Printf(TEXT("  window kind %d, %d x %d, vsync %s, hdr output %s, frame gen %d, upscaler %d\r\n"), (int32)GSystemResolution.WindowMode, GSystemResolution.ResX, GSystemResolution.ResY, *Cv(TEXT("r.VSync")), *Cv(TEXT("r.HDR.EnableHDROutput")), Gen, AaNow());
		S += FString::Printf(TEXT("  FI %s, swap chain %s, FSR %s, async %s, pacing %s\r\n"), *Cv(TEXT("r.FidelityFX.FI.Enabled")), *Cv(TEXT("r.FidelityFX.FI.OverrideSwapChainDX12")), *Cv(TEXT("r.FidelityFX.FSR.Enabled")), *Cv(TEXT("r.FidelityFX.FI.AllowAsyncWorkloads")), *Cv(TEXT("r.FidelityFX.FI.RHIPacingMode")));
		FDisplayMetrics M; FDisplayMetrics::RebuildDisplayMetrics(M); for (const FMonitorInfo& X : M.MonitorInfo) S += FString::Printf(TEXT("  monitor %s %d x %d%s, up to %d Hz\r\n"), *X.Name, X.NativeWidth, X.NativeHeight, X.bIsPrimary ? TEXT(" primary") : TEXT(""), FPlatformMisc::GetMaxRefreshRate());
		FFileHelper::SaveStringToFile(Old + S, *F);
	}
	bool GenAsks() { return bGenAsks; }
	void GenAnswer(bool bKeep)
	{
		GenNote(bKeep ? TEXT("the player sees the picture") : TEXT("NO ANSWER: turned off"));
		bGenAsks = false; GenOk = bKeep; if (!bKeep) Gen = 0; GConfig->SetInt(TEXT("DsMenu"), TEXT("FrameGen"), Gen, GGameUserSettingsIni); GConfig->SetInt(TEXT("DsMenu"), TEXT("FrameGenOk"), GenOk, GGameUserSettingsIni); GConfig->SetInt(TEXT("DsMenu"), TEXT("FrameGenTried"), 0, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni);
		UE_LOG(LogTemp, Display, TEXT("Ds: frame generation %s"), bKeep ? TEXT("is seen and stays") : TEXT("was not answered: off, the game starts itself again")); if (bKeep) return;
		FProcHandle H = FPlatformProcess::CreateProc(FPlatformProcess::ExecutablePath(), FCommandLine::Get(), true, false, false, nullptr, 0, nullptr, nullptr); if (H.IsValid()) FPlatformProcess::CloseProc(H); FPlatformMisc::RequestExit(false);
	}
	void GenStart()
	{
		Cv0(TEXT("r.MaterialQualityLevel"), 1, ECVF_SetByGameOverride);
		int32 Rt = 1; GConfig->GetInt(TEXT("DsMenu"), TEXT("RayTracing"), Rt, GGameUserSettingsIni); if (!Rt) Cv0(TEXT("r.RayTracing.Enable"), 0, ECVF_SetByGameOverride);
		int32 G = 0, Ok = 0, Tried = 0; const bool bTour = FString(FCommandLine::Get()).Contains(TEXT("-Tour=")), bFsr = !Knows(TEXT("r.Streamline.DLSSG.Enable")); GConfig->GetInt(TEXT("DsMenu"), TEXT("FrameGen"), G, GGameUserSettingsIni); GConfig->GetInt(TEXT("DsMenu"), TEXT("FrameGenOk"), Ok, GGameUserSettingsIni); GConfig->GetInt(TEXT("DsMenu"), TEXT("FrameGenTried"), Tried, GGameUserSettingsIni);
		if (G > 0 && bFsr && !bTour)
		{
			if (!Ok && Tried) { G = 0; GConfig->SetInt(TEXT("DsMenu"), TEXT("FrameGen"), 0, GGameUserSettingsIni); GConfig->SetInt(TEXT("DsMenu"), TEXT("FrameGenTried"), 0, GGameUserSettingsIni); UE_LOG(LogTemp, Display, TEXT("Ds: the last start with frame generation was never answered: off")); }
			else if (!Ok) { bGenAsks = true; GConfig->SetInt(TEXT("DsMenu"), TEXT("FrameGenTried"), 1, GGameUserSettingsIni); }
			if (G > 0) for (const TCHAR* K : { TEXT("FullscreenMode"), TEXT("LastConfirmedFullscreenMode"), TEXT("PreferredFullscreenMode") }) { int32 M = 1; GConfig->GetInt(TEXT("/Script/Engine.GameUserSettings"), K, M, GGameUserSettingsIni); if (M == 0) GConfig->SetInt(TEXT("/Script/Engine.GameUserSettings"), K, 1, GGameUserSettingsIni); }
			GConfig->Flush(false, GGameUserSettingsIni);
		}
		Cv0(TEXT("r.FidelityFX.FI.OverrideSwapChainDX12"), G > 0 && bFsr, ECVF_SetByConsole); Cv0(TEXT("r.FidelityFX.FI.Enabled"), 0, ECVF_SetByGameSetting); Cv0(TEXT("r.FidelityFX.FSR.Enabled"), 0, ECVF_SetByGameSetting);
	}
	int32 AaNow() { return Aa == 5 && !HasDlss() ? (HasFsr() ? 4 : 3) : Aa == 4 && !HasFsr() ? 3 : FMath::Clamp(Aa, 0, 5); }
	static const int32 VramSteps[] = { 0, 5, 6, 7, 8, 10, 12, 14, 16, 20, 24 }; static const TCHAR* const VramNames[] = { TEXT("Auto"), TEXT("5 GB"), TEXT("6 GB"), TEXT("7 GB"), TEXT("8 GB"), TEXT("10 GB"), TEXT("12 GB"), TEXT("14 GB"), TEXT("16 GB"), TEXT("20 GB"), TEXT("24 GB") };
	int32 VramGb() { static int32 Test = -1; static const bool bTest = FParse::Value(FCommandLine::Get(), TEXT("DsVramGb="), Test); return bTest ? Test : VramSteps[FMath::Clamp(Vram, 0, (int32)UE_ARRAY_COUNT(VramSteps) - 1)]; }
	static int32 CardMb() { FTextureMemoryStats M; RHIGetTextureMemoryStats(M); const int32 Mb = M.DedicatedVideoMemory > 0 ? (int32)(M.DedicatedVideoMemory >> 20) : 8000; return VramGb() ? FMath::Min(Mb, VramGb() * 1024) : Mb; }
	static int32 VramMost() { FTextureMemoryStats M; RHIGetTextureMemoryStats(M); const int32 Mb = M.DedicatedVideoMemory > 0 ? (int32)(M.DedicatedVideoMemory >> 20) : 8000; int32 I = 0; while (I + 1 < UE_ARRAY_COUNT(VramSteps) && VramSteps[I + 1] * 1024 < Mb - 256) ++I; return I; }
	void (*LowEndHook)(bool bOn) = nullptr;
	static const TPair<const TCHAR*, int32*> All[] = { { TEXT("Hud"), &bHud }, { TEXT("HudStatus"), &bHudStatus }, { TEXT("HudEquip"), &bHudEquip }, { TEXT("HudSouls"), &bHudSouls }, { TEXT("HudFinds"), &bHudFinds },
		{ TEXT("HudEnemy"), &bHudEnemy }, { TEXT("HudAilments"), &bHudAil }, { TEXT("OnlineUse"), &DsOnline::bUse }, { TEXT("OnlineInvasions"), &DsOnline::bOpen }, { TEXT("OnlineRegion"), &DsOnline::Place }, { TEXT("OnlinePassword"), &DsOnline::bWord }, { TEXT("OnlineEchoes"), &DsEcho::bUse }, { TEXT("HudBacking"), &bBacking }, { TEXT("Helmet"), &bHelmet }, { TEXT("Invert"), &bInvert }, { TEXT("AutoEquip"), &bAuto }, { TEXT("Sens"), &Sens }, { TEXT("Volume"), &Volume }, { TEXT("Textures"), &Tex }, { TEXT("MotionBlur"), &Blur }, { TEXT("LowEnd"), &LowEnd }, { TEXT("Aniso"), &Aniso },
		{ TEXT("Render"), &Render }, { TEXT("Bright"), &Bright }, { TEXT("Fov"), &Fov }, { TEXT("ShowFps"), &ShowFps }, { TEXT("VolFog"), &VolFog }, { TEXT("AntiAlias"), &Aa }, { TEXT("PadPrompts"), &Prompts }, { TEXT("PadRumble"), &Rumble }, { TEXT("BuildShaders"), &Shaders }, { TEXT("VramLimit"), &Vram }, { TEXT("UpscaleQuality"), &Scale }, { TEXT("FrameGen"), &Gen }, { TEXT("RayTracing"), &Ray } };
	void Load()
	{
		DsBind::Load();
		for (const auto& P : All) GConfig->GetInt(TEXT("DsMenu"), P.Key, *P.Value, GGameUserSettingsIni);
		if (int32 Had = 0; !GConfig->GetInt(TEXT("DsMenu"), TEXT("OnlineRegion"), Had, GGameUserSettingsIni)) DsOnline::Place = DsOnline::GuessPlace();
		GConfig->GetString(TEXT("DsMenu"), TEXT("OnlineWord"), DsOnline::Word, GGameUserSettingsIni); DsOnline::Word = DsOnline::Word.Left(12);
		auto Cv = [](const TCHAR* N, int32 Def) { IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(N); return C ? C->GetInt() : Def; };
		if (VolFog < 0) VolFog = Cv(TEXT("r.VolumetricFog"), 1) != 0;
		if (Aa < 0) { const int32 M = Cv(TEXT("r.AntiAliasingMethod"), 4); Aa = M == 0 ? 0 : M == 1 ? 1 : M == 2 ? 2 : 3; }
		Apply();
	}
	void Save() { static const bool bTest = FParse::Param(FCommandLine::Get(), TEXT("MenuKeys")); if (bTest) return; for (const auto& P : All) GConfig->SetInt(TEXT("DsMenu"), P.Key, *P.Value, GGameUserSettingsIni); GConfig->SetString(TEXT("DsMenu"), TEXT("OnlineWord"), *DsOnline::Word, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni); }

	static void Textures()
	{
		static int32 Test = -1; static const bool bTest = FParse::Value(FCommandLine::Get(), TEXT("DsTex="), Test); const int32 Q = FMath::Clamp(bTest ? Test : Tex, 0, 3); static int32 Was = -1, WasGb = -1; if (Q == Was && WasGb == VramGb()) return; Was = Q; WasGb = VramGb();
		const int32 Card = CardMb();
		const int32 Pool[4] = { FMath::Min(800, Card / 10), FMath::Min(1500, Card / 6), FMath::Min(3000, Card / 4), FMath::Clamp(Card * 35 / 100, 1500, 12000) };

		const bool bWhole = Q == 3 && Card >= 20000;
		auto Put = [](const TCHAR* N, float V) { if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(N)) { if (V == FMath::RoundToFloat(V)) C->Set(FMath::RoundToInt32(V), ECVF_SetByGameOverride); else C->Set(V, ECVF_SetByGameOverride); } else UE_LOG(LogTemp, Warning, TEXT("Ds: no setting %s"), N); };
		Put(TEXT("r.Streaming.PoolSize"), Pool[Q]); Put(TEXT("r.Streaming.MipBias"), Q == 0 ? 2 : Q == 1 ? 1 : 0); Put(TEXT("r.Streaming.FullyLoadUsedTextures"), bWhole); Put(TEXT("r.Streaming.Boost"), Q == 3 ? 4.f : Q == 2 ? 2.f : 1.f);   Put(TEXT("r.Streaming.MaxTempMemoryAllowed"), FMath::Clamp(Card / 80, 100, 400));   Put(TEXT("r.MaxAnisotropy"), Q == 0 ? 4 : Q == 1 ? 8 : 16);
		const int32 Shapes = Card >= 15000 ? 1000000 : Card >= 3000 ? 250000 : 150000; Put(TEXT("r.RayTracing.Geometry.MaxBuiltPrimitivesPerFrame"), Shapes); Put(TEXT("RHIPoolAllocator.DefragMaxPoolsToClear"), -1); Put(TEXT("r.RayTracing.NumAlwaysResidentLODs"), 0);
		UE_LOG(LogTemp, Display, TEXT("Ds: texture quality %d, %d MB of the card's %d MB, %d triangles of ray tracing shapes a frame"), Q, Pool[Q], Card, Shapes);
	}

	static void Extras()
	{

		auto Put = [](const TCHAR* N, float V) { IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(N); if (C && !(C->GetFloat() == V && (uint32(C->GetFlags()) & uint32(ECVF_SetByMask)) == uint32(ECVF_SetByGameOverride))) C->Set(V, ECVF_SetByGameOverride); };
		static const int32 An[5] = { 0, 2, 4, 8, 16 }; Put(TEXT("r.MaxAnisotropy"), Aniso > 0 ? An[FMath::Clamp(Aniso, 1, 4)] : (Tex == 0 ? 4 : Tex == 1 ? 8 : 16));

		if (IConsoleVariable* Sp = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"))) { static bool bT = false; static float L0 = 100.f; static const float Pc[5] = { 100.f, 66.7f, 58.8f, 50.f, 33.4f }; const int32 An0 = AaNow(); const float Want = An0 >= 4 ? Pc[FMath::Clamp(Scale, 0, 4)] : (float)FMath::Clamp(Render, 50, 100); if (Want < 100 || An0 >= 4) { if (!bT) { L0 = Sp->GetFloat(); bT = true; } Sp->Set(Want, ECVF_SetByConsole); } else if (bT) { Sp->Set(L0, ECVF_SetByConsole); bT = false; } }
		if (VolFog >= 0) Put(TEXT("r.VolumetricFog"), VolFog != 0);
		static const int32 Am[6] = { 0, 1, 2, 4, 4, 4 }; if (Aa >= 0) Put(TEXT("r.AntiAliasingMethod"), Am[AaNow()]);
		Put(TEXT("r.NGX.DLSS.Enable"), AaNow() == 5); Put(TEXT("r.FidelityFX.FSR.Enabled"), AaNow() == 4); Put(TEXT("r.FidelityFX.FSR.QualityMode"), FMath::Clamp(Scale, 0, 4)); Put(TEXT("r.FidelityFX.FI.Enabled"), Gen > 0 && GenNv() <= 0);
		{ const int32 Gn = FMath::Min(Gen, GenNv()); if (Gn > 0) Put(TEXT("r.Streamline.DLSSG.FramesToGenerate"), Gn); Put(TEXT("r.Streamline.DLSSG.Enable"), Gn > 0); }

		static int32 AnWas = -1; const int32 AnNow = Aniso * 10 + Tex; if (AnWas >= 0 && AnNow != AnWas) for (TObjectIterator<UTexture2D> It; It; ++It) It->RefreshSamplerStates(); AnWas = AnNow;

		static const bool bCmdLow = FParse::Param(FCommandLine::Get(), TEXT("DsLowEnd")); UGameUserSettings* G = GEngine ? GEngine->GetGameUserSettings() : nullptr;
		const bool bRays = Rays(), bLow = LowEnd || bCmdLow; Put(TEXT("r.RayTracing.Enable"), bRays); Put(TEXT("r.MegaLights.SoftwareRayTracing.Allow"), !bRays && !bLow); Put(TEXT("r.MegaLights.DefaultShadowMethod"), !bRays && !bLow); Put(TEXT("r.DynamicGlobalIlluminationMethod"), Traces() ? 1 : 0); Put(TEXT("r.ReflectionMethod"), Traces() ? 1 : 2);
		{ static int32 Told = -1; if (Told != (int32)bRays) { Told = bRays; UE_LOG(LogTemp, Display, TEXT("Ds: ray tracing %s"), bRays ? TEXT("on") : CanRay() ? TEXT("off: the player's choice") : TEXT("off: this card has none")); } }
		if (G && !bLow)
		{
			const int32 Sq = G->GetShadowQuality(), Gq = G->GetGlobalIlluminationQuality(), Rq = G->GetReflectionQuality(), Vq = FMath::Clamp(G->GetViewDistanceQuality(), 0, 4);
			Put(TEXT("r.Shadow.Virtual.Enable"), Sq >= 2 || !bRays); Put(TEXT("r.Lumen.HardwareRayTracing"), Traces()); Put(TEXT("r.ShadowQuality"), Sq <= 0 ? 1 : Sq == 1 ? 3 : 5); Put(TEXT("r.LightFunctionQuality"), 1); Put(TEXT("r.Lumen.Reflections.DownsampleFactor"), Rq >= 4 ? 1 : 2); Put(TEXT("r.SSR.Quality"), FMath::Clamp(Rq, 0, 4)); Put(TEXT("r.MegaLights.NumSamplesPerPixel"), Sq <= 1 ? 2 : 4);
			static const float Px[5] = { 4.f, 2.f, 1.5f, 1.f, 0.5f }; Put(TEXT("r.Nanite.MaxPixelsPerEdge"), Px[Vq]);   Put(TEXT("r.AmbientOcclusionLevels"), Gq >= 1 && G->GetPostProcessingQuality() >= 1 ? -1 : 0);

			static const float Sk[5] = { 0.35f, 0.5f, 0.75f, 1.f, 1.f }; Put(TEXT("r.SkeletalMeshLODRadiusScale"), Sk[Vq]); static const float Vs[5] = { 0.15f, 0.3f, 0.6f, 1.f, 1.f }, Ls[5] = { 3.f, 2.f, 1.4f, 1.f, 1.f }; Put(TEXT("r.ViewDistanceScale"), Vs[Vq]); Put(TEXT("r.StaticMeshLODDistanceScale"), Ls[Vq]); static const float Ds5[5] = { 0.2f, 0.4f, 0.7f, 1.f, 1.f }; Put(TEXT("r.Decal.FadeScreenSizeMult"), Ds5[Vq]);
			{ const double Mb = CardMb(), Mpx = double(GSystemResolution.ResX) * GSystemResolution.ResY / 1e6; const bool bRoom = Mb >= 15000 || Mpx * 3200 <= Mb; Put(TEXT("r.TSR.Resurrection"), bRoom && G->GetAntiAliasingQuality() >= 1 ? 1.f : 0.f); static int32 Told = -1; if (Told != (int32)bRoom) { Told = bRoom; UE_LOG(LogTemp, Display, TEXT("Ds: %.1f million pixels on a card of %.0f MB: the scaler keeps %s"), Mpx, Mb, bRoom ? TEXT("old pictures") : TEXT("only the last picture")); } }
			{ const double Mpx = double(GSystemResolution.ResX) * GSystemResolution.ResY / 1e6; const bool bSmall = CardMb() < 10000; static const int32 Pg[5] = { 512, 512, 2048, 4096, 8192 }; const int32 Full = Pg[FMath::Clamp(Sq, 0, 4)], Pages = bSmall ? FMath::Min(Full, Mpx <= 2.5 ? 2048 : Mpx <= 4 ? 3072 : 4096) : Full; Put(TEXT("r.LumenScene.SurfaceCache.AtlasSize"), bSmall ? 2048 : 4096); if (!DsFogPage::Building()) Put(TEXT("r.Shadow.Virtual.MaxPhysicalPages"), Pages); static int32 Told = -1; if (Told != Pages + (bSmall ? 1 : 0)) { Told = Pages + (bSmall ? 1 : 0); UE_LOG(LogTemp, Display, TEXT("Ds: card of %d MB, %.1f million pixels: %d shadow pages, %s store for reflections"), CardMb(), Mpx, Pages, bSmall ? TEXT("small") : TEXT("full")); } }
			const bool bTop = Vq >= 3 && Sq >= 3 && Gq >= 3 && Rq >= 3 && Tex >= 3 && G->GetVisualEffectQuality() >= 3 && G->GetPostProcessingQuality() >= 3;
			Put(TEXT("r.AmbientOcclusion.Compute"), 1); Put(TEXT("r.MegaLights.ScreenTraces"), bTop); Put(TEXT("r.Shadow.Virtual.SMRT.SamplesPerRayDirectional"), Sq >= 4 ? 4 : 2);
			Put(TEXT("r.Shadow.Virtual.CoarsePagePixelThresholdDynamic"), bTop ? 16.f : 1000.f);
			{ static const float Rs[4] = { 0.06f, 0.05f, 0.04f, 0.01f }, Rv[5] = { 0.1f, 0.08f, 0.07f, 0.f, 0.f }; Put(TEXT("r.Shadow.RadiusThreshold"), FMath::Max(Rs[FMath::Clamp(Sq, 0, 3)], Rv[Vq])); }
			Put(TEXT("r.TSR.History.UpdateQuality"), bTop ? 3 : 2); Put(TEXT("r.TSR.RejectionAntiAliasingQuality"), bTop ? 2 : 1); Put(TEXT("r.TSR.ShadingRejection.Flickering"), G->GetPostProcessingQuality() >= 3);
			Put(TEXT("r.TSR.History.ScreenPercentage"), bTop && G->GetAntiAliasingQuality() >= 3 && !(VramGb() && double(GSystemResolution.ResX) * GSystemResolution.ResY / 1e6 * 1600 > CardMb()) ? 200.f : 100.f); Put(TEXT("r.SeparateTranslucencyScreenPercentage"), 100.f);
		}
	}
	void Fps(UCanvas* C)
	{
		static double T0 = 0; static int32 N = 0, Last = 0; const double Now = FPlatformTime::Seconds(); ++N;
		if (Now - T0 >= 1) { Last = T0 > 0 ? FMath::RoundToInt(N / (Now - T0)) : 0; N = 0; T0 = Now; }
		if (!ShowFps || !C || !GEngine) return;
		C->SetDrawColor(FColor::White); C->DrawText(GEngine->GetMediumFont(), FString::Printf(TEXT("%d fps"), Last), C->ClipX * 0.012f, C->ClipY * 0.012f, 1.5f, 1.5f);
	}
	void Apply() { FApp::SetVolumeMultiplier(Volume / 100.f); Textures(); static const bool bCmd = FParse::Param(FCommandLine::Get(), TEXT("DsLowEnd")); if (LowEndHook) LowEndHook(bCmd || LowEnd != 0); Extras(); }
#if !UE_BUILD_SHIPPING

	static FAutoConsoleCommand CDsOpt(TEXT("ds.Opt"), TEXT("ds.Opt Mesh|Shadow|Gi|Refl|Fx|Pp|Tex|Aniso|Fog|Aa|Render <value>"), FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& A)
	{
		UGameUserSettings* G = GEngine ? GEngine->GetGameUserSettings() : nullptr; if (A.Num() < 2 || !G) return; const FString& N = A[0]; const int32 V = FCString::Atoi(*A[1]);
		if (N == TEXT("Mesh")) G->SetViewDistanceQuality(V); else if (N == TEXT("Shadow")) G->SetShadowQuality(V); else if (N == TEXT("Gi")) G->SetGlobalIlluminationQuality(V); else if (N == TEXT("Refl")) G->SetReflectionQuality(V);
		else if (N == TEXT("Fx")) G->SetVisualEffectQuality(V); else if (N == TEXT("Pp")) G->SetPostProcessingQuality(V); else if (N == TEXT("Tex")) Tex = V; else if (N == TEXT("Aniso")) Aniso = V; else if (N == TEXT("Fog")) VolFog = V; else if (N == TEXT("Aa")) Aa = V; else if (N == TEXT("Render")) Render = V; else return;
		Scalability::SetQualityLevels(G->ScalabilityQuality); Textures(); Extras(); UE_LOG(LogTemp, Display, TEXT("Ds: OPT %s %d"), *N, V);
	}));
#endif

	void MotionBlur(UWorld* W)
	{
		static TWeakObjectPtr<APostProcessVolume> V; static int32 Test = -1; static const bool bTest = FParse::Value(FCommandLine::Get(), TEXT("DsBlur="), Test); if (!W) return;
		if (!V.IsValid() || V->GetWorld() != W) { V = W->SpawnActor<APostProcessVolume>(); if (!V.IsValid()) return; V->bUnbound = true; V->Priority = 1000; }
		const float At = FMath::Clamp(bTest ? Test : Blur, 0, 100) / 100.f, Open = FMath::Lerp(0.001f, 1 / 30.f, At); FPostProcessSettings& S = V->Settings;
		FVector2D Size(16, 9); if (GEngine && GEngine->GameViewport) GEngine->GameViewport->GetViewportSize(Size); const float Tall = Size.X > 0 && Size.Y > 0 ? Size.Y / Size.X : 0.5625f;
		S.bOverride_MotionBlurAmount = S.bOverride_MotionBlurMax = S.bOverride_MotionBlurTargetFPS = S.bOverride_MotionBlurPerObjectSize = true;
		S.MotionBlurTargetFPS = 30; S.MotionBlurAmount = At > 0 ? Open * 30 : 0; S.MotionBlurMax = 100 * 128.f / 2160 * Tall; S.MotionBlurPerObjectSize = 0;
	}
}

static FLinearColor Rgb(int32 R, int32 G, int32 B, float A = 1) { FLinearColor L(FColor(R, G, B)); L.A = A; return L; }
static FString Num(float V) { return FString::FormatAsNumber(FMath::RoundToInt(V)); }
static const FLinearColor White = Rgb(238, 238, 236), Gold = Rgb(200, 184, 122), Desc = Rgb(196, 182, 112), LineCol = Rgb(255, 255, 255, 0.26f), Teal = Rgb(62, 140, 126);
static const TCHAR* const Frame[9] = { TEXT("Frame_Clean_UL"), TEXT("Frame_Clean_Top"), TEXT("Frame_Clean_UR"), TEXT("Frame_Clean_L"), TEXT("Frame_Clean_Fill"), TEXT("Frame_Clean_R"), TEXT("Frame_Clean_LL"), TEXT("Frame_Clean_Bottom"), TEXT("Frame_Clean_LR") };
static const TCHAR* const Button[9] = { TEXT("Button_Corner_UL"), TEXT("Button_Top"), TEXT("Button_Corner_UR"), TEXT("Button_Left"), nullptr, TEXT("Button_Right"), TEXT("Button_Corner_LL"), TEXT("Button_Bottom"), TEXT("Button_Corner_LR") };

void UDsMenu::Tile(UTexture2D* T, float X, float Y, float W, float H, const FLinearColor& Col, ESimpleElementBlendMode B, FVector2D Uv0, FVector2D Uv1)
{
	if (!T || !T->GetResource()) return;
	FLinearColor K = Col; K.A *= A; if (B == SE_BLEND_Additive) K = FLinearColor(K.R * K.A, K.G * K.A, K.B * K.A, 1);
	FCanvasTileItem I(FVector2D(Ox + X * U, Oy + Y * U), T->GetResource(), FVector2D(W * U, H * U), Uv0, Uv1, K); I.BlendMode = B; C->DrawItem(I);
}
void UDsMenu::Rect(float X, float Y, float W, float H, const FLinearColor& Col)
{
	FLinearColor K = Col; K.A *= A; FCanvasTileItem I(FVector2D(Ox + X * U, Oy + Y * U), FVector2D(W * U, FMath::Max(1.f, H * U)), K); I.BlendMode = SE_BLEND_Translucent; C->DrawItem(I);
}
void UDsMenu::Img(const TCHAR* N, float X, float Y, float W, float H, const FLinearColor& Col) { Tile(Files->UiTex(FString(TEXT("menu/Tex_")) + N), X, Y, W, H, Col); }
void UDsMenu::ImgC(const TCHAR* N, float Cx, float Cy, const FLinearColor& Col, float Scale)
{
	if (UTexture2D* T = Files->UiTex(FString(TEXT("menu/Tex_")) + N)) { const float W = T->GetSizeX() * Scale, H = T->GetSizeY() * Scale; Tile(T, Cx - W / 2, Cy - H / 2, W, H, Col); }
}

void UDsMenu::Nine(const TCHAR* const* N, float X, float Y, float W, float H, float K, const FLinearColor& Col)
{
	const float Xs[4] = { X, X + K, X + W - K, X + W }, Ys[4] = { Y, Y + K, Y + H - K, Y + H };
	for (int32 J = 0; J < 3; ++J) for (int32 I = 0; I < 3; ++I) if (N[J * 3 + I]) Img(N[J * 3 + I], Xs[I], Ys[J], Xs[I + 1] - Xs[I], Ys[J + 1] - Ys[J], Col);
}
void UDsMenu::Water(float X, float Y, float W, float H, const FLinearColor& TopCol, const FLinearColor& Bottom, const FLinearColor& Shine, float Wide)
{
	UTexture2D* T = Files->UiTex(TEXT("menu/water")); const float V = Time * 0.006f, Uw = W / Wide, Vh = H / Wide * 1.6f; Rect(X, Y, W, H, TopCol);
	Tile(T, X, Y, W, H, Shine, SE_BLEND_Additive, FVector2D(V, V), FVector2D(V + Uw, V + Vh)); Tile(T, X, Y, W, H, Shine, SE_BLEND_Additive, FVector2D(0.37f - V, 0.21f), FVector2D(0.37f - V + Uw * 0.7f, 0.21f + Vh * 0.7f));
	Tile(Files->UiTex(TEXT("menu/ramp")), X, Y, W, H, Bottom);
}

void UDsMenu::Band()
{
	static const float Down[9] = { 1, 1, 0.95f, 0.83f, 0.66f, 0.45f, 0.25f, 0.09f, 0 }, Over[9] = { 0.8f, 0.8f, 0.78f, 0.66f, 0.54f, 0.42f, 0.27f, 0.13f, 0.02f };
	UTexture2D* T = Files->UiTex(TEXT("menu/water")); if (!T || !T->GetResource() || !GWhiteTexture) return; const float V = Time * 0.006f; TArray<FCanvasUVTri> Flat, Wet; const FLinearColor B = Rgb(8, 94, 91), S = Rgb(50, 130, 120);
	for (int32 J = 0; J < 8; ++J) for (int32 I = 0; I < 8; ++I)
	{
		FVector2D P[4], W[4]; FLinearColor F[4], G[4];
		for (int32 K = 0; K < 4; ++K) { const int32 X = I + (K & 1), Y = J + (K >> 1); const float N = Down[Y] * Over[X] * A; const FVector2D At(X * 480, Y * 26.5); P[K] = FVector2D(Ox + At.X * U, Oy + At.Y * U); W[K] = FVector2D(V + At.X / 2600, V + At.Y / 2600 * 1.6); F[K] = B; F[K].A = N; G[K] = FLinearColor(S.R * 0.13f * N, S.G * 0.13f * N, S.B * 0.13f * N, 1); }
		for (const FIntVector& Q : { FIntVector(0, 1, 2), FIntVector(1, 3, 2) })
		{
			FCanvasUVTri R; R.V0_Pos = P[Q.X]; R.V1_Pos = P[Q.Y]; R.V2_Pos = P[Q.Z]; R.V0_UV = W[Q.X]; R.V1_UV = W[Q.Y]; R.V2_UV = W[Q.Z];
			R.V0_Color = F[Q.X]; R.V1_Color = F[Q.Y]; R.V2_Color = F[Q.Z]; Flat.Add(R); R.V0_Color = G[Q.X]; R.V1_Color = G[Q.Y]; R.V2_Color = G[Q.Z]; Wet.Add(R);
		}
	}
	FCanvasTriangleItem X(Flat, GWhiteTexture); X.BlendMode = SE_BLEND_Translucent; C->DrawItem(X); FCanvasTriangleItem Y(Wet, T->GetResource()); Y.BlendMode = SE_BLEND_Additive; C->DrawItem(Y);
}

void UDsMenu::Head(const TCHAR* Word)
{
	for (const FVector2f& R : { FVector2f(14, 0.09f), FVector2f(8, 0.16f), FVector2f(3, 0.03f) }) for (int32 K = 0; K < 8; ++K) Text(Word, 340 + R.X * FMath::Cos(K * UE_PI / 4), 116 + R.X * FMath::Sin(K * UE_PI / 4), 53, FLinearColor(0, 0, 0, R.Y));
	Text(Word, 340, 116, 53, Rgb(184, 171, 130));
}

UDsMenu::FLetters* UDsMenu::Sheet(const FString& Name)
{
	if (const TSharedPtr<FLetters>* H = Sheets.Find(Name)) return H->Get(); TSharedPtr<FLetters>& N = Sheets.Add(Name); const FString File = Name.IsEmpty() ? FString(TEXT("font")) : TEXT("font_") + Name; TArray<FString> L;
	if (!FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/ui/menu") / File + TEXT(".txt"))) || !L.Num()) { UE_LOG(LogTemp, Warning, TEXT("Ds: no letters %s"), *File); return nullptr; }
	N = MakeShared<FLetters>(); N->Pre = TEXT("menu/") + File + TEXT("_"); const int32 Num = FCString::Atoi(*L[0]); N->Glyphs.SetNum(Num); for (int32 I = 0; I < Num; ++I) N->Ems.Add(FCString::Atoi(*L[I + 1]));
	for (int32 I = Num + 1; I < L.Num(); ++I)
	{
		TArray<FString> P; L[I].ParseIntoArray(P, TEXT(" ")); if (P.Num() == 4 && P[0] == TEXT("P")) { N->Pairs.Add(uint64(FCString::Atoi(*P[1])) << 32 | uint32(FCString::Atoi(*P[2])), FCString::Atof(*P[3])); continue; } if (P.Num() < 9) continue; auto F = [&P](int32 K) { return (float)FCString::Atof(*P[K]); };
		N->Glyphs[(int32)F(0)].Add((int32)F(1), { (int32)F(2), (int32)F(3), (int32)F(4), (int32)F(5), F(6), F(7), F(8) });
	}
	return N.Get();
}
void UDsMenu::LoadFont() { if (!Plain0) Plain0 = Sheet(FString()); }
UDsMenu::FLetters* UDsMenu::Hand() const { if (Forced) return Forced; if (!DsWords::Foreign()) return Plain0; FLetters* F = const_cast<UDsMenu*>(this)->Sheet(DsWords::Font()); return F ? F : Plain0; }
float UDsMenu::Width(const FString& T0, float Em) const
{
	FLetters* F = Hand(); if (!F) return 0; FString Own; const bool bFo = DsWords::Foreign(); const FString& T = bFo ? (Own = DsWords::Shape(bRaw ? T0 : DsWords::Of(T0))) : DsWords::Has(T0) ? (Own = DsWords::Of(T0)) : T0;
	float W = 0; for (const TCHAR Ch : T) { const FGlyph* G = Glyph(*F, 0, Ch); if (!G && F != Plain0 && Plain0) G = Glyph(*Plain0, 0, Ch); if (G) W += G->Adv; } return W * Em / 33;
}
void UDsMenu::Text(const FString& T0, float X, float Cy, float Em, const FLinearColor& Col, int32 Align)
{
	FLetters* F = Hand(); if (!F) return; FString Own; const bool bFo = DsWords::Foreign(); const FString& T = bFo ? (Own = DsWords::Shape(bRaw ? T0 : DsWords::Of(T0))) : DsWords::Has(T0) ? (Own = DsWords::Of(T0)) : T0;
	const float Px = Em * U * Zoom; auto Best = [Px](const FLetters& L) { int32 K = 0; while (K + 1 < L.Ems.Num() && L.Ems[K] < Px * 0.98f) ++K; return K; };
	const int32 K = Best(*F); UTexture2D* Tex = Files->UiTex(F->Pre + FString::FromInt(F->Ems[K])); if (!Tex) return; int32 Kp = -1; UTexture2D* Tp = nullptr;
	if (Align) { TGuardValue<bool> R(bRaw, true); X -= Width(T, Em) * (Align == 1 ? 0.5f : 1.f); }
	const float Z = Em / 33, Y = Cy - 13 * Z;
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		const FLinearColor Q = Pass ? Col : FLinearColor(0, 0, 0, Col.A * 0.85f); const float D = Pass ? 0 : Em * 0.06f; float P = X; TCHAR Was = 0;
		for (const TCHAR Ch : T)
		{
			const FGlyph* G = Glyph(*F, K, Ch); UTexture2D* S = Tex; float B = Em / F->Ems[K];
			if (!G && F != Plain0 && Plain0) { if (Kp < 0) { Kp = Best(*Plain0); Tp = Files->UiTex(Plain0->Pre + FString::FromInt(Plain0->Ems[Kp])); } G = Tp ? Glyph(*Plain0, Kp, Ch) : nullptr; S = Tp; B = Em / Plain0->Ems[Kp]; }
			if (!G) continue; float Dy = 0; if (F->Pairs.Num()) if (const float* V = F->Pairs.Find(uint64(Ch) << 32 | uint32(Was))) Dy = *V * Z; Was = Ch;
			if (G->W) { const float Tw = S->GetSizeX(), Th = S->GetSizeY(); Tile(S, P + G->Ox * Z + D, Y + Dy + G->Oy * Z + D, G->W * B, G->H * B, Q, SE_BLEND_Translucent, FVector2D(G->X / Tw, G->Y / Th), FVector2D((G->X + G->W) / Tw, (G->Y + G->H) / Th)); }
			P += G->Adv * Z;
		}
	}
}
void UDsMenu::Fold(const FString& T, float Em, float W, TArray<FString>& Out) const
{
	TArray<FString> Paras, Ws; TArray<bool> Gap; DsWords::Of(T).ParseIntoArrayLines(Paras, false); TGuardValue<bool> R(bRaw, true);
	for (const FString& Pa : Paras) { FString L; DsWords::Pieces(Pa, Ws, Gap); for (int32 I = 0; I < Ws.Num(); ++I) { const FString N = L.IsEmpty() ? Ws[I] : Gap[I] ? L + TEXT(" ") + Ws[I] : L + Ws[I]; if (Width(N, Em) > W && !L.IsEmpty()) { Out.Add(L); L = Ws[I]; } else L = N; } Out.Add(L); }
}
void UDsMenu::Wrapped(const FString& T, float X, float Cy, float W, float Em, float Line, const FLinearColor& Col)
{
	TArray<FString> L; Fold(T, Em, W, L); TGuardValue<bool> R(bRaw, true); for (const FString& One : L) { Text(One, X, Cy, Em, Col); Cy += Line; }
}

void UDsMenu::Underline(float X, float Y, float W, const FLinearColor& Col)
{
	Y += 6; X -= 40; W += 80; const float K = FMath::Min(100.f, W / 2); Img(TEXT("Heading_LeftCap"), X, Y - 7, K, 14, Col); Img(TEXT("Heading_Fill"), X + K, Y - 7, W - 2 * K, 14, Col); Img(TEXT("Heading_RightCap"), X + W - K, Y - 7, K, 14, Col);
}
void UDsMenu::Heading(const TCHAR* T, float X, float Cy, float LineY, float W)
{
	Text(T, X, Cy, 46, Gold); const FLinearColor K = Rgb(160, 142, 84); Img(TEXT("StatHeading_Fill"), X, LineY - 6, W * 0.5f, 12, K); Img(TEXT("StatHeading_Edge"), X + W * 0.5f, LineY - 6, W * 0.6f, 12, K);
}
void UDsMenu::Row(const TCHAR* Icon, const TCHAR* Label, const FString& Value, float X, float Right, float Cy, float In)
{
	ImgC(Icon, X + In + 33, Cy - 4); Text(Label, X + In + 86, Cy, 44, White); Text(Value, Right, Cy, 44, White, 2); Underline(X - 10, Cy + 34, Right - X + 24, LineCol);
}
void UDsMenu::Banner(const FString& T, float Cx, float Cy, float Fill)
{
	Fill += 226; const float Y = Cy - 58, H = 123, Sw = 440, Uc = Sw / 520; Img(TEXT("Frame_Clean_Header_Red_Fill"), Cx - Fill / 2, Y, Fill, H);
	Tile(Files->UiTex(TEXT("menu/Tex_Frame_Clean_Header_Red_SideL")), Cx - Fill / 2 - Sw, Y, Sw, H, FLinearColor::White, SE_BLEND_Translucent, FVector2D(0, 0), FVector2D(Uc, 1)); Tile(Files->UiTex(TEXT("menu/Tex_Frame_Clean_Header_Red_SideR")), Cx + Fill / 2, Y, Sw, H, FLinearColor::White, SE_BLEND_Translucent, FVector2D(1 - Uc, 0), FVector2D(1, 1));
	Text(T, Cx, Cy, 51, White, 1);
}
void UDsMenu::Burden(const TCHAR* Icon, const TCHAR* Label, float Now, float Max, float Right)
{
	ImgC(Icon, 2570, 358); Text(Label, 2624, 363, 44, White); Text(FString::Printf(TEXT("%.1f"), Now), Right - 242, 363, 44, White, 2); Text(TEXT("/"), Right - 200, 363, 44, White, 1); Text(FString::Printf(TEXT("%.1f"), Max), Right, 363, 44, White, 2);
	Underline(2520, 397, Right - 2505, LineCol);
}
void UDsMenu::SlotBox(const FSlot& S, bool bSel)
{
	Img(S.W > 200 ? TEXT("SlotBG_Lg") : S.W > 160 ? TEXT("SlotBG_Med") : TEXT("SlotBG_Sm"), S.X, S.Y, S.W, S.H);
	if (bSel)
	{
		Rect(S.X + 2, S.Y + 2, S.W - 4, S.H - 4, Rgb(6, 34, 29, 0.6f)); const float E = S.W * 0.075f; Img(S.W > 200 ? TEXT("SlotSelected") : S.W > 160 ? TEXT("SlotSelected_Item") : TEXT("SlotSelected_Ring"), S.X - E + 8, S.Y - E + 8, S.W + 2 * E - 16, S.H + 2 * E - 16, Rgb(30, 92, 79));
		const FLinearColor Ed = Rgb(150, 196, 166); Rect(S.X, S.Y, S.W, 4, Ed); Rect(S.X, S.Y + S.H - 4, S.W, 4, Ed); Rect(S.X, S.Y, 4, S.H, Ed); Rect(S.X + S.W - 4, S.Y, 4, S.H, Ed);
	}
	if (UTexture2D* T = PicFor(S.Cat, S.Id))
	{
		const float K = FMath::Min((S.W - 8) / T->GetSizeX(), (S.H - 8) / T->GetSizeY()), W = T->GetSizeX() * K, H = T->GetSizeY() * K; Tile(T, S.X + (S.W - W) / 2, S.Y + (S.H - H) / 2, W, H, FLinearColor::White); if (S.H > 160) Marks(S.Cat, S.Id, S.X, S.Y, S.W, S.H);
	}
	if (S.Num > 0) Text(FString::FromInt(S.Num), S.X + S.W - 18, S.Y + S.H - 30, 46, White, 2);
}
void UDsMenu::Legend(std::initializer_list<TPair<const TCHAR*, const TCHAR*>> L)
{
	Rect(0, 2061, 3840, 2, Rgb(150, 165, 160, 0.55f)); float X = 3655; TArray<TPair<const TCHAR*, const TCHAR*>> R(L);
	for (int32 I = R.Num() - 1; I >= 0; --I) { const float W = Width(R[I].Value, 40), Kx = 50 * (KeyW(R[I].Key) - 1); Text(R[I].Value, X - W, 2110, 40, White); Key(R[I].Key, X - W - 50 - Kx / 2, 2110, 50); X -= W + 138 + Kx; }
}

static bool GTyping = false; static uint64 GTyped = 0;
bool UDsMenu::Hit(std::initializer_list<FKey> Keys) const
{
	if (DsBind::Busy()) return false;
	for (const FKey& K : Keys)
	{
		if (GTyping ? PC->WasInputKeyJustPressed(K) : DsBind::Menu(PC, K)) return true;
		const FKey* S = K == EKeys::Gamepad_DPad_Up ? &EKeys::Gamepad_LeftStick_Up : K == EKeys::Gamepad_DPad_Down ? &EKeys::Gamepad_LeftStick_Down : K == EKeys::Gamepad_DPad_Left ? &EKeys::Gamepad_LeftStick_Left : K == EKeys::Gamepad_DPad_Right ? &EKeys::Gamepad_LeftStick_Right : nullptr;
		if (S && PC->WasInputKeyJustPressed(*S)) return true;
	}
	return false;
}

static const FKey Digits[10] = { EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
bool UDsMenu::Typing() { return GTyping || DsEcho::bWrites || DsBind::Busy(); }
void UDsMenu::Go(EDsTab T) { DsKeys::Close(); DropPend(); Tab = T; Pick = -1; Sel = Top = 0; SetSel = -1; InfoNo = 0; CmdId = 0; Many = 0; bAsk = false; BuildList(); }
void UDsMenu::Toggle(ADsPlayer* P)
{
	APlayerController* Con = P ? Cast<APlayerController>(P->GetController()) : nullptr; if (!Con) return;
	DsKeys::Close(); DropPend(); bOpen = !bOpen; P->bMenu = bOpen; Con->bShowMouseCursor = bOpen; CmdId = 0; Many = 0; bAsk = false;
	if (bOpen) { FInputModeGameAndUI M; M.SetHideCursorDuringCapture(false); Con->SetInputMode(M); Go(Tab); }
	else Con->SetInputMode(FInputModeGameOnly());
}

void UDsMenu::Draw(UCanvas* Canvas, float W, float H, float Dt, ADsPlayer* P)
{
	ReelIdle(); C = Canvas; Pl = P; PC = Cast<APlayerController>(P->GetController()); Files = UDsFiles::Get(P); if (!PC || !Files) return;
	static const bool bShots = FParse::Param(FCommandLine::Get(), TEXT("MenuShots")); if (bShots) Shots(Dt); static const bool bKeys = FParse::Param(FCommandLine::Get(), TEXT("MenuKeys")); if (bKeys) Keys(Dt);

	P->bShow = bOpen && Tab == EDsTab::Equipment; P->ShowH = FMath::Min(H, W * 9 / 16);
	{ FVector P0, D0, P1, D1; if (PC->DeprojectScreenPositionToWorld(W / 2, H / 2, P0, D0) && PC->DeprojectScreenPositionToWorld(W / 2 + 100, H / 2, P1, D1) && PC->PlayerCameraManager) { const float T = FMath::Tan(FMath::Acos(FMath::Clamp((float)FVector::DotProduct(D0, D1), 0.f, 1.f))); if (T > 1e-4f) P->ShowK = 100 / T * FMath::Tan(FMath::DegreesToRadians(PC->PlayerCameraManager->GetFOVAngle() / 2)); } }
	A = FMath::Clamp(A + (bOpen ? Dt : -Dt) * 6, 0.f, 1.f); if (A <= 0) return;
	LoadFont(); Time += Dt;
	const float Uw = FMath::Min(W, H * 16 / 9), Uh = Uw * 9 / 16; Ox = (W - Uw) / 2; Oy = (H - Uh) / 2; U = Uw / 3840;

	float X, Y; bMoved = false; if (bOpen && PC->GetMousePosition(X, Y)) { X = (X - Ox) / U; Y = (Y - Oy) / U; bMoved = FMath::Abs(X - Mx) + FMath::Abs(Y - My) > 1; Mx = X; My = Y; }
	bClick = bOpen && !DsBind::Busy() && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton);

	const float Open = P->Show; auto Shade = [&](float X0, float X1, float A0, float A1)
	{
		if (X1 <= X0) return; const FVector2D Q[4] = { { X0, 0 }, { X1, 0 }, { X1, H }, { X0, H } }; const FLinearColor L(0, 0, 0, A0 * A), R(0, 0, 0, A1 * A); static const int32 Ix[6] = { 0, 1, 2, 0, 2, 3 };
		TArray<FCanvasUVTri> T; for (int32 K = 0; K < 6; K += 3) { FCanvasUVTri I; I.V0_Pos = Q[Ix[K]]; I.V1_Pos = Q[Ix[K + 1]]; I.V2_Pos = Q[Ix[K + 2]]; auto Cl = [&](int32 N) { return N == 0 || N == 3 ? L : R; }; I.V0_Color = Cl(Ix[K]); I.V1_Color = Cl(Ix[K + 1]); I.V2_Color = Cl(Ix[K + 2]); T.Add(I); }
		FCanvasTriangleItem It(T, GWhiteTexture); It.BlendMode = SE_BLEND_Translucent; C->DrawItem(It);
	};
	const float Da = 0.93f, Mi = FMath::Lerp(Da, 0.3f, Open), E0 = Ox + 1250 * U, E1 = Ox + 1620 * U, E2 = Ox + 2150 * U, E3 = Ox + 2520 * U; Shade(0, E0, Da, Da); Shade(E0, E1, Da, Mi); Shade(E1, E2, Mi, Mi); Shade(E2, E3, Mi, Da); Shade(E3, W, Da, Da);
	if (bOpen && Tab == EDsTab::Equipment)
	{
		static bool bDrag = false; if (bClick && Over(1380, 260, 1060, 1760)) bDrag = true; if (!PC->IsInputKeyDown(EKeys::LeftMouseButton)) bDrag = false;
		static float LastX = 0; if (bDrag) P->ShowTurn += (Mx - LastX) * 0.12f * DsStatue::Side();   LastX = Mx; const float Rx = PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX); if (FMath::Abs(Rx) > 0.2f) P->ShowTurn += Rx * 140 * Dt * DsStatue::Side();
	}
	const EDsTab Was = Tab; const bool bDeal = Tab == EDsTab::Inventory && DsTrade::Open(); if (bDeal) DrawTrade(); else DrawTabs(); if (Was != Tab) bClick = false;
	if (!bDeal) switch (Tab)
	{
	case EDsTab::Equipment: DrawEquipment(); break;
	case EDsTab::Inventory: DrawInventory(); break;
	case EDsTab::Status: DrawStatus(); break;
	case EDsTab::Tendency: DrawTendency(); break;
	default: DrawSettings();
	}
	if (bOpen && !GTyping && GTyped != GFrameCounter && Hit({ EKeys::Escape, EKeys::SpaceBar, EKeys::BackSpace, EKeys::Gamepad_FaceButton_Right }))
	{
		if (DsKeys::IsOpen()) { DsKeys::Close(); DsSound::Ui(PC, TEXT("sys_cancel")); } else if (DsHelp::IsOpen()) DsHelp::Close(); else if (Tab == EDsTab::Inventory && !CmdId && DsTrade::Back()) DsSound::Ui(PC, TEXT("sys_cancel")); else if (Tab == EDsTab::Inventory && CmdId) { if (Many) Many = 0; else if (bAsk) bAsk = false; else CmdId = 0; DsSound::Ui(PC, TEXT("sys_cancel")); } else if (Tab == EDsTab::Inventory && InfoNo) { InfoNo = 0; bInfo = !bInfo; } else if (Tab == EDsTab::Equipment && Pick >= 0) Pick = -1; else if (Tab == EDsTab::Settings && SetSel >= 0) SetSel = -1; else Toggle(P);
	}
}

void UDsMenu::DrawTabs()
{
	static const TCHAR* Names[] = { DSW(E880D57F), DSW(35BD6147), DSW(5216BDD7), DSW(044C2E43), DSW(B64845D0) };
	static const TCHAR* Icons[] = { TEXT("StartMenu_Tab_Equip"), TEXT("StartMenu_Tab_Inv"), TEXT("StartMenu_Tab_Status"), TEXT("StartMenu_Tab_Tendency"), TEXT("StartMenu_Tab_Settings") };
	const int32 N = (int32)EDsTab::Count;
	if (bOpen)
	{
		if (Hit({ EKeys::PageUp, EKeys::RightMouseButton, EKeys::ThumbMouseButton, EKeys::Gamepad_LeftShoulder }) || (bClick && Over(880, 60, 84, 110))) Go((EDsTab)(((int32)Tab + N - 1) % N));
		if (Hit({ EKeys::PageDown, EKeys::ThumbMouseButton2, EKeys::Gamepad_RightShoulder }) || (bClick && Over(2876, 60, 84, 110))) Go((EDsTab)(((int32)Tab + 1) % N));
		static const FKey Nums[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five };
		for (int32 I = 0; I < N; ++I) if (Hit({ Nums[I] }) || (bClick && Over(975 + 378 * I, 0, 378, 234))) Go((EDsTab)I);
	}
	Img(TEXT("StartMenu_TopFade"), 0, 0, 3840, 512);
	for (int32 I = 0; I < N; ++I)
	{
		const float X = 975 + 378 * I;
		if ((int32)Tab == I)
		{
			Water(X, 0, 378, 234, Rgb(5, 72, 69), Rgb(0, 4, 4), Rgb(50, 130, 120, 0.32f), 2600); Img(TEXT("StartMenu_Highlight"), X, -20, 378, 250, Rgb(110, 235, 205));
			ImgC(*(FString(Icons[I]) + TEXT("_Selected")), X + 189, 92); Fit(Names[I], X + 189, 182, 42.5f, 352, Rgb(228, 222, 205), 1);
		}
		else ImgC(Icons[I], X + 189, 92, FLinearColor(1, 1, 1, Over(X, 0, 378, 234) ? 1.f : 0.85f));
	}
	for (int32 I = 0; I <= N; ++I) Img(TEXT("StartMenu_TabDivider"), 975 + 378 * I - 16, 0, 32, 280);
	Key(TEXT("Pg Up"), DsPad::EBtn::L1, 924, 112, 56); Key(TEXT("Pg Dn"), DsPad::EBtn::R1, 2917, 112, 56);
	ImgC(TEXT("SoulsCounter_Icon"), FMath::Min(3565.f, 3742 - Width(Num(Ds::Save.Souls), 50) - 60), 78); Text(Num(Ds::Save.Souls), 3742, 78, 50, White, 2);
}

void UDsMenu::Slots(TArray<FSlot>& O) const
{
	const FDsSave& S = Ds::Save; auto Add = [&O](int32 K, int32 Id, int32 Num, float X, float Y, float W, float H, const TCHAR* N) { O.Add({ K, Id, Num, X, Y, W, H, N }); };
	Add(DsWeapon, S.R[0], 0, 198, 541, 252, 289, DSW(C4F78E3F)); Add(DsWeapon, S.R[1], 0, 471, 541, 252, 289, DSW(C5F78FD2));
	Add(DsWeapon, S.L[0], 0, 198, 922, 252, 289, DSW(E4B6243C)); Add(DsWeapon, S.L[1], 0, 471, 922, 252, 289, DSW(E7B628F5));
	Add(DsArmour, S.Arm[0], 0, 799, 541, 252, 289, DSW(AC576291)); Add(DsArmour, S.Arm[1], 0, 1071, 541, 252, 289, DSW(F63EAAC0));
	Add(DsArmour, S.Arm[2], 0, 799, 922, 252, 289, DSW(C4A74507)); Add(DsArmour, S.Arm[3], 0, 1071, 922, 252, 289, DSW(D727CB29));
	TMap<int32, int32> Am[2]; for (int32 W : S.Weps) if (const FDsWep* X = Ds::Wep.Find(W)) if (X->Cat == 13 || X->Cat == 14) ++Am[X->Cat - 13].FindOrAdd(W);
	static const TCHAR* An[4] = { DSW(0CC71507), DSW(0DC7169A), DSW(15E90BCD), DSW(12E90714) };
	for (int32 I = 0; I < 4; ++I) { TArray<int32> K; Am[I / 2].GetKeys(K); const int32 Id = K.IsValidIndex(I % 2) ? K[I % 2] : 0; Add(DsWeapon, Id, Id ? Am[I / 2][Id] : 0, I % 2 ? 471 : 303, I / 2 ? 1478 : 1310, 148, 148, An[I]); }
	Add(DsRing, S.Ring[0], 0, 904, 1310, 148, 148, DSW(04B84D70)); Add(DsRing, S.Ring[1], 0, 1071, 1310, 148, 148, DSW(07B85229));
	static const TCHAR* In[5] = { DSW(56D993C1), DSW(53D98F08), DSW(54D9909B), DSW(59D9987A), DSW(5AD99A0D) };
	for (int32 I = 0; I < 5; ++I) { const int32 Id = S.Belt.IsValidIndex(I) ? S.Belt[I] : 0; const int32* N = S.Goods.Find(Id); Add(DsGoods, Id, N ? *N : 0, 271 + 200.f * I, 1742, 180, 204, In[I]); }
}
void UDsMenu::Candidates(TArray<TPair<int32, int32>>& O, int32 S) const
{
	const FDsSave& V = Ds::Save; auto Add = [&O](int32 K, int32 Id) { O.AddUnique(TPair<int32, int32>(K, Id)); };
	if (S < 4) { for (int32 W : V.Weps) if (const FDsWep* X = Ds::Wep.Find(W)) if (X->Cat != 13 && X->Cat != 14 && (S < 2 ? X->bRight : X->bLeft)) Add(DsWeapon, W); }
	else if (S < 8) { for (int32 I : V.Arms) if (const FDsArm* X = Ds::Arm.Find(I)) if (X->Slot == S - 4) Add(DsArmour, I); }
	else if (S >= 12 && S < 14) { for (int32 I : V.Rings) Add(DsRing, I); }
	else if (S >= 14) { for (const auto& G : V.Goods) if (const FDsGood* X = Ds::Good.Find(G.Key)) if (DsMenuUse::Belt(X) && G.Value > 0) Add(DsGoods, G.Key); }
}
void UDsMenu::Equip(int32 S, int32 Id)
{
	FDsSave& V = Ds::Save;
	if (S < 2) V.R[S] = Id; else if (S < 4) V.L[S - 2] = Id; else if (S < 8) V.Arm[S - 4] = Id;
	else if (S >= 12 && S < 14) { if (Id && V.Ring[13 - S] == Id) V.Ring[13 - S] = 0; V.Ring[S - 12] = Id; }
	else if (S >= 14)
	{
		const int32 I = S - 14, Old = V.Belt.Find(Id); const bool bHas = V.Belt.IsValidIndex(I);
		if (!Id) { if (bHas) V.Belt.RemoveAt(I); } else if (Old != INDEX_NONE) { if (bHas) V.Belt.Swap(Old, I); } else if (bHas) V.Belt[I] = Id; else V.Belt.Add(Id);
		V.At = V.Belt.Num() ? FMath::Clamp(V.At, 0, V.Belt.Num() - 1) : 0;
	}
	else return;
	Pl->Dress(); Pl->Hp = FMath::Min(Pl->Hp, Pl->HpMax); Ds::Store();
}

void UDsMenu::Attributes(float X, float Right, float Y)
{
	for (int32 I = 0; I < 8; ++I) Row(*(FString(TEXT("StatIcon_")) + DsEight::Pic[I]), DsEight::Word[I], FString::FromInt(Ds::Save.Stat[I]), X, Right, Y + 82.2f * I);
}
static FString Attack(int32 Id) { return Num((float)Ds::Hits(Id)); }
static FVector Resist() { FVector R = Ds::BaseResist(); for (int32 Id : Ds::Save.Arm) if (const FDsArm* A = Ds::Arm.Find(Id)) R += FVector(A->Bleed, A->Poison, A->Plague); return R; }

static FString Blurb(int32 K, int32 Id)
{
	if (K == DsWeapon) return DSW(763029B6) TEXT(" ") + Attack(Id);
	if (K == DsArmour) { const FDsArm* X = Ds::Arm.Find(Id); return X ? FString::Printf(DSW(90D0ADDC) TEXT(" %.0f   ") DSW(0BFB88C8) TEXT(" %.0f   ") DSW(4DBC6CFD) TEXT(" %.0f"), X->Phys, X->Mag, X->Fire) : FString(); }
	if (K == DsGoods) { const FDsGood* X = Ds::Good.Find(Id); return X ? X->Info : FString(); }
	const FDsRing* X = Ds::Ring.Find(Id); return X ? X->Info : FString();
}

void UDsMenu::StatPage(int32 No)
{
	const float X = 2501, W = 1202, Y = 536, B = 1981, Hm = B - Y - 232;
	Img(TEXT("Frame_Clean_SubHeader_L"), X, Y, 144, 88); Img(TEXT("Frame_Clean_SubHeader_Fill"), X + 144, Y, W - 288, 88); Img(TEXT("Frame_Clean_SubHeader_R"), X + W - 144, Y, 144, 88);
	Img(TEXT("Frame_Clean_L"), X, Y + 88, 144, Hm); Img(TEXT("Frame_Clean_Fill"), X + 144, Y + 88, W - 288, Hm); Img(TEXT("Frame_Clean_R"), X + W - 144, Y + 88, 144, Hm);
	Img(TEXT("Frame_Clean_LL"), X, B - 144, 144, 144); Img(TEXT("Frame_Clean_Bottom"), X + 144, B - 144, W - 288, 144); Img(TEXT("Frame_Clean_LR"), X + W - 144, B - 144, 144, 144);
	Banner(Ds::Save.Name, 3102, 473, 300);
	Text(Ds::Classes.IsValidIndex(Ds::Save.Class) ? Ds::Classes[Ds::Save.Class].Name : FString(), 2582, 577, 41, White); Text(Ds::Save.Gender ? DSW(B7EE369A) : DSW(F45D98A3), 3621, 577, 41, White, 2);
	ImgC(TEXT("Frame_Clean_SubHeader_Decor_Small"), 3101, 579, FLinearColor(1, 1, 1, 0.6f));
	if (No == 0)
	{
		Row(TEXT("StatIcon_SoulLevel"), DSW(A3505D82), FString::FromInt(Ds::Save.Level()), 2581, 3621, 708); Row(TEXT("StatIcon_Souls"), DSW(CCD7CB88), Num(Ds::Save.Souls), 2581, 3621, 790); Row(TEXT("StatIcon_SoulNextLevel"), DSW(E884F7C2), Num(Ds::LevelCost()), 2581, 3621, 872);
		Heading(DSW(B438B5DE), 2581, 1024, 1057, 960); Attributes(2581, 3621, 1121);
	}
	else if (No == 1)
	{ static const TCHAR* Ic[4] = { TEXT("StatIcon_RWeapon_1"), TEXT("StatIcon_RWeapon_2"), TEXT("StatIcon_LWeapon_1"), TEXT("StatIcon_LWeapon_2") };
		static const TCHAR* Nn[4] = { DSW(A640CE4A), DSW(A540CCB7), DSW(22C03505), DSW(1FC0304C) }; const int32 Ids[4] = { Ds::Save.R[0], Ds::Save.R[1], Ds::Save.L[0], Ds::Save.L[1] };
		Heading(DSW(B7B97865), 2581, 708, 741, 960); for (int32 I = 0; I < 4; ++I) Row(Ic[I], Nn[I], Attack(Ids[I]), 2581, 3621, 805 + 82.2f * I);
		Row(TEXT("StatIcon_Power_Magic"), DSW(F42D4A0D), Num(100 * Ds::Save.Stat[DsMag]), 2581, 3621, 1216); Row(TEXT("StatIcon_Power_Miracle"), DSW(1DEE6205), Num(100 * Ds::Save.Stat[DsFai]), 2581, 3621, 1298);
	}
	else
	{
		const FVector Df = Pl->Defence(), Rs = Resist(); Heading(DSW(A191D819), 2581, 708, 741, 960); Row(TEXT("StatIcon_Defense_Physical"), DSW(90D0ADDC), Num(Df.X), 2581, 3621, 805); Row(TEXT("StatIcon_Defense_Magic"), DSW(0BFB88C8), Num(Df.Y), 2581, 3621, 887); Row(TEXT("StatIcon_Defense_Fire"), DSW(4DBC6CFD), Num(Df.Z), 2581, 3621, 969);
		Heading(DSW(FD1C1833), 2581, 1121, 1154, 960); Row(TEXT("StatIcon_Resist_Bleed"), DSW(C04D3475), Num(Rs.X), 2581, 3621, 1218); Row(TEXT("StatIcon_Resist_Poison"), DSW(1BD17D9B), Num(Rs.Y), 2581, 3621, 1300); Row(TEXT("StatIcon_Resist_Plague"), DSW(EB53CDCD), Num(Rs.Z), 2581, 3621, 1382);
	}
}

void UDsMenu::DrawEquipment()
{
	TArray<FSlot> S; Slots(S); Slot = FMath::Clamp(Slot, 0, S.Num() - 1);
	const bool bYes = bOpen && Hit({ EKeys::E, EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom });
	if (Pick < 0 && bOpen)
	{
		FVector2D D(0, 0);
		if (Hit({ EKeys::W, EKeys::Up, EKeys::Gamepad_DPad_Up })) D.Y = -1; if (Hit({ EKeys::S, EKeys::Down, EKeys::Gamepad_DPad_Down })) D.Y = 1;
		if (Hit({ EKeys::A, EKeys::Left, EKeys::Gamepad_DPad_Left })) D.X = -1; if (Hit({ EKeys::D, EKeys::Right, EKeys::Gamepad_DPad_Right })) D.X = 1;
		if (!D.IsZero())
		{
			auto Mid = [&S](int32 I) { return FVector2D(S[I].X + S[I].W / 2, S[I].Y + S[I].H / 2); }; double Best = 1e9; int32 To = Slot;
			for (int32 I = 0; I < S.Num(); ++I) if (I != Slot) { const FVector2D V = Mid(I) - Mid(Slot); const double Al = V | D, Ac = FMath::Abs(V.X * D.Y - V.Y * D.X); if (Al > 20 && Al + Ac * 2.5 < Best) { Best = Al + Ac * 2.5; To = I; } }
			Slot = To;
		}
		bool bOn = false; for (int32 I = 0; I < S.Num(); ++I) if (Over(S[I].X, S[I].Y, S[I].W, S[I].H)) { if (bMoved || bClick) Slot = I; bOn = Slot == I; }
		const bool bAmmo = Slot >= 8 && Slot < 12;
		if (!bAmmo && Hit({ EKeys::R, EKeys::Gamepad_FaceButton_Left })) { Equip(Slot, 0); S.Reset(); Slots(S); }
		if (!bAmmo && (bYes || (bClick && bOn))) { Pick = Slot; PickSel = 0; bClick = false; }
	}
	else if (bOpen)
	{
		TArray<TPair<int32, int32>> L; Candidates(L, Pick);
		PickSel += (int32)Hit({ EKeys::S, EKeys::Down, EKeys::Gamepad_DPad_Down, EKeys::MouseScrollDown }) - (int32)Hit({ EKeys::W, EKeys::Up, EKeys::Gamepad_DPad_Up, EKeys::MouseScrollUp }); PickSel = FMath::Clamp(PickSel, 0, FMath::Max(0, L.Num() - 1));
		bool bTake = bYes; const int32 From = FMath::Clamp(PickSel - 3, 0, FMath::Max(0, L.Num() - 6));
		for (int32 I = From; I < FMath::Min(L.Num(), From + 6); ++I) if (Over(140, 491 + 244.f * (I - From), 1240, 222)) { if (bMoved || bClick) PickSel = I; bTake |= bClick; }
		if (bTake && L.IsValidIndex(PickSel)) { Equip(Pick, L[PickSel].Value); Pick = -1; S.Reset(); Slots(S); }
	}
	if (bOpen && (Hit({ EKeys::F, EKeys::Gamepad_FaceButton_Top }) || (bClick && Over(3050, 1890, 104, 104)))) Page = (Page + 1) % 3;

	const FSlot& Q = S[Slot];
	Img(TEXT("Storage_FocusGlow"), 130, 297, 1260, 150, Rgb(10, 84, 66, 0.7f)); Text(Q.Name, 754, 326, 36.2f, Gold, 1); Text(Q.Id > 0 ? Ds::NameOf(Q.Cat, Q.Id) : FString(TEXT("Empty")), 759, 396, 52, Q.Id > 0 ? White : Rgb(130, 130, 128), 1); Underline(140, 441, 1240, White);
	if (Pick < 0)
	{
		auto Head = [this](const TCHAR* T, float Cx, float Cy, float W) { Text(T, Cx, Cy, 40, White, 1); Underline(Cx - W / 2, Cy + 30, W, Rgb(200, 200, 196)); };
		Head(DSW(2237B50A), 460, 496, 556); Head(DSW(42721E13), 1061, 496, 556); Head(DSW(6078FA13), 460, 876, 556); Head(DSW(080E0597), 460, 1265, 556); Head(DSW(01DF1337), 1061, 1265, 556); Head(DSW(8F279BD8), 761, 1697, 1160);
		ImgC(TEXT("AmmoIcon_Arrows"), 246, 1385); ImgC(TEXT("AmmoIcon_Bolts"), 246, 1553);
		for (int32 I = 0; I < S.Num(); ++I) SlotBox(S[I], I == Slot); if (!DsOpt::bHelmet && S[4].Id > 0) Tile(Files->UiTex(TEXT("menu/key_hidden")), 808, 772, 56, 56, FLinearColor::White);
		ImgC(TEXT("ArmorBG"), 1061, 880, FLinearColor(1, 1, 1, 0.16f), 0.94f); ImgC(TEXT("ArmorBG_B"), 1061, 880);
	}
	else
	{
		TArray<TPair<int32, int32>> L; Candidates(L, Pick); const int32 From = FMath::Clamp(PickSel - 3, 0, FMath::Max(0, L.Num() - 6));
		if (!L.Num()) Text(TEXT("Nothing to equip here"), 759, 620, 46, Rgb(130, 130, 128), 1);
		for (int32 I = From; I < FMath::Min(L.Num(), From + 6); ++I)
		{
			const float Y = 500 + 244.f * (I - From); if (I == PickSel) Img(TEXT("InvSelected_Glow"), 140, Y - 9, 1240, 222, Teal);
			FSlot B{ L[I].Key, L[I].Value, 0, 160, Y, 180, 204, FString() }; if (const int32* N = L[I].Key == DsGoods ? Ds::Save.Goods.Find(L[I].Value) : nullptr) B.Num = *N; SlotBox(B, false);
			if (L[I].Value == Q.Id) Img(TEXT("InvEquipped_Icon"), 164, Y + 4, 58, 58);
			Text(Ds::NameOf(L[I].Key, L[I].Value), 384, Y + 48, 50, White); Underline(374, Y + 92, 960, LineCol); { TArray<FString> Bl; if (DsWords::Foreign()) Fold(Blurb(L[I].Key, L[I].Value), 42, 940, Bl); Text(Bl.Num() ? Bl[0] : DsWords::Of(Blurb(L[I].Key, L[I].Value)).Left(52), 384, Y + 146, 42, Desc); }
		}
	}

	const float Bd = Ds::Burden(), Mb = FMath::Max(1.f, Ds::MaxBurden()); Burden(TEXT("StatIcon_EquipBurden"), DSW(15BFC811), Bd, Mb, 3356); ImgC(TEXT("EqRatio_Container"), 3518, 350, FLinearColor::White, 1.09f);
	Text(FString::Printf(TEXT("%.1f%%"), Bd / Mb * 100), 3523, 351, 41, Rgb(12, 12, 12), 1);
	StatPage(Page); Key(TEXT("F"), 3102, 1943, 108); Dots(3, Page, 3102, 1902);
	if (Pick >= 0) Legend({ { TEXT("E"), TEXT("EQUIP") }, { TEXT("space"), DSW(27164D5E) } }); else Legend({ { TEXT("E"), DSW(19D2EA0A) }, { TEXT("R"), DSW(985E2BD2) }, { TEXT("space"), DSW(C5904AEE) } });
}

void UDsMenu::BuildList()
{
	List.Reset(); const FDsSave& V = Ds::Save;
	auto Goods = [this, &V](int32 T0, int32 T1) { for (const auto& G : V.Goods) if (const FDsGood* X = Ds::Good.Find(G.Key)) if (G.Value > 0 && (X->Type == T0 || X->Type == T1)) List.Add({ DsGoods, G.Key }); };
	auto Weps = [this, &V](bool bAmmo) { for (int32 W : V.Weps) if (const FDsWep* X = Ds::Wep.Find(W)) if ((X->Cat == 13 || X->Cat == 14) == bAmmo) { if (bAmmo) List.AddUnique(TPair<int32, int32>(DsWeapon, W)); else List.Add({ DsWeapon, W }); } };
	switch (Cat)
	{
	case 0: Goods(0, 3); break;
	case 1: Goods(2, 2); break;
	case 2: Goods(1, 1); break;
	case 3: Weps(false); break;
	case 4: Weps(true); break;
	case 5: for (int32 I : V.Arms) List.Add({ DsArmour, I }); break;
	case 6: for (int32 I : V.Rings) List.Add({ DsRing, I }); break;
	case 7: for (int32 I : V.Known) if (DsMagic::Find(I)) List.Add({ DsNone, I }); break;
	default: break;
	}
	if (bSorted) List.StableSort([](const TPair<int32, int32>& L, const TPair<int32, int32>& R) { return NameFor(L.Key, L.Value) < NameFor(R.Key, R.Value); });
	Sel = FMath::Clamp(Sel, 0, FMath::Max(0, List.Num() - 1));
}
static float Weight(int32 K, int32 Id) { return Ds::WeightOf(K, Id) * (K == DsGoods ? Ds::Save.Goods.FindRef(Id) : 1); }
static float ItemBurden() { return Ds::Carried(); }

static int32 WornAs(int32 K, int32 Id)
{
	const FDsSave& V = Ds::Save; if (K == DsNone) return V.Mem.Contains(Id); if (K == DsGoods) return V.Belt.Contains(Id) ? 2 : 0; if (K == DsRing) return V.Ring[0] == Id || V.Ring[1] == Id;
	if (K == DsWeapon) return V.R[0] == Id || V.R[1] == Id || V.L[0] == Id || V.L[1] == Id; for (int32 X : V.Arm) if (X == Id) return 1; return 0;
}

void UDsMenu::ItemRow(int32 K, int32 Id, float Y, bool bSel)
{
	if (bSel) { Img(TEXT("InvSelected_Glow"), 220, Y + 5, 2180, 222, Teal); Img(TEXT("InvSelected_Outline"), 209, Y - 4, 2202, 240, Teal); }
	FSlot B{ K, Id, 0, 227, Y + 14, 180, 204, FString() }; if (const int32* N = K == DsGoods ? Ds::Save.Goods.Find(Id) : nullptr) B.Num = *N; SlotBox(B, false);
	if (WornAs(K, Id)) Img(TEXT("InvEquipped_Icon"), 232, Y + 18, 58, 58);
	Text(NameFor(K, Id), 453, Y + 61, 53, White); Underline(443, Y + 104, 1440, LineCol); RowStats(K, Id, Y); if (K != DsNone) { ImgC(TEXT("StatIcon_Weight"), 2136, Y + 160); Text(FString::Printf(TEXT("%.1f"), Weight(K, Id)), 2351, Y + 163, 46, White, 2); }
	if (!bSel) Rect(222, Y + 229, 2176, 3, Rgb(255, 255, 255, 0.07f));
}

void UDsMenu::DrawInventory()
{
	static const TCHAR* Names[8] = { DSW(132E20BC), DSW(6591FB36), DSW(EB690EEC), DSW(F80BBC0D), DSW(AD36AD56), DSW(980E7A0F), DSW(170369D3), DSW(36ACACBB) };
	static const TCHAR* Ic[8] = { TEXT("Items"), TEXT("Upgrades"), TEXT("KeyItems"), TEXT("Weapons"), TEXT("Ammo"), TEXT("Armor"), TEXT("Rings"), TEXT("Magic") };
	const int32 Vis = 5;
	if (GoodsSeen != Ds::Save.Goods.Num()) { GoodsSeen = Ds::Save.Goods.Num(); BuildList(); }
	if (bOpen && !CmdId)
	{
		int32 To = Cat; if (Hit({ EKeys::Left, EKeys::A, EKeys::Gamepad_DPad_Left }) || (bClick && Over(130, 465, 72, 72))) To = (Cat + 7) % 8; if (Hit({ EKeys::Right, EKeys::D, EKeys::Gamepad_DPad_Right }) || (bClick && Over(1483, 465, 72, 72))) To = (Cat + 1) % 8;
		for (int32 I = 0; I < 8; ++I) if (bClick && Over(226 + 156.2f * I, 430, 142, 142)) To = I;
		if (To != Cat) { Cat = To; Sel = Top = InfoNo = 0; BuildList(); }
		Sel += (int32)Hit({ EKeys::S, EKeys::Down, EKeys::Gamepad_DPad_Down, EKeys::MouseScrollDown }) - (int32)Hit({ EKeys::W, EKeys::Up, EKeys::Gamepad_DPad_Up, EKeys::MouseScrollUp });
		Sel = FMath::Clamp(Sel, 0, FMath::Max(0, List.Num() - 1)); Top = FMath::Clamp(Top, FMath::Max(0, Sel - Vis + 1), Sel);
		bool bUse = Hit({ EKeys::E, EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom }); const int32 T0 = Top;
		for (int32 I = T0; I < FMath::Min(List.Num(), T0 + Vis); ++I) if (Over(222, 593 + 228.f * (I - T0), InfoNo ? 196 : 2176, 228)) { if (bMoved || bClick) Sel = I; bUse |= bClick && !InfoNo; }
		if (Hit({ EKeys::G, EKeys::Gamepad_RightThumbstick })) { bSorted = !bSorted; BuildList(); }

		if (List.IsValidIndex(Sel) && (Hit({ EKeys::R, EKeys::Gamepad_FaceButton_Left }) || (bClick && Over(1359, 1895, 100, 100)))) { InfoNo = InfoNext(InfoNo, List[Sel].Key, List[Sel].Value); bInfo = !bInfo; }
		if (Hit({ EKeys::F, EKeys::Gamepad_FaceButton_Top }) || (bClick && Over(3050, 1893, 100, 100))) { Side = (Side + 1) % 4; bInfo = !bInfo; }
		if (bUse && List.IsValidIndex(Sel))
		{
			const int32 K = List[Sel].Key, Id = List[Sel].Value; const FDsSave& V = Ds::Save;
			if (K == DsWeapon) { const FDsWep* W = Ds::Wep.Find(Id); if (W && W->Cat != 13 && W->Cat != 14) Equip(W->bGuard && W->Cat >= 10 && W->bLeft ? 2 : 0, Id); }
			else if (K == DsArmour) { if (const FDsArm* X = Ds::Arm.Find(Id)) Equip(4 + X->Slot, Id); }
			else if (K == DsRing) Equip(V.Ring[0] && !V.Ring[1] ? 13 : 12, Id);
			else if (K == DsGoods) { TArray<int32> L; Commands(Id, L); if (L.Num()) { CmdId = Id; CmdSel = 0; Many = 0; bAsk = false; CmdFrame = GFrameCounter; bClick = false; DsSound::Ui(PC, TEXT("sys_small_window_open")); } }
		}
	}
	Text(Names[Cat], 240, 375, 53, White); Underline(205, 408, Width(Names[Cat], 53) + 70, White);
	for (int32 I = 0; I < 8; ++I)
	{
		const float Cx = 296 + 156.2f * I; ImgC(*(FString(TEXT("InvTab_")) + Ic[I] + (I == Cat ? TEXT("_Selected") : TEXT("_Unselected"))), Cx, 501);
		if (I == Cat) Water(Cx - 69, 432, 138, 138, Rgb(255, 205, 40, 0.1f), Rgb(90, 50, 5, 0.25f), Rgb(255, 205, 60, 0.07f), 1400);
	}
	Key(TEXT("left"), 166, 503, 68); Key(TEXT("right"), 1519, 503, 68);

	Rect(222, 590, 2177, 1373, FLinearColor(0, 0, 0, 0.6f)); ListFrame(582);
	for (int32 I = Top; I < FMath::Min(List.Num(), Top + Vis); ++I) ItemRow(List[I].Key, List[I].Value, 593 + 228.f * (I - Top), I == Sel);
	if (List.Num() > Vis) { const float H = 1110.f, Q = H * Vis / List.Num(); Rect(2420, 610, 8, H, Rgb(60, 60, 58)); Rect(2418, 610 + (H - Q) * Top / (List.Num() - Vis), 12, Q, Gold); }
	const TPair<int32, int32> Now = List.IsValidIndex(Sel) ? List[Sel] : TPair<int32, int32>(Cat == 7 ? DsNone : DsGoods, 0); InfoPage(Now.Key, Now.Value, InfoNo, 582); Key(TEXT("R"), 1409, 1944, 108);

	Burden(TEXT("StatIcon_ItemBurden"), DSW(1E9A3890), ItemBurden(), Ds::MaxItemBurden(), 3652);
	RightCard(Reel(), Now.Key, Now.Value, NameFor(Now.Key, Now.Value), Side); TradeButton();
	if (CmdId) { DrawCommands(); Legend({ { TEXT("E"), DSW(19D2EA0A) }, { TEXT("space"), DSW(27164D5E) } }); } else Legend({ { TEXT("G"), DSW(E3239132) }, { TEXT("E"), DSW(19D2EA0A) }, { TEXT("space"), DSW(C5904AEE) } });
}

void UDsMenu::Commands(int32 Id, TArray<int32>& O) const
{
	O.Reset(); const FDsGood* G = Ds::Good.Find(Id); const int32* N = Ds::Save.Goods.Find(Id); if (!G || !N || *N <= 0) return;
	if (G->Type == 0 || G->Type == 3) O.Add(0); if (DsMenuUse::Belt(G)) O.Add(1);
}

static const TCHAR* UseQuestion(int32 Id, const FDsGood& G)
{
	const int32 M = (int32)G.F(TEXT("goods.yesNoDialogMessageId"));
	switch (M) { case 10030020: return DSW(F76CF110); case 10010710: return DSW(E3230548); case 10010712: return DSW(E523086E); case 20000440: return DSW(08300914); case 20000432: return DSW(042DC431); default: break; }
	return M == 0 && !G.Fx.Contains(TEXT("goods.yesNoDialogMessageId")) && G.Type == 3 ? DSW(F76CF110) : nullptr;
}
void UDsMenu::Counter(int32& Now, int32 Have, float Y, bool bNew)
{
	auto Hold = [this](std::initializer_list<FKey> Ks) { const float Dt = FMath::Max(0.001f, FApp::GetDeltaTime()); for (const FKey& K : Ks) { if (DsBind::Menu(PC, K)) return true; const float Hd = DsBind::MenuTime(PC, K) - 0.4f; if (Hd > 0 && FMath::FloorToInt(Hd / 0.06f) != FMath::FloorToInt((Hd - Dt) / 0.06f)) return true; } return false; };
	int32 D = bNew ? 0 : (int32)Hold({ EKeys::D, EKeys::Right, EKeys::Gamepad_DPad_Right }) - (int32)Hold({ EKeys::A, EKeys::Left, EKeys::Gamepad_DPad_Left }); if (!bNew && bClick && Over(1640, Y - 20, 90, 110)) { D = -1; bClick = false; } if (!bNew && bClick && Over(2110, Y - 20, 90, 110)) { D = 1; bClick = false; }
	const int32 Was = Now; if (D) Now = Now + D < 1 ? Have : Now + D > Have ? 1 : Now + D; if (Was != Now) DsSound::Ui(PC, TEXT("sys_parameter"));
	Img(TEXT("LevelUp_AttributeArrow_L"), 1660, Y + 8, 52, 52); Img(TEXT("LevelUp_AttributeArrow_R"), 2128, Y + 8, 52, 52); Text(FString::Printf(TEXT("%d / %d"), Now, Have), 1920, Y + 34, 53, White, 1);
}
void UDsMenu::DrawCommands()
{
	const FDsGood* G = Ds::Good.Find(CmdId); TArray<int32> L; Commands(CmdId, L); if (!G || !L.Num()) { CmdId = 0; bAsk = false; return; }
	const bool bNew = GFrameCounter == CmdFrame;
	const FDsSave& V = Ds::Save; const bool bCan = Pl && !Pl->bDead && Pl->DeadFor <= 0 && !Pl->Busy() && DsMenuUse::Allowed(CmdId);
	const TCHAR* Q = UseQuestion(CmdId, *G); const int32 Have = V.Goods.FindRef(CmdId), Worth = G->bUse ? int32(G->F(TEXT("soul"))) : 0; if (Many) Many = FMath::Clamp(Many, 1, FMath::Max(1, Have));
	TArray<FString> Rows, Title; TArray<bool> On;
	auto Split = [this, &Title](const FString& T) { if (DsWords::Foreign()) { Fold(T, 53, 1150, Title); for (FString& X : Title) X = FString::Chr(DsWords::Join) + X; } else DsWords::Of(T).ParseIntoArrayLines(Title, false); };
	if (Many) { Split(DSW(3024F6D1)); Rows.Add(DSW(468E2586)); Rows.Add(DSW(3B7EDA7C)); On.Add(bCan); On.Add(true); }
	else if (bAsk && Q) { Split(Q); Rows.Add(DSW(468E2586)); Rows.Add(DSW(3B7EDA7C)); On.Add(true); On.Add(true); }
	else { Title.Add(Ds::NameOf(DsGoods, CmdId)); for (int32 K : L) { Rows.Add(K == 0 ? FString(DSW(9240A851)) : V.Belt.Contains(CmdId) ? FString(TEXT("Remove")) : FString(TEXT("Equip"))); On.Add(K == 0 ? bCan : V.Belt.Contains(CmdId) || V.Belt.Num() < 5); } }
	int32& S = bAsk || Many ? AskSel : CmdSel; S = FMath::Clamp(S, 0, Rows.Num() - 1);
	const float Mh = Many ? 150.f : 0.f, H = 250.f + 70 * Title.Num() + 96 * Rows.Num() + Mh, Y = 1080 - H / 2; Rect(0, 0, 3840, 2160, FLinearColor(0, 0, 0, 0.75f)); Popup(1280, Y, 1280, H);
	for (int32 I = 0; I < Title.Num(); ++I) Fit(Title[I], 1920, Y + 110 + 70 * I, 53, 1180, White, 1); const float Top0 = Y + 170 + 70 * Title.Num(), At = Top0 + Mh; Underline(1500, Top0 - 80, 840, LineCol);
	if (Many)
	{
		Counter(Many, Have, Top0, bNew); if (Worth > 0) { ImgC(TEXT("StatIcon_Souls"), 1820, Top0 + 100, White, 0.8f); Text(FString::FormatAsNumber(Worth * Many), 1860, Top0 + 102, 46, Gold); }
	}
	bool bGo = false; const int32 Was = S;
	if (!bNew) { S = FMath::Clamp(S + (int32)Hit({ EKeys::S, EKeys::Down, EKeys::Gamepad_DPad_Down, EKeys::MouseScrollDown }) - (int32)Hit({ EKeys::W, EKeys::Up, EKeys::Gamepad_DPad_Up, EKeys::MouseScrollUp }), 0, Rows.Num() - 1); bGo = Hit({ EKeys::E, EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom }); }
	for (int32 I = 0; I < Rows.Num(); ++I)
	{
		const float Cy = At + 48 + 96 * I; if (!bNew && Over(1480, Cy - 46, 880, 92)) { if (bMoved) S = I; if (bClick) { S = I; bGo = true; } }
		if (S == I) Tile(Files->UiTex(TEXT("menu/Tex_Centered_Short_Highlight")), 1480, Cy - 80, 880, 160, FLinearColor(0.352f, 0.352f, 0.352f), SE_BLEND_Additive);
		Text(Rows[I], 1920, Cy, 53, !On[I] ? Rgb(90, 90, 88) : S == I ? White : Rgb(150, 150, 148), 1);
	}
	if (Was != S) DsSound::Ui(PC, TEXT("sys_cursor")); if (!bGo) return; bClick = false;
	if (!On[S]) { DsSound::Ui(PC, TEXT("sys_failed")); return; }
	if (Many) { const int32 Nw = Many; Many = 0; if (S == 1) { DsSound::Ui(PC, TEXT("sys_cancel")); return; } DsMenuUse::Count = Nw; DsMenuUse::Want = CmdId; CmdId = 0; DsSound::Ui(PC, TEXT("sys_decide")); return; }
	if (bAsk) { bAsk = false; if (S == 1) { DsSound::Ui(PC, TEXT("sys_cancel")); return; } if (!bCan) { DsSound::Ui(PC, TEXT("sys_failed")); return; } DsMenuUse::Want = CmdId; CmdId = 0; DsSound::Ui(PC, TEXT("sys_decide")); return; }
	if (L[S] == 1) { const int32 On1 = V.Belt.Find(CmdId); if (On1 != INDEX_NONE) Equip(14 + On1, 0); else Equip(14 + V.Belt.Num(), CmdId); CmdId = 0; DsSound::Ui(PC, TEXT("sys_decide")); return; }
	if (Worth > 0 && Have > 1) { Many = 1; AskSel = 0; CmdFrame = GFrameCounter; DsSound::Ui(PC, TEXT("sys_small_window_open")); return; }
	if (Q) { bAsk = true; AskSel = 0; CmdFrame = GFrameCounter; DsSound::Ui(PC, TEXT("sys_small_window_open")); return; }
	DsMenuUse::Want = CmdId; CmdId = 0; DsSound::Ui(PC, TEXT("sys_decide"));
}

void UDsMenu::DrawStatus()
{
	const FDsSave& V = Ds::Save; const float Y0 = 410, H = 1586; Nine(Frame, 111, Y0 + 4, 1198, H - 8, 144); Nine(Frame, 1323, Y0 + 4, 1198, H - 8, 144); Nine(Frame, 2535, Y0 + 4, 1198, H - 8, 144); Banner(V.Name, 1921, 367, 784);
	const float A1 = 202, B1 = 1218;
	Row(TEXT("StatIcon_Class"), DSW(20B1DE58), Ds::Classes.IsValidIndex(V.Class) ? Ds::Classes[V.Class].Name : FString(), A1, B1, 600); Row(V.Gender ? TEXT("StatIcon_Gender_Female") : TEXT("StatIcon_Gender_Male"), DSW(C84E28E1), V.Gender ? DSW(B7EE369A) : DSW(F45D98A3), A1, B1, 682);
	Row(TEXT("StatIcon_SoulLevel"), DSW(A3505D82), FString::FromInt(V.Level()), A1, B1, 851); Row(TEXT("StatIcon_Souls"), DSW(CCD7CB88), Num(V.Souls), A1, B1, 934); Row(TEXT("StatIcon_SoulNextLevel"), DSW(C08925A6), Num(Ds::LevelCost()), A1, B1, 1016);
	Heading(DSW(B438B5DE), A1, 1155, 1188, 960); Attributes(A1, B1, 1252);

	const float A2 = 1413, B2 = 2429; auto Two = [this, B2](const FString& N, float Cy) { Text(N, B2 - 238, Cy, 44, White, 2); Text(TEXT("/"), B2 - 199, Cy, 44, White, 1); };
	Heading(DSW(424AB4E4), A2, 502, 535, 960);
	Row(TEXT("StatIcon_HP"), DSW(5A36B0F8), Num(Pl->HpMax), A2, B2, 600); Two(Num(Pl->Hp), 600); Row(TEXT("StatIcon_MP"), DSW(18431505), Num(Ds::MaxMp()), A2, B2, 682); Two(Num(Pl->Mp), 682); Row(TEXT("StatIcon_Stamina"), DSW(A9D707E5), Num(Pl->StamMax), A2, B2, 764);
	Row(TEXT("StatIcon_EquipBurden"), DSW(15BFC811), FString::Printf(TEXT("%.1f"), Ds::MaxBurden()), A2, B2, 937); Two(FString::Printf(TEXT("%.1f"), Ds::Burden()), 937);
	Row(TEXT("StatIcon_ItemBurden"), DSW(1E9A3890), FString::Printf(TEXT("%.1f"), Ds::MaxItemBurden()), A2, B2, 1018); Two(FString::Printf(TEXT("%.1f"), ItemBurden()), 1018); Row(TEXT("StatIcon_ItemDiscovery"), DSW(F05502D2), Num(Ds::Discovery()), A2, B2, 1100);
	Heading(DSW(B7B97865), A2, 1237, 1270, 960);
	Row(TEXT("StatIcon_RWeapon_1"), DSW(A640CE4A), Attack(V.R[0]), A2, B2, 1335); Row(TEXT("StatIcon_RWeapon_2"), DSW(A540CCB7), Attack(V.R[1]), A2, B2, 1417); Row(TEXT("StatIcon_LWeapon_1"), DSW(22C03505), Attack(V.L[0]), A2, B2, 1499); Row(TEXT("StatIcon_LWeapon_2"), DSW(1FC0304C), Attack(V.L[1]), A2, B2, 1581);
	Row(TEXT("StatIcon_Power_Magic"), DSW(F42D4A0D), Num(100 * V.Stat[DsMag]), A2, B2, 1753); Row(TEXT("StatIcon_Power_Miracle"), DSW(1DEE6205), Num(100 * V.Stat[DsFai]), A2, B2, 1835);

	const float A3 = 2625, B3 = 3640; const FLinearColor Hd = Rgb(122, 112, 80); FVector Mod(0); const FVector Bd = Ds::BaseDefence(), Br = Ds::BaseResist(), Rs = Resist();
	for (int32 Id : V.Arm) if (const FDsArm* X = Ds::Arm.Find(Id)) Mod += FVector(X->Blow, X->Slash, X->Thrust) * X->Phys / 100;
	const FVector D = Pl->Defence();
	auto Base = [this, B3](const FString& N, float Cy) { Text(N, B3 - 239, Cy, 44, White, 2); Rect(B3 - 201, Cy - 16, 3, 32, White); };
	auto Cols = [this, B3, Hd](float Cy) { Text(DSW(C36BF7F4), B3 - 239, Cy + 5, 36, Hd, 2); Text(DSW(D7315A49), B3, Cy + 5, 36, Hd, 2); };
	Heading(DSW(A191D819), A3, 502, 535, 960); Cols(502); Row(TEXT("StatIcon_Defense_Physical"), DSW(90D0ADDC), Num(D.X), A3, B3, 600); Base(Num(Bd.X), 600);
	Row(TEXT("StatIcon_Defense_VS_Blunt"), DSW(DB9F5B4B), Num(FMath::FloorToFloat(D.X + Mod.X)), A3, B3, 682, 35); Row(TEXT("StatIcon_Defense_VS_Slash"), DSW(6D1E8B09), Num(FMath::FloorToFloat(D.X + Mod.Y)), A3, B3, 764, 35); Row(TEXT("StatIcon_Defense_VS_Pierce"), DSW(E0B38A9C), Num(FMath::FloorToFloat(D.X + Mod.Z)), A3, B3, 846, 35);
	Row(TEXT("StatIcon_Defense_Magic"), DSW(0BFB88C8), Num(D.Y), A3, B3, 928); Base(Num(Bd.Y), 928); Row(TEXT("StatIcon_Defense_Fire"), DSW(4DBC6CFD), Num(D.Z), A3, B3, 1010); Base(Num(Bd.Z), 1010);
	Heading(DSW(FD1C1833), A3, 1147, 1180, 960); Cols(1147);
	Row(TEXT("StatIcon_Resist_Bleed"), DSW(C04D3475), Num(Rs.X), A3, B3, 1244); Base(Num(Br.X), 1244); Row(TEXT("StatIcon_Resist_Poison"), DSW(1BD17D9B), Num(Rs.Y), A3, B3, 1326); Base(Num(Br.Y), 1326); Row(TEXT("StatIcon_Resist_Plague"), DSW(EB53CDCD), Num(Rs.Z), A3, B3, 1408); Base(Num(Br.Z), 1408);
	Heading(DSW(F158AC0C), A3, 1546, 1579, 1080);

	{
		int32 In[2] = { 0, 0 };
		for (int32 Id : V.Mem) if (const DsMagic::FSpell* S = DsMagic::Find(Id))
		{
			const int32 Line = S->bMiracle ? 1 : 0; const float X = A3 + 114 * In[Line]++, Y = 1611 + 150 * Line; Img(TEXT("Status_EQBox"), X, Y, 114, 130); UTexture2D* T = PicFor(DsNone, Id); if (!T) continue;
			const float Ph = 124.f * T->GetSizeY() / FMath::Max(1, T->GetSizeX()), Wh = FMath::Min(124.f, Ph), Cut = (124 - 104) / 248.f, CutV = (Ph - Wh) / (2 * Ph); Tile(T, X + 5, Y + 65 - Wh / 2, 104, Wh, White, SE_BLEND_Translucent, FVector2D(Cut, CutV), FVector2D(1 - Cut, 1 - CutV));
		}
	}
	Legend({ { TEXT("space"), DSW(C5904AEE) } });
}

void UDsMenu::DrawTendency()
{
	if (bOpen && (Hit({ EKeys::Left, EKeys::Right, EKeys::A, EKeys::D, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right }) || (bClick && (Over(660, 433, 62, 62) || Over(3121, 433, 62, 62))))) TendPage ^= 1;
	if (bClick && Over(764, 410, 1150, 108)) TendPage = 0; if (bClick && Over(1926, 410, 1150, 108)) TendPage = 1;
	for (int32 I = 0; I < 2; ++I)
	{
		const float Cx = I ? 2498 : 1343; const bool bS = TendPage == I;
		ImgC(bS ? (I ? TEXT("Tendency_Tab_selected_R") : TEXT("Tendency_Tab_selected")) : (I ? TEXT("Tendency_Tab_Unselected_R") : TEXT("Tendency_Tab_Unselected")), Cx, 464);
		if (bS) Water(Cx - 568, 414, 1136, 98, Rgb(190, 155, 10, 0.25f), Rgb(99, 55, 20, 0.35f), Rgb(255, 205, 50, 0.08f), 2600);
		Text(I ? DSW(F23D912E) : DSW(5EA9E82D), Cx, 463, 53, bS ? Rgb(236, 214, 130) : Rgb(116, 78, 56), 1);
	}
	Key(TEXT("left"), 691, 465, 68); Key(TEXT("right"), 3152, 465, 68);
	if (TendPage == 0)
	{
		static const TCHAR* W[6] = { DSW(793D683D), DSW(753D61F1), DSW(773D6517), TEXT(""), DSW(763D6384), DSW(743D605E) };
		static const TCHAR* K0[6] = { DSWX(E45FD7E2, b3n1), DSWX(39429478, b3n1), DSWX(F55314EE, b3n1), TEXT(""), DSWX(099EDB55, b3n1), DSWX(BB6F7F8E, b3n1) };
		static const TCHAR* K[6] = { DSWX(E45FD7E2, b3n2), DSWX(39429478, b3n2), DSWX(F55314EE, b3n2), TEXT(""), DSWX(099EDB55, b3n2), DSWX(BB6F7F8E, b3n2) };
		for (int32 I = 0; I < 6; ++I)
		{
			const float Cx = 460 + 584.6f * I; const bool bB = I == 3; const FLinearColor D = Rgb(178, 160, 100, bB ? 0.45f : 1.f);
			Fit(W[I], Cx, 692, 46.3f, 560, White, 1); ImgC(TEXT("Frame_Clean_SubHeader_Decor_Large"), Cx, 742, D, 0.56f); ImgC(*FString::Printf(TEXT("Tendency_Archstone_W%d"), I + 1), Cx, 1095, bB ? FLinearColor(0.2f, 0.2f, 0.2f, 0.95f) : FLinearColor::White);
			ImgC(TEXT("Tendency_DecorLine_Flipped"), Cx, 1432, D); ImgC(TEXT("Tendency_DecorLine"), Cx, 1582, D);
			if (!bB) { Fit(K0[I], Cx, 1476, 40, 540, Rgb(196, 184, 134), 1); Fit(K[I], Cx, 1536, 40, 540, Rgb(196, 184, 134), 1); Orb(TEXT(""), Cx, 1706, 1, Ds::Save.Tend[I > 3 ? I - 1 : I]); }
		}
	}
	else { Orb(TEXT("LG_"), 1920, 1150, 1.1f, Ds::Save.Own); ImgC(TEXT("Frame_Clean_SubHeader_Decor_Large"), 1920, 1720, Rgb(178, 160, 100)); Text(Ds::Save.Name, 1920, 1790, 53, White, 1); }
	Legend({ { TEXT("space"), DSW(C5904AEE) } });
}

static bool GPend = false; static int32 GPendCat = -1, GPendWas[15] = {};
static int32* const* DsPendOf() { static int32* const K[15] = { &DsOpt::Render, &DsOpt::Bright, &DsOpt::Fov, &DsOpt::Blur, &DsOpt::ShowFps, &DsOpt::Tex, &DsOpt::Aniso, &DsOpt::VolFog, &DsOpt::Aa, &DsOpt::LowEnd, &DsOpt::Shaders, &DsOpt::Vram, &DsOpt::Scale, &DsOpt::Gen, &DsOpt::Ray }; return K; }
void UDsMenu::DropPend() { if (GPend) for (int32 I = 0; I < 15; ++I) *DsPendOf()[I] = GPendWas[I]; GPend = false; }

struct FDsLevel { int32 Vd, Shd, Gi, Refl, Fx, Pp, Tex, Fog, Aa, Scale, Render, Ray; };
static const FDsLevel GLevels[5] = { { 0, 0, 0, 0, 0, 0, 0, 0, 4, 3, 100, 0 }, { 1, 1, 1, 1, 1, 1, 1, 1, 4, 1, 100, 0 }, { 2, 2, 2, 2, 2, 2, 1, 1, 3, 1, 100, 1 }, { 3, 2, 2, 2, 3, 3, 2, 1, 3, 1, 100, 1 }, { 3, 3, 3, 3, 3, 3, 3, 1, 3, 1, 100, 1 } };
static int32 GPage = 0, GWant = 0; static uint64 GAgain = 0; enum { SetPad = 1, SetGraphics = 2 };
void UDsMenu::DrawSettings()
{
	if (DsKeys::IsOpen()) { DsKeys::Draw(this); return; }
	if (DsHelp::IsOpen()) { DsHelp::Draw(this, 0); return; }
	using namespace DsOpt;
	static const TCHAR* Cats[9] = { DSW(623006E4), TEXT("INPUT DEVICE"), TEXT("GRAPHICS"), DSW(9885D7D8), DSW(AF6E951D), DSW(B293AE2C), DSW(E31868EC), DSWX(3F3B1E42, u), DSW(B9F7A57C) }; static const int32 Order[9] = { 0, 1, 2, 3, 4, 5, 6, 8, 9 };
	const int32 CatAt = FMath::Max(0, SetCat > 7 ? SetCat - 1 : SetCat); const bool bFirst = GAgain != GFrameCounter; auto Again = [this] { GAgain = GFrameCounter; DrawSettings(); }; const DsPad::EDev Used = DsPad::Used();
	UGameUserSettings* G = GEngine->GetGameUserSettings(); static int32 Mode, Sync, Cap, Res, Vd, Shd, Gi, Refl, Fx, Pp; static TArray<FIntPoint> Sizes;

	static bool& bPend = GPend; int32& PendCat = GPendCat; int32* const Snap = GPendWas; int32* const* Kept = DsPendOf(); static int32 ApplyRow = 0;
	if (bPend && SetCat != PendCat) DropPend();
	if (G && !bPend)
	{
		Mode = (int32)G->GetFullscreenMode(); Sync = G->IsVSyncEnabled(); Cap = FMath::RoundToInt(G->GetFrameRateLimit());
		Vd = G->GetViewDistanceQuality(); Shd = G->GetShadowQuality(); Gi = G->GetGlobalIlluminationQuality(); Refl = G->GetReflectionQuality(); Fx = G->GetVisualEffectQuality(); Pp = G->GetPostProcessingQuality();
		if (!Sizes.Num()) { UKismetSystemLibrary::GetSupportedFullscreenResolutions(Sizes); if (!Sizes.Num()) Sizes.Add(G->GetScreenResolution()); }

		FIntPoint Now = G->GetScreenResolution(); if (GEngine->GameViewport && GEngine->GameViewport->Viewport && GEngine->GameViewport->Viewport->GetSizeXY().X > 0) Now = GEngine->GameViewport->Viewport->GetSizeXY();
		Res = Sizes.IndexOfByKey(Now); if (Res < 0) { Sizes.Add(Now); Res = Sizes.Num() - 1; }
	}
	static const TCHAR* Qn[5] = { TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic"), TEXT("Cinematic") }; static const TCHAR* AnN[5] = { TEXT("With Textures"), TEXT("2x"), TEXT("4x"), TEXT("8x"), TEXT("16x") }; static const TCHAR* AaN[6] = { TEXT("Off"), TEXT("FXAA"), TEXT("TAA"), TEXT("TSR"), TEXT("AMD FSR"), TEXT("NVIDIA DLSS") }; static const TCHAR* ScN[5] = { TEXT("Native"), TEXT("Quality"), TEXT("Balanced"), TEXT("Performance"), TEXT("Ultra Performance") }; static const TCHAR* GnN[4] = { TEXT("Off"), TEXT("2x"), TEXT("3x"), TEXT("4x") };

	static int32 LevelRow = 0, HelpRow = 0, ToTitle = 0, ToDesk = 0, WordRow = 0, WhoRow = 0, DeviceRow = 0, KeysRow = 0, TongueRow = 0, SpeechRow = 0;
	TArray<FOption> R; FString Say; auto Add = [&R](const TCHAR* N, int32* V = nullptr, int32 Lo = 0, int32 Hi = 1, int32 St = 1, bool bSub = false, bool bGap = false) { R.Add({ N, V, Lo, Hi, St, bSub, bGap }); };
	auto Nm = [&R](const TCHAR* const* N) { R.Last().Names = N; };

	auto LevelNow = [&]() -> int32
	{
		for (int32 I = 0; I < 5; ++I)
		{
			const FDsLevel& L = GLevels[I]; const bool bUp = L.Aa == 4 && HasFsr(); if (Vd == L.Vd && Shd == L.Shd && Gi == L.Gi && Refl == L.Refl && Fx == L.Fx && Pp == L.Pp && Tex == L.Tex && VolFog == L.Fog && AaNow() == (bUp ? 4 : 3) && (!bUp || Scale == L.Scale) && (bUp || Render == L.Render) && (!CanRay() || Ray == L.Ray)) return I + 1;
		}
		return 0;
	};
	auto LevelPut = [&](int32 K) { if (K < 1 || K > 5) return; const FDsLevel& L = GLevels[K - 1]; const bool bUp = L.Aa == 4 && HasFsr(); Vd = L.Vd; Shd = L.Shd; Gi = L.Gi; Refl = L.Refl; Fx = L.Fx; Pp = L.Pp; Tex = L.Tex; VolFog = L.Fog; Aa = bUp ? 4 : 3; Scale = L.Scale; Render = L.Render; Aniso = 0; if (CanRay()) Ray = L.Ray; };
	static const TCHAR* LvN[6] = { TEXT("Custom"), TEXT("Very Low"), TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Highest") }; LevelRow = LevelNow();
	switch (SetCat)
	{
	case 0:
		Add(DSW(B12C841F), &HelpRow, 0, 1, 1, false, true); Add(DSW(35898F37), &bAuto); Add(DSW(7066AB7C), &bHelmet); Add(DSW(CDD15215), &bHud);
		Add(DSW(D7F05A92), &bHudStatus, 0, 1, 1, true); Add(DSW(EDCE5416), &bHudEquip, 0, 1, 1, true); Add(DSW(74A72006), &bHudSouls, 0, 1, 1, true); Add(DSW(00F6CD62), &bHudFinds, 0, 1, 1, true); Add(DSW(C9B5D7EB), &bHudEnemy, 0, 1, 1, true); Add(TEXT("Ailment Bars"), &bHudAil, 0, 1, 1, true);
		Add(DSW(DA8A26A3), &bBacking); Add(DSW(6ADCAB0C)); break;
	case 1: { static const TCHAR* PrN[4] = { TEXT("Auto"), TEXT("PlayStation"), TEXT("Xbox"), TEXT("Keyboard") }; static const TCHAR* RuN[4] = { TEXT("Off"), TEXT("Soft"), TEXT("Normal"), TEXT("Strong") }; Add(TEXT("Input Device"), &DeviceRow); if (Used == DsPad::EDev::Keys) Add(TEXT("Customise Keys"), &KeysRow); else { Add(TEXT("Controller Vibration"), &Rumble, 0, 3); Nm(RuN); } Add(TEXT("Button Prompts"), &Prompts, 0, 3); Nm(PrN); break; }
	case SetGraphics:
		if (!GPage)
		{
			Add(TEXT("Quality Preset"), &LevelRow, 0, 5); Nm(LvN); Add(TEXT("Window Mode"), &Mode, 0, 2); Add(TEXT("Screen Resolution"), &Res, 0, FMath::Max(0, Sizes.Num() - 1)); Add(TEXT("Frame Rate Limit"), &Cap, 0, 240, 30); Add(TEXT("V-Sync"), &Sync); Add(TEXT("Show FPS"), &ShowFps); Add(DSW(96EBE7FB), &Bright, -5, 5); Add(TEXT("Field of View"), &Fov, -10, 30, 2); Add(DSW(274FCCBE), &Blur, 0, 100, 10);
			Add(TEXT("Texture Resolution"), &Tex, 0, 3); Add(TEXT("Graphics Memory Limit"), &Vram, 0, VramMost()); Nm(VramNames); Add(TEXT("Build Shaders at Start"), &Shaders);
		}
		else
		{
			Add(HasFsr() ? TEXT("Anti-Aliasing / Upscaling") : TEXT("Anti-Aliasing"), &Aa, 0, HasDlss() ? 5 : HasFsr() ? 4 : 3); Nm(AaN); if (AaNow() >= 4) { Add(TEXT("Upscaling Quality"), &Scale, 0, 4); Nm(ScN); } else Add(TEXT("Render Resolution"), &Render, 50, 100, 5); if (GenMost() > 0) { Add(TEXT("Frame Generation"), &Gen, 0, GenMost()); Nm(GnN); }
			Add(TEXT("Ray Tracing"), CanRay() ? &Ray : nullptr); Add(TEXT("Global Illumination"), Rays() ? &Gi : nullptr, 0, 4); Nm(Qn); Add(TEXT("Reflections"), &Refl, 0, 4); Nm(Qn); Add(TEXT("Shadow Quality"), &Shd, 0, 4); Nm(Qn); Add(TEXT("Volumetric Fog"), &VolFog); Add(TEXT("Effects Quality"), &Fx, 0, 4); Nm(Qn); Add(TEXT("Post Processing"), &Pp, 0, 4); Nm(Qn);
			Add(TEXT("Mesh Detail"), &Vd, 0, 4); Nm(Qn); Add(TEXT("Texture Filtering"), &Aniso, 0, 4); Nm(AnN); Add(TEXT("Low Poly Mode (after restart)"), &LowEnd);
		}
		Add(TEXT("Apply Changes"), &ApplyRow); break;
	case 3: Add(TEXT("Master Volume"), &Volume, 0, 100, 10); break;
	case 4: { Add(DSW(ED41E9DF), &Sens, 2, 30); static const TCHAR* InN[2] = { DSW(2E57CD7E), DSW(48626499) }; Add(DSW(59A0676E), &bInvert); Nm(InN); break; }
	case 5: TongueRow = DsWords::Tongue(); SpeechRow = DsWords::Speech(); Add(TEXT("Text Language"), &TongueRow, 0, DsWords::Tongues().Num() - 1); if (DsWords::Speeches().Num() > 1) Add(TEXT("Voice Language"), &SpeechRow, 0, DsWords::Speeches().Num() - 1); break;
	case 6: { static const TCHAR* const* const Pl0 = [] { static TArray<const TCHAR*> L; for (const FString& N : DsOnline::PlaceNames()) L.Add(*N); return L.GetData(); }(); Add(TEXT("Online Play"), &DsOnline::bUse); Add(TEXT("Your Region"), &DsOnline::Place, 0, DsOnline::Places().Num() - 1); Nm(Pl0); Add(TEXT("Allow Invasions"), &DsOnline::bOpen); Add(TEXT("Messages, Bloodstains and Ghosts"), &DsEcho::bUse, 0, 1, 1, false, true); Add(DSW(D1D968BA), &DsOnline::bWord); Add(DSW(B403C826), &WordRow); Add(TEXT("Report a Player"), &WhoRow); break; }
	case 8: Say = TEXT("Trophies are not part of this port."); break;
	default: if (Pl) Add(TEXT("Quit to Main Menu"), &ToTitle); Add(TEXT("Quit to Desktop"), &ToDesk);
	}
	const bool bGr = SetCat == SetGraphics; const float RowY = bGr ? 666 : 580; float Hp = 96; { int32 Un = R.Num(); for (int32 I = 0; I + 1 < R.Num(); ++I) Un += R[I].bGap; const float Room = bGr ? 1128.f : 1248.f; if (Un * Hp > Room) Hp = Room / Un; }
	auto Can = [&R](int32 I) { return R.IsValidIndex(I) && R[I].V && (!R[I].bSub || bHud) && !(R[I].V == &Res && Mode == 1) && !(R[I].V == &ApplyRow && !bPend) && R[I].V != &DeviceRow; };
	if (GWant) { SetSel = -1; for (int32 I = GWant > 0 ? 0 : R.Num() - 1; R.IsValidIndex(I); I += GWant) if (Can(I)) { SetSel = I; break; } GWant = 0; } else if (SetSel >= 0 && !Can(SetSel)) { int32 To = -1; for (int32 I = 0; I < R.Num() && To < 0; ++I) if (Can(I)) To = I; SetSel = To; }
	if (GTyping && (!bOpen || SetCat != 6)) GTyping = false;
	if (bOpen && GTyping)
	{
		FString& Wd = DsOnline::Word; static const FString Of = TEXT("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"); const int32 Had = Wd.Len(); for (int32 I = 0; I < 36; ++I) { const FKey K = I < 26 ? FKey(*Of.Mid(I, 1)) : Digits[I - 26]; if (Hit({ K }) && Wd.Len() < 12) Wd += Of[I]; }
		if (Hit({ EKeys::BackSpace, EKeys::Left, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_FaceButton_Left }) && Wd.Len()) Wd.LeftChopInline(1); if (Hit({ EKeys::Gamepad_DPad_Right }) && Wd.Len() < 12) Wd += TEXT("A"); const int32 Dv = (int32)Hit({ EKeys::Gamepad_DPad_Down }) - (int32)Hit({ EKeys::Gamepad_DPad_Up }); if (Dv) { if (Wd.IsEmpty()) Wd = TEXT("A"); else { int32 At = 0; Of.FindChar(Wd[Wd.Len() - 1], At); Wd[Wd.Len() - 1] = Of[(At + Dv + 36) % 36]; } }
		if (Had != Wd.Len() || Dv) DsSound::Ui(PC, TEXT("sys_cursor")); if (Hit({ EKeys::Enter, EKeys::Escape, EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Right })) { GTyping = false; DsSound::Ui(PC, TEXT("sys_decide")); Save(); GTyped = GFrameCounter; }
	}
	else if (bOpen && bFirst)
	{
		const int32 D = (int32)Hit({ EKeys::S, EKeys::Down, EKeys::Gamepad_DPad_Down }) - (int32)Hit({ EKeys::W, EKeys::Up, EKeys::Gamepad_DPad_Up }); int32 Step = 0;
		const bool bYes = Hit({ EKeys::E, EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom }), bL = Hit({ EKeys::Left, EKeys::A, EKeys::Gamepad_DPad_Left }), bR = Hit({ EKeys::Right, EKeys::D, EKeys::Gamepad_DPad_Right });
		for (int32 I = 0; I < 9; ++I) if (bClick && Over(285, 552 + 140.2f * I, 590, 116)) { if (Order[I] != SetCat) { SetCat = Order[I]; SetSel = -1; Again(); return; } }
		if (bGr)
		{
			int32 To = GPage; if (Hit({ EKeys::Q, EKeys::Gamepad_LeftTrigger })) To = 0; if (Hit({ EKeys::R, EKeys::Gamepad_RightTrigger })) To = 1; for (int32 I = 0; I < 2; ++I) if (bClick && Over(1190 + 990 * I, 478, 960, 112)) To = I;
			if (To != GPage) { GPage = To; if (SetSel >= 0) GWant = 1; DsSound::Ui(PC, TEXT("sys_cursor")); Again(); return; }
		}
		if (SetSel < 0)
		{
			if (D) { SetCat = Order[(CatAt + D + 9) % 9]; Again(); return; }
			if (bYes || bR) for (int32 I = 0; I < R.Num(); ++I) if (Can(I)) { SetSel = I; break; }
		}
		else
		{
			if (D) { int32 I = SetSel + D; while (R.IsValidIndex(I) && !Can(I)) I += D; if (R.IsValidIndex(I)) SetSel = I; else if (bGr && GPage == (D < 0)) { GPage = D > 0; GWant = D; Again(); return; } } Step = (int32)(bR || bYes) - (int32)bL;
		}
		float Y = RowY; for (int32 I = 0; I < R.Num(); ++I) { if (Can(I) && Over(1080, Y - Hp / 2 + 2, 2100, Hp - 4)) { if (bClick || (SetSel >= 0 && bMoved)) SetSel = I; if (bClick) Step = Mx > 2330 && Mx < 2560 ? -1 : 1; } Y += R[I].bGap ? 2 * Hp : Hp; }
		if (Step && Can(SetSel) && R[SetSel].V == &WordRow) { if (bYes || bClick) { GTyping = true; DsSound::Ui(PC, TEXT("sys_decide")); } }
		else if (Step && Can(SetSel) && R[SetSel].V == &WhoRow) { if (bYes || bClick) { DsSound::Ui(PC, TEXT("sys_decide")); DsEcho::bAccuse = true; Toggle(Pl); return; } }
		else if (Step && Can(SetSel) && R[SetSel].V == &KeysRow) { if (bYes || bClick) { DsKeys::Open(); DsSound::Ui(PC, TEXT("sys_decide")); return; } }
		else if (Step && Can(SetSel) && R[SetSel].V == &HelpRow) { if (bYes || bClick) { DsHelp::Open(); DsSound::Ui(PC, TEXT("sys_decide")); } }
		else if (Step && Can(SetSel) && (R[SetSel].V == &ToTitle || R[SetSel].V == &ToDesk))
		{
			if (bYes || bClick)
			{
				const bool bDesk = R[SetSel].V == &ToDesk; DsSound::Ui(PC, TEXT("sys_decide")); DsOnline::Abandon(); if (Pl) { ADsEvents::Settle(Pl->GetWorld()); Ds::Store(); } UE_LOG(LogTemp, Display, TEXT("Ds: leaves the game for the %s"), bDesk ? TEXT("desktop") : TEXT("main menu"));
				if (bDesk) UKismetSystemLibrary::QuitGame(PC, PC, EQuitPreference::Quit, false); else { DsSound::StopMusic(PC, 0.5f); UGameplayStatics::OpenLevel(PC, TEXT("Intro"), true, TEXT("Game=/Script/NexusUE.DsIntroMode?Menu=1")); } return;
			}
		}
		else if (Step && Can(SetSel) && R[SetSel].V == &ApplyRow)
		{
			if (bYes || bClick)
			{
				if (G) { G->SetFullscreenMode((EWindowMode::Type)Mode); G->SetVSyncEnabled(Sync != 0); G->SetFrameRateLimit(Cap); if (Sizes.IsValidIndex(Res)) G->SetScreenResolution(Sizes[Res]);
					G->SetViewDistanceQuality(Vd); G->SetShadowQuality(Shd); G->SetGlobalIlluminationQuality(Gi); G->SetReflectionQuality(Refl); G->SetVisualEffectQuality(Fx); G->SetPostProcessingQuality(Pp); }

				if (Gen > 0 && GenNv() <= 0) { if (Mode == 0) { Mode = 1; if (G) G->SetFullscreenMode(EWindowMode::WindowedFullscreen); } int32 Had = 0; GConfig->GetInt(TEXT("DsMenu"), TEXT("FrameGen"), Had, GGameUserSettingsIni); if (!Had) { DsOpt::GenOk = 0; GConfig->SetInt(TEXT("DsMenu"), TEXT("FrameGenOk"), 0, GGameUserSettingsIni); GConfig->SetInt(TEXT("DsMenu"), TEXT("FrameGenTried"), 0, GGameUserSettingsIni); } }
				const int32 S0 = Sync; bPend = false; SetSel = -1;
				FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([S0](float) { if (UGameUserSettings* G2 = GEngine ? GEngine->GetGameUserSettings() : nullptr) G2->ApplySettings(false); if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("r.VSync"))) V->Set(S0, ECVF_SetByConsole); DsOpt::Apply(); DsOpt::Save(); return false; }));
				DsSound::Ui(PC, TEXT("sys_decide"));
			}
		}
		else if (Step && Can(SetSel))
		{
			const FOption& O = R[SetSel]; if (bGr && !bPend) { for (int32 I = 0; I < 15; ++I) Snap[I] = *Kept[I]; PendCat = SetCat; bPend = true; }
			const int32 Span = (O.Max - O.Min) / O.Step + 1; *O.V = Span <= 3 ? O.Min + ((*O.V - O.Min) / O.Step + Step + Span) % Span * O.Step : FMath::Clamp(*O.V + Step * O.Step, O.Min, O.Max);
			if (O.V == &LevelRow) { LevelRow = !LevelNow() ? (Step > 0 ? 4 : 3) : FMath::Max(1, LevelRow); LevelPut(LevelRow); }
			if (O.V == &bHelmet && Pl) Pl->Dress();
			if (O.V == &TongueRow || O.V == &SpeechRow) { const int32 To = *O.V; if (O.V == &TongueRow) DsWords::Speak(To); else DsWords::Hear(To); DsSound::Ui(PC, TEXT("sys_cursor")); Again(); return; }
			if (!bGr) { Apply(); DsOpt::Save(); }
		}
	}
	for (int32 I = 0; I < 9; ++I)
	{
		const float Y = 552 + 140.2f * I; const bool bS = CatAt == I, bH = Over(285, Y, 590, 116); Rect(288, Y + 2, 584, 112, FLinearColor(0, 0, 0, 0.6f));
		if (bS) Water(291, Y + 5, 578, 106, Rgb(8, 70, 60), Rgb(5, 28, 24), Rgb(60, 150, 130, 0.24f), 2600);
		Nine(Button, 279, Y - 7, 602, 130, 48, bS ? Rgb(120, 220, 195) : bH ? FLinearColor::White : Rgb(138, 138, 138)); Fit(Cats[I], 580, Y + 58, 49, 536, bS ? White : Rgb(150, 150, 148), 1);
	}
	Nine(Frame, 922, 410, 2480, 1418, 144, FLinearColor(1, 1, 1, SetSel >= 0 ? 1.f : 0.8f));
	if (bGr) for (int32 I = 0; I < 2; ++I)
	{
		const float Tx = 1190 + 990 * I; const bool bS = GPage == I, bH = Over(Tx, 478, 960, 112); Rect(Tx + 4, 482, 952, 104, FLinearColor(0, 0, 0, 0.6f)); if (bS) Water(Tx + 6, 484, 948, 100, Rgb(8, 70, 60), Rgb(5, 28, 24), Rgb(60, 150, 130, 0.24f), 2600);
		Nine(Button, Tx - 5, 473, 970, 122, 44, bS ? Rgb(120, 220, 195) : bH ? FLinearColor::White : Rgb(138, 138, 138)); Fit(I ? TEXT("ADVANCED SETTINGS") : TEXT("PC SETTINGS"), Tx + 480, 533, 47, 900, bS ? White : Rgb(150, 150, 148), 1);
		if (I) Key(TEXT("R"), DsPad::EBtn::R2, Tx + 1010, 533, 60); else Key(TEXT("Q"), DsPad::EBtn::L2, Tx - 50, 533, 60);
	}
	const float Dg = 215, Dz = 0.92f; const bool bPad = SetCat == SetPad && Used != DsPad::EDev::Keys, bXb = Used == DsPad::EDev::Xbox; if (SetCat == SetPad && !bPad) DsKeys::Short(this, 912, SetSel >= 0);
	if (bPad) { if (bXb) DsKeys::Xbox(this, 2162 - 780 * Dz, 593 + Dg, 1560 * Dz, 1051 * Dz); else Tile(Files->UiTex(TEXT("menu/Tex_Settings_Controller_Diagram_A")), 2162 - 780 * Dz, 593 + Dg, 1560 * Dz, 1051 * Dz, FLinearColor::White); }
	if (bPad)
	{
		static const int32 XbL[7] = { 0, 1, 6, 2, 3, 4, 5 };

		static const TCHAR* Lf[7] = { DSW(70DC23C4), DSW(73DC287D), DSW(BA7C83C7), DSWX(A17C5C6C, b2), DSW(A97C6904), DSWX(B77C7F0E, b2), DSW(2E2AE301) }; static const TCHAR* Rt[7] = { DSW(F0F4F22A), DSW(EFF4F097), DSW(A748548C), DSW(6589EB2E), DSW(583CEDD6), DSW(D7B47855), DSW(182AC05F) TEXT("\n") DSW(774CEA04) }; static const float Ly[7] = { 660, 816, 972, 1129, 1285, 1443, 1599 };
		for (int32 I = 0; I < 14; ++I) { TArray<FString> Ln; DsWords::Of(I < 7 ? Lf[bXb ? XbL[I] : I] : Rt[I - 7]).ParseIntoArrayLines(Ln); for (int32 K = 0; K < Ln.Num(); ++K) Text(Ln[K], I < 7 ? 2162 - 788 * Dz : 2162 + 784 * Dz, 593 + Dg + (Ly[I % 7] - 593) * Dz + 48 * (K - (Ln.Num() - 1) / 2.f), 38, White, I < 7 ? 2 : 0); } Text(DSW(6709BD68), 2162 + 156 * Dz, 593 + Dg + 183 * Dz, 38, White, 1);
	}
	if (!Say.IsEmpty()) { const FLinearColor Sc = Rgb(150, 150, 148); if (Say.Contains(TEXT("{"))) Keyed(Say, 2162, 1119, 49, 60, &Sc); else Text(Say, 2162, 1119, 49, Sc, 1); }
	float Y = RowY; static const TCHAR* Modes[3] = { TEXT("Fullscreen"), TEXT("Borderless"), TEXT("Window") };
	for (int32 I = 0; I < R.Num(); ++I)
	{
		const FOption& O = R[I]; const bool bOff = !Can(I), bS = SetSel == I, bDev = O.V == &DeviceRow; const float In = O.bSub ? 80 : 0; const FLinearColor K = bS ? White : SetSel < 0 ? (O.bSub ? Rgb(40, 40, 39) : Rgb(98, 98, 96)) : bOff && !bDev ? Rgb(48, 48, 47) : Rgb(176, 176, 173); FLinearColor Ln = K; Ln.A = 0.6f;
		if (bS) Img(TEXT("SideAligned_Short_Highlight"), 1080, Y - Hp / 2, 1500, Hp, Rgb(20, 120, 100, 0.5f));
		ImgC(bS ? TEXT("BulletPoint_Selected") : TEXT("BulletPoint"), 1121 + In, Y + 2, FLinearColor(1, 1, 1, bOff && !bDev ? 0.4f : 1.f)); Fit(O.Name, 1168 + In, Y, 49, 1190 - In, K, 0); Underline(1172 + In, Y + 35, 1004 - In, Ln);
		if (bDev)
		{
			const FString N = DsPad::Kind(); const float Pw = Used == DsPad::EDev::Keys ? 128 : 66, Tw = Width(N, 49), X0 = 2722 - (Pw + 18 + Tw) / 2; if (Used == DsPad::EDev::Keys) { KeyArt(TEXT("wasd"), X0 + 31, Y, 60); KeyArt(TEXT("mouse"), X0 + 95, Y, 60); } else PadArt(DsPad::EBtn::Cross, Used, X0 + 31, Y, 60);
			Text(N, X0 + Pw + 18, Y - 2, 49, Rgb(214, 190, 118));
		}
		else if (O.V == &KeysRow) { const FLinearColor Ac = bS ? Rgb(170, 142, 62) : K; Keyed(TEXT("Press {E} to open"), 2722, Y, 49, 60, &Ac); }
		else if (O.V && O.V != &HelpRow && O.V != &WordRow && O.V != &WhoRow && O.V != &ApplyRow && O.V != &ToTitle && O.V != &ToDesk)
		{
			static const TCHAR* TexN[4] = { TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Full 4K (Highest)") }; const FString T = O.Names ? FString(O.Names[FMath::Clamp(*O.V - O.Min, 0, O.Max - O.Min)]) : O.V == &Res && Sizes.IsValidIndex(Res) ? FString::Printf(TEXT("%d x %d"), Sizes[Res].X, Sizes[Res].Y) : O.V == &Render ? FString::Printf(TEXT("%d%%"), Render) : O.V == &Fov ? FString::FromInt(72 + Fov) : O.V == &Bright && Bright > 0 ? FString::Printf(TEXT("+%d"), Bright) : O.V == &Tex ? FString(TexN[FMath::Clamp(Tex, 0, 3)]) : O.V == &Mode ? FString(Modes[FMath::Clamp(Mode, 0, 2)]) : O.V == &Cap && !Cap ? FString(DSW(CD2C7E03)) : O.Max - O.Min == 1 ? FString(*O.V ? DSW(6C3D0AFF) : DSW(CD2C7E03)) : FString::FromInt(*O.V);
			const FLinearColor Ar = bOff || (O.bSub && SetSel < 0) ? Rgb(40, 36, 16) : SetSel < 0 ? Rgb(92, 80, 38) : Rgb(170, 142, 62); if (O.V == &TongueRow || O.V == &SpeechRow) { const DsWords::FTongue& Tg = O.V == &TongueRow ? DsWords::Tongues()[TongueRow] : DsWords::Speeches()[SpeechRow]; TGuardValue<FLetters*> Gf(Forced, Sheet(Tg.Font)); TGuardValue<bool> Gr(bRaw, true); Fit(Tg.Name, 2722, Y - 2, 49, 600, K, 1); } else Fit(T, 2722, Y - 2, 49, 600, K, 1); ImgC(TEXT("LevelUp_AttributeArrow_L"), 2383, Y - 4, Ar, 0.6f); ImgC(TEXT("LevelUp_AttributeArrow_R"), 3063, Y - 4, Ar, 0.6f);
		}
		else if (O.V == &WhoRow) { const FLinearColor Ac = bS ? Rgb(170, 142, 62) : K; Keyed(TEXT("Press {E} to choose"), 2722, Y, 49, 60, &Ac); }
		else if (O.V == &ApplyRow) { const FLinearColor Ac = bPend ? Rgb(170, 142, 62) : K; if (bPend) Keyed(TEXT("Press {E} to apply"), 2722, Y, 49, 60, &Ac); else Text(TEXT("No changes"), 2722, Y, 49, Ac, 1); }
		else if (O.V == &WordRow) { const bool bTy = GTyping && bS; Text(bTy ? DsOnline::Word + (int32(FPlatformTime::Seconds() * 2) & 1 ? TEXT("_") : TEXT(" ")) : DsOnline::Word.IsEmpty() ? FString(TEXT("-")) : DsOnline::Word, 2722, Y - 2, 49, bTy ? Rgb(170, 142, 62) : K, 1); }
		else if (O.V == &ToTitle || O.V == &ToDesk) {} else if (I == 0 || I == R.Num() - 1) ImgC(TEXT("SettingsMenu_PopUp_Icon"), 2727, Y - 6, Rgb(48, 48, 47)); else Text(TEXT("-"), 2722, Y, 49, K, 1);
		Y += O.bGap ? 2 * Hp : Hp;
	}
	if (SetCat == 5)
	{
		Img(TEXT("Frame_Clean_SubHeader_Decor_Large"), 1762, 1322, 800, 40, FLinearColor(0.188f, 0.188f, 0.188f, 1)); TArray<FString> L; const bool bSp = SetSel == 1; if (SetSel >= 0) Fold(bSp ? TEXT("What you hear when people talk, also in films.") : TEXT("What you read in menus, talks and films."), 42, 2100, L);
		TGuardValue<bool> Gr(bRaw, true); float Yn = 1402; for (const FString& One : L) { Text(One, 2162, Yn, 42, Rgb(176, 176, 173), 1); Yn += 58; } L.Reset(); const bool bMade = DsWords::Made(DsWords::Speeches()[DsWords::Speech()].Voice);
		{ TGuardValue<bool> Go(bRaw, false); if (!bMade) Fold(TEXT("These voices are not made yet. Close the game: the launcher then makes them out of your own game files."), 42, 2100, L); else if (SetSel >= 0) Fold(bSp ? TEXT("The voices change with the next world you enter.") : TEXT("The game shows the new language at once."), 42, 2100, L); }
		Yn = 1530; for (const FString& One : L) { Text(One, 2162, Yn, 42, bMade ? Rgb(150, 150, 148) : Rgb(214, 190, 118), 1); Yn += 58; }
	}
	if (SetCat == 6)
	{
		static const TCHAR* const Notes[] = { TEXT("Off: nobody can join you and you cannot join anybody."), TEXT("Partners from your own region are looked for first, then the nearest ones: the closer, the smoother."), TEXT("Off: black phantoms cannot come into your world."), TEXT("What others leave behind. You write a message with the button for it."), TEXT("With a password only players with the same password meet, whatever their level."), TEXT("Letters and numbers, up to twelve."), TEXT("Somebody you met online cheats, insults or has an offensive name? Tell us, and we look into it.") }; Img(TEXT("Frame_Clean_SubHeader_Decor_Large"), 1762, 1322, 800, 40, FLinearColor(0.188f, 0.188f, 0.188f, 1));
		const FLinearColor Sc = Rgb(150, 150, 148); if (SetSel >= 0 && SetSel < 7) Fit(Notes[SetSel], 2162, 1402, 42, 2280, Rgb(176, 176, 173), 1); Fit(DsOnline::Told(), 2162, 1520, 42, 2280, Sc, 1); Fit(TEXT("Everything goes through our server address: no player can ever see the internet address of another."), 2162, 1614, 38, 2280, Rgb(110, 110, 108), 1); Fit(TEXT("No game runs on our server: it only passes sealed packets on between you."), 2162, 1672, 38, 2280, Rgb(110, 110, 108), 1);
	}
	Legend({ { TEXT("E"), DSW(19D2EA0A) }, { TEXT("space"), SetSel >= 0 ? DSW(27164D5E) : DSW(C5904AEE) } });
}

void UDsMenu::Keys(float Dt)
{
	struct FStep { FKey K; const TCHAR* What; TFunction<bool()> Ok;   TFunction<void()> First; float Rest = 0.4f, Look = 0.4f; }; FDsSave& V = Ds::Save; static FDsSave Was; static int32 Bad = 0, PoolWas = 0; auto Pool = [] { IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Streaming.PoolSize")); return C ? C->GetInt() : 0; };

	static FDsSave Was1; static FString CaseWas; static int32 LevelPrice = 0; auto Now = [](const TCHAR* L) { return (TEXT(" ") + DsPage::Case()).Contains(FString(TEXT(" ")) + L); }; auto Bag = [](const TMap<int32, int32>& M) { int32 N = 0; for (const auto& X : M) N += X.Value; return N; }; auto Run = [this](const TCHAR* L) { return TFunction<void()>([this, L] { PC->ConsoleCommand(L); }); }; auto Here = [this] { return UWorld::RemovePIEPrefix(PC->GetWorld()->GetMapName()) == TEXT("Nexus"); };
	static const TArray<FStep> T = {
		{ EKeys::Tab, TEXT("Tab opens the menu, player stops, mouse shows"), [this] { return bOpen && Pl->bMenu && PC->bShowMouseCursor; } },
		{ EKeys::D, TEXT("D moves to right hand slot 2"), [this] { return Slot == 1; } },
		{ EKeys::R, TEXT("R removes the weapon there"), [&V] { return V.R[1] == 0 && Was.R[1] != 0; } },
		{ EKeys::E, TEXT("E opens the list of weapons"), [this] { return Pick == 1; } },
		{ EKeys::S, TEXT("S goes down the list"), [this] { return PickSel == 1; } },
		{ EKeys::E, TEXT("E equips the second weapon"), [this, &V] { return Pick == -1 && V.R[1] != 0 && Pl->bMenu; } },
		{ EKeys::D, TEXT("D moves to the helmet"), [this] { return Slot == 4; } },
		{ EKeys::D, TEXT("D moves to the chest"), [this] { return Slot == 5; } },
		{ EKeys::E, TEXT("E opens the list of chest pieces"), [this] { return Pick == 5; } },
		{ EKeys::E, TEXT("E puts on the chest piece"), [&V] { return V.Arm[1] != 0; } },
		{ EKeys::E, TEXT("E opens it again"), [this] { return Pick == 5; } },
		{ EKeys::Escape, TEXT("Esc only closes the list"), [this] { return Pick == -1 && bOpen; } },
		{ EKeys::F, TEXT("F turns the stat page"), [this] { return Page == 1; } },
		{ EKeys::PageDown, TEXT("Page Down goes to the inventory"), [this] { return Tab == EDsTab::Inventory; } },
		{ EKeys::S, TEXT("S selects the second item"), [this] { return Sel == 1; } },
		{ EKeys::E, TEXT("E opens the item's command menu"), [this] { return CmdId != 0; } },
		{ EKeys::S, TEXT("S goes to the belt command"), [this] { return CmdSel == 1; } },
		{ EKeys::E, TEXT("E takes it off the belt"), [this, &V] { return V.Belt.Num() == Was1.Belt.Num() - 1 && CmdId == 0; }   },
		{ EKeys::E, TEXT("E opens the command menu again"), [this] { return CmdId != 0; } },
		{ EKeys::SpaceBar, TEXT("Space closes only the command menu"), [this] { return CmdId == 0 && bOpen; } },
		{ EKeys::E, TEXT("E opens it once more"), [this] { return CmdId != 0; } },
		{ EKeys::S, TEXT("S goes to the belt command again"), [this] { return CmdSel == 1; } },
		{ EKeys::E, TEXT("E puts it back on the belt"), [this, &V] { return V.Belt.Num() == Was1.Belt.Num() + 1 && CmdId == 0; } },
		{ EKeys::G, TEXT("G sorts"), [this] { return bSorted; } },
		{ EKeys::D, TEXT("D changes the category"), [this] { return Cat == 1; } },
		{ EKeys::A, TEXT("A changes it back"), [this] { return Cat == 0; } },
		{ EKeys::A, TEXT("A goes round to MAGIC, every known spell is there"), [this, &V] { return Cat == 7 && List.Num() > 0 && List.Num() == V.Known.Num() && List[0].Key == DsNone; } },
		{ EKeys::R, TEXT("R opens what is written about the spell"), [this] { return InfoNo > 0 && InfoAt(InfoNo, List[Sel].Key, List[Sel].Value) == 2; } },
		{ EKeys::R, TEXT("R closes it again"), [this] { return InfoNo == 0; } },
		{ EKeys::F, TEXT("F turns the card to the player's level"), [this] { return Side == 1; } },
		{ EKeys::F, TEXT("F turns it to the attack"), [this] { return Side == 2; } },
		{ EKeys::F, TEXT("F turns it to the defence"), [this] { return Side == 3; } },
		{ EKeys::F, TEXT("F turns it back to the spell"), [this] { const bool b = Side == 0; Cat = 2; BuildList(); return b; } },
		{ EKeys::D, TEXT("D goes to the weapons"), [this] { return Cat == 3 && List.Num() > 0; } },
		{ EKeys::R, TEXT("R shows the numbers of the weapon"), [this] { return InfoNo == 1; } },
		{ EKeys::R, TEXT("R turns to its words"), [this] { return InfoNo == 2; } },
		{ EKeys::S, TEXT("S shows the words of the next weapon"), [this] { return InfoNo == 2 && Sel == 1; } },
		{ EKeys::SpaceBar, TEXT("Space closes only the page"), [this] { return InfoNo == 0 && bOpen && Tab == EDsTab::Inventory; } },
		{ EKeys::RightMouseButton, TEXT("Right mouse button goes one tab back"), [this] { return Tab == EDsTab::Equipment; } },
		{ EKeys::Four, TEXT("4 goes to tendency"), [this] { return Tab == EDsTab::Tendency; } },
		{ EKeys::D, TEXT("D shows the character page"), [this] { return TendPage == 1; } },
		{ EKeys::Five, TEXT("5 goes to settings"), [this] { return Tab == EDsTab::Settings; } },
		{ EKeys::E, TEXT("E goes into the list"), [this] { return SetSel == 0; } },
		{ EKeys::S, TEXT("S goes to Auto-Equip Items"), [this] { return SetSel == 1; } },
		{ EKeys::S, TEXT("S goes to Show Helmet"), [this] { return SetSel == 2; } },
		{ EKeys::E, TEXT("E switches the helmet"), [] { return DsOpt::bHelmet == 0; } },
		{ EKeys::S, TEXT("S goes to HUD"), [this] { return SetSel == 3; } },
		{ EKeys::Right, TEXT("Right switches the HUD off"), [] { return DsOpt::bHud == 0; } },
		{ EKeys::Right, TEXT("and on again"), [] { return DsOpt::bHud == 1; } },
		{ EKeys::SpaceBar, TEXT("Space goes back to the buttons"), [this] { return SetSel == -1 && bOpen; } },
		{ EKeys::W, TEXT("W goes up to EXIT GAME"), [this] { return SetCat == 9; } },
		{ EKeys::W, TEXT("W goes up to TROPHIES"), [this] { return SetCat == 8; } },
		{ EKeys::W, TEXT("W goes up to NETWORK"), [this] { const bool b = SetCat == 6; SetCat = 1; return b; } },
		{ EKeys::S, TEXT("S goes to GRAPHICS"), [this] { DsOpt::Tex = 3; return SetCat == 2 && !GPage; } },
		{ EKeys::R, TEXT("R shows the advanced settings"), [] { return GPage == 1; } },
		{ EKeys::Q, TEXT("Q shows the normal ones"), [] { return GPage == 0; } },
		{ EKeys::E, TEXT("E goes to Quality Preset"), [this] { return SetSel == 0; } },
		{ EKeys::Left, TEXT("Left chooses one step less: the textures go along, nothing is changed yet"), [Pool] { return DsOpt::Tex < 3 && DsOpt::Ray == 1 && Pool() == PoolWas; } },
		{ EKeys::SpaceBar, TEXT("Space goes back to the buttons"), [this] { return SetSel == -1 && bOpen; } },
		{ EKeys::W, TEXT("W leaves the page, the preset is dropped"), [this, Pool] { return SetCat == 1 && DsOpt::Tex == 3 && Pool() == PoolWas; } },
		{ EKeys::S, TEXT("S comes back"), [this] { return SetCat == 2; } },
		{ EKeys::E, TEXT("E goes into the list"), [this] { const bool b = SetSel == 0; SetSel = 8; return b; } },
		{ EKeys::S, TEXT("S goes to Texture Resolution"), [this] { return SetSel == 9; } },
		{ EKeys::Left, TEXT("Left chooses High, nothing is changed yet"), [Pool] { return DsOpt::Tex == 2 && Pool() == PoolWas; } },
		{ EKeys::SpaceBar, TEXT("Space goes back to the buttons again"), [this] { return SetSel == -1 && bOpen; } },
		{ EKeys::W, TEXT("W leaves the page, the choice is dropped"), [this, Pool] { return SetCat == 1 && DsOpt::Tex == 3 && Pool() == PoolWas; } },
		{ EKeys::S, TEXT("S comes back to GRAPHICS"), [this] { return SetCat == 2; } },
		{ EKeys::E, TEXT("E goes into the list again"), [this] { const bool b = SetSel == 0 && DsOpt::Tex == 3; SetSel = 8; return b; } },
		{ EKeys::S, TEXT("S goes to Texture Resolution again"), [this] { return SetSel == 9; } },
		{ EKeys::Left, TEXT("Left chooses High again"), [] { return DsOpt::Tex == 2; } },
		{ EKeys::S, TEXT("S goes to Graphics Memory Limit"), [this] { const bool b = SetSel == 10; SetSel = 12; return b; } },
		{ EKeys::S, TEXT("S goes from Apply Changes on to the advanced settings, the choice stays"), [this] { return GPage == 1 && SetSel == 0 && DsOpt::Tex == 2; } },
		{ EKeys::W, TEXT("W goes back to Apply Changes"), [this] { return GPage == 0 && SetSel == 12; } },
		{ EKeys::E, TEXT("E applies: now the textures are High"), [this, Pool] { return SetSel == -1 && DsOpt::Tex == 2 && Pool() != PoolWas; } },
		{ EKeys::SpaceBar, TEXT("Space closes the menu, player moves again, mouse hides"), [this] { return !bOpen && !Pl->bMenu && !PC->bShowMouseCursor; } },

		{ EKeys::R, TEXT("a merchant's page opens, R shows the numbers of a thing"), [Now] { return Now(TEXT("nr=11 ")) && !Now(TEXT("sheet=0 ")); }, Run(TEXT("ds.page 11 1000 1015")) },
		{ EKeys::F, TEXT("F turns the card there"), [Now] { return Now(TEXT("leaf=1 ")); } },
		{ EKeys::Escape, TEXT("Esc puts only the numbers away"), [Now] { return Now(TEXT("nr=11 ")) && Now(TEXT("sheet=0 ")); } },
		{ EKeys::E, TEXT("E asks how many"), [Now] { return Now(TEXT("ask=1 ")); } },
		{ EKeys::E, TEXT("E buys one: it is in the bag, the souls are gone"), [Now, Bag, &V] { return Now(TEXT("ask=0 ")) && Bag(V.Goods) == Bag(Was1.Goods) + 1 && V.Souls < Was1.Souls; } },
		{ EKeys::D, TEXT("D goes to the next kind of things"), [Now] { return Now(TEXT("nr=11 ")) && DsPage::Case() != CaseWas; } },
		{ EKeys::Escape, TEXT("Esc closes the page, the mouse hides"), [this] { return !DsPage::IsOpen() && !PC->bShowMouseCursor; } },
		{ EKeys::R, TEXT("the repair page, R shows the numbers"), [Now] { return Now(TEXT("nr=12 ")) && !Now(TEXT("sheet=0 ")); }, [Run, &V] { V.Wear.Add(20100, 10); Run(TEXT("ds.page 12"))(); } },
		{ EKeys::R, TEXT("R turns to the words"), [Now] { return Now(TEXT("sheet=2 ")); } },
		{ EKeys::R, TEXT("R puts them away"), [Now] { return Now(TEXT("sheet=0 ")); } },
		{ EKeys::E, TEXT("E asks before a repair"), [Now] { return Now(TEXT("ask=1 ")); } },
		{ EKeys::E, TEXT("E repairs, the souls are gone"), [&V] { return V.Wear.Num() == Was1.Wear.Num() - 1 && V.Souls < Was1.Souls; } },
		{ EKeys::E, TEXT("the upgrade page, E shows what a weapon can become"), [Now] { return Now(TEXT("nr=13 ")) && !Now(TEXT("old=0 ")) && Now(TEXT("stones=1 ")); }, [Run, &V] { for (const auto& W : FDsPageData::Get().Wep) for (const auto& X : W.Value.Mat) V.Goods.Add(X.Key, 50); Run(TEXT("ds.page 13"))(); } },
		{ EKeys::R, TEXT("R shows the numbers of the choice"), [Now] { return !Now(TEXT("sheet=0 ")); } },
		{ EKeys::F, TEXT("F turns the card there from the stones to the weapon"), [Now] { return Now(TEXT("stones=0 ")); } },
		{ EKeys::E, TEXT("E asks before the upgrade"), [Now] { return Now(TEXT("ask=1 ")); } },
		{ EKeys::E, TEXT("E upgrades: another weapon in the bag, souls and stones are gone"), [Bag, &V] { return V.Weps != Was1.Weps && V.Weps.Num() == Was1.Weps.Num() && V.Souls < Was1.Souls && Bag(V.Goods) < Bag(Was1.Goods); } },
		{ EKeys::D, TEXT("the page to level up, D raises an attribute"), [Now] { return Now(TEXT("nr=23 ")) && Now(TEXT("more=1 ")); }, Run(TEXT("ds.page 23")) },
		{ EKeys::A, TEXT("A takes it back"), [Now] { return Now(TEXT("more=0 ")) && Now(TEXT("pay=0 ")); } },
		{ EKeys::D, TEXT("D raises it again"), [Now] { return Now(TEXT("more=1 ")); } },
		{ EKeys::E, TEXT("E goes to Confirm"), [Now] { return Now(TEXT("at=8 ")); } },
		{ EKeys::E, TEXT("E asks"), [Now] { return Now(TEXT("ask=1 ")); } },
		{ EKeys::E, TEXT("E pays: one level more, the price is gone"), [&V] { return V.Level() == Was1.Level() + 1 && V.Souls == Was1.Souls - LevelPrice; } },
		{ EKeys::R, TEXT("the page to learn magic, R shows the words of a spell"), [Now] { return Now(TEXT("nr=24 ")) && Now(TEXT("sheet=2 ")); }, [Run, &V] { V.Known = { 1013, 2010 }; Run(TEXT("ds.page 24 7001 7007"))(); } },
		{ EKeys::R, TEXT("R puts them away"), [Now] { return Now(TEXT("sheet=0 ")); } },
		{ EKeys::F, TEXT("F turns the card there from the film"), [Now] { return Now(TEXT("leaf=1 ")); } },
		{ EKeys::E, TEXT("E asks before learning"), [Now] { return Now(TEXT("ask=1 ")); } },
		{ EKeys::E, TEXT("E learns it: the spell is known, 1,000 souls are gone"), [&V] { return V.Known.Contains(1000) && !Was1.Known.Contains(1000) && V.Souls == Was1.Souls - 1000; } },
		{ EKeys::E, TEXT("the page to keep magic in mind, E keeps the first spell"), [Now, &V] { return Now(TEXT("nr=25 ")) && V.Mem.Num() == 1; }, [Run, &V] { V.Mem.Empty(); V.Stat[DsWil] = FMath::Max(V.Stat[DsWil], 18); Run(TEXT("ds.page 25"))(); } },
		{ EKeys::E, TEXT("E lets go of it"), [&V] { return V.Mem.Num() == 0; } },
		{ EKeys::S, TEXT("S goes down"), [Now] { return Now(TEXT("sel=1 ")); } },
		{ EKeys::E, TEXT("the page to keep miracles in mind, E keeps one"), [Now, &V] { return Now(TEXT("nr=45 ")) && V.Mem.Contains(2010); }, [Run, &V] { V.Known.RemoveAll([](int32 X) { const DsMagic::FSpell* Sp = DsMagic::Find(X); return Sp && Sp->bMiracle; }); V.Known.Add(2010); V.Stat[DsFai] = FMath::Max(V.Stat[DsFai], 18); Run(TEXT("ds.page 45"))(); } },
		{ EKeys::T, TEXT("the storage, T shows what is written about a thing"), [Now] { return Now(TEXT("nr=49 ")) && Now(TEXT("side=0 ")) && Now(TEXT("info=1 ")); }, [Run, &V] { V.Goods.Empty(); V.Goods.Add(1000, 3); V.BoxGoods.Empty(); Run(TEXT("ds.page 49"))(); } },
		{ EKeys::T, TEXT("T puts it away"), [Now] { return Now(TEXT("info=0 ")); } },
		{ EKeys::E, TEXT("E asks how many"), [Now] { return Now(TEXT("ask=1 ")); } },
		{ EKeys::E, TEXT("E stores one of the three"), [&V] { return V.Goods.FindRef(1000) == 2 && V.BoxGoods.FindRef(1000) == 1; } },
		{ EKeys::E, TEXT("the storage from the other side, E takes it out again"), [Now, &V] { return Now(TEXT("nr=26 ")) && Now(TEXT("side=1 ")) && V.Goods.FindRef(1000) == 3 && V.BoxGoods.FindRef(1000) == 0; }, Run(TEXT("ds.page 26")) },
		{ EKeys::S, TEXT("the travel page inside a level, S goes to its foot, The Nexus"), [Now] { return Now(TEXT("nexus=1 ")); }, Run(TEXT("ds.travel 0 1 1")), 0.6f, 1.2f },
		{ EKeys::W, TEXT("W goes back to the first archstone"), [Now] { return Now(TEXT("nexus=0 ")) && Now(TEXT("at=0 ")); } },
		{ EKeys::Escape, TEXT("Esc closes it"), [] { return !DsPage::IsOpen(); } },

		{ EKeys::E, TEXT("before the statue E opens the window with three choices"), [Now, Here] { return Now(TEXT("choices=3 ")) || !Here(); }, [this, &V, Here] { if (!Here()) return; V.Goods.Add(9997, 1); Pl->SetActorLocationAndRotation(FVector(4.5, -4310, 42), FRotator(0, -90, 0), false, nullptr, ETeleportType::TeleportPhysics); PC->SetControlRotation(FRotator(-12, -90, 0)); }, 2.f, 1.2f },
		{ EKeys::E, TEXT("E on Seek Forgiveness asks first"), [Now, Here] { return Now(TEXT("ask=1 ")) || !Here(); }, nullptr, 0, 1.2f },
		{ EKeys::Escape, TEXT("Esc is No, no souls are gone, the window comes back"), [Now, Here, &V] { return (Now(TEXT("choices=3 ")) && V.Souls == Was1.Souls) || !Here(); }, nullptr, 0, 1.2f },
		{ EKeys::Escape, TEXT("Esc closes the window, the player moves again"), [this, Here] { return (!DsPage::IsOpen() && !Pl->bMenu) || !Here(); }, nullptr, 0, 1.2f },
	};
	auto Send = [this](const FKey& K, EInputEvent E) { PC->InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, K, E, E == IE_Pressed ? 1.f : 0.f, false, FPlatformTime::Cycles64())); };
	static int32 Phase = 0; ShotAt += Dt; if (ShotNo < 0) { if (ShotAt < 12) return; ShotNo = 0; ShotAt = 0;

		if (!V.Weps.Contains(20100)) V.Weps.Add(20100); if (!V.Weps.Contains(10200)) V.Weps.Add(10200); if (!V.R[1]) V.R[1] = 20100; if (!V.Known.Num()) V.Known = { 1000, 1013 }; V.Known.RemoveAll([](int32 X) { return !DsMagic::Find(X); }); V.Souls = 250000;   V.Goods.Empty(); V.Goods.Add(1000, 5); V.Goods.Add(1025, 1); V.Belt = { 1000, 1025 }; V.At = 0; BuildList(); Was = V; DsOpt::bHelmet = DsOpt::bHud = 1; PoolWas = Pool(); }
	if (ShotNo >= T.Num()) { UE_LOG(LogTemp, Display, TEXT("MENUKEYS done: %d of %d right"), T.Num() - Bad, T.Num()); FPlatformMisc::RequestExit(false); ShotNo = INT32_MIN / 2; ShotAt = -1e9f; return; }
	if (Phase == 0 && T[ShotNo].First) { T[ShotNo].First(); Phase = 3; ShotAt = 0; }
	else if (Phase == 0 || (Phase == 3 && ShotAt > T[ShotNo].Rest)) { Was1 = V; CaseWas = DsPage::Case(); LevelPrice = Ds::LevelCost(); Send(T[ShotNo].K, IE_Pressed); Phase = 1; ShotAt = 0; }
	else if (Phase == 1 && ShotAt > 0.15f) { Send(T[ShotNo].K, IE_Released); Phase = 2; }
	else if (Phase == 2 && ShotAt > T[ShotNo].Look) { const bool bOk = T[ShotNo].Ok(); Bad += !bOk; UE_LOG(LogTemp, Display, TEXT("MENUKEYS %s: %s  [%s]"), bOk ? TEXT("ok") : TEXT("WRONG"), T[ShotNo].What, *DsPage::Case()); Phase = 0; ++ShotNo; }
}

void UDsMenu::Shots(float Dt)
{
	if ((ShotAt += Dt) < (ShotNo < 0 ? 12.f : 1.2f)) return; ShotAt = 0;
	static const TCHAR* N[] = { TEXT("equip"), TEXT("pick"), TEXT("equip2"), TEXT("inv"), TEXT("inv_weapons"), TEXT("status"), TEXT("tend"), TEXT("tend2"), TEXT("set"), TEXT("set_row"), TEXT("set_pad"), TEXT("wear_knight"), TEXT("wear_soldier"), TEXT("wear_nothing"), TEXT("wear_darksilver"), TEXT("wear_wizard"), TEXT("wear_rogue_f"), TEXT("set_pc"), TEXT("set_display"),
		TEXT("info_sword"), TEXT("info_sword_words"), TEXT("info_bow"), TEXT("info_staff"), TEXT("info_arrows"), TEXT("info_armour"), TEXT("magic"), TEXT("magic_words"), TEXT("magic_soul"), TEXT("side_level"), TEXT("magic_none"), TEXT("goods_words"), TEXT("status_mem"), TEXT("set_net"), TEXT("set_net_row"), TEXT("set_net_word") };
	++ShotNo; const int32 I = ShotNo / 2; if (I >= UE_ARRAY_COUNT(N)) { FPlatformMisc::RequestExit(false); return; }
	if (ShotNo % 2) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("MenuShots") / N[I] + TEXT(".png"), true, false); return; }
	if (!bOpen) Toggle(Pl); Pick = -1; Page = 0; SetSel = -1; InfoNo = Side = 0;

	auto Look = [this](int32 InCat, int32 Id, int32 No, int32 S) { Cat = InCat; Go(EDsTab::Inventory); Sel = FMath::Max(0, List.IndexOfByPredicate([Id](const TPair<int32, int32>& L) { return L.Value == Id; })); Top = FMath::Clamp(Sel - 1, 0, FMath::Max(0, List.Num() - 5)); InfoNo = No; Side = S; };
	switch (I)
	{
	case 0: Go(EDsTab::Equipment); Slot = 0; break;
	case 1: Pick = 0; break;
	case 2: Page = 1; break;
	case 3: Cat = 0; Go(EDsTab::Inventory); break;
	case 4: Cat = 3; BuildList(); break;
	case 5: Go(EDsTab::Status); break;
	case 6: TendPage = 0; Go(EDsTab::Tendency); break;
	case 7: TendPage = 1; break;
	case 8: SetCat = 0; Go(EDsTab::Settings); break;
	case 9: SetSel = 3; break;
	case 10: SetCat = 1; break;
	case 17: SetCat = 2; GPage = 1; SetSel = 0; Go(EDsTab::Settings); break;
	case 32: SetCat = 6; Go(EDsTab::Settings); break;
	case 33: SetCat = 6; SetSel = 1; break;
	case 34: SetCat = 6; SetSel = 5; DsOnline::Word = TEXT("BLUE"); GTyping = true; break;
	case 18: SetCat = 2; GPage = 0; SetSel = 2; Go(EDsTab::Settings); break;
	case 19: { FDsSave& V = Ds::Save; static const int32 St[8] = { 14, 9, 12, 12, 11, 8, 10, 10 }; for (int32 J = 0; J < 8; ++J) V.Stat[J] = St[J]; V.Weps = { 20100, 40400, 130300, 90000, 90400, 150800, 160800, 160200 }; V.Arms = { 100700, 200700, 300700, 400700, 200100 }; V.Known = { 1000, 1013, 1002, 2010 }; V.Mem = { 1000 }; V.R[0] = 20100; V.L[0] = 150800; V.Wear.Add(40400, 160); Look(3, 20100, 1, 0); break; }
	case 20: Look(3, 20100, 2, 0); break;
	case 21: Look(3, 130300, 1, 0); break;
	case 22: Look(3, 90000, 1, 0); break;
	case 23: Look(4, 160800, 1, 0); break;
	case 24: Look(5, 200700, 1, 0); break;
	case 25: Look(7, 1000, 0, 0); break;
	case 26: Look(7, 1000, 2, 0); break;
	case 27: Look(7, 1002, 2, 0); break;
	case 28: Look(3, 40400, 0, 2); break;
	case 29: { const TArray<int32> K0 = Ds::Save.Known; Ds::Save.Known.Reset(); Look(7, 0, 0, 0); Ds::Save.Known = K0; break; }
	case 30: Look(0, 0, 2, 0); break;
	case 31: Ds::Save.Mem = { 1000, 1013, 2010 }; Go(EDsTab::Status); break;
	default:
		static const int32 Sets[6] = { 700, 600, -1, 900, 100, 1800 }; const int32 K = Sets[I - 11]; FDsSave& V = Ds::Save; Go(EDsTab::Equipment); Slot = 5;
		for (int32 J = 0; J < 4; ++J) { const int32 Id = (J + 1) * 100000 + K; V.Arm[J] = K > 0 && Ds::Arm.Contains(Id) ? Id : 0; } if (K == 1800) { V.Arm[0] = 100000; V.Gender = 1; } Pl->Dress();
	}
}
