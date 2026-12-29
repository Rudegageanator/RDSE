#include "DsScene.h"
#include "DsTurns.h"
#include "DsBreak.h"
#include "DsCleanLib.h"
#include "DsCleanSurface.h"
#include "DsEvents.h"
#include "DsField.h"
#include "DsFighter.h"
#include "DsForm.h"
#include "DsLook.h"
#include "DsParts.h"
#include "DsSound.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "TimerManager.h"
#include "UObject/UObjectIterator.h"

static TWeakObjectPtr<ADsScene> GScene;
ADsScene* ADsScene::Of(const UObject* In) { ADsScene* S = GScene.Get(); return S && In && S->GetWorld() == In->GetWorld() ? S : nullptr; }
ADsScene::ADsScene() { PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.TickGroup = TG_PostUpdateWork; RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); RootComponent->SetMobility(EComponentMobility::Movable); }

void ADsScene::Init(const FString& Map)
{
	GScene = this; bNexus = Map == TEXT("Nexus"); TArray<FString> L; FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data") / (TEXT("scene_") + Map + TEXT(".txt")))); TMap<FString, UInstancedStaticMeshComponent*> Fit; int32 Fits = 0, Gaps = 0;
	for (const FString& S : L)
	{
		TArray<FString> W; S.ParseIntoArray(W, TEXT(" ")); if (W.Num() < 2) continue; int32 I = 1;
		auto F = [&]() { return W.IsValidIndex(I) ? FCString::Atof(*W[I++]) : 0.f; }; auto V = [&]() { const float X = F(), Y = F(), Z = F(); return FVector(X, Y, Z); }; auto Str = [&]() { return W.IsValidIndex(I) ? W[I++] : FString(); };
		auto Place = [&]() { const FVector P = V(), X = V(), Y = V(), Z = V(); const FVector Sc(FMath::Max(X.Size(), 1e-6), FMath::Max(Y.Size(), 1e-6), FMath::Max(Z.Size(), 1e-6));   return FTransform(FMatrix(X / Sc.X, Y / Sc.Y, Z / Sc.Z, FVector::ZeroVector).ToQuat(), P); };
		const TCHAR K = W[0][0];
		if (K == 'V') { FFlame P; P.At = V(); P.Size = F(); Flames.Add(P); }
		else if (K == 'N') { FBanner Bn; const int32 Keep = I; Bn.At = V(); if (W.Num() > Keep + 12) { I = Keep; Bn.X = Place(); Bn.Fx = Str(); } Banners.Add(Bn); }
		else if (K == 'T')
		{

			const FString Nm = Str(); FTransform X = Place(); X.SetScale3D(V());

			if (!FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Nm)))
			{
				UStaticMesh* M = DsCleanLib::Borrow(Nm); if (!M) { ++Gaps; continue; } const bool bSolid = Nm.Contains(TEXT("brazier")) || Nm.Contains(TEXT("blocks")); if (bSolid) DsCleanLib::Bodies({ M });
				UStaticMeshComponent* Q = NewObject<UStaticMeshComponent>(this); Q->SetupAttachment(RootComponent); Q->SetStaticMesh(M); Q->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision")); Q->RegisterComponent(); Q->SetWorldTransform(X); ++Fits; continue;
			}
			UInstancedStaticMeshComponent*& C = Fit.FindOrAdd(Nm);
			if (!C)
			{
				UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *Nm); if (!M) { Fit.Remove(Nm); ++Gaps; continue; }
				const bool bSolid = Nm.Contains(TEXT("brazier")) || Nm.Contains(TEXT("blocks")); if (bSolid) DsCleanLib::Bodies({ M });
				C = NewObject<UInstancedStaticMeshComponent>(this); C->SetupAttachment(RootComponent); C->SetStaticMesh(M); for (int32 k = 0; I < W.Num(); ++k) { const FString Mt = Str(); if (Mt != TEXT("-")) if (UMaterialInterface* Mi = LoadObject<UMaterialInterface>(nullptr, *Mt)) C->SetMaterial(k, Mi); }
				C->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision")); C->RegisterComponent();
			}
			C->AddInstance(X, true); ++Fits;
		}
		else if (K == 'R') { const int32 Nr = (int32)F(); FThing T; T.bStill = F() != 0; T.At = Place(); T.At.SetScale3D(FVector(F())); T.Dust = Str(); T.DustAt = Place(); T.DustSize = F(); if (Things.Num() <= Nr) Things.SetNum(Nr + 1); Things[Nr] = T; }
		else if (K == 'I') { FGround G; G.Clip = (int32)F(); if (G.Clip == 1) G.Clip = 7004; G.At = V(); Grounds.Add(G); }
		else if (K == 'M') { FHeld H; H.Who = Str(); H.Clip = (int32)F(); H.T = F(); H.bAgain = F() != 0; H.Fx = Str(); H.X = Place(); H.Kit = Str(); H.Len = F(); H.Lamp = Str(); H.LampAt = V(); H.Room = Str(); Held.Add(H); }
		else if (K == 'H') { FTold H; H.Who = Str(); H.Clip = (int32)F(); H.T = F(); H.Len = F(); H.Name = Str(); Tolds.Add(H); }
		else if (K == 'B') { I = 2; FBanner Bn; Bn.Clip = (int32)F(); Bn.T = F(); Bn.Len = F(); { const int32 Keep = I; Bn.At = V(); if (W.Num() > Keep + 12) { I = Keep; Bn.X = Place(); Bn.Fx = Str(); } } Banners.Add(Bn); }
		else if (K == 'F') { FPot P; P.Set = (int32)F(); P.X = Place(); Pots.Add(P); }
		else if (K == 'J') { const FString Who = Str(); FCue C; C.Clip = (int32)F(); C.T = F(); C.Len = F(); C.Fx = Str(); const FString Bo = Str(); C.Bone = Bo == TEXT("-") ? NAME_None : FName(*Bo); C.bWorld = Str() == TEXT("W"); C.X = Place(); C.Size = F(); Cues.FindOrAdd(Who).Add(C); }
		else if (K == 'Z') { I = 2; FFlare X; X.Clip = (int32)F(); X.T = F(); X.Len = F(); X.Set = (int32)F(); Flares.Add(X); }
		else if (K == 'W') { I = 2; FLit X; X.Clip = (int32)F(); X.T = F(); X.Nr = (int32)F(); Lits.Add(X); }
		else if (K == 'A')
		{
			const FString Who = Str(); FBreath B; B.Clip = (int32)F(); B.T = F(); B.Len = F(); B.Fx = Str(); B.Lt = F(); B.Ll = F(); B.Dt = F(); B.Dl = F(); B.Head = V(); const int32 N = (int32)F();
			for (int32 k = 0; k < N; ++k) { FKey Q; Q.T = F(); Q.Way = V(); Q.Light = V(); Q.Wind = V(); B.K.Add(Q); } if (B.K.Num()) Breaths.FindOrAdd(Who).Add(B);
		}
	}

	int32 Gone = 0; for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It) if (const UMaterialInterface* M = It->GetStaticMeshComponent()->GetMaterial(0)) if (M->GetName().StartsWith(TEXT("M_flame")))
		for (const FFlame& P : Flames) if (FVector::DistSquared(P.At, It->GetActorLocation()) < 900) { It->SetActorHiddenInGame(true); ++Gone; break; }

	if (bNexus) if (UMaterialParameterCollection* C = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Ds/sky/C_look.C_look"))) if (UMaterialParameterCollectionInstance* M = GetWorld()->GetParameterCollectionInstance(C))
	{
		M->SetScalarParameterValue(TEXT("On"), 1); M->SetScalarParameterValue(TEXT("Mid"), 0.0001f);

		const TArray<float>& Ev = DsCleanLib::Numbers(TEXT("nexus"), TEXT("MinEV")); float E = Ev.Num() ? Ev[0] : 5.5f, Fill = DsCleanLib::Light(Map) ? 1024 / (1.2f * FMath::Exp2(E + 0.9f)) : 0.f;   FParse::Value(FCommandLine::Get(), TEXT("NexusEv="), E); FParse::Value(FCommandLine::Get(), TEXT("NexusGi="), Fill);
		M->SetScalarParameterValue(TEXT("Nit"), 1 / (1.2f * FMath::Exp2(E))); if (Fill > 0) M->SetScalarParameterValue(TEXT("Gi"), Fill); DsForm::Shine(1); UE_LOG(LogTemp, Display, TEXT("Ds: the Nexus' own light as at EV %.1f, stored light x %.2f"), E, Fill);
	}
	if (Banners.Num()) ADsFighter::Sweeping().AddWeakLambda(this, [this](ADsFighter*, const FVector& A, const FVector& B, float R, bool bFire) { if (bFire) Fire(A, B, R); });
	UE_LOG(LogTemp, Display, TEXT("Ds: scene %s: %d burnable banners"), *Map, Banners.Num());
	UE_LOG(LogTemp, Display, TEXT("Ds: scene %s: %d candle flames (%d stand-ins hidden), %d fittings (%d without a model), %d breakable things, %d ground fires, %d movers with effects, %d breaths"), *Map, Flames.Num(), Gone, Fits, Gaps, Things.Num(), Grounds.Num(), Cues.Num(), Breaths.Num());
}

void ADsScene::Start(const FCue& C, const FTransform& At, USceneComponent* On) { const int32 Nr = ADsField::Play(this, C.Fx, At.GetLocation(), At.Rotator(), On, C.Bone, C.Size); if (Nr) Ends.Add({ Nr, Now + C.Len }); }

void ADsScene::Broke(const UObject* In, int32 Nr, int32 Burn, ADsDebris* D)
{
	ADsScene* S = Of(In); if (!S || !S->Things.IsValidIndex(Nr)) return; const FThing& T = S->Things[Nr];
	if (T.Dust.Len() > 1) if (const int32 N = ADsField::Play(S, T.Dust, T.DustAt.GetLocation(), T.DustAt.Rotator(), nullptr, NAME_None, T.DustSize)) S->Ends.Add({ N, S->Now + 4 });
	if (Burn) S->Ignite(T.At, T.bStill, Burn, D, -1);
}

void ADsScene::Ignite(const FTransform& At, bool bStill, int32 Burn, ADsDebris* D, int32 Thing)
{
	FBurn B; B.Ends = Now + (Burn == 2 ? 1.5 : 5.0); B.D = D; B.Thing = Thing; const FString How = Burn == 2 ? TEXT("magic") : TEXT("fire"); const float Size = At.GetScale3D().X;
	auto Add = [&](const FString& Fx, const FVector& P, USceneComponent* On, FName Bone, float Sz) { if (const int32 Nr = ADsField::Play(this, Fx, P, FRotator::ZeroRotator, On, Bone, Sz)) B.Nrs.Add(Nr); };
	const bool bMany = !bStill && Burns.Num() < 6;
	if (!bMany) Add(TEXT("scene_burn_static_") + How, At.GetLocation(), nullptr, NAME_None, Size);
	else
	{
		const FString Fx = TEXT("scene_burn_piece_") + How; const ADsBreak* Br = ADsBreak::Of(GetWorld()); const AStaticMeshActor* A = !D && Br && Br->Things.IsValidIndex(Thing) ? Br->Things[Thing].A.Get() : nullptr;
		if (D && !D->Whole && D->Bones.Num()) for (int32 k = 0; k < 12; ++k) { const int32 i = k < D->Bones.Num() ? k * FMath::Max(1, D->Bones.Num() / 12) % D->Bones.Num() : FMath::RandRange(0, D->Bones.Num() - 1); const FName Bo = D->Bones[i]; const UBoxComponent* C = D->Bodies.IsValidIndex(i) ? D->Bodies[i].Get() : nullptr; Add(Fx, C ? C->GetComponentLocation() : D->Skin->GetSocketLocation(Bo), D->Skin, Bo, Size); }
		else
		{
			USceneComponent* On = D && D->Whole ? D->Whole.Get() : nullptr; const FBox X = On ? On->Bounds.GetBox() : A ? A->GetStaticMeshComponent()->Bounds.GetBox() : FBox(At.GetLocation() - FVector(40), At.GetLocation() + FVector(40));
			for (int32 k = 0; k < 12; ++k) Add(Fx, FMath::RandPointInBox(X.ExpandBy(-X.GetExtent() * 0.25)), On, NAME_None, Size);
		}
	}
	Burns.Add(B);
}

void ADsScene::Clip(ADsFighter* F, double T0, double T1, int32 Key)
{
	if (!F || T1 <= T0 || F->Chr.Len() < 5 || F->Chr[0] != 'c') return; ADsScene* S = Of(F); if (!S) return; const FString Who = F->Chr.Left(5);
	const TArray<FCue>* L = S->Cues.Find(Who); const TArray<FBreath>* Br = S->Breaths.Find(Who); if (!L && !Br) return; auto Hit = [T0, T1](float T) { return T >= T0 && T < T1; };
	if (L) for (const FCue& C : *L) if (C.Clip == Key && Hit(C.T)) S->Start(C, C.bWorld ? C.X : C.X * FTransform(F->GetActorQuat(), F->GetActorLocation()), nullptr);
	if (!Br) return;
	for (const FBreath& B : *Br) if (B.Clip == Key) S->Breathe(F, B, T1);
	for (const FTold& H : S->Tolds) if (H.Clip == Key && Hit(H.T) && H.Who == Who)
	{

		DsSound::Event(S, H.Name + TEXT("_start")); FTimerHandle Th; const FString Nm = H.Name; S->GetWorldTimerManager().SetTimer(Th, FTimerDelegate::CreateWeakLambda(S, [S, Nm]() { DsSound::Event(S, Nm + TEXT("_end")); }), FMath::Max(H.Len, 0.1f), false);
	}
	for (FHeld& H : S->Held) if (Key && H.Clip == Key && Hit(H.T) && H.Who == Who) S->Let(H);
	for (FBanner& Bn : S->Banners) if (Key && Bn.Clip == Key && Hit(Bn.T) && !Bn.bBurnt) S->Burn(Bn);
	for (const FFlare& X : S->Flares) if (X.Clip == Key && Hit(X.T)) for (const FPot& P : S->Pots) if (P.Set == X.Set)
	{

		FCue C; C.Len = X.Len; C.Fx = TEXT("scene_flowerpot_flareup"); S->Start(C, P.X, nullptr); C.Fx += TEXT("_start"); C.Len = 4; S->Start(C, P.X, nullptr);
	}
	for (const FLit& X : S->Lits) if (X.Clip == Key && Hit(X.T)) if (ADsBreak* Bp = ADsBreak::Of(S->GetWorld())) if (Bp->Things.IsValidIndex(X.Nr) && !Bp->Things[X.Nr].bGone && Bp->Kinds.IsValidIndex(Bp->Things[X.Nr].Kind) && Bp->Kinds[Bp->Things[X.Nr].Kind].bBoom) Bp->Flame(X.Nr);
	for (const FLit& X : S->Lits) if (X.Clip == Key && Hit(X.T)) if (const ADsBreak* B = ADsBreak::Of(S->GetWorld())) if (B->Things.IsValidIndex(X.Nr) && !B->Things[X.Nr].bGone && S->Things.IsValidIndex(X.Nr) && !S->Burns.ContainsByPredicate([&X](const FBurn& Q) { return Q.Thing == X.Nr; })) S->Ignite(S->Things[X.Nr].At, S->Things[X.Nr].bStill, 1, nullptr, X.Nr);
}

void ADsScene::Breathe(ADsFighter* F, const FBreath& B, double T)
{
	USkeletalMeshComponent* M = F->GetMesh(); const USkeletalMesh* Sk = M ? M->GetSkeletalMeshAsset() : nullptr; const FName Head(*(F->Chr.Left(5) + TEXT("_head"))); const bool bBlue = F->Chr.StartsWith(TEXT("c5120")); if (!Sk || T < B.T) return;
	const double Last = FMath::Max3(B.T + B.Len, B.Lt + B.Ll, B.Dt + B.Dl); if (T > Last) { if (Mouth.B == &B) Dark(); return; }
	const FReferenceSkeleton& Rs = Sk->GetRefSkeleton(); int32 Bi = Rs.FindBoneIndex(Head); if (Bi < 0) return; FTransform Rest = FTransform::Identity; for (; Bi >= 0; Bi = Rs.GetParentIndex(Bi)) Rest = Rest * Rs.GetRefBonePose()[Bi];
	int32 k = 0; while (k + 2 < B.K.Num() && B.K[k + 1].T < T) ++k; const FKey& P = B.K[k]; const FKey& Q = B.K[FMath::Min(k + 1, B.K.Num() - 1)]; const float U = Q.T > P.T ? FMath::Clamp(float(T - P.T) / (Q.T - P.T), 0.f, 1.f) : 0;
	const FTransform W = M->GetSocketTransform(Head); auto Go = [&](const FVector& X) { return W.TransformPosition(Rest.InverseTransformPositionNoScale(X)); };
	const FVector O = Go(B.Head), Y = (Go(B.Head + FMath::Lerp(P.Way, Q.Way, U) * 100) - O).GetSafeNormal(), Li = Go(FMath::Lerp(P.Light, Q.Light, U)); if (Y.IsNearlyZero()) return;
	if (!Jaw) { Jaw = NewObject<USceneComponent>(this); Jaw->SetupAttachment(RootComponent); Jaw->SetUsingAbsoluteLocation(true); Jaw->SetUsingAbsoluteRotation(true); Jaw->RegisterComponent(); }
	Jaw->SetWorldLocationAndRotation(O, FRotationMatrix::MakeFromYZ(Y, FMath::Abs(Y.Z) > 0.98 ? FVector::XAxisVector : FVector::ZAxisVector).ToQuat());
	if (Mouth.B != &B || Mouth.F != F) { Dark(); Mouth.F = F; Mouth.B = &B; }
	Mouth.Seen = Now; Mouth.Frame = GFrameCounter; const FVector Blown = Go(FMath::Lerp(P.Wind, Q.Wind, U)), Step = (Blown - Mouth.Wind) * FVector(1, 1, 0); if (Mouth.Went.IsZero()) Mouth.Went = (Y * FVector(1, 1, 0)).GetSafeNormal(); else if (Step.Size() > 2 && Step.Size() < 400) Mouth.Went = FMath::Lerp(Mouth.Went, Step.GetSafeNormal(), 0.2).GetSafeNormal(); Mouth.Wind = Blown; Mouth.bHurts = T >= B.Dt && T < B.Dt + B.Dl;
	const FString Bz = B.Fx.Replace(TEXT("scene_"), TEXT("")) + TEXT("_blaze");
	if (ADsField::Knows(this, Bz))
	{
		if (!Land) { Land = NewObject<USceneComponent>(this); Land->SetupAttachment(RootComponent); Land->SetUsingAbsoluteLocation(true); Land->SetUsingAbsoluteRotation(true); Land->RegisterComponent(); }
		Mouth.Past.Add({ Now, Mouth.Wind }); while (Mouth.Past.Num() > 1 && Now - Mouth.Past[0].Key > 0.97) Mouth.Past.RemoveAt(0, 1, EAllowShrinking::No);
		const double Then = Now - FMath::FRand() * FMath::Min(0.97, Now - Mouth.Past[0].Key); FVector Spot = Mouth.Wind; for (int32 i = Mouth.Past.Num() - 1; i >= 0; --i) if (Mouth.Past[i].Key <= Then || i == 0) { Spot = Mouth.Past[i].Value; break; }
		Land->SetWorldLocationAndRotation(Spot, FRotationMatrix::MakeFromZY(FVector::ZAxisVector, Mouth.Went.IsNearlyZero() ? FVector::YAxisVector : Mouth.Went).ToQuat());
		if (T >= B.Dt - 0.75 && T < B.T + B.Len) { if (!Mouth.Blaze) Mouth.Blaze = ADsField::Play(this, Bz, Land->GetComponentLocation(), Land->GetComponentRotation(), Land, NAME_None, 1); } else ADsField::End(this, Mouth.Blaze);
	}
	if (T < B.T + B.Len) { if (!Mouth.Nr) Mouth.Nr = ADsField::Play(this, B.Fx, O, Jaw->GetComponentRotation(), Jaw, NAME_None, 1); } else ADsField::End(this, Mouth.Nr);

	static TAutoConsoleVariable<float> CvLamp(TEXT("ds.BreathLamp"), 1.f, TEXT("test: share of the strength of the breath's lamps"));
	const float Br = (float)FMath::Clamp(FMath::Min(T - B.Lt, B.Lt + B.Ll - T) / 0.25, 0.0, 1.0), Age = float(T - B.T), Hd = FMath::Min((float)FMath::Clamp((B.T + B.Len - T) / 0.25, 0.0, 1.0), Age < 0.95f ? FMath::Max(0.f, Age) / 0.95f * 0.1f : FMath::Lerp(0.1f, 1.f, FMath::Clamp((Age - 0.95f) / 0.15f, 0.f, 1.f)));
	if ((Br > 0 || Hd > 0) && !Beam)
	{
		Beam = NewObject<USpotLightComponent>(this); Glow = NewObject<UPointLightComponent>(this);
		for (UPointLightComponent* C : { (UPointLightComponent*)Beam.Get(), Glow.Get() }) { const bool bB = C == Beam.Get(); C->SetMobility(EComponentMobility::Movable); C->SetupAttachment(RootComponent); C->SetUsingAbsoluteLocation(true); C->SetUsingAbsoluteRotation(true); C->bUseInverseSquaredFalloff = false; C->LightFalloffExponent = bB ? 0.75f : 2.f;   C->RegisterComponent(); C->SetLightColor(bB ? FLinearColor(1, 0.188f, 0.017f) : FLinearColor(1, 0.1487f, 0), true); C->SetCastShadows(false); C->SetVolumetricScatteringIntensity(0); C->SetAffectTranslucentLighting(false); ADsLook::Everybody(C); }
		Glow->SetAttenuationRadius(800); bEmber = false;
		if (UTexture* T0 = DsCleanLib::Loose(TEXT("/Game/Ds/gobo/T_burn_gobo_anim_2dgobo.T_burn_gobo_anim_2dgobo"))) if (UMaterialInterface* Mg = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ds/gobo/M_gobo.M_gobo"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			UMaterialInstanceDynamic* Mi = UMaterialInstanceDynamic::Create(Mg, this); Mi->SetTextureParameterValue(TEXT("Gobo"), T0); Beam->SetLightFunctionMaterial(Mi); Beam->SetLightFunctionFadeDistance(1e7f); Beam->SetLightFunctionDisabledBrightness(0.1f); Beam->SetLightColor(FLinearColor::White, true); bEmber = true;
		}
	}
	if (Beam)
	{
		const float Sh = CvLamp.GetValueOnGameThread() * ADsLook::Scale; Beam->SetVisibility(Br > 0); Glow->SetVisibility(Hd > 0); Beam->SetIntensity(1e8f / UE_PI * (bEmber ? 1.f : 0.1117f * 1.094f) * Sh * Br); Glow->SetIntensity(1e7f / (4 * UE_PI) * Sh * Hd);
		if (const bool bShade = !bBlue && B.Clip >= 7000; Beam->CastShadows != bShade) Beam->SetCastShadows(bShade);
		Beam->SetOuterConeAngle(FMath::Max(1.f, 15 * Br)); Beam->SetInnerConeAngle(0.5f * Br); Beam->SetAttenuationRadius(FMath::Max(100.f, 2000 * Br));
		Beam->SetWorldLocationAndRotation(Li, Y.ToOrientationQuat()); Glow->SetWorldLocation(O + FVector(0, 0, 200));
	}
}
void ADsScene::Dark() { ADsField::End(this, Mouth.Nr); ADsField::End(this, Mouth.Blaze); Mouth.Went = FVector::ZeroVector; Mouth.Past.Reset(); Mouth.B = nullptr; Mouth.bHurts = false; if (Beam) { Beam->SetVisibility(false); Glow->SetVisibility(false); } }

void ADsScene::Objects()
{
	if (Now - Looked > 2) { Looked = Now; for (TActorIterator<ADsObj> It(GetWorld()); It; ++It) if ((Cues.Contains(It->Model) || Cues.Contains(FString::Printf(TEXT("#%d"), It->Id))) && !Watch.ContainsByPredicate([&It](const FWatch& X) { return X.O == *It; })) { FWatch X; X.O = *It; X.Cur = It->Cur; X.T = It->T; Watch.Add(X); } }
	for (FWatch& X : Watch)
	{
		ADsObj* O = X.O.Get(); if (!O) continue;
		if (const TArray<FCue>* L = Cues.Find(O->Model))
		{

			if (O->Cur != X.Cur || O->T < X.T) { X.Cur = O->Cur; X.T = O->T > 0.5f ? O->T : -0.001f; }
			if (O->T > X.T) { USkeletalMeshComponent* M = O->FindComponentByClass<USkeletalMeshComponent>(); for (const FCue& C : *L) if (C.Clip == O->Cur && C.T >= X.T && C.T < O->T) { const bool bB = M && !C.Bone.IsNone() && M->DoesSocketExist(C.Bone); const FTransform At = C.bWorld ? C.X : C.X * FTransform(O->GetActorQuat(), O->GetActorLocation()); if (bB) Start(C, FTransform(C.X.GetRotation() * O->GetActorQuat(), M->GetSocketLocation(C.Bone)), M); else Start(C, At, nullptr); } X.T = O->T; }
		}
		if (const TArray<FCue>* L = Cues.Find(FString::Printf(TEXT("#%d"), O->Id)))
		{
			if (!O->bBroken) { X.Whole = X.Whole > 0 ? X.Whole : Now; X.Broke = -1; } else if (X.Broke < 0 && X.Whole > 0 && Now - X.Whole > 5) { X.Broke = Now; X.T = -0.001f; X.Whole = 0; }
			if (X.Broke >= 0) { const float T = float(Now - X.Broke); for (const FCue& C : *L) if (C.T >= X.T && C.T < T) Start(C, C.X, nullptr); X.T = T; if (T > 10) X.Broke = -1; }
		}
	}
}

void ADsScene::Candles()
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController(); const APlayerCameraManager* Cm = PC ? PC->PlayerCameraManager.Get() : nullptr; if (!Cm || !Flames.Num()) return; const FVector Eye = Cm->GetCameraLocation(); const FRotationMatrix View(Cm->GetCameraRotation()); const FVector VX = View.GetUnitAxis(EAxis::X), VR = View.GetUnitAxis(EAxis::Y), VU = View.GetUnitAxis(EAxis::Z);
	struct FSee { int32 I; float Far; }; static TArray<FSee> See; See.Reset(); for (int32 i = 0; i < Flames.Num(); ++i) { const FVector D = Flames[i].At - Eye; const double Q = D.SizeSquared(); if (Q < 9e6 && (D | VX) > -20) See.Add({ i, (float)FMath::Sqrt(Q) }); }
	const int32 Want = FMath::Min(See.Num(), 4000); const bool bNew = !Flame || Want > Room; if (!Want && !Flame) return; if (bNew) Room = FMath::Max(64, FMath::Min(4000, Want + Want / 2));
	const int32 N = Room * 4; Pos.SetNumUninitialized(N); Uv.SetNumUninitialized(N); Fr.SetNumUninitialized(N); Rg.SetNumUninitialized(N); Ba.SetNumUninitialized(N); Nor.Init(FVector::UpVector, N); const FVector3f Rgb = FVector3f(120000, 24200, 2280) * ADsField::Self; const float Mx = Rgb.GetMax(), Dim = Mx > ADsField::Cap ? ADsField::Cap / Mx : 1;
	for (int32 k = 0; k < Room; ++k)
	{
		FVector P = Eye - VX * 100, X(0), Y(0); float Op = 0;
		if (k < Want)
		{
			const FFlame& C = Flames[See[k].I]; const double At = Now / 0.25 + See[k].I * 0.618; FRandomStream R(See[k].I * 7919 + int32(FMath::FloorToInt64(At) & 0xFFFFF)); const float T = float(At - FMath::FloorToDouble(At)) * 0.25f, Wd = FMath::Lerp(2.05f, 6.05f, R.FRand()) * C.Size * 0.5f, An = FMath::DegreesToRadians(FMath::Lerp(19.8f, 61.3f, R.FRand()) * T), Cs = FMath::Cos(An), Sn = FMath::Sin(An);
			P = C.At + FVector(0, 0, C.Size); X = (VR * Cs + VU * Sn) * Wd; Y = (VU * Cs - VR * Sn) * Wd; Op = FMath::Clamp((3000 - See[k].Far) / 500, 0.f, 1.f);
		}
		for (int32 c = 0; c < 4; ++c) { const int32 q = k * 4 + c; const bool r = c == 1 || c == 2, d = c >= 2; Pos[q] = P + (r ? X : -X) + (d ? -Y : Y); Uv[q] = FVector2D(r, d); Fr[q] = FVector2D(0, 1); Rg[q] = FVector2D(Rgb.X * Dim, Rgb.Y * Dim); Ba[q] = FVector2D(Rgb.Z * Dim, Op); }
	}
	static const TArray<FColor> NoC; static const TArray<FProcMeshTangent> NoT;
	if (!Flame)
	{
		Flame = NewObject<UProceduralMeshComponent>(this); Flame->SetupAttachment(RootComponent); Flame->SetUsingAbsoluteLocation(true); Flame->SetCollisionEnabled(ECollisionEnabled::NoCollision); Flame->CastShadow = false; Flame->bVisibleInRayTracing = false; Flame->SetAffectDistanceFieldLighting(false); Flame->bUseAsyncCooking = true; Flame->RegisterComponent();
		UMaterialInterface* Mt = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ds/fxp/M_fxp_self.M_fxp_self")); UTexture2D* T = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Ds/fxp/T_candle01_pfx.T_candle01_pfx")); if (Mt) { UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Mt, Flame); if (T) D->SetTextureParameterValue(TEXT("Tex"), T); D->SetVectorParameterValue(TEXT("Grid"), FLinearColor(1, 1, 0, 1)); D->SetScalarParameterValue(TEXT("Soft"), 2); Flame->SetMaterial(0, D); }
	}
	if (bNew) { TArray<int32> Ix; Ix.Reserve(Room * 6); for (int32 i = 0; i < Room; ++i) Ix.Append({ i * 4, i * 4 + 1, i * 4 + 2, i * 4, i * 4 + 2, i * 4 + 3 }); Flame->CreateMeshSection(0, Pos, Ix, Nor, Uv, Fr, Rg, Ba, NoC, NoT, false); } else Flame->UpdateMeshSection(0, Pos, Nor, Uv, Fr, Rg, Ba, NoC, NoT);
}

void ADsScene::FireAt(const UObject* In, const FVector& A, const FVector& B, float R) { if (ADsScene* S = Of(In)) S->Fire(A, B, R); }
void ADsScene::Seek(FBanner& Bn)
{
	if (Bn.bFound) return;

	TArray<double> Bd; Bd.Init(400 * 400, Banners.Num()); for (FBanner& B : Banners) if (!B.bFound) B.Box = FBox(B.At - FVector(60), B.At + FVector(60));
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It) { const UStaticMeshComponent* C = It->GetStaticMeshComponent(); if (!C || !C->GetStaticMesh() || !C->GetStaticMesh()->GetName().Contains(TEXT("banner"))) continue; const FBox X = C->Bounds.GetBox(); for (int32 i = 0; i < Banners.Num(); ++i) if (!Banners[i].bFound) { const double D = X.ComputeSquaredDistanceToPoint(Banners[i].At); if (D < Bd[i]) { Bd[i] = D; Banners[i].Box = X; } } }
	for (FBanner& B : Banners) B.bFound = true;
}
void ADsScene::Burn(FBanner& Bn)
{

	Seek(Bn); Bn.bBurnt = true; FBurn Bu; Bu.Ends = Now + (Bn.Len > 0 ? Bn.Len : 10.0); const FBox In = Bn.Box.ExpandBy(-Bn.Box.GetExtent() * 0.2);

	if (Bn.Fx.Len() > 1) { if (const int32 Nr = ADsField::Play(this, Bn.Fx, Bn.At, Bn.X.Rotator())) Bu.Nrs.Add(Nr); }
	else for (int32 k = 0; k < 12; ++k) if (const int32 Nr = ADsField::Play(this, TEXT("scene_burn_banner_fire"), FMath::RandPointInBox(In))) Bu.Nrs.Add(Nr);
	if (Bn.Len <= 0) DsSound::Cue(this, TEXT("obj_banner_burning"), Bn.Box.GetCenter());
	Burns.Add(Bu); UE_LOG(LogTemp, Display, TEXT("Ds: banner at %s burns (%.0f s)"), *Bn.At.ToString(), Bu.Ends - Now);
}
void ADsScene::Fire(const FVector& A, const FVector& B, float R)
{
	for (FBanner& Bn : Banners)
	{
		if (Bn.bBurnt || Bn.Clip || FMath::PointDistToSegment(Bn.At, A, B) > R + 600) continue; Seek(Bn);
		const FVector C = Bn.Box.GetClosestPointTo(FMath::ClosestPointOnSegment(Bn.Box.GetCenter(), A, B)); if (FMath::PointDistToSegment(C, A, B) <= R + 30) Burn(Bn);
	}
}

void ADsScene::Hold()
{
	ADsLook* Lk = ADsLook::Get(GetWorld()); if (!ADsField::Of(this) || !Lk) return; bHeldOut = true; if (Banners.Num()) Seek(Banners[0]);   UDsParts* Pa = GetWorld()->GetSubsystem<UDsParts>(); int32 Fx = 0, La = 0, Gap = 0;
	for (FHeld& H : Held)
	{
		H.bOn = false; if (H.Fx.Len() > 1) { const int32 N = ADsField::Wait(this, H.Fx, H.X.GetLocation(), false); Fx += N > 0; Gap += !N; }
		if (H.Lamp.Len() > 1) { const int32 N = Lk->Switch(H.Lamp, H.LampAt, Pa ? Pa->RoomNo(H.Room) : -1, false); La += N > 0; Gap += !N; }
	}
	UE_LOG(LogTemp, Display, TEXT("Ds: %d things wait for a message: %d fires and %d lamps are out until then, %d not found"), Held.Num(), Fx, La, Gap);
}

void ADsScene::Let(FHeld& H)
{
	const bool bFirst = !H.bOn; H.bOn = true; int32 N = 0, La = 0;
	if (bFirst)
	{
		if (H.Fx.Len() > 1) N = ADsField::Wait(this, H.Fx, H.X.GetLocation(), true);
		if (H.Lamp.Len() > 1) if (ADsLook* Lk = ADsLook::Get(GetWorld())) { UDsParts* Pa = GetWorld()->GetSubsystem<UDsParts>(); La = Lk->Switch(H.Lamp, H.LampAt, Pa ? Pa->RoomNo(H.Room) : -1, true); }
	}
	int32 Nr = 0; if (H.Kit.Len() > 1 && (bFirst || (H.bAgain && H.Len > 0))) { Nr = ADsField::Play(this, H.Kit, H.X.GetLocation(), H.X.Rotator()); if (Nr && H.Len > 0) Ends.Add({ Nr, Now + H.Len }); }
	UE_LOG(LogTemp, Display, TEXT("Ds: clip %d at %.2f lights %s %s at %s: %d layers, %d lamps, effect %d%s"), H.Clip, H.T, *H.Fx, *H.Kit, *H.X.GetLocation().ToCompactString(), N, La, Nr, bFirst ? TEXT("") : TEXT(" (again)"));
}

static void NexusBodies(UWorld* W, float Dt)
{
	static TArray64<uint8> B; static bool bRead = false; static float Still = 0; if (!bRead) { bRead = true; FFileHelper::LoadFileToArray(B, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/gi_Nexus.bin"))); }
	Still += Dt; if (B.Num() <= 40 || FMemory::Memcmp(B.GetData(), "DSGI", 4) != 0) return; const bool bStill = Still > 5; if (bStill) Still = 0;
	static FDsTurns Turns; static TWeakObjectPtr<UWorld> TurnsOf; const bool bFirst = TurnsOf != W; if (bFirst) { Turns = FDsTurns(); TurnsOf = W; Turns.Gather(W); } Turns.Tick(Dt);
	const int32* I = (const int32*)(B.GetData() + 4); const float* F = (const float*)(B.GetData() + 16); const FIntVector N(I[0], I[1], I[2]); const int64 Cells = (int64)N.X * N.Y * N.Z; if (B.Num() < 40 + Cells * 9) return;
	const FVector O(F[0], F[1], F[2]), S(F[3], F[4], F[5]); const uint16* A = (const uint16*)(B.GetData() + 40); const uint8* D = B.GetData() + 40 + Cells * 6;
	auto Use = [&](UMeshComponent* C, bool bSure)
	{
		UMaterialInterface* M = C->GetMaterial(0); if (!M || !UDsCleanSurface::Loose(M)) return; FVector Amb(0), Dir(0); const FVector U = (C->Bounds.Origin - O) / S * FVector(N) - FVector(0.5);
		if (!DsForm::Dark(C) && U.X >= -1 && U.Y >= -1 && U.Z >= -1 && U.X <= N.X && U.Y <= N.Y && U.Z <= N.Z)
		{
			const FIntVector Q(FMath::FloorToInt(U.X), FMath::FloorToInt(U.Y), FMath::FloorToInt(U.Z)); const FVector R = U - FVector(Q);
			for (int32 k = 0; k < 8; ++k)
			{
				const int64 x = FMath::Clamp(Q.X + (k & 1), 0, N.X - 1), y = FMath::Clamp(Q.Y + (k >> 1 & 1), 0, N.Y - 1), z = FMath::Clamp(Q.Z + (k >> 2 & 1), 0, N.Z - 1), i = ((z * N.Y + y) * N.X + x) * 3;
				const double Wt = ((k & 1) ? R.X : 1 - R.X) * ((k >> 1 & 1) ? R.Y : 1 - R.Y) * ((k >> 2 & 1) ? R.Z : 1 - R.Z); for (int32 c = 0; c < 3; ++c) { FFloat16 H; H.Encoded = A[i + c]; Amb[c] += Wt * H.GetFloat(); Dir[c] += Wt * (D[i + c] / 255.0 * 2 - 1); }
			}
		}
		if (!bSure && Turns.Same(C, Amb, Dir)) return;
		C->SetVectorParameterValueOnMaterials(TEXT("GiAmb"), Amb); C->SetVectorParameterValueOnMaterials(TEXT("GiDir"), Dir); Turns.Note(C, Amb, Dir);
	};
	for (TObjectIterator<USkeletalMeshComponent> It; It; ++It) if (It->GetWorld() == W && It->IsRegistered() && (bFirst || Turns.Fresh(*It) || Turns.Mine(*It))) Use(*It, false);
	if (bStill) Turns.Gather(W);
	Turns.Go(bFirst ? 0 : 0.35, [&](UMeshComponent* C) { if (C->Mobility != EComponentMobility::Static && C->IsA<UStaticMeshComponent>()) Use(C, true); });
	const APlayerCameraManager* Cm = W->GetFirstPlayerController() ? W->GetFirstPlayerController()->PlayerCameraManager.Get() : nullptr; const FVector Eye = Cm ? Cm->GetCameraLocation() : FVector::ZeroVector;
	for (TActorIterator<ADsFighter> It(W); It; ++It) if (!It->IsHidden() && FVector::DistSquared(It->GetActorLocation(), Eye) < FMath::Square(3000.0)) { TInlineComponentArray<UStaticMeshComponent*> Cs; It->GetComponents(Cs); for (UStaticMeshComponent* C : Cs) if (C->IsVisible() && Turns.Mine(C)) Use(C, false); }
}

void ADsScene::Tick(float Dt)
{
	Super::Tick(Dt); Now += Dt; if (bNexus && DsCleanLib::Light(TEXT("Nexus"))) NexusBodies(GetWorld(), Dt); if (!bHeldOut && Held.Num()) Hold(); Candles(); Objects();
	for (int32 i = Ends.Num() - 1; i >= 0; --i) if (Now > Ends[i].At) { ADsField::End(this, Ends[i].Nr); Ends.RemoveAtSwap(i); }
	for (int32 i = Burns.Num() - 1; i >= 0; --i) if (Now > Burns[i].Ends)
	{
		FBurn& B = Burns[i]; for (int32& Nr : B.Nrs) ADsField::End(this, Nr); if (ADsDebris* D = B.D.Get()) { D->Rest(); D->SetActorHiddenInGame(true); }
		if (B.Thing >= 0) if (ADsBreak* Br = ADsBreak::Of(GetWorld())) if (Br->Things.IsValidIndex(B.Thing) && !Br->Things[B.Thing].bGone) { Br->Things[B.Thing].bGone = true; if (AStaticMeshActor* A = Br->Things[B.Thing].A.Get()) { A->SetActorHiddenInGame(true); A->SetActorEnableCollision(false); } }
		Burns.RemoveAtSwap(i);
	}

	if (Mouth.B && (!Mouth.F.IsValid() || (Now - Mouth.Seen > 0.3 && GFrameCounter > Mouth.Frame + 3))) Dark();

	if (Mouth.B && Mouth.bHurts && Banners.Num()) Fire(Mouth.Wind, Mouth.Wind, 2000);

	const FString Live = TEXT("red_dragon_impact_resting_live"), LiveB = TEXT("red_dragon_impact_bol_1_fire_bridge_live"); const bool bLive = ADsField::Knows(this, Live) && ADsField::Knows(this, LiveB);

	auto Own = [&](int32 Clip) { return Clip == 5120 ? FString(TEXT("blue_dragon_impact_bol_4_perch_live")) : Clip == 5121 ? FString(TEXT("blue_dragon_impact_arcade_live")) : Clip == 7007 ? FString(TEXT("red_dragon_impact_bol_2_section_1_live")) : Clip == 7008 ? FString(TEXT("red_dragon_impact_bol_2_section_2_live")) : Clip == 7009 ? FString(TEXT("red_dragon_impact_bol_2_section_3_live")) : Clip ? LiveB : Live; };
	const int32 Spot = !Mouth.B ? -1 : Mouth.F.IsValid() && Mouth.F->Chr.StartsWith(TEXT("c5120")) ? (Mouth.B->Clip <= 7004 ? 5120 : 5121) : Mouth.B->Clip >= 7000 ? Mouth.B->Clip : 0;
	for (FGround& G : Grounds)
	{
		const bool bOn = Mouth.B && Mouth.bHurts && G.Clip == Spot && FVector::DistSquared(G.At, Mouth.Wind) < FMath::Square(Mouth.B->Clip >= 7000 ? 300.0 : 400.0);
		if (bLive) { if (G.Nr && !ADsField::Alive(this, G.Nr) ) G.Nr = 0; if (bOn && !G.Nr) G.Nr = ADsField::Play(this, Own(G.Clip), G.At); continue; }
		if (bOn && !G.Nr) G.Nr = ADsField::Play(this, TEXT("scene_red_dragon_ground_fire"), G.At); else if (!bOn && G.Nr) ADsField::End(this, G.Nr);
	}
}
