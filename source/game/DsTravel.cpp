#include "DsTravel.h"
#include "DsCleanLib.h"
#include "DsFxRun.h"
#include "Misc/Paths.h"
#include "DsFogPage.h"
#include "DsSound.h"
#include "DsData.h"
#include "DsHud.h"
#include "DsPlayer.h"
#include "DsTables.h"
#include "DsWords.h"
#include "DsWorld.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "Engine/StaticMesh.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"

ADsArchstone::ADsArchstone() { RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); }

ADsMode::ADsMode()
{
	DefaultPawnClass = ADsPlayer::StaticClass();
	HUDClass = ADsHud::StaticClass();
}

FName ADsMode::ArriveAt = NAME_None; int32 ADsMode::Back = 0; FVector ADsMode::BackAt = FVector::ZeroVector; float ADsMode::BackYaw = 0;
void ADsMode::GoBack(ADsPlayer* P, bool bLift)
{
	static FVector Was; static FRotator WasR; if (!P || Back == 0) return; auto Put = [P](const FVector& At, const FRotator& R) { P->GetCharacterMovement()->StopMovementImmediately(); P->SetActorLocationAndRotation(At, R, false, nullptr, ETeleportType::TeleportPhysics); if (AController* C = P->GetController()) C->SetControlRotation(R); };
	if (Back == 1) { Back = 2; Was = P->GetActorLocation(); WasR = FRotator(0, P->GetActorRotation().Yaw, 0); Put(BackAt + FVector(0, 0, 3), FRotator(0, BackYaw, 0)); }
	if (!bLift) return;
	Back = 0; FHitResult H; const FCollisionQueryParams Q(NAME_None, false, P); const float Half = P->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();

	const bool b = P->GetWorld()->SweepSingleByChannel(H, BackAt + FVector(0, 0, 5), BackAt - FVector(0, 0, 250), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(30, Half - 2), Q);
	if (b) Put(H.bStartPenetrating ? BackAt + FVector(0, 0, 3) : H.Location + FVector(0, 0, 4), FRotator(0, BackYaw, 0)); else Put(Was, WasR);
	UE_LOG(LogTemp, Display, TEXT("Ds: goes on at %s%s"), *P->GetActorLocation().ToCompactString(), b ? TEXT("") : TEXT(" (no floor at the kept place: the arrival point)"));
}
static const int32 HallFlag = 14160;

void ADsArchstone::Build(bool bShow)
{

	struct FPart { const TCHAR* Mesh; FVector X, Y, Z, At; }; const FPart L[] = {
		{ TEXT("/Game/Boletaria/SM/o0301_archstone_neutral/o0301_archstone_neutral/StaticMeshes/o0301_archstone_neutral.o0301_archstone_neutral"), FVector(-0.06759, -0.99303, -0.09653), FVector(-0.81915, 0, 0.57358), FVector(-0.56958, 0.11784, -0.81345), FVector::ZeroVector },
		{ TEXT("/Game/Boletaria/SM/o0400_archsword/o0400_archsword/StaticMeshes/o0400_archsword.o0400_archsword"), FVector(0.93969, 0, 0.34202), FVector(-0.05939, 0.98481, 0.16318), FVector(-0.33682, -0.17365, 0.92542), FVector(-10.7, 12.2, 3.0) } };
	auto V = [](const FVector& A) { return FVector(A.X, A.Z, A.Y); };
	for (const FPart& Q : L)
	{
		UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, Q.Mesh); if (!M) { UE_LOG(LogTemp, Warning, TEXT("Ds: archstone part missing: %s"), Q.Mesh); continue; }
		DsCleanLib::Bodies({ M }); UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this); C->SetupAttachment(RootComponent); C->SetStaticMesh(M); C->RegisterComponent(); C->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		C->SetRelativeLocationAndRotation(Q.At, UKismetMathLibrary::MakeRotationFromAxes(V(Q.X), V(Q.Z), V(Q.Y))); Parts.Add(C);
	}
	Show(bShow);
}

double ADsArchstone::Gap(const FVector& P, const FVector& Look) const
{
	if (bPoint) { const FVector D = P - GetActorLocation(); return D.Size2D() <= Reach && FMath::Abs(D.Z) < 220 && (Look.IsNearlyZero() || (Look.GetSafeNormal2D() | GetActorForwardVector()) > 0) ? D.Size2D() * 0.5 : 1e9; } double Best = TNumericLimits<double>::Max(); for (const auto& C : Parts) if (C && C->IsVisible()) Best = FMath::Min(Best, FMath::Sqrt(C->Bounds.GetBox().ComputeSquaredDistanceToPoint(P))); return Best < TNumericLimits<double>::Max() ? Best : FMath::Max(0.0, FVector::Dist(GetActorLocation(), P) - 100.0);
}

void ADsArchstone::Show(bool b)
{
	bShown = b; for (UStaticMeshComponent* C : Parts) { C->SetVisibility(b); C->SetCollisionEnabled(b ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision); }
}

bool ADsMode::Spot(const UWorld* W, FName Name, FVector& At, float& Yaw)
{
	auto Read = [&At, &Yaw](const FString& N) { for (const TArray<FString>& R : DsTables::Rows(TEXT("arrive.txt"))) if (R.Num() > 4 && R[0] == N) { At = DsTables::V(R, 1) + FVector(0, 0, 100); Yaw = DsTables::F(R, 4); return true; } return false; };
	const FString N = Name.ToString(), Here = Ds::MapName(W);
	if (Here == TEXT("Tutorial") && (N == TEXT("m08_01_start") || N == TEXT("m08_00_start")) && Read(N)) { if (N == TEXT("m08_00_start")) Yaw = 30.37f;   return true; }
	if (Here == TEXT("Nexus") && N.StartsWith(TEXT("nexus_")) && Read(N)) return true;
	for (TActorIterator<APlayerStart> It(W); It; ++It) if (It->PlayerStartTag == Name) { At = It->GetActorLocation(); Yaw = It->GetActorRotation().Yaw; return true; }
	int32 Pl = -1; if (N == TEXT("1-1_start")) Pl = 0; else if (N == TEXT("1-2_stone")) Pl = 1; else if (N == TEXT("1-3_stone")) Pl = 2; else if (N.StartsWith(TEXT("place_"))) Pl = FCString::Atoi(*N.Mid(6));
	return Pl >= 0 && PlaceLevel(Pl).ToString() == Here && Read(FString::Printf(TEXT("place_%d"), Pl));
}

FName ADsMode::PlaceLevel(int32 Place)
{
	if (Place < 0 || Place > 20) return NAME_None;
	static const TCHAR* World[5] = { TEXT("Boletaria"), TEXT("Stonefang"), TEXT("Latria"), TEXT("Storms"), TEXT("Valley") };
	return World[Place < 5 ? 0 : (Place - 5) / 4 + 1];
}

void ADsMode::Names(const UWorld* W, FString& World, FString& Part)
{

	static const TCHAR* Worlds[5] = { DSW(7EEE194A), DSW(7AEE12FE), DSW(7CEE1624), DSW(7DEE17B7), DSW(7BEE1491) };
	static const TCHAR* Parts[21] = { DSW(D610C279), DSW(D310BDC0), DSW(D410BF53), DSW(D910C732), DSW(DA10C8C5), DSW(12997705), DSW(0F99724C), DSW(109973DF), DSW(0D996F26),
		DSW(347D5A6F), DSW(357D5C02), DSW(367D5D95), DSW(2F7D5290), DSW(53E559FE), DSW(52E5586B), DSW(51E556D8), DSW(58E561DD), DSW(B114BD74), DSW(B414C22D), DSW(B314C09A), DSW(AE14B8BB) };
	const FString M = Ds::MapName(W); World.Reset(); Part = Ds::PlaceName(M); const APlayerController* C = W ? W->GetFirstPlayerController() : nullptr; const APawn* P = C ? C->GetPawn() : nullptr; if (!P) return;
	int32 Pl = -1; double Best = TNumericLimits<double>::Max();
	for (int32 i = 0; i < 21; ++i) { FVector At; float Yaw = 0; if (PlaceLevel(i).ToString() != M || !Spot(W, PlaceArrive(i), At, Yaw)) continue; const double D = FVector::DistSquared(At, P->GetActorLocation()); if (D < Best) { Best = D; Pl = i; } }
	if (Pl >= 0) { World = Worlds[Ds::WorldOf(M)]; Part = Parts[Pl]; }
}

void ADsMode::Land(ADsPlayer* P, FName Name)
{
	FVector At; float Yaw = 0; if (!P) return; if (!Spot(P->GetWorld(), Name, At, Yaw)) { UE_LOG(LogTemp, Error, TEXT("Ds: no arrival point '%s' in this map"), *Name.ToString()); return; }

	FHitResult H; FCollisionQueryParams Q(NAME_None, false, P); const float Half = P->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(); if (P->GetWorld()->LineTraceSingleByChannel(H, At + FVector(0, 0, 60), At - FVector(0, 0, 500), ECC_Visibility, Q)) At.Z = H.ImpactPoint.Z + Half + 4;
	P->GetCharacterMovement()->StopMovementImmediately(); P->SetActorLocationAndRotation(At, FRotator(0, Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics); if (AController* C = P->GetController()) C->SetControlRotation(FRotator(0, Yaw, 0));
	P->Lock = nullptr; P->Arrive();
	if (Name == TEXT("m08_01_start")) { ArriveAt = Name; Ds::Save.Flags.Add(HallFlag); Ds::Store(); }
	UE_LOG(LogTemp, Display, TEXT("Ds: arrived at %s, %s"), *Name.ToString(), *At.ToString());
}

void ADsMode::StartPlay()
{
	UWorld* W = GetWorld();

	static const TMap<FString, TArray<FString>> Join = {
		{ TEXT("Boletaria"), { TEXT("Boletaria12"), TEXT("Boletaria13"), TEXT("Boletaria14") } },
		{ TEXT("Stonefang"), { TEXT("Stonefang21"), TEXT("Stonefang22"), TEXT("Stonefang23") } },
		{ TEXT("Latria"), { TEXT("Latria31"), TEXT("Latria32"), TEXT("Latria33") } },
		{ TEXT("Storms"), { TEXT("Storms40"), TEXT("Storms41"), TEXT("Storms42"), TEXT("Storms43") } },
		{ TEXT("Valley"), { TEXT("Valley51"), TEXT("Valley52"), TEXT("Valley53") } },
		{ TEXT("Nexus"), { TEXT("NexusDeep") } } };
	ADsWorld::Preload(W);
	const TArray<FString>* Parts = W ? Join.Find(Ds::MapName(W)) : nullptr; FString Only; FParse::Value(FCommandLine::Get(), TEXT("OnlyPart="), Only);
	if (Parts && !(Ds::MapName(W) == TEXT("Boletaria") && FParse::Param(FCommandLine::Get(), TEXT("No12"))))
	{
		const double T0 = FPlatformTime::Seconds(); int32 N = 0; TArray<FString> Names;
		for (const FString& P : *Parts) if (Only.IsEmpty() || Only == P) { Names.Add(FString::Printf(TEXT("/Game/%s/%s"), *P, *P)); Names.Add(FString::Printf(TEXT("/Game/%s/%s_Vista"), *P, *P)); }
		for (const FString& Name : Names)
		{
			if (!FPackageName::DoesPackageExist(Name)) { UE_LOG(LogTemp, Warning, TEXT("Ds: %s is not there"), *Name); continue; }
			bool bOk = false; ULevelStreamingDynamic* L = ULevelStreamingDynamic::LoadLevelInstance(W, Name, FVector::ZeroVector, FRotator::ZeroRotator, bOk);
			if (L) { L->bShouldBlockOnLoad = true; L->SetShouldBeVisible(true); ++N; }
		}
		if (N) W->FlushLevelStreaming(EFlushLevelStreamingType::Full);
		UE_LOG(LogTemp, Display, TEXT("Ds: parts of %s joined on: %d maps, %.1f s"), *Ds::MapName(W), N, FPlatformTime::Seconds() - T0);
	}
	Super::StartPlay();
}

void ADsMode::InitGame(const FString& MapName, const FString& Options, FString& Error)
{
	static const TPair<const TCHAR*, int32> Ws[] = { { TEXT("Nexus"), 1 }, { TEXT("Boletaria"), 2 }, { TEXT("Storms"), 3 }, { TEXT("Latria"), 4 }, { TEXT("Valley"), 5 }, { TEXT("Stonefang"), 6 }, { TEXT("Tutorial"), 8 } };
	const FString M = Ds::MapName(GetWorld()); FDsFlags::World = 0; for (const auto& W : Ws) if (M.StartsWith(W.Key)) FDsFlags::World = W.Value; UE_LOG(LogTemp, Display, TEXT("Ds: %s has the flags of world %d"), *M, FDsFlags::World);
	Super::InitGame(MapName, Options, Error);
}

void ADsMode::BeginPlay()
{
	DsFogPage::Hook();
	Super::BeginPlay();

	if (FParse::Param(FCommandLine::Get(), TEXT("FxLive")) && GetWorld())
	{
		const FString Pk = TEXT("f3076_") + Ds::MapName(GetWorld());
		if (FPaths::DirectoryExists(FPaths::ProjectSavedDir() / TEXT("FxReplay") / Pk)) { DsFxRun::Live(TEXT("onlist")); DsFxRun::Live(Pk + TEXT(" world")); }
		else UE_LOG(LogTemp, Warning, TEXT("Ds: -FxLive: no effect pack %s"), *Pk);
	}

	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	GetWorld()->SpawnActor<ADsWorld>(FVector::ZeroVector, FRotator::ZeroRotator, P);
	GetWorld()->SpawnActor<ADsAmbience>(FVector::ZeroVector, FRotator::ZeroRotator, P);
}

AActor* ADsMode::ChoosePlayerStart_Implementation(AController* Player)
{
	if (Ds::MapName(GetWorld()) == TEXT("Tutorial"))
	{

		ArriveAt = Ds::Save.Flags.Contains(HallFlag) ? FName(TEXT("m08_01_start")) : NAME_None;
		FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; FVector At; float Yaw = 0; if (!Spot(GetWorld(), ArriveAt, At, Yaw)) Spot(GetWorld(), TEXT("m08_00_start"), At, Yaw);
		if (APlayerStart* S = GetWorld()->SpawnActor<APlayerStart>(At, FRotator(0, Yaw, 0), Sp)) return S;
	}

	{ FString A; if (ArriveAt.IsNone() && FParse::Value(FCommandLine::Get(), TEXT("ArriveAt="), A)) ArriveAt = FName(*A); }
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It) if (It->PlayerStartTag == ArriveAt) return *It;
	{ FVector At; float Yaw = 0; FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; if (!ArriveAt.IsNone() && Spot(GetWorld(), ArriveAt, At, Yaw)) if (APlayerStart* S = GetWorld()->SpawnActor<APlayerStart>(At, FRotator(0, Yaw, 0), Sp)) return S; }
	return Super::ChoosePlayerStart_Implementation(Player);
}
