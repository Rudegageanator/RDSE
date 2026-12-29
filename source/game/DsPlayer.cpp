#include "DsPlayer.h"
#include "DsEcho.h"
#include "DsGuest.h"
#include "DsOnline.h"
#include "Containers/Ticker.h"
#include "Components/CapsuleComponent.h"
#include "DsAgain.h"
#include "DsForm.h"
#include "DsCleanLib.h"
#include "DsFall.h"
#include "DsEnemy.h"
#include "DsEvents.h"
#include "Camera/PlayerCameraManager.h"
#include "DsFxRun.h"
#include "DsGive.h"
#include "DsMagic.h"
#include "DsField.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "DynamicRHI.h"
#include "RenderTimer.h"
#include "RenderCore.h"
#include "Misc/App.h"
#include "ContentStreaming.h"
#include "DsFilm.h"
#include "DsMenu.h"
#include "DsFace.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DsWorld.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "TextureResource.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "DsBind.h"
#include "DsBoom.h"
#include "DsLock.h"
#include "DsFogPage.h"
#include "DsLook.h"
#include "DsScope.h"
#include "DsStatue.h"
#include "InputCoreTypes.h"
#include "DsSound.h"
#include "DsTravel.h"
#include "Kismet/GameplayStatics.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif
namespace DsCrystal { void Step(ADsPlayer* Me, float Dt); }

namespace DsMenuUse
{
	int32 Want = 0, Count = 1;
	bool Allowed(int32 Id)
	{

		const FDsGood* G = Ds::Good.Find(Id); if (!G || !G->Fx.Contains(TEXT("goods.enable_live"))) return true; if (G->F(TEXT("goods.disable_offline")) != 0 || DsOnline::Session()) return DsOnline::Allowed(Id) != 0;
		const bool bSoul = Ds::Save.bStarted && Ds::Save.bSoulForm; return G->F(bSoul ? TEXT("goods.enable_gray") : TEXT("goods.enable_live")) != 0;
	}
	bool Belt(const FDsGood* G) { return G && (G->Fx.Contains(TEXT("goods.isEquip")) ? G->F(TEXT("goods.isEquip")) != 0 : G->Type == 0 && G->bUse); }
}

static int32 DsMenuGood = 0, DsUseMany = 1;

static struct FDsGoodsLast { FVector Coat = FVector::ZeroVector; int32 CoatState = 0; float OverLeft = 0, OverEvery = 0, OverNext = 0, OverHp = 0, OverMp = 0, OverStam = 0, Home = -1; int32 Scope = 0; } DsLast;

static bool DsUseMove(int32 Anim, int32& Key, float& At)
{
	switch (Anim) { case 0: Key = 7500; At = 1.033f; return true; case 1: Key = 7530; At = 0.333f; return true; case 2: Key = 7540; At = 1.033f; return true; case 3: Key = 7550; At = 1.233f; return true; case 4: Key = 7560; At = 1.033f; return true; case 6: Key = 7570; At = 1.133f; return true; case 7: Key = 7580; At = 1.167f; return true; case 9: Key = 7501; At = 1.033f; return true; default: return false; }
}

static const TCHAR* DsGoodCue(int32 Id, const FDsGood& G)
{
	if (G.Type == 3) return TEXT("cons_soul_demons");
	switch (Id)
	{
	case 1000: return TEXT("cons_grass_moon_crescent"); case 1001: return TEXT("cons_grass_moon_half"); case 1002: return TEXT("cons_grass_moon_late"); case 1003: return TEXT("cons_grass_moon_full"); case 1004: return TEXT("cons_grass_moon_new");
	case 1005: return TEXT("cons_spice_fresh"); case 1006: return TEXT("cons_spice_old"); case 1007: return TEXT("cons_lotus_royal"); case 1008: return TEXT("cons_lotus_widow"); case 1009: return TEXT("cons_grass_moon_dark"); case 1010: return TEXT("cons_ed_grindstone");
	case 1013: return TEXT("cons_throw_firebomb"); case 1014: return TEXT("cons_soul_remains"); case 1015: return TEXT("cons_turpentine_buff_start"); case 1016: return TEXT("cons_black_turpentine_buff_start"); case 1017: return TEXT("cons_white_sticky_stuff_buff_start");
	case 1020: return TEXT("cons_archstone_shard"); case 1021: return TEXT("cons_ephemeral_eyes"); case 1022: return TEXT("cons_augite_guidance"); case 1023: return TEXT("cons_lotus_soldier");
	case 1025: case 1026: return TEXT("cons_soul_unknown"); case 1027: case 1028: return TEXT("cons_soul_renowned"); case 1029: case 1030: return TEXT("cons_soul_storied"); case 1031: case 1032: return TEXT("cons_soul_legendary");
	case 1033: return TEXT("cons_nexial_binding"); case 9924: return TEXT("cons_grass_jelly"); case 9925: return TEXT("cons_bright_water"); case 9926: return TEXT("cons_elixir");
	case 9994: return TEXT("cons_blue_eye_stone"); case 9995: return TEXT("cons_black_eye_stone"); case 9996: return TEXT("cons_red_eye_stone"); case 9997: return TEXT("cons_blue_eye_stone"); case 9999: return TEXT("cons_white_eye_stone");
	default: return nullptr;
	}
}

namespace DsTest { float TestX = 0, TestY = 0; bool bTestRoll = false, bTestLight = false, bTestHeavy = false, bTestGuard = false, bTestItem = false; }

ADsPlayer::ADsPlayer(const FObjectInitializer& I) : Super(I)
{
	SpawnCollisionHandlingMethod = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	GetCapsuleComponent()->InitCapsuleSize(34.f, 90.f); Team = 10; GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Ignore);
	Boom = CreateDefaultSubobject<UDsBoom>(TEXT("Boom")); Boom->SetupAttachment(RootComponent); Boom->TargetArmLength = 450; Boom->SocketOffset = FVector(0, 35, 13); Boom->SetRelativeLocation(FVector(0, 0, 50)); Boom->bUsePawnControlRotation = true;
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera")); Camera->SetupAttachment(Boom); Camera->SetFieldOfView(DsBoomView::Fov + DsOpt::Fov);
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow")); Glow->SetupAttachment(RootComponent); Glow->SetRelativeLocation(FVector(25, 0, 10)); Glow->bUseInverseSquaredFalloff = false; Glow->LightFalloffExponent = 4; Glow->SetIntensity(0.5f); Glow->SetAttenuationRadius(650); Glow->SetLightColor(FLinearColor(1, 0.8f, 0.58f)); Glow->SetCastShadows(false);
	ShowLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("ShowLight")); ShowLight->SetupAttachment(RootComponent); ShowLight->SetIntensityUnits(ELightUnits::Candelas); ShowLight->SetIntensity(0); ShowLight->SetAttenuationRadius(420); ShowLight->SetSourceRadius(25); ShowLight->SetCastShadows(false);
}

void ADsPlayer::BeginPlay()
{
	if (Ds::MapName(GetWorld()) == TEXT("Tutorial")) { Glow->SetIntensity(0.14f); Glow->SetLightColor(FLinearColor(1, 0.92f, 0.82f)); }
	Super::BeginPlay(); Setup(TEXT("knight")); Dress(); if (Ds::Save.bStarted && Ds::Save.Walk == 1) if (UDsFiles* F = UDsFiles::Get(this)) F->StyleB(true);
	if (Ds::Save.bStarted) { HpMax = Ds::MaxHp(); Hp = Ds::Save.Hp > 0 ? FMath::Min(Ds::Save.Hp, HpMax) : HpMax; Mp = Ds::Save.Mp >= 0 ? Ds::Save.Mp : Ds::MaxMp(); } else { HpMax = Hp = 600; Mp = 80; }
	ShownHp = Hp; StamMax = Stam = Ds::MaxStam(); { static bool bAsk = FParse::Param(FCommandLine::Get(), TEXT("Abyss")); if (bAsk) { bAsk = false; ADsFilm::Before = 80000; } } Arrive();
}

bool ADsPlayer::Firm(const FVector& At) const
{
	const UPrimitiveComponent* B = GetMovementBase(); if (!GetCharacterMovement()->IsMovingOnGround() || Rung || bVault || !B || B->Mobility == EComponentMobility::Movable) return false; const float Hh = GetCapsuleComponent()->GetScaledCapsuleHalfHeight(); FCollisionQueryParams Q(NAME_None, false, this);
	for (int32 k = 0; k < 8; ++k) { const double An = k * UE_PI / 4; const FVector Out = At + FVector(FMath::Cos(An), FMath::Sin(An), 0) * 90; FHitResult H; if (GetWorld()->LineTraceSingleByChannel(H, At, Out, ECC_Pawn, Q)) continue; if (!GetWorld()->LineTraceSingleByChannel(H, Out, Out - FVector(0, 0, Hh + 110), ECC_Pawn, Q)) return false; }
	FHitResult F; if (GetWorld()->LineTraceSingleByChannel(F, At, At - FVector(0, 0, Hh + 40), ECC_Pawn, Q)) if (ADsField::Ground(GetWorld(), F).Contains(TEXT("lava"))) return false; return true;
}

void ADsPlayer::KeepSafe(float Dt)
{
	const FVector L = GetActorLocation(); if (!SafeWas.IsZero() && FVector::DistSquared(L, SafeWas) > 1000.0 * 1000.0) { Safe = FVector::ZeroVector; bBelow = false; } SafeWas = L; if (bBelow) { if (GetCharacterMovement()->IsMovingOnGround()) BelowFor += Dt; if (BelowFor > 8 && FVector::DistSquared2D(L, Below) > 800.0 * 800.0) bBelow = false; }
	if ((SafeIn -= Dt) > 0) return; SafeIn = 0.2f; if (!bBelow && !bAir && Firm(L)) Safe = L;
}

FVector ADsPlayer::StainAt() const
{
	const FVector L = GetActorLocation(); const bool bHere = !bBelow && !bAir && !GetCharacterMovement()->IsFalling() && Firm(L); const FVector R = bHere ? L : !Safe.IsZero() ? Safe : GetCharacterMovement()->IsFalling() && !Stood.IsZero() ? Stood : L;
	UE_LOG(LogTemp, Display, TEXT("Ds: the souls stay %s at %s, %.1f m from where the life ended"), bHere ? TEXT("here") : TEXT("on the last safe ground"), *R.ToCompactString(), FVector::Dist(R, L) / 100); return R;
}

static void DsKeepPlace(ADsPlayer* P, float Dt)
{
	static float Next = 0; static double Fog = -1e9; UWorld* W = P->GetWorld(); FDsSave& S = Ds::Save; if (!S.bStarted || DsFogPage::Building()) return;
	const double Now = W->GetTimeSeconds(); if (P->Cur % 10000 == 7410 || P->Cur % 10000 == 7416) Fog = Now; if (Fog > Now) Fog = -1e9; if ((Next -= Dt) > 0) return; Next = 0.5f;
	const FString Map = Ds::MapName(W), By = ADsMode::ArriveAt.IsNone() ? FString() : ADsMode::ArriveAt.ToString(); if (S.Map != Map || S.Arrive != By) { S.Map = Map; S.Arrive = By; S.Place = FVector4(0, 0, 0, 0); Fog = -1e9; }
	const UPrimitiveComponent* B = P->GetMovementBase(); const FVector L = P->GetActorLocation(); if (P->bDead || P->bComing || P->bHeld || !P->GetCharacterMovement()->IsMovingOnGround() || !B || B->Mobility == EComponentMobility::Movable) return;
	if (Map == TEXT("TutorialDragon") || (Map == TEXT("Nexus") && L.Z < -20000)) return;
	if (const ADsEvents* E = ADsEvents::Of(W))
	{
		auto Lives = [E](int32 Id) { const ADsFighter* V = Id ? E->Who(Id) : nullptr; return V && !V->bDead; }; if (Lives(E->Gauge) || Lives(E->Gauge2) || Now - Fog < 15) return;
		if (Fog > 0) for (TActorIterator<ADsEnemy> I(W); I; ++I) if (!I->bDead && !I->bAway && (I->bBoss || E->Demon(I->Ent)) && FVector::DistSquared(I->GetActorLocation(), L) < 6000.0 * 6000.0) return;
	}
	S.Place = FVector4(L.X, L.Y, L.Z, P->GetActorRotation().Yaw);
}

void ADsPlayer::Arrive() { bComing = true; bSprint = false; Want = EDsWant::None; SetActorHiddenInGame(true); Play(0, 0, true); DsFogPage::Arrive(); }

const FDsWep* ADsPlayer::Right() const { return Ds::Wep.Find(Ds::Save.R[Ds::Save.CR]); }
const FDsWep* ADsPlayer::Left() const { return Ds::Wep.Find(Ds::Save.L[Ds::Save.CL]); }
int32 ADsPlayer::ItemId() const { return Ds::Save.Belt.IsValidIndex(Ds::Save.At) ? Ds::Save.Belt[Ds::Save.At] : 0; }

void ADsPlayer::CalcCamera(float Dt, FMinimalViewInfo& V)
{
	Super::CalcCamera(Dt, V);
	if (bLeft) { const FVector Body = GetMesh()->DoesSocketExist(TEXT("pelvis")) ? GetMesh()->GetSocketLocation(TEXT("pelvis")) : GetActorLocation(); V.Location = LeftAt; V.Rotation = (Body - LeftAt).Rotation(); return; }
	LeftAt = V.Location; if (DsScope::View(this, V, Dt)) return;
	V.Rotation += ADsField::ShakeAt(this, V.Location);   Show = FMath::Clamp(Show + (bShow ? Dt : -Dt) * 2.5f, 0.f, 1.f);
	static const bool bTour = FParse::Param(FCommandLine::Get(), TEXT("MenuShots")) || FParse::Param(FCommandLine::Get(), TEXT("IntroShots")); static float Said = 0;
	if (bTour && bShow && (Said += Dt) > 1) { Said = 0; const FVector H = GetMesh()->GetBoneLocation(TEXT("head")) - GetActorLocation(), R = GetMesh()->GetBoneLocation(TEXT("r_hand")) - GetActorLocation(); UE_LOG(LogTemp, Display, TEXT("Ds: figure move %d at %.2f s, head %.2f %.2f %.2f, hand %.2f %.2f %.2f"), Cur, Layers.Num() ? Layers.Last().T : -1.f, H.X, H.Y, H.Z, R.X, R.Y, R.Z); }
	if (Glow) Glow->SetVisibility(Show < 0.5f); if (ShowLight) ShowLight->SetIntensity(bOwnEye ? 0.f : 5.f * Show);   if (Show <= 0) { ShowTurn = 0; return; }
	if (bOwnEye)
	{

		V.Location = EyeAt; V.Rotation = EyeLook; V.FOV = FMath::RadiansToDegrees(2 * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(EyeLens) / 2) * V.AspectRatio));
		if (ShowLight) ShowLight->SetWorldLocation(GetActorLocation() + FRotator(0, EyeLook.Yaw + 215, 0).Vector() * 190 + FVector(0, 0, 131)); return;
	}
	const float E = FMath::SmoothStep(0.f, 1.f, Show); const FVector Mid = GetActorLocation() + FVector(0, 0, ShowZ), From = V.Location - Mid;
	float Yaw = GetActorRotation().Yaw + ShowTurn, Dist = 330; FCollisionQueryParams Q(NAME_None, false, this); const FCollisionShape Ball = FCollisionShape::MakeSphere(12);
	auto Room = [&](float Y) { FHitResult H; const FVector D = FRotator(0, Y, 0).Vector(); return GetWorld()->SweepSingleByChannel(H, Mid, Mid + D * 330, FQuat::Identity, ECC_Camera, Ball, Q) ? H.Distance : 330.f; };
	Dist = FMath::Max(130.f, Room(Yaw));
	const float Yaw0 = From.Rotation().Yaw, Y = Yaw0 + FMath::FindDeltaAngleDegrees(Yaw0, Yaw) * E, Z = From.Z * (1 - E), R = FMath::Lerp((float)From.Size2D(), Dist, E);
	const FVector D = FRotator(0, Y, 0).Vector(), Side(-D.Y, D.X, 0); const FVector At = Mid + D * R + FVector(0, 0, Z);

	V.Location = At - Side * ShowX * DsStatue::Side() * E; const FRotator Look = (-D).Rotation(); V.Rotation = FRotator(FMath::Lerp((float)FRotator::NormalizeAxis(V.Rotation.Pitch), 0.f, E), Look.Yaw + FMath::FindDeltaAngleDegrees(Yaw0 + 180, V.Rotation.Yaw) * (1 - E), 0);
	if (ShowK > 0 && ShowH > 0) V.FOV = FMath::Lerp(V.FOV, FMath::RadiansToDegrees(2 * FMath::Atan(ShowK / (Dist * ShowH / ShowCm))), E);
	if (ShowLight) ShowLight->SetWorldLocation(Mid + FRotator(0, Yaw + 35, 0).Vector() * FMath::Min(Dist, 190.f) + FVector(0, 0, 75));
}

static UTexture2D* DsPlain(const FVector3f& K)
{
	const FColor C = FLinearColor(K.X, K.Y, K.Z).ToFColorSRGB(); static TMap<uint32, UTexture2D*> Made; UTexture2D*& T = Made.FindOrAdd(C.DWColor()); if (T) return T;
	T = UTexture2D::CreateTransient(4, 4, PF_B8G8R8A8); FColor* D = (FColor*)T->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE); for (int32 i = 0; i < 16; ++i) D[i] = C; T->GetPlatformData()->Mips[0].BulkData.Unlock(); T->UpdateResource(); T->AddToRoot(); return T;
}

void ADsPlayer::Paint(USkeletalMeshComponent* C)
{
	UDsFiles* F = UDsFiles::Get(this); const FDsSave& S = Ds::Save; const FDsFace& V = S.Face; if (!F || !C->GetSkeletalMeshAsset()) return; const DsFace::FTone& T = DsFace::Book().Tone[FMath::Clamp(V.Tone, 0, 14)]; const int32 Tone = T.Head[S.Gender == 1]; const FLinearColor Tint = V.Colour(FDsFace::SkinC) * FLinearColor(T.Tint.X, T.Tint.Y, T.Tint.Z);
	for (int32 k = 0; k < C->GetNumMaterials(); ++k)
	{
		const FString N = C->GetSkeletalMeshAsset()->GetMaterials()[k].MaterialSlotName.ToString(); const bool bHead = N.EndsWith(TEXT("_head")); const TCHAR* B = bHead ? TEXT("head") : N.EndsWith(TEXT("_bd")) ? TEXT("m_body") : N.EndsWith(TEXT("_am")) ? TEXT("m_arm") : N.EndsWith(TEXT("_lg")) ? TEXT("m_legs") : nullptr;
		if (N == TEXT("cc_eyes")) { if (UMaterialInstanceDynamic* D = C->CreateDynamicMaterialInstance(k)) { const DsFace::FIris& Ir = DsFace::Book().Iris[V.Iris]; if (UTexture* X = F->Tex(Ir.Tex)) D->SetTextureParameterValue(TEXT("Iris"), X);

			D->SetScalarParameterValue(TEXT("IrisSize"), FMath::Max(0.05f, Ir.Size * 0.5f)); if (Ir.White.GetMax() < 0.9f) D->SetTextureParameterValue(TEXT("White"), DsPlain(Ir.White)); D->SetVectorParameterValue(TEXT("ColA"), V.Colour(FDsFace::IrisA)  ); D->SetVectorParameterValue(TEXT("ColB"), V.Colour(FDsFace::IrisB)); D->SetScalarParameterValue(TEXT("Glow"), V.Glow); } continue; }
		if (!B) continue; UMaterialInstanceDynamic* D = C->CreateDynamicMaterialInstance(k); if (!D) continue;
		auto Pic = [&](const TCHAR* P, const FString& Name) { UTexture* X = Name.IsEmpty() ? nullptr : F->Tex(Name); if (X) D->SetTextureParameterValue(P, X); return X != nullptr; };
		Pic(TEXT("Col"), FString::Printf(TEXT("%s_%02d_col"), B, Tone)); D->SetVectorParameterValue(TEXT("Tint"), Tint); if (!bHead) continue;

		Pic(TEXT("Nml"), FString::Printf(TEXT("head_%02d_nml"), Tone)); static const TCHAR* const PN[6] = { TEXT("NForehead"), TEXT("NEyes"), TEXT("NEars"), TEXT("NNose"), TEXT("NMouth"), TEXT("NJaw") }; for (int32 I = 0; I < 6; ++I) Pic(PN[I], FString::Printf(TEXT("head_%02d_nml"), V.Part[I] + 1));
		D->SetScalarParameterValue(TEXT("Age"), V.Slide[0]);

		const DsFace::FHair& H = DsFace::Book().Hair[V.Hair]; D->SetScalarParameterValue(TEXT("ScalpOn"), Pic(TEXT("Scalp"), H.Mask) ? H.Alpha : 0.f); D->SetVectorParameterValue(TEXT("HairCol"), V.Colour(FDsFace::HairC));
		D->SetScalarParameterValue(TEXT("StubbleOn"), V.Side || V.Must || V.Chin ? 1.f : 0.f); D->SetVectorParameterValue(TEXT("BeardCol"), V.Colour(V.Chin ? FDsFace::ChinC : V.Must ? FDsFace::MustC : FDsFace::SideC));
		const DsFace::FBrow& W = DsFace::Book().Brow[V.Brow]; D->SetScalarParameterValue(TEXT("BrowOn"), Pic(TEXT("Brow"), W.Mask) ? W.Alpha : 0.f); Pic(TEXT("BrowN"), W.Nml); D->SetVectorParameterValue(TEXT("BrowAt"), FLinearColor(0.5f, 0.5f - W.Ty * 0.5f, W.Size, 0)); D->SetVectorParameterValue(TEXT("BrowCol"), V.Colour(FDsFace::BrowC));
		for (int32 I = 0; I < 4; ++I)
		{
			const DsFace::FDecal& X = DsFace::Book().Decal[V.Decal[I]]; auto P = [I](const TCHAR* L) { return FName(*FString::Printf(TEXT("%s%d"), L, I)); }; const bool bMask = Pic(*P(TEXT("M")).ToString(), X.Mask);
			const bool bC = Pic(*P(TEXT("C")).ToString(), *X.Col ? X.Col : TEXT("cc_white")), bN = Pic(*P(TEXT("D")).ToString(), X.Nml), bR = Pic(*P(TEXT("R")).ToString(), X.Rgh); const float Z = V.At[I].Z;
			D->SetVectorParameterValue(P(TEXT("At")), FLinearColor(0.5f - V.At[I].X * 0.5f, 0.5f - V.At[I].Y * 0.5f, Z, FMath::DegreesToRadians(V.Turn[I]))); D->SetVectorParameterValue(P(TEXT("On")), FLinearColor(bMask && bC ? X.Alpha * (X.Group == 2 ? 0.5f : 1) : 0, bN ? X.NmlK * (X.Group == 2 ? 0.4f : 1) : 0, bMask && bR ? 1 : 0)); D->SetVectorParameterValue(P(TEXT("Dt")), FLinearColor(X.Tint.X, X.Tint.Y, X.Tint.Z));
		}
	}
}

static FLinearColor DsSheen(const FLinearColor& C)
{
	const float L = 0.3f * C.R + 0.59f * C.G + 0.11f * C.B; auto One = [L](float X) { return FMath::Max(0.f, 1.19f * X - 0.22f * L + 0.0083f); }; return FLinearColor(One(C.R), One(C.G), One(C.B), 1);
}

void ADsPlayer::Reface()
{
	const FDsFace& V = Ds::Save.Face;
	for (USkeletalMeshComponent* C : Parts)
	{
		if (C->ComponentHasTag(TEXT("skin"))) Paint(C);
		if (C->ComponentHasTag(TEXT("face"))) { const TMap<FName, float> W = V.Shapes(Ds::Save.Gender == 1); C->ClearMorphTargets(); for (const auto& P : W) C->SetMorphTarget(P.Key, P.Value, true); }
		for (int32 K = FDsFace::HairC; K <= FDsFace::TeethC; ++K) if (C->ComponentHasTag(*FString::Printf(TEXT("col%d"), K))) for (int32 k = 0; k < C->GetNumMaterials(); ++k) if (UMaterialInstanceDynamic* D = C->CreateDynamicMaterialInstance(k)) D->SetVectorParameterValue(K == FDsFace::TeethC ? TEXT("Tint") : TEXT("HairCol"), K == FDsFace::TeethC ? V.Colour(K) : DsSheen(V.Colour(K)));
	}
}

void ADsPlayer::Dress()
{
	UDsFiles* F = UDsFiles::Get(this); if (!F) return;
	Unglass();
	const FDsSave& S = Ds::Save; USkeletalMesh* Whole = F->Skin(TEXT("knight"), TEXT("char_moves"));
	if (GetMesh()->GetSkeletalMeshAsset() != Whole) { GetMesh()->SetSkeletalMesh(Whole); GetMesh()->SetAnimInstanceClass(UDsAnim::StaticClass()); }
	for (USkeletalMeshComponent* P : Parts) P->DestroyComponent(); Parts.Reset();

	const bool bHelmet = DsOpt::bHelmet && !bBareHead;
	const bool bFemale = S.Gender == 1; bool bOther = bFemale || !bHelmet; TArray<USkeletalMesh*> M; M.SetNum(4);
	for (int32 i = 0; i < 4; ++i) { const FDsArm* A = Ds::Arm.Find(S.Arm[i]); M[i] = A ? F->Armour(A->Model, i, A->Sex, bFemale) : nullptr; if (!A || A->Model != 8010) bOther = true; }
	USkeletalMesh* Body = F->Skin(TEXT("armor"), bFemale ? TEXT("f_naked") : TEXT("m_naked"));
	if (S.bStarted && bOther && Body)
	{
		GetMesh()->SetVisibility(false, false); GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones; TArray<USkeletalMesh*> All = M; All.Add(Body); USkeletalMesh* Face = bTalkHead ? F->Skin(TEXT("face_talk"), bFemale ? TEXT("f_face") : TEXT("m_face")) : nullptr; if (!Face) Face = F->Skin(TEXT("face"), bFemale ? TEXT("f_face") : TEXT("m_face")); if (Face) All.Add(Face);
		for (USkeletalMesh* X : All) if (X && (X != M[0] || bHelmet))
		{
			USkeletalMeshComponent* C = NewObject<USkeletalMeshComponent>(this, MakeUniqueObjectName(this, USkeletalMeshComponent::StaticClass(), X->GetFName())); C->SetupAttachment(GetMesh()); C->SetSkeletalMesh(X); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->RegisterComponent(); AddInstanceComponent(C);   C->SetLeaderPoseComponent(GetMesh()); C->bUseAttachParentBound = true; Parts.Add(C);
			F->ApplyMaterials(C); if (X == Body || X == Face) C->ComponentTags.Add(TEXT("skin")); if (X == Face) C->ComponentTags.Add(TEXT("face"));

			if (X == Body) for (int32 k = 0; k < X->GetMaterials().Num(); ++k) { const FString N = X->GetMaterials()[k].MaterialSlotName.ToString(); const bool bHide = (N.EndsWith(TEXT("_bd")) && M[1]) || (N.Contains(TEXT("bra")) && M[1]) || ((N.EndsWith(TEXT("_lg")) || N.Contains(TEXT("shorts"))) && M[3]) || (N.EndsWith(TEXT("_am")) && M[2]) || (Face && (N.EndsWith(TEXT("_head")) || N == TEXT("cc_eyes"))); if (bHide) for (int32 l = 0; l < C->GetNumLODs(); ++l) C->ShowMaterialSection(k, k, false, l); }
		}

		const bool bHat = M[0] && bHelmet; const FDsFace& V = S.Face; struct FOn { const TCHAR* Dir; const TCHAR* Name; int32 Col; }; const DsFace::FHair& H = DsFace::Book().Hair[V.Hair];
		const FDsArm* Worn0 = bHat ? Ds::Arm.Find(S.Arm[0]) : nullptr; DsFace::FCover Cv; Cv.Hair = 0; if (Worn0) Cv = DsFace::Cover(Worn0->Model, bFemale);
		auto Under = [F](const TCHAR* Full, int32 Kind, const TCHAR* Else) -> const TCHAR* { if (!Kind || !*Full) return Full; const FString* X = DsFace::Under(Full, Kind); if (!X) return Else; if (*X == TEXT("-")) return TEXT(""); if (Kind == 2 && !F->Has(TEXT("hair"), *X)) if (const FString* Y = DsFace::Under(Full, 1)) return **Y; return **X; };
		const TCHAR* const HairOn = Cv.Hair > 3 ? TEXT("") : Under(H.Model, Cv.Hair, *H.Helm ? H.Helm : H.Hat); auto Beard = [&](const TCHAR* Full) { return Cv.Beard > 1 ? TEXT("") : Under(Full, Cv.Beard ? 3 : 0, Full); };
		const FOn On[] = { { TEXT("hair"), HairOn, FDsFace::HairC }, { TEXT("hair"), Beard(DsFace::Book().Side[V.Side].Model), FDsFace::SideC }, { TEXT("hair"), Beard(DsFace::Book().Must[V.Must].Model), FDsFace::MustC }, { TEXT("hair"), Beard(DsFace::Book().Chin[V.Chin].Model), FDsFace::ChinC }, { TEXT("teeth"), DsFace::Book().Teeth[V.Teeth].Model, FDsFace::TeethC } };
		for (const FOn& N : On) if (*N.Name) if (USkeletalMesh* X = F->Skin(N.Dir, N.Name))
		{
			USkeletalMeshComponent* C = NewObject<USkeletalMeshComponent>(this, MakeUniqueObjectName(this, USkeletalMeshComponent::StaticClass(), X->GetFName())); C->SetupAttachment(GetMesh()); C->SetSkeletalMesh(X); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->RegisterComponent(); AddInstanceComponent(C);   C->SetLeaderPoseComponent(GetMesh()); C->bUseAttachParentBound = true; Parts.Add(C); F->ApplyMaterials(C); C->ComponentTags.Add(*FString::Printf(TEXT("col%d"), N.Col));

			if (const TObjectPtr<USkeletalMeshComponent>* Head = Parts.FindByPredicate([](const TObjectPtr<USkeletalMeshComponent>& Q) { return Q->ComponentHasTag(TEXT("face")); })) if (DsFaceRide::Has(X)) UDsClothAnim::Wear(C, GetMesh(), Head->Get(), bFemale);
		}
		Reface();
	}
	else { GetMesh()->SetVisibility(true, false); GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPose; F->ApplyMaterials(GetMesh()); }
	const FDsWep* R = S.bStarted ? Right() : Ds::Wep.Find(20200); const FDsWep* L = S.bStarted ? Left() : Ds::Wep.Find(150200);
	const bool bBow = R && R->Mot == 44; Arm(RHand, R ? F->Weapon(R->Model) : nullptr, bBow ? TEXT("l_weapon") : TEXT("r_weapon")); if (bBow && !GetMesh()->DoesSocketExist(TEXT("l_weapon"))) Arm(RHand, F->Weapon(R->Model), TEXT("l_shield"));
	const bool bShield = L && L->Cat >= 10; Arm(LHand, L && !bTwo ? F->Weapon(L->Model) : nullptr, bShield || !GetMesh()->DoesSocketExist(TEXT("l_weapon")) ? TEXT("l_shield") : TEXT("l_weapon")); LHand->SetVisibility(!bTwo && L);

	const bool bPuppet = IsA<ADsGuest>(); const int32 FormIs = bPuppet ? ::Cast<ADsGuest>(this)->bOrange ? 9 : DsGive::Form(this) : DsOnline::Side() ? DsOnline::Side() == 1 ? DsOnline::Orange() ? 9 : 2 : 3 : S.bSoulForm ? 1 : 0; UMaterialInterface* Rim = S.bStarted && FormIs > 0 && !bOwnEye   ? DsForm::Rim(bPuppet ? DsForm::EWho::People : DsForm::EWho::Player, FormIs) : nullptr; TInlineComponentArray<UMeshComponent*> Worn(this); for (UMeshComponent* C : Worn) if (C->IsA<USkeletalMeshComponent>() || C == RHand || C == LHand) C->SetOverlayMaterial(Rim);
	for (UStaticMeshComponent* C : { RHand.Get(), LHand.Get() }) C->SetForceDisableNanite(Rim != nullptr);
	if (S.bStarted) HpMax = Ds::MaxHp(); StamMax = Ds::MaxStam();
}

FVector ADsPlayer::GuardCut() const { const FDsWep* W = bTwo ? Right() : Left(); return W ? FVector(W->GP, W->GM, W->GF) : FVector(30, 0, 0); }
int32 ADsPlayer::GuardWep() const { const FDsWep* W = bTwo ? Right() : Left(); return W ? W->Id : 0; }
float ADsPlayer::GuardStam() const { const FDsWep* W = bTwo ? Right() : Left(); return W ? W->GS : 20; }
int32 ADsPlayer::GuardLevel() const { const FDsWep* W = bTwo ? Right() : Left(); return W ? W->GuardLv : 0; }
int32 ADsPlayer::GuardFloor(int32 Lvl) const { const FDsWep* W = bTwo ? Right() : Left(); return W ? Ds::GuardFloor(Lvl, W->Mot, bTwo) : -1000; }

FVector2f ADsPlayer::PushRate(bool bBlock) const
{
	FVector2f R = FVector2f::ZeroVector; for (int32 Id : Ds::Save.Arm) if (const FDsArm* A = Ds::Arm.Find(Id)) R.X += A->PushCut;
	if (bBlock) if (const FDsWep* W = bTwo ? Right() : Left()) R += FVector2f(W->PushGuard, W->PushBack);
	return R;
}
bool ADsPlayer::Parrying() const { return Cur > 0 && Cur % 10000 == 5100 && Mv && Mv->Hits.Num() && Mv->Hits[0].J == 450 && Now() <= Mv->Hits[0].E + 0.05f; }

void ADsPlayer::AutoEquip(int32 Cat, int32 Id)
{
	if (!DsOpt::bAuto) return; FDsSave& V = Ds::Save; int32* To = nullptr; auto Try = [&To](int32& S) { if (!To && S <= 0) To = &S; };
	if (Cat == DsArmour) { if (const FDsArm* X = Ds::Arm.Find(Id)) if (X->Slot >= 0 && X->Slot < 4) Try(V.Arm[X->Slot]); }
	else if (Cat == DsRing) { Try(V.Ring[0]); Try(V.Ring[1]); }
	else if (Cat == DsWeapon) { const FDsWep* X = Ds::Wep.Find(Id); if (!X || X->Cat == 13 || X->Cat == 14) return; if (X->Cat >= 10 && X->bLeft) { Try(V.L[0]); Try(V.L[1]); } else if (X->bRight) { Try(V.R[0]); Try(V.R[1]); } }
	if (To) { *To = Id; Dress(); Ds::Store(); }
}
FVector ADsPlayer::Defence() const
{
	FVector D = Ds::BaseDefence(); for (int32 Id : Ds::Save.Arm) if (const FDsArm* A = Ds::Arm.Find(Id)) D += FVector(A->Phys, A->Mag, A->Fire);
	if (Ds::Save.Ring[0] == 107 || Ds::Save.Ring[1] == 107) D.Z *= 1.4; if ((Ds::Save.Ring[0] == 103 || Ds::Save.Ring[1] == 103) && Hp <= HpMax * 0.3f) { D.X *= 1.5; D.Z *= 1.5; } D.Y *= DsMagic::Defence(this); return D;
}

int32 ADsPlayer::Family() const
{
	const FDsWep* W = Right(); int32 M = W ? W->Mot : 23; if (HasClip(M * 10000 + (bTwo ? 4000 : 3000))) return M;
	return M == 26 || M == 29 || M == 35 ? 25 : 23;
}

FDsBlow ADsPlayer::BlowFor(int32 J)
{
	FDsBlow B; const FDsWep* W = Cur % 10000 >= 5000 && Cur % 10000 < 5300 ? Left() : Right(); static FDsWep Fist; if (!W) { Fist.Phys = 30; Fist.Var = 23000; W = &Fist; }
	const TMap<int32, FDsBeh>* V = Ds::PBeh.Find(W->Var); if (!V) V = Ds::PBeh.Find(W->Var / 1000 * 1000); if (!V) V = Ds::PBeh.Find(23000);
	FDsAtk A; A.CP = A.CM = A.CF = A.CS = 1; if (const FDsBeh* H = V ? V->Find(J) : nullptr) { B.Type = H->Type; if (const FDsAtk* X = Ds::PAtk.Find(H->Atk)) A = *X; } B.Of(A);
	const FVector R = Ds::Rating(*W, bTwo); B.Phys = R.X * A.CP + A.Phys; B.Mag = R.Y * A.CM + A.Mag; B.Fire = R.Z * A.CF + A.Fire; B.Stam = (W->St + A.Stam) * FMath::Max(1.f, A.CS); B.Lvl = FMath::Max(1, A.Lvl); B.Push = A.Push; B.Rad = A.Rad; B.Rep = W->Rep * A.CRep + A.Rep; B.Poise = W->Sa * A.CSa + A.Poise; if (W == Right()) { DsMagic::Arm(this, B);  } if (const TArray<int32>* Se = DsMagic::WepHits(W->Id)) B.Se = *Se; return B;
}

void ADsPlayer::HitLanded(ADsFighter* On, bool bBlocked) { Hit = 0.12f; if (bBlocked && On && On->bRepels && Cur / 10000 == Family()) { const int32 K = Family() * 10000 + (bTwo ? 4200 : 3200); if (HasClip(K)) Do(K, 0.05f); } }

void ADsPlayer::Take(const FDsBlow& B, ADsFighter* From, const FVector& Where)
{
	if (bComing || (bMenu && !Ds::Save.bStarted) || (::Cast<ADsGuest>(From) && !DsOnline::Real())) return; if (DsOnline::Foresee(this, B, From, Where)) return;
	Super::Take(B, From, Where); Using = 0; UseAt = -1; StabAt = -1; Rest = 0.6f; Hit = 0.2f;
}

FString ADsPlayer::Kind() const
{
	const FDsWep* W = Cur % 10000 >= 5000 && Cur % 10000 < 5300 ? Left() : Right(); if (!W) return TEXT("Body|Blowing|Small"); const int32 M = W->Mot; const bool bBig = M == 25 || M == 26 || M == 32 || M == 35 || M == 38 || M == 47;
	if (M == 42) return TEXT("Body|Blowing|Small"); const bool bClub = W->Img.Contains(TEXT("club")); const TCHAR* How = M == 33 || M == 35 ? TEXT("Blowing") : M == 27 || M == 36 ? TEXT("Piercing") : TEXT("Slashing"); return FString::Printf(TEXT("%s|%s|%s"), bClub ? TEXT("Wood") : TEXT("Iron"), How, bBig ? TEXT("Large") : TEXT("Small"));
}
int32 ADsPlayer::Made() const { const int32 Id = Ds::Save.Arm[1]; return Id > 0 ? ADsField::Stuff(TEXT('A'), Id) : 59; }

void ADsPlayer::Oil()
{
	UStaticMesh* M = RHand ? RHand->GetStaticMesh().Get() : nullptr; const bool b = Boost > 0 && M && !bDead; if (OilFx && (!b || OilOn != M)) { DsGive::Unblade(OilFx); ADsField::End(this, OilFx); OilFx = 0; DsGive::Burn(RHand, false); } if (!b || OilFx) return;
	OilOn = M; OilFx = DsGive::Blade(this, DsLast.CoatState == 64 ? TEXT("sticky_white_slime_weapon_size") : DsLast.CoatState == 63 || bBlackOil ? TEXT("black_turpentine_size") : TEXT("turpentine_size"));
	if (OilFx) DsGive::Burn(RHand, true, DsLast.CoatState == 64 ? TEXT("WebBlend") : TEXT("FireBlend"));
}

bool ADsPlayer::bTourGod = false; bool ADsPlayer::bTourAsked = false;
void ADsPlayer::Die(ADsFighter* By)
{
	{ if (!bTourAsked) { bTourAsked = true; FString T; if (FParse::Value(FCommandLine::Get(), TEXT("Tour="), T)) bTourGod = true; } } if (bTourGod) { Hp = HpMax; return; }
	if (bDead || DsMagic::Rise(this)) return; bSoulBody = Ds::Save.bSoulForm; Super::Die(By); DeadFor = 0.01f; Lock = nullptr; FDsSave& S = Ds::Save;
	DsLast = FDsGoodsLast();
	if (S.bStarted && DsOnline::Died(this, By)) return; if (!S.bStarted) return; S.Place = FVector4(0, 0, 0, 0);
	const FString Where = Ds::MapName(GetWorld()); if (Where.StartsWith(TEXT("Tutorial"))) { if (Where != TEXT("Tutorial") || S.Flags.Contains(14160)) S.bSoulForm = true; S.Hp = -1; S.Mp = -1; Ds::Store(); return; }
	if (!S.bSoulForm) Ds::DiedInBody(Ds::MapName(GetWorld()));

	const FVector Lies = StainAt(); DsEcho::Died(this, Lies - FVector(0, 0, 90)); S.StainSouls = S.Souls; S.Souls = 0; S.StainMap = Ds::MapName(GetWorld()); S.StainPos = Lies - FVector(0, 0, 60);   S.bSoulForm = true; S.Hp = -1; S.Mp = -1; Ds::Store();
}

void ADsPlayer::Cycle(int32 W)
{
	FDsSave& S = Ds::Save; const bool bR = W == 0 && Ds::Wep.Contains(S.R[1 - S.CR]), bL = W == 1 && (Ds::Wep.Contains(S.L[1 - S.CL]) || Ds::Wep.Contains(S.L[S.CL]));
	if (bR || bL)
	{
		if (Handling()) return; const FDsWep* Was = bR ? Right() : Left(), *New = Ds::Wep.Find(bR ? S.R[1 - S.CR] : S.L[1 - S.CL]); const int32 B = bR ? 60 : 80;
		if (bTwo) { const int32 P = Place(Left()); HandQ.Add({ P == 1 ? 40 : P == 2 ? 41 : 42, 2 }); } HandQ.Add({ B + Place(Was), bR ? 3 : 4 }); HandQ.Add({ B + 5 + Place(New), 0 });
	} else if (W == 2 && S.Belt.Num()) S.At = (S.At + 1) % S.Belt.Num();
	else if (W == 3 && S.Mem.Num()) { const int32 At = S.Mem.Find(S.Spell); S.Spell = S.Mem[(At + 1) % S.Mem.Num()]; }
}

int32 ADsPlayer::Place(const FDsWep* W)
{
	if (!W) return 1; switch (W->Mot) { case 47: case 48: return 0; case 36: case 37: case 38: case 39: case 40: return 3; case 25: case 26: case 32: case 35: case 44: case 45: case 46: return 2; default: return 1; }
}

int32 ADsPlayer::Held(int32 K) const
{
	if (K < 0 || K >= 10000 || (Stand < 0 && !Ds::Save.bStarted)) return K; const FDsWep* R = Right(), *L = Left(); const bool bOwn = Stand < 0;

	if (bOwn && !bTwo && L && L->Mot == 47 && (K == 1 || K == 150 || K == 151 || K == 160) && HasClip(K + 2)) K += 2;

	if (K == 0 && (bOwn ? Ds::Burden() >= Ds::MaxBurden() : (Stand & 1) != 0) && HasClip(9)) K = 9;

	const int32 S = !bOwn ? (Stand & 2 ? 2 : 0) : R ? (bTwo ? R->Two : R->One) : 0; const bool bB = bOwn ? Ds::Save.Walk == 1 : (Stand & 4) != 0;
	if (bB && HasClip((200 + S) * 10000 + K)) return (200 + S) * 10000 + K; if (S && HasClip(S * 10000 + K)) return S * 10000 + K; return bB && HasClip(2000000 + K) ? 2000000 + K : K;
}

void ADsPlayer::CastWith(bool bLeftHand)
{
	const FDsWep* W = bLeftHand ? Left() : Right(); if (!W) return; int32 Id = Ds::Save.Spell; const DsMagic::FSpell* S = DsMagic::Find(Id); auto Fits = [W](const DsMagic::FSpell* X) { return X && (X->bMiracle ? W->bMiracle : W->bMagic); };
	if (!Fits(S)) { Id = 0; for (int32 X : Ds::Save.Mem) if (Fits(DsMagic::Find(X))) { Id = X; break; } } if (Id) DsMagic::Start(this, Id, bLeftHand);
}

void ADsPlayer::HandDone(int32 What)
{
	FDsSave& S = Ds::Save; if (!What) return; if (What == 1) bTwo = Right() != nullptr; else if (What == 2) bTwo = false; else if (What == 3) S.CR = 1 - S.CR; else if (What == 4) S.CL = 1 - S.CL; Dress();
}

void ADsPlayer::HandRush() { if (!Handling()) return; const int32 D = Hand.Do; Hand = { 0, 0 }; const TArray<FHand> Q = HandQ; HandQ.Reset(); HandDone(D); for (const FHand& H : Q) HandDone(H.Do); bUpOnce = false; }

void ADsPlayer::Hands(float Dt)
{
	if (bDead || (Busy() && Handling())) { HandRush(); return; }
	if (Hand.Clip) DsSound::Step(this, HandT, HandT + Dt, Hand.Clip, Held(Hand.Clip));
	if (Hand.Clip && (HandT += Dt) >= Upper.Seq->GetPlayLength() - 0.05f) { HandDone(Hand.Do); Hand = { 0, 0 }; }

	if (Hand.Clip >= 40 && Hand.Clip < 43 && Hand.Do && HandT >= 0.17f) { const int32 D = Hand.Do; Hand.Do = 0; HandDone(D); }
	while (!Hand.Clip && HandQ.Num())
	{
		Hand = HandQ[0]; HandQ.RemoveAt(0); HandT = 0; const TObjectPtr<UAnimSequence>* A = Set ? Set->Find(Held(Hand.Clip)) : nullptr; if (!A || !*A) { const int32 D = Hand.Do; Hand = { 0, 0 }; HandDone(D); continue; }
		Upper = FDsLayer(); Upper.Seq = A->Get(); Upper.bLoop = false; bUpOnce = true;
	}
	if (!Hand.Clip) bUpOnce = false;
}

static TAutoConsoleVariable<int32> CBowArrow(TEXT("ds.BowArrow"), 0, TEXT("tests only: draw and shoot this arrow (160000, 160100 ...) whatever is carried"));
const FDsWep* ADsPlayer::Quiver() const
{
	const FDsWep* B = Right(); const int32 Cat = B && B->Mot == 46 ? 14 : 13; if (const int32 Id = CBowArrow.GetValueOnGameThread()) if (const FDsWep* X = Ds::Wep.Find(Id); X && X->Cat == Cat) return X;
	for (int32 W : Ds::Save.Weps) if (const FDsWep* X = Ds::Wep.Find(W)) if (X->Cat == Cat) return X;   return nullptr;
}
static int32 DsArrowNr(const FDsWep* A) { const int32 N = A && A->Cat == 13 ? A->Var - 90000 : 0; return N >= 0 && N <= 8 ? N : 0; }
FVector ADsPlayer::Sight() const { return Lock.IsValid() ? Lock->Chest() : Chest() + GetControlRotation().Vector() * 3000; }

void ADsPlayer::Arms(int32 St, int32 Clip) { BowSt = St; BowClip = Clip; BowT = 0; Upper = FDsLayer(); Upper.Seq = (*Set)[Clip].Get(); Upper.bLoop = St == 2; bUpOnce = St != 2; }

bool ADsPlayer::Draw()
{
	const FDsWep* W = Right(); const bool bX = W && W->Mot == 46; const float Free = BowSt == 4 ? 1.067f : BowSt == 5 ? bX ? 0.833f : 1.333f : 100; if (BowSt && BowT < Free) return true;
	const int32 Raise = !bX ? 140400 : bTwo && HasClip(160400) ? 160400 : 400, None = bX ? 410 : 7510, Shot = !bX ? 444000 : bTwo ? 464000 : 463000; if (!HasClip(Raise) || !HasClip(Shot) || (!bX && !HasClip(140410))) return false;
	if (!bX && !bTwo) { if (!Handling()) Act(EDsWant::Two, FVector::ZeroVector); bBowNext = true; return true; }
	if (Handling()) return true; bBusy = false; if (Quiver()) Arms(bX ? 3 : 1, Raise); else if (HasClip(None)) { Arms(5, None); UE_LOG(LogTemp, Display, TEXT("Ds: BOW nothing to shoot with (clip %d)"), None); } return true;
}

void ADsPlayer::Nock()
{
	const bool bOn = !bDead && ((BowSt == 1 && BowT < 1.2333f) || BowSt == 2 || (Cur == 444000 && Busy() && Now() < 0.0667f)); const int32 N = 300 + DsArrowNr(Quiver());
	if (!bOn || (ArrowIs && ArrowIs != N)) { if (ArrowIs) { ArrowIs = 0; ADsField::End(this, ArrowFx); ArrowFx = 0; if (Arrow) Arrow->SetVisibility(false); } if (!bOn) return; }
	if (ArrowIs) return; ArrowIs = N;
	if (!Arrow) { Arrow = NewObject<UStaticMeshComponent>(this, TEXT("Arrow")); Arrow->SetCollisionEnabled(ECollisionEnabled::NoCollision); Arrow->SetCanEverAffectNavigation(false); Arrow->SetupAttachment(GetMesh(), TEXT("r_weapon")); Arrow->RegisterComponent(); AddInstanceComponent(Arrow); }
	static const float Out[9] = { 84.387f, 84.443f, 84.633f, 93.083f, 82.615f, 84.393f, 83.636f, 82.62f, 72.18f }; const FString M = FString::Printf(TEXT("SM_arrow%d"), N); UStaticMesh* S = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Ds/proj/%s.%s"), *M, *M));
	Arrow->SetStaticMesh(S); Arrow->SetRelativeLocationAndRotation(FVector(-Out[N - 300], -0.627f, -0.62f), FQuat(0.70711, -0.70711, 0, 0).GetNormalized()); Arrow->SetVisibility(true);
	Arrow->SetOverlayMaterial(RHand->GetOverlayMaterial()); Arrow->SetForceDisableNanite(RHand->GetOverlayMaterial() != nullptr);

	if (N == 304) { const FTransform W = FTransform(FRotator(0, 180, 0), FVector(0, -48.7f, 0)) * Arrow->GetComponentTransform(); ArrowFx = ADsField::Play(this, TEXT("fire_arrow_on_bow"), W.GetLocation(), W.Rotator(), Arrow); }
	UE_LOG(LogTemp, Display, TEXT("Ds: BOW arrow %d in the hand (%s), %s"), N, S ? TEXT("model there") : TEXT("NO MODEL"), BowSt ? TEXT("drawing") : TEXT("shooting"));
}

void ADsPlayer::Bow(float Dt, bool bKept)
{
	const FDsWep* W = Right(); const bool bX = W && W->Mot == 46, bBow = W && (W->Mot == 44 || bX) && !bDead && !GetCharacterMovement()->IsFalling();
	if (bBowNext && (!bBow || !bKept || Busy())) bBowNext = false; if (bBowNext && bTwo && !Handling()) { bBowNext = false; Draw(); }
	if (BowSt && (!bBow || (!bTwo && !bX) || Busy() || Handling() || bSprint)) BowSt = 0;
	if (bReload && !(Cur == 463000 && Busy())) { bReload = false; if (bBow && bX && !bTwo && !Busy() && !Handling() && !BowSt && HasClip(420)) Arms(4, 420); }
	if (BowSt)
	{
		bGuard = false; if (Aims()) { if (!Lock.IsValid()) FaceTo(GetActorLocation() + GetControlRotation().Vector().GetSafeNormal2D() * 200, Dt, 360); else FaceTo(Lock->GetActorLocation(), Dt, 360); }
		const float L = Upper.Seq ? Upper.Seq->GetPlayLength() : 0; BowT += Dt;
		auto Shoot = [this](int32 K) { BowSt = 0; Do(K, 0.2f);   Upper = FDsLayer(); Upper.Seq = (*Set)[K].Get(); Upper.bLoop = false; bUpOnce = true; UpperW = 1; bLoosed = true; bReload = K == 463000; UE_LOG(LogTemp, Display, TEXT("Ds: BOW let go")); };
		if (BowSt == 1 && BowT >= L - 0.02f) { Arms(2, 140410); UE_LOG(LogTemp, Display, TEXT("Ds: BOW held")); }
		else if (BowSt == 2) { if (L > 0 && BowT >= L) BowT -= L; if (!bKept) Shoot(444000); }
		else if (BowSt == 3) { if (BowT >= L - 0.02f) Shoot(bTwo ? 464000 : 463000); }
		else if (BowSt > 3 && BowT >= L - 0.02f) BowSt = 0;
	}
	Nock();
}

void ADsPlayer::Fire(int32 Judge)
{
	const FDsWep* W = Right(); const bool bX = W && W->Mot == 46; if (Judge != 300 || !W || (W->Mot != 44 && !bX)) return; const FDsWep* A = Quiver(); if (!A) return; FDsWep Q = *W; Q.Phys += A->Phys; Q.Mag += A->Mag; Q.Fire += A->Fire;
	const int32 Shot = bX ? 209 + FMath::Clamp(A->Var - 91000, 0, 3) : 200 + DsArrowNr(A);   float Cost = bX ? 0 : 10; if (const TMap<int32, FDsBeh>* V = Ds::PBeh.Find(A->Var)) if (const FDsBeh* B = V->Find(Judge)) Cost = B->Stam; if (Cost > 0) Spend(Cost);

	FVector From = bX ? GetMesh()->GetSocketLocation(TEXT("r_weapon")) : Arrow && Arrow->GetStaticMesh() ? Arrow->GetComponentLocation() : Chest() + GetActorForwardVector() * 50; FHitResult H; FCollisionQueryParams P(NAME_None, true, this); if (GetWorld()->LineTraceSingleByChannel(H, Chest(), From, ECC_Visibility, P)) From = Chest();
	ADsShot::Loose(this, Shot, From, Sight(), Ds::Rating(Q), DsMagic::WepHits(A->Id));

	int32 Left = 0; TArray<int32>& L = Ds::Save.Weps; for (int32 i = L.Num() - 1, Id = 0; i >= 0; --i) if (Ds::Wep.Find(L[i]) == A) { if (!Id) { Id = L[i]; L.RemoveAt(i); } else ++Left; }
	UE_LOG(LogTemp, Display, TEXT("Ds: BOW shoots bullet %d from %s, stamina %.0f, %d left"), Shot, *From.ToCompactString(), Cost, Left);
}

bool ADsPlayer::Pushes() const
{
	if (Wish.Size2D() < 0.6 || (Wish.GetSafeNormal2D() | GetActorForwardVector()) < 0.6) return false;
	for (const TWeakObjectPtr<ADsFighter>& P : All())
	{
		const ADsFighter* V = P.Get(); if (!V || V == this || V->GetWorld() != GetWorld() || V->bDead || !Hostile(this, V)) continue;
		const FVector D = V->GetActorLocation() - GetActorLocation(); if (D.Size2D() - V->GetCapsuleComponent()->GetScaledCapsuleRadius() > 170 || FMath::Abs(D.Z) > 150 || !Facing(V->GetActorLocation(), 50)) continue;
		if (Tilted < 0.4f || V->Guarding()) return true;
	}
	return false;
}

bool ADsPlayer::Attack(bool bHeavy)
{
	if (Stam <= 0) return false;
	const FDsWep* W = Right(); if (W && (W->bMagic || W->bMiracle) && !bHeavy) { Cast(); return true; }
	if (W && (W->Mot == 44 || W->Mot == 46)) return Draw();

	if (!bHeavy)
	{
		static const TSet<FString> Bodies = { TEXT("c1000"), TEXT("c2000"), TEXT("c2010"), TEXT("c2020"), TEXT("c2030"), TEXT("c2070"), TEXT("c2080"), TEXT("c2100"), TEXT("c2110"), TEXT("c4020"), TEXT("c4021"), TEXT("c4022"), TEXT("c4030") };
		ADsFighter* Best = nullptr; bool bRip = false; double Near = 1e9;
		for (const TWeakObjectPtr<ADsFighter>& P : All())
		{
			ADsFighter* V = P.Get(); if (!V || V->GetWorld() != GetWorld() || !Hostile(this, V) || V->bDead || (!V->bPerson && !Bodies.Contains(V->Chr))) continue; const FVector D = V->GetActorLocation() - GetActorLocation(); const double L = D.Size2D(), Side = V->GetActorForwardVector() | GetActorForwardVector();
			const float Hv = V->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), Hm = GetCapsuleComponent()->GetScaledCapsuleHalfHeight(); if (L >= Near || FMath::Abs((D.Z - Hv) + Hm) > 50) continue;
			if (V->ParriedFor > 0) { if (L <= 400 && Side <= 0 && Facing(V->GetActorLocation(), 80)) { Best = V; bRip = true; Near = L; } }
			else if (L <= 200 && Side >= 0.5 && (V->GetActorForwardVector() | D.GetSafeNormal2D()) > 0 && Facing(V->GetActorLocation(), 50)) { Best = V; bRip = false; Near = L; }
		}
		const int32 Fa = Family(), Pf = (Fa == 26 ? 25 : Fa == 28 ? 23 : Fa) * 10000; int32 K = Pf + (bRip ? (bTwo ? 4201 : 3201) : bTwo ? 4400 : 3400), Hk = Pf + (bRip ? (bTwo ? 2421 : 2021) : bTwo ? 2420 : 2020); const FDsPair* Pr = Best && HasClip(K) && Best->HasClip(Hk) ? Ds::PairOf(Best->Chr, Hk) : nullptr;
		if (!Pr) { K = Fa * 10000 + (bRip ? 3201 : bTwo ? 4400 : 3400); Hk = bRip ? 2021 : 2020; }
		if (Best && HasClip(K) && Best->HasClip(Hk))
		{
			ADsFighter* V = Best; const FVector D = (V->GetActorLocation() - GetActorLocation()).GetSafeNormal2D(); const double Yaw = D.Rotation().Yaw; SetActorRotation(FRotator(0, Yaw, 0)); V->SetActorRotation(FRotator(0, Yaw + (Pr ? Pr->Yaw : bRip ? 180 : 0), 0));
			Do(K, 0.08f); V->StabFam = Family(); V->Do(Hk, 0.08f); DsOnline::Stab(V, Hk, Family()); V->ParriedFor = 0; Victim = V; StabAt = Pr && Pr->Hurt >= 0 ? Pr->Hurt : bRip ? 1.4f : 0.9f; Spend(20);
			const float For = Pr && Pr->Free >= 0 ? FMath::Max(Pr->Free, StabAt + 0.2f) : FMath::Max(StabAt + 0.5f, V->CurLen() * 0.6f); Join(V, FMath::Max(For, CurLen())); V->Join(this, For);
			FVector Way = GetActorLocation() + (Pr ? GetMesh()->GetComponentQuat().RotateVector(FVector(Pr->At.X, Pr->At.Y, 0)) : D * (bRip ? 140 : 140.9)) - V->GetActorLocation(); Way.Z = 0;
			TWeakObjectPtr<ADsFighter> Vw = V; const double T0 = GetWorld()->GetTimeSeconds(); double Was = 0;
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Vw, T0, Way, Was](float) mutable { ADsFighter* X = Vw.Get(); if (!X) return false; const double A = FMath::Clamp((X->GetWorld()->GetTimeSeconds() - T0) / 0.1, 0., 1.); X->AddActorWorldOffset(Way * (A - Was), true); Was = A; return A < 1; }));
			UE_LOG(LogTemp, Display, TEXT("Ds: STAB %d with %s %d, %.0f cm to its place, the blow at %.2f s"), K, *V->Chr, Hk, Way.Size(), StabAt); return true;
		}
	}
	const int32 F = Family(), Id = Cur % 10000, Fam = Cur / 10000; int32 K = bTwo ? 4000 : 3000;
	if (Cur == 510) K = bTwo ? 4500 : 3500; else if (Fam == 0 && Id >= 680 && Id < 740) K = bTwo ? 4900 : 3900;
	else if (bHeavy) { K = bTwo ? 4300 : 3300; if (Fam == F && (Id == 3300 || Id == 3301 || Id == 4300 || Id == 4301) && HasClip(F * 10000 + K + 10)) K += 10; else if (Fam == F && (Id == 3000 || Id == 4000) && HasClip(F * 10000 + K + 1)) K += 1; }
	else if (Fam == F && (Id == 3000 || Id == 4000)) K += 1; else if (Fam == F && (Id == 3001 || Id == 4001) && HasClip(F * 10000 + K + 2)) K += 2;
	if (!bHeavy && Cur != 510 && !(Fam == 0 && Id >= 680 && Id < 740) && !bSprint && Pushes() && HasClip(F * 10000 + (bTwo ? 4100 : 3100))) K = bTwo ? 4100 : 3100;
	if (!HasClip(F * 10000 + K)) K = bTwo ? 4000 : 3000;
	if (!HasClip(F * 10000 + K)) return false;
	Do(F * 10000 + K, 0.1f); float Cost = 20; if (Mv && Mv->Hits.Num()) if (const FDsWep* X = W) { const TMap<int32, FDsBeh>* V = Ds::PBeh.Find(X->Var); if (!V) V = Ds::PBeh.Find(X->Var / 1000 * 1000); if (const FDsBeh* B = V ? V->Find(Mv->Hits[0].J) : nullptr) Cost = B->Stam; } Spend(Cost);
	if (Lock.IsValid()) FaceTo(Lock->GetActorLocation(), 1, 100000);
	return true;
}

void ADsPlayer::Cast()
{
	CastWith(false);
}

void ADsPlayer::UseItem()
{
	const int32 Id = DsMenuGood ? DsMenuGood : ItemId(); const FDsGood* G = Ds::Good.Find(Id); int32* N = Ds::Save.Goods.Find(Id); if (!G || !N || *N <= 0 || !DsMenuUse::Allowed(Id)) return;
	if (G->F(TEXT("stateInfo")) == 16 && Ds::MapName(GetWorld()) == TEXT("Nexus")) return;
	int32 K = 0; float At = 0; if (!DsUseMove(G->Anim, K, At) || !HasClip(K) || DsOnline::Asks(this, Id)) return;
	DsUseMany = DsMenuGood ? FMath::Max(1, DsMenuUse::Count) : 1; DsMenuUse::Count = 1;
	LastItem = Id; Do(K, 0.1f); Announce(12); Using = Id; UseAt = At; if (G->Anim == 4) DsLast.Scope = 1;
}

void ADsPlayer::Act(EDsWant W, const FVector& Dir)
{
	switch (W)
	{
	case EDsWant::Roll:
	{
		if (Stam <= 0 || !GetCharacterMovement()->IsMovingOnGround()) return; const float L = Ds::Burden() / FMath::Max(1.f, Ds::MaxBurden()); const bool bHeavy = L > 0.5f;
		if (Dir.IsNearlyZero()) { Do(bHeavy && HasClip(690) ? 690 : 680, 0.06f); Spend(13); break; }
		int32 K = L > 1 && HasClip(730) ? 730 : bHeavy ? 720 : 700;
		if (Lock.IsValid()) { const float F = GetActorForwardVector() | Dir, R = GetActorRightVector() | Dir; K += FMath::Abs(F) >= FMath::Abs(R) ? (F > 0 ? 0 : 1) : (R < 0 ? 2 : 3); } else SetActorRotation(FRotator(0, Dir.Rotation().Yaw, 0));
		Do(K, 0.06f); Spend(bHeavy ? 30 : 22); break;
	}
	case EDsWant::Light: Attack(false); break;
	case EDsWant::Heavy: Attack(true); break;
	case EDsWant::LeftUse:
	{
		const FDsWep* L = Left(); if (Stam <= 0) return; if (bTwo) { Attack(true); break; } if (L && (L->bMagic || L->bMiracle)) { CastWith(true); break; } const int32 F = L ? L->Mot : 48;
		if (L && L->bParry && HasClip(485100)) { Do(485100, 0.05f); Spend(15); } else if (HasClip(F * 10000 + 5100)) { Do(F * 10000 + 5100, 0.05f); Spend(15); } else if (HasClip(F * 10000 + 5000)) { Do(F * 10000 + 5000, 0.08f); Spend(20); } else if (HasClip(485100)) { Do(485100, 0.05f); Spend(15); } break;
	}
	case EDsWant::Item: UseItem(); break;
	case EDsWant::Two:
		if (Handling() || !Right()) break;
		if (bTwo) { const int32 P = Place(Left()); HandQ.Add({ P == 1 ? 40 : P == 2 ? 41 : 42, 2 }); } else { HandQ.Add({ 80 + Place(Left()), 1 }); HandQ.Add({ 30, 0 }); } break;
	default: break;
	}
}

void ADsPlayer::Locomote(const FVector& Dir, float Size, bool bRun, float Dt)
{
	UCharacterMovementComponent* M = GetCharacterMovement(); const float L = Ds::Burden() / FMath::Max(1.f, Ds::MaxBurden()); const bool bHeavy = L >= 1;
	if (Size <= 0) { const bool bG = bGuard && HasClip(1); Play(bG && bTwo ? 1 : 0, 0.18f, true); M->MaxWalkSpeed = 0; return; }
	int32 K; float Spd; const bool bStrafe = (Lock.IsValid() || Aims()) && !bSprint; FVector Face = Dir;
	if (bSprint) K = bHeavy && HasClip(740) ? 740 : 510;
	else
	{
		int32 S = 0; if (bStrafe) { const FVector To = Lock.IsValid() ? (Lock->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() : GetControlRotation().Vector().GetSafeNormal2D(); Face = To; const float F = To | Dir, R = FVector(-To.Y, To.X, 0) | Dir; S = FMath::Abs(F) >= FMath::Abs(R) * 0.9f ? (F > 0 ? 0 : 1) : (R < 0 ? 2 : 3); }
		const bool bSlow = bHeavy || DsMagic::Has(this, 30); K = (bRun ? (bSlow && HasClip(710) ? 710 : 500) : bSlow && HasClip(300) ? 300 : 200) + S;
	}
	Spd = FMath::Max(60.f, Pace(K)); if (bGuard && bRun) Spd *= 0.85f; M->MaxWalkSpeed = Spd; const float V = GetVelocity().Size2D(); Play(K, 0.2f, true, FMath::Clamp(V / FMath::Max(1.f, Pace(K)), 0.5f, 1.25f));
	AddMovementInput(Dir, 1); FaceTo(GetActorLocation() + Face * 200, Dt, bSprint ? 500 : 720);
}

static void DsSlow(float Dt)
{
	static float Avg = 0.02f; static TArray<float> All; static float Wait = 0; const float Ms = FApp::GetDeltaTime() * 1000, G = FPlatformTime::ToMilliseconds(GGameThreadTime), R = FPlatformTime::ToMilliseconds(GRenderThreadTime), H = FPlatformTime::ToMilliseconds(GRHIThreadTime), U = FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
	if (Ms > Avg * 1.6f && Ms > 22) UE_LOG(LogTemp, Display, TEXT("Ds: SLOW %.0f ms (usual %.0f), game %.1f draw %.1f rhi %.1f gpu %.1f, begun:%s"), Ms, Avg, G, R, H, U, *ADsFighter::Begun);
	Avg += (Ms - Avg) * 0.03f; ADsFighter::Begun.Reset(); All.Add(Ms);
	if ((Wait += Ms) > 10000) { All.Sort(); const int32 N = All.Num(); UE_LOG(LogTemp, Display, TEXT("Ds: FRAMES half under %.1f ms, 1 in 20 over %.1f, 1 in 100 over %.1f, worst %.1f; now game %.1f draw %.1f rhi %.1f gpu %.1f"), All[N / 2], All[N * 95 / 100], All[N * 99 / 100], All.Last(), G, R, H, U); All.Reset(); Wait = 0; }
}

static bool StepTold() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("StepLog")); return b; }
void ADsPlayer::StepOver(const FVector& Dir, float Size, float Dt)
{
	UCharacterMovementComponent* M = GetCharacterMovement();
	if (OverT >= 0)
	{
		OverT += Dt; const float U = FMath::Clamp(OverT / OverLen, 0.f, 1.f); SetActorLocation(FMath::Lerp(OverA, OverB, U), false, nullptr, ETeleportType::TeleportPhysics);
		if (U >= 1 || bDead) { OverT = -1; M->SetMovementMode(MOVE_Walking); M->Velocity = (OverB - OverA).GetSafeNormal2D() * M->MaxWalkSpeed; } return;
	}
	const bool bHangs = M->IsFalling() && FVector::DistSquared(GetActorLocation(), WasAt) < 1; WasAt = GetActorLocation();
	Caught = Size > 0.3f && !Dir.IsNearlyZero() && !Busy() && !bDead && (bHangs || (M->IsMovingOnGround() && GetVelocity().Size2D() < 30)) ? Caught + Dt : 0; if (StepTold() && Size > 0.3f && GetVelocity().Size2D() < 60) UE_LOG(LogTemp, Display, TEXT("Ds: STEP caught %.2f speed %.0f busy %d ground %d"), Caught, GetVelocity().Size2D(), (int32)Busy(), (int32)M->IsMovingOnGround()); if (Caught < 0.12f) return; Caught = 0;
	const UCapsuleComponent* C = GetCapsuleComponent(); FCollisionQueryParams Q(NAME_None, false, this); FCollisionResponseParams R; C->InitSweepCollisionParams(Q, R); Q.AddIgnoredActor(this);
	const FCollisionShape Sh = FCollisionShape::MakeCapsule(C->GetScaledCapsuleRadius() - 1, C->GetScaledCapsuleHalfHeight() - 1); const FVector L = GetActorLocation(), Up(0, 0, 26), D = Dir.GetSafeNormal2D(); FHitResult H;
	if (GetWorld()->SweepSingleByChannel(H, L + FVector(0, 0, 2), L + Up, FQuat::Identity, ECC_Pawn, Sh, Q, R)) { if (StepTold()) UE_LOG(LogTemp, Display, TEXT("Ds: STEP closed above after %.0f at %s"), H.Distance, *H.ImpactPoint.ToCompactString()); return; }
	for (const double F : { 44.0, 56.0, 70.0 })
	{
		if (GetWorld()->SweepSingleByChannel(H, L + Up, L + Up + D * F, FQuat::Identity, ECC_Pawn, Sh, Q, R)) { if (StepTold()) UE_LOG(LogTemp, Display, TEXT("Ds: STEP closed ahead %.0f after %.0f at %s normal %s"), F, H.Distance, *H.ImpactPoint.ToCompactString(), *H.ImpactNormal.ToCompactString()); return; }
		if (!GetWorld()->SweepSingleByChannel(H, L + Up + D * F, L + D * F - Up, FQuat::Identity, ECC_Pawn, Sh, Q, R) || H.bStartPenetrating || !M->IsWalkable(H)) { if (StepTold()) UE_LOG(LogTemp, Display, TEXT("Ds: STEP no floor %.0f: hit %d inside %d at %s normal %s"), F, (int32)H.bBlockingHit, (int32)H.bStartPenetrating, *H.ImpactPoint.ToCompactString(), *H.ImpactNormal.ToCompactString()); continue; }
		const FVector To = H.Location + FVector(0, 0, 2); if (GetWorld()->OverlapBlockingTestByChannel(To, FQuat::Identity, ECC_Pawn, Sh, Q, R)) { if (StepTold()) UE_LOG(LogTemp, Display, TEXT("Ds: STEP no room %.0f at %s"), F, *To.ToCompactString()); continue; }
		OverA = L; OverB = To; OverT = 0; OverLen = F / FMath::Max(150.f, M->MaxWalkSpeed); M->SetMovementMode(MOVE_None);
		UE_LOG(LogTemp, Display, TEXT("Ds: stepped over an edge at %s towards %s"), *L.ToCompactString(), *To.ToCompactString()); return;
	}
}

void ADsPlayer::Tick(float Dt)
{
	DsSlow(Dt);
	{ static float Wait = 0; static int32 Frames = 0; ++Frames; if ((Wait += Dt) > 10) { const float Fps = Frames / Wait; Frames = 0; Wait = 0; const IRenderAssetStreamingManager& R = IStreamingManager::Get().GetRenderAssetStreamingManager(); UE_LOG(LogTemp, Display, TEXT("Ds: textures need %lld MB, limit %lld MB, over by %lld MB, %.1f fps"), R.GetRequiredPoolSize() >> 20, R.GetPoolSize() >> 20, R.GetMemoryOverBudget() >> 20, Fps); } }
	Super::Tick(Dt); DsCrystal::Step(this, Dt);

	if (const UDsBoom* Arm = ::Cast<UDsBoom>(Boom)) { const APlayerController* Pc = ::Cast<APlayerController>(GetController()); const float Near = Pc && Pc->GetViewTarget() == this && !bMenu && Show <= 0 && !bComing ? (float)Arm->Near() : 9.f; Glass(Near >= 1 ? 1.f : FMath::Clamp(Near, 0.3f, 0.5f)); }
	NoteFor = FMath::Max(0.f, NoteFor - Dt); Hit = FMath::Max(0.f, Hit - Dt); Boost = FMath::Max(0.f, Boost - Dt); for (int32 i = Finds.Num() - 1; i >= 0; --i) if ((Finds[i].For -= Dt) <= 0) Finds.RemoveAt(i);
	APlayerController* PC = GetWorld()->GetFirstPlayerController(); if (!PC || PC->GetPawn() != this) return;
	if (bComing)
	{
		ADsMode::GoBack(this, false);

		if (ADsFilm::Before) { const int32 Id = ADsFilm::Before; ADsFilm::Before = 0; First = GetWorld()->SpawnActor<ADsFilm>(); if (First->Begin(Id) <= 0) { First->Destroy(); First = nullptr; } }
		if (DsFogPage::Shaders(PC)) return; DsFogPage::Step(); if (DsFogPage::Left() > (First || ADsFilm::Running > 0 ? 0.f : 0.999f)) return;
		if (First) { if (IsValid(First) && !First->Over()) return; First = nullptr; Arrive(); return; }
		if (ADsFilm::Running > 0) return;
		ADsMode::GoBack(this, true); bComing = false; DsKeepPlace(this, 1e3f); Ds::Store();   SetActorHiddenInGame(false); if (HasClip(6100)) Do(6100, 0); if (ADsLook* Lk = ADsLook::Get(GetWorld())) Lk->Cut(); { FString Fx; if (FParse::Value(FCommandLine::Get(), TEXT("FxArrive="), Fx)) DsFxRun::Live(Fx + TEXT(" world")); }   UE_LOG(LogTemp, Display, TEXT("Ds: the fog lifts, the player comes in"));
	}
	else if (DsFogPage::Left() > 0) DsFogPage::Step();
	Here += Dt; if (DeadFor > 0) { DeadFor += Dt; return; } DsKeepPlace(this, Dt);
	static const FGamepadKeyNames Pad; auto Down = [PC](const FKey& K) { return PC->IsInputKeyDown(K); }; auto Hits = [PC](const FKey& K) { return PC->WasInputKeyJustPressed(K); }; auto Has = [PC](DsBind::EAct A) { return DsBind::Down(PC, A); }; auto Does = [PC](DsBind::EAct A) { return DsBind::Hit(PC, A); }; using EKey = DsBind::EAct; auto Dead = [](float V) { return FMath::Abs(V) < 0.2f ? 0.f : V; };
	UCharacterMovementComponent* M = GetCharacterMovement(); const bool bFree = !bMenu && !bHeld;
	const int32 MenuAsk = DsMenuUse::Want; DsMenuUse::Want = 0;

	float MX = 0, MY = 0; if (bFree) PC->GetInputMouseDelta(MX, MY); const float Sd = DsStatue::Side();   MX *= Sd; const float PX = bFree ? Sd * Dead(PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX)) : 0, PY = bFree ? -Dead(PC->GetInputAnalogKeyState(EKeys::Gamepad_RightY)) : 0;

	const FRotator Look = PC->GetControlRotation(); DsLock::Step(this, PX, PY, MX, Dt); if (UDsBoom* Arm = ::Cast<UDsBoom>(Boom)) { const float Sp = DsOpt::Sens / 10.f * 1.6f, Up = DsOpt::bInvert ? -1.f : 1.f; Arm->Turn(MX * Sp, MY * Sp * Up); Arm->Push(PX, PY * Up); }

	FVector2D In = FVector2D::ZeroVector; if (bFree) { In = FVector2D(Dead(PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY)), Dead(PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX)) * Sd); In.X += (Has(EKey::Forward) ? 1 : 0) - (Has(EKey::Back) ? 1 : 0) + DsTest::TestX; In.Y += ((Has(EKey::Right) ? 1 : 0) - (Has(EKey::Left) ? 1 : 0)) * Sd + DsTest::TestY; }
	const bool bNumb = Numb(); if (bNumb) In = FVector2D::ZeroVector;
	const float Size = FMath::Min(1.f, In.Size()); DsLock::Walks(Size > 0, GetWorld()->GetTimeSeconds()); const FRotationMatrix Yaw(FRotator(0, Look.Yaw, 0)); const FVector Dir = Size > 0 ? (Yaw.GetUnitAxis(EAxis::X) * In.X + Yaw.GetUnitAxis(EAxis::Y) * In.Y).GetSafeNormal() : FVector::ZeroVector;
	Wish = Dir * Size; if (Size < 0.35f) bTilt = false; else if (!bTilt && Size > 0.6f) { bTilt = true; Tilted = 0; } Tilted += Dt;
	const bool bSlow = Has(EKey::Walk), bRun = Size >= 0.6f && !bSlow; { static bool bWas = false; if (bSlow != bWas) { bWas = bSlow; UE_LOG(LogTemp, Display, TEXT("Ds: walk key %s"), bSlow ? TEXT("down") : TEXT("up")); } }

	static bool bEaten = false; const bool bRollKey = Has(EKey::Roll) || Down(EKeys::Gamepad_FaceButton_Right); if (!bFree) { bEaten = true; bButton = false; HeldFor = 0; } else if (!bRollKey) bEaten = false;
	if (bFree && !bNumb)
	{
		const bool bB = (bRollKey && !bEaten) || DsTest::bTestRoll;
		if (bB) { HeldFor += Dt; if (HeldFor > 0.25f && Size > 0 && Stam > (bSprint ? 0 : 12)) bSprint = true; }
		if (!bB && bButton && HeldFor <= 0.25f) { Want = EDsWant::Roll; WantFor = 0.35f; }
		if (!bB) { HeldFor = 0; bSprint = false; } if (Size <= 0 || Stam <= 0 || Busy()) bSprint = false; bButton = bB;
		auto Ask = [this](EDsWant W) { Want = W; WantFor = 0.4f; };
		if (Does(EKey::Light) || Hits(EKeys::Gamepad_RightShoulder) || DsTest::bTestLight) Ask(EDsWant::Light);
		if (Does(EKey::Heavy) || Hits(EKeys::Gamepad_RightTrigger) || DsTest::bTestHeavy) Ask(EDsWant::Heavy);
		if (Does(EKey::LeftUse) || Hits(EKeys::Gamepad_LeftTrigger)) Ask(EDsWant::LeftUse);
		if (Does(EKey::Item) || Hits(EKeys::Gamepad_FaceButton_Left) || DsTest::bTestItem) Ask(EDsWant::Item);
		if (Does(EKey::Two) || Hits(EKeys::Gamepad_FaceButton_Top)) Ask(EDsWant::Two);
		if (Does(EKey::Lock) || Hits(EKeys::Gamepad_RightThumbstick)) { if (!DsLock::Button(this)) if (UDsBoom* Arm = ::Cast<UDsBoom>(Boom)) Arm->Behind(); }
		if (!Busy()) { if (Does(EKey::NextLeft) || Hits(EKeys::Gamepad_DPad_Left)) Cycle(1); if (Does(EKey::NextRight) || Hits(EKeys::Gamepad_DPad_Right)) Cycle(0); }
		if (!DsScope::Up()) { if (Does(EKey::NextItem) || Hits(EKeys::Gamepad_DPad_Down)) Cycle(2); if (Does(EKey::NextSpell) || Hits(EKeys::Gamepad_DPad_Up)) Cycle(3); }
		const FDsWep* G = bTwo ? Right() : Left(); bGuard = (Has(EKey::Guard) || Down(EKeys::Gamepad_LeftShoulder) || DsTest::bTestGuard) && G && G->bGuard && Stam > 0 && (!Busy() || Cur == 150 || Cur == 151) && !bSprint;
	}
	else { bGuard = false; bSprint = false; Want = EDsWant::None; }
	DsTest::bTestRoll = DsTest::bTestRoll && HeldFor < 0.1f; DsTest::bTestLight = DsTest::bTestHeavy = DsTest::bTestItem = false;

	if (Rung) { OnLadder(Dt); return; } if (bVault) { OnVault(Dt); return; }
	if (bSprint && Size > 0 && !Busy() && !M->IsFalling() && TryVault(Dir)) return;

	if (M->IsMovingOnGround()) Stood = GetActorLocation(); KeepSafe(Dt);
	if (M->IsFalling())
	{
		if (!bAir) { bAir = true; Drop = GetActorLocation().Z; FallAt = GetActorLocation(); } Drop = FMath::Max(Drop, (float)GetActorLocation().Z);

		const bool bThrown = Busy() && Cur >= 2004 && Cur < 2060; const int32 Back = SideOf(LastFrom) == 3 ? 1520 : 1510;
		if (Cur == 1550 && !Busy()) { if (Ended()) Play(1500, 0.05f, true); }
		else if (Cur != 1500 && Cur != 1510 && Cur != 1520 && (!Busy() || (bThrown && HasClip(Back))))
		{
			FFindFloorResult Under; M->ComputeFloorDist(GetActorLocation(), 30, 30, Under, GetCapsuleComponent()->GetScaledCapsuleRadius());
			if (!Under.IsWalkableFloor()) { if (bThrown) Play(Back, 0.05f, true); else Play(HasClip(1550) ? 1550 : 1500, 0.05f, !HasClip(1550)); }
		}

		const FVector To = GetActorLocation(); const int32 Fell = DsFall::Cross(this, FallAt, To); FallAt = To; if ((Fell & 1) && !bLeft) { bLeft = true; UE_LOG(LogTemp, Display, TEXT("Ds: fell %.0f cm, the camera stays behind at %s"), Drop - To.Z, *To.ToCompactString()); }
		if ((Fell & 2) || (Drop - To.Z > 3000 && !DsFall::Below(this, To))) { UE_LOG(LogTemp, Display, TEXT("Ds: fell to death, %.0f cm, %s"), Drop - To.Z, (Fell & 2) ? TEXT("through the original's plane") : TEXT("no plane below")); bLeft = true; Hp = 0; DieAs = 6042; Die(nullptr); DieAs = 0; return; }
	}
	else if (bAir)
	{

		bAir = false; bLeft = false; const float H = (Drop - GetActorLocation().Z) / 100; if (H >= 3) { bBelow = true; BelowFor = 0; Below = GetActorLocation(); } const bool bBack = Cur == 1510, bFace = Cur == 1520; const int32 Clip = bBack ? 1770 : bFace ? 1780 : H >= 10 ? 1760 : H >= 5 ? 1755 : H >= 2 ? 1750 : 0;
		if (H >= 5)
		{
			const bool bCat = Ds::Save.Ring[0] == 118 || Ds::Save.Ring[1] == 118; const float Cost = FMath::TruncToFloat(FallCost(H, Ds::Burden() > Ds::MaxBurden() ? 0 : Ds::Save.Stat[DsDex]) * HpMax) * (bCat ? 0 : 1); Hp -= Cost; if (Cost > 0) LastHurt = GetWorld()->GetTimeSeconds();
			UE_LOG(LogTemp, Display, TEXT("Ds: a fall of %.2f m takes %.0f of %.0f, %.0f left, clip %d"), H, Cost, HpMax, FMath::Max(0.f, Hp), Clip);
			if (H >= 15 || Hp <= 0) { Hp = 0; DieAs = Busy() ? 0 : bBack ? 6041 : bFace ? 6042 : 6040; Die(nullptr); DieAs = 0; if (bDead) return; }
		}
		if (Clip && !Busy()) Do(HasClip(Clip) ? Clip : 1750, 0.05f);
	}

	DsMagic::Step(this, Dt); const float T = Now();
	if (UseAt >= 0 && T >= UseAt && Using)
	{
		const int32 Id = Using; Using = 0; UseAt = -1;
		if (const FDsGood* G = Ds::Good.Find(Id))
		{

			int32& N = Ds::Save.Goods.FindOrAdd(Id); const int32 Nu = G->bUse && G->F(TEXT("soul")) > 0 ? FMath::Clamp(DsUseMany, 1, FMath::Max(1, N)) : 1; DsUseMany = 1; if (G->bUse) N -= Nu; DsOnline::Used(this, Id);
			const float H = -G->F(TEXT("changeHpPoint")), HR = -G->F(TEXT("changeHpRate")), MP = -G->F(TEXT("changeMpPoint")), So = G->F(TEXT("soul")), Sec = G->F(TEXT("effectEndurance")), Every = G->F(TEXT("motionInterval")); const int32 State = (int32)G->F(TEXT("stateInfo"));
			DsGive::Goods(this, Id); if (const TCHAR* Q = DsGoodCue(Id, *G)) DsSound::Cue(this, Q, GetActorLocation(), GetRootComponent());
			if (Every > 0 && Sec > 0)
			{ DsLast.OverLeft = Sec; DsLast.OverEvery = Every; DsLast.OverNext = 0; DsLast.OverHp = FMath::Max(0.f, H); DsLast.OverMp = FMath::Max(0.f, MP); DsLast.OverStam = G->F(TEXT("staminaRecoverChangeSpeed")); }
			else
			{

				if (H > 0) { HealLeft = H; HealRate = H / 0.6f; } if (HR > 0) { HealLeft = HpMax * HR / 100; HealRate = HealLeft / 0.6f; } if (MP > 0) Mp = FMath::Min(Ds::MaxMp(), Mp + MP);
			}
			if (So > 0) { Ds::Save.Souls += So * Nu; if (Nu > 1) UE_LOG(LogTemp, Display, TEXT("Ds: %d of good %d used at once, %d souls"), Nu, Id, int32(So) * Nu); }
			switch (State)
			{
			case 10: DsMagic::Cure(this, false); break;
			case 11: DsMagic::Cure(this, true, false); break;
			case 13: DsMagic::Cure(this, true); break;
			case 16: if (G->F(TEXT("clearSoul")) != 0) Ds::Save.Souls = 0; DsLast.Home = FMath::Max(0.f, CurLen() - Now()); break;
			case 17: if (Ds::Save.bSoulForm) { Ds::Save.bSoulForm = false; HpMax = Ds::MaxHp(); Hp = HpMax; Dress(); Shout(TEXT("bodyrestored")); } break;
			case 62: case 63: case 64:
				DsMagic::Give(this, (int32)G->F(TEXT("goods.spEffectId")), this); break;
			default: break;
			}

			if (const int32* S = Ds::GoodShot.Find(G->Ref)) ADsShot::Loose(this, *S, GetMesh()->GetBoneLocation(TEXT("r_weapon")), Lock.IsValid() ? Lock->Chest() : Chest() + GetActorForwardVector() * 1100, FVector::ZeroVector);
			if (N <= 0) { Ds::Save.Goods.Remove(Id); Ds::Save.Belt.Remove(Id); Ds::Save.At = 0; } Ds::Store();
		}
	}
	if (StabAt >= 0 && T >= StabAt)
	{
		StabAt = -1;
		if (ADsFighter* V = Victim.Get())
		{
			FDsBlow B = BlowFor(0); B.Phys *= 3; B.Mag *= 3; B.Fire *= 3; B.bCritical = true; B.Lvl = 0; B.Push = 0; const int32 Back = V->Cur, Bn = Back % 10000, Bf = Back - Bn; const float At = V->Now(); V->Take(B, this, V->Chest());
			if (V->bDead)
			{
				const bool bR = Bn == 2021 || Bn == 2421; int32 K = 0; float Mark = -1;
				for (int32 X : { Bf + (Bn == 2021 ? 2206 : Bn == 2020 ? 2201 : Bn == 2421 ? 2606 : 2601), Bf + (Bn == 2021 ? 6011 : Bn == 2020 ? 6010 : 0) }) if (Bf > 0 && !K && V->HasClip(X)) K = X;
				if (!K) K = bR ? (bTwo && V->HasClip(2606) ? 2606 : V->HasClip(2206) ? 2206 : 6011) : (bTwo && V->HasClip(2601) ? 2601 : V->HasClip(2201) ? 2201 : 6010);
				V->Play(K, 0.1f, false, 1, At); V->MarkDeath(); Mark = V->DeadMark; if (const FDsPair* P = Ds::PairOf(V->Chr, K)) if (P->Limp >= 0) Mark = P->Limp; V->LimpAt = Mark > At ? Mark : FMath::Max(At + 0.5f, V->CurLen() * 0.9f); V->DeadMark = FMath::Max(0.f, V->DeadMark - V->Now());
			}
		}
	}
	if (MpLeft > 0) { const float A = FMath::Min(MpLeft, MpRate * Dt); MpLeft -= A; Mp = FMath::Min(Ds::MaxMp(), Mp + A); } Quick = 0;
	if (DsLast.OverLeft > 0) { DsLast.OverLeft -= Dt; if ((DsLast.OverNext -= Dt) <= 0) { DsLast.OverNext += DsLast.OverEvery; Hp = FMath::Min(HpMax, Hp + DsLast.OverHp * DsMagic::Heal(this)); Mp = FMath::Min(Ds::MaxMp(), Mp + DsLast.OverMp); } if (DsLast.OverLeft <= 0) DsLast.OverStam = 0; }
	if (Boost <= 0) DsLast.CoatState = 0;
	if (DsLast.Home >= 0 && (DsLast.Home -= Dt) < 0) { DsLast.Home = -1; if (Ds::MapName(GetWorld()) != TEXT("Nexus")) { ADsEvents::Settle(GetWorld()); DsAgain::Rested(this); Ds::Store(); ADsMode::ArriveAt = NAME_None; UGameplayStatics::OpenLevel(this, TEXT("Nexus"), true, TEXT("?Game=/Script/NexusUE.DsMode")); return; } }
	if (HealLeft > 0) { const float A = FMath::Min(HealLeft, HealRate * Dt); HealLeft -= A; Hp = FMath::Min(HpMax, Hp + A * DsMagic::Heal(this)); }

	if (DsLast.Scope == 1) { if (Cur != 7560) DsLast.Scope = 0; else if ((!Busy() || Now() >= CurLen() - 0.05f) && HasClip(7561)) { Play(7561, 0.1f, true); bBusy = true; DsLast.Scope = 2; } }
	else if (DsLast.Scope == 2) { if (Cur != 7561 || bDead) DsLast.Scope = 0; else if (Want != EDsWant::None) { Want = EDsWant::None; DsLast.Scope = 0; if (HasClip(7562)) Do(7562, 0.1f); } }
	DsScope::Hold(DsLast.Scope == 2); if (Camera) Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, DsBoomView::Fov + DsOpt::Fov, Dt, 8));

	WantFor -= Dt; if (WantFor <= 0) Want = EDsWant::None;
	bool bCan = !Busy() && !M->IsFalling(); if (Busy() && Mv && Want != EDsWant::None) bCan = Want == EDsWant::Roll ? FDsMove::After(Mv->Roll, T) : FDsMove::After(Mv->Next, T) || FDsMove::After(Mv->Move, T) || (Cur / 10000 == Family() && FDsMove::After(Mv->Roll, T));
	if (bCan && Want != EDsWant::None) { const EDsWant W = Want; if (W != EDsWant::Two) HandRush(); Want = EDsWant::None; Act(W, Dir); }
	if (MenuAsk && !Busy() && !M->IsFalling()) { HandRush(); DsMenuGood = MenuAsk; UseItem(); DsMenuGood = 0; }
	const bool bSwing = Cur == 640 || Cur == 610; const double Along = Size > 0 ? GetActorForwardVector() | Dir : 1; Turned = FMath::Max(0.f, Turned - Dt);
	if (Busy() && Size > 0 && Mv && FDsMove::After(Mv->Move, T) && !(bSwing && Along < 0.7)) bBusy = false;

	if (!Busy() && !M->IsFalling() && !bGuard && !Lock.IsValid() && Turned <= 0)
	{
		const bool bRan = Cur == 500 || Cur == 710, bDashed = Cur == 510 || Cur == 740; const int32 K = Size > 0 && Along < -0.5 ? (bDashed ? 610 : bRan ? 640 : 0) : Size <= 0 && bDashed ? 511 : 0;
		if (K && HasClip(K)) { Do(K, 0.05f); Turned = 0.5f; }
	}
	if (Busy() && Mv && Lock.IsValid() && Mv->Hold.X > T && Cur >= 200000) FaceTo(Lock->GetActorLocation(), Dt, 360);
	StepOver(Dir, Size, Dt);
	if (!Busy() && !M->IsFalling()) Locomote(Dir, Size, bRun && !Aims()  , Dt); else if (M->IsFalling() && !Busy() && Size > 0) { M->MaxWalkSpeed = 250; AddMovementInput(Dir, 0.4f); }

	Hands(Dt); Bow(Dt, !bFree || Down(EKeys::LeftMouseButton) || Down(EKeys::Gamepad_RightShoulder) || Down(EKeys::Gamepad_RightTrigger));
	if (bGuard && !BowSt && !Hand.Clip && Set) if (const TObjectPtr<UAnimSequence>* G = Set->Find(Held(1))) if (Upper.Seq != G->Get()) { Upper = FDsLayer(); Upper.Seq = G->Get(); Upper.bLoop = true; }
	if (bLoosed && ((Cur != 444000 && Cur != 463000 && Cur != 464000) || !Busy() || Now() >= 0.25f)) { if (Cur == 444000 || Cur == 463000 || Cur == 464000) UpperW = 0; bLoosed = false; }
	if (!bLoosed) UpperW = FMath::FInterpTo(UpperW, (bGuard || Hand.Clip || BowSt) && !Busy() ? 1.f : 0.f, Dt, 12);
	if (bSprint) Spend(13 * Dt); Rest = FMath::Max(0.f, Rest - Dt);

	if (Busy() && ((Mv && (Mv->Hits.Num() || Mv->Shots.Num())) || Cur % 10000 == 3200 || Cur % 10000 == 4200)) Rest = FMath::Max(Rest, 0.3f);
	if (Rest <= 0) Stam += FMath::Max(0.f, (bGuard ? 18 : 48) + DsMagic::Stamina(this) + (DsLast.OverLeft > 0 ? DsLast.OverStam : 0.f)) * Dt * ((Ds::Save.Ring[0] == 104 || Ds::Save.Ring[1] == 104) ? 1.25f : 1.f); Stam = FMath::Clamp(Stam, -50.f  , StamMax);
	if (Ds::Save.Ring[0] == 106 || Ds::Save.Ring[1] == 106) Hp = FMath::Min(HpMax, Hp + Dt);
	if (Ds::Save.bStarted) { Ds::Save.Hp = Hp; Ds::Save.Mp = Mp; }
}

void ADsPlayer::Climb(const FTransform& Lo, const FTransform& Hi, bool bDown)
{
	if (Rung || !HasClip(7011)) return; const float H = GetCapsuleComponent()->GetScaledCapsuleHalfHeight(); LadLo = Lo.GetLocation(); LadHi = Hi.GetLocation(); LadYaw = Lo.Rotator().Yaw; Rung = 1; Foot = 0; bLift = true; bAir = false; Lock = nullptr;
	GetCharacterMovement()->StopMovementImmediately(); GetCharacterMovement()->SetMovementMode(MOVE_Flying); GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	const FVector Feet = bDown ? LadHi : LadLo; SetActorLocationAndRotation(Feet + FVector(0, 0, H), FRotator(0, bDown ? Hi.Rotator().Yaw : LadYaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
	Play(bDown ? 7020 : 7010, 0.1f); bBusy = true; UE_LOG(LogTemp, Display, TEXT("Ds: ladder %s, %.1f m"), bDown ? TEXT("down") : TEXT("up"), (LadHi.Z - LadLo.Z) / 100);
}

bool ADsPlayer::TryVault(const FVector& Dir)
{
	struct FRail { FString Map; FVector2D A, B, N; double Lo, Hi; }; static TArray<FRail> All; static bool b = false;
	if (!b) { b = true; TArray<FString> L; FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/vault.txt"))); for (const FString& S : L) { TArray<FString> W; S.ParseIntoArray(W, TEXT(" ")); if (W.Num() < 9) continue; auto F = [&](int32 I) { return FCString::Atod(*W[I]); }; All.Add({ W[0], FVector2D(F(1), F(2)), FVector2D(F(3), F(4)), FVector2D(F(7), F(8)), F(5), F(6) }); } }
	const float H = GetCapsuleComponent()->GetScaledCapsuleHalfHeight(); const FVector L = GetActorLocation(); const double Feet = L.Z - H; const FVector2D P(L), D = FVector2D(Dir).GetSafeNormal(); if (!HasClip(7050) || !HasClip(7051)) return false; static FString Map; static const UWorld* Of = nullptr; if (Of != GetWorld()) { Of = GetWorld(); Map = Ds::MapName(Of); }
	for (const FRail& R : All)
	{
		if (R.Map != Map || Feet < R.Lo - 60 || Feet > R.Hi - 25) continue; FVector2D N = R.N; double Off = (P - R.A) | N; if (Off < 0) continue;
		if (Off > 85 || (D | N) > -0.6) continue; const FVector2D E = R.B - R.A; const double Len = E.Size(), U = ((P - R.A) | E) / Len; if (U < 5 || U > Len - 5) continue;

		const FVector2D At = P - N * Off; FHitResult X; FCollisionQueryParams Q(NAME_None, false, this); const FVector Past(At - N * 50, R.Hi + 60); const bool bUp = GetWorld()->LineTraceSingleByChannel(X, Past, Past - FVector(0, 0, 110), ECC_Pawn, Q) && X.ImpactNormal.Z > 0.6;
		const double Top = bUp ? X.ImpactPoint.Z : R.Hi; bVault = true; bLift = true; bAir = false; Lock = nullptr; Rest = 0; GetCharacterMovement()->StopMovementImmediately(); GetCharacterMovement()->SetMovementMode(MOVE_Flying); GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		SetActorLocationAndRotation(FVector(At + N * (bUp ? 45 : 60), L.Z), FRotator(0, FMath::RadiansToDegrees(FMath::Atan2(-N.Y, -N.X)), 0), false, nullptr, ETeleportType::TeleportPhysics);
		VaultFix = bUp ? Top - Feet - 95 : 0; VaultTo = FVector(At - N * (bUp ? 45 : 110), bUp ? Top : Feet); Play(bUp ? 7050 : 7051, 0.08f); bBusy = true; UE_LOG(LogTemp, Display, TEXT("Ds: vault %s, %.0f cm"), bUp ? TEXT("up") : TEXT("over"), Top - Feet); return true;
	}
	return false;
}

void ADsPlayer::OnVault(float Dt)
{
	GetCharacterMovement()->Velocity = FVector::ZeroVector; const float A = FMath::Clamp((Now() - 0.25f) / 0.25f, 0.f, 1.f), B = FMath::Clamp((Now() - Dt - 0.25f) / 0.25f, 0.f, 1.f); if (VaultFix != 0) AddActorWorldOffset(FVector(0, 0, VaultFix * (A - B))); if (!Ended()) return;
	bVault = false; bLift = false; bBusy = false; GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics); SetActorLocation(VaultTo + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 4), false, nullptr, ETeleportType::TeleportPhysics); GetCharacterMovement()->SetMovementMode(MOVE_Falling); Drop = GetActorLocation().Z; bAir = false;
}

void ADsPlayer::OnLadder(float Dt)
{
	const float H = GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), Z = GetActorLocation().Z - H; GetCharacterMovement()->Velocity = FVector::ZeroVector;
	auto Off = [&](const FVector& At) { Rung = 0; bLift = false; bBusy = false; bHeld = false; GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics); SetActorLocation(At + FVector(0, 0, H + 3), false, nullptr, ETeleportType::TeleportPhysics); GetCharacterMovement()->SetMovementMode(MOVE_Falling); Drop = GetActorLocation().Z; bAir = false; UE_LOG(LogTemp, Display, TEXT("Ds: off the ladder")); };
	if (!Ended()) return; if (Cur == 7013) { Off(LadHi); return; } if (Cur == 7023) { Off(LadLo); return; }
	APlayerController* PC = GetWorld()->GetFirstPlayerController(); float Way = DsTest::TestX; if (PC && !bMenu) { const float S = PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY); if (FMath::Abs(S) > 0.3f) Way += S; Way += (DsBind::Down(PC, DsBind::EAct::Forward) ? 1 : 0) - (DsBind::Down(PC, DsBind::EAct::Back) ? 1 : 0); }
	SetActorRotation(FRotator(0, LadYaw, 0));
	auto Step = [this](int32 K) { Play(K, 0.08f); bBusy = true; };
	if (Way > 0.3f) { if (Z + 150 >= LadHi.Z - 8) { Step(7013); return; } Step(Foot ? 7012 : 7011); Foot ^= 1; }
	else if (Way < -0.3f) { if (Z - 50 <= LadLo.Z + 8) { Step(7023); return; } Step(Foot ? 7022 : 7021); Foot ^= 1; }
}
