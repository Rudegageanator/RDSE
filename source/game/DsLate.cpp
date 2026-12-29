#include "DsField.h"
#include "DsData.h"
#include "Components/SkeletalMeshComponent.h"
#include "DsGive.h"
#include "DsFighter.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"
#include "DsParts.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

void ADsField::LoadLate(const FString& Map)
{
	Airs.Reset(); Bursts.Reset(); RoomBlows.Reset(); Colds.Reset(); Breath.Reset(); TArray<FString> L; if (!FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/fxplaces.txt")))) return; int32 Nb = 0, Had = 0;
	for (const FString& S : L)
	{
		if (S.StartsWith(TEXT("W ") + Map + TEXT(" slot")))
		{
			TArray<FString> W; S.ParseIntoArray(W, TEXT(" ")); if (W.Num() < 21) continue; auto V = [&W](int32 i) { return FVector(FCString::Atof(*W[i]), FCString::Atof(*W[i + 1]), FCString::Atof(*W[i + 2])); };
			FCold C; C.Slot = FCString::Atoi(*W[2].Mid(4)); C.At = V(3); C.X = V(6); C.Y = V(9); C.Z = V(12); C.S = V(15); C.E = V(18); Colds.Add(C); continue;
		}
		if (S.Len() < 8 || !S.Mid(2).StartsWith(Map + TEXT(" "))) continue; TArray<FString> W; S.ParseIntoArray(W, TEXT(" ")); if (W.Num() < 12 || !(Conf.Contains(TEXT("g:") + W[2]) || Kits.Contains(W[2]))) continue;
		auto V = [&W](int32 i) { return FVector(FCString::Atof(*W[i]), FCString::Atof(*W[i + 1]), FCString::Atof(*W[i + 2])); }; FLate X; X.Kit = W[2]; X.At = V(3); X.Q = FRotationMatrix::MakeFromXY(V(6), V(9)).ToQuat();
		if (W[0] == TEXT("C") && W.Num() > 14) { FHits H; H.T = FCString::Atof(*W[14]); H.X = X; RoomBlows.FindOrAdd(W[12] + W[13]).Add(H); continue; }
		if (W[0] == TEXT("A")) { bool bHas = false; for (const FSpot& P : Spots) if (P.Live == 0 && P.At.Equals(X.At, 2)) { bHas = true; break; } if (bHas) { ++Had; continue; } Airs.Add(X); }
		else if (!X.Kit.StartsWith(TEXT("candle_")) && !X.Kit.StartsWith(TEXT("m04_"))) { Bursts.FindOrAdd(FIntVector(FMath::FloorToInt(X.At.X / 200), FMath::FloorToInt(X.At.Y / 200), FMath::FloorToInt(X.At.Z / 200))).Add(X); ++Nb; }
	}
	UE_LOG(LogTemp, Display, TEXT("Ds: %s: %d more effects in the air (%d were there), %d bursts of breaking things, %d cold places"), *Map, Airs.Num(), Had, Nb, Colds.Num());
}

double ADsField::FCold::Share(const FVector& P) const
{
	const FVector Rel = P - At; double M = 0; const FVector Ax[3] = { X, Y, Z }; for (int32 k = 0; k < 3; ++k) { const double Sz = FMath::Max(S[k], 1e-3), F = FMath::Max(E[k], 1.0) / Sz; M = FMath::Max(M, FMath::Clamp((FMath::Abs(Rel | Ax[k]) / Sz - 0.5 + F) / F, 0.0, 1.0)); } return 1 - M;
}

void ADsField::ColdTick()
{
	static const TCHAR* Kit[2] = { TEXT("player_cold_breath01"), TEXT("player_vod_attached_flies01") }; static const FName Bone[2] = { FName(TEXT("head")), FName(TEXT("spine2")) };
	for (auto It = Breath.CreateIterator(); It; ++It) if (!It.Key().IsValid()) It.RemoveCurrent();
	for (const TWeakObjectPtr<ADsFighter>& W : ADsFighter::All())
	{
		ADsFighter* F = W.Get(); if (!F || F->GetWorld() != GetWorld() || F->Chr != TEXT("knight")) continue; const bool bCan = !F->bDead && !F->IsHidden() && DsGive::Form(F) == 0; FIntPoint* Had = Breath.Find(F); USkeletalMeshComponent* M = F->GetMesh();
		for (int32 s = 0; s < 2; ++s)
		{
			double Sh = 0; if (bCan) for (const FCold& C : Colds) if (C.Slot == s) Sh = FMath::Max(Sh, C.Share(F->GetActorLocation())); int32 Nr = Had ? (*Had)[s] : 0; if (Nr && !Lives.Contains(Nr)) Nr = 0; const bool bOn = Sh > 0.5;
			if (bOn && !Nr && M && M->DoesSocketExist(Bone[s]) && F->WasRecentlyRendered(1.f)) { Nr = Play(F, Kit[s], M->GetBoneLocation(Bone[s]), M->GetBoneQuaternion(Bone[s]).Rotator(), M, Bone[s]); UE_LOG(LogTemp, Display, TEXT("Ds: %s on %s: %d, bone axes %s | %s | %s, looks %s"), Kit[s], *F->GetName(), Nr, *M->GetBoneQuaternion(Bone[s]).GetAxisX().ToCompactString(), *M->GetBoneQuaternion(Bone[s]).GetAxisY().ToCompactString(), *M->GetBoneQuaternion(Bone[s]).GetAxisZ().ToCompactString(), *F->GetActorForwardVector().ToCompactString()); } else if (!bOn && Nr) { End(F, Nr); Nr = 0; }
			if (Nr || Had) { Had = &Breath.FindOrAdd(F); (*Had)[s] = Nr; }
		}
	}
}

void ADsField::AirTick()
{
	if (Colds.Num() && (Now >= ColdNext || ColdNext - Now > 1)) { ColdNext = Now + 0.5; ColdTick(); }
	if (!Airs.Num() || (Now < AirNext && AirNext - Now < 1)) return; AirNext = Now + 0.4; const APlayerController* PC = GetWorld()->GetFirstPlayerController(); if (!PC || !PC->PlayerCameraManager) return; const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
	for (FLate& X : Airs)
	{
		const double Dd = FVector::Dist(Eye, X.At); const double In = X.Kit.Contains(TEXT("crow")) || X.Kit.Contains(TEXT("distance")) ? 15000 : 5000;
		if (X.Nr && !Lives.Contains(X.Nr)) X.Nr = 0; if (!X.Nr && Dd < In) X.Nr = Start(X.Kit, X.At, X.Q.Rotator(), nullptr, NAME_None, 1); else if (X.Nr && Dd > In * 1.2) End(this, X.Nr);
	}
}

void ADsField::Broke(const UObject* In, const FBox& Space)
{
	ADsField* F = Of(In); if (!F || !Space.IsValid || !F->Bursts.Num()) return; const FBox B = Space.ExpandBy(60); const FVector C = Space.GetCenter(); const FLate* Best = nullptr; double Bd = 1e18; auto G = [](double V) { return FMath::FloorToInt(V / 200); };
	for (int32 x = G(B.Min.X); x <= G(B.Max.X); ++x) for (int32 y = G(B.Min.Y); y <= G(B.Max.Y); ++y) for (int32 z = G(B.Min.Z); z <= G(B.Max.Z); ++z)
		if (const TArray<FLate>* L = F->Bursts.Find(FIntVector(x, y, z))) for (const FLate& X : *L) if (B.IsInsideOrOn(X.At)) if (const double Dd = FVector::DistSquared(X.At, C); Dd < Bd) { Bd = Dd; Best = &X; }
#if !UE_BUILD_SHIPPING
	UE_LOG(LogTemp, Display, TEXT("Ds: broken at %s, box %s: %s"), *C.ToCompactString(), *Space.GetSize().ToCompactString(), Best ? *Best->Kit : TEXT("no burst"));
#endif
	if (Best) { const FLate X = *Best; F->Start(X.Kit, X.At, X.Q.Rotator(), nullptr, NAME_None, 1); }
}

void ADsField::RoomHit(const FString& Key, double T0, double T1)
{
	if (const TArray<FHits>* L = RoomBlows.Find(Key)) for (const FHits& H : *L) if (H.T >= T0 && H.T < T1) { const FLate X = H.X; Start(X.Kit, X.At, X.Q.Rotator(), nullptr, NAME_None, 1); UE_LOG(LogTemp, Display, TEXT("Ds: %s breaks the room: %s"), *Key, *X.Kit); }
}

bool ADsField::InRain(const UObject* In, const FVector& P)
{
	const ADsField* F = Of(In); if (!F || !F->Rains.Num() || F->RainPart.IsEmpty() || !F->Rains.ContainsByPredicate([F](const FRain& R) { return R.Part == F->RainPart; })) return false;
	if (RainLid(Ds::MapName(F->GetWorld()), P.X, P.Y) > P.Z) return false; FHitResult H; FCollisionQueryParams Q; for (const TWeakObjectPtr<ADsFighter>& X : ADsFighter::All()) if (X.IsValid()) Q.AddIgnoredActor(X.Get());
	return !F->GetWorld()->LineTraceTestByChannel(P, P + FVector(0, 0, 3000), ECC_Visibility, Q);
}
