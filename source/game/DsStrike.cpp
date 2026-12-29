#include "DsStrike.h"
#include "DsCleanBody.h"
#include "DsCleanLib.h"
#include "DsData.h"
#include "DsField.h"
#include "DsLook.h"
#include "DsPieces.h"
#include "DsSound.h"
#include "Animation/AnimSequence.h"
#include "Components/LocalLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/UObjectIterator.h"

FString UDsStrike::Key() const { return TEXT("strike_") + Ds::MapName(GetWorld()); }

void UDsStrike::OnWorldBeginPlay(UWorld& W)
{
	Super::OnWorldBeginPlay(W); TArray<FString> L; Things.Reset(); Step = 0;
	const FString File = FPaths::ProjectContentDir() / TEXT("Ds/Data") / (Key() + TEXT(".txt")); if (!FPaths::FileExists(File) || !FFileHelper::LoadFileToStringArray(L, *File)) return;
	for (const FString& S : L)
	{
		TArray<FString> P; S.ParseIntoArrayWS(P); if (P.Num() < 5) continue; int32 I = 1; auto F = [&]() { return P.IsValidIndex(I) ? FCString::Atod(*P[I++]) : 0.; }; auto V = [&]() { const double X = F(), Y = F(), Z = F(); return FVector(X, Y, Z); };
		auto Place = [&]() { const FVector At = V(); if (P.Num() < I + 9) return FTransform(At); const FVector X = V(), Y = V(), Z = V(); return FTransform(FMatrix(X.GetSafeNormal(), Y.GetSafeNormal(), Z.GetSafeNormal(), FVector::ZeroVector).ToQuat(), At); };
		const TCHAR K = P[0][0]; if (K == 'N') { FThing T; T.Kind = K; T.Name = S.Mid(2); Things.Add(T); continue; } if (K == 'B') { ++I; Box = Place(); Half = V(); Step = 1; continue; }
		FThing T; T.Kind = K; T.bHit = P[I++] == TEXT("hit"); T.Name = P[I++]; T.X = Place(); if (K == 'E') T.Size = FMath::Max(0.01, F()); Things.Add(T);
	}
}

USkeletalMeshComponent* UDsStrike::Top() const
{
	const FThing* A = Things.FindByPredicate([](const FThing& T) { return T.Kind == 'A'; }); if (!A) return nullptr;
	for (TObjectIterator<USkeletalMeshComponent> I; I; ++I) if (I->GetWorld() == GetWorld() && I->IsRegistered() && I->GetSkeletalMeshAsset() && I->GetSkeletalMeshAsset()->GetName().Contains(TEXT("tree_sos_top")) && FVector::DistSquared(I->GetComponentLocation(), A->X.GetLocation()) < 100) return *I;
	return nullptr;
}

void UDsStrike::Tree(const TCHAR* Clip, bool bLoop)
{
	USkeletalMeshComponent* K = Top(); UAnimSequence* Q = DsCleanBody::Load<UAnimSequence>(*FString::Printf(TEXT("/Game/Ds/prop/tree_sos_top/A_%s.A_%s"), Clip, Clip));
	if (!K || !Q) { UE_LOG(LogTemp, Warning, TEXT("Ds: STRIKE the tree has no move %s (%d)"), Clip, K != nullptr); return; }
	K->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPose; K->PlayAnimation(Q, bLoop);
}

bool UDsStrike::Burn()
{
	int32 Made = 0; USkeletalMeshComponent* K = Top(); if (!K) return false;
	const TArray<FName> Slots = K->GetMaterialSlotNames(); for (int32 i = 0; i < K->GetNumMaterials(); ++i)
	{
		const FString N = (Slots.IsValidIndex(i) ? Slots[i].ToString() : FString()).ToLower() + TEXT("_burnt"); if (UMaterialInterface* Hot = DsCleanLib::Surface(TEXT("/Game/Ds/MI/") + N + TEXT(".") + N)) { K->SetMaterial(i, Hot); ++Made; }
	}
	DsCleanLib::Stored(K);
	for (const FThing& T : Things)
	{
		if (T.Kind != 'G' || !T.Name.Contains(TEXT("bottom"))) continue; UStaticMesh* Hot = DsCleanLib::Thing(TEXT("/Game/Ds/things/tree_sos_01_bottom_burnt.tree_sos_01_bottom_burnt")); if (!Hot) break;
		for (TObjectIterator<UStaticMeshComponent> I; I; ++I)
		{
			if (I->GetWorld() != GetWorld() || !I->IsRegistered() || !I->GetStaticMesh() || FVector::DistSquared(I->GetComponentLocation(), T.X.GetLocation()) > 100 || UDsPieces::Named(I->GetStaticMesh()).ToString() != T.Name) continue;
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(I->GetOwner(), NAME_None, RF_Transient); C->SetMobility(I->Mobility); C->SetStaticMesh(Hot); C->SetupAttachment(*I); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->RegisterComponent(); DsCleanLib::Stored(C); UDsPieces::Copy(*I, C); I->SetVisibility(false, false); I->SetCastShadow(false); ++Made; break;
		}
	}
	UE_LOG(LogTemp, Display, TEXT("Ds: STRIKE the tree glows, %d parts"), Made); return Made > 0;
}

bool UDsStrike::Quiet(bool bOn)
{
	ADsLook* Lk = ADsLook::Get(GetWorld()); if (!Lk || !ADsField::Of(this)) return false; int32 Fx = 0, La = 0, Gap = 0;
	for (FThing& T : Things) if (!T.bHit)
	{
		if (T.Kind == 'N') { if (bOn && !T.bOn) { T.bOn = Lk->Add(T.Name) != nullptr; La += T.bOn; } continue; }
		if (T.Kind != 'E' && T.Kind != 'L') continue;
		const int32 N = T.Kind == 'E' ? ADsField::Wait(this, T.Name, T.X.GetLocation(), bOn) : T.Kind == 'L' ? Lk->Switch(T.Name, T.X.GetLocation(), -1, bOn) : 0; Gap += !N; (T.Kind == 'E' ? Fx : La) += N;
	}
	UE_LOG(LogTemp, Display, TEXT("Ds: STRIKE fire %s: %d layers, %d lamps, %d not found"), bOn ? TEXT("on") : TEXT("off"), Fx, La, Gap); return Gap == 0 || ++Tries > 5;
}

void UDsStrike::Now()
{
	Step = 3; Since = 0; Ds::Save.Taken.Add(Key()); const FThing* A = Things.FindByPredicate([](const FThing& T) { return T.Kind == 'A'; }); const FVector At = A ? A->X.GetLocation() + FVector(0, 0, 150) : Box.GetLocation();
	int32 Fx = 0; for (const FThing& T : Things) if (T.bHit && T.Kind == 'E') Fx += ADsField::Play(this, T.Name, T.X.GetLocation(), T.X.Rotator(), nullptr, NAME_None, T.Size) > 0;
	for (const TCHAR* S : { TEXT("bg_shr_anim_lightning"), TEXT("bg_shr_anim_lightning_far"), TEXT("bg_shr_anim_tree_crack") }) DsSound::Cue(this, S, At);
	if (ADsLook* Lk = ADsLook::Get(GetWorld())) for (const FThing& T : Things) if (T.bHit && T.Kind == 'L')
	{
		const FVector P = T.X.GetLocation(); Flash = Lk->Add(FString::Printf(TEXT("L 0 1 1 1 0 %.1f %.1f %.1f 0 0 -1 0.784 0.947 1 239000 25000 45 40 0 0 0 0 strike_flash - 1 0 0 0 0 1"), P.X, P.Y, P.Z)); if (ULocalLightComponent* C = Flash.Get()) { Bright = C->Intensity; C->SetIntensity(0); }
	}
	Tree(TEXT("tree_breaking"), false); Burn(); bBurns = true; Quiet(true);
	UE_LOG(LogTemp, Display, TEXT("Ds: STRIKE lightning hits the tree: %d effects, flash %d"), Fx, Flash.IsValid());
}

void UDsStrike::Tick(float Dt)
{ TRACE_CPUPROFILER_EVENT_SCOPE(DsStrikeTick);
	Super::Tick(Dt); if (!Step) return; const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0); if (!Me) return;
	if (Step == 1)
	{
		if ((Wait -= Dt) > 0) return; Wait = 0.5f; const bool bDone = Ds::Save.Taken.Contains(Key()); if (bDone) { if (!Top() && ++Tries < 20) return; Tree(TEXT("tree_broken"), true); Burn(); bBurns = true; Step = 4; return; } if (Quiet(false)) Step = 2; return;
	}
	if (Step == 2) { const FVector Q = Box.InverseTransformPositionNoScale(Me->GetActorLocation()); if (FMath::Abs(Q.X) < Half.X + 35 && FMath::Abs(Q.Y) < Half.Y + 35 && FMath::Abs(Q.Z) < Half.Z + 90) Now(); return; }
	if (Step != 3) return; Since += Dt;
	if (ULocalLightComponent* C = Flash.Get())
	{
		static const FVector2f K[] = { { 0.0274f, 0 }, { 0.1151f, 1 }, { 0.1362f, 0.2004f }, { 0.2225f, 0.7522f }, { 0.2884f, 0.049f }, { 0.7269f, 0 } }; float V = 0; for (int32 i = 0; i + 1 < UE_ARRAY_COUNT(K); ++i) if (Since >= K[i].X && Since < K[i + 1].X) V = FMath::Lerp(K[i].Y, K[i + 1].Y, (Since - K[i].X) / (K[i + 1].X - K[i].X));
		C->SetIntensity(Bright * V); if (Since > 0.8f) { C->SetVisibility(false); Flash = nullptr; }
	}
	if (Since > 2.8f) { Tree(TEXT("tree_broken"), true); Step = 4; }
}
