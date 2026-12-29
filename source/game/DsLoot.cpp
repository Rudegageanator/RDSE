#include "DsWorld.h"
#include "DsEvents.h"
#include "DsField.h"
#include "DsFx.h"
#include "DsOnline.h"
#include "DsPlayer.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace { constexpr float Lum = 1.f / 900;
float Hump(float T) { return FMath::Sin(PI * FMath::Clamp(T, 0.f, 1.f)); } FLinearColor Hue(float R, float G, float B) { return FLinearColor(R * Lum, G * Lum, B * Lum, 1); } }

static void Cell(UDsQuad* Q, int32 Cols, int32 Rows, float N) { if (Q && Q->Mat) Q->Mat->SetVectorParameterValue(TEXT("Grid"), FLinearColor(Cols, Rows, 0, FMath::FloorToFloat(N))); }

ADsPickup::FBit& ADsPickup::Bit(EDsBit K, const TCHAR* Tex, int32 Cols, int32 Rows, const FLinearColor& C, float W, float H, const FVector& At, float Max)
{
	W *= 0.5f; H *= 0.5f;
	FBit B; B.Kind = K; B.C = C; B.W = W; B.H = H; B.P = At; B.Max = Max; B.Cols = Cols; B.Rows = Rows; B.Q = UDsQuad::Make(this, Tex, Cols, Rows, 0, 0, FLinearColor(0, 0, 0, 0), W, H, At, FRotator::ZeroRotator, true); B.Q->SetCastShadow(false); Keep.Add(B.Q); Bits.Add(B); return Bits.Last();
}

void ADsPickup::Look()
{
	const FRotator No(0, 0, 0);
	if (Tag == TEXT("bloodstain"))
	{
		Glow->SetIntensity(0); int32 Nr = ADsField::Play(this, TEXT("player_bloodstain_self_experience_place_reclaim_000092"), GetActorLocation(), FRotator::ZeroRotator, GetRootComponent()); return;
	}
	Glow->SetIntensity(0); Glow->SetVisibility(false);
}

void ADsPickup::Tick(float Dt)
{
	Super::Tick(Dt); if (Bob == 0) Look(); Bob += Dt;
	if (Taking > 0) { Taking -= Dt; if (Taking <= 0) { if (ADsPlayer* P = Taker.Get()) if (!P->bDead && P->Cur % 10000 / 10 == 752) { Give(P); return; } else UE_LOG(LogTemp, Display, TEXT("Ds: bending down was broken off (move %d)"), P->Cur); Taker = nullptr; } }
	if (Tag == TEXT("bloodstain")) return;
	if (bOff) { if (Core) ADsField::End(this, Core); for (FSoul& S : Souls) { S.Orb->DestroyComponent(); S.Out->DestroyComponent(); for (UDsQuad* U : S.Tail) U->DestroyComponent(); } Souls.Reset(); return; }
	const APlayerController* PC = GetWorld()->GetFirstPlayerController(); if (!PC || !PC->PlayerCameraManager) return; const FVector Me = GetActorLocation(), Eye = PC->PlayerCameraManager->GetCameraLocation(); const double Far = FVector::Dist(Me, Eye); const bool bNear = Far < 2600;
	if (const float G = Far > 3200 && Taking <= 0 && !Souls.Num() ? 0.2f + 0.1f * FMath::Frac(GetUniqueID() * 0.618f) : 0.f; GetActorTickInterval() != G) SetActorTickInterval(G);
	const float Haze = 1 - FMath::Clamp((Far - 7500) / 2500, 0.0, 1.0); if (!Core && Far < 10000) Core = ADsField::Play(this, Rar >= 1 && Rar <= 5 ? TEXT("loot_core_wide") : TEXT("loot_core_near"), Me, FRotator::ZeroRotator, GetRootComponent()); else if (Core && Far > 11000) ADsField::End(this, Core);
	const FVector C(0, 0, 7.5f); auto R = [](float A, float B) { return FMath::FRandRange(A, B); };
	if (bNear)
	{
		if (!Souls.Num()) for (int32 I = 0, Y = FMath::Min(Rar, 5), N = FMath::Min(Rar, 10); I < N; ++I)
		{
			const bool bBlue = I >= Y; FSoul S; S.R = R(40, 50); S.W = FMath::DegreesToRadians(R(7.2f, 21.6f)); S.T = R(0, 2 * PI); const FVector Up = FMath::VRand(); S.X = FVector::CrossProduct(Up, FMath::Abs(Up.Z) > 0.9 ? FVector::XAxisVector : FVector::ZAxisVector).GetSafeNormal(); S.Y = FVector::CrossProduct(Up, S.X);
			auto Q = [&](const TCHAR* T, int32 Co, int32 Ro, const FLinearColor& K, float Z, bool bFace) { Z *= 0.5f; UDsQuad* U = UDsQuad::Make(this, T, Co, Ro, 0, 0, K, Z, Z, C, FRotator::ZeroRotator, bFace); Keep.Add(U); return U; };
			S.Orb = Q(bBlue ? TEXT("l5_soul2") : TEXT("l5_soul1"), 2, 2, Hue(3000, 3000, 3000), 12, true); S.Orb->Roll = R(0, 360); if (S.Orb->Mat) S.Orb->Mat->SetVectorParameterValue(TEXT("Grid"), FLinearColor(2, 2, 3, FMath::FRand()));
			S.Out = Q(bBlue ? TEXT("l5_out2") : TEXT("l5_out1"), 1, 1, bBlue ? Hue(358, 748, 772) : Hue(772, 421.6f, 358.4f), 33, true); const FLinearColor K = (bBlue ? Hue(11970, 21000, 26460) : Hue(20450, 14750, 13200)) * 0.12f;
			for (int32 T = 0; T < 2; ++T) { const int32 Row = FMath::RandRange(0, 7); for (int32 G = 0; G < 4; ++G) { UDsQuad* U = Q(TEXT("l5_tail"), 4, 8, K, 5, false); Cell(U, 4, 8, Row * 4 + G); S.Tail.Add(U); } } Souls.Add(S);
		}
	}
	else if (Souls.Num()) { for (FSoul& S : Souls) { S.Orb->DestroyComponent(); S.Out->DestroyComponent(); for (UDsQuad* U : S.Tail) U->DestroyComponent(); } Souls.Reset(); }
	for (FSoul& S : Souls)
	{
		S.T += S.W * Dt; auto At = [&](float Back, int32 Tr) { const float A = S.T - S.W * Back; const float N = Back * 3.5f; return C + S.X * (FMath::Cos(A) * S.R) + S.Y * (FMath::Sin(A) * S.R) + FVector(FMath::PerlinNoise1D((Bob - Back) * 0.9f + Tr * 31 + S.R * 7), FMath::PerlinNoise1D((Bob - Back) * 0.9f + 11 + Tr * 17 + S.R * 5), FMath::PerlinNoise1D((Bob - Back) * 0.9f + 23 + Tr * 13 + S.R * 3)) * N; };
		const FVector Here = At(0, 0); S.Orb->SetRelativeLocation(Here); S.Out->SetRelativeLocation(Here);
		for (int32 T = 0; T < 2; ++T) { const float Len = T ? 2.8f : 4.f; for (int32 G = 0; G < 4; ++G) { const FVector A = At(Len * G / 4, T), B = At(Len * (G + 1) / 4, T), M = (A + B) / 2, X = (B - A).GetSafeNormal(); UDsQuad* U = S.Tail[T * 4 + G]; U->SetRelativeLocation(M); const FVector ToEye = (Eye - Me - M).GetSafeNormal(); U->SetWorldRotation(FRotationMatrix::MakeFromXZ(X, ToEye).Rotator()); U->SetRelativeScale3D(FVector((B - A).Size() * 1.02 / 100, FMath::Lerp(T ? 4.9f : 6.8f, 2.f, (G + 0.5f) / 4) / 100, 1)); } }
	}
}

void ADsPickup::Take(ADsPlayer* Pl)
{
	if (Taking > 0) return; if (DsOnline::Guest()) { UE_LOG(LogTemp, Display, TEXT("Ds: online: a guest cannot take what lies in the host's world")); return; } if (Tag == TEXT("bloodstain")) { Give(Pl); return; }

	const double High = (Use.IsZero() ? GetActorLocation().Z - 35 : Use.Z) - (Pl->GetActorLocation().Z - 90); const bool bLow = High < 30 && Pl->HasClip(7521); const FVector D = (Use.IsZero() ? GetActorLocation() : Use) - Pl->GetActorLocation(); if (D.SizeSquared2D() > 400) Pl->SetActorRotation(FRotator(0, D.Rotation().Yaw, 0));
	Pl->Do(bLow ? 7521 : 7520, 0.15f); Taker = Pl; Taking = bLow ? 0.667f : 0.8f; UE_LOG(LogTemp, Display, TEXT("Ds: reaching for %s, %.0f cm above the feet, move %d"), *Ds::NameOf(Cat, ItemId), High, Pl->Cur);
}

void ADsPickup::Give(ADsPlayer* Pl)
{
	if (DsOnline::Guest()) { Taker = nullptr; Taking = 0; return; }
	if (Tag == TEXT("bloodstain")) { Ds::Save.Souls += Num; Ds::Save.StainSouls = 0; Ds::Save.StainMap.Empty(); Pl->Shout(TEXT("soulsretrieved")); }
	else
	{
		Ds::Give(Cat, ItemId, Num); Pl->Found(Cat, ItemId, Num); for (const FDsLot& X : More) { Ds::Give(X.Cat, X.Id, X.Num); Pl->Found(X.Cat, X.Id, X.Num); } if (!Tag.IsEmpty()) { Ds::Save.Taken.Add(Tag); DsOnline::Took(Tag); }
		UE_LOG(LogTemp, Display, TEXT("Ds: pickup cat %d id %d x%d +%d '%s'"), Cat, ItemId, Num, More.Num(), *Ds::NameOf(Cat, ItemId));
	}
	ADsField::End(this, Core); if (Event) if (ADsEvents* E = ADsEvents::Of(GetWorld())) E->Said(Event); Ds::Store(); Destroy();
}
