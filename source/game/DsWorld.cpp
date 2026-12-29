#include "DsWorld.h"
#include "DsBind.h"
#include "DsGuest.h"
#include "DsOnline.h"
#include "PhysicsEngine/BodySetup.h"
#include "DsWords.h"
#include "DsCleanLib.h"
#include "DsCleanLevel.h"
#include "Components/DecalComponent.h"
#include "Engine/GameViewportClient.h"
#include "Materials/Material.h"
#include "UObject/ObjectKey.h"
#include "UObject/UObjectHash.h"
#include "DsOrder.h"
#include "DsAgain.h"
#include "DsMagic.h"
#include "DsFilm.h"
#include "DsSound.h"
#include "DsData.h"
#include "Animation/SkeletalMeshActor.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/BoxComponent.h"
#include "DsField.h"
#include "DsScene.h"
#include "DsLook.h"
#include "DsWall.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "DsEvents.h"
#include "DsPeople.h"
#include "DsTour.h"
#include "DsBreak.h"
#include "DsFx.h"
#include "DsEnemy.h"
#include "DsPlayer.h"
#include "DsMaiden.h"
#include "DsSmith.h"
#include "DsThomas.h"
#include "DsTravel.h"
#include "DsCleanBody.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/PostProcessVolume.h"
#include "Components/StaticMeshComponent.h"
#include "Components/LightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "EngineUtils.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/PointLight.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/StreamableManager.h"
#include "Misc/ScopeExit.h"

ADsShot::ADsShot()
{
	PrimaryActorTick.bCanEverTick = true; SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh")); Mesh->SetupAttachment(GetRootComponent()); Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

static void DsBurst(const UObject* O, const FVector& At)
{
	const UWorld* W = O ? O->GetWorld() : nullptr; const APlayerController* C = W ? W->GetFirstPlayerController() : nullptr; FVector L = At, F, R; if (C) C->GetAudioListenerPosition(L, F, R);
	const float M = FVector::Dist(L, At) / 100, A = FMath::Clamp((M - 9.4f) / 3.9f, 0.f, 1.f), B = FMath::Clamp((M - 13.3f) / 11.8f, 0.f, 1.f);
	DsSound::Cue(O, TEXT("cons_firebomb_bottle_break"), At);
	if (A < 1) DsSound::Cue(O, TEXT("cons_firebomb_explosion_close"), At, nullptr, 1 - A);
	if (A > 0 && B < 1) DsSound::Cue(O, TEXT("cons_firebomb_explosion_middle"), At, nullptr, A * (1 - B));
	if (B > 0) DsSound::Cue(O, TEXT("cons_firebomb_explosion_far"), At, nullptr, B);
}

static const TArray<TPair<FString, bool>>* DsShotCues(int32 Sfx)
{
	static TMap<int32, TArray<TPair<FString, bool>>> Of; static bool bRead = false;
	if (!bRead)
	{
		bRead = true; TArray<FString> Ls, W; FFileHelper::LoadFileToStringArray(Ls, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/shotsnd.txt")));
		for (const FString& L : Ls) { L.ParseIntoArrayWS(W); if (W.Num() > 2) Of.FindOrAdd(FCString::Atoi(*W[0])).Add({ W[1], W[2] == TEXT("1") }); }
		UE_LOG(LogTemp, Display, TEXT("Ds: %d effects of shots have sounds"), Of.Num());
	}
	return Of.Find(Sfx);
}

static int32 DsShotSound(ADsShot* S, int32 Sfx)
{
	const FVector At = S->GetActorLocation(); USceneComponent* On = S->GetRootComponent();
	switch (Sfx)
	{
	case 601: case 22614: return DsSound::Cue(S, TEXT("cons_firebomb_travel"), At, On);
	case 22634: DsBurst(S, At); return 0;
	case 22636: DsSound::Cue(S, TEXT("cons_soul_remains_imp"), At); return DsSound::Cue(S, TEXT("cons_soul_remains_lp"), At, On);
	case 22643: DsSound::Cue(S, TEXT("cons_augite_guidance_lp"), At); return 0;
	default: if (const auto* L = DsShotCues(Sfx)) for (const auto& Q : *L) { if (Q.Value) S->Airs = Q.Key; else if (DsSound::Cue(S, Q.Key, At)) UE_LOG(LogTemp, Display, TEXT("Ds: shot %d sounds %s"), S->BulletId, *Q.Key); } S->Air(0); return S->Hum;
	}
}

int32 ADsShot::Mark(const FString& Chr, int32 Clip, int32 Judge)
{
	static TMap<FString, int32> Of; static bool bRead = false;
	if (!bRead) { bRead = true; TArray<FString> Ls, W; FFileHelper::LoadFileToStringArray(Ls, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/shotdmy.txt"))); for (const FString& L : Ls) { L.ParseIntoArrayWS(W); if (W.Num() > 3) Of.Add(W[0] + TEXT(" ") + W[1] + TEXT(" ") + W[2], FCString::Atoi(*W[3])); } }
	const int32* M = Of.Find(FString::Printf(TEXT("%s %d %d"), *Chr, Clip, Judge)); return M ? *M : 0;
}

void ADsShot::Air(float Dt)
{
	if (Airs.IsEmpty() || (AirIn -= Dt) > 0) return; AirIn = 0.1f; if (Hum && DsSound::Alive(this, Hum)) return;
	Hum = DsSound::Cue(this, Airs, GetActorLocation(), GetRootComponent()); if (Hum && !bAired) { bAired = true; UE_LOG(LogTemp, Display, TEXT("Ds: shot %d sounds %s in the air, %.1f m from where it was loosed"), BulletId, *Airs, FVector::Dist(From, GetActorLocation()) / 100); }
}

void ADsShot::EndPlay(const EEndPlayReason::Type Why) { if (Hum) DsSound::Stop(this, Hum); Hum = 0; Super::EndPlay(Why); }

void ADsShot::Loose(ADsFighter* Owner, int32 BulletId, const FVector& From, const FVector& To, const FVector& AtkVec, const TArray<int32>* Se, const FVector& Rate)
{
	if (!Owner || !Owner->GetWorld()) return; DsOnline::Loosed(Owner, BulletId, From, To);
	const FDsShot* B = Ds::Shot.Find(BulletId); const ADsField::FFly* Y = ADsField::Fly(BulletId < 0 ? 100 : BulletId); FVector Dir = (To - From).GetSafeNormal(); if (Dir.IsNearlyZero()) Dir = Owner->GetActorForwardVector();
	if (Y && Y->Up != 0) { FRotator R = Dir.Rotation(); R.Pitch = FMath::Min(80.0, R.Pitch + Y->Up); Dir = R.Vector(); }
	FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ADsShot* S = Owner->GetWorld()->SpawnActor<ADsShot>(From, FRotationMatrix::MakeFromYZ(Dir, FVector::ZAxisVector).Rotator(), P); if (!S) return;
	if (Se) S->Blow.Se = *Se; S->Source = Owner; S->Team = Owner->TeamType; S->BulletId = BulletId; S->From = From; S->Power = Rate;
	S->Blow.Phys = AtkVec.X; S->Blow.Mag = AtkVec.Y; S->Blow.Fire = AtkVec.Z; S->Blow.bShot = true; S->Blow.Lvl = 2; S->Blow.Push = 80;
	static const TCHAR* Of[] = { TEXT("Iron"), TEXT("Wood"), TEXT("Wood"), TEXT("Body"), TEXT("Fire"), TEXT("Energy"), TEXT("None") }; static const TCHAR* How[] = { TEXT("Slashing"), TEXT("Blowing"), TEXT("Piercing") }; if (Y) S->Blow.Kind = FString::Printf(TEXT("%s|%s|Small"), Of[FMath::Clamp(Y->Of, 0, 6)], How[FMath::Clamp(Y->How, 0, 2)]);
	if (B) { S->Life = B->Life < 0 ? 30 : B->Life; S->Rad = B->R * 100; const FDsAtk* A = Ds::Atk.Find(B->Atk); if (A) { S->Blow.Phys += A->Phys * Rate.X; S->Blow.Mag += A->Mag * Rate.Y; S->Blow.Fire += A->Fire * Rate.Z; S->Blow.Stam = A->Stam; S->Blow.Lvl = A->Lvl; S->Blow.Push = A->Push; S->Blow.Of(*A); } }
	S->Vel = Dir * (B ? B->V0 * 100 : 3000); if (!Y) return;
	static const TCHAR* Own[9] = { TEXT("SM_arrow300"), TEXT("SM_arrow301"), TEXT("SM_arrow302"), TEXT("SM_arrow303"), TEXT("SM_arrow304"), TEXT("SM_arrow305"), TEXT("SM_arrow306"), TEXT("SM_arrow307"), TEXT("SM_arrow308") };
	const TCHAR* M = Y->Sfx >= 300 && Y->Sfx <= 308 ? Own[Y->Sfx - 300] : Y->Sfx >= 310 && Y->Sfx <= 313 ? TEXT("SM_arrow310") : Y->Sfx == 30 || (Y->Sfx >= 300 && Y->Sfx < 310) ? TEXT("SM_arrow300") : Y->Sfx == 601 || Y->Sfx == 22614 ? TEXT("SM_bottle601") : Y->Sfx == 15005 || Y->Sfx == 15001 ? TEXT("SM_spear15005") : nullptr;
	if (M) { S->Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Ds/proj/%s.%s"), M, M))); if (Y->Sfx == 601 || Y->Sfx == 22614) S->Mesh->SetWorldScale3D(FVector(0.2)); if (Y->Sfx == 30) S->Mesh->SetWorldScale3D(FVector(1, 1, 1)); }
	if (Y->Sfx == 22612 || Y->Sfx == 22613 || Y->Sfx == 22626 || Y->Sfx == 93003) if (UStaticMesh* Fly = DsCleanLib::Thing(FString::Printf(TEXT("/Game/Ds/things/SM_fly%d.SM_fly%d"), Y->Sfx, Y->Sfx))) { S->Mesh->SetStaticMesh(Fly); S->Mesh->SetRelativeRotation(FRotator(0, Y->Sfx == 93003 ? 180 : 90, 0)); }
	const FString K = DsWorldsKit(Y->Sfx); if (!K.IsEmpty()) S->Fx = ADsField::Play(S, K, From, S->GetActorRotation(), S->GetRootComponent());
	S->Hum = DsShotSound(S, Y->Sfx);
}

void ADsShot::Land(const FVector& At, const FVector& Normal, const FHitResult* Wall)
{
	const ADsField::FFly* Y = ADsField::Fly(BulletId < 0 ? 100 : BulletId); if (Y && Y->Sfx >= 12110 && Y->Sfx <= 12119) ADsField::Kill(this, Fx); else ADsField::End(this, Fx); if (Hum) DsSound::Stop(this, Hum); Hum = 0; if (Y && Y->HitSfx == 22634) DsBurst(this, At); else if (Y && Y->HitSfx > 0) if (const auto* Sn = DsShotCues(Y->HitSfx)) for (const auto& Q : *Sn) if (!Q.Value) DsSound::Cue(this, Q.Key, At); if (ADsFighter* By = Source.Get()) By->Noise(At, BulletId < 0 || (Y && Y->Sfx >= 300 && Y->Sfx < 400) ? 5.f : 10.f, 0.5f, 7);
	if (Y)
	{
		const UStaticMeshComponent* On = Wall ? Cast<UStaticMeshComponent>(Wall->GetComponent()) : nullptr; UE_LOG(LogTemp, Display, TEXT("Ds: shot %d of %s lands at %s, %.1f m from where it was loosed, on %s, plays %s"), BulletId, Source.IsValid() ? *Source->Chr : TEXT("nobody"), *At.ToCompactString(), FVector::Dist(From, At) / 100, On ? *GetNameSafe(On->GetStaticMesh()) : Wall ? *GetNameSafe(Wall->GetComponent()) : TEXT("a body"), *DsWorldsKit(Y->HitSfx));
		FString K = DsWorldsKit(Y->HitSfx); if (K == TEXT("015008") && Wall) K += TEXT("g");   if (!K.IsEmpty()) ADsField::Play(this, K, At, FRotationMatrix::MakeFromYZ(Normal, FMath::Abs(Normal.Z) > 0.95 ? FVector::XAxisVector : FVector::ZAxisVector).Rotator());
		if (Wall) ADsField::Hit(this, ADsField::Ground(GetWorld(), *Wall), FString::Printf(TEXT("b%d|%s"), BulletId, *Blow.Kind), At, Normal);
	}
	if (BulletId >= 0) if (const FDsShot* B = Ds::Shot.Find(BulletId)) if (B->Next > 0) Loose(Source.Get(), B->Next, At + Normal * 4, At + Normal * 4 + FVector(0, 0, 1), FVector::ZeroVector, nullptr, Power);

	if (Wall && Mesh->GetStaticMesh() && Y && (Y->Sfx < 400 || Y->Sfx == 22612 || Y->Sfx == 22613 || Y->Sfx == 22626 || Y->Sfx == 93003)) { SetActorLocation(At); bStuck = true; Life = 10; if (Y->Sfx == 30 || (Y->Sfx >= 300 && Y->Sfx < 304)) Mesh->SetRelativeScale3D(Mesh->GetRelativeScale3D() * FVector(1, 0.5, 1)); return; }
	Destroy();
}

void ADsShot::Tick(float Dt)
{
	Super::Tick(Dt); if (!bStuck) Air(Dt); Life -= Dt; if (Life <= 0) { if (!bStuck) ADsField::End(this, Fx); Destroy(); return; } if (bStuck) { if (Life < 2) { const float U = 2 - Life; SetActorScale3D(FVector(FMath::Max(0.02f, 1 - U / 2))); AddActorWorldOffset(FVector(0, 0, -106 * (U * U - FMath::Square(FMath::Max(0.f, U - Dt))))); } return; }

	const FDsShot* B = Ds::Shot.Find(BulletId); const ADsField::FFly* Y = ADsField::Fly(BulletId < 0 ? 100 : BulletId); const bool bIn = !B || FVector::Dist(From, GetActorLocation()) < B->Dist * 100;
	if (Y && Vel.SizeSquared() > 1) { const double Sp = Vel.Size(), Nw = FMath::Clamp(Sp + (bIn ? Y->AccIn : Y->AccOut) * 100 * Dt, FMath::Min(Sp, Y->VMin * 100.0), FMath::Max(Sp, Y->VMax * 100.0)); Vel *= Nw / Sp; }
	if (B) Vel.Z -= (bIn ? B->GIn : B->GOut) * 100 * Dt;
	if (Vel.SizeSquared() > 1) SetActorRotation(FRotationMatrix::MakeFromYZ(Vel, FVector::ZAxisVector).Rotator());
	const FVector Next = GetActorLocation() + Vel * Dt;
	FHitResult H; FCollisionQueryParams Q(NAME_None, true, this); Q.bReturnFaceIndex = true; for (const TWeakObjectPtr<ADsFighter>& P : ADsFighter::All()) if (P.IsValid()) Q.AddIgnoredActor(P.Get());
	ADsFighter::Sweeping().Broadcast(Source.Get(), GetActorLocation(), Next, Rad, Blow.Fire > 0);
	if (GetWorld()->LineTraceSingleByChannel(H, GetActorLocation(), Next, ECC_Visibility, Q)) { Land(H.ImpactPoint, H.ImpactNormal, &H); return; }
	const FVector Was = GetActorLocation(); const bool bFlies = Vel.SizeSquared() > 1; SetActorLocation(Next);
	const TArray<TWeakObjectPtr<ADsFighter>> Them = ADsFighter::All();
	for (const TWeakObjectPtr<ADsFighter>& P : Them)
	{
		ADsFighter* V = P.Get(); if (!V || V->GetWorld() != GetWorld() || V->bDead || V == Source.Get() || !DsOrder::Hurts(Team, V->TeamType) || Met.Contains(P)) continue;
		const FVector U(0, 0, V->GetCapsuleComponent()->GetScaledCapsuleHalfHeight_WithoutHemisphere()), C = V->GetActorLocation(); FVector X1, X2; FName Bn = NAME_None; if (V->Flesh.Num()) { if (!V->Touched(Was, Next, Rad, X1, Bn)) continue; } else { FMath::SegmentDistToSegmentSafe(Was, Next + FVector(0, 0, 0.01), C - U, C + U, X1, X2);
		if (FVector::Dist(X1, X2) >= V->GetCapsuleComponent()->GetScaledCapsuleRadius() + Rad) continue; } if (V->Harmless()) continue; TGuardValue<FName> Sb(ADsFighter::StruckBone, Bn);
		if (!bFlies) { FHitResult Between; if (GetWorld()->LineTraceSingleByChannel(Between, Next + FVector(0, 0, 30), V->Chest(), ECC_Visibility, Q)) continue; }
		const FVector N2 = bFlies ? -Vel.GetSafeNormal() : (X1 - C).GetSafeNormal2D(); Met.Add(P); V->Take(Blow, Source.Get(), X1);
		if (const FDsShot* SB = Ds::Shot.Find(BulletId)) for (const int32 SeId : SB->Se) if (IsValid(V) && !V->bDead) { if (SeId == 5000 && !V->Harmless()) { V->NumbTill = GetWorld()->GetTimeSeconds() + 5; UE_LOG(LogTemp, Display, TEXT("Ds: %s cannot move for 5 s"), *V->Chr); } DsMagic::Give(V, SeId, Source.Get()); }
		if (!IsValid(this)) return;
		if (!bFlies) UE_LOG(LogTemp, Display, TEXT("Ds: the burst %d reaches %s (%d) at %.2f m, life %.0f"), BulletId, *V->Chr, V->Ent, FVector::Dist(Next, V->Chest()) / 100, V->Hp);
		if (bFlies) { Land(X1, N2, nullptr); return; }
	}
}

ADsPickup::ADsPickup()
{
	PrimaryActorTick.bCanEverTick = true; RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow")); Glow->SetupAttachment(RootComponent);
	Glow->SetIntensityUnits(ELightUnits::Candelas); Glow->SetIntensity(0.7f); Glow->SetAttenuationRadius(280); Glow->SetLightColor(FLinearColor(0.55f, 0.8f, 0.9f)); Glow->SetCastShadows(false);
}

static int32 DsStoneKind(const FString& Path)
{
	if (!Path.Contains(TEXT("_arch"))) return 0; TArray<FString> P; Path.ParseIntoArray(P, TEXT("/")); FString N = P.Num() > 3 && P[2] == TEXT("SM") ? P[3] : FString(), L, R; if (N.Split(TEXT("_"), &L, &R, ESearchCase::IgnoreCase, ESearchDir::FromEnd) && R.Len() == 8 && FCString::Strspn(*R, TEXT("0123456789abcdef")) == 8) N = L;
	return N == TEXT("o0300_archstone") || N == TEXT("o0301_archstone") ? 1 : N == TEXT("o0301_archstone_neutral") ? 2 : N == TEXT("o0301_archstone_pb") || N == TEXT("o0301_archstone_pw") ? 3 : N == TEXT("o0400_archsword") ? 4 : 0;
}

static const TArray<TPair<TWeakObjectPtr<AStaticMeshActor>, FString>>& DsStonePieces(UWorld* W)
{
	static TWeakObjectPtr<UWorld> Of; static TArray<TPair<TWeakObjectPtr<AStaticMeshActor>, FString>> L; if (Of.Get() == W) return L; Of = W; L.Reset(); TMap<const UStaticMesh*, FString> Path;
	for (TActorIterator<AStaticMeshActor> A(W); A; ++A)
	{
		const UStaticMeshComponent* C = A->GetStaticMeshComponent(); const UStaticMesh* M = C ? C->GetStaticMesh() : nullptr; if (!M) continue; const FString* P = Path.Find(M);
		if (!P) { FString Q = M->GetPathName(); if (!DsStoneKind(Q)) Q.Empty(); P = &Path.Add(M, Q); } if (!P->IsEmpty()) L.Emplace(*A, *P);
	}
	return L;
}

  static TFunction<void()> DsStonesNow;
static void DsDressStones(UWorld* W, bool bMap)
{
	struct FDress { TWeakObjectPtr<ADsObj> O; int32 Fx = 0; bool bStone = false; FVector At = FVector::ZeroVector; FRotator Turn = FRotator::ZeroRotator; };
	TSharedRef<TArray<FDress>> All = MakeShared<TArray<FDress>>(); TSharedRef<int32> Tries = MakeShared<int32>(0); TWeakObjectPtr<UWorld> Ww = W; static FTimerHandle H; W->GetTimerManager().ClearTimer(H);
	DsStonesNow = [Ww, All, Tries, bMap]()
	{
		UWorld* W = Ww.Get(); if (!W) return;
		if (*Tries < 60) for (TActorIterator<ADsObj> It(W); It; ++It)
		{
			ADsObj* O = *It; const bool bStone = O->Model == TEXT("o0300") || O->Model == TEXT("o0301_neutral"), bSword = O->Model == TEXT("o0400"); if (!bStone && !bSword) continue;
			if (All->ContainsByPredicate([O](const FDress& D) { return D.O.Get() == O; })) continue;
			TInlineComponentArray<UStaticMeshComponent*> Own(O); TArray<UStaticMeshComponent*> Mine;
			auto Part = [O, &Mine](UStaticMesh* M, const FTransform& T, bool bSolid, const UStaticMeshComponent* Like)
			{
				if (!M) return; if (bSolid) DsCleanLib::Bodies({ M }); UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(O); C->SetMobility(EComponentMobility::Movable); C->SetupAttachment(O->GetRootComponent()); C->SetStaticMesh(M); C->RegisterComponent();
				C->SetWorldTransform(T); if (Like) for (int32 i = 0; i < Like->GetNumMaterials(); ++i) C->SetMaterial(i, Like->GetMaterial(i));
				if (bSolid) C->SetCollisionProfileName(TEXT("BlockAll")); else C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore); Mine.Add(C);
			};
			int32 Taken = 0; FTransform At[3] = { O->GetActorTransform(), O->GetActorTransform(), O->GetActorTransform() }; bool bHas[3] = {};

			bool bByStone = bStone; if (!bStone) for (TActorIterator<ADsObj> S(W); S; ++S) bByStone |= (S->Model == TEXT("o0300") || S->Model == TEXT("o0301_neutral")) && FVector::Dist(S->GetActorLocation(), O->GetActorLocation()) < 300;

			if (bMap && bByStone) for (const auto& Q : DsStonePieces(W))
			{
				AStaticMeshActor* A = Q.Key.Get(); UStaticMeshComponent* C = A ? A->GetStaticMeshComponent() : nullptr; const UStaticMesh* M = C ? C->GetStaticMesh() : nullptr; if (!M) continue; const int32 K = DsStoneKind(Q.Value);
				if ((bStone ? K != 1 && K != 2 : K != 4) || bHas[K % 4] || FVector::Dist(A->GetActorLocation(), O->GetActorLocation()) > 150) continue;
				bHas[K % 4] = true; At[K % 4] = C->GetComponentTransform(); Part(const_cast<UStaticMesh*>(M), At[K % 4], K != 2, C); A->SetActorHiddenInGame(true); A->SetActorEnableCollision(false); DsAgain::Keep(A); ++Taken;
			}

			if (bStone && (!bMap || Ds::MapName(W) != TEXT("Nexus")))
			{
				if (!bHas[1] && (Taken || O->Model == TEXT("o0301_neutral"))) Part(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Ds/obj/o0300/SM_o0300.SM_o0300")), At[2], true, nullptr);
				if (!bHas[2] && (Taken || O->Model == TEXT("o0300"))) Part(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Ds/obj/o0301_neutral/SM_o0301_neutral.SM_o0301_neutral")), At[1], false, nullptr);
			}

			if (Taken > 0) for (UStaticMeshComponent* C : Own) if (!Mine.Contains(C)) { C->SetVisibility(false); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
			FDress D; D.O = O; D.bStone = bStone; D.At = Mine.Num() ? Mine[0]->GetComponentLocation() : O->GetActorLocation(); D.Turn = Mine.Num() ? Mine[0]->GetComponentRotation() : O->GetActorRotation(); All->Add(D);
			UE_LOG(LogTemp, Display, TEXT("Ds: archstone object %d %s at %s dressed: %d pieces %s"), O->Id, *O->Model, *O->GetActorLocation().ToString(), Mine.Num(), Taken > 0 ? TEXT("taken from the map") : TEXT("added"));
			for (const UStaticMeshComponent* C : Mine) UE_LOG(LogTemp, Display, TEXT("Ds: archstone object %d piece %s at %s turn %s; object turn %s"), O->Id, *GetNameSafe(C->GetStaticMesh()), *C->GetComponentLocation().ToString(), *C->GetComponentRotation().ToString(), *O->GetActorRotation().ToString());
		}
		if (*Tries < 60) ++*Tries;

		if (bMap && *Tries == 6) for (const auto& Q : DsStonePieces(W)) if (AStaticMeshActor* A = Q.Key.Get()) if (const int32 K = DsStoneKind(Q.Value); K == 2 || K == 3) { A->SetActorHiddenInGame(true); A->SetActorEnableCollision(false); DsAgain::Keep(A); }
		for (FDress& D : *All)
		{
			ADsObj* O = D.O.Get(); if (!O || !D.bStone) continue; const bool bOn = O->bShown && !O->IsHidden();

			FVector At = D.At; FRotator Turn = O->GetActorRotation(); double Best = 300;
			for (const FDress& Sw : *All) if (!Sw.bStone && Sw.O.IsValid() && FVector::Dist(Sw.At, D.At) < Best) { Best = FVector::Dist(Sw.At, D.At); At = Sw.At; Turn = Sw.Turn; }
			if (bOn && !D.Fx) D.Fx = ADsField::Play(O, TEXT("map_fx_archstone_the_essential_stone_sword_99100"), At, Turn);
			else if (!bOn && D.Fx) ADsField::End(O, D.Fx);
		}
	};
	W->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([Do = DsStonesNow]() { Do(); }), 0.5f, true);
}

ADsWorld::ADsWorld() { PrimaryActorTick.bCanEverTick = true; }

void ADsWorld::BeginPlay()
{
	Super::BeginPlay(); Ds::Load(); Ds::Arrived(); ADsSpark::Warm(GetWorld());
	SetupLevel(); DsAgain::Remember(GetWorld());
}

void ADsWorld::Anew()
{
	Enemies.Reset(); bSpawned = true; OutStep = OutAt = 0; OutT = 0; OutTold.Reset(); OutEv = nullptr; Dusted = 0; BossDoor = nullptr; bWayOn = false; FirstStone = nullptr; StoneIn = 2; if (bStones) DsDressStones(GetWorld(), Ds::MapName(GetWorld()) != TEXT("Tutorial"));
}

void ADsWorld::Light(UWorld* W, const TArray<float>& L)
{
	if (L.Num() < 10) return;
	static TMap<TWeakObjectPtr<ULightComponent>, TPair<float, FLinearColor>> Was;
	for (TActorIterator<AActor> It(W); It; ++It)
	{
		TArray<ULightComponent*> Cs; It->GetComponents(Cs);
		for (ULightComponent* C : Cs) if (Cast<UDirectionalLightComponent>(C)) C->SetIntensity(L[2]); else if (It->ActorHasTag(TEXT("x")) || It->GetOwner()) continue; else if (Cast<UPointLightComponent>(C) && It->GetRootComponent() == C) { if (!Was.Contains(C)) Was.Add(C, { C->Intensity, C->GetLightColor() }); const TPair<float, FLinearColor>& B = Was[C]; FLinearColor K = B.Value; const float Wm = FMath::Clamp(L[9], 0.f, 1.f); if (K.R > K.B * 1.2f) K = FLinearColor(K.R, K.G * (1 - 0.35f * Wm), K.B * (1 - 0.7f * Wm)); const bool bCool = B.Value.B > B.Value.R * 1.02f; C->SetIntensity(B.Key * (bCool && L.Num() > 13 ? L[13] : L[0])); C->SetLightColor(K, true); if (bCool && L.Num() > 14) C->SetVolumetricScatteringIntensity(L[14]); }
		if (USkyLightComponent* S = It->FindComponentByClass<USkyLightComponent>()) { S->SetIntensity(L[1]); if (L.Num() >= 13) S->SetLightColor(FLinearColor(L[10], L[11], L[12])); }
		if (UExponentialHeightFogComponent* F = It->FindComponentByClass<UExponentialHeightFogComponent>()) { F->SetFogDensity(L[3]); F->SetFogInscatteringColor(FLinearColor(L[4], L[5], L[6])); }
		if (APostProcessVolume* V = Cast<APostProcessVolume>(*It)) { V->Settings.AutoExposureMinBrightness = V->Settings.AutoExposureMaxBrightness = L[7]; V->Settings.ColorSaturation = FVector4(L[8], L[8], L[8], 1); if (L.Num() > 15) { V->Settings.bOverride_BloomIntensity = true; V->Settings.BloomIntensity = L[15]; } }
	}
}

extern ENGINE_API bool GAreScreenMessagesEnabled;
void ADsWorld::SetupLevel()
{

	TArray<AStaticMeshActor*> Pieces; bool b12 = false; for (TActorIterator<AStaticMeshActor> I(GetWorld()); I; ++I) { Pieces.Add(*I); b12 = b12 || I->Tags.Contains(TEXT("b12")); }
	if (Ds::MapName(GetWorld()) == TEXT("Boletaria") && !b12)
	{
		UBoxComponent* Edge = NewObject<UBoxComponent>(this); Edge->SetupAttachment(RootComponent); Edge->RegisterComponent(); Edge->SetBoxExtent(FVector(700, 20, 600));
		float Far = 2060; FHitResult Fl; const FCollisionObjectQueryParams Still(ECC_WorldStatic); for (float Y = 2100; Y < 9000; Y += 50) { if (!GetWorld()->LineTraceSingleByObjectType(Fl, FVector(-1750, Y, 3250), FVector(-1750, Y, 2850), Still)) break; Far = Y - 120; }
		UE_LOG(LogTemp, Display, TEXT("Ds: floor behind the Phalanx ends at %.0f"), Far); Edge->SetWorldLocation(FVector(-1750, Far, 3400)); Edge->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Edge->SetCollisionResponseToAllChannels(ECR_Ignore); Edge->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	}
	struct FSill { const TCHAR* Map; FVector Lo, Hi; };
	static const FSill Sills[] = { { TEXT("Boletaria"), FVector(1902, -5712, 6842), FVector(1988, -5481, 6867) } };
	if (!FParse::Param(FCommandLine::Get(), TEXT("NoSill"))) for (const FSill& Q : Sills) if (Ds::MapName(GetWorld()) == Q.Map)
	{
		UBoxComponent* X = NewObject<UBoxComponent>(this); X->SetupAttachment(RootComponent); X->RegisterComponent(); X->SetBoxExtent((Q.Hi - Q.Lo) / 2); X->SetWorldLocation((Q.Hi + Q.Lo) / 2); X->SetCanEverAffectNavigation(false); X->SetCollisionObjectType(ECC_Destructible);
		X->SetCollisionEnabled(ECollisionEnabled::QueryOnly); X->SetCollisionResponseToAllChannels(ECR_Ignore); X->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	}
	GAreScreenMessagesEnabled = false;
	const FString Map = Ds::MapName(GetWorld()); TSet<const UStaticMesh*> Gone;
	{

		int32 N = 0; const double T0 = FPlatformTime::Seconds(); TMap<const UStaticMesh*, bool> Soft;
		for (AStaticMeshActor* I : Pieces)
		{
			UStaticMeshComponent* C = I->GetStaticMeshComponent(); const UStaticMesh* M = C ? C->GetStaticMesh() : nullptr; if (!M) continue; const bool* S = Soft.Find(M);
			if (!S) { bool b = false; const FString Nm = M->GetName().ToLower(); for (const TCHAR* K : { TEXT("fern_"), TEXT("grass_"), TEXT("vine_boletaria"), TEXT("ivy_"), TEXT("plants_"), TEXT("weeds_"), TEXT("leaves_"), TEXT("brush_"), TEXT("sapling_"), TEXT("sticks_common"), TEXT("roots_generic"), TEXT("roots_sos"), TEXT("vod_roots"), TEXT("_vines"), TEXT("vineroot"), TEXT("entrance_vine"), TEXT("vg_moss"), TEXT("_bush"), TEXT("tree_vista"), TEXT("vista_tree"), TEXT("vistatree"), TEXT("tree_boletaria_bg"), TEXT("tree_boletaria_roots"), TEXT("arrow_"), TEXT("arrows_") }) b = b || Nm.Contains(K); S = &Soft.Add(M, b); }
			if (*S && C->GetCollisionEnabled() != ECollisionEnabled::NoCollision) { C->SetCollisionEnabled(ECollisionEnabled::NoCollision); ++N; }
		}
		for (const auto& P : Soft) if (P.Value) Gone.Add(P.Key);
		UE_LOG(LogTemp, Display, TEXT("Ds: %d plants without collision, %.2f s"), N, FPlatformTime::Seconds() - T0);
	}
	{

		TArray<UStaticMeshComponent*> Own; for (AStaticMeshActor* I : Pieces) if (I->Tags.Contains(TEXT("tut_col")) && I->GetStaticMeshComponent()) Own.Add(I->GetStaticMeshComponent());
		if (Own.Num())
		{
			int32 N = 0; TMap<FName, bool> Brk; TMap<const UStaticMesh*, bool> Col; TArray<UStaticMeshComponent*> Late;
			auto Give = [&Late](int32 Most, int32 Had) { TArray<UStaticMesh*> M; for (const UStaticMeshComponent* C : Late) M.AddUnique(C->GetStaticMesh()); if (DsCleanLib::Bodies(M, Most) + Had) for (UStaticMeshComponent* C : Late) C->RecreatePhysicsState(); Late.Reset(); };
			for (AStaticMeshActor* I : Pieces)
			{
				if (I->Tags.Contains(TEXT("tut_col"))) continue; bool bBrk = false; for (const FName& T : I->Tags) { const bool* K = Brk.Find(T); if (!K) K = &Brk.Add(T, T.ToString().StartsWith(TEXT("brk_"))); if (*K) { bBrk = true; break; } }
				UStaticMeshComponent* C = I->GetStaticMeshComponent(); if (bBrk || !C || C->GetCollisionEnabled() == ECollisionEnabled::NoCollision) continue;
				if (const UStaticMesh* Sm = C->GetStaticMesh()) { const bool* K = Col.Find(Sm); if (!K) K = &Col.Add(Sm, Sm->GetName().Contains(TEXT("_collision"))); if (*K) { Late.Add(C); continue; } }
				C->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore); ++N;
			}
			Give(0, 0);

			auto Firm = [](const UStaticMesh* M) { const UBodySetup* B = M ? M->GetBodySetup() : nullptr; return B && !DsCleanLib::Given(M) && (B->TriMeshGeometries.Num() > 0 || B->AggGeom.GetElementCount() > 0 || !B->bCreatedPhysicsMeshes); };
			auto Folder = [](const UStaticMesh* M, FString& Rest) { FString F = M ? M->GetPathName() : FString(); F.RemoveFromStart(TEXT("/Game/")); FString L, R; if (F.Split(TEXT("/"), &L, &R)) { Rest = R; return L; } return FString(); };
			TMap<FString, int32> Hard; FString Rest; for (AStaticMeshActor* I : Pieces) if (UStaticMeshComponent* C = I->GetStaticMeshComponent()) if (!I->Tags.Contains(TEXT("tut_col")) && C->GetCollisionEnabled() != ECollisionEnabled::NoCollision && C->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Ignore && C->GetCollisionResponseToChannel(ECC_Camera) == ECR_Block && Firm(C->GetStaticMesh())) ++Hard.FindOrAdd(Folder(C->GetStaticMesh(), Rest));
			TMap<FString, TArray<FString>> Cut; { TArray<FString> Ls; FFileHelper::LoadFileToStringArray(Ls, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/colsplit.txt"))); for (const FString& Ln : Ls) { TArray<FString> W; Ln.ParseIntoArray(W, TEXT(" ")); if (W.Num() > 1) { const FString K = W[0]; W.RemoveAt(0); Cut.Add(K, W); } } } DsCleanLevel::Cut(GetWorld(), Cut);

			TMultiMap<FString, FVector> Shut; { TArray<FString> Ls, W; FFileHelper::LoadFileToStringArray(Ls, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/shut.txt"))); for (const FString& Ln : Ls) { W.Reset(); Ln.ParseIntoArrayWS(W); if (W.Num() == 4) Shut.Add(W[0], FVector(FCString::Atod(*W[1]), FCString::Atod(*W[2]), FCString::Atod(*W[3]))); } }
			int32 NCut = 0, NOff = 0, NAll = 0, NShut = 0; TArray<FVector> Where;
			auto Stops = [&](UStaticMeshComponent* C, const FString& Key, bool bDrawn)
			{
				const bool bW = Key.Contains(TEXT("w")), bE = Key.Contains(TEXT("e")), bC = Key.Contains(TEXT("c")), bA = Key.Contains(TEXT("a")), bS = Key.Contains(TEXT("s")) || (bW && (bC || bA)), bShots = bA && !bDrawn; C->SetCollisionResponseToAllChannels(ECR_Ignore); C->SetHiddenInGame(true); C->SetCastShadow(false);
				if (bW || bE) C->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block); if (bC && (!bDrawn || !bA)) C->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
				if (bShots) for (ECollisionChannel H : { ECC_Visibility, ECC_WorldStatic, ECC_WorldDynamic, ECC_PhysicsBody, ECC_Destructible }) C->SetCollisionResponseToChannel(H, ECR_Block);
				if (bS && !bDrawn) C->SetCollisionResponseToChannel(ECC_GameTraceChannel2, ECR_Block);
				C->SetCollisionObjectType(bE ? ECC_Vehicle : bShots ? ECC_WorldStatic : ECC_Destructible);
				C->SetCollisionEnabled(bShots ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::QueryOnly); if (bShots) ++NAll;
			};
			for (UStaticMeshComponent* C : Own)
			{
				const FString F = Folder(C->GetStaticMesh(), Rest); const bool bDrawn = Hard.FindRef(F) > 20; FString Shape; if (Rest.RemoveFromStart(TEXT("COL/"))) Rest.Split(TEXT("/"), &Shape, nullptr);
				Where.Reset(); Shut.MultiFind(F / Shape, Where); const FVector At = C->GetComponentLocation(); if (Where.ContainsByPredicate([&At](const FVector& P) { return FVector::DistSquared(P, At) < 4; })) { C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetHiddenInGame(true); C->SetCastShadow(false); ++NShut; continue; }
				const TArray<FString>* Row = Shape.IsEmpty() ? nullptr : Cut.Find(F / Shape); if (!Row) { Stops(C, TEXT("wca"), bDrawn); continue; }
				TArray<TPair<UStaticMesh*, FString>> Parts; bool bAll = true; for (const FString& P : *Row) { FString K, Path; if (!P.Split(TEXT("="), &K, &Path)) continue; if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *Path)) Parts.Emplace(M, K); else bAll = false; }
				if (!bAll) { UE_LOG(LogTemp, Warning, TEXT("Ds: pieces of the shape %s are missing, it stays whole"), *Shape); Stops(C, TEXT("wca"), bDrawn); continue; }
				C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetHiddenInGame(true); C->SetCastShadow(false); ++NCut; if (!Parts.Num()) ++NOff;
				for (const auto& P : Parts) { UStaticMeshComponent* Q = NewObject<UStaticMeshComponent>(C->GetOwner()); Q->SetMobility(C->Mobility); Q->SetStaticMesh(P.Key); Q->SetupAttachment(C); Stops(Q, P.Value, bDrawn); Q->RegisterComponent(); }
			}

			int32 NFeet = 0; const double T1 = FPlatformTime::Seconds(); TMap<const UStaticMesh*, bool> Fl; TArray<UStaticMesh*> Stairs;
			for (AStaticMeshActor* I : Pieces)
			{
				UStaticMeshComponent* C = I->GetStaticMeshComponent(); const UStaticMesh* M = C ? C->GetStaticMesh() : nullptr; if (!M || !C->IsVisible() || (C->GetCollisionEnabled() != ECollisionEnabled::NoCollision && (Firm(M) || I->Tags.ContainsByPredicate([](const FName& T) { return T.ToString().StartsWith(TEXT("brk_")); }))) || I->Tags.Contains(TEXT("tut_col")) || Gone.Contains(M) || Hard.FindRef(Folder(M, Rest)) > 20) continue;
				const bool* K = Fl.Find(M); if (!K) { const FString Nm = M->GetName().ToLower(); const FVector Sz = M->GetBounds().BoxExtent; K = &Fl.Add(M, !Nm.StartsWith(TEXT("dcl_")) && !Nm.Contains(TEXT("_collision")) && Sz.X * Sz.Y > 900 && Sz.X < 100000 && Sz.Y < 100000 && (ADsField::Felt(M) || Nm.Contains(TEXT("stair")) || Nm.Contains(TEXT("_step")))); if (*K && (Nm.Contains(TEXT("stair")) || Nm.Contains(TEXT("_step")))) Stairs.Add(C->GetStaticMesh()); } if (!*K) continue;
				C->ComponentTags.AddUnique(TEXT("feet")); C->SetCollisionObjectType(ECC_Destructible); C->SetCollisionResponseToAllChannels(ECR_Ignore); C->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Block); C->SetCollisionEnabled(ECollisionEnabled::QueryOnly); ++NFeet; Late.Add(C);
			}
			Give(2000, DsCleanLib::Bodies(Stairs, 6000));
			UE_LOG(LogTemp, Display, TEXT("Ds: %d drawn floors felt by feet, %.1f s"), NFeet, FPlatformTime::Seconds() - T1);
			UE_LOG(LogTemp, Display, TEXT("Ds: %d original collision shapes; %d drawn pieces no longer stop walkers; %d shapes cut by the original's filter, %d of them stop nothing; %d stop camera, sight and shots too; %d switched off as they only stand in the way"), Own.Num(), N, NCut, NOff, NAll, NShut);
		}
	}
	{

		int32 N = 0; TMap<const UStaticMesh*, bool> Wet; TArray<UStaticMeshComponent*> Late; TArray<UStaticMesh*> LateM;
		for (AStaticMeshActor* I : Pieces)
		{
			UStaticMeshComponent* C = I->GetStaticMeshComponent(); const UStaticMesh* M = C ? C->GetStaticMesh() : nullptr; if (!M) continue; const bool* K = Wet.Find(M);
			if (!K) { const FString Nm = M->GetName().ToLower(); K = &Wet.Add(M, !(Nm.StartsWith(TEXT("dcl_")) || !(Nm.Contains(TEXT("_water")) || Nm.Contains(TEXT("cathedralwater")) || Nm.Contains(TEXT("room_blood"))))); }
			if (!*K) continue;
			C->SetCollisionObjectType(ECC_WorldStatic); C->SetCollisionResponseToAllChannels(ECR_Ignore); C->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block); C->SetCollisionEnabled(ECollisionEnabled::QueryOnly); ++N; Late.Add(C); LateM.AddUnique(C->GetStaticMesh());
		}
		if (DsCleanLib::Bodies(LateM, 6000)) for (UStaticMeshComponent* C : Late) C->RecreatePhysicsState();
		UE_LOG(LogTemp, Display, TEXT("Ds: %d water surfaces felt by feet"), N);
	}
	Plants(Map);

	{ TMap<const UStaticMesh*, bool> Shade; for (AStaticMeshActor* It : Pieces) { UStaticMeshComponent* C = It->GetStaticMeshComponent(); const UStaticMesh* M = C ? C->GetStaticMesh() : nullptr; if (!M) continue; const bool* K = Shade.Find(M); if (!K) K = &Shade.Add(M, M->GetName().Contains(TEXT("shadowblocker")) || M->GetName().Contains(TEXT("shadowcaster")) || M->GetName().Contains(TEXT("_occluder"))); if (!*K) continue; C->SetCastHiddenShadow(true); C->SetHiddenInGame(true); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); UE_LOG(LogTemp, Display, TEXT("Ds: %s only throws shadow"), *M->GetName()); } }
	if (Map == TEXT("Tutorial") || Map == TEXT("Boletaria") || Map == TEXT("Nexus")) { GetWorld()->SpawnActor<ADsField>()->Init(Map); GetWorld()->SpawnActor<ADsScene>()->Init(Map); }
	if (Map == TEXT("TutorialDragon")) GetWorld()->SpawnActor<ADsField>()->Init(Map);
	if (Map == TEXT("TutorialDragon"))
	{
		USkeletalMesh* Mesh = DsCleanBody::Load<USkeletalMesh>(TEXT("/Game/Ds/c6050/c6050_moves/c6050_moves/SkeletalMeshes/c6050_moves.c6050_moves"));
		UAnimSequence* Idle = DsCleanBody::Load<UAnimSequence>(TEXT("/Game/Ds/c6050/c6050_moves/c6050_moves/SkeletalMeshes/c6050_movesa00_0000.c6050_movesa00_0000"));

		int32 Clip = 0; if (UAnimSequence* Roar = DsCleanBody::Load<UAnimSequence>(TEXT("/Game/Ds/c6050/c6050_moves/c6050_moves/SkeletalMeshes/c6050_movesa01_0000.c6050_movesa01_0000"))) { Idle = Roar; Clip = 10000; }
		if (Mesh && Idle)
		{
			ASkeletalMeshActor* D = GetWorld()->SpawnActor<ASkeletalMeshActor>(FVector(590.3, -32700, -5006.4), FRotator(0, 180, 0));
			USkeletalMeshComponent* K = D->GetSkeletalMeshComponent(); K->SetSkeletalMesh(Mesh); if (UDsFiles* F = UDsFiles::Get(this)) F->ApplyMaterials(K); K->SetCollisionEnabled(ECollisionEnabled::NoCollision); K->SetBoundsScale(4); K->PlayAnimation(Idle, true);
			TWeakObjectPtr<ASkeletalMeshActor> W = D; FTimerHandle H;
			GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([W, Clip, Was = MakeShared<double>(0.0)]()
			{
				if (!W.IsValid()) return; const bool bFilm = ADsFilm::Dark(W->GetWorld()) >= 0; W->SetActorHiddenInGame(bFilm); USkeletalMeshComponent* Sk = W->GetSkeletalMeshComponent(); if (!Sk) return;

				const double T0 = *Was, T1 = Sk->GetPosition(); *Was = T1; if (bFilm) return; DsSound::Clip(Sk, TEXT("c6050"), Clip, T0, T1); if (Clip == 10000 && T0 < 3.337 && T1 >= 3.337) DsSound::Event(W.Get(), TEXT("tut_dragongod_rumble"));
			}), 0.1f, true);
		}
		else UE_LOG(LogTemp, Warning, TEXT("Ds: the Dragon God's model or idle is missing"));
	}

	const bool bNewWorld = Map == TEXT("Stonefang") || Map == TEXT("Latria") || Map == TEXT("Storms") || Map == TEXT("Valley"); const FString DataDir = FPaths::ProjectContentDir() / TEXT("Ds/Data/");
	if (bNewWorld && FPaths::FileExists(DataDir + TEXT("fxp_") + Map + TEXT(".txt"))) GetWorld()->SpawnActor<ADsField>()->Init(Map);
	if (bNewWorld && FPaths::FileExists(DataDir + TEXT("scene_") + Map + TEXT(".txt"))) GetWorld()->SpawnActor<ADsScene>()->Init(Map);
	if (Map == TEXT("Tutorial") || Map == TEXT("Boletaria") || Map == TEXT("TutorialDragon") || (bNewWorld && FPaths::FileExists(DataDir + TEXT("look_") + Map + TEXT(".txt")))) GetWorld()->SpawnActor<ADsLook>()->Init(Map);
	if (bNewWorld) UE_LOG(LogTemp, Display, TEXT("Ds: world %s: effects file %d, light file %d"), *Map, FPaths::FileExists(DataDir + TEXT("fxp_") + Map + TEXT(".txt")), FPaths::FileExists(DataDir + TEXT("look_") + Map + TEXT(".txt")));

	const bool bPartMap = Map.Len() > 2 && FChar::IsDigit(Map[Map.Len() - 1]) && (Map.StartsWith(TEXT("Boletaria")) || Map.StartsWith(TEXT("Stonefang")) || Map.StartsWith(TEXT("Latria")) || Map.StartsWith(TEXT("Storms")) || Map.StartsWith(TEXT("Valley")));
	bStones = Map == TEXT("Tutorial") || Map == TEXT("Boletaria") || bNewWorld || bPartMap; if (bStones) DsDressStones(GetWorld(), Map != TEXT("Tutorial"));
	FActorSpawnParameters Sp;
	Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	if (Map == TEXT("Tutorial"))
	{

		for (TActorIterator<ADsArchstone> It(GetWorld()); It; ++It) It->Destroy();
		for (TActorIterator<APointLight> It(GetWorld()); It; ++It) if (FVector::Dist(It->GetActorLocation(), FVector(-30, -8000, 2000)) < 5) It->Destroy();

		struct FMsg { int32 Id; FVector At; }; const FMsg Msgs[] = {
			{ 9000, FVector(-18422, -8857.5, -100.8) }, { 9001, FVector(-16597, -7231, -69.6) }, { 9002, FVector(-14020.1, -5987, -100.8) }, { 9003, FVector(-13437, -4055, -42) }, { 9004, FVector(-8714.4, -1014.2, 64.8) }, { 9005, FVector(-8356.5, 193, 737.8) }, { 9006, FVector(-10353, 191, 741.2) },
			{ 9030, FVector(-2404, -1277, 3.1) }, { 9031, FVector(-1473.6, 606, 12) }, { 9033, FVector(2335, 445, 2.1) }, { 9034, FVector(1391, -2708, 250) }, { 9200, FVector(1185, -3418, 250) }, { 9300, FVector(286, -2898, 500) }, { 9400, FVector(1185, -3418, 250) }, { 9500, FVector(286, -2898, 500) } };
		auto Put = [&](int32 Id, const FVector& At) { if (ADsMessage* M = GetWorld()->SpawnActor<ADsMessage>(At, FRotator(0, -90, 0), Sp)) M->Init(Id); };
		for (const FMsg& M : Msgs) Put(M.Id, M.At);

		UE_LOG(LogTemp, Display, TEXT("Ds: tutorial set up from the original positions"));
	}
	else if (Map == TEXT("Boletaria"))
	{

		for (TActorIterator<ADsArchstone> It(GetWorld()); It; ++It) It->Destroy();
	}
	else if (Map == TEXT("Nexus"))
	{
		int32 Dim = 0; for (TActorIterator<APointLight> It(GetWorld()); It; ++It) if (UPointLightComponent* L = It->PointLightComponent) if (L->LightColor == FColor(255, 188, 114) && L->Intensity > 100) { L->SetIntensity(L->Intensity * (L->AttenuationRadius < 250 ? 0.17f : 0.4f)); ++Dim; }
		UE_LOG(LogTemp, Display, TEXT("Ds: %d candle lamps turned down"), Dim);

		for (TActorIterator<ADsArchstone> It(GetWorld()); It; ++It) It->Destroy();

		struct FArchDef { EDsStone Stone; double X, Y, Z, Turn; FName Level; FName Arrive; };
		const FArchDef Defs[] = {
			{ EDsStone::SmallKing,   -885, -2411,  -10,   46.66, TEXT("Boletaria"), TEXT("1-1_start") },
			{ EDsStone::Shadowmen,   1218, -3276,  192,  -90.34, TEXT("Storms"),    TEXT("place_13") },
			{ EDsStone::TowerQueen,  -320, -4386,  668,  155.14, TEXT("Latria"),    TEXT("place_9") },
			{ EDsStone::Chieftain,    879, -2405,  -10,  -46.21, TEXT("Valley"),    TEXT("place_17") },
			{ EDsStone::BurrowKing, -1220, -3278,  192,   88.77, TEXT("Stonefang"), TEXT("place_5") },
			{ EDsStone::Broken,       319, -4388,  668, -155.34, NAME_None,         NAME_None },
		};
		for (const FArchDef& D : Defs)
		{
			double Sn, Cs; FMath::SinCos(&Sn, &Cs, FMath::DegreesToRadians(D.Turn)); const FVector Front(Sn, -Cs, 0);
			ADsArchstone* A = GetWorld()->SpawnActor<ADsArchstone>(FVector(D.X, D.Y, D.Z) + Front * 142.91, (-Front).Rotation(), Sp);
			if (A)
			{
				A->Stone = D.Stone;
				A->Level = D.Level;
				A->Arrive = D.Arrive;
				A->bMenu = !D.Level.IsNone();
				A->Reach = 150; A->bPoint = true;
			}
		}
		UE_LOG(LogTemp, Display, TEXT("Ds: Nexus level setup — 6 archstones placed"));
	}
}

void ADsWorld::Plants(const FString& Map)
{
	static const TMap<FString, TArray<FString>> Join = {
		{ TEXT("Boletaria"), { TEXT("Boletaria12"), TEXT("Boletaria13"), TEXT("Boletaria14") } },
		{ TEXT("Stonefang"), { TEXT("Stonefang21"), TEXT("Stonefang22"), TEXT("Stonefang23") } },
		{ TEXT("Latria"), { TEXT("Latria31"), TEXT("Latria32"), TEXT("Latria33") } },
		{ TEXT("Storms"), { TEXT("Storms40"), TEXT("Storms41"), TEXT("Storms42"), TEXT("Storms43") } },
		{ TEXT("Valley"), { TEXT("Valley51"), TEXT("Valley52"), TEXT("Valley53") } } };
	TArray<FString> Bins = { Map }; FString Only; FParse::Value(FCommandLine::Get(), TEXT("OnlyPart="), Only);
	if (const TArray<FString>* Parts = Join.Find(Map)) if (!(Map == TEXT("Boletaria") && FParse::Param(FCommandLine::Get(), TEXT("No12")))) for (const FString& P : *Parts) if (Only.IsEmpty() || Only == P) Bins.Add(P);
	FString Other; FParse::Value(FCommandLine::Get(), TEXT("PlantDir="), Other);
	for (int32 Set = 0; Set < (Other.IsEmpty() ? 1 : 2); ++Set) for (const FString& Bin : Bins) [&](const FString& Part)
	{
		TArray<uint8> B; const double T0 = FPlatformTime::Seconds(); if (!FFileHelper::LoadFileToArray(B, *((Set ? Other : FPaths::ProjectContentDir() / TEXT("Ds/veg")) / (Part + TEXT(".bin"))), FILEREAD_Silent) || B.Num() < 8) return;
		const uint8* D = B.GetData(); int64 O = 4; auto U32 = [&]() { uint32 V; FMemory::Memcpy(&V, D + O, 4); O += 4; return V; }; const uint32 N = U32(); int32 All = 0, Pieces = 0; TSet<const UStaticMesh*> Known;
		const bool bEach = D[3] == '2'; const int64 Size = bEach ? 44 : 32; auto At = [D, Size](int64 O0, uint32 i) { TStaticArray<float, 11> V(InPlace, 0.f); FMemory::Memcpy(V.GetData(), D + O0 + i * Size, Size); return V; };
		for (uint32 k = 0; k < N && O + 12 <= B.Num(); ++k)
		{
			const uint32 L = U32(), Shadow = U32(); float Fade = 0; if (bEach) { FMemory::Memcpy(&Fade, D + O, 4); O += 4; }
			const FString Path = FString::ConstructFromPtrSize((const ANSICHAR*)(D + O), L); O += L; FString Room; if (bEach) { const uint32 Lr = U32(); if (O + Lr > B.Num()) break; Room = FString::ConstructFromPtrSize((const ANSICHAR*)(D + O), Lr); O += Lr; } const uint32 Cnt = U32(); if (O + Cnt * Size > B.Num()) break;
			const int64 O0 = O; O += Cnt * Size; UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet); if (!M) M = DsCleanLib::Thing(Path); if (!M) { UE_LOG(LogTemp, Warning, TEXT("Ds: plant missing: %s"), *Path); continue; }
			const uint32 Runs = bEach ? FMath::Clamp<uint32>(Cnt / 128, 1, 8) : 1; Known.Add(M);
			for (uint32 r = 0; r < Runs; ++r)
			{
				const uint32 I0 = uint32(uint64(Cnt) * r / Runs), I1 = uint32(uint64(Cnt) * (r + 1) / Runs); if (I1 == I0) continue; const int32 Far = bEach ? FMath::RoundToInt(At(O0, (I0 + I1) / 2)[10] + Fade / 2) : 6500;
				UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this); C->SetMobility(EComponentMobility::Static); C->SetStaticMesh(M); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(Shadow != 0); C->SetCanEverAffectNavigation(false); C->SetReceivesDecals(false); C->bAffectDistanceFieldLighting = false; C->InstanceStartCullDistance = bEach ? Far : 5000; C->InstanceEndCullDistance = Far; C->bVisibleInRayTracing = false;
				TArray<FTransform> T; T.Reserve(I1 - I0); for (uint32 i = I0; i < I1; ++i) { const TStaticArray<float, 11> V = At(O0, i); T.Add(FTransform(FQuat(V[3], V[4], V[5], V[6]), FVector(V[0], V[1], V[2]), bEach ? FVector(V[7], V[8], V[9]) : FVector(V[7]))); }
				C->AddInstances(T, false, true); C->ComponentTags.Add(FName(*Part)); if (!Room.IsEmpty()) C->ComponentTags.Add(FName(*Room)); if (Set) { C->ComponentTags.Add(TEXT("PlantSet1")); C->SetVisibility(false); } C->RegisterComponent(); Beds.Add(C); ++Pieces;
			}
			All += Cnt;
		}
		UE_LOG(LogTemp, Display, TEXT("Ds: %d ground plants of %d kinds from %s%s in %d runs%s, %.2f s"), All, Known.Num(), Set ? TEXT("the test folder's ") : TEXT(""), *Part, Pieces, bEach ? TEXT("") : TEXT(" (old file)"), FPlatformTime::Seconds() - T0);
	}(Bin);
}
static FAutoConsoleCommandWithWorldAndArgs GDsPlantSet(TEXT("ds.PlantSet"), TEXT("Test films with -PlantDir=<folder>: 1 = the ground plants of that folder, 0 = the game's own, -1 = none"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
{
	const int32 S = A.Num() ? FCString::Atoi(*A[0]) : 0; for (TActorIterator<ADsWorld> I(W); I; ++I) { TArray<UInstancedStaticMeshComponent*> L; I->GetComponents(L); for (UInstancedStaticMeshComponent* C : L) C->SetVisibility(S >= 0 && C->ComponentHasTag(TEXT("PlantSet1")) == (S == 1)); }
}));

static TSharedPtr<FStreamableHandle> GDsPreload;
void ADsWorld::Preload(UWorld* W)
{
	GDsPreload.Reset(); UDsFiles* Fi = UDsFiles::Get(W); const FDsMapData* M = W ? Ds::Maps.Find(Ds::MapName(W)) : nullptr; if (!Fi || !M) return; TArray<FString> Kinds;
	for (const FDsPlace& P : M->Enemies)
	{
		if (P.Name.IsEmpty() || P.Npc == 0 || !Ds::Npc.Find(P.Npc) || P.Talk > 0 || P.Name.StartsWith(TEXT("c0000"))) continue;
		FString Kind = P.Name; int32 Cut; if (Kind.FindChar(TEXT('_'), Cut)) Kind.LeftInline(Cut); Kinds.AddUnique(Kind);
	}
	for (const FDsPlace& P : M->Dummies) { const FString Model = P.Name.Left(5); if (Model.Len() < 5 || Model == TEXT("c0000")) continue; if (P.Ent > 0 && M->Enemies.ContainsByPredicate([&P](const FDsPlace& Q) { return Q.Ent == P.Ent; })) continue; Kinds.AddUnique(Model); }
	GDsPreload = Fi->Preload(Kinds);
}

static bool DsFarOff(const UWorld* W, const FVector& At) { const APlayerController* PC = W->GetFirstPlayerController(); const APawn* P = PC ? PC->GetPawn() : nullptr; return P && FVector::Dist(P->GetActorLocation(), At) > 7500; }

bool ADsWorld::SpawnEnemies()
{
	const FString Map = Ds::MapName(GetWorld());
	const FDsMapData* M = Ds::Maps.Find(Map); if (!M) { UE_LOG(LogTemp, Warning, TEXT("Ds: no map data for '%s'"), *Map); return true; }
	for (; OutAt < M->Enemies.Num(); ++OutAt)
	{
		if (OutFull()) return false; const FDsPlace& P = M->Enemies[OutAt]; if (P.Name.IsEmpty() || P.Npc == 0) continue;
		const FDsNpc* N = Ds::Npc.Find(P.Npc); if (!N) continue;

		if (P.Talk > 0) continue;
		if (P.Name.StartsWith(TEXT("c0000"))) continue;
		FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		ADsEnemy* E = GetWorld()->SpawnActor<ADsEnemy>(P.Pos + FVector(0, 0, N->H * 50 + 5), FRotator(0, P.Yaw, 0), Sp);

		FString Kind = P.Name; int32 Cut; if (Kind.FindChar(TEXT('_'), Cut)) Kind.LeftInline(Cut);
		if (E) { E->Ent = P.Ent; const bool bFar = DsFarOff(GetWorld(), P.Pos); if (bFar) E->Unseen(true); E->Init(Kind, P.Npc, P.Pos, P.Yaw); if (bFar) { E->Unseen(true); E->Sleep = 0.001f;   } E->Team0 = E->Team; if (P.Stay > 0) E->EventStay = P.Stay; Enemies.Add(E); }
	}
	UE_LOG(LogTemp, Display, TEXT("Ds: spawned %d enemies in %s"), Enemies.Num(), *Map);

	UDsFiles* Fi = UDsFiles::Get(this); int32 Stood = 0;
	if (Fi) for (const FDsPlace& P : M->Dummies)
	{
		const FString Model = P.Name.Left(5); if (Model.Len() < 5 || Model == TEXT("c0000")) continue;
		if (P.Ent > 0 && M->Enemies.ContainsByPredicate([&P](const FDsPlace& Q) { return Q.Ent == P.Ent; })) continue;
		USkeletalMesh* Mesh = Fi->Skin(Model, Model + TEXT("_moves")); const TMap<int32, TObjectPtr<UAnimSequence>>& Cl = Fi->Clips(Model); const TObjectPtr<UAnimSequence>* Idle = Cl.Find(9010); if (!Idle || !*Idle) Idle = Cl.Find(0);
		if (!Mesh || !Idle || !*Idle) { UE_LOG(LogTemp, Warning, TEXT("Ds: dummy %s: model or idle missing"), *P.Name); continue; }
		ASkeletalMeshActor* D = GetWorld()->SpawnActor<ASkeletalMeshActor>(P.Pos, FRotator(0, P.Yaw + 90, 0)); if (!D) continue;
		USkeletalMeshComponent* K = D->GetSkeletalMeshComponent(); K->SetSkeletalMesh(Mesh); Fi->ApplyMaterials(K); K->SetCollisionEnabled(ECollisionEnabled::NoCollision); K->PlayAnimation(Idle->Get(), true);
		TWeakObjectPtr<ASkeletalMeshActor> W = D; FTimerHandle H;
		GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(D, [W]() { if (W.IsValid()) W->SetActorHiddenInGame(ADsFilm::Dark(W->GetWorld()) >= 0); }), 0.1f, true); ++Stood;
	}
	if (M->Dummies.Num()) UE_LOG(LogTemp, Display, TEXT("Ds: %d of %d dummy bodies stand in %s"), Stood, M->Dummies.Num(), *Map); return true;
}

void ADsWorld::SpawnBloodstain()
{
	if (Ds::Save.StainSouls > 0 && Ds::Save.StainMap == Ds::MapName(GetWorld()))
	{
		FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ADsPickup* PU = GetWorld()->SpawnActor<ADsPickup>(Ds::Save.StainPos + FVector(0, 0, 30), FRotator::ZeroRotator, Sp);
		if (PU) { PU->Cat = DsNone; PU->ItemId = 0; PU->Num = Ds::Save.StainSouls; PU->Tag = TEXT("bloodstain"); }
	}
}

void ADsWorld::Drop(UWorld* W, int32 Cat, int32 Id, int32 Num, const FVector& Pos, int32 Rar)
{
	if (!W) return;
	FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ADsPickup* PU = W->SpawnActor<ADsPickup>(Pos + FVector(FMath::RandRange(-40.f, 40.f), FMath::RandRange(-40.f, 40.f), 50), FRotator::ZeroRotator, Sp);
	if (PU) { PU->Cat = Cat; PU->ItemId = Id; PU->Num = Num; PU->Rar = Rar; }
}

bool ADsWorld::SetOut(double Slice)
{
	static const TCHAR* const Names[] = { TEXT("creatures"), TEXT("bodies"), TEXT("finds"), TEXT("people"), TEXT("breakable things"), TEXT("things"), TEXT("script") };
	UWorld* W = GetWorld(); const FString Map = Ds::MapName(W); bSpawned = true; OutEnd = Slice > 0 ? FPlatformTime::Seconds() + Slice : 0;
	while (OutStep < 7)
	{
		const double T0 = FPlatformTime::Seconds(); bool bDone = true;
		switch (OutStep)
		{
		case 0: bDone = SpawnEnemies(); break;
		case 1: bDone = SpawnBodies(); break;
		case 2: bDone = SpawnTreasure(); if (bDone) SpawnBloodstain(); break;
		case 3: SpawnNPCs(); break;
		case 4: if (ADsBreak* V = W->SpawnActor<ADsBreak>()) if (!V->Begin(Map)) V->Destroy(); break;
		case 5: if (!OutEv.IsValid()) OutEv = W->SpawnActor<ADsEvents>(); if (ADsEvents* V = OutEv.Get()) bDone = V->Things(Map, [this] { return OutFull(); }); break;
		default: if (ADsEvents* V = OutEv.Get()) if (!V->Begin(Map)) V->Destroy(); break;
		}
		OutT += FPlatformTime::Seconds() - T0; if (!bDone) return false;
		OutTold += FString::Printf(TEXT(" %s %.2f s"), Names[OutStep], OutT); OutT = 0; OutAt = 0; ++OutStep; if (OutStep < 7 && OutFull()) return false;
	}
	if (bStones && DsStonesNow) DsStonesNow(); GDsPreload.Reset();   ADsTour::Maybe(W); DsAgain::Laid(W, OutTold); return true;
}

static void DsDust(UWorld* W)
{
	const ADsLook* Lk = nullptr; for (TActorIterator<ADsLook> I(W); I; ++I) { Lk = *I; break; } const bool bAll = Lk && Lk->Trial(TEXT("bodymarks")) <= 0;
	const APlayerController* PC = W->GetFirstPlayerController(); const APawn* P = PC ? PC->GetPawn() : nullptr; const FVector Me = P ? P->GetActorLocation() : PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	struct FMark { FTransform T; FVector H; }; TArray<FMark, TInlineAllocator<64>> Ms;
	if (!bAll)
	{
		static TMap<FObjectKey, bool> Lands; if (Lands.Num() > 5000) Lands.Reset();
		TArray<UObject*> Os; GetObjectsOfClass(UDecalComponent::StaticClass(), Os, true, RF_ClassDefaultObject, EInternalObjectFlags::Garbage);
		for (UObject* O : Os)
		{
			const UDecalComponent* D = static_cast<const UDecalComponent*>(O); if (!D->IsRegistered() || D->GetWorld() != W) continue; UMaterialInterface* M = D->GetDecalMaterial(); if (!M) continue;
			const FObjectKey K(M); const bool* B = Lands.Find(K); if (!B) { const UMaterial* Q = M->GetMaterial(); const FString N = Q ? Q->GetName() : FString(); B = &Lands.Add(K, (!N.StartsWith(TEXT("M_dcl_")) || N.EndsWith(TEXT("_keepn"))) && N != TEXT("M_slime")); }
			if (*B) Ms.Add({ D->GetComponentTransform(), D->DecalSize });
		}
	}
	auto Marked = [&](const FBoxSphereBounds& B, bool bNow)
	{
		if (bAll) return true; const double R = B.SphereRadius; if (FVector::Dist(B.Origin, Me) - R < (bNow ? 1600 : 1200)) return true; const double More = bNow ? 250 : 150;
		for (const FMark& M : Ms)
		{
			const FVector Sc = M.T.GetScale3D().GetAbs(), Q = M.T.GetRotation().UnrotateVector(B.Origin - M.T.GetLocation()).GetAbs() - M.H * Sc; if (FVector(FMath::Max(Q.X, 0.0), FMath::Max(Q.Y, 0.0), FMath::Max(Q.Z, 0.0)).SizeSquared() < FMath::Square(R + More)) return true;
		}
		return false;
	};
	auto Clean = [&](AActor* A)
	{
		TInlineComponentArray<UMeshComponent*> C(A);
		for (UMeshComponent* M : C)
		{
			if (M->GetGenerateOverlapEvents()) M->SetGenerateOverlapEvents(false); if (!M->IsRegistered()) continue;
			const bool b = Marked(M->Bounds, M->bRenderCustomDepth); if (M->CustomDepthStencilValue != 1) M->SetCustomDepthStencilValue(1); if (M->bRenderCustomDepth != b) M->SetRenderCustomDepth(b); if (M->bReceivesDecals != b) M->SetReceivesDecals(b);
		}
	};
	for (TActorIterator<ADsFighter> I(W); I; ++I) Clean(*I); for (TActorIterator<ADsObj> I(W); I; ++I) Clean(*I); for (TActorIterator<ADsDebris> I(W); I; ++I) Clean(*I);
}

void ADsWorld::Tick(float Dt)
{
	Super::Tick(Dt);

	if ((Dusted -= GetWorld()->DeltaRealTimeSeconds) <= 0) { Dusted = 0.5f; DsDust(GetWorld()); }
	if (!bSpawned && GetWorld()->GetTimeSeconds() > 0.5f) SetOut(0);

	const APlayerController* PC = GetWorld()->GetFirstPlayerController(); const APawn* P = PC ? PC->GetPawn() : nullptr; if (!P) return;
	for (ADsEnemy* E : Enemies)
	{
		if (!E || !IsValid(E) || E->bDead || E->bAway) continue;
		if (!E->IsActorTickEnabled() && (FVector::Dist(P->GetActorLocation(), E->GetActorLocation()) / 100 < 65 || (DsOnline::Hosts() && DsOnline::Nearest(E->GetActorLocation()) < 65)))
		{
			E->SetActorTickEnabled(true); E->Unseen(false); E->GetCharacterMovement()->SetComponentTickEnabled(true); E->Sleep = 0;
		}
	}

	ADsPlayer* Pl = Cast<ADsPlayer>(const_cast<APawn*>(P)); if (Pl) Interact(Pl, PC);

}
static bool DsReach(const UWorld* W, const FVector& Me, const ADsPickup* U, const FCollisionQueryParams& Q)
{
	const FVector To = U->Use.IsZero() ? U->GetActorLocation() : U->Use;
	for (const float From : { 40.f, -30.f }) for (const float Up : { 15.f, 60.f }) { FHitResult H; const FVector A = Me + FVector(0, 0, From), B = To + FVector(0, 0, Up); if (!W->LineTraceSingleByChannel(H, A, B, ECC_Visibility, Q) || FVector::Dist(H.ImpactPoint, B) < 22) return true; }
	return false;
}
static bool DsReach(const ADsPlayer* P, const ADsPickup* U)
{
	FCollisionQueryParams Q(NAME_None, false, P); Q.AddIgnoredActor(U); for (const auto& F : ADsFighter::All()) if (F.IsValid()) Q.AddIgnoredActor(F.Get());
	return DsReach(P->GetWorld(), P->GetActorLocation(), U, Q);
}
#if !UE_BUILD_SHIPPING
static void DsReachAll(const ADsPlayer* P)
{
	static double Next = 0; UWorld* W = P->GetWorld(); if (!FParse::Param(FCommandLine::Get(), TEXT("FarLog")) || W->GetTimeSeconds() < 6 || Next > 0) return; Next = 1; int32 N = 0, Bad = 0;
	for (TActorIterator<ADsPickup> It(W); It; ++It)
	{
		if (It->bOff) continue; ++N; FCollisionQueryParams Q(NAME_None, false, P); Q.AddIgnoredActor(*It); for (const auto& F : ADsFighter::All()) if (F.IsValid()) Q.AddIgnoredActor(F.Get());
		const FVector To = It->Use.IsZero() ? It->GetActorLocation() : It->Use; int32 Stand = 0, See = 0;
		for (int32 K = 0; K < 48; ++K)
		{
			const float R = K < 16 ? 60 : K < 32 ? 100 : 140; const FVector D(FMath::Cos(K * PI / 8) * R, FMath::Sin(K * PI / 8) * R, 0); FHitResult H; if (!W->LineTraceSingleByChannel(H, To + D + FVector(0, 0, 90), To + D - FVector(0, 0, 220), ECC_Pawn, Q)) continue;
			const FVector Feet = H.ImpactPoint, Me = Feet + FVector(0, 0, 92); if ((It->Use.IsZero() ? FVector::Dist(To, Feet + FVector(0, 0, 40)) : FVector::Dist(To, Feet + FVector(0, 0, 5))) >= 170 || W->OverlapBlockingTestByChannel(Me, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(30, 80), Q)) continue; ++Stand; See += DsReach(W, Me, *It, Q);
		}
		if (!See) { ++Bad; UE_LOG(LogTemp, Display, TEXT("Ds: ITEMS %s at %s: %d places to stand, none reaches it"), *It->GetName(), *To.ToCompactString(), Stand); }
	}
	UE_LOG(LogTemp, Display, TEXT("Ds: ITEMS %d checked, %d out of reach"), N, Bad);
}
#else
static void DsReachAll(const ADsPlayer*) {}
#endif

void ADsWorld::Interact(ADsPlayer* P, const APlayerController* PC)
{
	const bool bYes = DsBind::Hit(PC, DsBind::EAct::Interact) || DsBind::Spare(PC, EKeys::SpaceBar) || DsBind::Spare(PC, EKeys::X) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left); P->Action.Empty(); if (P->bDead || P->bMenu || P->bHeld || ADsTalk::JustLetGo(GetWorld())) { P->Reading = 0; return; }
	DsReachAll(P); const FVector L = P->GetActorLocation(), Feet = L - FVector(0, 0, 90); double Best = 1e9; ADsMessage* M = nullptr; ADsFog* F = nullptr; ADsPickup* U = nullptr;
	for (TActorIterator<ADsMessage> It(GetWorld()); It; ++It) { const double D = FVector::Dist(It->GetActorLocation(), Feet); if (D < 170 && D < Best) { Best = D; M = *It; } }
	if (P->Reading && (!M || M->Id != P->Reading)) P->Reading = 0;
	for (TActorIterator<ADsPickup> It(GetWorld()); It; ++It) { if (It->bOff) continue; const double D = It->Use.IsZero() ? FVector::Dist(It->GetActorLocation(), Feet + FVector(0, 0, 40)) : FVector::Dist(It->Use, Feet + FVector(0, 0, 5)); if (D < 170 && D < Best && DsReach(P, *It)) { Best = D; U = *It; M = nullptr; } }
	for (TActorIterator<ADsFog> It(GetWorld()); It; ++It)
	{
		if (It->bGone || It->bScript || (It->bStay && It->bPassed)) continue; const FVector V = L - It->GetActorLocation(); const double D = FMath::Abs(V | It->GetActorForwardVector()), S = FMath::Abs(V | It->GetActorRightVector());
		if (D < 150 && S < It->Wide / 2 + 30 && FMath::Abs(V.Z - 90) < 220) { if (U && Best < FMath::Max(D, 110.)) break; F = *It; M = nullptr; U = nullptr; break; }
	}
	if (DsOnline::Touch(P, bYes)) return; const bool bGuest = DsOnline::Guest(); if (bGuest) { U = nullptr; if (F && DsOnline::Side() > 1) F = nullptr; }
	if (Best > 60 && !bGuest && ADsTalk::Offer(GetWorld(), P, bYes)) return;
	if (ADsEvents* V = ADsEvents::Of(GetWorld())) if (Best > 60 && V->Offer(P, bYes)) return;
	if (F) { P->Action = DSW(8F221D69); if (bYes && !P->Busy()) F->Enter(P); }
	else if (U) { P->Action = U->Tag == TEXT("bloodstain") ? DSW(65C9DD90) : DSW(4754B25A); if (bYes && !P->Busy()) U->Take(P); }
	else if (M) { P->Action = DSW(4154A8E8); if (bYes) P->Reading = P->Reading ? 0 : M->Id; }
}

void ADsWorld::SpawnNPCs()
{
	const FString Map = Ds::MapName(GetWorld());
	const FDsMapData* M = Ds::Maps.Find(Map); if (!M) return;
	for (const FDsPlace& P : M->Enemies)
	{
		if (const FDsPerson* Q = Ds::Person(P.Ent, this))
		{

			FActorSpawnParameters Al; Al.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn; ADsEnemy* E = nullptr; const FVector At = P.Pos + FVector(0, 0, 95); const FRotator Ro(0, P.Yaw, 0);
			if (Q->bBody) { if (ADsPerson* V = GetWorld()->SpawnActor<ADsPerson>(At, Ro, Al)) { V->Become(P.Ent, P.Pos, P.Yaw); E = V; } }
			else if (ADsEnemy* V = GetWorld()->SpawnActor<ADsEnemy>(At, Ro, Al)) { V->Ent = P.Ent; const bool bSeller = P.Name.StartsWith(TEXT("c2005"));   const FString Cr = !bSeller && P.Name.StartsWith(TEXT("c")) && !P.Name.StartsWith(TEXT("c0000")) ? P.Name.Left(5) : FString(TEXT("c2000")); V->Init(Cr, P.Npc, P.Pos, P.Yaw); if (Cr == TEXT("c2000")) V->Seller(); V->Team = V->Team0 = Q->Team; V->bPerson = true; V->EventStay = Q->Stay; V->EventFlinch = Q->Flinch; E = V; }
			if (E) { if (DsFarOff(GetWorld(), P.Pos)) { E->Unseen(true); E->Sleep = 0.001f; } Enemies.Add(E); if (Q->Talk > 0) if (ADsTalk* T = GetWorld()->SpawnActor<ADsTalk>()) if (!T->Begin(Q->Talk, E)) T->Destroy(); } continue;
		}
		if (P.Talk <= 0) continue;
		FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		const int32 CId = P.Npc / 100;
		if (P.Npc == 7130 || CId == 7131 || CId == 7130)
		{
			ADsSmith* S = GetWorld()->SpawnActor<ADsSmith>(P.Pos + FVector(0, 0, 100), FRotator(0, P.Yaw, 0), Sp);
			if (S) { S->NpcId = P.Npc; UE_LOG(LogTemp, Display, TEXT("Ds: placed Boldwin at %s"), *P.Pos.ToString()); }
		}
		else if (P.Npc == 7150 || CId == 7150)
		{
			ADsMaiden* Mai = GetWorld()->SpawnActor<ADsMaiden>(P.Pos + FVector(0, 0, 100), FRotator(0, P.Yaw, 0), Sp);
			if (Mai) { Mai->NpcId = P.Npc; UE_LOG(LogTemp, Display, TEXT("Ds: placed Maiden in Black at %s"), *P.Pos.ToString()); }
		}
		else if (P.Npc == 15 && P.Talk == 611)
		{
			ADsThomas* Th = GetWorld()->SpawnActor<ADsThomas>(P.Pos + FVector(0, 0, 100), FRotator(0, P.Yaw, 0), Sp);
			if (Th) UE_LOG(LogTemp, Display, TEXT("Ds: placed Stockpile Thomas at %s"), *P.Pos.ToString());
		}
	}
}
