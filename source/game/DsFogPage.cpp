#include "DsFogPage.h"
#include "DsVram.h"
#include "Async/TaskGraphInterfaces.h"
#include "UObject/UObjectIterator.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "DsCleanLib.h"
#include "DsTravel.h"
#include "DsBuildPage.h"
#include "DsData.h"
#include "DsMenu.h"
#include "DsFighter.h"
#include "DsEvents.h"
#include "DsWhere.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "HAL/IConsoleManager.h"
#include "CanvasItem.h"
#include "Containers/Ticker.h"
#include "HAL/PlatformProcess.h"
#include "ContentStreaming.h"
#include "ShaderCompiler.h"
#include "ShaderPipelineCache.h"
#include "RenderingThread.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/Parse.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "AudioDevice.h"
#include "Kismet/GameplayStatics.h"
#include "RHI.h"
#include "Scalability.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Misc/App.h"
#include "MoviePlayer.h"
#include "Rendering/DrawElements.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SLeafWidget.h"

static constexpr int32 Across = 8, Down = 15, Frames = 120; static constexpr double Fps = 20;
static double DsRiseAt = 0; static float DsRiseIn = 0;
static bool bCame = false; static double Came = 0, Real = 0, Calm = 0, Lift = 0, Last = 0;   static double Even = 0, Short = 0, Long = 0;
static UTexture2D* Sheet() { static TStrongObjectPtr<UTexture2D> T; if (!T) { T.Reset(LoadObject<UTexture2D>(nullptr, TEXT("/Game/Ds/fxp/T_loading_fog_loop.T_loading_fog_loop"))); if (T) { T->SetForceMipLevelsToBeResident(1e9f); T->WaitForStreaming(); } } return T.Get(); }

static void At(int32& A, int32& B, float& K) { const double F = FMath::Fmod(FPlatformTime::Seconds() * Fps, (double)Frames); A = int32(F) % Frames; B = (A + 1) % Frames; K = F - int32(F); }
static FBox2f Part(int32 I) { const FVector2f S(1.f / Across, 1.f / Down), P((I % Across) * S.X, (I / Across) * S.Y), E(0.5f / (Across * 960), 0.5f / (Down * 540)); return FBox2f(P + E, P + S - E); }

static bool GBuild = false, bDone = false, bBack = false; static int32 GMap = -1; static double GSince = 0; static FString GIn;

class SDsFog : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SDsFog) {} SLATE_END_ARGS()
	void Construct(const FArguments&, UTexture2D* T) { bFog = T != nullptr; Black.DrawAs = ESlateBrushDrawType::Image; Black.TintColor = FLinearColor::White; for (int32 I = 0; I < Frames && T; ++I) { FSlateBrush& B = Br.AddDefaulted_GetRef(); B.SetResourceObject(T); B.DrawAs = ESlateBrushDrawType::Image; B.ImageSize = FVector2D(960, 540); B.SetUVRegion(Part(I)); } }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1920, 1080); }
	virtual bool ComputeVolatility() const override { return true; }
	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 L, const FWidgetStyle&, bool) const override
	{
		if (!bFog) { FSlateDrawElement::MakeBox(Out, L, G.ToPaintGeometry(), &Black, ESlateDrawEffect::None, FLinearColor::Black); return L; }
		int32 A, B; float K; At(A, B, K); FSlateDrawElement::MakeBox(Out, L, G.ToPaintGeometry(), &Br[A], ESlateDrawEffect::None, FLinearColor::White); FSlateDrawElement::MakeBox(Out, L + 1, G.ToPaintGeometry(), &Br[B], ESlateDrawEffect::None, FLinearColor(1, 1, 1, K));
		return L + 1;
	}
private:
	TArray<FSlateBrush> Br; FSlateBrush Black; bool bFog = false;
};

static struct FDsFogAuto { FDsFogAuto() { FCoreDelegates::OnPostEngineInit.AddLambda([] { DsFogPage::Hook(); }); } } GDsFogAuto;

static void Pipes(double Most)
{
	const uint32 N = FShaderPipelineCache::NumPrecompilesRemaining(); if (!N) return; const double T0 = FPlatformTime::Seconds();
	while (FShaderPipelineCache::NumPrecompilesRemaining() > 0 && FPlatformTime::Seconds() - T0 < Most && !DsBuildPage::Skipped()) FPlatformProcess::Sleep(0.02f);
	UE_LOG(LogTemp, Display, TEXT("Ds: %u pipelines waited for, %.1f s, %u are left"), N, FPlatformTime::Seconds() - T0, FShaderPipelineCache::NumPrecompilesRemaining());
}

static void Warm()
{
	if (!IsMoviePlayerEnabled() || !GetMoviePlayer() || !Sheet()) return;
	const bool bIn = GetMoviePlayer()->IsMovieCurrentlyPlaying();

	if (!bIn) return;
	if (!bIn) { FLoadingScreenAttributes A; A.bAutoCompleteWhenLoadingCompletes = true; A.bMoviesAreSkippable = false; A.MinimumLoadingScreenDisplayTime = -1; A.WidgetLoadingScreen = SNew(SDsFog, Sheet()); GetMoviePlayer()->SetupLoadingScreen(A); if (!GetMoviePlayer()->PlayMovie()) return; }
	const double T0 = FPlatformTime::Seconds();
	FlushAsyncLoading();

	if (GBuild) { while (GShaderCompilingManager && GShaderCompilingManager->IsCompiling() && !DsBuildPage::Skipped()) { GShaderCompilingManager->ProcessAsyncResults(false, false); FPlatformProcess::Sleep(0.01f); } if (DsBuildPage::Skipped()) return; }
	Pipes(GBuild ? 900 : 30); if (GBuild && DsBuildPage::Skipped()) return;
	if (GShaderCompilingManager) GShaderCompilingManager->FinishAllCompilation(); IStreamingManager::Get().StreamAllResources(10.f); FlushRenderingCommands();
	if (!bIn) GetMoviePlayer()->WaitForMovieToFinish();
	UE_LOG(LogTemp, Display, TEXT("Ds: fog page warmed the level in %.1f s"), FPlatformTime::Seconds() - T0);
}

static void Loosen()
{
	UWorld* W = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr; if (!W) return; const double T0 = FPlatformTime::Seconds(); const UPackage* Pk = W->GetPackage(); int32 N = 0, M = 0;
#if !UE_BUILD_SHIPPING
	int32 Leak = 0; FParse::Value(FCommandLine::Get(), TEXT("LeakTest="), Leak); static TArray<TStrongObjectPtr<UMaterialInterface>> Held; if (Leak) for (TObjectIterator<UMaterialInstanceDynamic> I; I && Held.Num() < 5; ++I) if (I->GetPackage() == Pk && I->GetTypedOuter<AActor>()) Held.Emplace(*I); if (Leak) UE_LOG(LogTemp, Display, TEXT("Ds: LEAKTEST %d holds %d materials of %s"), Leak, Held.Num(), *Pk->GetName()); if (Leak == 2) return;
#endif
	auto Of = [Pk](const UObject* O) { if (O->GetPackage() != Pk) return false; const FUObjectItem* X = GUObjectArray.IndexToObject(GUObjectArray.ObjectToIndex(O)); return X && X->GetRefCount() > 0; };
	for (int32 k = 0; k < 40; ++k) { M = 0; for (TObjectIterator<UMaterialInterface> I; I; ++I) M += Of(*I); if (!M || FPlatformTime::Seconds() - T0 > 0.4) break; FTaskGraphInterface::Get().ProcessThreadUntilIdle(ENamedThreads::GameThread); FPlatformProcess::Sleep(0.01f); }
	if (M) { TArray<UMaterialInterface*> L; for (TObjectIterator<UMaterialInterface> I; I; ++I) if (Of(*I)) L.Add(*I); for (UMaterialInterface* X : L) if (X->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional | REN_DoNotDirty)) ++N; }
	UE_LOG(LogTemp, Display, TEXT("Ds: %d materials were still held when %s ends, %d let go of it, %.2f s"), M, *Pk->GetName(), N, FPlatformTime::Seconds() - T0);
}
void DsFogPage::Hook()
{
	static bool b = false; if (b) return; b = true; Sheet();
	FCoreUObjectDelegates::PreLoadMap.AddLambda([](const FString& To)
	{
		bCame = false; DsRiseIn = 0; const bool bFog = !To.Contains(TEXT("Intro"));
		Loosen();
		if (GBuild) { DsCleanLib::Leave(FPaths::GetBaseFilename(To)); DsCleanLib::Rough(DsFogPage::Narrow() && bFog); }
		if (!IsMoviePlayerEnabled() || !GetMoviePlayer()) return;
		FLoadingScreenAttributes A; A.bAutoCompleteWhenLoadingCompletes = true; A.bMoviesAreSkippable = false; A.MinimumLoadingScreenDisplayTime = -1; if (GBuild) DsBuildPage::Loading(A); else A.WidgetLoadingScreen = SNew(SDsFog, bFog ? Sheet() : nullptr); GetMoviePlayer()->SetupLoadingScreen(A);
	});
}
float DsFogPage::Force = 0;

static TAutoConsoleVariable<int32> CVarDsShaders(TEXT("ds.BuildShaders"), 1, TEXT("Behind the loading fog, draw every part of the level once so that all shaders are ready: 1 on, 0 off."));
struct FDsShaderTour { TArray<FVector> At; int32 I = 0, N = 0; double T0 = 0, Longest = 0, Prev = 0; int32 Slow = 0; TWeakObjectPtr<ACameraActor> Cam; TWeakObjectPtr<AActor> Was; FString Map; bool bOn = false; };
static FDsShaderTour Tour; static TSet<FString> ToursDone; static bool ShadersOf(APlayerController* PC);

static TAutoConsoleVariable<int32> CVarDsShaderRooms(TEXT("ds.ShaderRooms"), -1, TEXT("The shader build shows only the rooms round its camera: 0 = whole worlds, anything else = the rooms."));
static FDelayedAutoRegisterHelper GDsGently(EDelayedRegisterRunPhase::PreRHIInit, []
{
	FString S; if (!FFileHelper::LoadFileToString(S, *(FPaths::ProjectSavedDir() / TEXT("ds_shader_try.txt"))) || FCString::Atoi(*S) < 1) return;
	const int32 N = FMath::Max(2, FPlatformMisc::NumberOfCoresIncludingHyperthreads() * 3 / 10); IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(TEXT("r.pso.PrecompileThreadPoolSizeMax")); if (C) C->Set(N, ECVF_SetByCode);
	UE_LOG(LogTemp, Display, TEXT("Ds: the shader page did not end last time: it works with %d threads now"), C ? C->GetInt() : -1);
});
static bool GNarrow = false; static FString TryFile() { return FPaths::ProjectSavedDir() / TEXT("ds_shader_try.txt"); }
bool DsFogPage::Building() { return GBuild; }
bool DsFogPage::Narrow() { return GNarrow; }

static FString StampFile() { return FPaths::ProjectSavedDir() / (UE_BUILD_SHIPPING ? TEXT("DsCache/shaders_fast.txt") : TEXT("DsCache/shaders.txt")); }
static const FString& StampKey()
{
	static FString Key; if (!Key.IsEmpty()) return Key; const double T0 = FPlatformTime::Seconds(); FDateTime Newest(0); int32 N = 0;
	  if (DsWhere::Build().IsEmpty())
	IFileManager::Get().IterateDirectoryStatRecursively(*FPaths::ProjectContentDir(), [&](const TCHAR* F, const FFileStatData& D) { if (!D.bIsDirectory) { const FStringView V(F); if (V.EndsWith(TEXT(".uasset")) || V.EndsWith(TEXT(".umap"))) { ++N; if (D.ModificationTime > Newest) Newest = D.ModificationTime; } } return true; });
	const Scalability::FQualityLevels Q = Scalability::GetQualityLevels();
	Key = FString::Printf(TEXT("1|%s|%d|%d %d %d %d %d %d %d %d|%s|%s"), DsWhere::Build().IsEmpty() ? *Newest.ToString() : *DsWhere::Build(), N, Q.ViewDistanceQuality, Q.AntiAliasingQuality, Q.ShadowQuality, Q.GlobalIlluminationQuality, Q.ReflectionQuality, Q.PostProcessQuality, Q.EffectsQuality, Q.ShadingQuality, *GRHIAdapterName, *GRHIAdapterInternalDriverVersion);
	UE_LOG(LogTemp, Display, TEXT("Ds: shader stamp %s (%.1f s)"), *Key, FPlatformTime::Seconds() - T0); return Key;
}
static int32 Tries() { FString S, N, K; return FFileHelper::LoadFileToString(S, *TryFile()) && S.Split(TEXT("\n"), &N, &K) && K == StampKey() ? FCString::Atoi(*N) : 0; }
static void Note(int32 n) { FFileHelper::SaveStringToFile(FString::FromInt(n) + TEXT("\n") + StampKey(), *TryFile()); }
static TArray<FString> Built() { TArray<FString> L; FFileHelper::LoadFileToStringArray(L, *StampFile()); if (!L.Num() || L[0] != StampKey()) { L.Reset(); L.Add(StampKey()); } return L; }

static void Half(bool b) { static bool bNow = false; if (b == bNow) return; bNow = b; if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(TEXT("r.SecondaryScreenPercentage.GameViewport"))) C->Set(b ? 50 : 0, ECVF_SetByCode); }
static void Small(bool b)
{
	static bool bNow = false; static float Had[4] = {}; static const TCHAR* const N[4] = { TEXT("r.Streaming.PoolSize"), TEXT("r.Streaming.MipBias"), TEXT("r.Streaming.FullyLoadUsedTextures"), TEXT("r.Shadow.Virtual.MaxPhysicalPages") }; static const float V[4] = { 500, 4, 0, 1024 }; if (b == bNow) return; bNow = b;
	for (int32 i = 0; i < 4; ++i) if (IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(N[i])) { if (b) Had[i] = C->GetFloat(); C->SetWithCurrentPriority(b ? (i == 0 || i == 3 ? FMath::Min(V[i], Had[i]) : i == 1 ? FMath::Max(V[1], Had[1]) : V[i]) : Had[i]); }
	UE_LOG(LogTemp, Display, TEXT("Ds: the pictures of the worlds are %s"), b ? TEXT("small while the shaders are built") : *FString::Printf(TEXT("as the settings want them again, pool %.0f, bias %.0f"), Had[0], Had[1]));
}

static void OpenNext(UWorld* W)
{
	const TArray<FString> L = Built(); Tour = FDsShaderTour(); GMap = FMath::Max(0, GMap); while (GMap < DsBuildPage::Num() && L.Contains(DsBuildPage::Map(GMap))) ++GMap; if (!GNarrow) Half(false); GIn.Reset();
	if (GMap >= DsBuildPage::Num()) { bDone = true; return; } UE_LOG(LogTemp, Display, TEXT("Ds: shader build, map %s"), DsBuildPage::Map(GMap)); DsBuildPage::Stage(GMap); UGameplayStatics::OpenLevel(W, DsBuildPage::Map(GMap), true, TEXT("Game=/Script/NexusUE.DsMode"));
}

static void Back(UWorld* W)
{
	Half(false); Small(false); bBack = true; IFileManager::Get().Delete(*TryFile(), false, true, true); DsBuildPage::Leaving(); UE_LOG(LogTemp, Display, TEXT("Ds: shader build %s, on to the title"), DsBuildPage::Skipped() ? TEXT("skipped") : TEXT("finished")); UGameplayStatics::OpenLevel(W, TEXT("Intro"), true, TEXT("Game=/Script/NexusUE.DsIntroMode"));
}

static bool BuildTick(float)
{
	if (!GBuild) return false; UWorld* W = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr; if (!W) return true; DsBuildPage::Tick(W); const double Now = FPlatformTime::Seconds();
	if (DsBuildPage::Skipped() || bDone)
	{
		if (GMap >= 0 && !bBack) { Back(W); return true; } if (Ds::MapName(W) != TEXT("Intro") || !DsBuildPage::Out()) return true; if (GMap < 0) UE_LOG(LogTemp, Display, TEXT("Ds: shader build skipped, on to the title"));
		GBuild = bBack = false; bCame = false; Ds::Save = FDsSave(); ADsMode::ArriveAt = NAME_None; return false;
	}

	if (GMap < 0) { if (DsBuildPage::Shown() > 9) OpenNext(W); return true; }

	const FString M = Ds::MapName(W); static double In = 0; if (M != GIn) { GIn = M; GSince = In = Now; } if (FShaderPipelineCache::NumPrecompilesRemaining() > 0 && Now - In < 330) GSince = Now;   if (M == DsBuildPage::Map(GMap) && !Tour.bOn && !ToursDone.Contains(M) && Now - GSince > 90) { UE_LOG(LogTemp, Warning, TEXT("Ds: the views of %s did not begin, it is left out"), *M); DsBuildPage::Built(); ++GMap; OpenNext(W); } return true;
}
bool DsFogPage::BuildFirst(UWorld* W)
{
	static bool bAsked = false; if (GBuild) return true; if (DsBuildPage::IsOpen()) { DsBuildPage::Close(); if (FAudioDevice* A = W ? W->GetAudioDeviceRaw() : nullptr) A->SetTransientPrimaryVolume(1); }
	if (bAsked || !W) return false; bAsked = true; const TCHAR* C = FCommandLine::Get(); const bool bWant = FParse::Param(C, TEXT("ShaderBuild"));
	if (!bWant && (CVarDsShaders.GetValueOnGameThread() == 0 || !DsOpt::Shaders || FParse::Param(C, TEXT("NoShaderBuild")) || FParse::Param(C, TEXT("RenderOffscreen")) || FCString::Strifind(C, TEXT("Shots")) || FCString::Strifind(C, TEXT("-Tour")) || FParse::Param(C, TEXT("MenuKeys")))) return false;
	const TArray<FString> L = Built(); TArray<bool> Done; bool bAll = true; for (int32 I = 0; I < DsBuildPage::Num(); ++I) bAll &= Done.Add_GetRef(L.Contains(DsBuildPage::Map(I))); if (bAll) { UE_LOG(LogTemp, Display, TEXT("Ds: shaders are built already")); return false; }
	const int32 Went = Tries(), Cv = CVarDsShaderRooms.GetValueOnGameThread(); if (Went > 4 && !bWant) { UE_LOG(LogTemp, Warning, TEXT("Ds: the shader build ended the game %d times, it is left out"), Went); return false; }
	int64 Mb = 0, Us = 0; const bool bCard = DsVram::Ask(Mb, Us); GNarrow = Cv != 0; if (!bCard) Mb = 0; Small(GNarrow); Note(Went + 1); FCoreDelegates::OnPreExit.AddLambda([] { if (GBuild) IFileManager::Get().Delete(*TryFile(), false, true, true); }); UE_LOG(LogTemp, Display, TEXT("Ds: shader build begins, Windows allows us %lld MB of the card, %s"), Mb, GNarrow ? TEXT("only the rooms round the camera are shown") : TEXT("whole worlds are shown"));
	GBuild = true; GMap = -1; if (FAudioDevice* A = W->GetAudioDeviceRaw()) A->SetTransientPrimaryVolume(0); DsBuildPage::Open(W, Done); FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&BuildTick)); return true;
}
bool DsFogPage::Shaders(APlayerController* PC)
{
	static const bool bLevels = FParse::Param(FCommandLine::Get(), TEXT("LevelShaders")); if (!GBuild) return bLevels && ShadersOf(PC);
	UWorld* W = PC ? PC->GetWorld() : nullptr; if (!W || bBack || bDone || DsBuildPage::Skipped() || GMap < 0 || Ds::MapName(W) != DsBuildPage::Map(FMath::Min(GMap, DsBuildPage::Num() - 1))) return true;
	if (ShadersOf(PC)) return true; TArray<FString> L = Built(); L.AddUnique(DsBuildPage::Map(GMap)); FFileHelper::SaveStringArrayToFile(L, *StampFile()); if (Tries() > 1) Note(1); DsBuildPage::Built(); ++GMap; OpenNext(W); return true;
}
static bool ShadersOf(APlayerController* PC)
{
	UWorld* W = PC ? PC->GetWorld() : nullptr; if (!W) return false;
	if (!bCame) { if (Tour.bOn) { Tour.bOn = false; if (Tour.Cam.IsValid()) Tour.Cam->Destroy(); } return false; }
	const double Now = FPlatformTime::Seconds();
	if (!Tour.bOn)
	{
		const FString M = Ds::MapName(W); if (ToursDone.Contains(M) || CVarDsShaders.GetValueOnGameThread() == 0 || !Sheet()) return false;

		static double Seen = 0, First = 0; static int32 Had = -1; static FString For; int32 Now1 = 0; for (const auto& F : ADsFighter::All()) if (F.IsValid() && F->GetWorld() == W) ++Now1; for (TActorIterator<ADsObj> It(W); It; ++It) ++Now1;
		if (For != M) { For = M; First = Seen = Now; Had = -1; } if (Now1 != Had) { Had = Now1; Seen = Now; } if ((Now - Seen < 0.5 || Had < 3) && Now - First < 6) { Came = Real = Calm = 0; Last = Now; return true; }

			if (GBuild && Now - First < 300 && FShaderPipelineCache::NumPrecompilesRemaining() > 0) { Came = Real = Calm = 0; Last = Now; return true; }
		ToursDone.Add(M);
		TArray<FVector> All; if (PC->GetPawn()) All.Add(PC->GetPawn()->GetActorLocation()); for (const auto& F : ADsFighter::All()) if (F.IsValid() && F->GetWorld() == W) All.Add(F->GetActorLocation()); for (TActorIterator<APlayerStart> It(W); It; ++It) All.Add(It->GetActorLocation()); for (TActorIterator<ADsObj> It(W); It; ++It) All.Add(It->GetActorLocation());
		Tour = FDsShaderTour(); for (const FVector& P : All) { bool bNew = true; for (const FVector& Q : Tour.At) if (FVector::DistSquared(P, Q) < 1100.0 * 1100.0) { bNew = false; break; } if (bNew && Tour.At.Num() < (GBuild ? 140 : 60)) Tour.At.Add(P); }
		if (!Tour.At.Num()) return false; Tour.Map = M; Tour.N = Tour.At.Num() * 4; Tour.Was = PC->GetViewTarget(); Tour.T0 = Tour.Prev = Now;
		FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; ACameraActor* C = W->SpawnActor<ACameraActor>(Tour.At[0], FRotator::ZeroRotator, Sp); if (!C) return false;
		C->GetCameraComponent()->SetFieldOfView(100); C->GetCameraComponent()->bConstrainAspectRatio = false; Tour.Cam = C; Tour.bOn = true;
		if (PC->GetPawn()) PC->SetAudioListenerOverride(PC->GetPawn()->GetRootComponent(), FVector::ZeroVector, FRotator::ZeroRotator);
	}
	const double Took = Now - Tour.Prev; Tour.Prev = Now; if (Tour.I > 0) { Tour.Longest = FMath::Max(Tour.Longest, Took); if (Took > 0.1) ++Tour.Slow; }

	if (Tour.I >= Tour.N || Now - Tour.T0 > (GBuild ? 400 : 45) || !Tour.Cam.IsValid())
	{
		AActor* Back = Tour.Was.IsValid() ? Tour.Was.Get() : (AActor*)PC->GetPawn(); if (Back) PC->SetViewTarget(Back); PC->ClearAudioListenerOverride(); if (Tour.Cam.IsValid()) Tour.Cam->Destroy(); Tour.bOn = false;
		UE_LOG(LogTemp, Display, TEXT("Ds: shaders of %s built: %d of %d views from %d places in %.1f s, %d pictures over 0.1 s, longest %.2f s"), *Tour.Map, Tour.I, Tour.N, Tour.At.Num(), Now - Tour.T0, Tour.Slow, Tour.Longest);
		Came = Real = Calm = 0; Last = Now; return false;
	}

	if (PC->GetViewTarget() != Tour.Cam.Get()) { Tour.Was = PC->GetViewTarget(); } if (GBuild) { DsBuildPage::Views(float(Tour.I) / FMath::Max(1, Tour.N)); Half(Tour.I >= 6 || (GNarrow && GMap > 0)); }

#if !UE_BUILD_SHIPPING
	{ static const bool bMem = FParse::Param(FCommandLine::Get(), TEXT("ShaderMem")); static FString Of; if (bMem && GBuild && Tour.I == 10 && Of != Tour.Map) { Of = Tour.Map; UE_LOG(LogTemp, Display, TEXT("Ds: MEMORY LIST of %s"), *Of); GEngine->Exec(W, TEXT("rhi.DumpMemory")); GEngine->Exec(W, TEXT("rhi.DumpResourceMemory 45")); } }
#endif
	if (GBuild && Tour.I > 0 && FShaderPipelineCache::NumPrecompilesRemaining() > 0) { static int32 Of = -1; static double Held = 0; if (Of != Tour.I) { Of = Tour.I; Held = Now; } if (Now - Held < 8) { Came = Real = Calm = 0; Last = Now; return true; } }
	Tour.Cam->SetActorLocationAndRotation(Tour.At[Tour.I / 4] + FVector(0, 0, 80), FRotator(-8, (Tour.I % 4) * 90 + 45, 0)); PC->SetViewTarget(Tour.Cam.Get()); if (GBuild) { static bool bTwice = false; bTwice = !bTwice; if (bTwice) { Came = Real = Calm = 0; Last = Now; return true; }   } ++Tour.I;
	Came = Real = Calm = 0; Last = Now; return true;
}
void DsFogPage::Arrive()
{
	Warm(); if (GBuild && !bBack && DsBuildPage::Skipped()) if (UWorld* W = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr) Back(W);
	DsRiseIn = 0; bCame = true; Came = Real = Lift = 0; Calm = Even = 0; Last = FPlatformTime::Seconds();
}
void DsFogPage::Rise(float Secs) { DsRiseAt = FPlatformTime::Seconds(); DsRiseIn = FMath::Max(Secs, 0.05f); }
float DsFogPage::Up() { return DsRiseIn > 0 ? FMath::Clamp(float(FPlatformTime::Seconds() - DsRiseAt) / DsRiseIn, 0.f, 1.f) : 0.f; }
void DsFogPage::Hold() { if (!bCame) Arrive(); Lift = Real = Calm = Even = 0; Last = FPlatformTime::Seconds(); }
void DsFogPage::Step()
{

	if (!bCame) return; const double T = FPlatformTime::Seconds(), Dt = T - Last; Last = T; const double D = FMath::Min(0.05, FApp::GetDeltaTime()); Came += D; Real += Dt; Calm = Dt < 0.07 ? Calm + D : 0;
	if (Even <= 0 || Dt > Short * 1.6 || Dt * 1.6 < Long) { Even = 0; Short = Long = Dt; } else { Short = FMath::Min(Short, Dt); Long = FMath::Max(Long, Dt); } Even += Dt;
	if (Lift > 0 || (Came > 1.1 && (Calm > 0.5 || Even > 2)) || Real > 10) Lift += D; if (Lift >= 1) bCame = false;
}
float DsFogPage::Left() { return bCame ? float(1 - Lift) : 0.f; }
void DsFogPage::Draw(UCanvas* C, float K)
{
	UTexture2D* T = Sheet(); if (GBuild || !C || K <= 0 || !T || !T->GetResource()) return;   const FVector2D S(C->ClipX, C->ClipY); int32 A, B; float F; At(A, B, F); const float O = FMath::SmoothStep(0.f, 1.f, K);
	if (K < 1) { FCanvasTileItem Bk(FVector2D::ZeroVector, S, FLinearColor(0.037f, 0.037f, 0.037f, K * K)); Bk.BlendMode = SE_BLEND_Translucent; C->DrawItem(Bk); }

	for (int32 I = 0; I < 2; ++I) { const FBox2f P = Part(I ? B : A); FCanvasTileItem Q(FVector2D::ZeroVector, T->GetResource(), S, FVector2D(P.Min), FVector2D(P.Max), FLinearColor(1, 1, 1, I ? O * F : O * (1 - F) / FMath::Max(1e-3f, 1 - O * F))); Q.BlendMode = SE_BLEND_Translucent; C->DrawItem(Q); }
	if (Tour.bOn && GEngine && Tour.N > 0)
	{
		const float Sh = float(Tour.I) / Tour.N; const FString Tx = FString::Printf(TEXT("Building shaders   %d%%"), FMath::Clamp(int32(Sh * 100), 0, 100)); const float U = C->ClipY / 2160.f; UFont* Fn = GEngine->GetLargeFont();
		FCanvasTextItem Ti(FVector2D(C->ClipX * 0.5, C->ClipY - 170 * U), FText::FromString(Tx), Fn, FLinearColor(0.75f, 0.75f, 0.73f, O)); Ti.bCentreX = true; Ti.Scale = FVector2D(FMath::Max(1.f, 2.2f * U)); C->DrawItem(Ti);
		const float Wd = 700 * U, X0 = C->ClipX * 0.5f - Wd / 2, Y0 = C->ClipY - 105 * U; FCanvasTileItem A1(FVector2D(X0, Y0), FVector2D(Wd, FMath::Max(1.f, 6 * U)), FLinearColor(0, 0, 0, 0.5f * O)); A1.BlendMode = SE_BLEND_Translucent; C->DrawItem(A1);
		FCanvasTileItem A2(FVector2D(X0, Y0), FVector2D(Wd * Sh, FMath::Max(1.f, 6 * U)), FLinearColor(0.35f, 0.75f, 0.65f, O)); A2.BlendMode = SE_BLEND_Translucent; C->DrawItem(A2);
	}
}
