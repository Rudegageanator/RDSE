#include "DsEnemy.h"
#include "DsData.h"
#include "DsPlayer.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
	struct FDsGrab { const TCHAR* Chr; int32 Open[3]; int32 Out, Live, Dies; float Gap; bool bCome; };
	const FDsGrab DsGrabs[] =
	{
		{ TEXT("c4030"), { 3002, 0, 0 }, 3300, 9060, 9070, 140.f, false },
		{ TEXT("c5020"), { 3020, 3030, 3040 }, 3300, 9001, 9000, 341.2f, false },
		{ TEXT("c7230"), { 3080, 0, 0 }, 3081, 9160, 9170, 76.f, false },
		{ TEXT("c3090"), { 3000, 0, 0 }, 3300, 9020, 9030, 55.1f, true },
		{ TEXT("c3100"), { 3003, 0, 0 }, 3300, 9130, 9140, 341.2f, false },
	};
	const FDsGrab* DsGrabOf(const FString& Chr, int32 Clip) { for (const FDsGrab& G : DsGrabs) if (Chr == G.Chr) for (int32 K : G.Open) if (K && K == Clip) return &G; return nullptr; }
}

bool ADsPlayer::Seizable() const { return !Rung && !bVault; }
void ADsPlayer::Seized(const FDsBlow& B, ADsFighter* By, int32 Live, int32 Dies) { DieAs = Dies; Take(B, By, Chest()); DieAs = 0; if (!bDead) Do(Live, 0.05f); }

bool ADsEnemy::Seize(ADsFighter* V)
{
	const FDsGrab* G = DsGrabOf(Chr, Cur % 10000); ADsPlayer* P = G ? Cast<ADsPlayer>(V) : nullptr;
	if (!P || !P->IsPlayerControlled() || bLed || P->bDead || P->Harmless() || P->Mate.IsValid() || !P->Seizable() || !HasClip(G->Out) || !P->HasClip(G->Live) || !P->HasClip(G->Dies)) return false;
	const FVector Mine = Feet(), His = P->GetActorLocation() - FVector(0, 0, P->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	if (FMath::Abs(Mine.Z - His.Z) > 120 || !Facing(P->GetActorLocation(), 90)) return false;
	const FVector Way = (His - Mine).GetSafeNormal2D(); if (Way.IsZero()) return false;
	SetActorRotation(FRotator(0, Way.Rotation().Yaw, 0)); P->SetActorRotation(FRotator(0, Way.Rotation().Yaw + 180, 0));
	Join(P, Len(G->Out)); P->Join(this, FMath::Min(P->Len(G->Live), Len(G->Out)));
	GetCharacterMovement()->StopMovementImmediately(); P->GetCharacterMovement()->StopMovementImmediately();
	if (G->bCome) SetActorLocation(FVector(His.X, His.Y, 0) - FVector(Way.X, Way.Y, 0) * G->Gap + FVector(0, 0, GetActorLocation().Z), true);
	else P->SetActorLocation(FVector(Mine.X, Mine.Y, 0) + FVector(Way.X, Way.Y, 0) * G->Gap + FVector(0, 0, P->GetActorLocation().Z), true);
	FDsBlow B = BlowFor(600); if (B.Phys + B.Mag + B.Fire <= 0) B = BlowFor(Mv && Mv->Hits.Num() ? Mv->Hits[0].J : 0); B.Lvl = 0; B.Push = 0; B.bCritical = B.bNoGuard = true;
	P->NumbTill = -1; P->Seized(B, this, G->Live, G->Dies);
	if (Chr == TEXT("c7230") && !P->bDead && Ds::Save.bStarted)
	{
		int32 M = 0; for (int32 I = 1; I < 8; ++I) if (Ds::Save.Stat[I] > Ds::Save.Stat[M]) M = I;
		if (Ds::Save.Stat[M] > 1)
		{
			--Ds::Save.Stat[M]; P->HpMax = Ds::MaxHp(); P->StamMax = Ds::MaxStam(); P->Hp = FMath::Min(P->Hp, P->HpMax); P->Stam = FMath::Min(P->Stam, P->StamMax); P->Mp = FMath::Min(P->Mp, Ds::MaxMp()); Ds::Store();
			UE_LOG(LogTemp, Display, TEXT("Ds: he takes a soul level: stat %d is %d now"), M, Ds::Save.Stat[M]);
		}
	}
	UE_LOG(LogTemp, Display, TEXT("Ds: %s (%d) seizes the player with %d, clip %d, life %.0f"), *Chr, Ent, Cur, P->Cur, P->Hp);
	Do(G->Out, 0.1f); StruckCur = Cur; bLanded = true; return true;
}
