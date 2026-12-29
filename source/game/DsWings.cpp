#include "DsEnemy.h"
#include "DsData.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

void ADsEnemy::Wing(bool b)
{
	UCharacterMovementComponent* M = GetCharacterMovement(); bWings = bSweepLift = true; bAir = b; MoveSet = b ? 0 : 1; LowFor = HighFor = 0; if (!b) Rise = 0;
	M->GravityScale = b ? 0.f : 1.4f; M->BrakingDecelerationFlying = 1200; M->SetMovementMode(b ? MOVE_Flying : MOVE_Falling);
}

double ADsEnemy::Below(double Far) const
{
	const UCapsuleComponent* C = GetCapsuleComponent(); FHitResult H; FCollisionQueryParams Q(NAME_None, false, this); const FVector Me = GetActorLocation();
	return GetWorld()->SweepSingleByChannel(H, Me, Me - FVector(0, 0, Far), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(C->GetScaledCapsuleRadius() * 0.9f, C->GetScaledCapsuleHalfHeight() * 0.95f), Q) && !Cast<APawn>(H.GetActor()) ? H.Distance : -1;
}

void ADsEnemy::Landing()
{
	const ADsFighter* V = Target.Get(); const FVector At = V ? V->GetActorLocation() - FVector(0, 0, V->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()) : HomePos, D = (Feet() - At).GetSafeNormal2D(); FixedAt = At;
	FCollisionQueryParams Q(NAME_None, false, this); if (V) Q.AddIgnoredActor(V);
	for (const float Out : { 280.f, 200.f, 120.f }) for (const float Turned : { 0.f, 40.f, -40.f, 90.f, -90.f })
	{
		const FVector P = At + D.RotateAngleAxis(Turned, FVector::UpVector) * Out; FHitResult H;
		if (GetWorld()->LineTraceSingleByChannel(H, P + FVector(0, 0, 150), P - FVector(0, 0, 200), ECC_Pawn, Q) && H.ImpactNormal.Z > 0.7 && !GetWorld()->LineTraceTestByChannel(At + FVector(0, 0, 100), H.ImpactPoint + FVector(0, 0, 100), ECC_Pawn, Q)) { FixedAt = H.ImpactPoint; return; }
	}
}

bool ADsEnemy::Winged(float Dt)
{
	if (!bWings || bDead) return false; UCharacterMovementComponent* M = GetCharacterMovement();
	if (bAir)
	{
		if (M->MovementMode != MOVE_Flying) { M->GravityScale = 0; M->SetMovementMode(MOVE_Flying); }
		if (Rise > 0) { Rise -= Dt; M->MaxFlySpeed = 320; AddMovementInput(FVector::UpVector, 1, true); }
		return false;
	}
	if (M->IsFalling()) { if ((LowFor += Dt) > 0.4f && Below(300) < 0) Wing(true); return LowFor > 0.1f; }
	LowFor = 0; const double Up = (Target.IsValid() ? Target->GetActorLocation().Z - Target->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : HomePos.Z) - Feet().Z;
	if (FMath::Abs(Up) < 250 || (!bAlert && !Target.IsValid() && Up < 0)) HighFor = 0; else if ((HighFor += Dt) > 1.5f && (!Busy() || WalkOpen()) && !(Goals.Num() && Goals[0].Id == 305094)) { HighFor = 0; Drop(); Simple(305094, 4, {}); }
	return false;
}

bool ADsEnemy::Wings(FDsGoal& G, float Dt)
{
	UCharacterMovementComponent* M = GetCharacterMovement();
	if (G.Id == 305094)
	{
		if (!G.bStarted) { G.bStarted = true; Wing(true); Rise = 1.2f; if (HasClip(9520)) Do(9520, 0.15f); else if (!Busy()) Stand(Dt, false); return false; }
		return Rise <= 0;
	}
	if (!bAir) return true;
	const double Left = Below(2000); if (Left < 0 && G.Id != 2021) return true;
	if (G.Id != 2021 && Target.IsValid() && Feet().Z - Left - (Target->GetActorLocation().Z - Target->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()) > 250) return true;
	if (G.Id != 2021 && Left < 12) { Wing(false); UE_LOG(LogTemp, Display, TEXT("Ds: %s (%d) lands at %s"), *Chr, Ent, *Feet().ToCompactString()); Stand(Dt, false); return true; }
	if (G.Id == 2021) { FVector To; if (Left >= 0 && Left < 40) return true; if (!PlaceOf((int32)G.N(0), 0, 0, To) || (To.Z - Feet().Z) / 100 > G.N(3)) return true; if (!Busy()) FaceTo(To, Dt, Turn); }
	if (!Busy()) Play(HasClip(9500) ? 9500 : Rest(), 0.2f, true); M->MaxFlySpeed = 520; AddMovementInput(-FVector::UpVector, 1, true); return false;
}

bool ADsEnemy::Fly(const FVector& To, const FVector& Look, bool bWalk, float Dt)
{
	if (!bAir) return false; const FVector D = To + FVector(0, 0, 60) - Feet(), Go = D.GetSafeNormal2D(); FaceTo(Look, Dt, Turn);
	const double Rel = Go.IsZero() ? 0 : FRotator::NormalizeAxis(Go.Rotation().Yaw - GetActorRotation().Yaw); const int32 Side = FMath::Abs(Rel) <= 45 ? 0 : FMath::Abs(Rel) >= 135 ? 1 : Rel < 0 ? 2 : 3, K = Pas(Side, bWalk);
	if (HasClip(K)) Play(K, 0.25f, true); const float V = HasClip(K) ? Pace(K) : 0; GetCharacterMovement()->MaxFlySpeed = V > 30 ? V : 380; if (D.Size() > 40) AddMovementInput(D.GetSafeNormal(), 1, true); return true;
}
