#include "DsGuest.h"
#include "DsData.h"
#include "DsField.h"
#include "DsForm.h"
#include "DsMagic.h"
#include "DsNet.h"
#include "DsOnline.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

void FDsTrail::Add(double At, const FVector& P, double Yaw)
{
	FDsStep S; S.At = At; S.Pos = P; S.Yaw = Yaw; int32 i = L.Num(); while (i > 0 && L[i - 1].At > At) --i; if (i > 0 && At - L[i - 1].At < 1e-4) return; if (i == 0 && L.Num() > 3) return; L.Insert(S, i); if (L.Num() > 48) L.RemoveAt(0);
}

bool FDsTrail::Now(double T, FVector& P, double& Y) const
{
	if (!L.Num()) return false; int32 i = L.Num() - 1; while (i > 0 && L[i].At > T) --i; const FDsStep& A = L[i]; P = A.Pos; Y = A.Yaw; auto Near = [](const FDsStep& X, const FDsStep& Z) { return FVector::DistSquared(X.Pos, Z.Pos) < FMath::Square(FMath::Max(250.0, 1600 * (Z.At - X.At))); };
	if (T <= A.At) return true;
	if (i + 1 < L.Num())
	{
		const FDsStep& B = L[i + 1]; const double H = FMath::Max(1e-4, B.At - A.At), U = FMath::Clamp((T - A.At) / H, 0.0, 1.0); Y = A.Yaw + FRotator::NormalizeAxis(B.Yaw - A.Yaw) * U; if (!Near(A, B)) { if (U > 0.5) P = B.Pos; return true; }
		const FVector V = (B.Pos - A.Pos) / H; auto Slope = [this, &Near, &V](int32 k) { if (k <= 0 || k + 1 >= L.Num() || !Near(L[k - 1], L[k]) || !Near(L[k], L[k + 1])) return V; const FVector M = (L[k + 1].Pos - L[k - 1].Pos) / FMath::Max(1e-4, L[k + 1].At - L[k - 1].At); return M.GetClampedToMaxSize(V.Size() * 2); };
		const FVector Ma = Slope(i) * H, Mb = Slope(i + 1) * H; const double U2 = U * U, U3 = U2 * U; P = A.Pos * (2 * U3 - 3 * U2 + 1) + Ma * (U3 - 2 * U2 + U) + B.Pos * (3 * U2 - 2 * U3) + Mb * (U3 - U2); return true;
	}
	if (i > 0 && Near(L[i - 1], A)) { const double U = FMath::Clamp(T - A.At, 0.0, 0.2); P = A.Pos + (A.Pos - L[i - 1].Pos) / FMath::Max(1e-3, A.At - L[i - 1].At) * (U - U * U * 2.5); } return true;
}

bool FDsTrail::Show(double T, FVector& P, double& Y)
{
	if (!Now(T, P, Y)) return false; const bool bG = L.Num() && T > L.Last().At + 0.02; const double Dt = ShownAt < 0 ? 0 : FMath::Clamp(T - ShownAt, 0.0, 0.1); if (bGuess && !bG && ShownAt >= 0) { Err = Shown - P; if (Err.SizeSquared() > 250 * 250) Err = FVector::ZeroVector; } bGuess = bG; Err *= FMath::Exp(-14 * Dt); if (!bG) P += Err; Shown = P; ShownAt = T; return true;
}

void FDsLag::Heard(double Late)
{
	Late = FMath::Clamp(Late, -0.05, 1.5); if (!bSet) { bSet = true; Mean = Late; Dev = 0.015; D = Late + 0.09; return; } const double Off = Late - Mean; Mean += Off * 0.06; Dev += (FMath::Abs(Off) - Dev) * (FMath::Abs(Off) > Dev ? 0.12 : 0.03);
}

void FDsLag::Step(double Dt, double Gap) { const double Aim = FMath::Clamp(Mean + 2.5 * Dev + Gap * 1.4 + 0.006, 0.045, 0.6); if (FMath::Abs(Aim - D) > 0.4) D = Aim; else D += FMath::Clamp(Aim - D, -0.04 * Dt, 0.18 * Dt); }

bool FDsSnap::Read(FDsPack& K) { Pos = K.GV3(); Yaw = K.GAng(); Key = int32(K.GU32()); Held = int32(K.GU32()); Nr = uint16(K.GU16()); T = K.GF(0, 600); Rate = K.GF(0, 4); F = uint8(K.GU8()); Hp = K.GF(0, 9999); Most = K.GF(1, 9999); Stam = K.GF(-60, 999); return !K.bBad; }

ADsGuest::ADsGuest(const FObjectInitializer& I) : Super(I) { AutoPossessPlayer = EAutoReceiveInput::Disabled; AutoPossessAI = EAutoPossessAI::Disabled; }

void ADsGuest::BeginPlay()
{
	ADsFighter::BeginPlay(); if (Camera) Camera->SetActive(false); TInlineComponentArray<UPointLightComponent*> L(this); for (UPointLightComponent* C : L) C->SetVisibility(false); if (Boom) Boom->SetComponentTickEnabled(false);
	Setup(TEXT("knight")); bPerson = true; bLed = true; Hp = HpMax = ShownHp = 500; Stam = StamMax = 100; UCharacterMovementComponent* M = GetCharacterMovement(); M->SetMovementMode(MOVE_None); M->GravityScale = 0; GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap); SetActorHiddenInGame(true);
}

FString ADsGuest::Looks(const ADsPlayer* P)
{
	const FDsSave& S = Ds::Save; FString T = FString::Printf(TEXT("%d;%d;%d;%d,%d,%d,%d;%d,%d;%d"), S.Gender, S.Voice, S.Walk, S.Arm[0], S.Arm[1], S.Arm[2], S.Arm[3], S.R[S.CR], S.L[S.CL], P && P->bTwo ? 1 : 0); T += TEXT(";"); for (int32 k = 0; k < 8; ++k) T += FString::Printf(TEXT("%d,"), S.Stat[k]); T += FString::Printf(TEXT(";%d,%d;"), S.Ring[0], S.Ring[1]); return T + S.Face.Text();
}

void ADsGuest::Look(const FString& Text)
{
	if (Text == Worn || Text.Len() > 6000) return; TArray<FString> F; FString More = Text; for (int32 k = 0; k < 8; ++k) { FString A, B; if (!More.Split(TEXT(";"), &A, &B)) return; F.Add(A); More = B; } Worn = Text;
	auto N = [](const FString& S, int32 Lo, int32 Hi) { return FMath::Clamp(FCString::Atoi(*S), Lo, Hi); }; auto Two = [](const FString& S) { TArray<FString> L; S.ParseIntoArray(L, TEXT(",")); L.SetNum(FMath::Max(L.Num(), 8)); return L; };
	Theirs = FDsSave(); Theirs.bStarted = true; Theirs.Gender = N(F[0], 0, 1); Theirs.Voice = N(F[1], 0, 20); Theirs.Walk = N(F[2], 0, 1); const TArray<FString> A = Two(F[3]), W = Two(F[4]), St = Two(F[6]), Rg = Two(F[7]);
	for (int32 k = 0; k < 4; ++k) { const int32 I = FCString::Atoi(*A[k]); const FDsArm* X = Ds::Arm.Find(I); Theirs.Arm[k] = X && X->Slot == k ? I : 0; } const int32 R = FCString::Atoi(*W[0]), L = FCString::Atoi(*W[1]); Theirs.R[0] = Ds::Wep.Contains(R) ? R : 0; Theirs.L[0] = Ds::Wep.Contains(L) ? L : 0; Theirs.CR = Theirs.CL = 0;
	for (int32 k = 0; k < 8; ++k) Theirs.Stat[k] = N(St[k], 1, 99); for (int32 k = 0; k < 2; ++k) { const int32 I = FCString::Atoi(*Rg[k]); Theirs.Ring[k] = Ds::Ring.Contains(I) ? I : 0; } FDsFace V; if (More.Len() && V.Read(More)) { V.Tone = FMath::Clamp(V.Tone, 0, 14); Theirs.Face = V; }
	bTwo = N(F[5], 0, 1) != 0; const float H = Hp, Hm = HpMax, S = Stam, Sm = StamMax; { FDsBorrow Lent(Theirs); Dress(); } Hp = H; HpMax = Hm; Stam = S; StamMax = Sm; TeamType = Side == 0 ? 1 : Side == 1 ? 2 : 3; Team = 10; bReady = true; if (FormAs > 0) Pale();
}

void ADsGuest::Pale()
{
	Forget(this); SetActorEnableCollision(false); Pane = DsForm::Ghost(FormAs, Glow); if (!Pane) return; TInlineComponentArray<UMeshComponent*> L(this);
	for (UMeshComponent* C : L) { if (!C->IsA<USkeletalMeshComponent>() && C != RHand && C != LHand) continue; C->SetOverlayMaterial(Pane); C->SetCastShadow(false); C->bVisibleInRayTracing = false; C->MarkRenderStateDirty(); if (UStaticMeshComponent* S = ::Cast<UStaticMeshComponent>(C)) S->SetForceDisableNanite(true); }
}

void ADsGuest::Fade(float K) { constexpr float Share = 0.42f; Glass(FMath::Max(0.002f, Share * K)); if (Pane) Pane->SetVectorParameterValue(TEXT("Col"), Glow * (DsForm::Shining() * K / Share)); }

uint8 ADsGuest::Marks(const ADsPlayer* P) { return (P->Parrying() ? 64 : 0) | (P->bLoopCur ? 1 : 0) | (P->bDead ? 2 : 0) | (P->Harmless() || P->bComing ? 4 : 0) | (P->bTwo ? 8 : 0) | (P->Upper.Seq && P->UpperW > 0.5f && P->Guarding() ? 16 : 0) | (P->IsHidden() ? 32 : 0); }

void ADsGuest::Write(const ADsPlayer* P, FDsPack& K, uint8 More)
{
	static int32 Last = -2; static float Then = 0; static uint16 Nr = 0; const float T = P->Now(); if (P->Cur != Last || (!P->bLoopCur && T + 0.02f < Then)) ++Nr; Last = P->Cur; Then = T;
	K.V3(P->GetActorLocation()); K.Ang(P->GetActorRotation().Yaw); K.U32(uint32(P->Cur)); K.U32(uint32(P->CurHeld)); K.U16(Nr); K.F(T); K.F(P->Layers.Num() ? P->Layers.Last().Rate : 1);
	K.U8(Marks(P) | More); K.F(P->Hp); K.F(P->HpMax); K.F(P->Stam);
}

double ADsGuest::View() const { return FormAs > 0 ? FPlatformTime::Seconds() - Behind : DsOnline::Time() - Lag.D; }

void ADsGuest::State(const FDsSnap& S)
{
	Way.Add(S.At, S.Pos, S.Yaw); Hp = FMath::Min(S.Hp, S.Most); HpMax = S.Most; Stam = S.Stam; if (!bSeen) { bSeen = true; SetActorLocationAndRotation(S.Pos, FRotator(0, S.Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics); }
	int32 i = Next.Num(); while (i > 0 && Next[i - 1].At > S.At) --i; Next.Insert(S, i); if (Next.Num() > 60) Next.RemoveAt(0);
}

void ADsGuest::Act(const FDsSnap& S, double Past)
{
	const uint8 F = S.F; bEvades = (F & 4) != 0; SetActorHiddenInGame((F & 32) != 0 || !bReady); const bool bLoop = (F & 1) != 0; const float T = S.T + (bLoop ? 0.f : float(FMath::Clamp(Past, 0.0, 0.3)) * S.Rate);
	if (S.Nr != Moves || S.Key != Cur || bLoop != bLoopCur) { Moves = S.Nr; HeldKey = S.Held; const int32 Real = Set && Set->Contains(S.Held) ? S.Held : S.Key; if (Set && Set->Contains(Real)) { HeldKey = Real; Play(S.Key, bLoop ? 0.18f : 0.1f, bLoop, S.Rate, bLoop ? 0 : FMath::Min(T, 0.5f)); Mv = nullptr; bBusy = !bLoop; } HeldKey = -1; }
	else if (Layers.Num()) { Layers.Last().Rate = S.Rate; const double Off = T - Layers.Last().T; if (!bLoop && Layers.Last().Seq && T < Layers.Last().Seq->GetPlayLength()) { if (FMath::Abs(Off) > 0.25) Layers.Last().T = T; else if (FMath::Abs(Off) > 0.02) Layers.Last().T += Off * 0.15; } }
	const bool bG = (F & 16) != 0; if (bG && Set) { const FDsWep* L = Ds::Wep.Find(Theirs.L[0]); const TObjectPtr<UAnimSequence>* G = Set->Find(L && L->Mot == 47 && Set->Contains(3) ? 3 : 1); if (G && Upper.Seq != G->Get()) { Upper = FDsLayer(); Upper.Seq = G->Get(); Upper.bLoop = true; } } bGuard = bG;
	if ((F & 2) && !bDead && !FormAs) Die(nullptr);
}

void ADsGuest::Tick(float Dt)
{
	ADsFighter::Tick(Dt); if (!FormAs) Lag.Step(Dt, 1 / 30.0); UpperW = FMath::FInterpTo(UpperW, bGuard && !Busy() && !bDead ? 1.f : 0.f, Dt, 12); const double At = View(); int32 n = 0; while (n < Next.Num() && Next[n].At <= At) ++n; if (n) { for (int32 i = 0; i + 1 < n; ++i) if (Next[i].Nr != Next[i + 1].Nr) Act(Next[i], At - Next[i].At); const FDsSnap S = Next[n - 1]; Next.RemoveAt(0, n); Act(S, At - S.At); }
	FVector P; double Y; if (bDead || !Way.Show(At, P, Y)) return; GetCharacterMovement()->Velocity = Dt > 0 ? (P - GetActorLocation()) / Dt : FVector::ZeroVector; SetActorLocationAndRotation(P, FRotator(0, Y, 0), false, nullptr, ETeleportType::None);
}

void ADsGuest::Take(const FDsBlow& B, ADsFighter* From, const FVector& Where)
{
	if (bDead || bEvades || FormAs || !From) return; if (!From->IsPlayerControlled()) { if (!B.bShot && !::Cast<ADsGuest>(From)) DsOnline::Seen(this, B); return; } DsOnline::Strike(this, B, Where); LastHurt = GetWorld()->GetTimeSeconds(); From->HitLanded(this, bGuard); ADsField::Struck(this, From, B.Kind.Len() || B.bShot ? B.Kind : From->Kind(), Where, From->GetActorLocation(), bGuard);
}

void ADsGuest::Die(ADsFighter* By) { if (bDead) return; ADsFighter::Die(By); SetLifeSpan(12); }
FString ADsGuest::Kind() const { FDsSave& T = const_cast<ADsGuest*>(this)->Theirs; FDsBorrow Lent(T); return ADsPlayer::Kind(); }
int32 ADsGuest::Made() const { FDsSave& T = const_cast<ADsGuest*>(this)->Theirs; FDsBorrow Lent(T); return ADsPlayer::Made(); }
FString ADsGuest::WallSound(const FString& On) const { FDsSave& T = const_cast<ADsGuest*>(this)->Theirs; FDsBorrow Lent(T); return ADsPlayer::WallSound(On); }
