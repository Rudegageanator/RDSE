#include "DsLook.h"
#include "DsPlayer.h"
#include "DsTables.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ReferenceSkeleton.h"
#include "UObject/UObjectIterator.h"

namespace
{
	struct FOwn { FVector At; float Lumen, Reach, Lo, Hi; bool bBelt, bGobo, bTurned; TArray<ADsLook::FPart> P; FLinearColor Col; };
	const TArray<FOwn>& Own()
	{

		static const TArray<FOwn> L = []
		{
			const TArray<ADsLook::FPart> Fit[4] = { { { 0.94f, 1.55f, 0.0645f, 1.14f }, { 0.90f, 8.53f, 0.314f, 0 }, { 0.26f, 1.72f, 0.721f, 0 } }, { { 0.9f, 0.6f, 1.0427f, 0 } }, { { 0.975f, 2.5f, 1.038f, 0 } }, { { 0.875f, 0.6f, 1.0535f, 0 } } };
			TArray<FOwn> A; for (const TArray<FString>& R : DsTables::Rows(TEXT("stage.txt")))
			{
				using namespace DsTables; if (R[0] != TEXT("own") || A.Num() > 3) continue; const int32 K = A.Num(); FOwn& O = A.AddDefaulted_GetRef();
				O.At = V(R, 1); O.Lumen = F(R, 4); O.Reach = F(R, 5); O.Lo = F(R, 6); O.Hi = F(R, 7); O.bBelt = K == 0; O.bGobo = F(R, 8) > 0; O.bTurned = F(R, 9) > 0; O.P = Fit[K]; O.Col = FLinearColor(F(R, 10), F(R, 11), F(R, 12));
			}
			return A;
		}();
		return L;
	}
	bool AtRest(const USkeletalMesh* M, const FName& Bone, FTransform& O)
	{
		if (!M) return false; const FReferenceSkeleton& R = M->GetRefSkeleton(); int32 i = R.FindBoneIndex(Bone); if (i == INDEX_NONE) return false;
		O = FTransform::Identity; for (; i != INDEX_NONE; i = R.GetParentIndex(i)) O = O * R.GetRefBonePose()[i]; return true;
	}
}

void ADsLook::Everybody(ULightComponent* C)
{

	const ADsLook* Lk = C ? Get(C->GetWorld()) : nullptr; const bool b2 = (Lk && Lk->bOwnGroup && C->IsA<UDirectionalLightComponent>()) || (C && C->LightingChannels.bChannel2); if (!C || !C->LightingChannels.bChannel0 || (C->LightingChannels.bChannel1 && C->LightingChannels.bChannel2 == b2)) return; if (C->IsRegistered()) C->SetLightingChannels(true, true, b2); else { C->LightingChannels.bChannel1 = true; C->LightingChannels.bChannel2 = b2; }
}

void ADsLook::Lantern(float Dt)
{
	static const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("OldGlow")); if (bOld || !bOwnFog) return; ADsPlayer* Me = Cast<ADsPlayer>(UGameplayStatics::GetPlayerPawn(this, 0)); if (!Me || !Me->GetMesh()) return;

	if ((LanClock -= Dt) <= 0) { LanClock = 0.5f; for (TObjectIterator<ULightComponent> I; I; ++I) if (I->GetWorld() == GetWorld() && I->IsRegistered() && !I->ComponentTags.Contains(TEXT("lantern"))) Everybody(*I); }
	if (LanOf.Get() != Me)
	{
		FTransform Hip; if (!AtRest(Me->GetMesh()->GetSkeletalMeshAsset(), TEXT("pelvis"), Hip)) return; LanOf = Me; Lan.Reset(); LanOn = 0; GlowWas = Me->Glow ? Me->Glow->Intensity : 0; Lamps.RemoveAll([](const FLamp& L) { return L.Name == TEXT("player_lantern"); });
		UMaterialInterface* Gobo = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ds/gobo/MI_player_light_test_gobo_01_cubegobo.MI_player_light_test_gobo_01_cubegobo")); if (!Gobo) UE_LOG(LogTemp, Warning, TEXT("Ds: the pattern of the player's lamps is missing"));
		for (const FOwn& O : Own())
		{
			const TArray<FPart>& Ps = O.P; const float Cd = O.Lumen / (4 * UE_PI);

			const FTransform At(FRotationMatrix::MakeFromXY(FVector(0, O.bTurned ? 1 : -1, 0), FVector(O.bTurned ? -1 : 1, 0, 0)).ToQuat(), O.At);
			for (int32 k = 0; k < Ps.Num(); ++k)
			{
				const FPart& P = Ps[k]; UPointLightComponent* C = NewObject<UPointLightComponent>(Me); C->SetMobility(EComponentMobility::Movable); C->ComponentTags.Add(TEXT("lantern")); C->bUseInverseSquaredFalloff = false; C->LightFalloffExponent = P.E; C->AttenuationRadius = O.Reach * P.R; C->CastShadows = false; C->SourceRadius = 0; C->Intensity = 0;
				C->LightColor = O.Col.ToFColor(true); C->VolumetricScatteringIntensity = O.bBelt ? Rich * P.F : 0; C->bAffectTranslucentLighting = false;

				static const int32 Mist = [] { int32 V = 0; FParse::Value(FCommandLine::Get(), TEXT("LanternMist="), V); return V; }(); if (O.bBelt && Mist == 1) C->bAllowMegaLights = false; if (Mist == 2) C->VolumetricScatteringIntensity = 0;
				C->LightingChannels.bChannel0 = O.bBelt; C->LightingChannels.bChannel1 = !O.bBelt; C->LightingChannels.bChannel2 = false;
				if (O.bGobo && Gobo) { C->LightFunctionMaterial = Gobo; C->LightFunctionFadeDistance = 1e7f; C->DisabledBrightness = 1; }
				C->SetupAttachment(Me->GetMesh(), O.bBelt ? FName(TEXT("pelvis")) : NAME_None); C->RegisterComponent(); C->SetRelativeTransform(O.bBelt ? At.GetRelativeTransform(Hip) : At);
				FLan N; N.C = C; N.I = Cd * P.W * Scale; N.Lo = O.Lo; N.Hi = O.Hi; N.Fog = O.bBelt ? P.F : 0; N.bBelt = O.bBelt; Lan.Add(N);
				if (O.bBelt && !k) { FLamp L; L.L = C; L.Name = TEXT("player_lantern"); L.Whole = 1 / FMath::Max(1e-6f, P.W); L.R = O.Reach; L.I = N.I; L.Gobo = GoboNo(TEXT("player_light_test_gobo_01_cubegobo")); Lamps.Add(L); }
			}
		}
		LanAt = Lamps.IndexOfByPredicate([](const FLamp& L) { return L.Name == TEXT("player_lantern"); });
		UE_LOG(LogTemp, Display, TEXT("Ds: the player's own lamps: %d made, belt lamp at %s"), Lan.Num(), Lan.Num() && Lan[0].C.IsValid() ? *Lan[0].C->GetComponentLocation().ToString() : TEXT("-"));
	}
	const FVector P = Me->GetActorLocation(); const float* K = Try.Find(TEXT("lantern"));
	bool bSeen = Me->GetMesh()->IsVisible(); if (!bSeen) { TInlineComponentArray<USkeletalMeshComponent*> Worn(Me); for (const USkeletalMeshComponent* C : Worn) if (C->IsVisible() && C->GetSkeletalMeshAsset()) { bSeen = true; break; } }
	const bool bHere = !Me->IsHidden() && bSeen && Me->Show < 0.5f, bWant = bHere && PartFog(P) > 0 && !(K && *K <= 0);
	LanOn = !bHere ? 0 : FMath::Clamp(LanOn + (bWant ? Dt : -Dt) / 0.4f, 0.f, 1.f); if (Me->Glow) Me->Glow->SetIntensity(GlowWas * (1 - LanOn));
	const float Shake = 1 + 0.1f * FMath::PerlinNoise1D(3 * Clock), Kk = K ? *K : 1.f;
	for (const FLan& L : Lan) if (UPointLightComponent* C = L.C.Get()) { const float I = L.I * LanOn * Kk * FMath::Exp2(FMath::Clamp(EvNow, L.Lo, L.Hi) - 7) * (L.bBelt ? Shake : 1.f) * T(TEXT("lamp")); if (C->IsVisible() != (I > 0)) C->SetVisibility(I > 0); if (I > 0) C->SetIntensity(I); }
	if (Lamps.IsValidIndex(LanAt) && Lamps[LanAt].Name == TEXT("player_lantern")) { if (const ULocalLightComponent* C = Lamps[LanAt].L.Get()) Lamps[LanAt].P = C->GetComponentLocation(); Lamps[LanAt].I = Lan.Num() && Lan[0].C.IsValid() ? Lan[0].C->Intensity : 0; } else LanAt = Lamps.IndexOfByPredicate([](const FLamp& L) { return L.Name == TEXT("player_lantern"); });
}

namespace DsCrystal
{
	static const FVector J3(-10.5587, -17.0162, 108.0985), J4(-11.25, -17.4433, 105.1673), Down(-0.2273, -0.1404, -0.9636); static constexpr double L1 = 3.0418, L2 = 7;
	struct FHang { TWeakObjectPtr<ADsPlayer> Of; TWeakObjectPtr<UStaticMeshComponent> P[3]; FTransform Hip; FVector A = FVector(0), B = FVector(0), Va = FVector(0), Vb = FVector(0), J = FVector(0); bool bSet = false; };
	static FHang H;
	void Step(ADsPlayer* Me, float Dt)
	{
		USkeletalMeshComponent* M = Me ? Me->GetMesh() : nullptr; if (!M || !M->GetSkeletalMeshAsset() || Dt <= 0) return; static const FName Pelvis(TEXT("pelvis")), Thigh(TEXT("l_thigh")), Calf(TEXT("l_calf"));
		if (H.Of.Get() != Me)
		{
			H = FHang(); H.Of = Me; if (!AtRest(M->GetSkeletalMeshAsset(), Pelvis, H.Hip)) return; static const TCHAR* Names[3] = { TEXT("SM_augite_hook"), TEXT("SM_augite_link"), TEXT("SM_augite_stone") }; int32 N = 0;
			for (int32 k = 0; k < 3; ++k) if (UStaticMesh* Sm = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Ds/augite/%s.%s"), Names[k], Names[k]), nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Me); C->SetMobility(EComponentMobility::Movable); C->SetStaticMesh(Sm); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCanEverAffectNavigation(false); C->bReceivesDecals = false; C->SetupAttachment(M, Pelvis);
				C->RegisterComponent(); C->SetRelativeTransform(FTransform(k == 0 ? FVector::ZeroVector : k == 1 ? J3 : J4).GetRelativeTransform(H.Hip)); H.P[k] = C; ++N;
			}
			UE_LOG(LogTemp, Display, TEXT("Ds: the crystal at the belt: %d of 3 pieces"), N);
		}
		if (!H.P[1].IsValid() || !H.P[2].IsValid()) return;
		const FTransform W = M->GetSocketTransform(Pelvis), O = FTransform::Identity.GetRelativeTransform(H.Hip) * W; const FVector Jn = O.TransformPosition(J3), Rest = O.TransformVectorNoScale(Down).GetSafeNormal(); const double Sz = O.GetScale3D().X, D1 = L1 * Sz, D2 = L2 * Sz;
		if (!H.bSet || FVector::DistSquared(Jn, H.J) > 90000) { H.bSet = true; H.J = Jn; H.A = Jn + Rest * D1; H.B = H.A + Rest * D2; H.Va = H.Vb = FVector(0); }
		const FVector T0 = M->GetSocketLocation(Thigh), T1 = M->GetSocketLocation(Calf), Mid = W.GetLocation(); const int32 N = FMath::Clamp(FMath::CeilToInt(Dt * 240), 1, 24); const double Ht = FMath::Min(Dt, 0.1f) / N; const FVector J0 = H.J;
		auto Lean = [](FVector& P, const FVector& From, const FVector& Ax, double Len, double MinCos) { FVector D = (P - From).GetSafeNormal(); const double C = D | Ax; if (C < MinCos) { const FVector S = (D - Ax * C).GetSafeNormal(); D = Ax * MinCos + (S.IsNearlyZero() ? FVector::ZeroVector : S * FMath::Sqrt(FMath::Max(0.0, 1 - MinCos * MinCos))); } P = From + D * Len; };
		for (int32 i = 1; i <= N; ++i)
		{
			const FVector J = FMath::Lerp(J0, Jn, double(i) / N), A0 = H.A, B0 = H.B; H.Va = (H.Va + FVector(0, 0, -980 * Ht)) * FMath::Exp(-2 * Ht); H.Vb = (H.Vb + FVector(0, 0, -980 * Ht)) * FMath::Exp(-4 * Ht); H.A += H.Va * Ht; H.B += H.Vb * Ht;
			for (int32 k = 0; k < 6; ++k)
			{
				Lean(H.A, J, Rest, D1, 0.1736); const FVector V = H.B - H.A; const double L = FMath::Max(1e-4, V.Size()); const FVector C = V * ((L - D2) / L); H.B -= C * 0.0625; H.A += C * 0.9375;
				auto Off = [&](const FVector& Q, double R) { const FVector U = H.B - Q; const double S = U.Size(); if (S < R && S > 1e-3) H.B = Q + U * (R / S); }; Off(FMath::ClosestPointOnSegment(H.B, T0, T1), 13.5 * Sz); Off(Mid, 18 * Sz);
			}
			Lean(H.A, J, Rest, D1, 0.1736); Lean(H.B, H.A, (H.A - J).GetSafeNormal(), D2, 0.0); H.Va = (H.A - A0) / Ht; H.Vb = (H.B - B0) / Ht;
		}
		H.J = Jn; const FQuat Q0 = O.GetRotation(); auto Put = [&](int32 k, const FVector& At, const FVector& D) { FTransform T(FQuat::FindBetweenNormals(Rest, D.GetSafeNormal()) * Q0, At, O.GetScale3D()); H.P[k]->SetRelativeTransform(T.GetRelativeTransform(W)); }; Put(1, Jn, H.A - Jn); Put(2, H.A, H.B - H.A);
	}
}
