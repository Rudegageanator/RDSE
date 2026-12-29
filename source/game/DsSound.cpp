#include "DsSound.h"
#include "DsReverb.h"
#include "DsRumble.h"
#include "DsField.h"
#include "DsData.h"
#include "DsEnemy.h"
#include "DsEvents.h"
#include "DsFighter.h"
#include "DsFx.h"
#include "DsMenu.h"
#include "DsPlayer.h"
#include "Animation/AnimSequence.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformFileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Sound/SoundAttenuation.h"
#include "Tasks/Task.h"
#include "TimerManager.h"
#include <atomic>

struct FDsCase { float Lo = 0, Hi = 0; bool bElse = false; int32 To = -1; };
struct FDsCue
{
	TArray<int32> F; TArray<float> Vol, Wait; float P0 = 1, P1 = 1, Near = 0, Far = 0, E0 = -1, E1 = -1, Db = 0, Chance = 1, Start = 0, K = 1; int32 Intro = -1, Max = 0, Same = -1, Slot = -1; bool bLoop = false, bOwn = false;
	TArray<int32> With, High; TArray<FVector2f> Rise; FName By; TArray<FDsCase> Case; TMap<FName, int32> Floor, Size; TArray<TPair<FString, int32>> Voice;
};
struct FDsHeardAt { float T = 0; int32 Cue = -1;   int32 Held = 0; FName Bone; };
struct FDsSpot { int32 Cue = -1; FVector At = FVector::ZeroVector, Half = FVector::ZeroVector, Ax[3]; float R = 0;   bool bBox = false;   FString On; };

struct FDsWalk { FVector At, Half, Ax[3]; float Again = -1; bool bStop = false; struct FOne { int32 Cue; FVector At; float Wait; }; TArray<FOne> In, Out; };
struct FDsSpots { TArray<FDsWalk> Walks; TArray<FDsSpot> Rooms, Spots, Called; FVector BoxAt = FVector::ZeroVector, BoxHalf = FVector::ZeroVector; };

struct FDsMixRow { float In = 1, Out = 1; TArray<TPair<int32, float>> Db; };

struct FDsTurn { FString Ev, To; TArray<FString> From; float Wait = 0, Fade = 1; };
struct FDsBook { TArray<FString> Files; TArray<FDsCue> Cues; TMap<FString, int32> Find; TMap<FString, TMap<int32, TArray<FDsHeardAt>>> Moves; TMap<FString, FDsSpots> Places; TArray<FDsTurn> Turns; TMap<FString, TArray<float>> Curves; TMap<int32, FString> SlotCurve; TMap<FString, FDsMixRow> Mix; int32 Arrive = -1; };

static TSharedPtr<FJsonObject> DsSoundJson(const TCHAR* Name)
{
	FString T; TSharedPtr<FJsonObject> O; if (!FFileHelper::LoadFileToString(T, *(FPaths::ProjectContentDir() / TEXT("Ds/Data") / Name)) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(T), O)) { UE_LOG(LogTemp, Warning, TEXT("Ds: no sound list %s"), Name); return nullptr; } return O;
}

static bool DsReadBook(FDsBook& B)
{
	const TSharedPtr<FJsonObject> O = DsSoundJson(TEXT("snd.json")), M = DsSoundJson(TEXT("snd_moves.json")), P = DsSoundJson(TEXT("snd_places.json")); if (!O || !M || !P) return false;
	const FString Root = FPaths::ProjectContentDir() / TEXT("Ds/snd2/"); TMap<FString, int32> Had; auto File = [&](const FString& N) { if (const int32* I = Had.Find(N)) return *I; return Had.Add(N, B.Files.Add(Root + N + TEXT(".wav"))); };

	TMap<FString, TSharedPtr<FJsonValue>> All = O->GetObjectField(TEXT("c"))->Values; FString PhT; TSharedPtr<FJsonObject> Ph;
	if (FFileHelper::LoadFileToString(PhT, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/snd_phase.json"))) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(PhT), Ph) && Ph)
	{
		const TSharedPtr<FJsonObject>* Pc = nullptr; if (Ph->TryGetObjectField(TEXT("c"), Pc)) for (const auto& E : (*Pc)->Values) if (!All.Contains(E.Key)) All.Add(E.Key, E.Value);
		const TArray<TSharedPtr<FJsonValue>>* On = nullptr; if (Ph->TryGetArrayField(TEXT("on"), On)) for (const auto& V : *On) { const TSharedPtr<FJsonObject>& R = V->AsObject(); FDsTurn T; T.Ev = R->GetStringField(TEXT("ev")).ToUpper(); T.To = R->GetStringField(TEXT("to")); T.Wait = (float)R->GetNumberField(TEXT("wait")); T.Fade = (float)R->GetNumberField(TEXT("fade")); for (const auto& F : R->GetArrayField(TEXT("from"))) T.From.Add(F->AsString()); B.Turns.Add(T); }
	}

	const TSharedPtr<FJsonObject> Wk = DsSoundJson(TEXT("snd_walk.json")); if (Wk) for (const auto& E : Wk->GetObjectField(TEXT("c"))->Values) if (!All.Contains(E.Key)) All.Add(E.Key, E.Value);
	for (const auto& E : All) { B.Find.Add(FString(E.Key), B.Cues.AddDefaulted()); }
	auto Id = [&B](const FString& N) { const int32* I = B.Find.Find(N); return I ? *I : -1; };
	for (const auto& E : All)
	{
		const TSharedPtr<FJsonObject>& J = E.Value->AsObject(); FDsCue& Q = B.Cues[Id(FString(E.Key))]; const TArray<TSharedPtr<FJsonValue>>* L; const TSharedPtr<FJsonObject>* X; double N = 0; FString S;
		if (J->TryGetArrayField(TEXT("f"), L)) for (const auto& V : *L) Q.F.Add(File(V->AsString()));
		if (J->TryGetArrayField(TEXT("v"), L)) { for (const auto& V : *L) Q.Vol.Add((float)V->AsNumber()); } else if (J->TryGetNumberField(TEXT("v"), N)) Q.Vol.Add((float)N); if (!Q.Vol.Num()) Q.Vol.Add(1);
		if (J->TryGetArrayField(TEXT("p"), L) && L->Num() > 1) { Q.P0 = (float)(*L)[0]->AsNumber(); Q.P1 = (float)(*L)[1]->AsNumber(); }
		if (J->TryGetArrayField(TEXT("e"), L) && L->Num() > 1) { Q.E0 = (float)(*L)[0]->AsNumber(); Q.E1 = (float)(*L)[1]->AsNumber(); }
		if (J->TryGetArrayField(TEXT("q"), L)) for (const auto& V : *L) Q.Wait.Add((float)V->AsNumber());
		if (J->TryGetNumberField(TEXT("n"), N)) Q.Near = (float)N * 100; if (J->TryGetNumberField(TEXT("r"), N)) Q.Far = (float)N * 100; if (J->TryGetNumberField(TEXT("d"), N)) Q.Db = (float)N; if (J->TryGetNumberField(TEXT("m"), N)) Q.Max = (int32)N; if (J->TryGetNumberField(TEXT("c"), N)) Q.Chance = (float)N; if (J->TryGetNumberField(TEXT("t"), N)) Q.Start = (float)N; if (J->TryGetNumberField(TEXT("k"), N)) Q.K = (float)N; if (J->TryGetNumberField(TEXT("x"), N)) Q.Slot = (int32)N;
		if (J->TryGetArrayField(TEXT("u"), L)) for (int32 I = 0; I + 1 < L->Num(); I += 2) Q.Rise.Add(FVector2f((*L)[I]->AsNumber(), (*L)[I + 1]->AsNumber()));
		Q.bLoop = J->HasField(TEXT("l")); if (J->TryGetStringField(TEXT("i"), S)) Q.Intro = File(S); if (J->TryGetStringField(TEXT("a"), S)) Q.Same = Id(S);
		if (J->TryGetArrayField(TEXT("w"), L)) for (const auto& V : *L) Q.With.Add(Id(V->AsString())); if (J->TryGetArrayField(TEXT("y"), L)) for (const auto& V : *L) Q.High.Add(Id(V->AsString()));
		if (J->TryGetObjectField(TEXT("s"), X)) for (const auto& V : (*X)->Values) Q.Floor.Add(FName(*FString(V.Key)), Id(V.Value->AsString())); if (J->TryGetObjectField(TEXT("g"), X)) for (const auto& V : (*X)->Values) Q.Size.Add(FName(*FString(V.Key)), Id(V.Value->AsString()));
		if (J->TryGetArrayField(TEXT("b"), L) && L->Num() > 1) { Q.By = FName(*(*L)[0]->AsString()); for (const auto& V : (*L)[1]->AsArray()) { const auto& A = V->AsArray(); FDsCase K; K.bElse = A[0]->IsNull() || A[1]->IsNull(); if (!K.bElse) { K.Lo = (float)A[0]->AsNumber(); K.Hi = (float)A[1]->AsNumber(); } if (!A[2]->IsNull()) K.To = Id(A[2]->AsString()); Q.Case.Add(K); } }
	}

	for (const auto& E : B.Find) { FString A, V; if (E.Key.Split(TEXT("@"), &A, &V) && V.Contains(TEXT("vo_"))) if (const int32* I = B.Find.Find(A)) B.Cues[*I].Voice.Add({ V, E.Value }); }
	const TSharedPtr<FJsonObject>* Al; if (O->TryGetObjectField(TEXT("alias"), Al)) for (const auto& E : (*Al)->Values) { const int32 I = Id(E.Value->AsString()); if (I >= 0) B.Find.Add(FString(E.Key), I); }
	const TArray<TSharedPtr<FJsonValue>>& Names = M->GetArrayField(TEXT("names")), &Bones = M->GetArrayField(TEXT("bones"));
	for (const auto& W : M->GetObjectField(TEXT("m"))->Values) { TMap<int32, TArray<FDsHeardAt>>& T = B.Moves.Add(FString(W.Key)); for (const auto& K : W.Value->AsObject()->Values) { TArray<FDsHeardAt>& R = T.Add(FCString::Atoi(*FString(K.Key))); const auto& A = K.Value->AsArray(); for (int32 I = 0; I + 2 < A.Num(); I += 3) { FDsHeardAt H; H.T = (float)A[I]->AsNumber(); const FString S = Names[(int32)A[I + 1]->AsNumber()]->AsString(); H.Held = S == TEXT("@weapon_equip") ? 1 : S == TEXT("@weapon_unequip") ? 2 : S == TEXT("@weapon_drop") ? 3 : 0; H.Cue = H.Held ? -1 : Id(S); H.Bone = FName(*Bones[(int32)A[I + 2]->AsNumber()]->AsString()); if (H.Held || H.Cue >= 0) R.Add(H); } } }
	{
		TArray<FString> Ls, W; FFileHelper::LoadFileToStringArray(Ls, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/pairs.txt"))); { TArray<FString> Cr; FFileHelper::LoadFileToStringArray(Cr, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/crow.txt"))); Ls.Append(Cr); } FString Was;
		for (const FString& L : Ls)
		{
			if (!L.StartsWith(TEXT("S "))) continue; L.ParseIntoArrayWS(W); if (W.Num() < 6) continue;
			TArray<FDsHeardAt>& R = B.Moves.FindOrAdd(W[1]).FindOrAdd(FCString::Atoi(*W[2])); const FString Now = W[1] + W[2]; if (Now != Was) { R.Reset(); Was = Now; }
			FDsHeardAt H; H.T = FCString::Atof(*W[3]); H.Held = W[4] == TEXT("@weapon_equip") ? 1 : W[4] == TEXT("@weapon_unequip") ? 2 : W[4] == TEXT("@weapon_drop") ? 3 : 0; H.Cue = H.Held ? -1 : Id(W[4]); if (!H.Held && H.Cue < 0) if (const int32* I = B.Find.Find(W[4])) H.Cue = *I; H.Bone = W[5] == TEXT("-") ? NAME_None : FName(*W[5]); if (H.Held || H.Cue >= 0) R.Add(H);
		}
	}
	for (const auto& W : P->Values) { FDsSpots& S = B.Places.Add(FString(W.Key)); for (int32 K = 0; K < 2; ++K) for (const auto& V : W.Value->AsObject()->GetArrayField(K ? TEXT("amb") : TEXT("bed"))) { const auto& A = V->AsArray(); auto At = [&A](int32 I) { return FVector(A[I]->AsNumber(), A[I + 1]->AsNumber(), A[I + 2]->AsNumber()); }; FDsSpot Q; Q.Cue = Id(A[0]->AsString()); if (Q.Cue < 0) continue; Q.At = At(1); if (K) { Q.R = (float)A[4]->AsNumber(); S.Spots.Add(Q); } else { Q.Half = At(4); for (int32 I = 0; I < 3; ++I) Q.Ax[I] = At(7 + 3 * I); S.Rooms.Add(Q); } }

		const TSharedPtr<FJsonObject>& Lv = W.Value->AsObject(); const TArray<TSharedPtr<FJsonValue>>* L = nullptr;
		if (Lv->TryGetArrayField(TEXT("box"), L) && L->Num() > 5) { auto At = [L](int32 I) { return FVector((*L)[I]->AsNumber(), (*L)[I + 1]->AsNumber(), (*L)[I + 2]->AsNumber()); }; S.BoxAt = At(0); S.BoxHalf = At(3); }
		if (Lv->TryGetArrayField(TEXT("on"), L)) for (const auto& V : *L) { const auto& A = V->AsArray(); if (A.Num() < 5) continue; FDsSpot Q; Q.Cue = Id(A[0]->AsString()); if (Q.Cue < 0) continue; Q.At = FVector(A[1]->AsNumber(), A[2]->AsNumber(), A[3]->AsNumber()); Q.On = A[4]->AsString().ToUpper(); if (Q.On.RemoveFromStart(TEXT("WHILE:"))) { Q.R = A.Num() > 5 ? (float)A[5]->AsNumber() : 3000.f; S.Spots.Add(Q); continue; } if (A.Num() > 7) Q.Half = FVector(A[5]->AsNumber(), A[6]->AsNumber(), A[7]->AsNumber()); if (Q.On == TEXT("BOX")) { Q.bBox = true; S.Spots.Add(Q); } else S.Called.Add(Q); } }
	if (Wk) for (const auto& W : Wk->Values)
	{
		const TArray<TSharedPtr<FJsonValue>>* L = nullptr; FDsSpots* S = B.Places.Find(FString(W.Key)); if (!S || !W.Value->TryGetArray(L)) continue;
		for (const auto& V : *L)
		{
			const auto& A = V->AsArray(); if (A.Num() < 19) continue; auto At = [](const TArray<TSharedPtr<FJsonValue>>& X, int32 I) { return FVector(X[I]->AsNumber(), X[I + 1]->AsNumber(), X[I + 2]->AsNumber()); };
			FDsWalk Q; Q.At = At(A, 0); Q.Half = At(A, 3); for (int32 I = 0; I < 3; ++I) Q.Ax[I] = At(A, 6 + 3 * I); Q.Again = (float)A[15]->AsNumber(); Q.bStop = A[16]->AsNumber() > 0;
			for (int32 K = 0; K < 2; ++K) for (const auto& R : A[17 + K]->AsArray()) { const auto& X = R->AsArray(); const int32 C = Id(X[0]->AsString()); if (C < 0) continue; (K ? Q.Out : Q.In).Add({ C, At(X, 1), (float)X[4]->AsNumber() });   S->Spots.RemoveAll([C, P = At(X, 1)](const FDsSpot& O) { return O.Cue == C && O.On.IsEmpty() && FVector::DistSquared(O.At, P) < 100; }); }
			S->Walks.Add(Q);
		}
	}
	B.Arrive = Id(TEXT("pl_warp_arrive"));

	if (const TSharedPtr<FJsonObject> X = DsSoundJson(TEXT("snd_mix.json")))
	{
		const TSharedPtr<FJsonObject>* G = nullptr;
		if (X->TryGetObjectField(TEXT("curves"), G)) for (const auto& E : (*G)->Values) { TArray<float>& C = B.Curves.Add(FString(E.Key)); for (const auto& V : E.Value->AsArray()) C.Add((float)V->AsNumber()); if (C.Num() != 25) B.Curves.Remove(FString(E.Key)); }
		if (X->TryGetObjectField(TEXT("slot"), G)) for (const auto& E : (*G)->Values) B.SlotCurve.Add(FCString::Atoi(*FString(E.Key)), E.Value->AsString());
		if (X->TryGetObjectField(TEXT("snap"), G)) for (const auto& E : (*G)->Values) { const auto& A = E.Value->AsArray(); if (A.Num() < 3) continue; FDsMixRow& R = B.Mix.Add(FString(E.Key)); R.In = (float)A[0]->AsNumber(); R.Out = (float)A[1]->AsNumber(); for (const auto& V : A[2]->AsObject()->Values) R.Db.Add({ FCString::Atoi(*FString(V.Key)), (float)V.Value->AsNumber() }); }
	}
	for (const auto& X : B.Find) { FDsCue& Q = B.Cues[X.Value]; if (Q.By != TEXT("armor_class") || !Q.F.Num() || !X.Key.StartsWith(TEXT("hit_"))) continue; Q.bOwn = true; for (const FDsCase& C : Q.Case) if (B.Cues.IsValidIndex(C.To)) for (int32 F : B.Cues[C.To].F) if (Q.F.Contains(F)) Q.bOwn = false; }
	return true;
}

  static std::atomic<int32> GDsBookState{ 0 };

static const FDsBook* DsBook()
{
	static FDsBook* B = nullptr; std::atomic<int32>& State = GDsBookState; const int32 S = State.load(std::memory_order_acquire); if (S == 2) return B; if (S) return nullptr;
	State = 1; UE::Tasks::Launch(UE_SOURCE_LOCATION, [] { FDsBook* N = new FDsBook(); const bool bOk = DsReadBook(*N); if (bOk) UE_LOG(LogTemp, Display, TEXT("Ds: %d sounds, %d waves"), N->Cues.Num(), N->Files.Num()); B = N; GDsBookState.store(bOk ? 2 : 3, std::memory_order_release); }, UE::Tasks::ETaskPriority::BackgroundNormal); return nullptr;
}

static const FString& DsCueName(int32 I) { static TMap<int32, FString> Back; if (!Back.Num()) if (const FDsBook* B = DsBook()) for (const auto& P : B->Find) Back.Add(P.Value, P.Key); static const FString No; const FString* F = Back.Find(I); return F ? *F : No; }
bool DsSound::Ready() { return DsBook() || GDsBookState.load() == 3; }
static int32 DsCueId(const FString& N) { const FDsBook* B = DsBook(); const int32* I = B ? B->Find.Find(N) : nullptr; return I ? *I : -1; }

struct FDsPcm
{
	enum { Reading, Ready, Long, Bad }; FString File; TArray<int16> S; int32 Ch = 1, Rate = 48000; std::atomic<int32> State{ Reading }; double Used = 0;
	void Read()
	{
		TUniquePtr<IFileHandle> H(FPlatformFileManager::Get().GetPlatformFile().OpenRead(*File)); uint8 D[44]; if (!H || !H->Read(D, 44)) { UE_LOG(LogTemp, Warning, TEXT("Ds: no sound %s"), *File); State = Bad; return; }
		Ch = D[22]; FMemory::Memcpy(&Rate, D + 24, 4); const int64 N = (H->Size() - 44) / (2 * FMath::Max(1, Ch)) * Ch; if (D[34] != 16 || Ch < 1 || Ch > 2 || Rate < 4000 || N < 1) { State = Bad; return; }
		if (N > 1500000) { State = Long; return; } S.SetNumUninitialized((int32)N); State.store(H->Read((uint8*)S.GetData(), N * 2) ? Ready : Bad, std::memory_order_release);
	}
};

struct FDsStream
{
	TArray<FString> Files; bool bLoop = false; TArray<int16> Ring; std::atomic<int64> Wr{ 0 }, Rd{ 0 }; std::atomic<bool> bBusy{ false }, bEnd{ false }; TUniquePtr<IFileHandle> H; int32 At = 0; int64 Left = 0;
	void Fill()
	{
		int64 Room = Ring.Num() - (Wr.load() - Rd.load());
		while (Room > 0 && !bEnd)
		{
			if (!H) { if (At >= Files.Num()) { if (!bLoop) { bEnd = true; break; } At = Files.Num() - 1; } H.Reset(FPlatformFileManager::Get().GetPlatformFile().OpenRead(*Files[At])); if (!H) { bEnd = true; break; } Left = (H->Size() - 44) / 4 * 2; if (Left <= 0 || !H->Seek(44)) { bEnd = true; break; } }
			const int64 W = Wr.load(), Pos = W % Ring.Num(), N = FMath::Min(FMath::Min(Room, Left), FMath::Min<int64>(Ring.Num() - Pos, 65536)); if (!H->Read((uint8*)&Ring[(int32)Pos], N * 2)) { bEnd = true; break; }
			Wr.store(W + N, std::memory_order_release); Left -= N; Room -= N; if (Left <= 0) { H.Reset(); ++At; }
		}
		if (bEnd) H.Reset(); bBusy = false;
	}
	int32 Take(int16* Out, int32 Num) { const int64 R = Rd.load(); const int32 N = (int32)FMath::Min<int64>(Num, Wr.load(std::memory_order_acquire) - R); for (int32 I = 0; I < N;) { const int32 P = (int32)((R + I) % Ring.Num()), K = FMath::Min(N - I, Ring.Num() - P); FMemory::Memcpy(Out + I, &Ring[P], K * 2); I += K; } Rd.store(R + N, std::memory_order_release); return N; }
};

struct FDsFeed
{
	TArray<TSharedPtr<FDsPcm, ESPMode::ThreadSafe>> Parts; TSharedPtr<FDsStream, ESPMode::ThreadSafe> Disk; bool bLoop = false; int32 At = 0, Pos = 0; std::atomic<bool> bDone{ false };
	int32 Take(int16* Out, int32 Num)
	{
		if (Disk) { const bool bEnd = Disk->bEnd; const int32 N = Disk->Take(Out, Num); if (!N && bEnd) bDone = true; return N; }
		int32 N = 0; while (N < Num) { if (At >= Parts.Num()) { if (!bLoop) { if (!N) bDone = true; break; } At = Parts.Num() - 1; } const TArray<int16>& S = Parts[At]->S; const int32 K = FMath::Min(Num - N, S.Num() - Pos); FMemory::Memcpy(Out + N, S.GetData() + Pos, K * 2); N += K; Pos += K; if (Pos >= S.Num()) { Pos = 0; ++At; } } return N;
	}
};

int32 UDsWave::OnGeneratePCMAudio(TArray<uint8>& Out, int32 Num)
{
	if (!Feed) return 0; const int32 Had = Out.Num(); Out.AddUninitialized(Num * 2); const int32 N = Feed->Take((int16*)(Out.GetData() + Had), Num); Out.SetNum(Had + N * 2, EAllowShrinking::No); return Out.Num() / 2;
}

struct FDsVoice
{
	int32 Id = 0, Cue = -1, Asked = -1, Slot = -1; FDsAsk A; float Vol = 1, V = 1, G = 1, P = 1, Wait = 0, Late = 0, Tail = 0; bool bLoop = false; enum { Waiting, Playing } Phase = Waiting;
	TSharedPtr<FDsPcm, ESPMode::ThreadSafe> Head, Body; TSharedPtr<FDsFeed, ESPMode::ThreadSafe> Feed; TWeakObjectPtr<UAudioComponent> C;
};

static const int32 DsMaxVoices = 28; static const int64 DsMaxWaves = 300 << 20;

UDsEar* UDsEar::Of(const UObject* O) { const UWorld* W = O && GEngine ? GEngine->GetWorldFromContextObject(O, EGetWorldErrorMode::ReturnNull) : nullptr; return W ? W->GetSubsystem<UDsEar>() : nullptr; }
TStatId UDsEar::GetStatId() const { RETURN_QUICK_DECLARE_CYCLE_STAT(UDsEar, STATGROUP_Tickables); }
void UDsEar::Deinitialize() { for (const auto& V : Voices) Hush(*V, 0); Voices.Reset(); Waves.Reset(); Super::Deinitialize(); }
FVector UDsEar::Head() const { const APlayerController* C = GetWorld()->GetFirstPlayerController(); FVector L = FVector::ZeroVector, F, R; if (C) C->GetAudioListenerPosition(L, F, R); return L; }
bool UDsEar::Alive(int32 Id) const { return Id && Voices.ContainsByPredicate([Id](const TSharedPtr<FDsVoice>& V) { return V->Id == Id; }); }

static TAutoConsoleVariable<int32> CVarDsSndCurve(TEXT("ds.SndCurve"), 1, TEXT("Original distance curves: 0 none, 1 places and speech, 2 all"));

static const float DsPast = 1.05f;
static const TArray<float>* DsCurveOf(int32 Slot) { const FDsBook* B = DsBook(); const FString* N = B ? B->SlotCurve.Find(Slot) : nullptr; return N ? B->Curves.Find(*N) : nullptr; }
static const TArray<float>* DsCurveFor(const FDsAsk& A, const FDsCue& Q) { const int32 M = CVarDsSndCurve.GetValueOnGameThread(); return M >= 2 || (M == 1 && A.Kind == EDsHeard::Place) ? DsCurveOf(Q.Slot) : nullptr; }

static float DsLeft(float D, float Near, float Far) { return Far <= 0 || D <= Near ? 1 : D >= Far ? 0 : FMath::Pow(10.f, -3 * (D - Near) / FMath::Max(1.f, Far - Near)); }
static float DsFar(const FDsAsk& A, const FDsCue& Q) { return Q.Far > 0 ? Q.Far : A.Far; }
static float DsLeftBy(const TArray<float>* C, float D, float Near, float Far)
{
	if (!C || Far <= 0) return DsLeft(D, Near, Far); if (D <= Near) return 1; const float X = (D - Near) / FMath::Max(1.f, Far - Near); if (X >= DsPast) return 0; if (X >= 1) return (*C)[24] * (DsPast - X) / (DsPast - 1);
	const float K = 24 * FMath::Sqrt(X); const int32 I = FMath::Clamp((int32)K, 0, 23); const float A = FMath::Square(I / 24.f), Z = FMath::Square((I + 1) / 24.f); return FMath::Lerp((*C)[I], (*C)[I + 1], FMath::Clamp((X - A) / (Z - A), 0.f, 1.f));
}
USoundAttenuation* DsSound::Falling(int32 Slot, float Near, float Far)
{
	const TArray<float>* C = DsCurveOf(Slot); if (!C || Far <= 0) return nullptr; const FString Key = FString::Printf(TEXT("%s %d %d"), *DsBook()->SlotCurve[Slot], (int32)Near, (int32)Far);
	static TMap<FString, TWeakObjectPtr<USoundAttenuation>> All; TWeakObjectPtr<USoundAttenuation>& P = All.FindOrAdd(Key); if (P.IsValid()) return P.Get();
	USoundAttenuation* N = NewObject<USoundAttenuation>(GetTransientPackage()); N->AddToRoot(); FSoundAttenuationSettings& S = N->Attenuation; S.bAttenuate = true; S.bSpatialize = true; S.AttenuationShape = EAttenuationShape::Sphere; S.AttenuationShapeExtents = FVector(Near); S.FalloffDistance = FMath::Max(1.f, (Far - Near) * DsPast);
	S.DistanceAlgorithm = EAttenuationDistanceModel::Custom; FRichCurve* R = S.CustomAttenuationCurve.GetRichCurve(); R->Reset(); for (int32 I = 0; I <= 24; ++I) R->SetKeyInterpMode(R->AddKey(FMath::Square(I / 24.f) / DsPast, (*C)[I]), RCIM_Linear); R->SetKeyInterpMode(R->AddKey(1, 0), RCIM_Linear); P = N; return N;
}

TSharedPtr<FDsPcm, ESPMode::ThreadSafe> UDsEar::Get(int32 File)
{
	TSharedPtr<FDsPcm, ESPMode::ThreadSafe>& P = Waves.FindOrAdd(File); if (!P) { P = MakeShared<FDsPcm, ESPMode::ThreadSafe>(); P->File = DsBook()->Files[File]; TSharedPtr<FDsPcm, ESPMode::ThreadSafe> K = P; UE::Tasks::Launch(UE_SOURCE_LOCATION, [K] { K->Read(); }, UE::Tasks::ETaskPriority::BackgroundHigh); }
	P->Used = FPlatformTime::Seconds(); return P;
}

void UDsEar::Forget()
{
	int64 Sum = 0; TArray<TPair<double, int32>> Old; for (const auto& W : Waves) if (W.Value->State == FDsPcm::Ready) { Sum += W.Value->S.Num() * 2; if (W.Value.IsUnique()) Old.Add({ W.Value->Used, W.Key }); }
	if (Sum <= DsMaxWaves) return; Old.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key < B.Key; });
	for (const auto& O : Old) { if (Sum <= DsMaxWaves * 8 / 10) break; Sum -= Waves[O.Value]->S.Num() * 2; Waves.Remove(O.Value); }
}

USoundAttenuation* UDsEar::Fall(float Near, float Far)
{
	TObjectPtr<USoundAttenuation>& P = Falls.FindOrAdd(((int64)Near << 32) | (int64)Far); if (P) return P;
	P = NewObject<USoundAttenuation>(this); FSoundAttenuationSettings& S = P->Attenuation; S.bAttenuate = true; S.bSpatialize = true; S.AttenuationShape = EAttenuationShape::Sphere; S.AttenuationShapeExtents = FVector(Near); S.FalloffDistance = FMath::Max(1.f, Far - Near); S.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound; S.dBAttenuationAtMax = -60; return P;
}

int32 UDsEar::Ask(const FDsAsk& A) { const FDsBook* B = DsBook(); if (!B || !B->Cues.IsValidIndex(A.Cue)) return 0; if (A.Cue == B->Arrive) Mute(TEXT("GUI_Notification_Death"), false);   const int32 Id = ++NextId; return Add(A.Cue, A, A.Vol, Id, 0) ? Id : 0; }

static float DsRise(const TArray<FVector2f>& U, float M)
{
	if (!U.Num() || M <= U[0].X) return U.Num() ? U[0].Y : 1; for (int32 I = 1; I < U.Num(); ++I) if (M <= U[I].X) return FMath::Lerp(U[I - 1].Y, U[I].Y, (M - U[I - 1].X) / FMath::Max(1e-4f, U[I].X - U[I - 1].X)); return U.Last().Y;
}

bool UDsEar::Add(int32 Cue, const FDsAsk& A, float Vol, int32 Id, int32 Depth)
{
	const FDsBook& B = *DsBook(); const FDsHear& H = A.Hear; if (!B.Cues.IsValidIndex(Cue) || Depth > 4) return false; const int32 Asked = Cue; TArray<int32> With; float Wait = 0;

	for (int32 I = 0; I < 8; ++I)
	{
		const FDsCue& Q = B.Cues[Cue]; if (Q.Chance < 1 && FMath::FRand() > Q.Chance) return false; With.Append(Q.With); int32 To = -1; bool bNone = false;
		if (Q.Case.Num())
		{
			const float X = Q.By == TEXT("footwear_class") ? H.Foot : Q.By == TEXT("armor_class") ? H.Armour : Q.By == TEXT("player_use_item") ? H.Item : Q.By == TEXT("arrow_class") ? 1 : 0;
			const FDsCase* K = Q.Case.FindByPredicate([X](const FDsCase& C) { return !C.bElse && X >= C.Lo && X <= C.Hi; }); if (!K) K = Q.Case.FindByPredicate([](const FDsCase& C) { return C.bElse; }); bNone = K && K->To < 0 && !(Q.F.Num() && Q.By == TEXT("character_type")); To = K ? K->To : -1; if (Q.bOwn) { bNone = false; if (To >= 0) With.Add(To); To = -1; }
		}
		else if (Q.Same >= 0) To = Q.Same;
		else if (Q.High.Num()) To = Q.High[FMath::Clamp(A.High, 0, Q.High.Num() - 1)];
		else if (Q.Size.Num()) { const int32* K = Q.Size.Find(H.Size.IsNone() ? FName(TEXT("sword")) : H.Size); To = K ? *K : -1; }
		else if (Q.Floor.Num())
		{
			const int32* K = H.Floor.IsNone() ? nullptr : Q.Floor.Find(H.Floor); static const TMap<FName, FName> Kin = { { TEXT("puddle"), TEXT("water") }, { TEXT("wood_thin"), TEXT("wood") }, { TEXT("metal_grate"), TEXT("metal") }, { TEXT("mud"), TEXT("dirt") }, { TEXT("gravel"), TEXT("dirt") }, { TEXT("sand"), TEXT("dirt") } };
			if (!K) if (const FName* N = Kin.Find(H.Floor)) K = Q.Floor.Find(*N); if (!K) K = Q.Floor.Find(TEXT("stone")); To = K ? *K : -1;
		}
		if (bNone) return false; if (To < 0 || To == Cue) break; Vol *= Q.K; Wait += Q.Start; Cue = To;
	}
	if (!H.Voice.IsEmpty()) for (const auto& V : B.Cues[Cue].Voice) if (V.Key.EndsWith(H.Voice)) { Cue = V.Value; break; }
	const FDsCue& Q = B.Cues[Cue]; bool bAny = false;
	if (Q.F.Num())
	{
		const FVector Ear = Head(); const float Far = DsFar(A, Q); auto Where = [](const FDsAsk& X) { const USceneComponent* S = X.On.Get(); return !S ? X.At : X.Bone.IsNone() ? S->GetComponentLocation() : S->GetSocketLocation(X.Bone); };
		const float Left = DsLeftBy(DsCurveFor(A, Q), FVector::Dist(Ear, Where(A)), Q.Near, Far); if (Q.Rise.Num()) Vol *= DsRise(Q.Rise, FVector::Dist(Ear, Where(A)) / 100); bool bOk = (Left > 0 && Vol > 0) || A.bAnyhow;

		if (bOk && Q.Max > 0) { int32 N = 0; for (const auto& V : Voices) N += V->Cue == Cue; if (N >= Q.Max) { const int32 I = Voices.IndexOfByPredicate([Cue](const TSharedPtr<FDsVoice>& V) { return V->Cue == Cue; }); if (A.Kind == EDsHeard::Place) bOk = false; else { Hush(*Voices[I], 0.05f); Voices.RemoveAt(I); } } }

		if (bOk && A.Kind != EDsHeard::Ui && A.Kind != EDsHeard::Music)
		{
			int32 N = 0, Low = -1; float Least = Vol * Q.Vol[0] * Left; for (int32 I = 0; I < Voices.Num(); ++I) { const FDsVoice& V = *Voices[I]; if (V.A.bRepeat && V.Wait > 0) continue; ++N; if (V.A.Kind == EDsHeard::Ui || V.A.Kind == EDsHeard::Music) continue; const FDsCue& C = B.Cues[V.Cue]; const float X = V.V * DsLeftBy(DsCurveFor(V.A, C), FVector::Dist(Ear, Where(V.A)), C.Near, DsFar(V.A, C)); if (X < Least) { Least = X; Low = I; } }
			if (N >= DsMaxVoices && !(A.bWalk && N < DsMaxVoices + 3)) { if (Low < 0) bOk = false; else { Hush(*Voices[Low], 0.05f); Voices.RemoveAt(Low); } }
		}
		if (bOk)
		{
			TSharedPtr<FDsVoice> V = MakeShared<FDsVoice>(); V->Id = Id; V->Cue = Cue; V->Asked = Asked; V->A = A; V->Slot = Q.Slot >= 0 ? Q.Slot : A.Kind == EDsHeard::Music ? 1 : -1; V->Vol = Vol * (Q.bLoop ? A.Loops : 1); V->bLoop = Q.bLoop || A.bForce; Begin(*V); V->Wait += Wait;
			if (A.Kind == EDsHeard::Place && A.bRepeat && Q.E1 > 0) V->Wait += FMath::FRandRange(0.f, FMath::Min(Q.E1, 12.f));
			Voices.Add(V); bAny = true;
		}
	}
	for (int32 W : With) { FDsAsk X = A; X.bForce = false; X.Cue = W; if (A.Kind == EDsHeard::Music) X.bRepeat = false;   bAny |= Add(W, X, A.Vol, Id, Depth + 1); } return bAny;
}

void UDsEar::Begin(FDsVoice& V)
{
	const FDsCue& Q = DsBook()->Cues[V.Cue]; int32& Last = LastTake.FindOrAdd(V.Cue, -1); int32 T = FMath::RandRange(0, Q.F.Num() - 1); if (T == Last && Q.F.Num() > 1) T = (T + 1) % Q.F.Num(); Last = T;
	V.Wait = Q.Start + (Q.Wait.IsValidIndex(T) ? Q.Wait[T] : 0); V.V = V.Vol * (Q.Vol.IsValidIndex(T) ? Q.Vol[T] : Q.Vol[0]) * FMath::Pow(10.f, FMath::FRandRange(-Q.Db, Q.Db) / 20); V.P = FMath::FRandRange(Q.P0, Q.P1);
	V.Head.Reset(); if (Q.Intro >= 0) V.Head = Get(Q.Intro); V.Body = Get(Q.F[T]); V.Feed.Reset(); V.C.Reset(); V.Late = V.Tail = 0; V.Phase = FDsVoice::Waiting;
}

bool UDsEar::Run(FDsVoice& V, float Dt)
{
	const FDsCue& Q = DsBook()->Cues[V.Cue];
	if (V.bLoop && V.A.Key >= 0 && (!V.A.Who.IsValid() || Ds::Real(V.A.Who->Chr, V.A.Who->Cur) != V.A.Key)) { Hush(V, 0.15f); return false; }
	if (V.Phase == FDsVoice::Waiting)
	{
		if (V.Wait > 0) { V.Wait -= Dt; if (V.Wait > 0) return true; }
		const int32 S0 = V.Head ? V.Head->State.load() : (int32)FDsPcm::Ready, S1 = V.Body->State; if (S0 == FDsPcm::Bad || S1 == FDsPcm::Bad) return false;
		if (S0 != FDsPcm::Reading && S1 != FDsPcm::Reading)
		{
			if (!V.Feed)
			{
				V.Feed = MakeShared<FDsFeed, ESPMode::ThreadSafe>(); V.Feed->bLoop = V.bLoop; if (V.Head) V.Feed->Parts.Add(V.Head); V.Feed->Parts.Add(V.Body);
				if (S0 == FDsPcm::Long || S1 == FDsPcm::Long) { TSharedPtr<FDsStream, ESPMode::ThreadSafe> D = MakeShared<FDsStream, ESPMode::ThreadSafe>(); for (const auto& P : V.Feed->Parts) D->Files.Add(P->File); D->bLoop = V.bLoop; D->Ring.SetNumUninitialized(V.Body->Rate * V.Body->Ch * 5); D->bBusy = true; V.Feed->Disk = D; UE::Tasks::Launch(UE_SOURCE_LOCATION, [D] { D->Fill(); }, UE::Tasks::ETaskPriority::BackgroundHigh); }
			}
			if (!V.Feed->Disk || !V.Feed->Disk->bBusy) return Sound(V);
		}
		V.Late += Dt; return V.bLoop || V.A.Kind != EDsHeard::Fx || V.Late < (V.A.Key < 0 || Q.Far > 100000 ? 2.f : 0.4f);
	}
	if (const TSharedPtr<FDsStream, ESPMode::ThreadSafe>& D = V.Feed->Disk) if (!D->bBusy && !D->bEnd && D->Wr.load() - D->Rd.load() < D->Ring.Num() * 2 / 3) { D->bBusy = true; TSharedPtr<FDsStream, ESPMode::ThreadSafe> K = D; UE::Tasks::Launch(UE_SOURCE_LOCATION, [K] { K->Fill(); }, UE::Tasks::ETaskPriority::BackgroundHigh); }
	UAudioComponent* C = V.C.Get(); bool bOver = !C || !C->IsPlaying(); if (!bOver && V.Feed->bDone) { V.Tail += Dt; if (V.Tail > 0.12f) { C->Stop(); bOver = true; } }
	if (!bOver) return true; if (!V.A.bRepeat || Q.E0 < 0 || V.bLoop) return false; Begin(V); V.Wait += FMath::FRandRange(Q.E0, Q.E1); return true;
}

bool UDsEar::Sound(FDsVoice& V)
{
	const FDsCue& Q = DsBook()->Cues[V.Cue]; const float Far = DsFar(V.A, Q); UWorld* W = GetWorld(); USceneComponent* On = V.A.On.Get(); if (!On && V.A.At.IsZero() && Far > 0 && V.A.Kind == EDsHeard::Fx) return false;
	UDsWave* S = NewObject<UDsWave>(this); S->Feed = V.Feed; S->SetSampleRate((uint32)V.Body->Rate); S->NumChannels = V.Body->Ch; S->Duration = INDEFINITELY_LOOPING_DURATION; S->SoundGroup = V.A.Kind == EDsHeard::Music ? SOUNDGROUP_Music : SOUNDGROUP_Effects; S->bLooping = false; S->VirtualizationMode = EVirtualizationMode::PlayWhenSilent;
	UAudioComponent* C = NewObject<UAudioComponent>(W->GetWorldSettings()); C->bAutoActivate = false; C->bAutoDestroy = true; C->bIsUISound = V.A.Kind == EDsHeard::Ui || V.A.Kind == EDsHeard::Music; C->bAllowSpatialization = Far > 0; if (Far > 0) { USoundAttenuation* L = DsCurveFor(V.A, Q) ? DsSound::Falling(Q.Slot, Q.Near, Far) : nullptr; C->AttenuationSettings = L ? L : Fall(Q.Near, Far); }
	C->SetSound(S); C->SetVolumeMultiplier(V.V * V.G); C->SetPitchMultiplier(V.P); C->RegisterComponentWithWorld(W); if (On) C->AttachToComponent(On, FAttachmentTransformRules::SnapToTargetNotIncludingScale, V.A.Bone); else C->SetWorldLocation(V.A.At);
	UDsReverb::Send(C, V.A.Kind == EDsHeard::Fx || V.A.Kind == EDsHeard::Place);
	if (V.A.In > 0) C->FadeIn(V.A.In); else C->Play(); static const bool bTell = FCString::Strifind(FCommandLine::Get(), TEXT("-Tour=")) != nullptr; if (bTell) { const FDsBook& K = *DsBook(); const FString* N = nullptr; for (const auto& X : K.Find) if (X.Value == V.Asked || X.Value == V.Cue) { N = &X.Key; break; } UE_LOG(LogTemp, Display, TEXT("Ds: HEAR %s vol %.2f at %.0f m kind %d"), N ? **N : TEXT("?"), V.V, FVector::Dist(Head(), C->GetComponentLocation()) / 100, (int32)V.A.Kind); } V.C = C; V.Phase = FDsVoice::Playing; return true;
}

void UDsEar::Hush(FDsVoice& V, float Fade) { if (UAudioComponent* C = V.C.Get()) { if (Fade > 0) C->FadeOut(Fade, 0); else C->Stop(); } V.C.Reset(); }
void UDsEar::Stop(int32 Id, float Fade) { if (Id) for (int32 I = Voices.Num() - 1; I >= 0; --I) if (Voices[I]->Id == Id) { Hush(*Voices[I], Fade); Voices.RemoveAt(I); } }

void UDsEar::Tick(float Dt)
{ TRACE_CPUPROFILER_EVENT_SCOPE(DsSoundTick);
	Super::Tick(Dt); for (int32 I = Voices.Num() - 1; I >= 0; --I) { const TSharedPtr<FDsVoice> V = Voices[I]; if (!Run(*V, Dt)) Voices.RemoveAt(I); } if ((Clean += Dt) > 2) { Clean = 0; Forget(); } Mixer(Dt);
}

void UDsEar::Mute(const FString& Mix, bool bOn) { if (bOn) Mixes.FindOrAdd(Mix).bOn = true; else if (FMix* M = Mixes.Find(Mix)) M->bOn = false; }
void UDsEar::Mute(const FString& Mix, UAudioComponent* While) { if (While) Mixes.FindOrAdd(Mix).While.Add(While); }

void UDsEar::Mixer(float Dt)
{
	const FDsBook* B = DsBook(); if (!B || !Mixes.Num()) return; float Db[64] = {};
	for (auto I = Mixes.CreateIterator(); I; ++I)
	{
		FMix& M = I.Value(); const FDsMixRow* R = B->Mix.Find(I.Key()); if (!R) { I.RemoveCurrent(); continue; }
		M.While.RemoveAll([](const TWeakObjectPtr<UAudioComponent>& C) { return !C.IsValid() || !C->IsPlaying(); }); const bool bOn = M.bOn || M.While.Num() > 0;
		M.W = FMath::Clamp(M.W + (bOn ? Dt / FMath::Max(0.01f, R->In) : -Dt / FMath::Max(0.01f, R->Out)), 0.f, 1.f); for (const auto& S : R->Db) if (S.Key >= 0 && S.Key < 64) Db[S.Key] += S.Value * M.W;
		if (!bOn && M.W <= 0) I.RemoveCurrent();
	}
	for (const TSharedPtr<FDsVoice>& V : Voices) { const float G = V->Slot >= 0 && V->Slot < 64 && Db[V->Slot] < 0 ? FMath::Pow(10.f, Db[V->Slot] / 20) : 1.f; if (FMath::IsNearlyEqual(G, V->G, 0.0005f)) continue; V->G = G; if (UAudioComponent* C = V->C.Get()) C->SetVolumeMultiplier(V->V * G); }
}

static FName DsFloor(const ADsFighter* F)
{
	const FString Level = Ds::MapName(F->GetWorld()); const FName Plain = Level == TEXT("Nexus") ? FName(TEXT("nexus")) : FName(TEXT("stone"));
	FHitResult H; FCollisionQueryParams Q(NAME_None, true, F); Q.bReturnFaceIndex = true; Q.bReturnPhysicalMaterial = true; const FVector A = F->GetActorLocation(); if (!ADsField::Feet(F->GetWorld(), H, A, A - FVector(0, 0, F->GetSimpleCollisionHalfHeight() + 60), Q)) return Plain;
	static const TPair<const TCHAR*, const TCHAR*> Words[] = { { TEXT("grate"), TEXT("metal_grate") }, { TEXT("blood_swamp"), TEXT("puddle") }, { TEXT("swamp"), TEXT("mud") }, { TEXT("water_glowy"), TEXT("puddle") }, { TEXT("trash_pile"), TEXT("dirt") }, { TEXT("cobblestone_muddy"), TEXT("mud") }, { TEXT("carpet"), TEXT("carpet") }, { TEXT("puddle"), TEXT("puddle") }, { TEXT("_water"), TEXT("puddle") }, { TEXT("cathedralwater"), TEXT("puddle") }, { TEXT("room_blood"), TEXT("puddle") }, { TEXT("plank"), TEXT("wood") }, { TEXT("wood"), TEXT("wood") }, { TEXT("beam"), TEXT("wood") }, { TEXT("stone"), TEXT("stone") }, { TEXT("brick"), TEXT("stone") }, { TEXT("rock"), TEXT("stone") }, { TEXT("cobble"), TEXT("stone") }, { TEXT("tile"), TEXT("tile") }, { TEXT("gravel"), TEXT("gravel") }, { TEXT("rubble"), TEXT("gravel") }, { TEXT("debris"), TEXT("gravel") }, { TEXT("metal"), TEXT("metal") }, { TEXT("iron"), TEXT("metal") }, { TEXT("grass"), TEXT("grass") }, { TEXT("water"), TEXT("water") }, { TEXT("mud"), TEXT("mud") }, { TEXT("sand"), TEXT("sand") }, { TEXT("dirt"), TEXT("dirt") }, { TEXT("ground"), TEXT("dirt") }, { TEXT("soil"), TEXT("dirt") } };
	FString N[3]; if (const UPhysicalMaterial* P = H.PhysMaterial.Get()) N[0] = P->GetName(); if (UPrimitiveComponent* C = H.GetComponent()) { int32 Part = 0; if (const UMaterialInterface* M = H.FaceIndex >= 0 ? C->GetMaterialFromCollisionFaceIndex(H.FaceIndex, Part) : C->GetMaterial(0)) N[1] = M->GetName(); if (const UStaticMeshComponent* S = Cast<UStaticMeshComponent>(C)) if (S->GetStaticMesh()) N[2] = S->GetStaticMesh()->GetName(); }
	for (const FString& S : N) for (const auto& W : Words) if (S.Contains(W.Key)) { const FName R(W.Value); return R == TEXT("stone") ? Plain : R; } return Plain;
}

static bool DsWooden(const FDsWep& W) { return W.Img.Contains(TEXT("wood")) || W.Img.Contains(TEXT("leather")) || W.Img.Contains(TEXT("slaves")); }

static const TCHAR* DsWepWord(const FDsWep& W)
{
	switch (W.Mot) { case 20: return TEXT("dagger"); case 23: return TEXT("straight_sword"); case 25: return TEXT("sword_large"); case 26: return TEXT("sword_very_large"); case 27: return TEXT("thrusting_sword"); case 28: return TEXT("sword_curved"); case 29: return TEXT("katana"); case 30: return TEXT("axe"); case 32: return TEXT("axe_large"); case 33: return W.Img.Contains(TEXT("club")) ? TEXT("club") : TEXT("hammer"); case 35: return W.Img.Contains(TEXT("club")) ? TEXT("great_club") : TEXT("hammer_large"); case 36: case 38: return TEXT("pole"); case 41: return W.bMiracle ? TEXT("talisman") : W.Img.Contains(TEXT("silver")) ? TEXT("catalyst_metal") : TEXT("catalyst_wooden"); case 42: return TEXT("fist"); case 44: return TEXT("bow"); case 46: return TEXT("crossbow"); case 47: case 48: return DsWooden(W) ? TEXT("shield_wood") : TEXT("shield_metal"); } return TEXT("general");
}
static const TCHAR* DsDropWord(const FDsWep& W)
{
	switch (W.Mot) { case 20: case 42: return TEXT("dagger"); case 26: return TEXT("very_large_sword"); case 30: case 32: return TEXT("axe"); case 33: case 35: return TEXT("hammer_large"); case 36: case 38: return TEXT("pole_arm"); case 41: return W.bMiracle ? TEXT("talisman") : TEXT("catalyst_wood"); case 44: case 46: return TEXT("crossbow"); case 47: return DsWooden(W) ? TEXT("shield_wood_large") : TEXT("shield_metal_large"); case 48: return DsWooden(W) ? TEXT("shield_wood_small") : TEXT("shield_metal_small"); } return TEXT("straight_sword");
}

static const FDsWep* DsHeld(const ADsFighter* F, int32 Key) { const ADsPlayer* P = Cast<ADsPlayer>(F); if (!P) return nullptr; const int32 N = Key % 10000; const FDsWep* L = P->Left(); const FDsWep* R = P->Right(); return N >= 5000 && N < 5300 && L ? L : R ? R : L; }

FDsHear DsSound::Of(const ADsFighter* F)
{
	FDsHear H; if (!F) return H; H.Floor = DsFloor(F);
	if (const ADsPlayer* P = Cast<ADsPlayer>(F))
	{
		static const TCHAR* Say[6] = { TEXT(""), TEXT("vo_avt04"), TEXT("vo_avt09"), TEXT("vo_avt12"), TEXT("vo_avt18"), TEXT("vo_avt19") }; const FDsSave& S = Ds::Save; H.Voice = Say[FMath::Clamp(S.Voice, 0, 5)];
		const FDsArm* Legs = Ds::Arm.Find(S.Arm[3]); H.Foot = Legs && Legs->Wt > 0 ? 0 : 2; H.Item = (float)P->InHand();

		if (const FDsArm* B = Ds::Arm.Find(S.Arm[1])) { const FString& I = B->Img; H.Armour = I.Contains(TEXT("chainmail")) || I.Contains(TEXT("scalemail")) ? 5 : I.Contains(TEXT("leather")) ? 3 : I.Contains(TEXT("ancientking")) ? 2 : I.Contains(TEXT("plate")) || I.Contains(TEXT("fluted")) || I.Contains(TEXT("silver")) || I.Contains(TEXT("gloom")) || I.Contains(TEXT("brushwood")) ? (B->Wt >= 11 ? 2 : 1) : 4; } else H.Armour = 4;
	}
	else if (F->Chr != TEXT("knight")) { const int32 K = F->GetUniqueID() % (F->Chr == TEXT("c2020") ? 2 : 4); if (K) H.Voice = FString::Printf(TEXT("_vo_%02d"), K + 1); }
	return H;
}

static FName DsSwing(const ADsFighter* F, int32 Key)
{
	int32 M = 23; if (const FDsWep* W = DsHeld(F, Key)) M = W->Mot; return M == 20 || M == 41 || M == 42 || M == 48 ? FName(TEXT("small")) : M == 25 || M == 26 || M == 32 || M == 35 || M == 38 || M == 47 ? FName(TEXT("large")) : M == 30 || M == 33 || M == 36 ? FName(TEXT("medium")) : FName(TEXT("sword"));
}

static void DsStepOf(ADsFighter* F, double T0, double T1, double Len, bool bLoop, int32 Key)
{
	if (!F || T0 == T1 || Key < 0) return; const FDsBook* B = DsBook(); UDsEar* E = B ? UDsEar::Of(F) : nullptr; if (!E) return;
	const auto* M = B->Moves.Find(F->Chr); const TArray<FDsHeardAt>* L = M ? M->Find(Key) : nullptr; if (!L || FVector::DistSquared(E->Head(), F->GetActorLocation()) > FMath::Square(10000.f)) return;
	FDsHear H; bool bHear = false; USkeletalMeshComponent* Skin = F->GetMesh();
	auto Span = [&](double A, double Z, bool bEnd)
	{
		for (const FDsHeardAt& X : *L)
		{
			if (X.T < A || (bEnd ? X.T > Z + 0.05 : X.T >= Z)) continue; int32 C = X.Cue;
			if (X.Held) { const FDsWep* W = DsHeld(F, Key); if (!W) continue; C = X.Held == 3 ? DsCueId(FString(TEXT("wpn_drop_")) + DsDropWord(*W)) : DsCueId(FString::Printf(TEXT("wpn_%s_%s"), DsWepWord(*W), X.Held == 1 ? TEXT("equip") : TEXT("unequip"))); if (C < 0) C = DsCueId(X.Held == 2 ? TEXT("wpn_general_unequip") : TEXT("wpn_general_equip")); }
			if (!bHear) { bHear = true; H = DsSound::Of(F); H.Size = DsSwing(F, Key); }
			ADsField::Step(F, DsCueName(C), X.Bone); FDsAsk Q; Q.Cue = C; Q.Hear = H; Q.On = Skin; if (!X.Bone.IsNone() && Skin->DoesSocketExist(X.Bone)) Q.Bone = X.Bone; Q.Who = F; Q.Key = Key; E->Ask(Q);
		}
	};
	if (T1 < T0) { if (bLoop) Span(T0, Len, true); Span(0, T1, false); } else Span(T0, T1, !bLoop && T1 >= Len - 1e-4);
}

void DsSound::Step(ADsFighter* F, double T0, double T1, int32 Key, int32 Held)
{
	if (!F) return; int32 Row = Key;

	if (Held >= 0 && Held != Key) if (const FDsBook* B = DsBook()) if (const auto* M = B->Moves.Find(F->Chr)) if (M->Contains(Held)) Row = Held;
	DsStepOf(F, T0, T1, F->CurLen(), F->bLoopCur, Row); DsRumble::Move(F, Key, T0, T1, F->CurLen(), F->bLoopCur);

	if ((Key == 253020 || Key == 254020) && F->IsPlayerControlled() && T0 <= 0.0 + 1e-3 && T1 > T0) DsSound::Event(F, TEXT("Audio_stormbringer_attack"));
}

void DsSound::Clip(USkeletalMeshComponent* Body, const FString& Chr, int32 Key, double T0, double T1)
{
	DsRumble::Clip(Body, Chr, Key, T0, T1);
	const FDsBook* B = DsBook(); UDsEar* E = B && Body ? UDsEar::Of(Body) : nullptr; const auto* M = E ? B->Moves.Find(Chr) : nullptr; const TArray<FDsHeardAt>* L = M ? M->Find(Key) : nullptr; if (!L || T0 == T1) return;
	for (const FDsHeardAt& X : *L)
	{
		if (T1 > T0 ? X.T < T0 || X.T >= T1 : X.T < T0 && X.T >= T1) continue; if (X.Held) continue;
		FDsAsk Q; Q.Cue = X.Cue; Q.On = Body; Q.Kind = EDsHeard::Place; if (!X.Bone.IsNone() && Body->DoesSocketExist(X.Bone)) Q.Bone = X.Bone; E->Ask(Q);
	}
}

int32 DsSound::Cue(const UObject* O, const FString& Name, const FVector& At, USceneComponent* On, float Vol, FName Bone, const FDsHear* Hear, bool bAnyhow)
{
	UDsEar* E = UDsEar::Of(O); if (!E) return 0; FDsAsk A; A.Cue = DsCueId(Name); if (A.Cue < 0) { if (DsBook()) UE_LOG(LogTemp, Warning, TEXT("Ds: no sound called %s"), *Name); return 0; }
	A.At = At; A.On = On; A.Bone = Bone; A.Vol = Vol; A.bAnyhow = bAnyhow; if (Hear) A.Hear = *Hear; return E->Ask(A);
}
void DsSound::Stop(const UObject* O, int32 Id, float Fade) { if (UDsEar* E = UDsEar::Of(O)) E->Stop(Id, Fade); }
bool DsSound::Has(const FString& Name) { return DsCueId(Name) >= 0; }
bool DsSound::Alive(const UObject* O, int32 Id) { const UDsEar* E = UDsEar::Of(O); return E && E->Alive(Id); }
int32 DsSound::Ui(const UObject* O, const FString& Name, float Vol, float Loops) { UDsEar* E = UDsEar::Of(O); if (!E) return 0; FDsAsk A; A.Vol = Vol; A.Loops = Loops; A.Cue = DsCueId(Name); if (A.Cue < 0 && DsBook()) UE_LOG(LogTemp, Warning, TEXT("Ds: no sound called %s"), *Name); if (const FDsBook* B = DsBook(); B && Vol < 0) { A.Vol = 1; if (B->Cues.IsValidIndex(A.Cue) && B->Cues[A.Cue].Vol.Num() && B->Cues[A.Cue].Vol[0] > 0.01f) A.Vol = 1 / B->Cues[A.Cue].Vol[0]; } A.Kind = EDsHeard::Ui; A.At = E->Head(); return E->Ask(A); }

void DsSound::Music(const UObject* O, const FString& Name)
{
	UDsEar* E = UDsEar::Of(O); if (!E) return; FString N = Name.ToLower() + TEXT("_theme"); if (DsCueId(N) < 0) N = Name;

	if (N == TEXT("M09") || N == TEXT("M10")) N = TEXT("mus_Nexus"); if (E->Song == N && E->Alive(E->SongId)) return;
	const int32 C = DsCueId(N); if (C < 0) { if (DsBook()) UE_LOG(LogTemp, Warning, TEXT("Ds: no music called %s"), *Name); return; }
	E->Stop(E->SongId, 1.5f); FDsAsk A; A.Cue = C; A.Kind = EDsHeard::Music; A.bRepeat = true;

	if (N == TEXT("m08_character_making")) A.Vol *= 0.3981f / 0.1259f;
	E->Song = N; E->SongId = E->Ask(A); UE_LOG(LogTemp, Display, TEXT("Ds: plays %s"), *N);
}

void DsSound::StopMusic(const UObject* O, float Fade, bool bOutro)
{
	UDsEar* E = UDsEar::Of(O); if (!E || E->Song.IsEmpty()) return; E->Stop(E->SongId, Fade); E->SongId = 0;
	if (bOutro)
	{
		FDsAsk A; A.Cue = E->Song.EndsWith(TEXT("_theme")) ? DsCueId(E->Song.Replace(TEXT("_theme"), TEXT("_outro"))) : -1; A.Kind = EDsHeard::Music;

		if (A.Cue < 0 && E->Song.Len() > 4 && E->Song[0] == TEXT('m') && FChar::IsDigit(E->Song[1]) && FChar::IsDigit(E->Song[2]) && E->Song[3] == TEXT('_')) A.Cue = DsCueId(E->Song.Left(3) + TEXT("_outro"));
		if (A.Cue >= 0) E->Ask(A);
	}
	E->Song.Reset(); E->Turning.Reset();
}

static TSet<FString> GDsWhile;
void DsSound::Event(const UObject* O, const FString& Name)
{
	const FDsBook* B = DsBook(); UDsEar* E = UDsEar::Of(O); if (!B || !E) return; const FString U = Name.ToUpper(); { FString X = U; if (X.RemoveFromEnd(TEXT("_START"))) GDsWhile.Add(X); else if (X.RemoveFromEnd(TEXT("_END"))) GDsWhile.Remove(X); }

	if (const FDsSpots* L = B->Places.Find(Ds::MapName(E->GetWorld()))) for (const FDsSpot& S : L->Called)
	{
		if (S.On != U) continue; const FVector D = (E->Head() - S.At).GetAbs(); if (!S.Half.IsZero() && (D.X > S.Half.X || D.Y > S.Half.Y || D.Z > S.Half.Z)) continue;
		FDsAsk A; A.Cue = S.Cue; A.At = S.At; A.Kind = EDsHeard::Place; E->Ask(A);
	}
	auto Fits = [](const FDsTurn& R, const FString& Song) { for (const FString& F : R.From) if (F == Song || (F == TEXT("-") && (Song.IsEmpty() || !Song.StartsWith(R.To.Left(3))))) return true; return false; };
	for (int32 I = 0; I < B->Turns.Num(); ++I)
	{
		const FDsTurn& R = B->Turns[I]; if (R.Ev != U || !Fits(R, E->Song) || E->Turning.Contains(I)) continue; E->Turning.Add(I);
		TWeakObjectPtr<UDsEar> We = E; auto Go = [We, I, Fits]()
		{
			UDsEar* E = We.Get(); const FDsBook* B = DsBook(); if (!E || !B || !B->Turns.IsValidIndex(I)) return; E->Turning.Remove(I); const FDsTurn& R = B->Turns[I]; if (!Fits(R, E->Song)) return; const int32 C = DsCueId(R.To); if (C < 0) return;
			E->Stop(E->SongId, R.Fade); FDsAsk A; A.Cue = C; A.Kind = EDsHeard::Music; A.bRepeat = true; E->Song = R.To; E->SongId = E->Ask(A); UE_LOG(LogTemp, Display, TEXT("Ds: music goes on to %s (%s)"), *R.To, *R.Ev);
		};
		UWorld* W = E->GetWorld(); if (R.Wait <= 0 || !W) Go(); else { FTimerHandle H; W->GetTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(E, Go), R.Wait, false); }
	}
}

ADsAmbience::ADsAmbience() { PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.bTickEvenWhenPaused = true; PrimaryActorTick.TickGroup = TG_PostUpdateWork; RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); }
void ADsAmbience::BeginPlay() { Super::BeginPlay(); GDsWhile.Reset(); DsBook(); Map = Ds::MapName(GetWorld()); OnHurt = ADsFighter::Hurting().AddUObject(this, &ADsAmbience::Struck); }
void ADsAmbience::EndPlay(const EEndPlayReason::Type R) { ADsFighter::Hurting().Remove(OnHurt); Super::EndPlay(R); }

void ADsAmbience::Tick(float Dt)
{
	Super::Tick(Dt); UDsEar* E = UDsEar::Of(this); if (!E || !DsBook()) return; const bool bPause = UGameplayStatics::IsGamePaused(this); if (!bPause) Age += Dt; Menu(); if (bPause) return;
	if ((Near -= Dt) <= 0) { Near = 0.25f; Places(E); } People(E); Walk(E, Dt);
	if ((Look -= Dt) <= 0) { Look = 1; for (TActorIterator<ADsObj> I(GetWorld()); I; ++I) if (!Objs.Contains(*I)) Objs.Add(*I).Cur = -1; for (TActorIterator<ADsFog> I(GetWorld()); I; ++I) if (!Fogs.Contains(*I)) Fogs.Add(*I, { I->T, I->bGone }); for (auto I = Fighters.CreateIterator(); I; ++I) if (!I.Key().IsValid()) I.RemoveCurrent(); }
	Things(); if (const ADsPlayer* Me = Cast<ADsPlayer>(UGameplayStatics::GetPlayerPawn(this, 0)); !bNamed && Me && Me->Here > 3) { bNamed = true; DsSound::Ui(this, TEXT("sys_LevelName")); }
	if (Map == TEXT("Nexus") && E->Song.IsEmpty() && DeadFor <= 0) DsSound::Music(this, TEXT("mus_Nexus"));
}

void ADsAmbience::Walk(UDsEar* E, float Dt)
{
	const FDsBook& B = *DsBook(); const FDsSpots* L = B.Places.Find(Map); const ACharacter* Me = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0)); if (!L || !L->Walks.Num() || !Me) return;
	if (Visit != E->Visits) { Visit = E->Visits; Walks.Reset(); }
	const FVector P = Me->GetActorLocation(); const float R = Me->GetCapsuleComponent()->GetScaledCapsuleRadius(), H = FMath::Max(0.f, Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - R);
	auto Play = [&](const FDsWalk::FOne& O, bool bStop) { FDsAsk A; A.Cue = O.Cue; A.At = O.At; A.Kind = EDsHeard::Place; A.bRepeat = bStop; A.bAnyhow = bStop; A.bWalk = !bStop; const int32 Id = E->Ask(A); static const bool bTell = FCString::Strifind(FCommandLine::Get(), TEXT("-Tour=")) != nullptr; if (bTell && !Id) UE_LOG(LogTemp, Display, TEXT("Ds: WALK sound %d at %.0f m not taken"), O.Cue, FVector::Dist(E->Head(), O.At) / 100); return Id; };
	for (int32 I = 0; I < L->Walks.Num(); ++I)
	{
		const FDsWalk& W = L->Walks[I]; const FVector D = P - W.At; bool bIn;
		if (W.Half.Y > 0) { bIn = true; for (int32 K = 0; bIn && K < 3; ++K) bIn = FMath::Abs(D | W.Ax[K]) <= W.Half[K] + R + H * FMath::Abs(W.Ax[K].Z); }
		else bIn = FVector(D.X, D.Y, FMath::Max(0., FMath::Abs(D.Z) - H)).SizeSquared() <= FMath::Square(W.Half.X + R);
		FWalk* S = Walks.Find(I); if (!S) { if (!bIn) continue; S = &Walks.Add(I); }
		if (S->Shut > 0) { S->Shut -= Dt; if (S->Shut > 0) bIn = false; }
		if (bIn != S->bIn)
		{
			S->bIn = bIn; if (bIn) { for (int32 K = 0; K < W.In.Num(); ++K) S->Due.Add({ K, W.In[K].Wait }); static const bool bTell = FCString::Strifind(FCommandLine::Get(), TEXT("-Tour=")) != nullptr; if (bTell) UE_LOG(LogTemp, Display, TEXT("Ds: WALK into volume %d (%s), %d sounds"), I, *W.At.ToCompactString(), W.In.Num()); }
			else { if (W.bStop) { for (int32 Id : S->Ids) E->Stop(Id, 0.5f); S->Ids.Reset(); S->Due.Reset(); } for (const FDsWalk::FOne& O : W.Out) Play(O, false); if (W.Again > 0) S->Shut = W.Again; }
		}
		for (int32 K = S->Due.Num() - 1; K >= 0; --K) if ((S->Due[K].Value -= Dt) <= 0) { const int32 N = S->Due[K].Key; S->Due.RemoveAt(K); if (const int32 Id = Play(W.In[N], W.bStop)) if (W.bStop) S->Ids.Add(Id); }
	}
}

void ADsAmbience::Places(UDsEar* E)
{
	const FDsBook& B = *DsBook(); const FDsSpots* L = B.Places.Find(Map); if (!L) return; const FVector Ear = E->Head(); TMap<int32, int32> In;
	for (const FDsSpot& S : L->Rooms)
	{
		const FVector D = Ear - S.At; const double X = D | S.Ax[0], Y = D | S.Ax[1], Z = D | S.Ax[2]; if (FMath::Abs(X) > S.Half.X || FMath::Abs(Y) > S.Half.Y || FMath::Abs(Z) > S.Half.Z || In.Contains(S.Cue)) continue;
		const int32 N = B.Cues[S.Cue].High.Num(); int32 H = 0; if (N) { const int32 Up = FMath::Abs(S.Ax[0].Z) > 0.7 ? 0 : FMath::Abs(S.Ax[1].Z) > 0.7 ? 1 : 2; H = FMath::Clamp((int32)((D.Z / FMath::Max(1., S.Half[Up]) + 1) / 2 * N), 0, N - 1); } if (In.Num() < 8) In.Add(S.Cue, H);
	}
	for (auto I = Rooms.CreateIterator(); I; ++I) { const int32* H = In.Find(I.Key()); if (!H || *H != I.Value().High || !E->Alive(I.Value().Id)) { E->Stop(I.Value().Id, 1.5f); I.RemoveCurrent(); } }
	for (const auto& I : In) if (!Rooms.Contains(I.Key)) { FDsAsk A; A.Cue = I.Key; A.High = I.Value; A.Kind = EDsHeard::Place; A.In = 1.5f; A.bRepeat = true; const FDsCue& Q = B.Cues[I.Key]; A.bForce = !Q.bLoop && Q.E0 < 0; if (const int32 Id = E->Ask(A)) Rooms.Add(I.Key, { Id, I.Value }); }
	const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0); const FVector Mb = Me ? (Me->GetActorLocation() - L->BoxAt).GetAbs() : FVector::ZeroVector; const bool bBox = Me && Mb.X <= L->BoxHalf.X && Mb.Y <= L->BoxHalf.Y && Mb.Z <= L->BoxHalf.Z;
	TArray<TPair<float, int32>> Best; for (int32 I = 0; I < L->Spots.Num(); ++I) { const FDsSpot& S = L->Spots[I]; if ((S.bBox && !bBox) || (!S.On.IsEmpty() && !S.bBox && !GDsWhile.Contains(S.On))) continue; const FDsCue& Q = B.Cues[S.Cue]; const double Far = Q.Far > 0 ? Q.Far : S.R, D2 = FVector::DistSquared(Ear, S.At); if (D2 < Far * Far) Best.Add({ Q.Vol[0] * DsLeftBy(CVarDsSndCurve.GetValueOnGameThread() > 0 ? DsCurveOf(Q.Slot) : nullptr, (float)FMath::Sqrt(D2), Q.Near, (float)Far) * (Spots.Contains(I) ? 1.5f : 1.f), I }); }
	Best.Sort([](const TPair<float, int32>& X, const TPair<float, int32>& Y) { return X.Key > Y.Key; }); TSet<int32> Want; TMap<int32, int32> Same; for (const auto& P : Best) { if (Want.Num() >= 14 - FMath::Min(6, Rooms.Num())) break; int32& N = Same.FindOrAdd(L->Spots[P.Value].Cue); if (N < 3) { ++N; Want.Add(P.Value); } }
	for (auto I = Spots.CreateIterator(); I; ++I) if (!Want.Contains(I.Key()) || !E->Alive(I.Value().Id)) { E->Stop(I.Value().Id, 0.7f); I.RemoveCurrent(); }
	for (int32 I : Want) if (!Spots.Contains(I)) { const FDsSpot& S = L->Spots[I]; const FDsCue& Q = B.Cues[S.Cue]; FDsAsk A; A.Cue = S.Cue; A.At = S.At; A.Far = S.R; A.Kind = EDsHeard::Place; A.In = 0.5f; A.bRepeat = true; A.bForce = !Q.bLoop && Q.E0 < 0; if (const int32 Id = E->Ask(A)) Spots.Add(I, { Id, 0 }); }
}

void ADsAmbience::Menu()
{
	const UDsMenu* M = UDsMenu::Art.Get(); if (!M) return; const FDsSave& S = Ds::Save;

	if (M->bOpen) { if (!MenuId && DsSound::Has(TEXT("sys_startmenu_amb_lp"))) MenuId = DsSound::Ui(this, TEXT("sys_startmenu_amb_lp"), 1, DsSound::MenuAir); } else if (MenuId) { DsSound::Stop(this, MenuId, 0.5f); MenuId = 0; } FMenuSeen N; N.bKnown = true; N.bOpen = M->bOpen; N.bInfo = M->bInfo; N.Tab = (int32)M->Tab; N.Page = M->Page * 8 + M->TendPage; N.Pick = M->Pick;
	N.Spot = (((((M->Slot * 31) + M->PickSel) * 31 + M->Cat) * 31 + M->Sel) * 31 + M->SetCat) * 31 + M->SetSel; for (int32 V : { S.R[0], S.R[1], S.L[0], S.L[1], S.Arm[0], S.Arm[1], S.Arm[2], S.Arm[3], S.Ring[0], S.Ring[1], S.Spell }) N.Worn = HashCombine(N.Worn, GetTypeHash(V)); for (int32 V : S.Belt) N.Worn = HashCombine(N.Worn, GetTypeHash(V));
	if (Was.bKnown) { const TCHAR* T = nullptr; if (N.bOpen != Was.bOpen) T = N.bOpen ? TEXT("sys_open") : TEXT("sys_close"); else if (!N.bOpen) {} else if (N.Worn != Was.Worn) T = TEXT("sys_equip"); else if (N.Tab != Was.Tab) T = TEXT("sys_tab"); else if (N.Page != Was.Page) T = TEXT("sys_page"); else if (N.Pick != Was.Pick) T = N.Pick >= 0 ? TEXT("sys_decide") : TEXT("sys_cancel"); else if (N.bInfo != Was.bInfo) T = TEXT("sys_info"); else if (N.Spot != Was.Spot) T = TEXT("sys_cursor"); if (T) DsSound::Ui(this, T); } Was = N;
}

void ADsAmbience::People(UDsEar* E)
{
	if (const ADsPlayer* P = Cast<ADsPlayer>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		float F = 0; for (const ADsPlayer::FFind& X : P->Finds) F = FMath::Max(F, X.For); if (F > FindFor + 0.01f) DsSound::Ui(this, TEXT("sys_itemget")); FindFor = F;
		BigFor = P->BigFor;
		if (P->DeadFor > 0 && DeadFor <= 0) { DsSound::StopMusic(this, 2.5f); DsSound::Ui(this, TEXT("pl_local_death_particle")); } if (P->DeadFor > 0 && P->DeadFor >= P->DeadMark && DeadFor < P->DeadMark) { DsSound::Ui(this, TEXT("sys_youdied")); E->Mute(TEXT("GUI_Notification_Death"), true);   }
		if (P->DeadFor <= 0 && DeadFor > 0) E->Mute(TEXT("GUI_Notification_Death"), false); DeadFor = P->DeadFor;

		if (const int32 Mv = P->Cur < 0 ? -1 : P->Cur % 10000; Mv != WasMove)
		{
			WasMove = Mv; if (Mv == 7410 || Mv == 7416)
			{
				const FDsBook* B = DsBook(); const int32 C = DsCueId(TEXT("pl_fog_through")); const auto* Mk = B ? B->Moves.Find(P->Chr) : nullptr; const TArray<FDsHeardAt>* L = Mk ? Mk->Find(Mv) : nullptr;
				if (!L || !L->ContainsByPredicate([C](const FDsHeardAt& X) { return X.Cue == C; })) DsSound::Cue(this, TEXT("pl_fog_through"), P->GetActorLocation(), P->GetRootComponent());
			}
		}
	}
	for (const TWeakObjectPtr<ADsFighter>& W : ADsFighter::All())
	{
		ADsFighter* F = W.Get(); if (!F || F->GetWorld() != GetWorld()) continue; const bool bNew = !Fighters.Contains(W); FSeen& S = Fighters.FindOrAdd(W); const ADsEnemy* X = Cast<ADsEnemy>(F);
		if (!bNew && F->bDead && !S.bDead && X && !X->bOldDead)
		{
			DsSound::Cue(this, X->bBoss ? TEXT("boss_death_particle") : TEXT("enm_death_particle"), F->Chest()); if (X->bBoss && !X->PairLives()) { if (X->Chr != TEXT("c1030") || Map == TEXT("Tutorial")) DsSound::StopMusic(this, 1, true); bBoss = true; }
		}
		S.bDead = F->bDead; if (!bNew && F->ParriedFor > S.Parry + 0.1f) DsSound::Cue(this, TEXT("hit_parry_swtnr"), F->Chest()); S.Parry = F->ParriedFor;

		if (X && X->bBoss && X->bAlert && !F->bDead && !bBoss && Map == TEXT("Tutorial") && DeadFor <= 0 && E->Song.IsEmpty()) DsSound::Music(this, TEXT("M12"));

		const UAnimSequence* U = F->UpperW > 0.05f ? F->Upper.Seq : nullptr; if (U && F->Layers.Num() && F->Layers.Last().Seq == U) U = nullptr;   if (U) { if (U == S.Up) { const FString N = U->GetName().Right(8); if (N[0] == TEXT('a') && N.Mid(3, 1) == TEXT("_")) DsStepOf(F, S.UpT, F->Upper.T, U->GetPlayLength(), true, FCString::Atoi(*N.Mid(1, 2)) * 10000 + FCString::Atoi(*N.Mid(4))); } S.UpT = F->Upper.T; } S.Up = U;
	}
}

void ADsAmbience::Things()
{
	const FDsBook& B = *DsBook();
	for (auto& I : Objs)
	{
		const ADsObj* O = I.Key.Get(); if (!O) continue; FObjSeen& S = I.Value; if (O->Cur == S.Cur && O->T == S.T) continue; const bool bSame = O->Cur == S.Cur && O->T > S.T; if (!bSame) { for (int32 L : S.Loops) DsSound::Stop(this, L, 0.3f); S.Loops.Reset(); } const float T0 = bSame ? S.T : 0; const bool bFirst = !bSame; S.Cur = O->Cur; S.T = O->T;
		const auto* M = B.Moves.Find(O->Model); const TArray<FDsHeardAt>* L = M && O->Cur >= 0 ? M->Find(O->Cur) : nullptr; if (!L || !O->bShown || (bFirst && O->T >= O->L - 0.05f && O->L > 0.5f)) continue;
		USceneComponent* At = O->FindComponentByClass<USkeletalMeshComponent>(); if (!At) At = O->GetRootComponent();
		for (const FDsHeardAt& X : *L) if (X.Cue >= 0 && X.T >= T0 && (X.T < O->T || (O->T >= O->L - 1e-3f && X.T <= O->L + 0.05f))) { const int32 Id = DsSound::Cue(this, *B.Find.FindKey(X.Cue), O->GetActorLocation(), At, 1, At && !X.Bone.IsNone() && At->DoesSocketExist(X.Bone) ? X.Bone : NAME_None); if (Id && B.Cues[X.Cue].bLoop) S.Loops.Add(Id); }
	}
	for (auto& I : Fogs) if (const ADsFog* F = I.Key.Get()) { FFogSeen& S = I.Value; if (F->T >= 0 && S.T < 0 && WasMove != 7410 && WasMove != 7416) DsSound::Cue(this, TEXT("pl_fog_through"), F->GetActorLocation()); else if (F->bGone && !S.bGone && F->T < 0 && S.T < 0) DsSound::Cue(this, TEXT("pl_fog_through"), F->GetActorLocation(), nullptr, 0.6f); S = { F->T, F->bGone }; }
}

void ADsAmbience::Struck(ADsFighter* V, ADsFighter* By, float N, bool bFire)
{
	if (!V || !DsBook() || V->GetWorld() != GetWorld() || !By) return; FSeen& S = Fighters.FindOrAdd(V); if (Age - S.Hurt < 0.05f) return; S.Hurt = Age;
	const FVector At = V->Chest(); const ADsPlayer* P = Cast<ADsPlayer>(V); FString Name;
	if (V->bGuard && V->Facing(By->GetActorLocation(), 75))
	{
		const FDsWep* W = P ? P->Left() : nullptr; const bool bWood = W && DsWooden(*W); if (V->Stam <= 0) Name = bWood ? TEXT("hit_shield_guard_break_wood") : TEXT("hit_shield_guard_break_metal");
		else if (bWood) Name = W->Mot == 47 ? TEXT("hit_shield_block_wood_large") : TEXT("hit_shield_block_wood_small"); else Name = !W ? TEXT("hit_shield_block_metal_medium") : W->Mot == 47 ? TEXT("hit_shield_block_metal_large") : W->Mot == 48 ? TEXT("hit_shield_block_metal_medium") : TEXT("hit_shield_block_metal_small");
	}
	else if (N <= 0) return;
	else if (const FDsWep* W = DsHeld(By, By->Cur))
	{
		switch (W->Mot) { case 20: Name = TEXT("hit_enemy_dagger_slash"); break; case 25: Name = TEXT("hit_enemy_sword_large_slash"); break; case 26: Name = TEXT("hit_enemy_vls_slash"); break; case 27: case 36: Name = TEXT("hit_enemy_stab"); break; case 29: Name = TEXT("hit_enemy_katana_slash"); break; case 30: Name = TEXT("hit_enemy_axe_slash"); break; case 32: Name = TEXT("hit_enemy_axe_large_slash"); break; case 33: Name = W->Img.Contains(TEXT("club")) ? TEXT("hit_enemy_hammer_wood_hit_blunt") : TEXT("hit_enemy_hammer_hit_blunt"); break; case 35: Name = W->Img.Contains(TEXT("club")) ? TEXT("hit_enemy_hammer_wood_large_blunt") : TEXT("hit_enemy_hammer_large_blunt"); break; case 38: Name = TEXT("hit_enemy_polearm_slash"); break; case 41: Name = W->bMiracle ? TEXT("hit_enemy_talisman_hit") : TEXT("hit_enemy_catalyst_hit"); break; case 42: Name = TEXT("hit_enemy_fist_punch"); break; case 44: case 46: Name = TEXT("hit_enemy_arrow_bolt_hit"); break; case 47: Name = DsWooden(*W) ? TEXT("hit_enemy_shield_wood_bash_large") : TEXT("hit_enemy_shield_metal_bash_large"); break; case 48: Name = DsWooden(*W) ? TEXT("hit_enemy_shield_wood_bash") : TEXT("hit_enemy_shield_metal_bash"); break; default: Name = TEXT("hit_enemy_slash_light"); }
	}
	else Name = N > 0.25f * V->HpMax ? TEXT("hit_character_slash_heavy") : TEXT("hit_character_slash_light");
	UDsEar* const E = UDsEar::Of(this); FDsAsk A; A.Cue = DsCueId(Name); if (!E || A.Cue < 0) { UE_LOG(LogTemp, Warning, TEXT("Ds: no sound called %s"), *Name); return; }
	A.At = At; if (P) A.Hear = DsSound::Of(V); else A.Hear.Armour = V->Chr == TEXT("c2010") ? 5.f : V->Chr == TEXT("c2020") || V->Chr == TEXT("knight") ? 1.f : 0.f; E->Ask(A);
	if (V->Hp <= 0 && !P && By->IsPlayerControlled()) DsSound::Cue(this, TEXT("hit_enemy_death_stinger"), At);
}
