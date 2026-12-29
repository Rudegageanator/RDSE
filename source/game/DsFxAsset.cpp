#include "DsFxAsset.h"
#include "DsField.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Components/BillboardComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"
#include "Engine/Engine.h"
#include "UObject/UObjectIterator.h"

static FString DsFxEditsPath() { return FPaths::ProjectContentDir() / TEXT("Ds/Data/fx_edits.txt"); }

bool UDsFxAsset::IsOriginal() const
{
	return Size == 1 && Tint.Equals(FLinearColor::White) && Brightness == 1 && Opacity == 1 && Count == 1 && Life == 1;
}

void UDsFxAsset::SaveEdit() const
{
	if (Effect.IsEmpty()) return;
	TArray<FString> L; FFileHelper::LoadFileToStringArray(L, *DsFxEditsPath());
	L.RemoveAll([this](const FString& S) { TArray<FString> W; S.ParseIntoArrayWS(W); return W.Num() && W[0] == Effect; });
	if (!IsOriginal()) L.Add(FString::Printf(TEXT("%s %g %g %g %g %g %g %g %g"), *Effect, Size, Tint.R, Tint.G, Tint.B, Brightness, Opacity, Count, Life));
	FFileHelper::SaveStringArrayToFile(L, *DsFxEditsPath());
}

void UDsFxAsset::ResetToOriginal()
{
	Modify(); Size = Brightness = Opacity = Count = Life = 1; Tint = FLinearColor::White; SaveEdit();
}

#if WITH_EDITOR
void UDsFxAsset::PostEditChangeProperty(FPropertyChangedEvent& E)
{
	Super::PostEditChangeProperty(E); SaveEdit();
}
#endif

ADsFxPreview::ADsFxPreview()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Icon = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Icon"));
	if (Icon) { Icon->SetupAttachment(RootComponent); Icon->bIsScreenSizeScaled = true; }
}

void ADsFxPreview::BeginPlay()
{
	Super::BeginPlay();

	if (!ADsField::Of(this)) if (ADsField* F = GetWorld()->SpawnActor<ADsField>()) F->Init(TEXT("Preview"));
	Wait = 0.2f;
}

void ADsFxPreview::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!Effect || Effect->Effect.IsEmpty() || (Wait -= Dt) > 0) return;
	Wait = Every; if (Nr) ADsField::End(this, Nr);
	USkeletalMeshComponent* Body = nullptr;
	if (bOnPlayer) if (ACharacter* Ch = UGameplayStatics::GetPlayerCharacter(this, 0)) Body = Ch->GetMesh();
	if (bOnPlayer && !Body) { UE_LOG(LogTemp, Warning, TEXT("Ds: preview: no player (use Play, not Simulate)")); return; }
	Nr = Body ? ADsField::Play(this, Effect->Effect, Body->GetSocketLocation(Bone), Body->GetSocketRotation(Bone), Body, Bone) : ADsField::Play(this, Effect->Effect, GetActorLocation(), GetActorRotation());
	if (!Nr) UE_LOG(LogTemp, Warning, TEXT("Ds: preview %s did not start (too far from the eye, or not an effect the game knows)"), *Effect->Effect);
}

static int32 GDsFxLast = 0;
static FAutoConsoleCommandWithWorldAndArgs GDsFxCmd(TEXT("ds.fx"), TEXT("ds.fx <effect name> [body point, default pelvis]: plays an original effect on the player"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
	{
		if (!W || !A.Num()) return; ACharacter* Ch = UGameplayStatics::GetPlayerCharacter(W, 0); if (!Ch) { UE_LOG(LogTemp, Warning, TEXT("Ds: ds.fx: no player")); return; }
		if (!ADsField::Of(Ch)) if (ADsField* F = W->SpawnActor<ADsField>()) F->Init(TEXT("Preview"));
		FString N = A[0]; N.RemoveFromStart(TEXT("FX_")); const FName B = A.Num() > 1 ? FName(*A[1]) : FName(TEXT("pelvis")); USkeletalMeshComponent* M = Ch->GetMesh();
		GDsFxLast = ADsField::Play(Ch, N, M->GetSocketLocation(B), M->GetSocketRotation(B), M, B);
		UE_LOG(LogTemp, Display, TEXT("Ds: ds.fx %s on %s: %s"), *N, *B.ToString(), GDsFxLast ? TEXT("started") : TEXT("not started (unknown name?)"));
	}));
static FAutoConsoleCommandWithWorld GDsFxStop(TEXT("ds.fxstop"), TEXT("ends the effect ds.fx started last"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* W) { if (W && GDsFxLast) if (ACharacter* Ch = UGameplayStatics::GetPlayerCharacter(W, 0)) ADsField::End(Ch, GDsFxLast); }));
