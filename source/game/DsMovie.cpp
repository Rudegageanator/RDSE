#include "DsMovie.h"
#include "DsWords.h"
#include "DsBind.h"
#include "BinkMediaPlayer.h"
#include "BinkMediaTexture.h"
#include "CanvasItem.h"
#include "Components/AudioComponent.h"
#include "DsIntroArt.h"
#include "DsMenu.h"
#include "DsWhere.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/SoundWaveProcedural.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	struct FLine { FString Text; float From, Len; };
	TStrongObjectPtr<UBinkMediaPlayer> GFilm; TStrongObjectPtr<UBinkMediaTexture> GTex; TStrongObjectPtr<USoundWaveProcedural> GWave; TWeakObjectPtr<UAudioComponent> GSound; TWeakObjectPtr<UWorld> GOver;
	TArray<FLine> GLines; double GLast = 0, GBegan = 0; float GTime = 0, GSkip = 0; bool bRuns = false;

	void End(const TCHAR* Why)
	{
		if (!bRuns) return; bRuns = false; UE_LOG(LogTemp, Display, TEXT("Ds: film over the level ends after %.1f s: %s"), GTime, Why);
		if (GFilm) GFilm->CloseUrl(); if (GSound.IsValid()) GSound->Stop(); GSound = nullptr; GFilm.Reset(); GTex.Reset(); GWave.Reset(); GLines.Empty(); if (GOver.IsValid()) UGameplayStatics::SetGamePaused(GOver.Get(), false); GOver = nullptr;
	}

	void Sound(UWorld* W, const FString& File)
	{
		TArray<uint8> B; if (!FFileHelper::LoadFileToArray(B, *DsWords::VoiceFile(TEXT("Ds/snd"), File + TEXT(".wav"))) || B.Num() < 100) { UE_LOG(LogTemp, Warning, TEXT("Ds: no sound for film %s"), *File); return; }
		int32 P = 12; while (P + 8 < B.Num() && FMemory::Memcmp(&B[P], "data", 4)) { int32 Z; FMemory::Memcpy(&Z, &B[P + 4], 4); if (Z < 0) return; P += 8 + Z; } P += 8; if (P >= B.Num()) return; const int32 N = (B.Num() - P) & ~3;
		USoundWaveProcedural* S = NewObject<USoundWaveProcedural>(); GWave.Reset(S); S->SetSampleRate(48000); S->NumChannels = 2; S->Duration = N / 192000.f; S->SoundGroup = SOUNDGROUP_Music; S->bLooping = false; S->QueueAudio(&B[P], N);
		GSound = UGameplayStatics::SpawnSound2D(W, S, 1, 1, 0, nullptr, false, true);
	}
}

bool DsMovie::Play(UWorld* W, int32 Number)
{
	const TCHAR* const Name = Number == 6 ? TEXT("the_monumental") : nullptr; if (!W || !Name) return false; End(TEXT("another one begins"));
	GFilm.Reset(NewObject<UBinkMediaPlayer>()); GTex.Reset(NewObject<UBinkMediaTexture>()); const bool bOk = GFilm->OpenUrl(DsWhere::Film(Name)); GTex->SetMediaPlayer(GFilm.Get()); GTex->UpdateResource(); GFilm->SetLooping(false);
	UE_LOG(LogTemp, Display, TEXT("Ds: film %s over the level: %s, %.1f s"), Name, bOk ? TEXT("open") : TEXT("FAILED"), GFilm->GetDuration().GetTotalSeconds()); if (!bOk) { GFilm.Reset(); GTex.Reset(); return false; }
	TArray<FString> R; FFileHelper::LoadFileToStringArray(R, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/subtitles.txt"))); GLines.Empty();
	for (const FString& S : R) { TArray<FString> P; S.ParseIntoArray(P, TEXT("\t")); if (P.Num() == 4 && P[0] == Name) GLines.Add({ P[3], FCString::Atof(*P[1]), FCString::Atof(*P[2]) }); }
	GFilm->Play(); Sound(W, Name); GOver = W; GTime = GSkip = 0; GLast = GBegan = FPlatformTime::Seconds(); bRuns = true; UGameplayStatics::SetGamePaused(W, true); return true;
}

bool DsMovie::Running(const UWorld* W) { return bRuns && GOver.Get() == W; }

bool DsMovie::Draw(UDsMenu* M, UCanvas* C, APlayerController* PC)
{
	if (!bRuns) return false; if (!M || !C || !PC || PC->GetWorld() != GOver.Get()) { End(TEXT("the level is gone")); return false; }
	const double Now = FPlatformTime::Seconds(); const float Dt = (float)FMath::Min(Now - GLast, 0.1); GLast = Now; GTime = (float)(Now - GBegan);

	const float Told = (float)GFilm->GetTime().GetTotalSeconds(), Len = (float)GFilm->GetDuration().GetTotalSeconds(), At = Told > GTime + 1 ? GTime : Told;
	FCanvasTileItem Bk(FVector2D(0, 0), FVector2D(C->SizeX, C->SizeY), FLinearColor::Black); Bk.BlendMode = SE_BLEND_Opaque; C->DrawItem(Bk);
	if (GTex->GetResource()) { FCanvasTileItem I(FVector2D(M->Ox, M->Oy), GTex->GetResource(), FVector2D(3840, 2160) * M->U, FLinearColor::White); I.BlendMode = SE_BLEND_Opaque; C->DrawItem(I); }
	for (const FLine& N : GLines) if (At >= N.From && At < N.From + N.Len)
	{
		TArray<FString> R; DsWords::Of(N.Text).ParseIntoArray(R, TEXT("|")); for (int32 I = 0; I < R.Num(); ++I) { const float Y = 1960 - (R.Num() - 1 - I) * 76.f; M->Text(R[I], 1923, Y + 3, 60, DsIn::P(0, 0, 0, 0.9f), 1); M->Text(R[I], 1920, Y, 60, DsIn::Main, 1); }
	}
	bool bHold = false; for (const FKey& K : { EKeys::SpaceBar, EKeys::E, EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom }) bHold |= DsBind::MenuDown(PC, K); GSkip = FMath::Clamp(GSkip + (bHold && GTime > 0.8f ? Dt : -Dt * 2), 0.f, 1.f);
	if (GSkip > 0.02f) { M->Key(TEXT("space"), DsPad::EBtn::Cross, 3720, 2040, 62); M->Turned(TEXT("ButtonSkip_RadialRing"), 3720, 2040, 96, 96, 0, FLinearColor::White, GSkip); }
	if (GSkip >= 1) End(TEXT("skipped")); else if (GTime >= 1 && Len > 0.5f && (At >= Len - 0.15f || GTime > Len + 5)) End(TEXT("over")); return true;
}
