#include "NexusSeal.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

ANexusSeal::ANexusSeal()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	auto Make = [this](const FName& Name)
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(RootComponent);
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		return C;
	};
	Water = Make(TEXT("Water"));
	for (int32 i = 0; i < NumRings; ++i) Rings.Add(Make(*FString::Printf(TEXT("Ring%d"), i)));
}

void ANexusSeal::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Water->SetStaticMesh(WaterMesh);
	Water->SetRelativeLocation(WaterOffset);
	if (WaterMaterial) Water->SetMaterial(0, WaterMaterial);
	for (int32 i = 0; i < Rings.Num(); ++i)
	{
		if (!Rings[i]) continue;
		Rings[i]->SetStaticMesh(RingMeshes.IsValidIndex(i) ? RingMeshes[i].Get() : nullptr);

		if (RingPivots.IsValidIndex(i)) Rings[i]->SetRelativeLocation(RingPivots[i] + FVector(0, 0, 0.15 * i));
	}
}

void ANexusSeal::BeginPlay()
{
	Super::BeginPlay();
	Height.Init(0, N * N); Speed.Init(0, N * N); Inside.Init(0, N * N);
	for (int32 y = 1; y < N - 1; ++y) for (int32 x = 1; x < N - 1; ++x)
		Inside[y * N + x] = FVector2D(x + 0.5 - N / 2, y + 0.5 - N / 2).Size() * Cell() < Radius;
	if (!WaterMaterial) WaterMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ds/clean/M_seal_water.M_seal_water"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!WaterMaterial) return;
	Mid = Water->CreateDynamicMaterialInstance(0, WaterMaterial); { const FVector At = GetActorLocation(); Mid->SetVectorParameterValue(TEXT("Seat"), FLinearColor(At.X, At.Y, 2 * Radius * 1.02f, 0)); }
	WaveTex = UTexture2D::CreateTransient(N, N, PF_A32B32G32R32F);
	WaveTex->SRGB = false; WaveTex->Filter = TF_Bilinear; WaveTex->AddressX = WaveTex->AddressY = TA_Clamp;
	WaveTex->UpdateResource();
	Mid->SetTextureParameterValue(TEXT("Wave"), WaveTex);

	for (UStaticMeshComponent* Ring : Rings) for (int32 m = 0; Ring && m < Ring->GetNumMaterials(); ++m)
		if (UMaterialInstanceDynamic* D = Ring->CreateDynamicMaterialInstance(m)) D->SetTextureParameterValue(TEXT("Wave"), WaveTex);
}

void ANexusSeal::Push(const FVector2D& Local, float Size, float Amount)
{
	const double C = Cell(); const int32 R = FMath::CeilToInt(Size * 3 / C);
	const int32 X = FMath::FloorToInt(Local.X / C + N / 2), Y = FMath::FloorToInt(Local.Y / C + N / 2);
	for (int32 y = FMath::Max(1, Y - R); y <= FMath::Min(N - 2, Y + R); ++y) for (int32 x = FMath::Max(1, X - R); x <= FMath::Min(N - 2, X + R); ++x)
	{
		if (!Inside[y * N + x]) continue;
		const double D = (FVector2D((x + 0.5 - N / 2) * C, (y + 0.5 - N / 2) * C) - Local).SizeSquared() / (Size * Size);
		Height[y * N + x] -= Amount * (1 - D) * FMath::Exp(-D);
	}
}

void ANexusSeal::Step()
{
	const float K = FMath::Square(WaveSpeed * StepTime / Cell()), Keep = FMath::Exp(-Damping * StepTime);
	for (int32 y = 1; y < N - 1; ++y) for (int32 x = 1; x < N - 1; ++x)
	{
		const int32 i = y * N + x; if (!Inside[i]) continue;
		const float H = Height[i]; auto At = [&](int32 j) { return Inside[j] ? Height[j] : H; };
		Speed[i] = (Speed[i] + K * (At(i - 1) + At(i + 1) + At(i - N) + At(i + N) - 4 * H)) * Keep;
	}
	for (int32 i = 0; i < N * N; ++i) if (Inside[i]) Height[i] += Speed[i];
}

void ANexusSeal::Upload()
{
	if (!WaveTex) return;
	FLinearColor* Out = new FLinearColor[N * N]; const float S = 1.f / (2 * Cell());
	for (int32 y = 0; y < N; ++y) for (int32 x = 0; x < N; ++x)
	{
		const int32 i = y * N + x; if (!Inside[i]) { Out[i] = FLinearColor(0, 0, 0, 0); continue; }
		const float H = Height[i]; auto At = [&](int32 j) { return Inside[j] ? Height[j] : H; };
		Out[i] = FLinearColor((At(i + 1) - At(i - 1)) * S, (At(i + N) - At(i - N)) * S, H, 0);
	}
	FUpdateTextureRegion2D* Reg = new FUpdateTextureRegion2D(0, 0, 0, 0, N, N);
	WaveTex->UpdateTextureRegions(0, 1, Reg, N * sizeof(FLinearColor), sizeof(FLinearColor), reinterpret_cast<uint8*>(Out),
		[](uint8* Data, const FUpdateTextureRegion2D* R) { delete[] reinterpret_cast<FLinearColor*>(Data); delete R; });
}

void ANexusSeal::Tick(float Dt)
{
	Super::Tick(Dt);
	const double Now = GetWorld()->GetTimeSeconds();
	for (int32 i = 0; i < Rings.Num(); ++i)
		if (Rings[i] && RingTurns.IsValidIndex(i)) Rings[i]->SetRelativeRotation(FRotator(0, FMath::Fmod(Now / 120.0 * RingTurns[i], 1.0) * 360.0, 0));
	if (!Mid || Height.Num() != N * N) return;
	Mid->SetScalarParameterValue(TEXT("Now"), Now);

	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (const APawn* Pawn = PC ? PC->GetPawn() : nullptr)
	{
		FVector Centre, Extent; Pawn->GetActorBounds(true, Centre, Extent);
		const FVector2D P(Centre.X - GetActorLocation().X, Centre.Y - GetActorLocation().Y);
		const bool bOn = P.Size() < Radius && FMath::Abs(Centre.Z - Extent.Z - GetActorLocation().Z) < 15.0;
		if (bOn && !bWasOn) { Push(P, 20, 9.0f); Last = P; UE_LOG(LogTemp, Display, TEXT("NexusSeal: stepped on the water")); }
		else if (bOn && FVector2D::Distance(P, Last) > StepLength) { Push(P, 14, 6.0f); Last = P; }
		bWasOn = bOn;
	}

	static const bool bTest = FParse::Param(FCommandLine::Get(), TEXT("SealTest"));
	if (bTest)
	{
		const double A = Now * 0.9; const FVector2D P(FMath::Cos(A) * 250, FMath::Sin(A) * 250);
		if (FVector2D::Distance(P, Last) > StepLength) { Push(P, 14, 6.0f); Last = P; }
	}
	Pending = FMath::Min(Pending + Dt, 8 * StepTime);
	while (Pending >= StepTime) { Step(); Pending -= StepTime; }
	Upload();
}
