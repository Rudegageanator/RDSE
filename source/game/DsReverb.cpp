#include "DsReverb.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/Package.h"
#include "DsData.h"
#include "AudioDevice.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Components/AudioComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Sound/SoundEffectSubmix.h"
#include "Sound/SoundSubmix.h"
#if __has_include("SubmixEffects/SubmixEffectConvolutionReverb.h")
#include "SubmixEffects/SubmixEffectConvolutionReverb.h"
#include "EffectConvolutionReverb.h"
#define DS_HAS_CONVOLUTION 1
#else
#define DS_HAS_CONVOLUTION 0
#endif

namespace DsReverbImpl
{
	struct FDsIr { FString File; int32 Channels = 0, Rate = 0; };
	struct FDsBus { FString Ir; float WetDb = 0; };
	struct FDsRooms { FString Default; TArray<FDsReverbRoom> Rooms; };
	struct FDsReverbBook { TMap<FString, FDsIr> Irs; TMap<FString, FDsBus> Buses; TMap<FString, FDsRooms> Maps; bool bOk = false; };

	const FDsReverbBook& RvBook()
	{
		static FDsReverbBook B; static bool bRead = false; if (bRead) return B; bRead = true;
		FString T; TSharedPtr<FJsonObject> J;
		if (!FFileHelper::LoadFileToString(T, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/reverb.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(T), J) || !J) { UE_LOG(LogTemp, Warning, TEXT("Ds: reverb.json is missing, run tools/reverb_build.py")); return B; }
		for (const auto& E : J->GetObjectField(TEXT("ir"))->Values) { const TSharedPtr<FJsonObject> O = E.Value->AsObject(); FDsIr& I = B.Irs.Add(E.Key); I.File = O->GetStringField(TEXT("file")); I.Channels = O->GetIntegerField(TEXT("channels")); I.Rate = O->GetIntegerField(TEXT("rate")); }
		for (const auto& E : J->GetObjectField(TEXT("bus"))->Values) { const TSharedPtr<FJsonObject> O = E.Value->AsObject(); FDsBus& U = B.Buses.Add(E.Key); U.Ir = O->GetStringField(TEXT("ir")); U.WetDb = (float)O->GetNumberField(TEXT("wet_db")); }
		for (const auto& E : J->GetObjectField(TEXT("maps"))->Values)
		{
			const TSharedPtr<FJsonObject> O = E.Value->AsObject(); FDsRooms& M = B.Maps.Add(E.Key); O->TryGetStringField(TEXT("default"), M.Default);
			for (const TSharedPtr<FJsonValue>& V : O->GetArrayField(TEXT("rooms")))
			{

				const TArray<TSharedPtr<FJsonValue>>& A = V->AsArray(); if (A.Num() < 19) continue;
				auto At = [&A](int32 I) { return FVector(A[I]->AsNumber(), A[I + 1]->AsNumber(), A[I + 2]->AsNumber()); };
				FDsReverbRoom R; R.Bus = A[0]->AsString(); R.Name = A[3]->AsString(); R.Priority = (int32)A[1]->AsNumber(); R.Volume = (float)A[2]->AsNumber(); R.At = At(4); R.Half = At(7); for (int32 K = 0; K < 3; ++K) R.Ax[K] = At(10 + 3 * K);
				R.Size = R.Half.X * R.Half.Y * R.Half.Z; M.Rooms.Add(R);
			}
		}
		B.bOk = true; return B;
	}

	bool RvLoadIr(const FDsIr& I, TArray<float>& Out, int32& Ch, int32& Rate)
	{
		TArray<uint8> Raw; if (!FFileHelper::LoadFileToArray(Raw, *(FPaths::ProjectContentDir() / TEXT("Ds") / I.File)) || Raw.Num() < 16 || FMemory::Memcmp(Raw.GetData(), "DSIR", 4)) return false;
		uint32 H[3]; FMemory::Memcpy(H, Raw.GetData() + 4, 12); Ch = (int32)H[0]; Rate = (int32)H[1]; const int64 N = (int64)H[0] * H[2];
		if (Ch <= 0 || Raw.Num() < 16 + N * 4) return false;
		Out.SetNumUninitialized((int32)N); FMemory::Memcpy(Out.GetData(), Raw.GetData() + 16, N * 4); return true;
	}
}

UDsReverb* UDsReverb::Of(const UObject* O) { using namespace DsReverbImpl; const UWorld* W = O && GEngine ? GEngine->GetWorldFromContextObject(O, EGetWorldErrorMode::ReturnNull) : nullptr; return W ? W->GetSubsystem<UDsReverb>() : nullptr; }
TStatId UDsReverb::GetStatId() const { using namespace DsReverbImpl; RETURN_QUICK_DECLARE_CYCLE_STAT(UDsReverb, STATGROUP_Tickables); }

void UDsReverb::Send(UAudioComponent* C, bool bWorld)
{
	using namespace DsReverbImpl;
	if (!C || !bWorld) return;
	UDsReverb* R = Of(C); if (!R || !R->Submix) return;
	C->SetSubmixSend(R->Submix, 1.f);
}

bool UDsReverb::Start()
{
	using namespace DsReverbImpl;
	bStarted = true; Map = Ds::MapName(GetWorld()); const FDsReverbBook& B = RvBook();
	if (!B.bOk || !B.Maps.Contains(Map)) { UE_LOG(LogTemp, Display, TEXT("Ds: reverb has no rooms for map %s"), *Map); return false; }
#if DS_HAS_CONVOLUTION
	FAudioDevice* Dev = GetWorld()->GetAudioDeviceRaw(); if (!Dev) return false;

	static TStrongObjectPtr<USoundSubmix> GSubmix; if (!GSubmix) { GSubmix.Reset(NewObject<USoundSubmix>(GetTransientPackage(), TEXT("DsRoomReverb"))); Dev->RegisterSoundSubmix(GSubmix.Get(), true); }
	Submix = GSubmix.Get();
#endif
	return true;
}

USoundEffectSubmixPreset* UDsReverb::PresetOf(const FString& Name)
{
	using namespace DsReverbImpl;
	if (TObjectPtr<USoundEffectSubmixPreset>* P = Presets.Find(Name)) return P->Get();
	Presets.Add(Name, nullptr);
#if DS_HAS_CONVOLUTION
	const FDsReverbBook& B = RvBook(); const FDsBus* U = B.Buses.Find(Name); const FDsIr* I = U ? B.Irs.Find(U->Ir) : nullptr; if (!I) return nullptr;
	TArray<float> S; int32 Ch = 0, Rate = 0; if (!RvLoadIr(*I, S, Ch, Rate)) { UE_LOG(LogTemp, Warning, TEXT("Ds: reverb IR %s does not load"), *I->File); return nullptr; }
	UAudioImpulseResponse* Ir = NewObject<UAudioImpulseResponse>(GetTransientPackage()); Ir->ImpulseResponse = MoveTemp(S); Ir->NumChannels = Ch; Ir->SampleRate = Rate; Ir->NormalizationVolumeDb = FMath::Clamp(U->WetDb, -60.f, 15.f); Ir->bTrueStereo = false;
	USubmixEffectConvolutionReverbPreset* P = NewObject<USubmixEffectConvolutionReverbPreset>(GetTransientPackage());
	P->SetImpulseResponse(Ir);
	FSubmixEffectConvolutionReverbSettings St = P->GetSettings(); St.WetVolumeDb = 0.f; St.DryVolumeDb = -96.f; St.bBypass = false; St.bMixInputChannelFormatToImpulseResponseFormat = true; St.bMixReverbOutputToOutputChannelFormat = true; P->SetSettings(St);
	Keep.Add(Ir); Presets[Name] = P; return P;
#else
	return nullptr;
#endif
}

void UDsReverb::Tick(float Dt)
{ TRACE_CPUPROFILER_EVENT_SCOPE(DsReverbTick);
	using namespace DsReverbImpl;
	if ((Wait -= Dt) > 0) return; Wait = 0.25f;
	if (!bStarted && !Start()) return;
	const FDsReverbBook& B = RvBook(); const FDsRooms* M = B.Maps.Find(Map); if (!M) return;
	const APlayerController* C = GetWorld()->GetFirstPlayerController(); if (!C) return;
	FVector Ear, F, Rt; C->GetAudioListenerPosition(Ear, F, Rt);
	const FDsReverbRoom* Best = nullptr;
	for (const FDsReverbRoom& R : M->Rooms)
	{
		const FVector D = Ear - R.At; if (FMath::Abs(D | R.Ax[0]) > R.Half.X || FMath::Abs(D | R.Ax[1]) > R.Half.Y || FMath::Abs(D | R.Ax[2]) > R.Half.Z) continue;
		if (!Best || R.Priority > Best->Priority || (R.Priority == Best->Priority && R.Size < Best->Size)) Best = &R;
	}
	const FString Want = Best ? Best->Bus : M->Default; const float Vol = Best ? Best->Volume : 1.f;
	if (Want == Bus) return;
	Bus = Want; Room = Best ? Best->Name : FString();
	UE_LOG(LogTemp, Display, TEXT("Ds: reverb %s (%s) on %s"), *Bus, Best ? *Room : TEXT("default"), *Map);
	if (!Submix) return;
	TArray<USoundEffectSubmixPreset*> Chain; if (USoundEffectSubmixPreset* P = Bus.IsEmpty() ? nullptr : PresetOf(Bus)) Chain.Add(P);
	if (Chain.Num()) UAudioMixerBlueprintLibrary::SetSubmixEffectChainOverride(this, Submix, Chain, 1.f); else UAudioMixerBlueprintLibrary::ClearSubmixEffectChainOverride(this, Submix, 1.f);
	Submix->SetSubmixOutputVolume(this, Chain.Num() ? Vol : 0.f);
}

void UDsReverb::Deinitialize()
{
	using namespace DsReverbImpl;

	Submix = nullptr; Presets.Reset(); Keep.Reset(); Super::Deinitialize();
}
