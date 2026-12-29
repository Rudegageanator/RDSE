#include "DsLook.h"
#include "DsTurns.h"
#include "DsForm.h"
#include "DsCleanSurface.h"
#include "DsCleanLib.h"
#include "DsFogPage.h"
#include "Kismet/GameplayStatics.h"
#include "DsRest.h"
#include "DsParts.h"
#include "DsMenu.h"
#include "DsMeter.h"
#include "DsField.h"
#include "DsBakedShadow.h"
#include "DsPlayer.h"
#include "DsPeople.h"
#include "Misc/PackageName.h"
#include "Components/SkeletalMeshComponent.h"
#include "UObject/UObjectIterator.h"
#include "Components/PostProcessComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/PointLight.h"
#include "Engine/SpotLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "Async/MappedFileHandle.h"
#include "Misc/Paths.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Engine/Texture2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/Level.h"
#include "Materials/Material.h"
#include "HAL/IConsoleManager.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "RHIShaderPlatform.h"

ADsLook::ADsLook()
{
	PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	PP = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PP")); SetRootComponent(PP); PP->bUnbound = true; PP->Priority = 100;
}

ADsLook* ADsLook::Get(UWorld* W) { static TWeakObjectPtr<ADsLook> One; if (ADsLook* L = One.Get()) if (L->GetWorld() == W && !L->IsActorBeingDestroyed()) return L; One.Reset(); for (TActorIterator<ADsLook> I(W); I; ++I) { One = *I; return *I; } return nullptr; }

static void CodeVar(const TCHAR* N, float V) { IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(N); if (C && C->GetFloat() != V) C->Set(V, ECVF_SetByCode); }
static int32 MarkedLamps = 0, FogLamps = 0;
static FVector V3(const TArray<FString>& A, int32 i) { return FVector(FCString::Atod(*A[i]), FCString::Atod(*A[i + 1]), FCString::Atod(*A[i + 2])); }

static TAutoConsoleVariable<int32> CVarDsShadowSides(TEXT("ds.ShadowSides"), 1, TEXT("Level pieces throw shadow with both faces, as the original's interiors need (shells seen from inside only): 1 on, 0 off. Read when a level's pieces arrive."));

namespace DsShadowSides
{
	struct FPair { TWeakObjectPtr<UStaticMeshComponent> Piece, Twin; bool bOn = true; };
	static TArray<FPair> Pairs; static int32 Way = 1;

	static bool Keeps(const FString& Folder) { return Folder == TEXT("Storms41") || Folder == TEXT("Latria33") || Folder == TEXT("Nexus") || Folder == TEXT("NexusDeep"); }
	static bool Old() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("OldSides")); return b; }

	static void Turn(int32 W)
	{
		Way = W; for (FPair& Q : Pairs) { UStaticMeshComponent* C = Q.Piece.Get(); UStaticMeshComponent* X = Q.Twin.Get(); if (!C || !X) continue; C->SetCastShadow(W == 0); if (X->bVisibleInRayTracing != (W == 2)) { X->bVisibleInRayTracing = W == 2; X->MarkRenderStateDirty(); } X->SetCastShadow(W != 0 && Q.bOn); }
		UE_LOG(LogTemp, Display, TEXT("Ds: %d pieces: shadow thrown by %s"), Pairs.Num(), W == 0 ? TEXT("themselves") : W == 1 ? TEXT("their twins") : TEXT("their twins, for lamps too"));
	}

	static void Sync()
	{

		if (!Way) return; static int32 At = 0; for (int32 n = Pairs.Num() / 16 + 32; n > 0 && Pairs.Num(); --n)
		{
			if (At >= Pairs.Num()) At = 0; FPair& Q = Pairs[At]; UStaticMeshComponent* C = Q.Piece.Get(); UStaticMeshComponent* T = Q.Twin.Get();
			if (!T) { Pairs.RemoveAtSwap(At, EAllowShrinking::No); continue; }
			const bool bOn = C && C->IsRegistered() && C->IsVisible() && !C->bHiddenInGame && C->GetOwner() && !C->GetOwner()->IsHidden();
			if (bOn != Q.bOn) { Q.bOn = bOn; T->SetCastHiddenShadow(bOn); } ++At;
		}
	}
	static int32 Level(ULevel* Lv)
	{

		if (Lv) for (AActor* A : Lv->Actors) if (A && A->ActorHasTag(TEXT("vis22_vista"))) A->SetActorEnableCollision(false);
		{ TArray<FString> F; if (Lv) Lv->GetOutermost()->GetName().ParseIntoArray(F, TEXT("/")); if (!Old() && !Keeps(F.Num() > 1 ? F[1] : FString())) return 0; }
		static UMaterialInterface* M2 = nullptr; static bool bTried = false;
		if (!bTried) { bTried = true; M2 = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ds/sky/M_shadow2.M_shadow2")); if (M2) M2->AddToRoot(); else UE_LOG(LogTemp, Warning, TEXT("Ds: M_shadow2 missing (bash tools/shadow2_ue.sh): walls and roofs throw shadow with one face only")); }
		if (!M2 || !Lv || CVarDsShadowSides.GetValueOnGameThread() == 0) return 0;
		int32 N = 0;
		for (AActor* A : Lv->Actors)
		{
			AStaticMeshActor* S = Cast<AStaticMeshActor>(A); if (!S || S->Tags.Contains(TEXT("ds_sides"))) continue;
			UStaticMeshComponent* C = S->GetStaticMeshComponent(); UStaticMesh* Me = C ? C->GetStaticMesh() : nullptr;
			if (!Me || !C->IsRegistered() || !C->IsVisible() || C->bHiddenInGame || !C->CastShadow || C->bCastShadowAsTwoSided || C->Bounds.BoxExtent.GetMax() < 200) continue;
			bool bOk = C->GetNumMaterials() > 0;
			for (int32 k = 0; k < C->GetNumMaterials() && bOk; ++k) { const UMaterialInterface* Mi = C->GetMaterial(k); bOk = Mi && Mi->GetBlendMode() == BLEND_Opaque && !Mi->IsTwoSided() && !Mi->IsUsingWorldPositionOffset_Concurrent(GMaxRHIShaderPlatform); }
			if (!bOk) continue;
			UStaticMeshComponent* T = NewObject<UStaticMeshComponent>(S, NAME_None, RF_Transient);
			T->SetMobility(C->Mobility); T->SetupAttachment(C); T->SetStaticMesh(Me);
			T->SetCollisionEnabled(ECollisionEnabled::NoCollision); T->SetGenerateOverlapEvents(false); T->SetCanEverAffectNavigation(false);
			T->bAffectDistanceFieldLighting = false; T->bAffectDynamicIndirectLighting = false; T->bVisibleInRayTracing = false; T->bVisibleInReflectionCaptures = false; T->bVisibleInRealTimeSkyCaptures = false;
			T->SetHiddenInGame(true); T->SetCastShadow(true); T->SetCastHiddenShadow(true);
			for (int32 k = 0; k < C->GetNumMaterials(); ++k) T->SetMaterial(k, M2);
			T->RegisterComponent(); if (!T->IsRegistered()) continue;
			C->SetCastShadow(false); S->Tags.Add(TEXT("ds_sides")); Pairs.Add({ C, T, true }); ++N;
		}
		return N;
	}
}

bool ADsLook::Init(const FString& Map)
{
	TArray<FString> Ls; if (!FFileHelper::LoadFileToStringArray(Ls, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/look_") + Map + TEXT(".txt")))) { Destroy(); return false; }
	bOwnFog = true; GiOn = FPackageName::DoesPackageExist(FString::Printf(TEXT("/Game/%s/GI/VT_gi_A"), *Map)) || DsCleanLib::Light(Map) ? 1.f : 0.f; bStoredOnly = GiOn > 0 && Map != TEXT("Storms") && Map != TEXT("Latria") && Map != TEXT("Nexus") && Map != TEXT("NexusDeep");

	for (const TCHAR* Tail : { TEXT(""), TEXT("_2") })
	{
		const FString File = FPaths::ProjectContentDir() / TEXT("Ds/Data/gi_") + Map + Tail + TEXT(".bin"); FGi G; int64 Size = 0; const uint8* R = nullptr;
		FOpenMappedResult Op = FPlatformFileManager::Get().GetPlatformFile().OpenMappedEx(*File);
		if (Op.HasValue()) { G.Handle = TSharedPtr<IMappedFileHandle>(Op.StealValue().Release()); if (G.Handle.IsValid()) G.Region = TSharedPtr<IMappedFileRegion>(G.Handle->MapRegion()); if (G.Region.IsValid()) { R = G.Region->GetMappedPtr(); Size = G.Region->GetMappedSize(); } }
		if (!R) { TSharedRef<TArray64<uint8>> B = MakeShared<TArray64<uint8>>(); if (!IFileManager::Get().FileExists(*File) || !FFileHelper::LoadFileToArray(*B, *File)) continue; G.Whole = B; R = B->GetData(); Size = B->Num(); }
		if (Size <= 40 || FMemory::Memcmp(R, "DSGI", 4) != 0) continue;
		const int32* I = (const int32*)(R + 4); const float* F = (const float*)(R + 16); G.N = FIntVector(I[0], I[1], I[2]); const int64 C = (int64)G.N.X * G.N.Y * G.N.Z; if (Size < 40 + C * 9) continue;
		G.O = FVector(F[0], F[1], F[2]); G.S = FVector(F[3], F[4], F[5]); G.A = (const uint16*)(R + 40); G.D = R + 40 + C * 6; Gi.Add(G);
		UE_LOG(LogTemp, Display, TEXT("Ds: stored light for people %s, %d x %d x %d cells, %s"), *FPaths::GetBaseFilename(File), G.N.X, G.N.Y, G.N.Z, G.Whole.IsValid() ? TEXT("read") : TEXT("mapped"));
	}
	if (Gi.Num())
	{
		static const TMap<FString, TArray<FString>> Of = { { TEXT("Boletaria"), { TEXT("Boletaria"), TEXT("Boletaria13") } }, { TEXT("Stonefang"), { TEXT("Stonefang21") } }, { TEXT("Latria"), { TEXT("Latria31") } }, { TEXT("Storms"), { TEXT("Storms41") } }, { TEXT("Valley"), { TEXT("Valley51") } } };
		TArray<FString> Boxes_ = { Map }; if (const TArray<FString>* B = Of.Find(Map)) Boxes_ = *B;
		if (Boxes_.Num() == Gi.Num()) for (const FString& B : Boxes_) for (const TCHAR* K : { TEXT("VT_gi_A"), TEXT("VT_gi_D") }) if (UTexture* X = LoadObject<UTexture>(nullptr, *FString::Printf(TEXT("/Game/%s/GI/%s.%s"), *B, K, K))) GiPics.Add(X);
		if (GiPics.Num() != Gi.Num() * 2) { UE_LOG(LogTemp, Warning, TEXT("Ds: stored light: %d pictures for %d boxes, borrowed surfaces keep their own"), GiPics.Num(), Gi.Num()); GiPics.Reset(); }
		static const TCHAR* Ms[] = { TEXT("M_char"), TEXT("M_char_augite"), TEXT("M_char_augite_gone"), TEXT("M_char_cut"), TEXT("M_char_cut_gone"), TEXT("M_char_gone"), TEXT("M_char_wpglow"), TEXT("M_char_wpglow_gone"), TEXT("M_skin_wpglow"), TEXT("M_head_wpglow"), TEXT("M_face_wpglow"), TEXT("M_char_cut_wpglow"), TEXT("M_skin_wpglow_gone"), TEXT("M_head_wpglow_gone"), TEXT("M_face_wpglow_gone"), TEXT("M_char_cut_wpglow_gone"), TEXT("M_eye"), TEXT("M_eye_gone"), TEXT("M_face"), TEXT("M_face_gone"), TEXT("M_hair"), TEXT("M_hair_gone"), TEXT("M_head"), TEXT("M_head_gone"), TEXT("M_obj_plain"), TEXT("M_obj_plain_gone"), TEXT("M_obj_trim"), TEXT("M_obj_trim_gone"), TEXT("M_skin"), TEXT("M_skin_gone") };
		for (const TCHAR* M : Ms) if (LoadObject<UMaterial>(nullptr, *FString::Printf(TEXT("/Game/Ds/M/%s.%s"), M, M))) GiMasters.Add(FName(M));
		for (const TCHAR* C : { TEXT(""), TEXT("_cube") }) for (int32 N : { 5, 8, 16, 32 }) GiMasters.Add(FName(*FString::Printf(TEXT("M_ops_cut%s%d_gone"), C, N)));
	}
	UWorld* W = GetWorld(); int32 Gone = 0; bOwnGroup = Map != TEXT("Latria"); WetAt = DsCleanLib::Numbers(TEXT("water"), Map); WetLamps.Reset();
	{
		const double T0 = FPlatformTime::Seconds(); int32 Ns = 0; DsShadowSides::Pairs.Reset(); DsShadowSides::Way = 1; for (ULevel* Lv : W->GetLevels()) Ns += DsShadowSides::Level(Lv);
		CodeVar(TEXT("r.MegaLights.HardwareRayTracing.ForceTwoSided"), DsShadowSides::Old() || Map == TEXT("Storms") || Map == TEXT("Latria") || Map == TEXT("Nexus") || Map == TEXT("NexusDeep") ? 1 : 0); Shades(Map);
		UE_LOG(LogTemp, Display, TEXT("Ds: %d level pieces throw shadow with both faces (ds.ShadowSides), %.2f s"), Ns, FPlatformTime::Seconds() - T0);

		FWorldDelegates::LevelAddedToWorld.AddWeakLambda(this, [this](ULevel* Lv, UWorld* Wd) { if (Wd && Wd == GetWorld()) { const int32 N = DsShadowSides::Level(Lv); if (N) UE_LOG(LogTemp, Display, TEXT("Ds: %d more pieces throw shadow with both faces"), N); } });
	}

	for (TActorIterator<ALight> I(W); I; ++I) if ((I->IsA<APointLight>() || I->IsA<ASpotLight>()) && !I->ActorHasTag(TEXT("x")) && !I->GetOwner()) { I->Destroy(); ++Gone; }
	for (TActorIterator<APostProcessVolume> I(W); I; ++I) I->bEnabled = false;
	for (const FString& L : Ls)
	{
		TArray<FString> Parts, A; L.ParseIntoArray(Parts, TEXT("|")); if (!Parts.Num()) continue; Parts[0].ParseIntoArrayWS(A); if (A.Num() < 2) continue;
		if (A[0] == TEXT("D") && A.Num() >= 7) { FSky Q; Q.Pic = A[1]; Q.Nits = FCString::Atof(*A[2]); Q.Yaw = FCString::Atof(*A[3]); Q.Mean = V3(A, 4); Sky.Add(Q); }
		else if (A[0] == TEXT("V") && A.Num() >= 17)
		{
			FVol V; V.Prio = FCString::Atoi(*A[1]); V.C = V3(A, 2); V.S = V3(A, 5); V.X = V3(A, 8); V.Y = V3(A, 11); V.Z = FVector::CrossProduct(V.X, V.Y); V.Fade = V3(A, 14);
			for (int32 i = 1; i < Parts.Num(); ++i) { TArray<FString> B; Parts[i].ParseIntoArrayWS(B); if (B.Num() >= 4) V.Set.Add({ B[0], V3(B, 1) }); else if (B.Num() == 2 && B[0] == TEXT("part")) V.Part = FCString::Atoi(*B[1]); else if (B.Num() == 2) V.Set.Add({ B[0], FVector(FCString::Atod(*B[1])) }); }
			if (V.Set.ContainsByPredicate([](const TPair<FString, FVector>& K) { return K.Key == TEXT("sh") || K.Key == TEXT("mid") || K.Key == TEXT("hi"); }) && !V.Set.ContainsByPredicate([](const TPair<FString, FVector>& K) { return K.Key == TEXT("off"); })) V.Set.Add({ TEXT("off"), FVector(0) });
			Vols.Add(V);
		}
		else if (A[0] == TEXT("U") && A.Num() >= 14) { FSun S; S.Lux = FCString::Atof(*A[1]); S.Col = V3(A, 2); S.Dir = V3(A, 5); S.C = V3(A, 8); S.S = V3(A, 11); if (A.Num() >= 18) { S.Pic = A[14]; S.Mean = FCString::Atof(*A[15]); S.Drift = FCString::Atof(*A[16]); S.Size = FCString::Atof(*A[17]); } Suns.Add(S); }
	}
	Vols.StableSort([](const FVol& A, const FVol& B) { return A.Prio < B.Prio; });
	{ TArray<FString> Mk; FFileHelper::LoadFileToStringArray(Mk, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/lampx.txt"))); for (const FString& L : Mk) { TArray<FString> A; L.ParseIntoArrayWS(A); if (A.Num() >= 7 && A[0] == Map) MarkOf.Add(FString::Printf(TEXT("%s %d %d %d"), *A[1], FMath::RoundToInt(FCString::Atod(*A[2]) / 4), FMath::RoundToInt(FCString::Atod(*A[3]) / 4), FMath::RoundToInt(FCString::Atod(*A[4]) / 4)), TPair<uint8, uint8>((uint8)FCString::Atoi(*A[5]), (uint8)FCString::Atoi(*A[6]))); } }
	{ TArray<FString> Mk; FFileHelper::LoadFileToStringArray(Mk, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/lampfall.txt"))); for (const FString& L : Mk) { TArray<FString> A; if (L.StartsWith(TEXT("K "))) { L.ParseIntoArrayWS(A); if (A.Num() >= 6 && A[1] == Map) Kept.Add(FVector4(FCString::Atod(*A[2]), FCString::Atod(*A[3]), FCString::Atod(*A[4]), FCString::Atod(*A[5]))); continue; } if (!L.StartsWith(TEXT("N "))) continue; L.ParseIntoArrayWS(A); if (A.Num() >= 7 && A[1] == Map) { const FString Key = FString::Printf(TEXT("%s %d %d %d"), *A[2], FMath::RoundToInt(FCString::Atod(*A[3]) / 4), FMath::RoundToInt(FCString::Atod(*A[4]) / 4), FMath::RoundToInt(FCString::Atod(*A[5]) / 4)); FallOf.Add(Key, (uint8)FCString::Atoi(*A[6])); if (A.Num() >= 12) KeptAway.Add(Key, FVector(FCString::Atod(*A[9]), FCString::Atod(*A[10]), FCString::Atod(*A[11]))); } } }
	{ TArray<FString> Mk; FFileHelper::LoadFileToStringArray(Mk, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/lampk.txt"))); for (const FString& L : Mk) { TArray<FString> A; L.ParseIntoArrayWS(A); if (A.Num() < 8 || (A[0] != Map && A[0] != TEXT("*"))) continue; FKind K; K.bOnly = A[5] == TEXT("1"); K.Fog = FCString::Atof(*A[6]); K.Par = FCString::Atof(*A[7]); KindOf.Add(FString::Printf(TEXT("%s %d %d %d"), *A[1], FMath::RoundToInt(FCString::Atod(*A[2]) / 4), FMath::RoundToInt(FCString::Atod(*A[3]) / 4), FMath::RoundToInt(FCString::Atod(*A[4]) / 4)), K); } }

	auto RowOf = [this](const FString& L) { if (!L.StartsWith(TEXT("V "))) return; const int32 i = L.Find(TEXT("| part ")); if (i != INDEX_NONE) Row = FCString::Atoi(*L.Mid(i + 7)); };
	Row = 0; for (const FString& L : Ls) if (RowOf(L); L.StartsWith(TEXT("L "))) { TArray<FString> A; L.ParseIntoArrayWS(A); if (A.Num() >= 23) Lamp(A); }
	Row = 0; for (const FString& L : Ls) if (L.StartsWith(TEXT("X "))) { TArray<FString> A; L.ParseIntoArrayWS(A); if (A.Num() >= 24) Ripple(A); }
	for (const FString& L : Ls) if (L.StartsWith(TEXT("B "))) { TArray<FString> A; L.ParseIntoArrayWS(A); Box(A); }
	for (const FString& L : Ls) if (L.StartsWith(TEXT("K "))) { TArray<FString> A; L.ParseIntoArrayWS(A); if (A.Num() >= 5) SkySlots.Emplace(A[4] == TEXT("-") ? FString() : A[4], V3(A, 1)); }

	for (const FString& L : Ls) if (L.StartsWith(TEXT("G "))) { TArray<FString> A; L.ParseIntoArrayWS(A); if (A.Num() < 10) continue;
		UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this); M->SetupAttachment(RootComponent); M->SetMobility(EComponentMobility::Movable); M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"))); M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetCastShadow(false); M->bAffectIndirectLightingWhileHidden = true; M->bAffectDynamicIndirectLighting = true; M->bEmissiveLightSource = true; M->SetVisibility(true); M->SetRenderInMainPass(false); M->SetRenderInDepthPass(false); M->SetVisibleInRayTracing(true);
		UMaterialInstanceDynamic* Dy = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ds/sky/M_emit.M_emit")), this); Dy->SetVectorParameterValue(TEXT("Col"), FLinearColor(V3(A, 7) * Scale)); M->SetMaterial(0, Dy); M->RegisterComponent(); M->SetWorldTransform(FTransform(FQuat::Identity, V3(A, 1), V3(A, 4) / 100)); Fills.Add(Dy); FillBox.Add(M); FillCol.Add(V3(A, 7)); }
	Grade = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ds/M_grade.M_grade")), this);

	{ FString Cu; TArray<FString> N; if (Grade && FFileHelper::LoadFileToString(Cu, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/curve.txt"))) && Cu.ParseIntoArrayWS(N) >= 12) { static const TCHAR* K[3] = { TEXT("CuA"), TEXT("CuB"), TEXT("CuC") }; for (int32 k = 0; k < 3; ++k) Grade->SetVectorParameterValue(K[k], FLinearColor(FCString::Atof(*N[k * 4]), FCString::Atof(*N[k * 4 + 1]), FCString::Atof(*N[k * 4 + 2]), FCString::Atof(*N[k * 4 + 3]))); } }
	FPostProcessSettings& S = PP->Settings; S.AddBlendable(Grade, 1);
	S.bOverride_AutoExposureMethod = true; S.AutoExposureMethod = AEM_Histogram; S.bOverride_AutoExposureLowPercent = S.bOverride_AutoExposureHighPercent = true; S.AutoExposureLowPercent = 30; S.AutoExposureHighPercent = 85;
	S.bOverride_AutoExposureSpeedUp = S.bOverride_AutoExposureSpeedDown = true; S.AutoExposureSpeedUp = 3; S.AutoExposureSpeedDown = 1;
	S.bOverride_AutoExposureMinBrightness = S.bOverride_AutoExposureMaxBrightness = S.bOverride_AutoExposureBias = S.bOverride_BloomIntensity = S.bOverride_BloomThreshold = true;
	S.bOverride_LocalExposureHighlightContrastScale = S.bOverride_LocalExposureShadowContrastScale = true; S.LocalExposureHighlightContrastScale = S.LocalExposureShadowContrastScale = 1;
	FDsMeter::Start(); FDsMeter::bWanted = true;
	Skies(); Tick(0);

	if (Map == TEXT("TutorialDragon")) for (FLamp& L : Lamps) if (L.Name.StartsWith(TEXT("Spot_sky_top_shadows"))) { L.Fog = 0; if (ULocalLightComponent* C = L.L.Get()) C->SetVolumetricScatteringIntensity(0); }
	UE_LOG(LogTemp, Display, TEXT("Ds: the game's own light: %d render volumes, %d lamps (%d of mine removed), %d sky parts; %d lamps feed the stored light only, %d are made of parts"), Vols.Num(), Lamps.Num(), Gone, Domes.Num(), OnlyStored, InParts);
	return true;
}

float ADsLook::PartFog(const FVector& P) const { if (!bOwnFog) return 0; for (const FVector4& K : Kept) if (FVector::Dist(P, FVector(K)) < K.W && FMath::Abs(P.Z - K.Z) < 3000) return 0; return Rich; }

const TArray<ADsLook::FPart>& ADsLook::Parts(float Reach)
{
	static TArray<TPair<float, TArray<FPart>>> T; static bool bRead = false;
	if (!bRead)
	{
		bRead = true; TArray<FString> L; FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/lampfall.txt")));
		for (const FString& S : L) { if (!S.StartsWith(TEXT("R "))) continue; TArray<FString> A; S.ParseIntoArrayWS(A); if (A.Num() < 3) continue; auto& Q = T.AddDefaulted_GetRef(); Q.Key = FMath::Loge(FMath::Max(1.f, FCString::Atof(*A[1]) * 100)); for (int32 k = 0, n = FCString::Atoi(*A[2]); k < n && 6 + k * 4 < A.Num(); ++k) Q.Value.Add({ FCString::Atof(*A[3 + k * 4]), FCString::Atof(*A[4 + k * 4]), FCString::Atof(*A[5 + k * 4]), FCString::Atof(*A[6 + k * 4]) }); }
		if (!T.Num()) UE_LOG(LogTemp, Warning, TEXT("Ds: lampfall.txt missing (python tools/lampfall.py --live)"));
	}
	static const TArray<FPart> None; const TArray<FPart>* B = &None; float Bd = 1e9f; const float K = FMath::Loge(FMath::Max(1.f, Reach)); for (const auto& Q : T) if (const float X = FMath::Abs(Q.Key - K); X < Bd) { Bd = X; B = &Q.Value; } return *B;
}

void ADsLook::Lamp(const TArray<FString>& A)
{
	if (A.IsValidIndex(23) && A[23] == TEXT("Spot_portal_bloom")) return;
	auto F = [&](int32 i) { return FCString::Atof(*A[i]); };
	if (A.IsValidIndex(23) && FMath::Abs(F(6)) < 300 && FMath::Abs(F(7)) < 300 && (A[23] == TEXT("point_env") || A[23].StartsWith(TEXT("Point_character_")))) return;

	FKind Kd; if (A.IsValidIndex(23)) if (const FKind* K = KindOf.Find(FString::Printf(TEXT("%s %d %d %d"), *A[23], FMath::RoundToInt(F(6) / 4), FMath::RoundToInt(F(7) / 4), FMath::RoundToInt(F(8) / 4)))) Kd = *K;
	static const bool bAllShine = FParse::Param(FCommandLine::Get(), TEXT("GiLampsShine"));   if (Kd.bOnly && !bAllShine) { ++OnlyStored; return; } if (bAllShine) Kd.Fog = 1;
	const bool bSpot = A[1] == TEXT("1"), bShadow = A[3] == TEXT("1"), bFog = A[4] == TEXT("1"), bFire = A[5] == TEXT("1"); const int32 Fall = FCString::Atoi(*A[2]);
	if (Fall == 2)
	{

		static const float Wt[4] = { 3.2f, 1.75f, 5.475f, 11.206f }; TArray<FString> B = A; B[2] = TEXT("3");
		for (int32 k = 0; k < 4; ++k) { const float Rk = F(16) / (float)(1 << k); B[16] = FString::SanitizeFloat(Rk); B[15] = FString::SanitizeFloat(F(15) * Wt[k] / FMath::Max(1.f, F(16) / 100)); Lamp(B); }
		return;
	}

	const uint8* Fk = Fall == 0 && A.IsValidIndex(23) ? FallOf.Find(FString::Printf(TEXT("%s %d %d %d"), *A[23], FMath::RoundToInt(F(6) / 4), FMath::RoundToInt(F(7) / 4), FMath::RoundToInt(F(8) / 4))) : nullptr; static const bool bOldFall = FParse::Param(FCommandLine::Get(), TEXT("OldLampFall"));   if (bOldFall) Fk = nullptr;
	if (Fk && *Fk == 1 && !PartNow)
	{
		if (!bSpot && !bShadow && bFog && (A.Num() < 31 || A[24] == TEXT("-")) && PartFog(V3(A, 6)) > 0)
			if (const TPair<uint8, uint8>* Mk = MarkOf.Find(FString::Printf(TEXT("%s %d %d %d"), *A[23], FMath::RoundToInt(F(6) / 4), FMath::RoundToInt(F(7) / 4), FMath::RoundToInt(F(8) / 4))); Mk && !Mk->Key)
				if (const FSet Q = At(V3(A, 6)); Q.Sun > 0 && Q.FDir > 0.5f) { const FPart One = { 1.f, 1.f, 26.f / FMath::Max(100.f, F(16)), 1.f }; ++InParts; PartNow = &One; PartNo = 0; Lamp(A); PartNow = nullptr; return; }
		const TArray<FPart>& Pt = Parts(F(16));
		if (Pt.Num()) { ++InParts; for (PartNo = 0; PartNo < Pt.Num(); ++PartNo) { PartNow = &Pt[PartNo]; Lamp(A); } PartNow = nullptr; PartNo = 0; return; }
	}
	FVector P = V3(A, 6); const FVector D = V3(A, 9); UWorld* W = GetWorld(); float I = F(15); const float R = F(16);
	if (const FVector* Away = Fk && *Fk == 2 ? KeptAway.Find(FString::Printf(TEXT("%s %d %d %d"), *A[23], FMath::RoundToInt(F(6) / 4), FMath::RoundToInt(F(7) / 4), FMath::RoundToInt(F(8) / 4))) : nullptr) P += *Away;
	else if (Fall == 0 && (!Fk || *Fk == 2))
	{

		static const FVector Dirs[] = { {1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1},{0.7,0.7,0},{-0.7,0.7,0},{0.7,-0.7,0},{-0.7,-0.7,0},{0.7,0,-0.7},{-0.7,0,-0.7},{0,0.7,-0.7},{0,-0.7,-0.7} };
		const FVector P0 = P;
		for (int32 k = 0; k < 3; ++k)
		{
			FVector Push(0); for (const FVector& Q : Dirs) { FHitResult H; if (W->LineTraceSingleByChannel(H, P, P + Q * 100, ECC_Visibility) && H.Distance > 2) Push += H.ImpactNormal * FMath::Max(0.f, 100.f - FMath::Abs((float)((P - H.ImpactPoint) | H.ImpactNormal))) * 0.4f; }
			if (Push.SizeSquared() < 16) break; P = P0 + (P + Push - P0).GetClampedToMaxSize(100);
		}
		FHitResult H; if (W->LineTraceSingleByChannel(H, P0, P, ECC_Visibility)) P = P0;
	}
	static const bool bLog = FParse::Param(FCommandLine::Get(), TEXT("LampLog")); if (bLog && Fk && *Fk == 2) { const FVector Q = P - V3(A, 6); UE_LOG(LogTemp, Display, TEXT("Ds: KEPT %s %s %s %s | %.1f %.1f %.1f"), *A[23], *A[6], *A[7], *A[8], Q.X, Q.Y, Q.Z); }
	FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; Sp.Owner = this;
	ALight* L = bSpot ? (ALight*)W->SpawnActor<ASpotLight>(P, D.Rotation(), Sp) : (ALight*)W->SpawnActor<APointLight>(P, FRotator::ZeroRotator, Sp); if (!L) return; L->GetLightComponent()->SetMobility(EComponentMobility::Movable); L->SetActorRotation(bSpot ? D.Rotation() : FRotator::ZeroRotator);
	UPointLightComponent* C = Cast<UPointLightComponent>(L->GetLightComponent()); C->SetMobility(EComponentMobility::Movable);

	if (Fall) { C->SetUseInverseSquaredFalloff(false); C->SetLightFalloffExponent(Fall == 1 ? 0.75f : 2.f); if (Fall == 1) I *= 1.094f; } else if (PartNow) { C->SetUseInverseSquaredFalloff(false); C->SetLightFalloffExponent(PartNow->E); I *= PartNow->W; } else C->SetIntensityUnits(ELightUnits::Candelas);
	C->SetLightColor(FLinearColor(F(12), F(13), F(14)), true); C->SetAttenuationRadius(Fall == 1 ? R * 0.92f : PartNow ? R * PartNow->R : R); const bool bMine = bFire && !bShadow && !(A.Num() >= 31 && A[24] != TEXT("-")); static const bool bShade = FParse::Param(FCommandLine::Get(), TEXT("FlamesShadow")); const bool bOwnShade = bMine && (bShade || PartFog(P) <= 0); C->SetCastShadows(bShadow || (bOwnShade && DsOpt::Rays())); if (bOwnShade && !bShadow) C->ComponentTags.Add(TEXT("rayshade")); if (bMine && !bOwnShade) C->ComponentTags.Add(TEXT("flameshade"));     C->SetVolumetricScatteringIntensity(bFog ? (bOwnFog ? Rich : FilmRich) * Kd.Fog * (PartNow ? PartNow->F : 1.f) : 0.f);   C->SetAffectTranslucentLighting(bFog && Fall != 0);
	 C->SetSourceRadius(bFire ? 8 : 2);
	if (USpotLightComponent* S = Cast<USpotLightComponent>(C)) { S->SetOuterConeAngle(FMath::Clamp(F(17), 1.f, 80.f)); S->SetInnerConeAngle(F(18)); }
	FLamp N; N.L = C; N.Low = F(19); N.Ref = F(20); N.EMin = F(21); N.EMax = F(22); N.Seed = Fall == 3 || PartNow ? 100 * FMath::Frac((float)(P.X * 0.0131 + P.Y * 0.0173 + P.Z * 0.0197)) : FMath::FRand() * 100;   N.P = P; N.Own = V3(A, 6);

	if (N.EMax > 0) { const float Fl = FMath::Pow(2.f, FMath::Clamp(At(P, Row).Min, N.EMin, N.EMax) - N.Ref); if (bAdding || PartFog(P) <= 0) { I *= Fl; N.EMax = 0; } else N.Ev = Fl; }
	N.Fog = C->VolumetricScatteringIntensity; N.Fg = bFog && !(PartNow && PartNo) ? Kd.Fog : 0.f; N.Par = PartNow && PartNo ? 0.f : Kd.Par;   N.Whole = PartNow && !PartNo ? 1 / FMath::Max(1e-6f, PartNow->W) : 0.f; N.R = N.Whole > 0 ? R : C->AttenuationRadius; N.bSpot = bSpot; N.I = I * Scale; C->SetIntensity(N.I * N.Ev); Everybody(C);

	if (bOwnGroup) { const FVector At0 = V3(A, 6); for (int32 w = 0; w + 2 < WetAt.Num(); w += 3) if (FVector::DistSquared(At0, FVector(WetAt[w], WetAt[w + 1], WetAt[w + 2])) < 9) { if (C->LightingChannels.bChannel0) C->SetLightingChannels(true, true, true); WetLamps.Add(FVector4(P, R)); break; } }
	 if (A.IsValidIndex(23)) N.Name = A[23]; { static TArray<FString> NoFog; static bool bRead = false; if (!bRead) { bRead = true; FString V; if (FParse::Value(FCommandLine::Get(), TEXT("LampNoFog="), V)) V.ParseIntoArray(NoFog, TEXT(","), true); } for (const FString& K : NoFog) if (N.Name.Contains(K)) { N.Fog = 0; C->SetVolumetricScatteringIntensity(0); } }
	if (A.Num() >= 31)
	{
		const FVector Y = V3(A, 25), Z = V3(A, 28); const FVector Xa = (Y ^ Z).GetSafeNormal(); if (bSpot && (Xa - D.GetSafeNormal()).Size() > 0.02) UE_LOG(LogTemp, Warning, TEXT("Ds: lamp %s: its axes do not give its aim"), *N.Name); L->SetActorRotation(FRotationMatrix::MakeFromXY(Xa, Y).Rotator());
		if (A[24] != TEXT("-")) { N.Gobo = GoboNo(A[24]);
			if (PartFog(P) <= 0) {} else if (UMaterialInterface* G = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Ds/gobo/MI_%s.MI_%s"), *A[24], *A[24]))) { C->SetLightFunctionMaterial(G); C->SetLightFunctionFadeDistance(1e7f); C->SetLightFunctionDisabledBrightness(1.f); N.Mean = FMath::Clamp(GoboMean(N.Gobo), 0.01f, 1.f); } else UE_LOG(LogTemp, Warning, TEXT("Ds: gobo %s missing"), *A[24]); }
	}
	if (A.IsValidIndex(23)) DsBakedShadow::Apply(this, C, A[23], V3(A, 6), A.Num() >= 31 ? V3(A, 25) : FVector::ZeroVector, A.Num() >= 31 ? V3(A, 28) : FVector::ZeroVector);
	if (!C->bAllowMegaLights) N.Mean = 1;
	if (UDsParts* Pa = GetWorld()->GetSubsystem<UDsParts>(); Pa && A.IsValidIndex(23)) N.Room = Pa->RoomOfLamp(N.Name, V3(A, 6));
	Lamps.Add(N);
	if (A.IsValidIndex(23)) if (const TPair<uint8, uint8>* M = MarkOf.Find(FString::Printf(TEXT("%s %d %d %d"), *A[23], FMath::RoundToInt(F(6) / 4), FMath::RoundToInt(F(7) / 4), FMath::RoundToInt(F(8) / 4))))
	{
		if (!PartNo) ++MarkedLamps;
		if (!M->Key) { C->SetDiffuseScale(0); C->SetSpecularScale(0); if (!PartNo) ++FogLamps; }
		else { const uint8 Gr = bOwnGroup ? 2 : M->Value; C->SetLightingChannels(false, Gr == 1, Gr == 2); FMark K; K.L = C; K.P = P; K.D = D.GetSafeNormal(); K.R = R; K.I = (N.Whole > 0 ? I * N.Whole : I) * N.Ev; K.Cos = bSpot ? FMath::Cos(FMath::DegreesToRadians(FMath::Min(170.f, F(17) + 15))) : -1.f; K.Shines = M->Key; K.Group = Gr; Marks.Add(K); }
	}
}

void ADsLook::PicturesNow(const FVector& Cam, float Dt)
{
	if ((PicClock -= Dt) > 0) return; PicClock = 0.25f; constexpr int32 Most = 245; TArray<double, TInlineAllocator<512>> D; for (const FLamp& L : Lamps) if (L.Mean < 1) if (const ULocalLightComponent* C = L.L.Get()) if (C->IsVisible()) D.Add(FVector::DistSquared(L.P, Cam));
	double Edge = 1e30; if (D.Num() > Most) { D.Sort(); Edge = D[Most]; }
	for (FLamp& L : Lamps) if (L.Mean < 1) if (const bool bFar = FVector::DistSquared(L.P, Cam) >= Edge; bFar != L.bFar) { L.bFar = bFar; if (ULocalLightComponent* C = L.L.Get()) C->SetIntensity(C->Intensity * (bFar ? L.Mean : 1 / L.Mean)); }
}

static uint8 LampKind(const AActor* A)
{
	while (A && A->GetAttachParentActor()) A = A->GetAttachParentActor();
	if (const ADsEnemy* E = ::Cast<ADsEnemy>(A)) return E->IsA<ADsPerson>() ? 2 : E->bBoss ? 8 : 4;
	return A && A->IsA<ADsFighter>() ? 2 : 1;
}

static bool IsWater(const UMeshComponent* C)
{
	const UMaterialInterface* M = C->GetNumMaterials() > 0 ? C->GetMaterial(0) : nullptr; return M && M->GetShadingModels().HasShadingModel(MSM_SingleLayerWater);
}

uint8 ADsLook::GroupsAt(uint8 Kind, const FVector& P) const
{

	uint8 Out = bOwnGroup ? 4 : 6;
	for (uint8 g = bOwnGroup ? 2 : 1; g <= 2; ++g)
	{
		float Best = 0; bool bOn = true;
		for (const FMark& M : Marks) if (M.Group == g) { const FVector V = P - M.P; const float D = V.Size(); if (D > M.R + 200) continue; float W = M.I / FMath::Max(1.f, FMath::Square(D / 100)) * (1.01f - FMath::Min(1.f, D / FMath::Max(1.f, M.R))); if (D > 300 && (V / D | M.D) < M.Cos) W *= 0.001f; if (W > Best) { Best = W; bOn = (M.Shines & Kind) != 0; } }
		if (!bOn) Out &= ~(1 << g);
	}
	return Out;
}

static TArray<UMeshComponent*> GNewPieces;

void ADsLook::Groups(bool bAll)
{
	const bool bMarks = Marks.Num() && !(Try.Contains(TEXT("marks")) && Try[TEXT("marks")] <= 0); if (!bMarks && !bOwnGroup) return;

	auto Put = [](UMeshComponent* C, uint8 G) { const FLightingChannels& L = C->LightingChannels; const bool b0 = (G & 1) == 0, b1 = (G & 2) != 0, b2 = (G & 4) != 0; if (L.bChannel0 != b0 || L.bChannel1 != b1 || L.bChannel2 != b2) { C->SetLightingChannels(b0, b1, b2); return 1; } return 0; };
	const APawn* Local = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!GNewPieces.Num()) for (TActorIterator<ADsFighter> I(GetWorld()); I; ++I)
	{

		if (I->IsHidden()) continue; const uint8 Kind = LampKind(*I); uint8 G = GroupsAt(Kind, I->GetActorLocation()); if (bOwnGroup) G |= *I == Local ? 3 : Kind == 2 ? 2 : 0; TInlineComponentArray<UMeshComponent*> Cs; I->GetComponents(Cs); for (UMeshComponent* C : Cs) Put(C, G);
		TArray<AActor*> At; I->GetAttachedActors(At, true, true); for (AActor* A : At) { TInlineComponentArray<UMeshComponent*> Ds; A->GetComponents(Ds); for (UMeshComponent* C : Ds) Put(C, G); }
	}
	if (!Speck)
	{
		Speck = NewObject<UStaticMeshComponent>(this); Speck->SetMobility(EComponentMobility::Movable); Speck->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"))); Speck->SetCollisionEnabled(ECollisionEnabled::NoCollision); Speck->SetCastShadow(false); Speck->SetVisibleInRayTracing(false); Speck->bAffectDynamicIndirectLighting = false; Speck->SetReceivesDecals(false);
		Speck->SetWorldScale3D(FVector(0.001)); Speck->SetBoundsScale(4000); Speck->SetLightingChannels(true, true, true); Speck->RegisterComponent();
	}
	if (!bAll) return;

	const double T0 = FPlatformTime::Seconds(); int32 N = 0, Nn = 0, Nw = 0; bool bSunny = false; for (TObjectIterator<UDirectionalLightComponent> I; I; ++I) bSunny |= I->GetWorld() == GetWorld() && I->IsRegistered() && I->IsVisible() && I->Intensity > 0;
	auto Piece = [&](UMeshComponent* It)
	{
		if (It->GetWorld() != GetWorld() || !It->IsRegistered() || It == Speck) return; bool bHad = false; GroupSeen.Add(It, &bHad); if (bHad) return; ++Nn; const FBox B = It->Bounds.GetBox(); uint8 G = 0;
		for (uint8 g = bOwnGroup ? 2 : 1; bMarks && g <= 2; ++g) { float Best = 0; for (const FMark& M : Marks) if (M.Group == g && FMath::SphereAABBIntersection(M.P, FMath::Square((double)M.R), B)) if (M.I > Best) { Best = M.I; if (M.Shines & 1) G |= (1 << g); else G &= ~(1 << g); } }

		if (!bOwnGroup && IsWater(It)) { G = 1; ++Nw; }
		if (bOwnGroup && IsWater(It))
		{

			bool bOdd = false; for (const FMark& M : Marks) if (M.Group == 2 && M.I > 0.02f && FMath::SphereAABBIntersection(M.P, FMath::Square((double)M.R), B)) bOdd = true; bool bWet = false; for (const FVector4& Q : WetLamps) if (FMath::SphereAABBIntersection(FVector(Q), FMath::Square(Q.W), B)) { bWet = true; break; } G = bOdd && !bSunny && !bWet ? 1 : 5; ++Nw;
		}
		if (G && LampKind(It->GetOwner()) == 1) N += Put(It, G);
	};
	if (GNewPieces.Num()) for (UMeshComponent* C : GNewPieces) Piece(C); else for (TObjectIterator<UMeshComponent> It; It; ++It) Piece(*It);
	if (N || !bGroupsAll) UE_LOG(LogTemp, Display, TEXT("Ds: %d lamps leave somebody out (%d light only the fog); %d of %d pieces near them got a light group (%d of them water, left out by the player's belt lamp), %.0f ms"), MarkedLamps, FogLamps, N, Nn, Nw, (FPlatformTime::Seconds() - T0) * 1000);
	bGroupsAll = true;
}

void ADsLook::Ripple(const TArray<FString>& A)
{
	const bool bEven = A.Num() >= 25 && A[24] == TEXT("-"); auto F = [&](int32 i) { return FCString::Atof(*A[i]); };
	UMaterialInterface* Mt = LoadObject<UMaterialInterface>(nullptr, bEven ? TEXT("/Game/Ds/sky/M_boxlight.M_boxlight") : TEXT("/Game/Ds/sky/M_caustic.M_caustic")); if (!Mt) { UE_LOG(LogTemp, Warning, TEXT("Ds: box light %s: its light function is missing (run tools/boxlight_ue.py)"), *A[23]); return; }

	const FVector O = V3(A, 1), X = V3(A, 4), Y = V3(A, 7), Z = V3(A, 10), H = V3(A, 13) * 0.5;

	const float Far = FMath::Max(3000.f, 3.f * (float)FVector2D(H.X, H.Y).Size() + (float)H.Z); const FVector P = O + Z * Far;
	FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; Sp.Owner = this; ASpotLight* L = GetWorld()->SpawnActor<ASpotLight>(P, (-Z).Rotation(), Sp); if (!L) return; L->GetLightComponent()->SetMobility(EComponentMobility::Movable); L->SetActorRotation((-Z).Rotation());
	USpotLightComponent* C = Cast<USpotLightComponent>(L->GetLightComponent()); C->SetMobility(EComponentMobility::Movable); C->SetUseInverseSquaredFalloff(false); C->SetLightFalloffExponent(0.01f); C->SetLightColor(FLinearColor(F(16), F(17), F(18)), true); C->SetAttenuationRadius(Far + H.Size()); C->SetCastShadows(false); C->SetVolumetricScatteringIntensity(0); C->SetAffectTranslucentLighting(false); Everybody(C);
	const float An = FMath::RadiansToDegrees(FMath::Atan(FVector2D(H.X, H.Y).Size() / (Far - H.Z))); C->SetOuterConeAngle(An + 0.5f); C->SetInnerConeAngle(An); C->MaxDrawDistance = Far + 6000 + FMath::Max(0.f, (float)H.Size() - 1000); C->MaxDistanceFadeRange = 1000;
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Mt, this); auto V = [&](const TCHAR* N, const FVector& Q) { M->SetVectorParameterValue(N, FLinearColor(Q.X, Q.Y, Q.Z)); };
	if (!bEven) if (UTexture* Ct = LoadObject<UTexture>(nullptr, TEXT("/Game/Ds/sky/T_caustic.T_caustic"), nullptr, LOAD_NoWarn | LOAD_Quiet)) M->SetTextureParameterValue(TEXT("Tex"), Ct);
	V(TEXT("O"), O); V(TEXT("AX"), X / H.X);
 V(TEXT("AY"), Y / H.Y); V(TEXT("AZ"), Z / H.Z); V(TEXT("Fall"), FVector(F(20), F(21), F(22))); C->SetLightFunctionMaterial(M); C->SetIntensity(F(19) * Scale);

	C->bAllowMegaLights = false; C->SetLightFunctionFadeDistance(1e7f); C->MarkRenderStateDirty();
	FRipple N; N.L = C; N.O = O; N.Rad = H.Size(); N.I = C->Intensity; Ripples.Add(N);
}

void ADsLook::RipplesSeen(const APlayerController* PC, const FVector& Cam)
{
	if (!Ripples.Num() || !PC || !PC->PlayerCameraManager) return; const FVector Fw = PC->PlayerCameraManager->GetCameraRotation().Vector(); const float Half = FMath::Atan(FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(PC->PlayerCameraManager->GetFOVAngle(), 20.f, 150.f) * 0.5f)) * 1.2f) + 0.25f, Kb = T(TEXT("box"));
	for (FRipple& R : Ripples) if (USpotLightComponent* C = R.L.Get())
	{
		const FVector V = R.O - Cam; const float D = V.Size(), Far = 6000 + FMath::Max(0.f, R.Rad - 1000); const float K = FMath::Clamp((Far - (D - R.Rad)) / 1000, 0.f, 1.f); bool bOn = K > 0 && Kb > 0;
		if (bOn && D > R.Rad) bOn = FMath::Acos(FMath::Clamp((float)(V / D | Fw), -1.f, 1.f)) - FMath::Asin(FMath::Min(1.f, R.Rad / D)) < Half;
		if (bOn != R.bOn) { R.bOn = bOn; C->SetVisibility(bOn); } if (bOn && C->Intensity != R.I * K * Kb) C->SetIntensity(R.I * K * Kb);
	}
}

ULocalLightComponent* ADsLook::Add(const FString& Line) { TArray<FString> A; Line.ParseIntoArrayWS(A); const int32 Was = Lamps.Num(); if (A.Num() >= 23) { bAdding = true; Lamp(A); bAdding = false; } return Lamps.Num() > Was ? Lamps.Last().L.Get() : nullptr; }
int32 ADsLook::Switch(const FString& Name, const FVector& At, int32 Room, bool bOn)
{
	const UDsParts* Pa = GetWorld()->GetSubsystem<UDsParts>(); int32 N = 0;
	for (FLamp& L : Lamps) if (L.Name == Name && FVector::DistSquared(L.Own, At) < 9 && (Room < 0 || L.Room < 0 || L.Room == Room)) if (ULocalLightComponent* C = L.L.Get())
	{
		const bool bDrawn = L.Room < 0 || !Pa || Pa->RoomOn(L.Room); L.bRoomOff = bOn && !bDrawn; C->SetVisibility(bOn && bDrawn); ++N;
	}
	return N;
}
void ADsLook::Switch(const FString& Name, bool bOn) { for (FLamp& L : Lamps) if (L.Name == Name) if (ULocalLightComponent* C = L.L.Get()) C->SetVisibility(bOn); }

static TArray<TWeakObjectPtr<UStaticMeshComponent>> SkyAlong;

void ADsLook::Skies()
{
	SkyAlong.Reset(); for (TActorIterator<AStaticMeshActor> I(GetWorld()); I; ++I) if (I->ActorHasTag(TEXT("sky_round")) && I->GetStaticMeshComponent()) { I->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable); SkyAlong.Add(I->GetStaticMeshComponent()); }
	UMaterialInterface* Md = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ds/sky/M_dome.M_dome")); UMaterialInterface* Mv = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ds/sky/M_vista.M_vista")); Shared = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Ds/sky/C_look.C_look"));
	for (TActorIterator<AStaticMeshActor> I(GetWorld()); I; ++I)
	{
		UStaticMeshComponent* C = I->GetStaticMeshComponent(); if (!C || !C->GetStaticMesh()) continue;
		for (int32 m = 0; m < C->GetNumMaterials(); ++m) if (UMaterialInterface* M = C->GetMaterial(m))
		{
			const FString B = M->GetBaseMaterial() ? M->GetBaseMaterial()->GetName() : FString(); if (B != TEXT("M_sky") && B != TEXT("M_tutsky")) continue;
			const FString N = M->GetName(); const bool bRing = N.Contains(TEXT("mountains")), bGround = N.Contains(TEXT("background")); UMaterialInstanceDynamic* Dy = UMaterialInstanceDynamic::Create(bRing || bGround ? Mv : Md, this); C->SetMaterial(m, Dy); C->SetMobility(EComponentMobility::Movable); C->SetCastShadow(false); C->SetVisibleInRayTracing(false); C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			if (bRing || bGround)
			{

				UTexture* Own = nullptr; M->GetTextureParameterValue(FHashedMaterialParameterInfo(TEXT("Sky")), Own); const bool bOwn = bGround && Own && Own->GetName().Contains(TEXT("sky_")) && Own->GetName().Contains(TEXT("background"));
				const FString T = bGround ? TEXT("sky_boletarian_background_01") : N.Contains(TEXT("_01")) ? TEXT("boletaria_mountains_01") : N.Contains(TEXT("_02")) ? TEXT("boletaria_mountains_02") : TEXT("boletaria_mountains_03");
				Dy->SetTextureParameterValue(TEXT("Tex"), bOwn ? Own : LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Ds/sky/T_%s.T_%s"), *T, *T))); Dy->SetScalarParameterValue(TEXT("Low"), T.EndsWith(TEXT("s_01")) ? 0.44f : T.EndsWith(TEXT("s_02")) ? 0.2f : 0.f); Vistas.Add(Dy);
			}
			else Domes.Add(Dy);

			if (!bRing) { C->ComponentTags.AddUnique(TEXT("sky")); const FVector E = C->GetStaticMesh()->GetBounds().BoxExtent; C->SetWorldScale3D(FVector((bGround ? 190000 : 200000) / FMath::Max(1.0, FMath::Max(E.X, E.Y)))); Round.Add(C); }
		}
	}
}

void ADsLook::Box(const TArray<FString>& A)
{
	if (A.Num() < 30 || FogBoxes.Num() >= 288) return; auto F = [&](int32 i) { return FCString::Atof(*A[i]); };
	const FVector Sz = V3(A, 5), H = FVector::Max(Sz * 0.5, FVector(1)), X = V3(A, 8) / H.X, Y = V3(A, 11) / H.Y; FFogBox B; B.bAdd = A[1] == TEXT("1"); B.C = V3(A, 2); B.R = H.Size() + F(28) * 100; B.Near = F(25); B.Fade = F(26); B.bFar = A[27] == TEXT("1"); B.bVoid = A[29] == TEXT("void"); if (!B.bVoid && A[29] != TEXT("-")) B.Part = A[29];
	B.V[0] = FLinearColor(B.C.X, B.C.Y, B.C.Z, B.R * B.R); B.V[1] = FLinearColor(X.X, X.Y, X.Z, 1 / F(14)); B.V[2] = FLinearColor(Y.X, Y.Y, Y.Z, 1 / F(15)); B.V[3] = FLinearColor(H.X * H.Y / H.Z, 1 / F(16), 1 / F(17), F(18)); B.V[4] = FLinearColor(F(20), F(21), F(22), F(19)); B.V[5] = FLinearColor(0, F(28) * 100 / H.Z, A.Num() > 30 ? F(30) : 1.f, 0); if (UDsParts* Pa = GetWorld()->GetSubsystem<UDsParts>()) B.Room = Pa->RoomOfFog(A[23], B.C); FogBoxes.Add(B);
}

void ADsLook::Shades(const FString& Map)
{
	Shade.Reset(); TArray<FString> L; FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/shade.txt"))); UDsParts* Pa = GetWorld()->GetSubsystem<UDsParts>(); TMap<FString, UStaticMesh*> Ms; int32 Miss = 0, Unknown = 0;
	for (const FString& S : L)
	{
		TArray<FString> A; S.ParseIntoArrayWS(A); if (A.Num() < 15 || A[0] != TEXT("S") || A[1] != Map || DsShadowSides::Keeps(A[2])) continue;
		UStaticMesh** M = Ms.Find(A[4]); if (!M) M = &Ms.Add(A[4], LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Ds/shade/%s.%s"), *A[4], *A[4]), nullptr, LOAD_NoWarn | LOAD_Quiet)); if (!*M) { ++Miss; continue; }
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this); C->SetMobility(EComponentMobility::Static); C->SetStaticMesh(*M); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetGenerateOverlapEvents(false); C->SetCanEverAffectNavigation(false);
		C->bAffectDistanceFieldLighting = false; C->bAffectDynamicIndirectLighting = false; C->bVisibleInReflectionCaptures = false; C->bVisibleInRealTimeSkyCaptures = false; C->SetReceivesDecals(false); C->SetHiddenInGame(true); C->SetCastShadow(true); C->SetCastHiddenShadow(true);
		C->SetRelativeLocation_Direct(V3(A, 5)); C->SetRelativeRotation_Direct(FQuat(FCString::Atod(*A[8]), FCString::Atod(*A[9]), FCString::Atod(*A[10]), FCString::Atod(*A[11])).GetNormalized().Rotator()); C->SetRelativeScale3D_Direct(V3(A, 12)); C->RegisterComponent();
		FShade Q; Q.C = C; Q.Part = A[2]; Q.Room = Pa ? Pa->RoomNo(A[3]) : -1; Unknown += Q.Room < 0; Shade.Add(Q);
	}
	UE_LOG(LogTemp, Display, TEXT("Ds: %d light blockers of the original (%d models, %d not imported, %d in rooms this world's file does not know)"), Shade.Num(), Ms.Num(), Miss, Unknown);
}

void ADsLook::ShadesNow()
{
	const UDsParts* Pa = GetWorld()->GetSubsystem<UDsParts>(); const float* K = Try.Find(TEXT("shade")); const bool bNone = K && *K <= 0; int32 On = 0, New = 0;
	for (FShade& Q : Shade) if (UStaticMeshComponent* C = Q.C.Get()) { const bool b = !bNone && (!Pa || (Q.Room >= 0 && !Pa->ZoneName().IsEmpty() ? Pa->RoomOn(Q.Room) : Pa->Shown(Q.Part))); On += b; if (b != Q.bOn) { Q.bOn = b; C->SetCastHiddenShadow(b); ++New; } }
	if (New) UE_LOG(LogTemp, Display, TEXT("Ds: %d of %d light blockers stand in the way now, %d changed"), On, Shade.Num(), New);
}

void ADsLook::RoomsNow()
{
	const UDsParts* Pa = GetWorld()->GetSubsystem<UDsParts>(); if (!Pa || Pa->ZoneTurn() == RoomTurn) return; RoomTurn = Pa->ZoneTurn(); int32 Nn = 0, Off = 0;
	for (FLamp& L : Lamps) if (L.Room >= 0) if (ULocalLightComponent* C = L.L.Get())
	{
		++Nn; if (Pa->RoomOn(L.Room)) { if (L.bRoomOff) { L.bRoomOff = false; C->SetVisibility(true); } } else { ++Off; if (!L.bRoomOff && C->IsVisible()) { L.bRoomOff = true; C->SetVisibility(false); } }
	}
	UE_LOG(LogTemp, Display, TEXT("Ds: zone %s: %d of %d lamps stand in rooms, %d of them out"), *Pa->ZoneName(), Nn, Lamps.Num(), Off);
}

double ADsLook::FFogBox::At(const FVector& P) const
{
	const FVector D = P - C, X(V[1].R, V[1].G, V[1].B), Y(V[2].R, V[2].G, V[2].B); const double Qx = FMath::Abs(D | X), Qy = FMath::Abs(D | Y), Qz = (D | (X ^ Y)) * V[3].R; auto Cl = [](double K) { return FMath::Clamp(K, 0.0, 1.0); };
	return FMath::Pow(Cl((1 - Qx) * V[1].A) * Cl((1 - Qy) * V[2].A) * Cl(FMath::Min((1 - Qz) * V[3].G, (1 + Qz) * V[3].B)), (double)V[3].A);
}

namespace { constexpr int32 FogFrame = 8, FogBin = 12, FogList = 126, FogFirst = 198, FogMost = 288, FogNz = 20, FogNx = 12, FogNy = 6; }

void ADsLook::FogBins(const TArray<int32, TInlineAllocator<320>>& L, const FVector& Cam, const FRotator& Turn, double Tx, double Ty, TFunctionRef<void(int32, const FLinearColor&)> Put)
{
	const FRotationMatrix M(Turn); const FVector Fw = M.GetScaledAxis(EAxis::X), Rt = M.GetScaledAxis(EAxis::Y), Up = M.GetScaledAxis(EAxis::Z); const bool bAll = T(TEXT("fogbins")) <= 0; const int32 N = L.Num(), W = FMath::DivideAndRoundUp(N, 24);
	if (Bins.Of.Num() == N && (!N || !FMemory::Memcmp(Bins.Of.GetData(), L.GetData(), N * sizeof(int32))) && Bins.bAll == bAll && FVector::DistSquared(Bins.Cam, Cam) < 2500 && (Bins.Fw | Fw) > 0.9994 && (Bins.Up | Up) > 0.9994 && FMath::Abs(Bins.Tx - Tx) < 0.02 * Tx) return;
	Bins.Of = TArray<int32>(L.GetData(), N); Bins.bAll = bAll; Bins.Cam = Cam; Bins.Fw = Fw; Bins.Up = Up; Bins.Tx = Tx;
	constexpr double Near = 100, Far = 300000; const double Zs = FogNz / FMath::Log2(Far / Near); TArray<uint32, TInlineAllocator<480>> Bit; Bit.SetNumZeroed((FogNz + FogNx + FogNy) * W);
	auto Set = [&](int32 Row, int32 a, int32 b, int32 k) { for (int32 i = Row + a; i <= Row + b; ++i) Bit[i * W + k / 24] |= 1u << (k % 24); };
	auto Deep = [&](double Z) { return Z <= Near ? 0 : FMath::Clamp(FMath::FloorToInt32(FMath::Log2(Z / Near) * Zs), 0, FogNz - 1); };

	auto Side = [](double X, double Z, double R, double Tan, int32 Num, int32& a, int32& b)
	{
		a = 0; b = Num - 1; const double D = FMath::Sqrt(X * X + Z * Z); if (D <= R) return true; const double C = FMath::Atan2(X, Z), H = FMath::Asin(R / D); if (C - H >= UE_DOUBLE_HALF_PI || C + H <= -UE_DOUBLE_HALF_PI) return false;
		auto To = [&](double A) { return A <= -1.57 ? 0 : A >= 1.57 ? Num - 1 : FMath::Clamp(FMath::FloorToInt32((FMath::Tan(A) / Tan * 0.5 + 0.5) * Num), 0, Num - 1); }; a = To(C - H); b = To(C + H); return true;
	};
	for (int32 k = 0; k < N; ++k)
	{
		if (bAll) { Set(0, 0, FogNz + FogNx + FogNy - 1, k); continue; }
		const FFogBox& B = FogBoxes[L[k]]; const FVector D = B.C - Cam; const double R = B.R * 1.001 + 5, Z = D | Fw; int32 a = 0, b = 0, c = 0, d = 0; if (Z + R < 1 || !Side(D | Rt, Z, R, Tx, FogNx, a, b) || !Side(D | Up, Z, R, Ty, FogNy, c, d)) continue;
		Set(0, Deep(Z - R), Deep(Z + R), k); Set(FogNz, a, b, k); Set(FogNz + FogNx, c, d, k);
	}
	const FVector Rs = Rt * (FogNx / (2 * Tx)), Us = Up * (FogNy / (2 * Ty)); Put(FogFrame, FLinearColor(Cam.X, Cam.Y, Cam.Z, W)); Put(FogFrame + 1, FLinearColor(Fw.X, Fw.Y, Fw.Z, Zs)); Put(FogFrame + 2, FLinearColor(Rs.X, Rs.Y, Rs.Z, 0)); Put(FogFrame + 3, FLinearColor(Us.X, Us.Y, Us.Z, 0));
	auto F = [&](int32 i) { return Bit.IsValidIndex(i) ? float(Bit[i]) : 0.f; }; for (int32 i = 0; i < Bit.Num(); i += 4) Put(FogBin + i / 4, FLinearColor(F(i), F(i + 1), F(i + 2), F(i + 3)));
}

void ADsLook::BoxesNow(const FSet& S, const FVector& Cam, const APlayerController* PC, float Dt)
{
	UMaterialParameterCollectionInstance* I = FogSet ? GetWorld()->GetParameterCollectionInstance(FogSet) : nullptr; if (!I) return; const bool bNew = !Sent.Num(); if (bNew) Sent.SetNumZeroed(FogFirst + 6 * FogMost);
	static const FName Base(TEXT("v")); auto Put = [&](int32 i, const FLinearColor& V) { if (Sent[i] == V) return; Sent[i] = V; I->SetVectorParameterValue(FName(Base, i + 1), V); };
	if (bNew) { for (int32 b = 0; b < FogBoxes.Num(); ++b) for (int32 k = 0; k < 5; ++k) Put(FogFirst + b * 6 + k, FogBoxes[b].V[k]); Put(4, FLinearColor(0.0024f, 7.0f, 0.0020f, 4.6f)); Put(5, FLinearColor(0, 1, 0, 0));   }
	const float D0 = S.FDen * 0.01f * T(TEXT("fog")), Reach = 300000 * T(TEXT("fogfar")); Put(1, FLinearColor(D0 * float(S.FCol.Z / 3 + S.FAbs), S.FK, S.FH, S.FA)); Put(2, FLinearColor(S.FCol.X * D0, S.FCol.Y * D0, S.FCol.Z * D0, 1 / Rich)); if (S.FA != 0) Put(3, FLinearColor(FMath::GridSnap(Cam.X, 200.0), FMath::GridSnap(Cam.Y, 200.0), FMath::GridSnap(Cam.Z, 200.0), 0));
	const UDsParts* Pa = GetWorld()->GetSubsystem<UDsParts>(); FVector Fw(1, 0, 0); FRotator Turn(ForceInit); float Half = UE_PI; double Tx = 4, Ty = 4;
	if (PC && PC->PlayerCameraManager)
	{
		int32 Vx = 16, Vy = 9; PC->GetViewportSize(Vx, Vy); const float Wide = FMath::Max(1.f, (float)Vx / FMath::Max(1, Vy) / (16.f / 9)); Turn = PC->PlayerCameraManager->GetCameraRotation(); Fw = Turn.Vector();
		const double Lens = FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(PC->PlayerCameraManager->GetFOVAngle(), 5.f, 150.f) * 0.5f)); Tx = Lens * Wide; Ty = Lens * 9 / 16;
		Half = FMath::Atan(Lens * Wide * 1.2f) + 0.2f;
	}
	if (AirM)
	{
		const FString Here = Pa ? Pa->Here() : FString(); int32 g = 0; if (Gi.Num() > 1) g = Here.IsEmpty() ? (((Cam - Gi[0].O).GetMin() < 0 || (Gi[0].O + Gi[0].S - Cam).GetMin() < 0) ? 1 : 0) : (Here.EndsWith(TEXT("13")) || Here.EndsWith(TEXT("14")) ? 1 : 0);
		if (g != FogGi && GiPics.IsValidIndex(g * 2) && Gi.IsValidIndex(g)) { FogGi = g; AirM->SetTextureParameterValue(TEXT("GiA"), GiPics[g * 2]); AirM->SetVectorParameterValue(TEXT("GiO"), FLinearColor(Gi[g].O)); AirM->SetVectorParameterValue(TEXT("GiS"), FLinearColor(Gi[g].S)); }
		FVector Sk = SkySlots.Num() ? SkySlots[0].Value : FVector::ZeroVector; for (const TPair<FString, FVector>& K : SkySlots) if (K.Key == Here) Sk = K.Value; SkySlot = SkySlot.X < 0 ? Sk : FMath::Lerp(SkySlot, Sk, (double)FMath::Min(1.f, Dt * 2));
		const FVector Sn = SkySlot * (Scale * (1 - S.Shut));   const FLinearColor Q(Sn.X, Sn.Y, Sn.Z, T(TEXT("foggi"))); if (!Q.Equals(FogSky, 1e-6f)) { FogSky = Q; AirM->SetVectorParameterValue(TEXT("GiSky"), Q); }
	}
	TArray<int32, TInlineAllocator<320>> L; int32 Rep = 0;
	for (int32 b = 0; b < FogBoxes.Num(); ++b)
	{
		FFogBox& B = FogBoxes[b]; const float Want = !Pa || (B.Room >= 0 && !Pa->ZoneName().IsEmpty() ? Pa->RoomOn(B.Room) : B.Part.IsEmpty() || Pa->Shown(B.Part)) ? 1.f : 0.f; B.Share = B.Share < 0 ? Want : FMath::Clamp(B.Share + (Want > B.Share ? Dt : -Dt) / 2, FMath::Min(Want, B.Share), FMath::Max(Want, B.Share)); if (B.Share <= 0) continue;
		const FVector To = B.C - Cam; const double D = To.Size(); if (D > B.R && (D - B.R > Reach || FMath::Acos(FMath::Clamp((To | Fw) / D, -1.0, 1.0)) - FMath::Asin(B.R / D) > Half)) continue;
		float K = B.Share; if (B.Fade > 0) { const float Q = FMath::Clamp((B.Near + B.Fade - float(D) / 100) / B.Fade, 0.f, 1.f); K *= B.bFar ? 1 - Q : Q; } if (K < 0.004f) continue;
		Put(FogFirst + b * 6 + 5, FLinearColor(FMath::RoundToFloat(K * 256) / 256, B.V[5].G, B.V[5].B, 0)); L.Add(b); if (!B.bAdd) ++Rep;
	}
	for (int32 k = 0; k < L.Num(); k += 4) Put(FogList + k / 4, FLinearColor(L[k], L.IsValidIndex(k + 1) ? L[k + 1] : 0, L.IsValidIndex(k + 2) ? L[k + 2] : 0, L.IsValidIndex(k + 3) ? L[k + 3] : 0));
	FogBins(L, Cam, Turn, Tx, Ty, Put); Put(0, FLinearColor(L.Num(), Rep, Reach, T(TEXT("mist")))); if (L.Num() > MostBoxes + 4) { MostBoxes = L.Num(); UE_LOG(LogTemp, Display, TEXT("Ds: fog: %d of %d boxes in sight, %d of them replace"), L.Num(), FogBoxes.Num(), Rep); }
}

static void FogGrid(bool bOurs)
{
	static const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("OldFogGrid")); if (bOld) { if (bOurs) CodeVar(TEXT("r.VolumetricFog.DepthDistributionScale"), 14); return; }
	FViewport* Vp = GEngine && GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr; const float High = Vp ? Vp->GetSizeXY().Y : 0; if (High < 100) return;
	static IConsoleVariable* Sp = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage")); const float Sc = Sp && Sp->GetFloat() > 0 ? Sp->GetFloat() / 100 : 1.f; static IConsoleVariable* Vf = IConsoleManager::Get().FindConsoleVariable(TEXT("r.VolumetricFog")); const bool bFog = !Vf || Vf->GetInt() != 0; const UGameUserSettings* Gs = GEngine ? GEngine->GetGameUserSettings() : nullptr; const int32 Fq = bFog ? FMath::Clamp(Gs ? Gs->GetVisualEffectQuality() : 3, 0, 3) : -1;

	static const float Rows[5] = { 24, 45, 45, 90, 120 }, Part[5] = { 0.34f, 0.67f, 0.67f, 0.84f, 1.f }; const float Px = FMath::Clamp(FMath::RoundToFloat(High * Sc / Rows[Fq + 1]), 3.f, 64.f);
	static float WasPx = 0; static int32 WasOurs = -1; const int32 Ask = int32(bOurs) + 2 * (Fq + 1); if (Px == WasPx && WasOurs == Ask) return; WasPx = Px; WasOurs = Ask;
	CodeVar(TEXT("r.VolumetricFog.GridPixelSize"), Px); CodeVar(TEXT("r.MegaLights.Volume.GridPixelSize"), Px); CodeVar(TEXT("r.MegaLights.Volume.DownsampleMode"), 0); CodeVar(TEXT("r.MegaLights.Volume.GuideByHistory"), Fq >= 2); CodeVar(TEXT("r.MegaLights.Volume.NumSamplesPerVoxel"), Fq >= 2 ? 4 : 2); CodeVar(TEXT("r.MegaLights.Volume.MinSampleWeight"), 0.0005f); CodeVar(TEXT("r.MegaLights.Volume.MaxShadingWeight"), Fq >= 2 ? 2 : 3); CodeVar(TEXT("r.VolumetricFog.HistoryWeight"), 0.96f); CodeVar(TEXT("r.VolumetricFog.LightSoftFading"), 1);
	const float Deep = FMath::RoundToFloat((bOurs ? 72 : 128) * Part[Fq + 1] / 4) * 4; CodeVar(TEXT("r.VolumetricFog.GridSizeZ"), Deep); CodeVar(TEXT("r.MegaLights.Volume.GridSizeZ"), Deep); CodeVar(TEXT("r.VolumetricFog.DepthDistributionScale"), bOurs ? 7.35f * Deep / 72 : 32.f * Deep / 128);
}
void DsGridWithoutLook(UWorld* W)
{
	static bool bDid = false; if (!W || !W->HasBegunPlay() || ADsLook::Get(W)) return; const UGameUserSettings* G = GEngine ? GEngine->GetGameUserSettings() : nullptr; static IConsoleVariable* Vf = IConsoleManager::Get().FindConsoleVariable(TEXT("r.VolumetricFog"));
	if (const bool bShow = !Vf || Vf->GetInt() != 0; Vf) for (TActorIterator<AExponentialHeightFog> I(W); I; ++I) if (UExponentialHeightFogComponent* F = I->GetComponent(); F && F->IsVisible() != bShow) F->SetVisibility(bShow);
	const bool bLess = (G && G->GetVisualEffectQuality() < 3) || (Vf && Vf->GetInt() == 0); if (!bLess && !bDid) return; bDid = true; FogGrid(false);
}
void ADsLook::EndPlay(const EEndPlayReason::Type Why) { FDsMeter::bWanted = false; if (bOwnFog) { FogGrid(false); CodeVar(TEXT("r.MegaLights.HardwareRayTracing.ForceTwoSided"), 1);   } if (BounceNow == 0) { CodeVar(TEXT("r.Lumen.DiffuseIndirect.Allow"), 1); CodeVar(TEXT("r.Lumen.HardwareRayTracing.HitLighting.Skylight"), 2); } Super::EndPlay(Why); }

void ADsLook::Bounce(bool bOn, float SkyK)
{
	if (BounceNow != (bOn ? 1 : 0))
	{
		BounceNow = bOn ? 1 : 0; CodeVar(TEXT("r.Lumen.DiffuseIndirect.Allow"), bOn ? 1 : 0); CodeVar(TEXT("r.Lumen.HardwareRayTracing.HitLighting.Skylight"), bOn ? 2 : 0);
		for (UStaticMeshComponent* M : FillBox) if (M) M->SetVisibility(bOn);
		UE_LOG(LogTemp, Display, TEXT("Ds: Unreal's own bounced light %s"), bOn ? TEXT("on") : TEXT("off: the stored light is the original's"));
	}
	for (TDsEach<ASkyLight> I(GetWorld()); I; ++I) if (USkyLightComponent* C = I->GetLightComponent())
	{
		const bool bIs = C->Mobility == EComponentMobility::Static; if (bIs == !bOn && FMath::Abs(C->Intensity - SkyK) < (bOn ? 1e-6f : 0.03f) && C->VolumetricScatteringIntensity == Rich) continue;
		if (bIs) C->SetMobility(EComponentMobility::Movable);
		C->SetIntensity(SkyK); C->SetLightColor(FLinearColor::White); C->SetVolumetricScatteringIntensity(Rich); if (!bOn) C->SetMobility(EComponentMobility::Static);
	}
}

static TAutoConsoleVariable<float> CvPlainFog(TEXT("ds.PlainFog"), 0.3f, TEXT("strength of the fog outside while the volumetric fog is off"));
void ADsLook::Fog(const FSet& S, const FSun& U, const FVector& Cam)
{

	const float Reach = 300000 * T(TEXT("fogfar")), Under = FMath::Max(0.f, S.FH - float(Cam.Z / 100)), Fall = S.FK / (1 + S.FK * Under), AtH0 = FMath::Exp(-Fall * Under);
	if (!bAirTried)
	{
		bAirTried = true;
		if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ds/sky/M_fogall.M_fogall")))
		{
			Air = NewObject<UStaticMeshComponent>(this); Air->SetupAttachment(RootComponent); Air->SetMobility(EComponentMobility::Movable); Air->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"))); Air->SetCollisionEnabled(ECollisionEnabled::NoCollision); Air->SetCastShadow(false); Air->SetVisibleInRayTracing(false); Air->SetAffectDistanceFieldLighting(false);
			AirM = UMaterialInstanceDynamic::Create(M, this); Air->SetMaterial(0, AirM); Air->RegisterComponent(); Air->SetWorldTransform(FTransform(FQuat::Identity, Cam, FVector(12000))); FogSet = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Ds/sky/C_fog.C_fog"));
		}
		if (!FogSet) UE_LOG(LogTemp, Warning, TEXT("Ds: M_fogall or C_fog missing: no fog boxes, no base height (tools/fogall_ue.py)"));
	}
	const bool bAir = Air && FogSet && T(TEXT("air")) > 0; if (Air && FVector::DistSquared(Air->GetComponentLocation(), Cam) > FMath::Square(10000.0)) Air->SetWorldLocation(Cam); if (Air && Air->IsVisible() != bAir) Air->SetVisibility(bAir);
	const float D0 = S.FDen * 0.01f * T(TEXT("fog")), Den = float(S.FCol.Z / 3 + S.FAbs), Ext = D0 * Den; const FVector Ratio = S.FCol / FMath::Max(0.001f, Den); const FSky* K = Sky.IsValidIndex(SkyNow) ? &Sky[SkyNow] : nullptr;

	const FVector Amb = (K ? K->Mean : FVector(300)) * (0.53 * S.Sky * Scale * T(TEXT("sky")) * (1 - S.Shut)) * Ratio; const float G = S.Sun > 0 ? FMath::Clamp(S.FDir, 0.f, 0.9f) : 0.3f,   Sun = U.Lux * S.Sun * Scale * T(TEXT("sun")) * FMath::Lerp(1.f, U.Mean, S.Gobo); auto HG = [G](float C) { return (1 - G * G) / (4 * UE_PI * FMath::Pow(1 + G * G - 2 * G * C, 1.5f)); };
	const FVector Side = U.Col * (Sun * HG(0)) * Ratio, Into = U.Col * (Sun * (HG(1) - HG(0))) * Ratio;
	static const IConsoleVariable* Vf = IConsoleManager::Get().FindConsoleVariable(TEXT("r.VolumetricFog"));
	if (Vf && Vf->GetInt() == 0)
	{
		struct FPlain { TWeakObjectPtr<UWorld> W; double Next = 0, Last = 0; float Out = -1, Ext = 0, Lit = 0, Open = 0, Share = 0; FVector Light = FVector::ZeroVector, Cam = FVector::ZeroVector; float ToOut = 0, ToExt = 0, ToLit = 0; FVector ToLight = FVector::ZeroVector; }; static FPlain X; UWorld* W = GetWorld(); const double Now = W->GetRealTimeSeconds();
		if (X.W.Get() != W || FVector::DistSquared(X.Cam, Cam) > FMath::Square(3000.0)) { X = FPlain(); X.W = W; } X.Cam = Cam; FogWas.Reset();
		if (Now >= X.Next)
		{
			X.Next = Now + 0.1; double c = 0, e = 0, m = 0; const double Rich1 = FMath::Max(1e-6, S.FCol.GetMax());
			for (int32 Way = 0; Way < 2; ++Way) { if (Way) { const double o = (1 - c) * FMath::Exp(FMath::Min(0.0, -double(S.FK) * (Cam.Z / 100 - S.FH))); e += o * Ext; m += o * D0 * Rich1; } for (const FFogBox& B : FogBoxes) if (B.bAdd == (Way == 1) && B.Share > 0 && FVector::DistSquared(B.C, Cam) < FMath::Square(double(B.R))) { double g = B.At(Cam) * B.Share; if (B.Fade > 0) { const double q = FMath::Clamp((B.Near + B.Fade - FVector::Dist(B.C, Cam) / 100) / B.Fade, 0.0, 1.0); g *= B.bFar ? 1 - q : q; } if (!Way) { g *= 1 - c; c += g; } e += g * B.V[4].A; m += g * FMath::Max3(B.V[4].R, B.V[4].G, B.V[4].B); } }
			FCollisionQueryParams Q(NAME_None, true); if (const APlayerController* Pc = W->GetFirstPlayerController(); Pc && Pc->GetPawn()) Q.AddIgnoredActor(Pc->GetPawn()); int32 Free = 0; for (int32 k = 0; k < 9; ++k) { const double An = k * UE_DOUBLE_TWO_PI / 8, Ti = k == 8 ? 0 : k & 1 ? 0.45 : 0.85; Free += !W->LineTraceTestByChannel(Cam, Cam + FVector(FMath::Cos(An) * Ti, FMath::Sin(An) * Ti, 1).GetSafeNormal() * 20000, ECC_Visibility, Q); }
			FVector Am, Di; const FVector Full = SkyAt(Cam) * double(1 - S.Shut); const bool bGi = GiAt(Cam, Am, Di); if (!bGi) Am = Full; const double Share = FMath::Clamp(Am.GetMax() / FMath::Max(1e-6, Full.GetMax()), 0.0, 1.0); X.Open = Free / 9.f; X.Share = float(Share);
			X.ToOut = FMath::SmoothStep(0.35f, 0.8f, X.Open) * FMath::SmoothStep(0.04f, 0.2f, X.Share); X.ToExt = float(FMath::Max(0.0, e)); X.ToLight = FVector::Min(Am, Full) * (m / FMath::Max(e, 1e-9)) * (S.FCol / Rich1);
			FVector Sd, Se; X.ToLit = SunAt(Cam, Sd, Se) && !W->LineTraceTestByChannel(Cam, Cam - Sd * 20000, ECC_Visibility, Q) ? 1.f : 0.f;
		}
		const float K1 = X.Out < 0 ? 1.f : 1 - FMath::Exp(-float(FMath::Clamp(Now - X.Last, 0.0, 0.5)) / 0.6f); X.Last = Now; X.Out = FMath::Lerp(FMath::Max(0.f, X.Out), X.ToOut, K1); X.Ext = FMath::Lerp(X.Ext, X.ToExt, K1); X.Lit = FMath::Lerp(X.Lit, X.ToLit, K1); X.Light = FMath::Lerp(X.Light, X.ToLight, (double)K1);
		static const IConsoleVariable* Wk = IConsoleManager::Get().FindConsoleVariable(TEXT("ds.PlainFog")); const float Weak = Wk ? Wk->GetFloat() : 0.3f, Den1 = X.Out < 0.01f ? 0.f : X.Ext * X.Out * Weak; const FVector C1 = X.Light + Side * X.Lit;
		for (TActorIterator<AExponentialHeightFog> I(W); I; ++I)
		{
			UExponentialHeightFogComponent* F = I->GetComponent(); const FVector At0 = I->GetActorLocation(); const double Z = FMath::GridSnap(Cam.Z, 200.0); if (!FMath::IsNearlyEqual(At0.Z, Z, 1.0)) { F->SetMobility(EComponentMobility::Movable); I->SetActorLocation(FVector(At0.X, At0.Y, Z)); }
			auto Off1 = [](float A, float B) { return FMath::Abs(A - B) > 0.01f * FMath::Max(FMath::Abs(B), 1e-5f); }; if (!Off1(F->FogDensity, Den1 / 0.0693147f) && F->FogMaxOpacity < 0.5f && (Den1 <= 0 || !Off1(F->FogInscatteringLuminance.G, float(C1.Y)))) continue;
			F->SetFogDensity(Den1 / 0.0693147f); F->SetFogHeightFalloff(FMath::Max(Fall, 0.002f) / 0.0693147f); FExponentialHeightFogData No; No.FogDensity = 0; F->SetSecondFogData(No); F->SetFogMaxOpacity(0.22f); F->SetStartDistance(600); F->SetFogCutoffDistance(0);
			F->SetFogInscatteringColor(FLinearColor(C1)); F->SetDirectionalInscatteringColor(FLinearColor(Into * X.Lit)); F->SetDirectionalInscatteringExponent(3); F->SetDirectionalInscatteringStartDistance(0); F->MarkRenderStateDirty();
		}
		if (static double Told = 0; Now - Told > 2) { Told = Now; UE_LOG(LogTemp, Display, TEXT("Ds: plain fog: outside %.2f (sky free %.2f, light %.2f), thickness here %.5f, whole place %.5f, laid %.5f, sun %.1f"), X.Out, X.Open, X.Share, X.Ext, Ext, Den1, X.Lit); }
		return;
	}
	const TArray<float> Want = { Ext, S.FK, S.FH, Fall, AtH0, bAir ? 1.f : 0.f, G, (float)(Amb + Side).X, (float)(Amb + Side).Y, (float)(Amb + Side).Z, (float)Into.X, (float)Ratio.X, (float)Ratio.Y, T(TEXT("fogfar")) }; bool bSame = FogWas.Num() == Want.Num(); for (int32 i = 0; bSame && i < Want.Num(); ++i) bSame = FMath::Abs(Want[i] - FogWas[i]) <= 0.005f * FMath::Abs(FogWas[i]);
	if (bSame) return; FogWas = Want;
	for (TActorIterator<AExponentialHeightFog> I(GetWorld()); I; ++I)
	{
		UExponentialHeightFogComponent* F = I->GetComponent(); const FVector At0 = I->GetActorLocation(); if (!FMath::IsNearlyEqual(At0.Z, S.FH * 100.0, 1.0)) { F->SetMobility(EComponentMobility::Movable); I->SetActorLocation(FVector(At0.X, At0.Y, S.FH * 100)); }

		F->SetFogDensity(Ext * AtH0 / 0.0693147f); F->SetFogHeightFalloff(Fall / 0.0693147f); FExponentialHeightFogData No; No.FogDensity = 0; F->SetSecondFogData(No); F->SetFogMaxOpacity(1); F->SetStartDistance(0); F->SetFogCutoffDistance(0);
		F->SetFogInscatteringColor(FLinearColor(Amb + Side)); F->SetDirectionalInscatteringColor(FLinearColor(Into)); F->SetDirectionalInscatteringExponent(3); F->SetDirectionalInscatteringStartDistance(0);
		F->SetVolumetricFog(true); F->SetVolumetricFogDistance(Reach); F->SetVolumetricFogExtinctionScale(bAir ? 0.f : 1.386294f); F->SetVolumetricFogScatteringDistribution(G); F->SetVolumetricFogAlbedo(FLinearColor(Ratio / Rich).ToFColor(true)); F->SetVolumetricFogEmissive(FLinearColor::Black); F->VolumetricFogStaticLightingScatteringIntensity = Rich; F->MarkRenderStateDirty();
	}
}

void ADsLook::PartsNow(float Dt)
{
	if (!PartW.Num()) { for (const FVol& V : Vols) if (V.Part) PartW.Add(V.Part, 0.f); if (!PartW.Num()) return; }
	const UDsParts* D = GetWorld()->GetSubsystem<UDsParts>(); const FString H = D ? D->Here() : FString(); const int32 Now = H.Len() > 2 ? FCString::Atoi(*H.Right(2)) : 0; if (!Now) return;
	bool bFirst = true; for (const TPair<int32, float>& K : PartW) if (K.Value > 0) bFirst = false;
	for (TPair<int32, float>& K : PartW) K.Value = bFirst ? (K.Key == Now ? 1.f : 0.f) : FMath::Clamp(K.Value + (K.Key == Now ? Dt : -Dt) / 2, 0.f, 1.f);
}

ADsLook::FSet ADsLook::At(const FVector& P, int32 In) const
{
	FSet S; float Known = 0; if (!In) for (const TPair<int32, float>& K : PartW) Known += K.Value;
	for (const FVol& V : Vols)
	{
		const float Of = !V.Part || (!In && V.Prio > 0) ? 1.f : In ? (V.Part == In ? 1.f : 0.f) : Known > 0 ? PartW.FindRef(V.Part) : 1.f; if (Of <= 0) continue;
		const FVector D = P - V.C; float M = 0; const FVector Ax[3] = { V.X, V.Y, V.Z };
		for (int32 k = 0; k < 3; ++k) { const double Sz = FMath::Max(1e-3, FMath::Abs(V.S[k])), Q = FMath::Abs(D | Ax[k]) / Sz, F = FMath::Max(V.Fade[k], 1.0) / Sz; M = FMath::Max(M, (float)FMath::Clamp((Q - 0.5 + F) / F, 0.0, 1.0)); }
		const float W = (1 - M) * Of; if (W <= 0) continue;
		for (const TPair<FString, FVector>& K : V.Set)
		{
			const FString& N = K.Key; const FVector& A = K.Value;
			auto Mx = [&](float& O) { O = FMath::Lerp(O, (float)A.X, W); }; auto Mv = [&](FVector& O) { O = FMath::Lerp(O, A, (double)W); };
			if (N == TEXT("fabs")) Mx(S.FAbs); else if (N == TEXT("gobo")) Mx(S.Gobo); else if (N == TEXT("sun")) Mx(S.Sun); else if (N == TEXT("sky")) Mx(S.Sky); else if (N == TEXT("cam")) Mx(S.Cam); else if (N == TEXT("min")) Mx(S.Min); else if (N == TEXT("max")) Mx(S.Max); else if (N == TEXT("bias")) Mx(S.Bias);
			else if (N == TEXT("sat")) Mx(S.Sat); else if (N == TEXT("con")) Mx(S.Con); else if (N == TEXT("gam")) Mx(S.Gam); else if (N == TEXT("fk")) Mx(S.FK); else if (N == TEXT("fh")) Mx(S.FH); else if (N == TEXT("fa")) Mx(S.FA); else if (N == TEXT("fden")) Mx(S.FDen); else if (N == TEXT("fdir")) Mx(S.FDir); else if (N == TEXT("bt")) Mx(S.BT); else if (N == TEXT("bs")) Mx(S.BS); else if (N == TEXT("vs")) Mx(S.VS); else if (N == TEXT("ve")) Mx(S.VE); else if (N == TEXT("vk")) Mx(S.VK); else if (N == TEXT("vi")) Mx(S.VI);
			else if (N == TEXT("filter")) Mv(S.Filter); else if (N == TEXT("sh")) Mv(S.Sh); else if (N == TEXT("mid")) Mv(S.Mid); else if (N == TEXT("off")) Mv(S.Off); else if (N == TEXT("hi")) Mv(S.Hi); else if (N == TEXT("fcol")) Mv(S.FCol); else if (N == TEXT("famb")) Mv(S.FAmb);
		}
	}

	static const FString Stone(TEXT("Stonefang")); if (GetWorld() && GetWorld()->GetMapName().Contains(Stone)) { const float Up = In ? (In == 21 ? 1.f : 0.f) : Known > 0 ? FMath::Clamp(PartW.FindRef(21) / Known, 0.f, 1.f) : 1.f; S.Sun *= Up; S.Sky *= Up; }
	for (const FFogBox& B : FogBoxes) if (B.bVoid) S.Shut = FMath::Max(S.Shut, FMath::Min(1.f, float(B.At(P)) * 1.1f));
	return S;
}

FVector ADsLook::SkyAt(const FVector& P) const { const FSky* K = Sky.IsValidIndex(SkyNow) ? &Sky[SkyNow] : Sky.Num() ? &Sky[0] : nullptr; return K ? K->Mean * (At(P).Sky * Scale) : FVector(0); }

float ADsLook::Died = 0;

void ADsLook::Tick(float Dt)
{
	DsShadowSides::Sync();
	DsRest::Step(GetWorld());
	FogGrid(bOwnFog);
	Super::Tick(Dt); Clock += Dt; if (Gi.Num()) { GiClock += Dt; GiStatic += Dt; const bool bRound = GiStatic > 5; GiActors(bRound); if (bRound) GiStatic = 0; } APlayerController* PC = GetWorld()->GetFirstPlayerController(); if (!Grade) return;
	const FVector Cam = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector; PartsNow(Dt); FSet S = At(Cam);

	if (Died > 0) { S.Filter = FMath::Lerp(S.Filter, FVector(0.680656), (double)Died); S.Sat = FMath::Lerp(S.Sat, 0.f, Died); S.Con = FMath::Lerp(S.Con, 1.1f, Died); }
	if (const int32 Ry = DsOpt::Rays(); Ry != RaysWas) { RaysWas = Ry; int32 N = 0, M = 0; for (const FLamp& L : Lamps) if (ULocalLightComponent* C = L.L.Get()) { if (C->ComponentTags.Contains(TEXT("rayshade"))) { C->SetCastShadows(Ry != 0); ++N; } else M += C->CastShadows; } UE_LOG(LogTemp, Display, TEXT("Ds: %d lamps, %d with a shadow of the original, %d flames %s one"), Lamps.Num(), M, N, Ry ? TEXT("have") : TEXT("do without")); }
	if (const float* Fl = Try.Find(TEXT("flames"))) { static float Was = -1; if (Was != *Fl) { Was = *Fl; int32 N = 0; for (const FLamp& L : Lamps) if (ULocalLightComponent* C = L.L.Get(); C && C->ComponentTags.Contains(TEXT("flameshade"))) { C->SetCastShadows(*Fl > 0); ++N; } UE_LOG(LogTemp, Display, TEXT("Ds: %d lamps of flames %s a shadow that the data does not give them"), N, *Fl > 0 ? TEXT("have") : TEXT("are without")); } }
	RoomsNow(); if (ShadeClock -= Dt; ShadeClock <= 0) { ShadeClock = 0.25f; ShadesNow(); if (const float* Si = Try.Find(TEXT("sides")); Si && int32(*Si) != DsShadowSides::Way) { DsShadowSides::Turn(int32(*Si)); CodeVar(TEXT("r.MegaLights.HardwareRayTracing.ForceTwoSided"), *Si > 0 ? 1 : 0); } } RipplesSeen(PC, Cam); if (Speck && PC && PC->PlayerCameraManager) Speck->SetWorldLocation(Cam - PC->PlayerCameraManager->GetCameraRotation().Vector() * 30);
	FPostProcessSettings& O = PP->Settings; const float Shift = FMath::Log2(Scale), Ev = T(TEXT("ev")) - 1;
	O.AutoExposureMinBrightness = S.Min + Shift; O.AutoExposureMaxBrightness = S.Max + Shift; O.AutoExposureBias = -S.Bias + Ev + DsOpt::Bright * 0.1f;

	const float Kp = Try.Contains(TEXT("kp")) ? Try[TEXT("kp")] : 1.f / 1.2f, CamB = (Try.Contains(TEXT("camev")) && Try[TEXT("camev")] <= 0 ? 0.f : S.Cam) + S.Bias;
	if (FDsMeter::Count != MeterSeen && FDsMeter::Mean >= 0) { MeterSeen = FDsMeter::Count; MeterRing[MeterN++ % 4] = FDsMeter::Mean / Scale / Kp; }
	if (Cam != FVector::ZeroVector && FVector::DistSquared(Cam, LastCam) > 2000.0 * 2000.0) ExpLin = 0;   LastCam = Cam; { const bool bOld = Try.FindRef(TEXT("cut")) > 0; if (CutFor > 0) { CutFor -= Dt; if (bOld) ExpLin = 0; }   if (!bOld && DsFogPage::Left() > 0.999f) ExpLin = 0; }

	if (MeterN > 0 && Try.FindRef(TEXT("uehist")) <= 0)
	{
		const int32 K = FMath::Min(MeterN, 4); float L = 0; for (int32 i = 0; i < K; ++i) L += MeterRing[i]; L /= K;
		const float Tg = FMath::Clamp(FMath::Log2(FMath::Max(L, 1e-10f) / 0.18f), S.Min, S.Max), Tl = FMath::Exp2(Tg);
		if (ExpLin <= 0) ExpLin = Tl; else ExpLin += (Tl - ExpLin) * (1 - FMath::Exp(-Dt * (Tg <= FMath::Log2(ExpLin) ? 1.f : 3.f)));
		EvNow = FMath::Log2(ExpLin) + CamB; O.AutoExposureMinBrightness = O.AutoExposureMaxBrightness = EvNow + Shift + FMath::Log2(Kp); O.AutoExposureBias = -FMath::Log2(1.2f) + Ev + DsOpt::Bright * 0.1f;

		DsForm::Shine(FMath::Exp2(FMath::Min(0.f, 0.5f * (S.Min + S.Max) + CamB - EvNow)));
		if (!ADsField::bSelfSet) ADsField::Self = FMath::Exp2(FMath::Min(0.f, 0.5f * (S.Min + S.Max) + CamB - EvNow)) / 1228.8f;
		if ((MeterLog -= Dt) <= 0) { MeterLog = Try.FindRef(TEXT("meterlog")) > 0 ? 0 : 1;   UE_LOG(LogTemp, Display, TEXT("Ds: exposure L %.3g nits, target %.2f (%.0f..%.0f), adapted %.2f, cam %.1f, bias %.1f, final EV %.2f"), L, Tg, S.Min, S.Max, FMath::Log2(ExpLin), S.Cam, S.Bias, EvNow); }
	} if (const float* Fx = Try.Find(TEXT("fix"))) { O.AutoExposureMinBrightness = O.AutoExposureMaxBrightness = *Fx + Shift; }   O.BloomThreshold = S.BT; O.BloomIntensity = 0.5f * S.BS * T(TEXT("bloom"));

	const double Ms = (S.Sh.X + S.Sh.Y + S.Sh.Z) / 3, Mm = (S.Mid.X + S.Mid.Y + S.Mid.Z) / 3, Mh = (S.Hi.X + S.Hi.Y + S.Hi.Z) / 3; FVector Li = S.Sh - FVector(Ms) + FVector(S.Off.X), Ga = S.Hi - FVector(Mh) + FVector(1 + S.Off.Z), Po;
	for (int32 k = 0; k < 3; ++k) { const double M = FMath::Clamp(S.Mid[k] - Mm + 0.5 + S.Off.Y, 0.01, 0.99); Po[k] = FMath::Loge(M) / FMath::Loge(FMath::Clamp((0.5 - Li[k]) / (Ga[k] - Li[k]), 0.01, 0.99)); }
	Grade->SetVectorParameterValue(TEXT("Filter"), FLinearColor(S.Filter / 1.2)); Grade->SetVectorParameterValue(TEXT("Lift"), FLinearColor(Li)); Grade->SetVectorParameterValue(TEXT("Gain"), FLinearColor(Ga)); Grade->SetVectorParameterValue(TEXT("Mid"), FLinearColor(Po));
	Grade->SetVectorParameterValue(TEXT("Misc"), FLinearColor(S.Gam * 0.8409f * T(TEXT("gam")), S.Sat, S.Con, 1));

	Grade->SetVectorParameterValue(TEXT("Vig"), FLinearColor(S.VS, FMath::Max(S.VE, S.VS + 0.001f), S.VK, FMath::Clamp(T(TEXT("vig")) > 1.f ? T(TEXT("vig")) - 1.f : S.VI * T(TEXT("vig")), 0.f, 1.f)));
	int32 Now = 0; for (int32 i = 1; i < Suns.Num(); ++i) { const FVector D = (Cam - Suns[i].C).GetAbs(); if (D.X < Suns[i].S.X / 2 && D.Y < Suns[i].S.Y / 2 && D.Z < Suns[i].S.Z / 2) Now = i; }
	if (Suns.IsValidIndex(Now)) for (TDsEach<ADirectionalLight> I(GetWorld()); I; ++I)
	{
		UDirectionalLightComponent* C = Cast<UDirectionalLightComponent>(I->GetLightComponent()); if (!C) continue; const FSun& U = Suns[Now];
		if (Now != SunNow) { C->SetWorldRotation(U.Dir.Rotation()); C->SetLightColor(FLinearColor(U.Col), true); C->SetLightSourceAngle(1.f); C->SetVolumetricScatteringIntensity(Rich);

			if (!Clouds) Clouds = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ds/sky/M_clouds.M_clouds")), this);
			Clouds->SetTextureParameterValue(TEXT("Tex"), LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Ds/sky/T_cloud_%s.T_cloud_%s"), *U.Pic, *U.Pic))); Clouds->SetScalarParameterValue(TEXT("Speed"), U.Drift); C->SetLightFunctionMaterial(Clouds); C->SetLightFunctionScale(FVector(U.Size)); C->SetLightFunctionFadeDistance(1e7f); }
		if (Clouds) Clouds->SetScalarParameterValue(TEXT("Alpha"), S.Gobo * T(TEXT("cloud")));
		C->SetIntensity(U.Lux * S.Sun * Scale * T(TEXT("sun")));
	}
	SunNow = Now;

	int32 Sn = FMath::Min(Now, Sky.Num() - 1); if (Sn == 1 && FMath::Abs(Cam.X - 6) < 5835 && FMath::Abs(Cam.Y + 9005) < 3048) Sn = 0;
	if (Sn >= 0)
	{
		const FSky& K = Sky[Sn]; if (Sn != SkyNow) { SkyNow = Sn; UTexture2D* Pc = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Ds/sky/T_sky_%s.T_sky_%s"), *K.Pic, *K.Pic)); for (UMaterialInstanceDynamic* Dy : Domes) Dy->SetTextureParameterValue(TEXT("Tex"), Pc); for (UStaticMeshComponent* C : Round) C->SetWorldRotation(FRotator(0, K.Yaw, 0)); FogWas.Empty(); }
		const float Pw = S.Sky * Scale * T(TEXT("sky")) * (1 - S.Shut);   for (UMaterialInstanceDynamic* Dy : Domes) Dy->SetScalarParameterValue(TEXT("Power"), K.Nits * Pw); for (UMaterialInstanceDynamic* Dy : Vistas) Dy->SetScalarParameterValue(TEXT("Power"), 1228.8f * Pw); for (UStaticMeshComponent* C : Round) C->SetWorldLocation(Cam); for (const auto& C : SkyAlong) if (UStaticMeshComponent* Q = C.Get()) Q->SetWorldLocation(Cam);
		if (Shared) UKismetMaterialLibrary::SetScalarParameterValue(this, Shared, TEXT("SkyPw"), Pw);
	}
	{ const float* Bo = Try.Find(TEXT("bounce")); Bounce(Bo ? *Bo > 0 : !bStoredOnly && (DsOpt::Traces() || GiOn <= 0), (1 - S.Shut) * T(TEXT("skylight"))); }
	if (Suns.IsValidIndex(Now)) { Fog(S, Suns[Now], Cam); BoxesNow(S, Cam, PC, Dt); }

	if (Shared) { UKismetMaterialLibrary::SetScalarParameterValue(this, Shared, TEXT("On"), 1); UKismetMaterialLibrary::SetScalarParameterValue(this, Shared, TEXT("Gi"), GiOn * T(TEXT("gi"))); UKismetMaterialLibrary::SetScalarParameterValue(this, Shared, TEXT("Mid"), 0.0001f);

		UKismetMaterialLibrary::SetScalarParameterValue(this, Shared, TEXT("Glow"), FMath::Exp2(FMath::Clamp(0.5f * (S.Min + S.Max) + CamB - EvNow, -30.f, 30.f)));
		UKismetMaterialLibrary::SetScalarParameterValue(this, Shared, TEXT("Nit"), 1.f / (1.2f * FMath::Exp2(FMath::Clamp(EvNow, -30.f, 40.f)))); }
	if (Try.Contains(TEXT("fillshow"))) for (UStaticMeshComponent* M : FillBox) M->SetRenderInMainPass(T(TEXT("fillshow")) > 0);
	if (Try.Contains(TEXT("fill"))) for (int32 i = 0; i < Fills.Num(); ++i) Fills[i]->SetVectorParameterValue(TEXT("Col"), FLinearColor(FillCol[i] * Scale * T(TEXT("fill"))));
	const float La = T(TEXT("lamp")); PicturesNow(Cam, Dt);
	FString OnlyFog; static FString ToldFog; for (const TPair<FString, float>& K : Try) if (K.Value > 0 && K.Key.StartsWith(TEXT("fogis="))) OnlyFog = K.Key.Mid(6);
	if (OnlyFog != ToldFog)
	{
		ToldFog = OnlyFog; if (!OnlyFog.IsEmpty()) for (const FLamp& L : Lamps) if (L.Name.Contains(OnlyFog)) if (const ULocalLightComponent* C = L.L.Get()) { const UPointLightComponent* Pc = Cast<UPointLightComponent>(C); const USpotLightComponent* Sp = Cast<USpotLightComponent>(C); UE_LOG(LogTemp, Display, TEXT("Ds: FOGLAMP %s at %s aims %s: seen %d, strength %.4g, reach %.0f, exponent %.2f square %d, cone %.1f to %.1f, fog %.3f (row %.3f), shadow %d, mega %d, ev %.3g, mean %.3g, room %d, %.0f m away"), *L.Name, *C->GetComponentLocation().ToCompactString(), *C->GetForwardVector().ToCompactString(), (int32)C->IsVisible(), C->Intensity, C->AttenuationRadius, Pc ? Pc->LightFalloffExponent : 0.f, Pc ? (int32)Pc->bUseInverseSquaredFalloff : 0, Sp ? Sp->InnerConeAngle : 0.f, Sp ? Sp->OuterConeAngle : 0.f, C->VolumetricScatteringIntensity, L.Fog, (int32)C->CastShadows, (int32)C->bAllowMegaLights, L.Ev, L.Mean, L.Room, FVector::Dist(Cam, L.P) / 100); }
	}
	if (Try.Num()) for (FLamp& L : Lamps) if (ULocalLightComponent* C = L.bOwn ? nullptr : L.L.Get()) { const UPointLightComponent* Pc = Cast<UPointLightComponent>(C); const float V = (OnlyFog.IsEmpty() || L.Name.Contains(OnlyFog) ? 1.f : 0.f) * L.Fog * (L.bSpot ? T(TEXT("spotfog")) : T(TEXT("pointfog"))) * (Pc && !Pc->bUseInverseSquaredFalloff ? T(TEXT("flatfog")) : 1.f); if (C->VolumetricScatteringIntensity != V) C->SetVolumetricScatteringIntensity(V); }
	for (FLamp& L : Lamps) if (ULocalLightComponent* C = L.bOwn ? nullptr : L.L.Get()) if (((L.Low > 0 || L.EMax > 0) && FVector::DistSquared(L.P, Cam) < FMath::Square(4500.0 + L.R)) || Try.Num()) { if (L.EMax > 0) L.Ev = FMath::Exp2(FMath::Clamp(EvNow, L.EMin, L.EMax) - L.Ref); const float N = L.Low > 0 ? FMath::PerlinNoise1D(Clock * 4 + L.Seed) + 0.5f * FMath::PerlinNoise1D(Clock * 11 + L.Seed * 3) : 0; C->SetIntensity(L.I * L.Ev * La * (L.bFar ? L.Mean : 1.f) * (L.Low > 0 ? FMath::Clamp(1 + (1 - L.Low) * N, L.Low, 2 - L.Low) : 1)); }
	Lantern(Dt);
}

bool ADsLook::GiAt(const FVector& P0, FVector& Amb, FVector& Dir) const
{
	for (int32 Go = 0; Go < 2; ++Go) for (const FGi& G : Gi)
	{
		FVector P = P0; if (Go) { const FVector E = G.S / FVector(G.N) * 0.5; P = FVector(FMath::Clamp(P0.X, G.O.X + E.X, G.O.X + G.S.X - E.X), FMath::Clamp(P0.Y, G.O.Y + E.Y, G.O.Y + G.S.Y - E.Y), FMath::Clamp(P0.Z, G.O.Z + E.Z, G.O.Z + G.S.Z - E.Z)); if (FVector::DistSquared(P, P0) > 3000.0 * 3000.0) continue; }
		const FVector U = (P - G.O) / G.S * FVector(G.N) - FVector(0.5);
		if (U.X < -1 || U.Y < -1 || U.Z < -1 || U.X > G.N.X || U.Y > G.N.Y || U.Z > G.N.Z) continue;
		const FIntVector B(FMath::FloorToInt(U.X), FMath::FloorToInt(U.Y), FMath::FloorToInt(U.Z)); const FVector F = U - FVector(B);
		Amb = Dir = FVector::ZeroVector;
		for (int32 k = 0; k < 8; ++k)
		{
			const int32 x = FMath::Clamp(B.X + (k & 1), 0, G.N.X - 1), y = FMath::Clamp(B.Y + (k >> 1 & 1), 0, G.N.Y - 1), z = FMath::Clamp(B.Z + (k >> 2 & 1), 0, G.N.Z - 1);
			const double W = ((k & 1) ? F.X : 1 - F.X) * ((k >> 1 & 1) ? F.Y : 1 - F.Y) * ((k >> 2 & 1) ? F.Z : 1 - F.Z);
			const int64 i = (((int64)z * G.N.Y + y) * G.N.X + x) * 3;
			for (int32 c = 0; c < 3; ++c) { FFloat16 H; H.Encoded = G.A[i + c]; Amb[c] += W * H.GetFloat(); Dir[c] += W * (G.D[i + c] / 255.0 * 2 - 1); }
		}
		return true;
	}
	return false;
}

int32 ADsLook::GiBoxOf(const UMeshComponent* C) const
{
	if (Gi.Num() < 2) return 0;

	if (const AActor* A = C->GetOwner(); A && A->IsA<AStaticMeshActor>()) { TArray<FString> S; A->GetOutermost()->GetName().ParseIntoArray(S, TEXT("/")); if (S.Num() > 1 && (S[1] == TEXT("Boletaria13") || S[1] == TEXT("Boletaria14"))) return 1; if (S.Num() > 1 && S[1] == TEXT("Boletaria12")) return 0; }

	if (C->IsA<UInstancedStaticMeshComponent>()) { if (C->ComponentHasTag(TEXT("Boletaria13")) || C->ComponentHasTag(TEXT("Boletaria14"))) return 1; if (C->ComponentHasTag(TEXT("Boletaria")) || C->ComponentHasTag(TEXT("Boletaria12"))) return 0; }
	int32 Best = 0; double D0 = -1e30; const FVector P = C->Bounds.Origin; for (int32 i = 0; i < Gi.Num(); ++i) { const FVector A = P - Gi[i].O, B = Gi[i].O + Gi[i].S - P; const double D = FMath::Min(A.GetMin(), B.GetMin()); if (D > D0) { D0 = D; Best = i; } } return Best;
}

int32 ADsLook::GiRight(UMeshComponent* C)
{
	if (GiPics.Num() < 2) return 0; int32 N = 0, B = -1; static const FHashedMaterialParameterInfo Pic(TEXT("GiA"));
	for (int32 k = 0; k < C->GetNumMaterials(); ++k)
	{
		UMaterialInterface* M = C->GetMaterial(k); if (!M) continue; UTexture* T = nullptr;
		if (UTexture* const* K = GiKnown.Find(M)) T = *K; else { if (!M->GetTextureParameterValue(Pic, T)) T = nullptr; GiKnown.Add(M, T); }
		if (!T) continue; if (B < 0) B = GiBoxOf(C); if (T == GiPics[B * 2]) continue;
		auto Set = [&](UMaterialInstanceDynamic* D) { D->SetTextureParameterValue(TEXT("GiA"), GiPics[B * 2]); D->SetTextureParameterValue(TEXT("GiD"), GiPics[B * 2 + 1]); D->SetVectorParameterValue(TEXT("GiO"), FLinearColor(Gi[B].O)); D->SetVectorParameterValue(TEXT("GiS"), FLinearColor(Gi[B].S)); GiKnown.Add(D, GiPics[B * 2]); };
		if (UMaterialInstanceDynamic* Own = Cast<UMaterialInstanceDynamic>(M)) { Set(Own); ++N; continue; }
		TWeakObjectPtr<UMaterialInstanceDynamic>& W = GiMids.FindOrAdd(TPair<TObjectKey<UMaterialInterface>, int32>(M, B)); UMaterialInstanceDynamic* D = W.Get();
		if (!D) { D = UMaterialInstanceDynamic::Create(M, this); if (!D) continue; W = D; GiKeep.Add(D); Set(D); }
		C->SetMaterial(k, D); ++N;
	}
	return N;
}

void ADsLook::GiActors(bool bStatic)
{
	static FDsTurns Turns; static TWeakObjectPtr<ADsLook> TurnsOf; if (TurnsOf != this) { Turns = FDsTurns(); TurnsOf = this; }
	const float K = T(TEXT("gichar"));
	auto Use = [&](UMeshComponent* C, bool bSure)
	{
		UMaterialInterface* M0 = C->GetMaterial(0); const UMaterial* B = M0 ? M0->GetBaseMaterial() : nullptr; if (!B || !(GiMasters.Contains(B->GetFName()) || UDsCleanSurface::Loose(M0))) return;
		FVector A, D; if (!GiAt(C->Bounds.Origin, A, D)) { A = D = FVector::ZeroVector; }
		if (DsForm::Dark(C)) A = FVector::ZeroVector;
		if (!bSure && Turns.Same(C, A * K, D)) return;
		C->SetVectorParameterValueOnMaterials(TEXT("GiAmb"), A * K); C->SetVectorParameterValueOnMaterials(TEXT("GiDir"), D); Turns.Note(C, A * K, D);
	};
	if (!bGiAll)
	{
		bGiAll = true; const double T0 = FPlatformTime::Seconds(); int32 N = 0, Nc = 0; for (TObjectIterator<UMeshComponent> It; It; ++It) if (It->GetWorld() == GetWorld() && It->IsRegistered()) if (const int32 Ng = GiRight(*It)) { N += Ng; ++Nc; }
		UE_LOG(LogTemp, Display, TEXT("Ds: %d surfaces of %d pieces came with another world's stored light and got this one's (%d kinds), %.2f s"), N, Nc, GiKeep.Num(), FPlatformTime::Seconds() - T0);
	}
	const bool bFirst = !bGroupsAll; if (bFirst || GiClock > 0.1f) { GiClock = 0; Groups(bFirst); }
	Turns.Tick(GetWorld()->GetDeltaSeconds());
	for (TObjectIterator<USkeletalMeshComponent> It; It; ++It) if (It->GetWorld() == GetWorld() && It->IsRegistered()) { bool bHad = false; GiSeen.Add(*It, &bHad); if (!bHad) { Use(*It, true); GiRight(*It); } else if (Turns.Mine(*It)) Use(*It, false); }
	const APlayerCameraManager* Cm = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->PlayerCameraManager.Get() : nullptr; const FVector Eye = Cm ? Cm->GetCameraLocation() : FVector::ZeroVector;
	for (TActorIterator<ADsFighter> I(GetWorld()); I; ++I) if (!I->IsHidden() && FVector::DistSquared(I->GetActorLocation(), Eye) < FMath::Square(3000.0)) { TInlineComponentArray<UStaticMeshComponent*> Cs; I->GetComponents(Cs); for (UStaticMeshComponent* C : Cs) if (C->IsVisible() && Turns.Mine(C)) Use(C, false); }
	if (bStatic) Turns.Gather(GetWorld());
	Turns.Go(bFirst ? 0 : 0.35, [&](UMeshComponent* C)
	{
		if ((Marks.Num() || bOwnGroup) && !GroupSeen.Contains(C)) GNewPieces.Add(C);
		if (C->IsA<USkeletalMeshComponent>()) GiRight(C); else if (C->Mobility != EComponentMobility::Static && C->IsA<UStaticMeshComponent>()) { Use(C, true); GiRight(C); }
	});
	if (GNewPieces.Num()) { Groups(true); GNewPieces.Reset(); }
}
