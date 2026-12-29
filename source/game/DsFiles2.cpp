#include "DsFiles2.h"
#include "DsSound.h"
#include "Components/AudioComponent.h"
#include "Dom/JsonObject.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWaveProcedural.h"

static USoundAttenuation* Fall(float Far)
{
	static TMap<int32, TWeakObjectPtr<USoundAttenuation>> All; TWeakObjectPtr<USoundAttenuation>& P = All.FindOrAdd((int32)Far); if (P.IsValid()) return P.Get();
	USoundAttenuation* A = NewObject<USoundAttenuation>(GetTransientPackage()); A->AddToRoot(); FSoundAttenuationSettings& S = A->Attenuation; S.bAttenuate = true; S.bSpatialize = true; S.AttenuationShape = EAttenuationShape::Sphere; S.AttenuationShapeExtents = FVector(FMath::Min(400.f, Far * 0.15f)); S.FalloffDistance = Far; S.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound; S.dBAttenuationAtMax = -60; P = A; return A;
}

struct FDsWav { int32 Rate = 48000, Ch = 1; TArray<uint8> D; };

static void DsEven(FDsWav& W, float To, const FString& File)
{
	int16* S = (int16*)W.D.GetData(); const int32 N = W.D.Num() / 2, K = FMath::Max(1, W.Rate / 20 * W.Ch); TArray<double> E; E.Reserve(N / K + 1);
	for (int32 I = 0; I + K <= N; I += K) { double X = 0; for (int32 J = I; J < I + K; ++J) X += FMath::Square(S[J] / 32768.0); X /= K; if (X > 1e-5) E.Add(X); }
	if (!E.Num()) return; double M = 0; for (double X : E) M += X; M /= E.Num(); double Sum = 0; int32 C = 0; for (double X : E) if (X > M * 0.1) { Sum += X; ++C; } if (!C) return;
	const float Is = (float)(4.342944819 * FMath::Loge(Sum / C)), Db = FMath::Min(To - Is, 14.f); const float G = FMath::Pow(10.f, Db / 20); const float Knee = 0.5f, Top = 0.89f;
	for (int32 I = 0; I < N; ++I) { float X = S[I] / 32768.f * G; const float A = FMath::Abs(X); if (A > Knee) X = FMath::Sign(X) * (Knee + (Top - Knee) * FMath::Tanh((A - Knee) / (Top - Knee))); S[I] = (int16)FMath::RoundToInt(X * 32767); }
	UE_LOG(LogTemp, Display, TEXT("Ds: speech %s lies at %.1f dB, raised by %.1f dB"), *FPaths::GetBaseFilename(File), Is, Db);
}

static const FDsWav* Wav(const FString& File, float Even = 0)
{
	static TMap<FString, TSharedPtr<FDsWav>> All; const FString Key = Even < 0 ? File + TEXT("|") : File; if (const TSharedPtr<FDsWav>* W = All.Find(Key)) return W->Get(); TSharedPtr<FDsWav>& N = All.Add(Key); TArray<uint8> B; if (!FFileHelper::LoadFileToArray(B, *File) || B.Num() < 44) { UE_LOG(LogTemp, Warning, TEXT("Ds: no sound %s"), *File); return nullptr; }
	TSharedPtr<FDsWav> W = MakeShared<FDsWav>(); int32 P = 12; while (P + 8 <= B.Num()) { int32 Z; FMemory::Memcpy(&Z, &B[P + 4], 4); if (Z < 0) return nullptr; if (!FMemory::Memcmp(&B[P], "fmt ", 4)) { uint16 C; FMemory::Memcpy(&C, &B[P + 10], 2); W->Ch = C; FMemory::Memcpy(&W->Rate, &B[P + 12], 4); } else if (!FMemory::Memcmp(&B[P], "data", 4)) { const int32 L = FMath::Min(Z, B.Num() - P - 8) & ~3; W->D.Append(&B[P + 8], L); break; } P += 8 + Z + (Z & 1); }
	if (!W->D.Num()) return nullptr; if (Even < 0) DsEven(*W, Even, File); N = W; return W.Get();
}

static USoundWaveProcedural* DsWaveOf(const FDsWav* W)
{
	USoundWaveProcedural* S = NewObject<USoundWaveProcedural>(); S->SetSampleRate(W->Rate); S->NumChannels = W->Ch; S->Duration = (float)W->D.Num() / (2 * W->Ch * W->Rate); S->SoundGroup = SOUNDGROUP_Effects; S->bLooping = false; S->QueueAudio(W->D.GetData(), W->D.Num()); return S;
}

struct FDsLineSnd { float Near = 2, Far = 65; bool bFlat = false; int32 Mix = 0; };
static FDsLineSnd DsLineSnd(const FString& File)
{
	static TMap<FString, FDsLineSnd> All; static bool bRead = false;
	if (!bRead)
	{
		bRead = true; FString T; TSharedPtr<FJsonObject> O; if (FFileHelper::LoadFileToString(T, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/snd_voice.json")))) FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(T), O);
		if (O) for (const auto& E : O->Values) { const TArray<TSharedPtr<FJsonValue>>& A = E.Value->AsArray(); if (A.Num() < 4) continue; FDsLineSnd& L = All.Add(FString(E.Key)); L.Near = (float)A[0]->AsNumber(); L.Far = (float)A[1]->AsNumber(); L.bFlat = A[2]->AsNumber() > 0 || L.Far <= 0; L.Mix = (int32)A[3]->AsNumber(); }
		else UE_LOG(LogTemp, Warning, TEXT("Ds: no list of spoken lines"));
	}
	FString N = FPaths::GetBaseFilename(File); int32 I; if (!All.Contains(N) && N.FindLastChar(TEXT('_'), I)) N.LeftInline(I); const FDsLineSnd* L = All.Find(N); return L ? *L : FDsLineSnd();
}

UAudioComponent* DsSnd::Speak(const UObject* O, const FString& File, const FVector& At, USceneComponent* On)
{

	const FDsWav* W = Wav(File, -15); if (!W || !On) return nullptr; const FDsLineSnd L = DsLineSnd(File); USoundWaveProcedural* S = DsWaveOf(W); S->Priority = 20;

	const float Near = FMath::Max(600.f, L.Near * 100), Far = FMath::Max(L.Far * 100, Near + 1000); USoundAttenuation* A = L.bFlat ? nullptr : DsSound::Falling(8, Near, Far); if (!A && !L.bFlat) A = Fall(6500);
	UAudioComponent* C = UGameplayStatics::SpawnSoundAttached(S, On, NAME_None, At, EAttachLocation::KeepWorldPosition, true, 1, 1, 0, A); if (!C) return nullptr; if (L.bFlat) C->bAllowSpatialization = false;
	if (UDsEar* E = UDsEar::Of(O)) { if (L.Mix & 1) E->Mute(TEXT("Conversation_Music_Duck"), C); if (L.Mix & 2) E->Mute(TEXT("Conversation_Combat_Duck"), C); if (L.Mix & 4) E->Mute(TEXT("Biorr_Combat_Duck"), C); }
	return C;
}

UAudioComponent* DsSnd::Play(const UObject* O, const FString& File, const FVector& At, float Vol, float Far, USceneComponent* On)
{

	const FString Bn = FPaths::GetBaseFilename(File); const bool bFilmVo = File.Contains(TEXT("film_snd")) && (Bn.EndsWith(TEXT("_vo")) || Bn.StartsWith(TEXT("vo_")));
	if (File.Contains(TEXT("film_snd")))
	{

		static const TMap<FString, float> Own = [] { TMap<FString, float> M; TArray<FString> R; FFileHelper::LoadFileToStringArray(R, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/film_vol.txt"))); for (const FString& L : R) { FString N, V; if (L.Split(TEXT(" "), &N, &V)) M.Add(N, FCString::Atof(*V)); } return M; }();
		if (const float* V = Own.Find(FPaths::GetCleanFilename(File))) { Vol *= *V; if (Vol <= 0) return nullptr; }
	}
	const FDsWav* W = Wav(File, bFilmVo ? -18.f : 0.f); if (!W) return nullptr; USoundWaveProcedural* S = DsWaveOf(W);
	if (On) return UGameplayStatics::SpawnSoundAttached(S, On, NAME_None, At, EAttachLocation::KeepWorldPosition, true, Vol, 1, 0, Far > 0 ? Fall(Far) : nullptr); if (Far <= 0) return UGameplayStatics::SpawnSound2D(O, S, Vol); return UGameplayStatics::SpawnSoundAtLocation(O, S, At, FRotator::ZeroRotator, Vol, 1, 0, Fall(Far));
}

void DsSnd::Asset(const UObject* O, const FString& Path, const FVector& At, float Vol, float Far)
{
	if (USoundBase* S = LoadObject<USoundBase>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet)) { UGameplayStatics::PlaySoundAtLocation(O, S, At, Vol, FMath::FRandRange(0.97f, 1.03f), 0, Fall(Far)); return; }

	const FString File = FPaths::ProjectContentDir() / TEXT("Ds/snd/brk") / FPaths::GetBaseFilename(Path) + TEXT(".wav"); if (FPaths::FileExists(File)) Play(O, File, At, Vol, Far); else UE_LOG(LogTemp, Warning, TEXT("Ds: no sound %s"), *Path);
}
