#include "DsFighter.h"
#include "DsBlood.h"
#include "DsCleanLib.h"
#include "DsTables.h"
#include "DsField.h"
#include "DsGive.h"
#include "DsEnemy.h"
#include "DsData.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "DsEye.h"
#include "DsSlime.h"
#include "DsSound.h"
#include "DsEvents.h"
#include "EngineUtils.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "ProceduralMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"

TArray<USkeletalMeshComponent*> ADsFighter::Worn() const
{
	TArray<USkeletalMeshComponent*> R; TInlineComponentArray<USkeletalMeshComponent*> Every(this); for (USkeletalMeshComponent* C : Every) if (C->IsVisible() && C->GetSkeletalMeshAsset()) R.Add(C); return R;
}

FVector DsPelvisDown(const USkeletalMeshComponent* Body)
{
	const USkeletalMesh* Me = Body ? Body->GetSkeletalMeshAsset() : nullptr; if (!Me) return FVector(0, 0, -1);
	const FReferenceSkeleton& Rs = Me->GetRefSkeleton(); int32 I = Rs.FindBoneIndex(TEXT("pelvis")); if (I == INDEX_NONE) return FVector(0, 0, -1);
	FTransform T = FTransform::Identity; for (; I != INDEX_NONE; I = Rs.GetParentIndex(I)) T = T * Rs.GetRefBonePose()[I];
	const FVector L = T.GetRotation().UnrotateVector(FVector(0, 0, -1)), A = L.GetAbs();
	const FVector Ax = A.X >= A.Y && A.X >= A.Z ? FVector(FMath::Sign(L.X), 0, 0) : A.Y >= A.Z ? FVector(0, FMath::Sign(L.Y), 0) : FVector(0, 0, FMath::Sign(L.Z));
	{ static bool bSaid = false; if (!bSaid) { bSaid = true; UE_LOG(LogTemp, Display, TEXT("Ds: pelvis bone: down in the standing pose is %s of the bone, axis taken %s"), *L.ToString(), *Ax.ToString()); } }
	return Body->GetSocketQuaternion(TEXT("pelvis")).RotateVector(Ax);
}

static FVector DsBone(const ADsFighter* F, FName Bn) { return F->GetMesh()->DoesSocketExist(Bn) ? F->GetMesh()->GetSocketLocation(Bn) : F->GetActorLocation(); }

void ADsFighter::Vanish(FName Bone, const FVector& Off, float Radius, float Speed, float Wide, bool bInside, float For, bool bKeep, int32 Warp, float Lag)
{
	for (int32 k = 0; k < Going.OC.Num(); ++k) if (UMeshComponent* Mc = Going.OC[k].Get()) Mc->SetMaterial(Going.OI[k], Going.OM[k].Get());
	Going = FGoing(); Going.Bone = Bone; Going.Off = Off; Going.R = Radius; Going.V = Speed; Going.W = Wide; Going.bIn = bInside; Going.For = For; Going.bKeep = bKeep; Going.Warp = Warp; Going.Lag = Lag; int32 Lost = 0; FString No;
	TInlineComponentArray<UMeshComponent*> Every(this); for (UMeshComponent* C : Every) if ((C->IsA<USkeletalMeshComponent>() || C->IsA<UStaticMeshComponent>() || C->IsA<UProceduralMeshComponent>()) && C->IsVisible())
	{
		if (UStaticMeshComponent* Sm = Cast<UStaticMeshComponent>(C)) Sm->SetForceDisableNanite(true);
		for (int32 i = 0; i < C->GetNumMaterials(); ++i)
		{
			UMaterialInterface* Old = C->GetMaterial(i); if (!Old || !Old->GetMaterial()) continue; const FString N = Old->GetMaterial()->GetName() + TEXT("_gone");
			UMaterialInterface* Fresh = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Ds/M/%s.%s"), *N, *N), nullptr, LOAD_NoWarn | LOAD_Quiet); const FString Bn = Old->GetMaterial()->GetName(); const bool bOps = !Fresh && Bn.StartsWith(TEXT("M_ops"));
			if (bOps) { FString Q = Bn; Q.RemoveFromEnd(TEXT("_2s"));   if (!Q.Contains(TEXT("_cut"))) Q.InsertAt(5, TEXT("_cut")); Q += TEXT("_gone"); Fresh = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Ds/clean/%s.%s"), *Q, *Q), nullptr, LOAD_NoWarn | LOAD_Quiet); }
			if (!Fresh) { ++Lost; No += TEXT(" ") + C->GetName() + TEXT("/") + Old->GetName() + TEXT(" (") + Bn + TEXT(")"); continue; }
			UMaterialInstanceDynamic* Mi = UMaterialInstanceDynamic::Create(Fresh, C); Mi->K2_CopyMaterialInstanceParameters(Old); if (bOps) Mi->SetScalarParameterValue(TEXT("Holes"), Bn.Contains(TEXT("_cut")) ? 1 : 0); C->SetMaterial(i, Mi); Going.M.Add(Mi); if (bKeep) { Going.OC.Add(C); Going.OI.Add(i); Going.OM.Emplace(Old); }
		}
	}
	UE_LOG(LogTemp, Display, TEXT("Ds: %s dissolves, %d pieces, %d without a dissolving stuff%s"), *Chr, Going.M.Num(), Lost, *No);
}

void ADsFighter::Unglass() { if (Going.Warp != 9) return; for (int32 k = 0; k < Going.OC.Num(); ++k) if (UMeshComponent* Mc = Going.OC[k].Get()) { Mc->SetMaterial(Going.OI[k], Going.OM[k].Get()); if (UStaticMeshComponent* Sm = Cast<UStaticMeshComponent>(Mc)) Sm->SetForceDisableNanite(Sm->GetOverlayMaterial() != nullptr); } Going = FGoing(); }

void ADsFighter::Glass(float K)
{
	if (Going.For > 0 && Going.Warp != 9) { Clear = 1; return; } Clear = K; if (K < 1 && Going.For <= 0 && !bDead) Vanish(NAME_None, FVector::ZeroVector, 0, 0, 1, true, 1e9f, true, 9);
}

void ADsFighter::Burn()
{
	DsBlood::Scorch(this); Ember.Aim = 1; if (FlameFor > 0) { FlameFor = 3; return; } FlameFor = 3; const FName Sp = GetMesh()->DoesSocketExist(TEXT("spine1")) ? FName(TEXT("spine1")) : GetMesh()->GetBoneName(0); int32 N = 0;
	if (IsPlayerControlled()) { Flame[N++] = ADsField::Play(this, TEXT("player_on_fire"), DsBone(this, Sp), GetActorRotation(), GetMesh(), Sp); for (USkeletalMeshComponent* C : Worn()) if (N < 8 && !C->ComponentHasTag(TEXT("face"))) Flame[N++] = ADsField::Play(this, TEXT("player_on_fire_2"), DsBone(this, Sp), GetActorRotation(), C, Sp); }
	else Flame[N++] = ADsField::Play(this, Chr == TEXT("c5001") ? TEXT("phalanx_on_fire") : TEXT("enemy_on_fire"), DsBone(this, Sp), GetActorRotation(), GetMesh(), Sp);
}

struct FDsFade { FName Bone; FVector Off; TArray<FVector2f> In, Out; };
static const FDsFade* DsFadeOf(const ADsFighter* F)
{
	static TMap<FString, FDsFade> All; static bool bRead = false;
	if (!bRead)
	{
		bRead = true; TArray<FString> L; FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/bossfade.txt")));
		for (const FString& X : L)
		{
			TArray<FString> W; X.ParseIntoArray(W, TEXT(" ")); if (W.Num() < 7) continue; FDsFade& D = All.Add(W[0]); D.Bone = FName(*W[1]); int32 I = 2; auto N = [&]() { return W.IsValidIndex(I) ? FCString::Atof(*W[I++]) : 0.f; };
			D.Off.X = N(); D.Off.Y = N(); D.Off.Z = N(); for (TArray<FVector2f>* K : { &D.In, &D.Out }) for (int32 n = int32(N()); n > 0; --n) { const float T = N(), V = N(); N(); N(); K->Add(FVector2f(T, V * 100)); }
		}
	}
	return All.Find(F->Chr);
}
static float DsFadeKey(const TArray<FVector2f>& K, float T) { if (!K.Num()) return 0; if (T <= K[0].X) return K[0].Y; for (int32 i = 1; i < K.Num(); ++i) if (T < K[i].X) return FMath::Lerp(K[i - 1].Y, K[i].Y, (T - K[i - 1].X) / (K[i].X - K[i - 1].X)); return K.Last().Y; }
bool ADsFighter::FadeCentre(FVector& At, FRotator& R, FName& Bone) const { const FDsFade* D = DsFadeOf(this); if (!D) return false; R = FRotator(0, GetActorRotation().Yaw - 90, 0); Bone = D->Bone; At = DsBone(this, D->Bone) + R.RotateVector(D->Off); return true; }
void ADsFighter::FadeOwn(float Lag)
{
	const FDsFade* D = DsFadeOf(this); if (!D || Going.For > 0 || Going.Warp == 5) return; const FRotator R(0, GetActorRotation().Yaw - 90, 0);
	Vanish(D->Bone, R.RotateVector(D->Off), 0, 0, 1, true, FMath::Max(D->In.Last().X, D->Out.Last().X) + Lag, false, 5, Lag);
}

static void DsSoulFunnel(ADsFighter* Who, float Lag)
{
	struct FGen { FString Boss, Kit; float Wait = 0;   FVector At, X, Y; };
	static const TArray<FGen> Gens = [] { TArray<FGen> L; for (const TArray<FString>& R : DsTables::Rows(TEXT("funnels.txt"))) if (R.Num() >= 12) { FGen& G = L.AddDefaulted_GetRef(); G.Boss = R[0]; G.Kit = R[1]; G.Wait = DsTables::F(R, 2); G.At = DsTables::V(R, 3); G.X = DsTables::V(R, 6); G.Y = DsTables::V(R, 9); } return L; }();
	const FGen* Best = nullptr; for (const FGen& G : Gens) if (Who->Chr == G.Boss) Best = &G; if (!Best) return;
	if (Who->Chr == TEXT("c1030") && Ds::MapName(Who->GetWorld()) != TEXT("Tutorial")) return;
	const FVector Where = Who->GetActorLocation();
	ADsField::After(Who, Lag + Best->Wait, [Best, Where](UWorld* W)
	{
		const int32 Nr = ADsField::Play(W, *Best->Kit, Best->At, FRotationMatrix::MakeFromXY(Best->X, Best->Y).Rotator()); UE_LOG(LogTemp, Display, TEXT("Ds: soul funnel %s at %s, %.0f m from the boss: %d"), *Best->Kit, *Best->At.ToString(), FVector::Dist(Best->At, Where) / 100, Nr);

		ADsObj* St = nullptr; double Far = 60000.0 * 60000.0; for (TActorIterator<ADsObj> It(W); It; ++It) if (It->Model == TEXT("o0300") || It->Model == TEXT("o0301_neutral")) { const double D2 = FVector::DistSquared(It->GetActorLocation(), Best->At); if (D2 < Far) { Far = D2; St = *It; } }
		if (St) DsSound::Cue(St, TEXT("int_archstone_soul_gather"), Best->At, nullptr, 1, NAME_None, nullptr, true);
	});
}

void ADsFighter::Give(const FString& What)
{
	const FRotator R(0, GetActorRotation().Yaw - 90, 0); const FName Pv = GetMesh()->DoesSocketExist(TEXT("pelvis")) ? FName(TEXT("pelvis")) : NAME_None; const FVector At = DsBone(this, Pv);
	if (What == TEXT("@death")) { const int32 Fd = DsGive::Form(this); const TCHAR* K = (bPerson && Ent == 231) || Fd == 3 ? TEXT("player_death_red_phantom_form") : Fd == 2 ? TEXT("player_death_blue_phantom_form") : bSoulBody ? TEXT("player_death_soul_form") : TEXT("player_death_body_form"); for (USkeletalMeshComponent* C : Worn()) ADsField::Play(this, K, At, R, C, Pv);

		Vanish(Pv, FVector::ZeroVector, 0, 0, 1, true, 2.4f, true, 4, 0.45f); Going.Since = 0; }
	else if (What == TEXT("@warpin")) { DsEye::Arrive(this); ADsField::Play(this, TEXT("player_warp_in"), GetMesh()->GetComponentLocation(), R); for (USkeletalMeshComponent* C : Worn()) ADsField::Play(this, TEXT("player_warp_in_skinned"), At, R, C, Pv);   Vanish(Pv, FVector(0, 0, GetMesh()->GetComponentLocation().Z - At.Z - 500), 0, 0, 1, true, 2.f, true, 2); }

	else if (What == TEXT("@warpout")) { const float In = Cur == 8283 ? FMath::Clamp((float)Now(), 0.f, 0.9f) : 0.f; ADsField::Play(this, TEXT("archstone_player_warp_out"), DsBone(this, TEXT("spine4")), R, GetMesh(), TEXT("spine4")); for (USkeletalMeshComponent* C : Worn()) ADsField::Play(this, TEXT("player_archstone_teleport_skinned"), At, R, C, Pv);   Vanish(Pv, FVector(0, 0, GetMesh()->GetComponentLocation().Z - At.Z - 500), 0, 0, 1, true, 3.f - In, true, 1, 1.f - In); }
	else if (What == TEXT("@boss"))
	{

		const bool bPh = Chr == TEXT("c5001"), bVa = Chr == TEXT("c1030"), bTut = bVa && Ds::MapName(GetWorld()) == TEXT("Tutorial");
		if (bPh || bVa)
		{
			FVector Fc = At; FRotator Fr = R; FName Fb = Pv; FadeCentre(Fc, Fr, Fb); ADsField::Play(this, bPh ? TEXT("phalanx_death") : bTut ? TEXT("vanguard_tutorial_death") : TEXT("vanguard_shrine_death"), Fc, Fr, GetMesh(), Fb);

			TWeakObjectPtr<ADsFighter> Me = this; const FName Bn = bPh ? FName(TEXT("core")) : FName(TEXT("pelvis")); const TCHAR* Lk = bPh ? TEXT("phalanx_death_light") : bTut ? TEXT("vanguard_death_light") : TEXT("vanguard_shrine_death_light");
			ADsField::After(this, bPh ? 4.0 : 2.5, [Me, Bn, Lk](UWorld*) { if (ADsFighter* F = Me.Get()) if (F->GetMesh()->DoesSocketExist(Bn)) { const FTransform T = F->GetMesh()->GetSocketTransform(Bn); ADsField::Play(F, Lk, T.GetLocation(), T.Rotator(), F->GetMesh(), Bn); } });
		}
		else if (Chr == TEXT("c4000")) DsGive::Say(this, TEXT("true_allant_death_vfx"));
		const float Lag = Chr == TEXT("c5060") || (Chr == TEXT("c6040") && Cur == 9700) ? 0.9333f : Chr == TEXT("c3040") && Cur == 12200 ? 2.5667f : 0.f; FadeOwn(Lag);
		{ const ADsEnemy* Me = Cast<ADsEnemy>(this); if (!Me || !Me->PairLives()) DsSoulFunnel(this, Lag); }
	}
	UE_LOG(LogTemp, Display, TEXT("Ds: %s gives off %s"), *Chr, *What);
}

void ADsFighter::Embers(float Dt)
{
	if (Ember.Aim <= 0 && Ember.X <= 0) return; static const FName Blend(TEXT("FireBlend"));
	if (!Ember.bOn)
	{
		Ember.bOn = true; TInlineComponentArray<UMeshComponent*> Every(this);
		for (UMeshComponent* C : Every)
		{
			if (!C->IsVisible() || !(C->IsA<USkeletalMeshComponent>() || C->IsA<UProceduralMeshComponent>() || C->IsA<UStaticMeshComponent>())) continue; const TArray<FName> SlotNames = C->GetMaterialSlotNames();
			for (int32 i = 0; i < C->GetNumMaterials(); ++i)
			{
				UMaterialInterface* Old = C->GetMaterial(i); if (!Old || !Old->GetMaterial() || (Old->GetMaterial()->GetName() != TEXT("M_char") && !(C->IsA<USkeletalMeshComponent>() && Old->IsA<UMaterialInstanceDynamic>() && Old->GetMaterial()->GetName() == TEXT("M_char_wpglow")))) continue;
				const FString N = (SlotNames.IsValidIndex(i) ? SlotNames[i].ToString() : Old->GetName()).ToLower() + TEXT("_ember"); UMaterialInterface* Hot = DsCleanLib::Surface(TEXT("/Game/Ds/MI/") + N + TEXT(".") + N); if (!Hot || !Hot->GetMaterial()) continue;
				UMaterialInstanceDynamic* const Has = Cast<UMaterialInstanceDynamic>(Old); const bool bHas = Has && Has->GetMaterial() == Hot->GetMaterial();
				UMaterialInstanceDynamic* Mi = bHas ? Has : UMaterialInstanceDynamic::Create(Hot->GetMaterial(), C); if (!bHas) Mi->K2_CopyMaterialInstanceParameters(Old);
				for (const TCHAR* K : { TEXT("GlowEms"), TEXT("GlowChr") }) { UTexture* T = nullptr; if (Hot->GetTextureParameterValue(FName(K), T) && T) Mi->SetTextureParameterValue(FName(K), T); }
				for (const TCHAR* K : { TEXT("GlowK"), TEXT("GlowSx"), TEXT("GlowSy") }) { float V = 0; if (Hot->GetScalarParameterValue(FName(K), V)) Mi->SetScalarParameterValue(FName(K), V); }
				if (!bHas) C->SetMaterial(i, Mi); Ember.C.Add(C); Ember.I.Add(i); Ember.Own.Emplace(Old); Ember.M.Emplace(Mi);
			}
		}
		UE_LOG(LogTemp, Display, TEXT("Ds: %s glows from the fire, %d surfaces"), *Chr, Ember.M.Num());
	}
	if (Ember.X < Ember.Aim) { Ember.X = FMath::Min(1.f, Ember.X + Dt / 0.5f); if (Ember.X >= 1) Ember.Aim = 0; } else Ember.X = FMath::Max(0.f, Ember.X - Dt / 10.f);
	const float X2 = Ember.X * Ember.X, V = X2 / (2 * (X2 - Ember.X) + 1); for (const auto& Mi : Ember.M) if (Mi.IsValid()) Mi->SetScalarParameterValue(Blend, V);
	if (Going.Since >= 0 || Going.For > 0) for (const auto& W : Going.M) if (UMaterialInstanceDynamic* D = W.Get()) D->SetScalarParameterValue(Blend, V);
	if (Ember.X > 0 || Ember.Aim > 0) return;
	for (int32 k = 0; k < Ember.M.Num(); ++k) if (UMeshComponent* C = Ember.C[k].Get()) if (C->GetMaterial(Ember.I[k]) == Ember.M[k].Get()) C->SetMaterial(Ember.I[k], Ember.Own[k].Get());
	Ember = FEmber();
}

void ADsFighter::Body(float Dt)
{
	Embers(Dt);
	DsBlood::Tick(this, Dt, Going.Since >= 0 || Going.For > 0 || Going.Warp == 9);
	if (Going.Since >= 0) Going.Since += Dt;
	if (FlameFor > 0 && (FlameFor -= Dt) <= 0) for (int32& N : Flame) if (N) { ADsField::End(this, N); N = 0; }
	if (Going.For > 0)
	{
		Going.T += Dt; const FVector C = DsBone(this, Going.Bone) + (Going.Warp == 4 ? DsPelvisDown(GetMesh()) * 600 : Going.Off); const float R = Going.R + Going.V * Going.T;
		float In = R, Out = Going.bIn ? R + Going.W : R - Going.W;
		if (Going.Warp)
		{

			const float T = FMath::Max(0.f, Going.T - Going.Lag); auto Sq = [](float X, float Hi) { X = FMath::Clamp(X, 0.f, Hi); return 500.f + 100.f * X * X; };
			if (Going.Warp == 5) { if (const FDsFade* D = DsFadeOf(this)) { In = DsFadeKey(D->In, T); Out = DsFadeKey(D->Out, T); } }
			else if (Going.Warp == 3)
			{

				auto Pl = [](float X) { return X <= 0 ? 0.f : X < 5.5f ? X * 25.25f / 5.5f : X < 10.f ? 25.25f + (X - 5.5f) * 40.f / 4.5f : 65.25f; };
				Out = 100.f * Pl(T); In = 100.f * Pl(T - 0.2f);
			}
			else { const bool bOut = Going.Warp == 1 || Going.Warp == 4; const float A = Sq(T, bOut ? 1.749f : 1.732f), B = Sq(T - 0.2f, 1.549f); if (bOut) { Out = A; In = B; } else { In = A; Out = B; } }
		}
		if (Going.Warp == 9) { In = -Clear * 1e5f; Out = (1 - Clear) * 1e5f; if (Clear >= 1) Going.T = Going.For; }
		static const TArray<float> Grain = DsCleanLib::Numbers(TEXT("gone"), TEXT("GoneUv"));
		Going.Edge = In; for (const auto& M : Going.M) if (UMaterialInstanceDynamic* Mi = M.Get()) { Mi->SetVectorParameterValue(TEXT("GoneAt"), FLinearColor(C.X, C.Y, C.Z, 0)); Mi->SetVectorParameterValue(TEXT("GoneBy"), FLinearColor(In, Out, Going.Warp == 9 ? Clear : 0, 1)); if (Grain.Num() > 1) Mi->SetVectorParameterValue(TEXT("GoneUv"), FLinearColor(Grain[0], Grain[1], 0, 0)); }
		if (Going.T >= Going.For && (Going.Warp == 1 || Going.Warp == 4)) Going.For = 0;
		else if (Going.T >= Going.For && Going.bKeep) { Going.For = 0; for (int32 k = 0; k < Going.OC.Num(); ++k) if (UMeshComponent* Mc = Going.OC[k].Get()) { Mc->SetMaterial(Going.OI[k], Going.OM[k].Get()); if (UStaticMeshComponent* Sm = Cast<UStaticMeshComponent>(Mc)) Sm->SetForceDisableNanite(Sm->GetOverlayMaterial() != nullptr);   } Going.OC.Reset(); Going.OI.Reset(); Going.OM.Reset(); Going.M.Reset(); }
		else if (Going.T >= Going.For) { Going.For = 0; TInlineComponentArray<UMeshComponent*> Every(this); for (UMeshComponent* M : Every) if (M->IsA<USkeletalMeshComponent>() || M->IsA<UStaticMeshComponent>()) M->SetVisibility(false); }
	}

	const bool bPh = Chr == TEXT("c5001"), bHo = Chr == TEXT("c5000"), bVa = Chr == TEXT("c1030"); if (!bPh && !bHo && !bVa) return;
	if (bDead) { const float Head = Going.Edge; for (int32& N : Aura) if (N && (!bVa || Head > 1190)) { ADsField::End(this, N); N = 0; } return; }
	if (!bVa) ADsSlime::Here(this);
	if ((AuraT -= Dt) > 0) return; AuraT = 1;
	auto On = [this, bVa](int32 I, const TCHAR* K, const TCHAR* Bn) { if (Aura[I] || !GetMesh()->DoesSocketExist(Bn)) return; const FTransform T = GetMesh()->GetSocketTransform(Bn); Aura[I] = ADsField::Play(this, K, T.GetLocation(), bVa ? T.Rotator() : FRotator(0, GetActorRotation().Yaw - 90, 0), GetMesh(), Bn); if (Aura[I]) UE_LOG(LogTemp, Display, TEXT("Ds: %s always gives off %s at %s: %d"), *Chr, K, *T.GetLocation().ToCompactString(), Aura[I]); };
	if (bVa) { On(0, TEXT("vanguard_eye_glow"), TEXT("head")); On(1, TEXT("vanguard_eye_lamp"), TEXT("l_eyeBall")); On(2, TEXT("vanguard_eye_lamp"), TEXT("r_eyeBall")); On(3, TEXT("vanguard_eye_lamp"), TEXT("c_eyeBall")); }
}
