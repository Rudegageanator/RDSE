#include "DsBoom.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "DsLock.h"
#include "DsMenu.h"
#include "DsPeople.h"
#include "DsPlayer.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace DsBoomView
{
	static float GSide = -1, GDist = -1; static double GSet = -9; static int32 GRow[2] = { -1, -1 }; static double GAsk[2] = { -9, -9 };
	void Free(float Side, float Dist, double Now) { GSide = Side; GDist = Dist; GSet = Now; UE_LOG(LogTemp, Display, TEXT("Ds: the level asks for the camera %.1f m to the side, %.1f m away"), Side, Dist); }
	void Row(bool bBoss, int32 Id, double Now) { GRow[bBoss ? 1 : 0] = Id; GAsk[bBoss ? 1 : 0] = Now; }

	static double Low(bool bBoss, double Now)
	{
		const int32 K = bBoss ? 1 : 0; if (GRow[K] < 0 || FMath::Abs(Now - GAsk[K]) > 1) return -40;
		for (const int32 X : { 2020, 3010, 3020, 3030, 3110, 5010, 5020, 6010, 6020, 8010 }) if (GRow[K] == X) return -20; return -40;
	}

	static bool Narrow(double Now) { return GSide >= 0 && FMath::Abs(Now - GSet) < 15; }

	static void Clean(double Now) { if (Now < GSet) { GSide = GDist = -1; GSet = -9; } for (int32 K = 0; K < 2; ++K) if (Now < GAsk[K]) { GRow[K] = -1; GAsk[K] = -9; } }
}

static constexpr double DsDeg = UE_DOUBLE_PI / 180;
static FVector ToGame(const FVector& U) { return FVector(U.X, U.Z, U.Y) / 100; }
static FVector ToUe(const FVector& G) { return FVector(G.X, G.Z, G.Y) * 100; }
static FVector LookOf(double P, double Y) { const double C = FMath::Cos(P); return FVector(FMath::Sin(Y) * C, -FMath::Sin(P), FMath::Cos(Y) * C); }
static double PitchOf(const FVector& V) { return -FMath::Atan2(V.Y, FMath::Sqrt(V.X * V.X + V.Z * V.Z)); }
static double YawOf(const FVector& V) { return FMath::Atan2(V.X, V.Z); }
static FVector LevelOf(const FVector& V) { return FVector(V.X, 0, V.Z).GetSafeNormal(); }
static FVector RotY(const FVector& V, double A) { const double C = FMath::Cos(A), S = FMath::Sin(A); return FVector(V.X * C + V.Z * S, V.Y, V.Z * C - V.X * S); }

static FVector RightOf(const FVector& Fw) { return FVector(-Fw.Z, 0, Fw.X); }
static double Wrap(double A) { return FMath::UnwindRadians(A); }

static FVector OnBall(const FVector& D, const FVector& V, const FVector& O, double R) { const FVector N = V.GetSafeNormal(), X = D - O; const double B = X | N, C = X.SizeSquared() - R * R, K = B * B - C; return D + N * (K > 0 ? FMath::Sqrt(K) - B : 0); }

static FVector StartOf(double Rad, const FVector& Eye, const FVector& O) { const FVector V = Eye - O; const double L = FMath::Sqrt(V.X * V.X + V.Y * V.Y * 0.25 + V.Z * V.Z); return L > 1e-5 ? O + V * (FMath::Max(0., 0.34 - Rad) / L) : O; }

double UDsBoom::Reach(const FVector& A, const FVector& B, double Rad, FVector* Normal, FVector* Point, bool bBack) const
{
	const FVector To = ToUe(B); FVector From = ToUe(A); const FVector Way = To - From; const double L = Way.Size(); if (L < 0.1) return 1; const FVector N = Way / L; double T = 1;

	FHitResult H; FCollisionQueryParams Q(SCENE_QUERY_STAT(DsBoom), false, GetOwner()); FCollisionResponseParams R; R.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore); const FCollisionShape Ball = FCollisionShape::MakeSphere(Rad * 100);
	bool bHit = GetWorld()->SweepSingleByChannel(H, From, To, FQuat::Identity, ProbeChannel, Ball, Q, R);
	if (bHit && H.bStartPenetrating && (N | H.Normal) > -0.05)
	{ const double Off = H.PenetrationDepth + 2; bHit = Off < L && GetWorld()->SweepSingleByChannel(H, From + N * Off, To, FQuat::Identity, ProbeChannel, Ball, Q, R); if (bHit) H.Time = (Off + H.Time * (L - Off)) / L; }
	if (bHit) { T = H.bStartPenetrating ? 0 : H.Time; if (Normal) *Normal = FVector(H.ImpactNormal.X, H.ImpactNormal.Z, H.ImpactNormal.Y); if (Point) *Point = ToGame(H.ImpactPoint); }
	if (bBack && T > 0)
	{
		const FVector C = From + Way * T; double Near = L * T; FVector At0 = C;
		for (int32 i = 0; i < 6; ++i)
		{
			if (!GetWorld()->LineTraceSingleByChannel(H, At0, From, ProbeChannel, Q, R)) break;
			if (!H.bStartPenetrating) Near = FMath::Min(Near, FMath::Max(FVector::Dist(H.ImpactPoint, From) - Rad * 100, 0.));
			At0 = H.bStartPenetrating ? At0 - N * 10 : H.ImpactPoint - N * 2; if (((At0 - From) | N) < 5) break;
		}
		T = FMath::Min(T, Near / L);
	}
	return T;
}

void UDsBoom::Escape(double Rad, double Dt, bool bFree)
{
	const double N = Dt * 30; bool bPush = false;
	if (!bFree) bArmed = false;
	else
	{
		const FVector Dr = LevelOf(F - Raw), A0 = Raw + RotY(Dr, 90 * DsDeg) * 0.34, B0 = Raw + RotY(Dr, -90 * DsDeg) * 0.34; FVector Na, Nb, Pa, Pb;
		const double Fa = Reach(A0, A0 + RotY(Dr, 5 * DsDeg) * 2, 0.01, &Na, &Pa), Fb = Reach(B0, B0 + RotY(Dr, -5 * DsDeg) * 2, 0.01, &Nb, &Pb); const bool a = Fa < 1, b = Fb < 1;
		if (!a && !b) bArmed = true;
		else if (a != b)
		{
			const FVector Nn = a ? Na : Nb, Pp = a ? Pa : Pb, Q0(Raw.X, O.Y, Raw.Z);
			if (((Q0 - Pp) | Nn) * ((At - Pp) | Nn) < 0)
			{
				FVector Q = Q0, Mv = Raw - RawWas; Mv.Y = 0; if (Mv.SizeSquared() > 1e-10) Q = Q0 + Mv.GetSafeNormal() * Reach(Q0, Q0 + Mv.GetSafeNormal(), 0.34 * 0.95);
				bPush = true; for (int32 i = 0; i < 5 && bPush; ++i) { const FVector Dn(0, -0.3 * i, 0); bPush = Reach(Q + Dn, At + Dn, Rad) < 1; }
				if (bPush) { const double Fr = a ? Fa : Fb; Speed += (a ? -1 : 1) * 60 * DsDeg * (Fr > 0.5 ? FMath::Clamp(1.5 - Fr, 0., 1.) : 1.) * FMath::Min(1., N); }
			}
		}
	}
	if (!bArmed) { Speed = 0; bPush = false; }
	if (Speed != 0)
	{
		if (bPush) { Speed = FMath::Clamp(Speed, -240 * DsDeg, 240 * DsDeg); Turned = 0; } else if (Turned >= 30 * DsDeg) { Speed *= FMath::Pow(0.55, N); if (FMath::Abs(Speed) < DsDeg) Speed = 0; }
		const double Tn = Speed * Dt; Turned += FMath::Abs(Tn); F = Raw + RotY(F - Raw, Tn); E = D + (F - D).GetSafeNormal() * Swing;
	}
	if (bPush) RateMe = RateF = 0.15; else { const double K = 1 - FMath::Pow(1 - RateMe, N); RateMe += (0.1 - RateMe) * K; RateF += (0.1 - RateF) * K; }
}

void UDsBoom::Ahead(const FVector& O0, const FVector& S0, double Rad, double Dt)
{
	if (Zoom < 0) Zoom = Full; double M = Full; const FVector Vo = O - O0, Vs = S - S0;
	if (Vo.SizeSquared() > 1e-10 || Vs.SizeSquared() > 1e-10) for (int32 i = 1; i <= 8; ++i)
	{
		const double K = i * 0.75 / (8 * Dt); const FVector Oi = O + Vo * K, Si = S + Vs * K, To = Oi + (Si - Oi).GetSafeNormal() * M, From = StartOf(Rad, Si, Oi); const double T = Reach(From, To, Rad); if (T < 1) M = FMath::Min(M, (From + (To - From) * T - Oi).Size());
	}
	Zoom += (M - Zoom) * (1 - FMath::Pow(0.8, Dt * 30));
}

struct FDsVol { int32 Order; double Dist, Height; FVector C, R[3], Size, Fade; };
static const TArray<FDsVol>& DsVols(const UWorld* W)
{
	static TMap<FString, TArray<FDsVol>> All; if (!All.Num())
	{
		TArray<FString> Ls, V; FFileHelper::LoadFileToStringArray(Ls, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/camvol.txt"))); All.Add(TEXT("-"));
		for (const FString& L : Ls) { V.Reset(); L.ParseIntoArrayWS(V); if (V.Num() < 22) continue; auto At = [&V](int32 i) { return FVector(FCString::Atod(*V[i]), FCString::Atod(*V[i + 1]), FCString::Atod(*V[i + 2])); }; All.FindOrAdd(V[0]).Add({ FCString::Atoi(*V[1]), FCString::Atod(*V[2]), FCString::Atod(*V[3]), At(4), { At(7), At(10), At(13) }, At(16), At(19) }); }
		for (TPair<FString, TArray<FDsVol>>& X : All) X.Value.StableSort([](const FDsVol& A, const FDsVol& B) { return A.Order < B.Order; }); UE_LOG(LogTemp, Display, TEXT("Ds: places that move the camera: %d rows"), Ls.Num());
	}
	return All.FindOrAdd(Ds::ScopeOf(Ds::MapName(W)));
}
UDsBoom::FHint UDsBoom::Hints(const ADsPlayer* P, const FVector& G)
{
	FHint H; const FVector Q = G + FVector(0, 1.5, 0); auto Lay = [](double& A, double& V, double W, double To) { V = W * To + (1 - W) * V; A += (1 - A) * W; };
	for (const FDsVol& V : DsVols(GetWorld()))
	{
		double W = 1; const FVector L = Q - V.C; for (int32 i = 0; i < 3 && W > 0; ++i) { const double Edge = FMath::Max(FMath::Abs(V.Size[i]), 1e-3), X = FMath::Abs(L | V.R[i]) / Edge, Fd = FMath::Max(V.Fade[i], 0.01) / Edge; W = X > 0.5 ? 0 : FMath::Min(W, 1 - FMath::Clamp((X + Fd - 0.5) / Fd, 0., 1.)); }
		if (W > 0) { Lay(H.Da, H.Dv, W, V.Dist); if (V.Height > 0) Lay(H.Ha, H.Hv, W, V.Height); }
	}

	const int32 T = ADsTalk::Close(GetWorld(), P); if (T) { Held = T; HeldAt = G; HeldEye = At; } else if (Held && (FVector::DistSquared(G, HeldAt) >= 0.1 || FVector::DistSquared(At, HeldEye) >= 0.1)) Held = 0; if (Held) { H.Da = 1; H.Dv = Held == 2 ? 1.5 : 2.5; } return H;
}

void UDsBoom::Step(const FVector& P, double Facing, double Lens, double Wide, double Dt, double Now, const FAim& Aim, const FHint& Hint, const FVector2D* Given)
{
	constexpr double Highest = 70 * DsDeg, Third = 60; const double N = Dt * 30; auto R = [N](double A) { return 1 - FMath::Pow(1 - A, N); };
	const double H = FMath::Tan(Lens / 2) * 0.11, Rad = FMath::Max(0.05, FMath::Sqrt(H * H * (1 + Wide * Wide) + 0.11 * 0.11));
	const FVector2D Pad = Stick, Ms = Mouse; Stick = Mouse = FVector2D::ZeroVector; const bool bCut = !bOn, bLock = Aim.Who != 0, bCall = bAsk && !bLock && !bCut; bAsk = false; bOn = true;
	const bool bPad = Pad.SizeSquared() > 1e-6, bHand = !bPad && (Ms.SizeSquared() > 1e-10 || Given), bFree = !(bCut || bLock || bReset || bCall); const FVector O0 = O, S0 = S, Fw0 = D - S;

	const double High = Aim.Height * (1 - Hint.Ha) + Hint.Hv, Over = FMath::Max(High - 1.42, 0.), Side = DsBoomView::Narrow(Now) ? DsBoomView::GSide : 0.35, LowTo = (DsBoomView::Low(bLock && Aim.bBoss, Now) + 0.3 * Lens) * DsDeg; Want = DsBoomView::GDist > 0 && (DsBoomView::GSide < 0 || DsBoomView::Narrow(Now)) ? DsBoomView::GDist : Aim.Dist; const double There = Want * (1 - Hint.Da) + Hint.Dv;
	if (bCut) { Lowest = LowTo; DollyTo = Dolly = FVector(Side, Over, 0); Pivot = High - Over; Shift = Aim.Shift; Full = Dist = Want  ; Zoom = -1; AimWas = 0; Speed = Turned = Rigid = RigidFor = Ramp = 0; bArmed = bReset = bSteer = false; RateMe = RateF = 0.1; Swing = Want; }
	Lowest += (LowTo - Lowest) * R(0.1); DollyTo += (FVector(Side, Over, 0) - DollyTo) * R(0.1); Pivot += (High - Over - Pivot) * R(0.1); Shift += (Aim.Shift - Shift) * R(0.1); Full += (There - Full) * R(0.1); Dist += ((Zoom > 0 ? FMath::Min(Zoom, Full) : Full) - Dist) * R(0.1);
	if (bLock) { const FVector Rel = Aim.At - Aim.Base + FVector(0, Aim.Up, 0); if (Aim.Who != AimWas) AimRel = Rel; else AimRel += (Rel - AimRel) * R(0.05); } AimWas = Aim.Who;

	const FVector MeWas = bCut ? P : Me; RawWas = Raw; Me = bCut ? P : FVector(Me + (P - Me) * R(RateMe)); Raw = P + FVector(0, Pivot, 0); if (bCut) RawWas = Raw; O = Me + FVector(0, Pivot, 0); const FVector Go = Me - MeWas, AimAt = Aim.Base + AimRel;

	double Share = 1; if (bFree && bPad) { bSteer = true; FadeF = 0; Share = 0.3; } else if (!bFree || bHand || bSteer) { bSteer = false; FadeF = 1; } else { FadeF = FMath::Max(0., FadeF - Dt); Share = 0.3 + 0.7 * FadeF; }

	FVector Fw = bLock ? LevelOf(AimAt - O) : bCut ? LookOf(0, Facing) : LevelOf(Fw0); if (Fw.IsNearlyZero()) Fw = Front;
	if (bCut) { Front = Fw; Right = RightOf(Fw); } else { Dolly += (DollyTo - Dolly) * R(0.1); Right = (Right + (RightOf(Fw) - Right) * R(0.1)).GetSafeNormal(); Front = (Front + (Fw - Front) * R(0.1)).GetSafeNormal(); }
	D = O + Right * Dolly.X + Front * Dolly.Z + FVector(0, Dolly.Y, 0); E += Go * Share; F += Go * Share;

	if (bCut) { Pitch = Given ? Given->X : 0; Yaw = Given ? Given->Y : Facing; Kept = Pitch; E = D - LookOf(Pitch, Yaw); }
	else if (bLock)
	{
		const FVector A = AimAt - D, B = D - E; const double La = A.Size(), Half = 0.5 * Shift * Lens, Sn = FMath::Sin(Half) * B.Size(), K = R(0.3), W = FMath::Clamp((FMath::Abs(A.Y) - 0.5) / 1.5, 0., 1.);
		const double To = FMath::Clamp((La > Sn ? FMath::Asin(Sn / La) : 90 * DsDeg) + Half + PitchOf(A), FMath::Lerp(-40 * DsDeg, Lowest, W), FMath::Lerp(40 * DsDeg, Highest, W));
		const double P0 = PitchOf(B), Y0 = YawOf(B), Dp = Wrap(To - P0), Dy = Wrap(YawOf(A) - Y0), Ch = FMath::Sqrt(Dp * Dp + Dy * Dy), Sc = Ch <= 3 * DsDeg ? 0 : Ch * K <= 3 * DsDeg ? K * (1 - 3 * DsDeg / Ch) : K;
		Pitch = Wrap(P0 + Dp * Sc); Yaw = Wrap(Y0 + Dy * Sc); Kept = Pitch; bReset = false;
	}
	else
	{
		if (bCall) { bReset = true; ResetPitch = Kept; ResetYaw = Facing; ResetFor = 0.3; } else { Pitch = PitchOf(D - E); Yaw = YawOf(D - E); }
		if (bReset)
		{
			const double K = R(0.3); ResetFor = FMath::Max(0., ResetFor - Dt); Pitch = Kept = Wrap(Pitch + Wrap(ResetPitch - Pitch) * K); Yaw = Wrap(Yaw + Wrap(ResetYaw - Yaw) * K);
			if ((FMath::Abs(Wrap(Pitch - ResetPitch)) < DsDeg && FMath::Abs(Wrap(Yaw - ResetYaw)) < DsDeg) || ((bPad || bHand) && ResetFor <= 0)) bReset = false;
		}
	}

	if ((RigidFor -= Dt) <= 0) { RigidFor = 0; Rigid = FMath::Max(0., Rigid - Dt); }
	if (bFree)
	{
		if (bPad || bHand) { const FVector B = D - (bPad ? S : FVector(S + Go)); Pitch = PitchOf(B); Yaw = YawOf(B); }
		if (bPad)
		{
			const double s = DsOpt::Sens / 20., Slow = FMath::Lerp(80., 240., s * s) * DsDeg, Fast = FMath::Lerp(180., 500., s * s) * DsDeg, Down = -Pad.Y;
			if (Pad.Size() > 0.998 && FMath::Abs(Pad.X) > 0.5)
			{
				Ramp = Pad.X > 0 ? FMath::Min(1., FMath::Max(Ramp, 0.) + Dt / 0.6) : FMath::Max(-1., FMath::Min(Ramp, 0.) - Dt / 0.6); const double To = FMath::Min(1., FMath::Abs(Down) / FMath::Sin(Third * DsDeg)) * (Down > 0 ? Highest : Lowest);
				Yaw = Wrap(Yaw - FMath::Sign(Pad.X) * FMath::Lerp(Slow, Fast, FMath::Abs(Ramp)) * Dt); Pitch += (To - Pitch) * 0.06 * FMath::Min(1., N);
			}
			else { Ramp = 0; Pitch = Wrap(Pitch + Down * Slow * Dt); Yaw = Wrap(Yaw - Pad.X * Slow * Dt); }
		}
		else { Ramp = 0; if (bHand) { if (Given) { Pitch = Given->X; Yaw = Given->Y; } Pitch = Wrap(Pitch - Ms.Y * DsDeg); Yaw = Wrap(Yaw - Ms.X * DsDeg); } }
		Pitch = FMath::Clamp(Pitch, Lowest, Highest); if (bPad || bHand) { Kept = Pitch; Rigid = 1; RigidFor = 2; }
	}

	if (bFree) Pitch = Kept + Wrap(Pitch - Kept) * R(0.3); E = D - LookOf(Pitch, Yaw) * FMath::Max((E - D).Size(), 1e-6);
	if (!bCut) Swing = FMath::Max(0.5, (1 - FMath::Clamp(FMath::Abs(Go | RightOf(LevelOf(Fw0))) / (Dt * 60) / 0.3, 0.1, 0.99)) * (At - D).Size()); E = D + (E - D).GetSafeNormal() * Swing;
	F = OnBall(D, E - D, O, Want); Escape(Rad, Dt, bFree && !bPad && !bHand);

	if (bCut) S = F;
	else
	{
		auto Late = [&](double A) { return R(FMath::Min(1., A + (1 - A) * Rigid)); }; const double Kh = Late(bFree ? RateF : 0.4), Kv = Late(bFree ? 0.03 : 0.3), L0 = (S - D).Size(), L = L0 + ((F - D).Size() - L0) * (1 - FMath::Pow(0.6, Dt * 60));
		const FVector X = FVector(S.X + (F.X - S.X) * Kh, S.Y + (F.Y - S.Y) * Kv, S.Z + (F.Z - S.Z) * Kh) - D; S = X.Size() > 1e-5 ? FVector(D + X.GetSafeNormal() * L) : F;
	}
	const FVector Eye = O + (S - O).GetSafeNormal() * Dist, From = StartOf(Rad, S, O); At = From + (Eye - From) * Reach(From, Eye, Rad, nullptr, nullptr, true);
	if (!bCut) Ahead(O0, S0, Rad, Dt); Dist = (At - O).Size();
}

FString UDsBoom::Say() const
{
	const FVector A = ToUe(At), B = ToUe(O); return FString::Printf(TEXT("camera %.0f %.0f %.0f, %.2f m from the head at %.0f %.0f %.0f (%.2f wanted, %.2f ahead), pitch %.1f turn %.1f, stiff %.2f, swing %.2f, push %.0f, height %.2f, shift %.2f"),
		A.X, A.Y, A.Z, Dist, B.X, B.Y, B.Z, Full, Zoom, -Pitch / DsDeg, FRotator::NormalizeAxis(90 - Yaw / DsDeg), Rigid, Swing, Speed / DsDeg, Pivot + Dolly.Y, Shift);
}

void UDsBoom::UpdateDesiredArmLocation(bool bDoTrace, bool bDoLocationLag, bool bDoRotationLag, float DeltaTime)
{
	ADsPlayer* P = Cast<ADsPlayer>(GetOwner()); APlayerController* PC = P ? Cast<APlayerController>(P->GetController()) : nullptr; const UWorld* W = GetWorld();
	if (!PC || !W || !W->IsGameWorld() || DeltaTime <= 0) { if (!bOn) Super::UpdateDesiredArmLocation(false, false, false, DeltaTime); return; }

	const FVector Me0 = P->GetActorLocation() - FVector(0, 0, P->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.1); if (bOn && FVector::Dist(Me0, Stood) > 300) bOn = false; Stood = Me0;

	const FRotator C = PC->GetControlRotation(); const FVector2D Given(-FRotator::NormalizeAxis(C.Pitch) * DsDeg, (90 - C.Yaw) * DsDeg); const bool bGiven = bTold && (FMath::Abs(FRotator::NormalizeAxis(C.Yaw - Told.Yaw)) > 0.05 || FMath::Abs(FRotator::NormalizeAxis(C.Pitch - Told.Pitch)) > 0.05);
	double Lens = DsBoomView::Fov; if (P->Camera) Lens = P->Camera->FieldOfView; Lens = 2 * FMath::Atan(FMath::Tan(Lens * DsDeg / 2) * 9 / 16); FVector2D Vp(16, 9); if (UGameViewportClient* V = W->GetGameViewport()) V->GetViewportSize(Vp);
	DsBoomView::Clean(W->GetTimeSeconds()); FAim A; FVector Aa, Ab; A.Who = DsLock::Target(P, Aa, Ab, A.bBoss); if (A.Who) { A.At = ToGame(Aa); A.Base = ToGame(Ab); DsLock::Own(P, bOn ? (A.Base - D).Size() : 0, bOn && Full > 0 ? Dist / Full : 1, A.Height, A.Dist, A.Up, A.Shift); } const FVector G = ToGame(Me0);
	static const bool bLog = FParse::Param(FCommandLine::Get(), TEXT("CamLog")); static float Said = 0; static double Took = 0; static int32 Times = 0; const double T0 = bLog ? FPlatformTime::Seconds() : 0;
	Step(G, (90 - P->GetActorRotation().Yaw) * DsDeg, Lens, Vp.Y > 0 ? Vp.X / Vp.Y : 16. / 9, FMath::Min((double)DeltaTime, 0.05), W->GetTimeSeconds(), A, Hints(P, G), bGiven ? &Given : nullptr); if (bLog) { Took += FPlatformTime::Seconds() - T0; ++Times; }

	const FVector Fw = ToUe(D - S); const FRotator Rot = Fw.IsNearlyZero() ? Told : FRotator(Fw.Rotation().Pitch, Fw.Rotation().Yaw, 0); const FTransform Rel = FTransform(Rot, ToUe(At)).GetRelativeTransform(GetComponentTransform());
	RelativeSocketLocation = Rel.GetLocation(); RelativeSocketRotation = Rel.GetRotation(); UpdateChildTransforms(); PC->SetControlRotation(Rot); Told = PC->GetControlRotation(); bTold = true;
	if (bLog && (Said += DeltaTime) > 0.2f) { UE_LOG(LogTemp, Display, TEXT("Ds: CAM %s%s, %.3f ms a picture"), A.Who ? TEXT("locked, ") : TEXT(""), *Say(), Times ? 1000 * Took / Times : 0.); Said = 0; Took = 0; Times = 0; }
}
