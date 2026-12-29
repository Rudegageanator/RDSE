#include "DsRumble.h"
#include "DsFighter.h"
#include "DsMenu.h"
#include "DsPad.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
	constexpr float Rate = 50;
	struct FCurve { TArray<uint8> Big, Small; };
	struct FCue { FString Name; float Near = 0, Far = 0; bool bLoop = false; TArray<FCurve> Take; };
	struct FMark { float T; int32 Cue; };
	struct FBook { TArray<FCue> Cues; TMap<FString, int32> Find; TMap<FString, TMap<int32, TArray<FMark>>> Moves; };
	struct FOn { int32 Cue = 0, Take = 0; double T = 0; TWeakObjectPtr<const AActor> From; bool bMine = false; };
	TArray<FOn> Live; TWeakObjectPtr<APlayerController> Hand; FDynamicForceFeedbackHandle Big = 0, Small = 0; FTSTicker::FDelegateHandle Beat;

	const FBook& Book()
	{
		static FBook B; static bool bRead = false; if (bRead) return B; bRead = true; TArray<FString> L; FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/hap.txt"))); int32 Marks = 0;
		for (const FString& S : L)
		{
			TArray<FString> W; S.ParseIntoArrayWS(W); if (W.Num() < 2) continue;
			if (W[0] == TEXT("S") && W.Num() > 4) { FCue C; C.Name = W[1]; C.Near = FCString::Atof(*W[2]) * 100; C.Far = FCString::Atof(*W[3]) * 100; C.bLoop = W[4] == TEXT("1"); B.Find.Add(W[1], B.Cues.Add(C)); }
			else if (W[0] == TEXT("T") && B.Cues.Num()) { TArray<uint8> R; R.SetNumUninitialized(W[1].Len() / 2); HexToBytes(W[1], R.GetData()); FCurve& C = B.Cues.Last().Take.AddDefaulted_GetRef(); for (int32 i = 0; i + 1 < R.Num(); i += 2) { C.Big.Add(R[i]); C.Small.Add(R[i + 1]); } }
			else if (W[0] == TEXT("M") && W.Num() > 4) if (const int32* C = B.Find.Find(W[4])) { B.Moves.FindOrAdd(W[1]).FindOrAdd(FCString::Atoi(*W[2])).Add({ FCString::Atof(*W[3]), *C }); ++Marks; }
		}
		UE_LOG(LogTemp, Display, TEXT("Ds: controller vibration: %d kinds, %d marks in the moves"), B.Cues.Num(), Marks); return B;
	}

	float Top(const TArray<uint8>& C, double A, double Z) { int32 M = 0; for (int32 i = FMath::Max(0, FMath::FloorToInt32(A * Rate)), e = FMath::Min(C.Num() - 1, FMath::Max(i, FMath::CeilToInt32(Z * Rate) - 1)); i <= e; ++i) M = FMath::Max(M, int32(C[i])); return M / 255.f; }

	void Feed(float B, float S)
	{
		APlayerController* PC = Hand.Get(); if (!PC) { Big = Small = 0; return; }
		if (B <= 0 && S <= 0) { if (Big) PC->PlayDynamicForceFeedback(0, 0, true, false, false, false, EDynamicForceFeedbackAction::Stop, Big); if (Small) PC->PlayDynamicForceFeedback(0, 0, false, false, false, true, EDynamicForceFeedbackAction::Stop, Small); Big = Small = 0; return; }
		Big = PC->PlayDynamicForceFeedback(B, 0.25f, true, false, false, false, Big ? EDynamicForceFeedbackAction::Update : EDynamicForceFeedbackAction::Start, Big); Small = PC->PlayDynamicForceFeedback(S, 0.25f, false, false, false, true, Small ? EDynamicForceFeedbackAction::Update : EDynamicForceFeedbackAction::Start, Small);
	}

	bool Tick(float Dt)
	{
		APlayerController* PC = Hand.Get(); UWorld* W = PC ? PC->GetWorld() : nullptr; if (!W) Live.Reset(); if (W && W->IsPaused()) return true;
		static const float Much[4] = { 0, 0.5f, 1, 1.6f }; const float Set = Much[FMath::Clamp(DsOpt::Rumble, 0, 3)]; float B = 0, S = 0; const TArray<FCue>& C = Book().Cues; const bool bPad = DsPad::Dev() != DsPad::EDev::Keys;
		for (int32 i = Live.Num() - 1; i >= 0; --i)
		{
			FOn& X = Live[i]; const FCue& Q = C[X.Cue]; const FCurve& V = Q.Take[X.Take]; float K = 1;
			if (!X.bMine) { const AActor* F = X.From.Get(); if (!F || !PC->PlayerCameraManager) { Live.RemoveAt(i); continue; } const AActor* Me = PC->GetPawn(); const float D = float(FVector::Dist(F->GetActorLocation(), Me ? Me->GetActorLocation() : PC->PlayerCameraManager->GetCameraLocation())); K = Q.Far > Q.Near ? 1 - FMath::Clamp((D - Q.Near) / (Q.Far - Q.Near), 0.f, 1.f) : 1; }
			B += K * Top(V.Big, X.T, X.T + Dt); S += K * Top(V.Small, X.T, X.T + Dt); X.T += Dt; if (X.T * Rate >= V.Big.Num()) Live.RemoveAt(i);
		}
		auto Felt = [Set](float V) { return V <= 0.004f ? 0.f : FMath::Clamp(FMath::Pow(V, 0.8f) * Set, 0.f, 1.f); }; if (!bPad) B = S = 0; Feed(Felt(B), Felt(S));
		if (Live.Num()) return true; Beat.Reset(); return false;
	}

	void Begin(const AActor* From, int32 Cue, bool bMine)
	{
		const FBook& B = Book(); if (DsOpt::Rumble <= 0 || !From || !B.Cues.IsValidIndex(Cue) || !B.Cues[Cue].Take.Num()) return; UWorld* W = From->GetWorld(); APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr; if (!PC) return;
		if (!bMine) { const APawn* Me = PC->GetPawn(); if (!Me || FVector::DistSquared(Me->GetActorLocation(), From->GetActorLocation()) > FMath::Square(B.Cues[Cue].Far)) return; }
		if (Hand != PC) { Big = Small = 0; Hand = PC; } if (Live.Num() > 12) Live.RemoveAt(0); FOn X; X.Cue = Cue; X.Take = FMath::RandHelper(B.Cues[Cue].Take.Num()); X.From = From; X.bMine = bMine; Live.Add(X);
		if (!Beat.IsValid()) Beat = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&Tick));
#if !UE_BUILD_SHIPPING
		UE_LOG(LogTemp, Display, TEXT("Ds: vibration %s (%s), %.2f s, big %.2f small %.2f"), *B.Cues[Cue].Name, bMine ? TEXT("player") : *From->GetName(), B.Cues[Cue].Take[X.Take].Big.Num() / Rate, Top(B.Cues[Cue].Take[X.Take].Big, 0, 99), Top(B.Cues[Cue].Take[X.Take].Small, 0, 99));
#endif
	}
}

void DsRumble::Move(ADsFighter* F, int32 Key, double T0, double T1, double Len, bool bLoop)
{
	if (!F || T0 == T1 || Key < 0) return; const bool bMine = F->IsPlayerControlled(); if (!bMine && F->Chr == TEXT("knight")) return;
	const auto* M = Book().Moves.Find(F->Chr); const TArray<FMark>* L = M ? M->Find(Key) : nullptr; if (!L) return;
	for (const FMark& X : *L) if (T1 > T0 ? X.T >= T0 && (X.T < T1 || (!bLoop && T1 >= Len - 1e-4 && X.T <= Len + 0.05)) : X.T >= T0 || X.T < T1) Begin(F, X.Cue, bMine);
}

void DsRumble::Clip(USkeletalMeshComponent* Body, const FString& Chr, int32 Key, double T0, double T1)
{
	const AActor* A = Body ? Body->GetOwner() : nullptr; const auto* M = A ? Book().Moves.Find(Chr) : nullptr; const TArray<FMark>* L = M && T0 != T1 && Chr != TEXT("knight") ? M->Find(Key) : nullptr; if (!L) return;
	for (const FMark& X : *L) if (T1 > T0 ? X.T >= T0 && X.T < T1 : X.T >= T0 || X.T < T1) Begin(A, X.Cue, false);
}

void DsRumble::Play(const AActor* From, const FString& Name, bool bMine) { if (const int32* C = Book().Find.Find(Name.ToLower())) Begin(From, *C, bMine); }
void DsRumble::Stop() { Live.Reset(); Feed(0, 0); }
