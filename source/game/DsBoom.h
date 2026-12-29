#pragma once
#include "CoreMinimal.h"
#include "GameFramework/SpringArmComponent.h"
#include "DsBoom.generated.h"

namespace DsBoomView
{
	  constexpr float Fov = 70.0053f;
	  void Free(float Side, float Dist, double Now);
	  void Row(bool bBoss, int32 Id, double Now);
}

UCLASS()
class NEXUSUE_API UDsBoom : public USpringArmComponent
{
	GENERATED_BODY()
public:
	UDsBoom(const FObjectInitializer& I) : Super(I) {}
	  void Turn(float InYaw, float InPitch) { Mouse.X += InYaw; Mouse.Y += InPitch; } void Push(float X, float Y) { Stick = FVector2D(X, Y); }
	  void Behind() { bAsk = true; }
	  double Near() const { return bOn ? Dist : 4.5; }
	FString Say() const;
protected:
	virtual void UpdateDesiredArmLocation(bool bDoTrace, bool bDoLocationLag, bool bDoRotationLag, float DeltaTime) override;
private:
	  struct FAim { uint32 Who = 0; FVector At = FVector::ZeroVector, Base = FVector::ZeroVector; bool bBoss = false;   double Height = 1.55, Dist = 4.5, Up = 0, Shift = 0.6; };
	  struct FHint { double Da = 0, Dv = 0, Ha = 0, Hv = 0; };
	  void Step(const FVector& P, double Facing, double Lens, double Wide, double Dt, double Now, const FAim& Aim, const FHint& Hint, const FVector2D* Given);
	  double Reach(const FVector& A, const FVector& B, double Rad, FVector* Normal = nullptr, FVector* Point = nullptr, bool bBack = false) const;
	  FHint Hints(const class ADsPlayer* P, const FVector& G); int32 Held = 0; FVector HeldAt = FVector::ZeroVector, HeldEye = FVector::ZeroVector;
	  void Escape(double Rad, double Dt, bool bFree);   void Ahead(const FVector& O0, const FVector& S0, double Rad, double Dt);
	FVector2D Mouse = FVector2D::ZeroVector, Stick = FVector2D::ZeroVector; bool bAsk = false; uint32 AimWas = 0; FRotator Told = FRotator::ZeroRotator; bool bTold = false; FVector Stood = FVector::ZeroVector;

	bool bOn = false, bSteer = false, bArmed = false, bReset = false;
	FVector Me = FVector::ZeroVector, Raw = FVector::ZeroVector, RawWas = FVector::ZeroVector, O = FVector::ZeroVector, D = FVector::ZeroVector, E = FVector::ZeroVector, F = FVector::ZeroVector, S = FVector::ZeroVector, At = FVector::ZeroVector;
	FVector Right = FVector::ZeroVector, Front = FVector::ZeroVector, Dolly = FVector::ZeroVector, DollyTo = FVector::ZeroVector, AimRel = FVector::ZeroVector;
	double Pitch = 0  , Yaw = 0  , Kept = 0  , FadeF = 0  , Swing = 4  , Dist = 4.5  , Full = 4.5  , Want = 4.5  , Pivot = 1.42  , Shift = 0.6  , Zoom = -1  , Lowest = -0.69  , Rigid = 0  , RigidFor = 0  , Ramp = 0  ;
	double Speed = 0  , Turned = 0  , RateMe = 0.1  , RateF = 0.1  , ResetPitch = 0  , ResetYaw = 0  , ResetFor = 0  ;
};
