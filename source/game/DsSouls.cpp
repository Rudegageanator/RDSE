#include "DsSouls.h"
#include "DsField.h"
#include "DsPlayer.h"
#include "DsSound.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"

struct FSoulKey { float T; FVector P; float W, H; FVector3f C; }; struct FSoulPath { bool bLeft; TArray<FSoulKey> K; };
static const TArray<FSoulPath>* Paths(int32 Kind)
{
	static TArray<FSoulPath> All[2]; static bool b = false;
	if (!b) { b = true; TArray<FString> L; FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/souls.txt"))); for (const FString& S : L) { TArray<FString> W; S.ParseIntoArray(W, TEXT(" ")); if (W.Num() < 12) continue; int32 I = 0; auto F = [&]() { return I < W.Num() ? FCString::Atof(*W[I++]) : 0.f; }; const int32 Kd = F(); FSoulPath P; P.bLeft = F() < 0.5f; const int32 N = F(); for (int32 k = 0; k < N; ++k) { FSoulKey Q; Q.T = F(); Q.P.X = F(); Q.P.Y = F(); Q.P.Z = F(); Q.W = F(); Q.H = F(); Q.C.X = F(); Q.C.Y = F(); Q.C.Z = F(); P.K.Add(Q); } if (P.K.Num() > 1) All[Kd & 1].Add(P); } }
	return &All[Kind];
}

ADsSouls::ADsSouls() { PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.TickGroup = TG_PostUpdateWork; RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); M = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Wisps")); M->SetupAttachment(RootComponent); M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->CastShadow = false; }

void ADsSouls::Fly(ADsPlayer* To, const FVector& From)
{
	if (!To) return; DsSound::Cue(To, TEXT("mg_soul_collection"), FVector::ZeroVector, To->GetMesh()); ADsSouls* S = To->GetWorld()->SpawnActor<ADsSouls>(); if (!S) return; S->Who = To; S->Src = From; S->bLeft = FMath::RandBool();
	if (UMaterialInterface* Mt = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ds/fxp/M_fxp_self.M_fxp_self"))) { UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Mt, S); if (UTexture2D* T = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Ds/fxp/T_gradient_circle_pfx.T_gradient_circle_pfx"))) D->SetTextureParameterValue(TEXT("Tex"), T); D->SetVectorParameterValue(TEXT("Grid"), FLinearColor(1, 1, 0, 1)); D->SetScalarParameterValue(TEXT("Soft"), 1); S->M->SetMaterial(0, D); }
}

void ADsSouls::Tick(float Dt)
{
	Super::Tick(Dt); T += Dt; ADsPlayer* P = Who.Get(); const APlayerController* PC = GetWorld()->GetFirstPlayerController(); if (!P || !PC || !PC->PlayerCameraManager || T > 1.85f) { Destroy(); return; }

	constexpr int32 NW = 4000, NE = 100, N = NW + NE; const FVector Head = P->GetMesh()->DoesSocketExist(TEXT("Head")) ? P->GetMesh()->GetSocketLocation(TEXT("Head")) : P->GetActorLocation() + FVector(0, 0, 65);
	FVector X = Src - Head; if (X.IsNearlyZero()) X = P->GetActorForwardVector(); X.Normalize(); const FVector Y = FVector::CrossProduct(FVector::UpVector, X).GetSafeNormal(), Z = FVector::CrossProduct(X, Y); const FVector Eye = PC->PlayerCameraManager->GetCameraLocation(); SetActorLocation(Head);
	TArray<FVector> V, No; TArray<FVector2D> A, B, C, D; V.SetNumZeroed(N * 4); No.Init(FVector::UpVector, N * 4); A.SetNumZeroed(N * 4); B = A; C = A; D = A; int32 J = 0;
	for (int32 I = 0; I < N; ++I)
	{
		const bool bE = I >= NW; const TArray<FSoulPath>& Ps = *Paths(bE); if (!Ps.Num()) break; FRandomStream R(I * 7919 + 17 + GetUniqueID()); const float Part = bE ? (I - NW + 0.5f) / NE : (I + 0.5f) / NW;

		float U = Part; for (int32 k = 0; k < 4; ++k) U -= (U * U * (3 - 2 * U) - Part) / FMath::Max(0.15f, 6 * U * (1 - U)); U = FMath::Clamp(U, 0.f, 1.f); const float Age = T - U * (bE ? 1.f : 0.75f); if (Age < 0 || Age > 0.74f) continue;
		const FSoulPath* Q = nullptr; for (int32 k = 0, s = R.RandRange(0, Ps.Num() - 1); k < Ps.Num(); ++k) { const FSoulPath& W = Ps[(s + k) % Ps.Num()]; if (bE || W.bLeft == bLeft) { Q = &W; break; } } if (!Q) Q = &Ps[0];
		int32 K = 0; while (K + 2 < Q->K.Num() && Q->K[K + 1].T < Age) ++K; const FSoulKey& a = Q->K[K]; const FSoulKey& b = Q->K[K + 1]; const float F = FMath::Clamp((Age - a.T) / FMath::Max(0.001f, b.T - a.T), 0.f, 1.f), Left = 1 - Age / 0.75f;
		const FVector Of(R.FRandRange(-16, 16), R.FRandRange(-20, 20), R.FRandRange(-20, 20)); auto W = [&](const FVector& p) { return X * p.X + Y * p.Y + Z * p.Z; }; const FVector At = W(FMath::CubicInterp(a.P, (b.P - (K ? Q->K[K - 1].P : a.P)) * 0.5f, b.P, ((K + 2 < Q->K.Num() ? Q->K[K + 2].P : b.P) - a.P) * 0.5f, F) + Of * Left); FVector Di = W(b.P - a.P).GetSafeNormal(); if (Di.IsZero()) Di = X;
		const FVector To = (Eye - Head - At).GetSafeNormal(); FVector Sd = FVector::CrossProduct(Di, To).GetSafeNormal(); const FVector Hx = Di * FMath::Lerp(a.H, b.H, F) * 0.5f, Wx = Sd * FMath::Lerp(a.W, b.W, F) * 0.5f; FVector3f Co = FMath::Lerp(a.C, b.C, F) * ADsField::Self * (bE ? 1.f : 10000.f / NW); const float Mx = Co.GetMax(); if (Mx > ADsField::Cap) Co *= ADsField::Cap / Mx;
		for (int32 c = 0; c < 4; ++c) { const int32 q = J * 4 + c; const bool r = c == 1 || c == 2, d = c >= 2; V[q] = At + (r ? Wx : -Wx) + (d ? -Hx : Hx); A[q] = FVector2D(r, d); B[q] = FVector2D(0, 1); C[q] = FVector2D(Co.X, Co.Y); D[q] = FVector2D(Co.Z, 1); } ++J;
	}
	static const TArray<FColor> NoC; static const TArray<FProcMeshTangent> NoT;
	if (!bMade) { bMade = true; TArray<int32> Ix; for (int32 I = 0; I < N; ++I) Ix.Append({ I * 4, I * 4 + 1, I * 4 + 2, I * 4, I * 4 + 2, I * 4 + 3 }); M->CreateMeshSection(0, V, Ix, No, A, B, C, D, NoC, NoT, false); } else M->UpdateMeshSection(0, V, No, A, B, C, D, NoC, NoT);
}
