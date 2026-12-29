#include "DsIntro.h"
#include "DsWords.h"
#include "DsBind.h"
#include "DsHelp.h"
#include "DsTour.h"
#include "DsTravel.h"
#include "Misc/PackageName.h"
#include "DsFogPage.h"
#include "CanvasItem.h"
#include "DsSound.h"
#include "DsWhere.h"
#include "BinkMediaPlayer.h"
#include "BinkMediaTexture.h"
#include "CanvasItem.h"
#include "Components/AudioComponent.h"
#include "DsIntroArt.h"
#include "DsFilm.h"
#include "DsMenu.h"
#include "DsPlayer.h"
#include "DsTravel.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpectatorPawn.h"
#include "HAL/FileManager.h"
#include "Misc/App.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/SoundWaveProcedural.h"
#include "UnrealClient.h"

ADsIntroMode::ADsIntroMode() { DefaultPawnClass = ASpectatorPawn::StaticClass(); HUDClass = ADsIntroHud::StaticClass(); }

void ADsIntroHud::Stop() { if (Film) Film->CloseUrl(); bFilm = false; if (Sound) { Sound->Stop(); Sound = nullptr; } Hush(0.4f); }
void ADsIntroHud::Hush(float Fade) { if (HeardId) DsSound::Stop(this, HeardId, Fade); HeardId = 0; bAsked = false; Want.Reset(); }
void ADsIntroHud::Hear(const TCHAR* Cue, float Vol, const TCHAR* Else)
{
	if (Want == Cue && (!bAsked || DsSound::Alive(this, HeardId))) return; Hush(0.4f); if (Sound) { Sound->Stop(); Sound = nullptr; } Want = Cue; WantVol = Vol; WantElse = Else ? Else : TEXT(""); Listen();
}
void ADsIntroHud::Listen()
{
	if (Want.IsEmpty() || bAsked || !DsSound::Ready()) return; bAsked = true; HeardId = DsSound::Has(Want) ? DsSound::Ui(this, Want, WantVol, DsSound::MenuAir) : 0; UE_LOG(LogTemp, Display, TEXT("Ds: title sounds %s: %s, %.1f s after the page came"), *Want, HeardId ? TEXT("plays") : TEXT("NOT THERE"), T);
	if (!HeardId && !WantElse.IsEmpty()) Noise(*WantElse, true);
}
void ADsIntroHud::ReadTimes()
{
	TArray<FString> R; if (!FFileHelper::LoadFileToStringArray(R, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/intro.txt")))) { UE_LOG(LogTemp, Warning, TEXT("Ds: no Data/intro.txt, the title keeps our own times")); return; }
	for (const FString& S : R) { TArray<FString> P; S.ParseIntoArrayWS(P); auto F = [&P](int32 I) { return FCString::Atof(*P[I]); }; if (P.Num() > 4 && P[0] == TEXT("still")) { StillIn = FMath::Max(0.01f, F(1)); StillOut = FMath::Max(0.01f, F(2)); StillGo = F(3); StillEnd = F(4); } else if (P.Num() > 1 && P[0] == TEXT("press")) PressAt = F(1); else if (P.Num() > 1 && P[0] == TEXT("attract")) Attract = F(1); }
}
void ADsIntroHud::Roll(const TCHAR* File, bool bLoop)
{
	if (Film) Film->CloseUrl(); Film = NewObject<UBinkMediaPlayer>(this); FilmTex = NewObject<UBinkMediaTexture>(this);
	const bool bOk = Film->OpenUrl(DsWhere::Film(File)); FilmTex->SetMediaPlayer(Film); FilmTex->UpdateResource(); Film->SetLooping(bLoop); Film->Play(); bFilm = bOk;
	UE_LOG(LogTemp, Display, TEXT("Ds: film %s %s, %.1f s"), File, bOk ? TEXT("open") : TEXT("FAILED"), Film->GetDuration().GetTotalSeconds());
	if (!bOk) UE_LOG(LogTemp, Warning, TEXT("Ds: MISSING FILM %s (%s), its page is passed over"), File, *DsWhere::Film(File));
}
bool ADsIntroHud::Over() const
{
	if (T < 1) return false; if (!Film || !bFilm) return true; const double Len = Film->GetDuration().GetTotalSeconds(); return Len > 0.5 && (Film->GetTime().GetTotalSeconds() >= Len - 0.15 || T > Len + 2);
}
void ADsIntroHud::Show()
{
	if (!bFilm || !FilmTex || !FilmTex->GetResource()) return;
	FCanvasTileItem I(FVector2D(Art->Ox, Art->Oy), FilmTex->GetResource(), FVector2D(3840, 2160) * Art->U, FLinearColor::White); I.BlendMode = SE_BLEND_Opaque; Canvas->DrawItem(I);
}
void ADsIntroHud::Noise(const TCHAR* File, bool bLoop, float Vol)
{
	if (Sound) { Sound->Stop(); Sound = nullptr; } TArray<uint8> B; if (!FFileHelper::LoadFileToArray(B, *DsWords::VoiceFile(TEXT("Ds/snd"), FString(File) + TEXT(".wav"))) || B.Num() < 100) { UE_LOG(LogTemp, Warning, TEXT("Ds: MISSING SOUND Ds/snd/%s.wav"), File); return; }
	int32 P = 12; while (P + 8 < B.Num() && FMemory::Memcmp(&B[P], "data", 4)) { int32 Z; FMemory::Memcpy(&Z, &B[P + 4], 4); if (Z < 0) return; P += 8 + Z; } P += 8; if (P >= B.Num()) return; const int32 N = (B.Num() - P) & ~3;
	if (Vol > 1) { int16* S = reinterpret_cast<int16*>(&B[P]); for (int32 I = 0; I < N / 2; ++I) S[I] = (int16)FMath::Clamp(S[I] * Vol, -32000.f, 32000.f); }
	Wave = NewObject<USoundWaveProcedural>(this); Wave->SetSampleRate(48000); Wave->NumChannels = 2; Wave->Duration = bLoop ? INDEFINITELY_LOOPING_DURATION : N / 192000.f; Wave->SoundGroup = SOUNDGROUP_Music; Wave->bLooping = false; for (int32 I = 0; I < (bLoop ? 10 : 1); ++I) Wave->QueueAudio(&B[P], N);
	Sound = UGameplayStatics::SpawnSound2D(this, Wave, FMath::Min(Vol, 1.f), 1, 0, nullptr, false, true);
}
void ADsIntroHud::Subtitles(const TCHAR* File)
{
	const float S = Film ? (float)Film->GetTime().GetTotalSeconds() : 0;
	for (const FLine& N : Lines) if (N.Film == File && S >= N.From && S < N.From + N.Len)
	{
		TArray<FString> R; DsWords::Of(N.Text).ParseIntoArray(R, TEXT("|")); for (int32 I = 0; I < R.Num(); ++I) { const float Y = 1960 - (R.Num() - 1 - I) * 76.f; Art->Text(R[I], 1923, Y + 3, 60, DsIn::P(0, 0, 0, 0.9f), 1); Art->Text(R[I], 1920, Y, 60, DsIn::Main, 1); }
	}
}

bool ADsIntroHud::Yes() const { return Art->Hit({ EKeys::E, EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom }); }
bool ADsIntroHud::No() const { return Art->Hit({ EKeys::Escape, EKeys::BackSpace, EKeys::RightMouseButton, EKeys::Gamepad_FaceButton_Right }); }

bool ADsIntroHud::AnyKey() const { return Awake > 0.4f && Art->Hit({ EKeys::AnyKey, EKeys::LeftMouseButton, EKeys::SpaceBar, EKeys::Enter, EKeys::E, EKeys::Escape, EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_Special_Right }); }
int32 ADsIntroHud::Down() const { return (int32)Art->Hit({ EKeys::S, EKeys::Down, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down }) - (int32)Art->Hit({ EKeys::W, EKeys::Up, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up }); }
int32 ADsIntroHud::Side() const { return (int32)Art->Hit({ EKeys::D, EKeys::Right, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_LeftStick_Right }) - (int32)Art->Hit({ EKeys::A, EKeys::Left, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_LeftStick_Left }); }

void ADsIntroHud::Go(EDsIntro N)
{
	const EDsIntro Was = At; At = N; T = 0; Skip = 0; Sel = 0; if (Art) UE_LOG(LogTemp, Display, TEXT("Ds: title page %d"), (int32)N);
	switch (N)
	{

	case EDsIntro::Studios: Stop(); Roll(TEXT("ps_studios_logo"), false); Hear(TEXT("sys_ps_studios_logo"), -1); break;
	case EDsIntro::Bluepoint: case EDsIntro::Partner: Stop(); break;
	case EDsIntro::Logo: Stop(); Shown = 0; Roll(TEXT("logo_intro"), false); Hear(TEXT("sys_title_logo"), 1, TEXT("title_loop")); break;
	case EDsIntro::Title: if (Was != EDsIntro::Logo) Shown = 0; Roll(TEXT("logo_intro_loop"), true); if (!Sound) Hear(TEXT("sys_title_logo"), 1, TEXT("title_loop")); break;
	case EDsIntro::Menu: DsSound::StopMusic(this, 1.5f); if (Was == EDsIntro::Logo || Was == EDsIntro::Title) DsSound::Ui(this, TEXT("sys_title_select")); Roll(bCleared ? TEXT("main_menu_ngp") : TEXT("main_menu"), true); Hear(TEXT("sys_title_logo_lp"), 1, TEXT("title_loop")); break;
	case EDsIntro::Attract: Stop(); Roll(TEXT("attract_movie"), false); Noise(TEXT("demons_souls_intro"), false); break;
	case EDsIntro::Body: Stop(); DsSound::Music(this, TEXT("m08_character_making")); if (Film) Film->CloseUrl(); bFilm = false; Build(); Sel = Ds::Save.Gender; break;
	case EDsIntro::Create: Page = EDsMake::Main; Pop = 0; break;
	case EDsIntro::Film: DsSound::StopMusic(this, 1.5f); Stop(); if (Doll) Doll->SetActorHiddenInGame(true); Roll(TEXT("history_of_the_world"), false); Noise(TEXT("history_of_the_world"), false, 2.5f); break;
	case EDsIntro::Credits: DsSound::StopMusic(this, 1.5f); Stop(); Roll(*CreditsFilm, false);

		{ const FString M = CreditsFilm.Contains(TEXT("bad")) ? TEXT("pr_bad_ending_credit_music") : TEXT("pr_good_ending_credit_music"); Hear(*M); } break;
	case EDsIntro::Leave: Stop(); if (bAgain) { DsSound::StopMusic(this, 1); ADsMode::ArriveAt = TEXT("nexus_statue"); UE_LOG(LogTemp, Display, TEXT("Ds: creator: back to the statue")); UGameplayStatics::OpenLevel(this, TEXT("Nexus"), true, TEXT("Game=/Script/NexusUE.DsMode")); break; } ADsMode::ArriveAt = NAME_None; ADsMode::Back = 0;   ADsFilm::Before = 80000; UGameplayStatics::OpenLevel(this, TEXT("Tutorial"), true, TEXT("Game=/Script/NexusUE.DsMode")); break;
	default: break;
	}
}

void ADsIntroHud::DrawHUD()
{
	Super::DrawHUD(); DsOpt::MotionBlur(GetWorld()); DsOpt::Fps(Canvas); APlayerController* PC = GetOwningPlayerController(); if (!Canvas || !PC) return; const float Dt = FMath::Min(GetWorld()->GetDeltaSeconds(), 0.1f);

	{ static bool bGone = false; FString L; if (!bGone && FParse::Value(FCommandLine::Get(), TEXT("StartLevel="), L)) { bGone = true; DsOpt::Load(); UGameplayStatics::OpenLevel(this, *L, true, TEXT("Game=/Script/NexusUE.DsMode")); return; } }
	{ static bool bSet = false; if (!bSet) { bSet = true; DsOpt::Load(); } if (!DsOpt::GenAsks() && DsFogPage::BuildFirst(GetWorld())) { PC->bShowMouseCursor = false; FCanvasTileItem Bk(FVector2D::ZeroVector, FVector2D(Canvas->ClipX, Canvas->ClipY), FLinearColor::Black); Canvas->DrawItem(Bk); return; } }
	if (!Art)
	{
		Art = NewObject<UDsMenu>(this); DsOpt::Load(); UDsMenu::Art = Art; Ds::Load(); if (const TCHAR* K = GetWorld()->URL.GetOption(TEXT("Look="), nullptr)) bAgain = *K && Ds::Save.bStarted; if (!bAgain) Ds::Save = FDsSave(); ADsTour::Maybe(GetWorld());   ReadTimes(); PC->bShowMouseCursor = true; FInputModeGameAndUI M; M.SetHideCursorDuringCapture(false); PC->SetInputMode(M);
		TArray<FString> R; FFileHelper::LoadFileToStringArray(R, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/subtitles.txt"))); for (const FString& S : R) { TArray<FString> P; S.ParseIntoArray(P, TEXT("\t")); if (P.Num() == 4) Lines.Add({ P[0], P[3], FCString::Atof(*P[1]), FCString::Atof(*P[2]) }); }
		Saved.SetNum(5); for (int32 I = 0; I < 5; ++I) GConfig->GetString(TEXT("DsCreations"), *FString::Printf(TEXT("Slot%d"), I), Saved[I], GGameUserSettingsIni);
		if (!bAgain) { Ds::Restore(); bCleared = Ds::Save.Clears > 0; Ds::Save = FDsSave();   }
		else { Name = DsWords::En(Ds::Save.Name); OldLook = PackLook(); Go(EDsIntro::Body); Go(EDsIntro::Create); Sel = 3; }
		if (const TCHAR* C = GetWorld()->URL.GetOption(TEXT("Menu="), nullptr)) if (*C && !bAgain) { Go(EDsIntro::Menu);   }
		if (const TCHAR* C = GetWorld()->URL.GetOption(TEXT("Credits="), nullptr)) if (*C) { CreditsFilm = C; Go(EDsIntro::Credits); }
	}
	Awake = FApp::HasFocus() || FString(FCommandLine::Get()).Contains(TEXT("-Tour=")) ? Awake + FApp::GetDeltaTime() : 0;
	if (!Art->Begin(Canvas, PC)) return;
	{ static bool bNoted = false; if (!bNoted && DsOpt::Gen > 0) { bNoted = true; DsOpt::GenNote(DsOpt::GenAsks() ? TEXT("asks whether the picture is there") : TEXT("starts")); } }
	if (DsOpt::GenAsks())
	{
		static double Since = FPlatformTime::Seconds(); const int32 Left = 20 - int32(FPlatformTime::Seconds() - Since); Art->A = 1; Art->Time += Dt; FCanvasTileItem B(FVector2D(0, 0), FVector2D(Canvas->SizeX, Canvas->SizeY), FLinearColor::Black); B.BlendMode = SE_BLEND_Opaque; Canvas->DrawItem(B);
		const FLinearColor Hi(0.8f, 0.8f, 0.78f), Lo(0.3f, 0.3f, 0.29f); Art->Text(TEXT("Frame Generation is on"), 1920, 900, 90, Hi, 1); Art->Keyed(TEXT("Press {E} to keep it"), 1920, 1080, 60, 72, &Hi); Art->Text(DsWords::Fill(TEXT("Without an answer it is turned off and the game starts again (%d)"), { FString::FromInt(FMath::Max(0, Left)) }), 1920, 1220, 46, Lo, 1);
		bool bYes = false; for (const FKey& K : { EKeys::E, EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom }) bYes |= DsBind::Menu(PC, K); if (bYes) DsOpt::GenAnswer(true); else if (Left <= 0) DsOpt::GenAnswer(false); return;
	}
	Listen();
	Art->A = 1; Art->Time += Dt; T += Dt; float Px = 0, Py = 0; const float Wx = Art->Mx, Wy = Art->My; if (PC->GetMousePosition(Px, Py)) { Art->Mx = (Px - Art->Ox) / Art->U; Art->My = (Py - Art->Oy) / Art->U; }
	Art->bMoved = FMath::Abs(Art->Mx - Wx) + FMath::Abs(Art->My - Wy) > 2; Art->bClick = PC->WasInputKeyJustPressed(EKeys::LeftMouseButton); static const bool bShots = FParse::Param(FCommandLine::Get(), TEXT("IntroShots")); if (bShots) Shots(Dt); static const bool bCreator = FParse::Param(FCommandLine::Get(), TEXT("CreatorShots")); if (bCreator) CreatorShots(Dt);
	{
		static const bool bTour = FString(FCommandLine::Get()).Contains(TEXT("-Tour=")); if (bTour && bAgain)
		{
			const float Wa = ShotAt; ShotAt += Dt; auto Now = [&](float S) { return Wa < S && ShotAt >= S; }; auto Pic = [](const TCHAR* N) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Tour") / N, true, false); };
			if (Now(7)) Pic(TEXT("st_creator.png")); if (Now(8)) { Ds::Save.Face.Take(Ds::Save.Gender, 14); Redress(); } if (Now(10)) Pic(TEXT("st_creator2.png")); if (Now(11)) Finish();
		}
	}

	if (At != EDsIntro::Menu && At != EDsIntro::Settings && At != EDsIntro::Body && At != EDsIntro::Create) {} else if (Yes()) DsSound::Ui(this, TEXT("sys_decide")); else if (No()) DsSound::Ui(this, TEXT("sys_cancel")); else if (Down() || Side()) DsSound::Ui(this, TEXT("sys_cursor"));
	if (At != EDsIntro::Body && At != EDsIntro::Create) { FCanvasTileItem B(FVector2D(0, 0), FVector2D(Canvas->SizeX, Canvas->SizeY), FLinearColor::Black); B.BlendMode = SE_BLEND_Opaque; Canvas->DrawItem(B); }
	{
		static FString Fs; static const bool bFs = FParse::Value(FCommandLine::Get(), TEXT("FilmShots="), Fs); static bool bOn = false; static float FsAt = 0, FsLen = 30, FsEach = 0.2f; static int32 FsNo = 0;
		if (bFs) { if (!bOn) { bOn = true; Roll(*Fs, false); T = 0; FParse::Value(FCommandLine::Get(), TEXT("FilmLen="), FsLen); FParse::Value(FCommandLine::Get(), TEXT("FilmEvery="), FsEach); } Show(); if ((FsAt += Dt) >= FsEach) { FsAt = 0; FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("FilmShots") / FString::Printf(TEXT("%s_%03d.png"), *FPaths::GetBaseFilename(Fs), FsNo++), false, false); } if (Over() || T > FsLen) FPlatformMisc::RequestExit(false); return; }
	}

	auto Still = [&](const TCHAR* N, float Least, EDsIntro To)
	{
		if (!Art->Files->UiTex(FString(TEXT("menu/Tex_")) + N) && !Missed.Contains(N)) { Missed.Add(N); UE_LOG(LogTemp, Warning, TEXT("Ds: MISSING PICTURE ui/menu/Tex_%s.png, its page stays black"), N); }
		const float K = FMath::Clamp(FMath::Min(T / StillIn, (StillGo + StillOut - T) / StillOut), 0.f, 1.f); Art->Img(N, 0, 0, 3840, 2160, FLinearColor(K, K, K, 1)); if (T > Least && AnyKey()) T = FMath::Max(T, StillEnd); if (T >= StillEnd && (DsSound::Ready() || T > StillEnd + 12)) Go(To);
	};
	static const TCHAR* const Mark = TEXT("../../Own/nvidia"); static const bool bMark = IConsoleManager::Get().FindConsoleVariable(TEXT("r.NGX.DLSS.Enable")) && FPaths::FileExists(FPaths::ProjectContentDir() / TEXT("Own/nvidia.png"));
	switch (At)
	{
	case EDsIntro::Partner:
	{
		if (UTexture2D* P = Art->Files->UiTex(Mark)) { const float Pw = P->GetSizeX(), Ph = P->GetSizeY(), Ps = FMath::Min(1700.f / Pw, 1000.f / Ph); Art->Tile(P, 1920 - Pw * Ps / 2, 1080 - Ph * Ps / 2, Pw * Ps, Ph * Ps, FLinearColor::White); } else T = StillEnd;
		if (T > 1 && AnyKey()) T = FMath::Max(T, StillEnd); if (T >= StillEnd) Go(EDsIntro::Attract); break;
	}
	case EDsIntro::Sony: Still(TEXT("sie_logo_screen"), 0.3f, EDsIntro::Studios); break;
	case EDsIntro::Studios: Show(); if (Over() || (T > 0.5f && AnyKey())) Go(EDsIntro::Bluepoint); break;
	case EDsIntro::Bluepoint: Still(TEXT("bp_logo_screen"), 1.f, bMark ? EDsIntro::Partner : EDsIntro::Attract); break;

	case EDsIntro::Logo: Show(); if (T >= PressAt) { Shown += Dt; Title(); } if (T > 0.5f && AnyKey()) Go(EDsIntro::Menu); else if (Over()) Go(EDsIntro::Title); break;
	case EDsIntro::Title: Show(); Shown += Dt; Title(); if (T > 0.3f && AnyKey()) Go(EDsIntro::Menu); else if (T > Attract) Go(EDsIntro::Attract); break;
	case EDsIntro::Attract: Show(); Subtitles(TEXT("attract_movie")); if (Over() || (T > 0.5f && AnyKey())) Go(EDsIntro::Logo); break;
	case EDsIntro::Menu: Show(); DrawMenu(); break;

	case EDsIntro::Credits: Show(); if (Over() || T > 900) { Stop(); Go(EDsIntro::Title); } break;
	case EDsIntro::Settings:
	{
		const bool bNo = No() || Art->Hit({ EKeys::SpaceBar }); if (bNo && DsHelp::IsOpen()) { DsHelp::Close(); Header(DSW(B48B9E98)); break; } if (bNo && DsKeys::IsOpen()) { DsKeys::Close(); DsSound::Ui(this, TEXT("sys_cancel")); break; } if (bNo && Art->SetSel < 0) { UDsMenu::DropPend(); Go(EDsIntro::Menu); break; } if (bNo) Art->SetSel = -1;
		Header(DSW(B48B9E98)); Art->bOpen = true; Art->DrawSettings(); Art->bOpen = false; break;
	}
	case EDsIntro::Body: case EDsIntro::Create: DrawStage(Dt); Header(DSW(D3AECF57)); if (At == EDsIntro::Body) DrawBody(); else DrawCreate(Dt); break;
	case EDsIntro::Film:
	{
		Show(); Subtitles(TEXT("history_of_the_world")); bool bHold = false; for (const FKey& K : { EKeys::SpaceBar, EKeys::E, EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom }) bHold |= DsBind::MenuDown(PC, K); Skip = FMath::Clamp(Skip + (bHold ? Dt : -Dt * 2), 0.f, 1.f);
		if (Skip > 0.02f && T > 0.8f) { Art->Key(TEXT("space"), DsPad::EBtn::Cross, 3720, 2040, 62);   Art->Turned(TEXT("ButtonSkip_RadialRing"), 3720, 2040, 96, 96, 0, FLinearColor::White, Skip); } if ((Skip >= 1 && T > 1) || Over()) Go(EDsIntro::Leave); break;
	}
	default: break;
	}
}

void ADsIntroHud::Title() { const float K = 0.55f + 0.45f * FMath::Cos(Shown * PI); Art->Text(DSW(564AD075), 1920, 1920, 50, DsIn::P(0.88f, 0.88f, 0.88f, FMath::Min(1.f, Shown) * K), 1); }

void ADsIntroHud::Header(const TCHAR* Word)
{
	Art->Band();
	Art->Img(TEXT("Header_AnchorDesign"), 50, -80, 394, 394, DsIn::P(0, 0, 0, 0.3f));   Art->Tile(Art->Files->UiTex(TEXT("menu/Tex_Header_Icon_Glow")), 146, 12, 200, 200, DsIn::P(0.31f, 0.31f, 0.31f), SE_BLEND_Additive); Art->Img(TEXT("Header_CharCreator_Icon"), 173, 40, 146, 146, DsIn::P(0.71f, 0.71f, 0.71f)); Art->Tile(Art->Files->UiTex(TEXT("menu/Tex_Header_Icon_Glow")), 146, 12, 200, 200, DsIn::P(0.22f, 0.22f, 0.22f), SE_BLEND_Additive);
	Art->Img(TEXT("Header_LineDivider"), 0, 210, 2460, 8, DsIn::P(0.75f, 0.7f, 0.55f, 0.9f)); Art->Head(Word);
}

void ADsIntroHud::DrawMenu()
{
	const bool bOld = FPaths::FileExists(Ds::SaveFile()); TArray<TPair<FString, int32>> L; if (bOld) L.Add({ DSW(7AC9BE94), 0 }); L.Add({ DSW(6E4EC62B), 1 }); L.Add({ DSW(B48B9E98), 2 }); L.Add({ DSW(B9F7A57C), 3 });
	Idle = Art->bMoved || AnyKey() || Down() ? 0 : Idle + GetWorld()->GetDeltaSeconds(); if (Idle > Attract) { Idle = 0; Go(EDsIntro::Attract); return; }
	Sel = (Sel + Down() + L.Num()) % L.Num(); bool bDo = Yes() && T > 0.3f; float Y = 820;
	for (int32 I = 0; I < L.Num(); ++I)
	{
		const bool bSmall = L[I].Value >= 2; if (I && bSmall && L[I - 1].Value < 2) Y += 56; if (Art->Over(760, Y - 58, 700, 116)) { if (Art->bMoved) Sel = I; if (Art->bClick && T > 0.3f) { Sel = I; bDo = true; } }
		const bool bOn = Sel == I; if (bOn) Art->Img(TEXT("SideAligned_Short_Highlight"), 742, Y - 85, 734, 155, DsIn::P(0.185f, 0.365f, 0.345f)); Art->Text(L[I].Key, 820, Y, bSmall ? 45 : 53, bOn ? DsIn::Bright : DsIn::Rest); Y += 116;
	}
	static const TCHAR* Legal[2] = { DSWX(32EAD434, n1), DSWX(32EAD434, n2) };
	for (int32 I = 0; I < 2; ++I) { Art->Text(Legal[I], 1923, 2036 + I * 54, 36, DsIn::P(0, 0, 0, 0.8f), 1); Art->Text(Legal[I], 1920, 2033 + I * 54, 36, DsIn::P(0.88f, 0.88f, 0.88f, 0.9f), 1); }
	if (!bDo) return;
	switch (L[Sel].Value)
	{
	case 0:
	{

		Ds::Save = FDsSave(); Ds::Restore(); Stop(); FString To = Ds::Save.Map; ADsMode::ArriveAt = NAME_None; ADsMode::Back = 0;
		if (To.IsEmpty() || !FPackageName::DoesPackageExist(TEXT("/Game/") + To + TEXT("/") + To) || !DsWhere::Has(To)) To = TEXT("Nexus");
		else { if (!Ds::Save.Arrive.IsEmpty()) ADsMode::ArriveAt = FName(*Ds::Save.Arrive); const FVector4 Q = Ds::Save.Place; if (Q.X != 0 || Q.Y != 0 || Q.Z != 0) { ADsMode::Back = 1; ADsMode::BackAt = FVector(Q.X, Q.Y, Q.Z); ADsMode::BackYaw = Q.W; } }
		UE_LOG(LogTemp, Display, TEXT("Ds: CONTINUE in %s, arrival '%s', place %s"), *To, *Ds::Save.Arrive, ADsMode::Back ? *ADsMode::BackAt.ToCompactString() : TEXT("of the arrival")); UGameplayStatics::OpenLevel(this, *To, true, TEXT("Game=/Script/NexusUE.DsMode")); break;
	}
	case 1: Go(EDsIntro::Body); break; case 2: Art->SetCat = 0; Art->SetSel = -1; Go(EDsIntro::Settings); break;
	default: UKismetSystemLibrary::QuitGame(this, PlayerOwner, EQuitPreference::Quit, false);
	}
}

void ADsIntroHud::Back() { Go(EDsIntro::Leave); }

void ADsIntroHud::Finish()
{
	if (bAgain) { Ds::Store(); Back(); return; }

	const FString Was = Ds::SaveFile(); if (FPaths::FileExists(Was)) IFileManager::Get().Copy(*(FPaths::GetPath(Was) / FPaths::GetBaseFilename(Was) + TEXT("_before_new_game.json")), *Was);
	Ds::Save.Name = Name.TrimStartAndEnd(); const DsIn::FGift& G = DsIn::Gifts[Gift]; if (const int32 N = FCString::Atoi(*DsWords::En(G.Num)); G.Id && N > 0) Ds::Give(G.Cat, G.Id, N); Ds::Save.Map = TEXT("Tutorial"); Ds::Save.Arrive.Reset(); Ds::Save.Place = FVector4(0, 0, 0, 0); Ds::Store(); Go(EDsIntro::Film);
}

void ADsIntroHud::Shots(float Dt)
{
	static const TCHAR* N[] = { TEXT("i_sony"), TEXT("i_studios"), TEXT("i_bluepoint"), TEXT("i_logo"), TEXT("i_title"), TEXT("i_menu"), TEXT("i_settings"), TEXT("i_body"), TEXT("i_main"), TEXT("i_noname"), TEXT("i_class"), TEXT("i_class_mage"), TEXT("i_gift"), TEXT("i_foundation"), TEXT("i_looks"), TEXT("i_c00"), TEXT("i_c01"), TEXT("i_c02"), TEXT("i_c03"), TEXT("i_c04"), TEXT("i_c05"), TEXT("i_c06"), TEXT("i_c07"), TEXT("i_c08"), TEXT("i_c09"), TEXT("i_c10"), TEXT("i_c11"), TEXT("i_woman"), TEXT("i_woman2"), TEXT("i_woman3"), TEXT("i_film") };
	const int32 Was = ShotNo / 2; const float Wait = ShotNo < 0 ? 0.8f : ShotNo % 2 ? 0.4f : Was == 3 ? 8.f : Was == 8 || Was >= 14 ? 5.f : 2.f; if ((ShotAt += Dt) < Wait) return;
	ShotAt = 0; ++ShotNo; const int32 I = ShotNo / 2; if (I >= UE_ARRAY_COUNT(N)) { FPlatformMisc::RequestExit(false); return; }
	if (ShotNo % 2) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("MenuShots") / N[I] + TEXT(".png"), true, false); return; } FDsSave& V = Ds::Save; if (I > 7) T = 0;
	switch (I)
	{
	case 1: Go(EDsIntro::Studios); break; case 2: Go(EDsIntro::Bluepoint); break; case 3: Go(EDsIntro::Logo); break; case 4: Go(EDsIntro::Title); break; case 5: Go(EDsIntro::Menu); break; case 6: Go(EDsIntro::Settings); break; case 7: Go(EDsIntro::Body); break;
	case 8: V.Gender = 1; V.Face.Take(1, 0); Redress(); Go(EDsIntro::Create); Sel = 6; break; case 9: Pop = 3; break; case 10: Pop = 0; Page = EDsMake::Class; Sel = 0; break; case 11: Sel = 4; break; case 12: Set(6); Page = EDsMake::Gift; Sel = 2; break; case 13: Page = EDsMake::Foundation; Sel = 0; break;
	case 14: Set(FMath::Max(0, Ds::Classes.IndexOfByPredicate([](const FDsClass& C) { return C.Name == DsWords::En(DSW(8EAFC0E1)); }))); Page = EDsMake::Looks; Sel = 0; break; case 30: Go(EDsIntro::Film); break;
	case 27: case 28: case 29: V.Gender = 1; V.Face.Take(1, I == 27 ? 0 : I == 28 ? 5 : 21); Redress(); Cat = 0; Page = EDsMake::Part; break;
	default: if (I >= 15 && I <= 26) { V.Gender = 0; V.Face.Take(0, (I - 15) * 2); Redress(); Cat = I - 15; Page = EDsMake::Part; } break;
	}
}
