#include "DsEnemy.h"
#include "DsSound.h"
#include "DsGuest.h"
#include "DsOnline.h"
#include "Components/BoxComponent.h"
#include "Engine/OverlapResult.h"
#include "DsForm.h"
#include "DsCleanLib.h"
#include "DsGive.h"
#include "DsOrder.h"
#include "Engine/SkeletalMesh.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "DsEvents.h"
#include "DsMagic.h"
#include "DsBreak.h"
#include "DsField.h"
#include "DsSouls.h"
#include "DsPlayer.h"
#include "DsWorld.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/FileHelper.h"
#include "DsData.h"
#include "DsSight.h"
#include "DsTables.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonReader.h"
#include "Dom/JsonObject.h"

ADsEnemy::ADsEnemy(const FObjectInitializer& I) : Super(I) { Team = 0; GetCharacterMovement()->bRunPhysicsWithNoController = true; }

void ADsEnemy::Init(const FString& InChr, int32 InNpc, const FVector& Home, float InYaw)
{
	NpcId = InNpc; Info = Ds::Npc.Find(NpcId); if (!Info) return; Nid = FCrc::StrCrc32(*FString::Printf(TEXT("%s %d %d %d %d"), *InChr, InNpc, FMath::RoundToInt32(Home.X / 10), FMath::RoundToInt32(Home.Y / 10), FMath::RoundToInt32(Home.Z / 10)));
	TeamType = DsOrder::TeamOf(Info->Team); if (Info->Team == 1) Team = Team0 = 1;
	bBusy = false; GetCharacterMovement()->bRunPhysicsWithNoController = true; GetCharacterMovement()->bCanWalkOffLedges = false; GetCharacterMovement()->SetDefaultMovementMode();
	HomePos = Home; HomeYaw = InYaw; Var = Info->Var;
	Born = Home; OwnRoute();
	GetCapsuleComponent()->SetCapsuleSize(Info->R * 100, Info->H * 100 / 2);
	SetActorScale3D(FVector(1)); Turn = Info->Turn; MapPart = Ds::BlockAt(Ds::MapName(GetWorld()), Home);
	Hp = HpMax = Info->Hp; Stam = StamMax = Info->Stam; StamRec = Info->StamRec;

	Ngp = FDsNgp(); const float Fc = Ds::NgpFactor();
	if (Fc > 0 && Info->ClearSp > 0) if (const FDsNgp* G = Ds::Ngp.Find(Info->ClearSp))
	{
		auto S = [Fc](float R) { return R * Fc > 0 ? R * Fc : 1.f; }; auto SV = [&S](const FVector& R) { return FVector(S(R.X), S(R.Y), S(R.Z)); };
		Ngp.Hp = S(G->Hp); Ngp.Mp = S(G->Mp); Ngp.StamMax = S(G->StamMax); Ngp.Stam = S(G->Stam); Ngp.Souls = S(G->Souls); Ngp.Def = SV(G->Def); Ngp.Regist = SV(G->Regist); Ngp.AtkRate = SV(G->AtkRate);

		Ngp.Atk = SV(G->Atk);
		Hp = HpMax = Info->Hp * Ngp.Hp; Stam = StamMax = Info->Stam * Ngp.StamMax;
	}

	UDsFiles* F = UDsFiles::Get(this); if (!F) return;

	USkeletalMesh* Body = F->Skin(InChr, InChr == TEXT("knight") ? FString(TEXT("char_moves")) : InChr + TEXT("_moves"));
	if (Body) { GetMesh()->SetSkeletalMesh(Body); F->ApplyMaterials(GetMesh()); } else UE_LOG(LogTemp, Warning, TEXT("Ds: no body for %s"), *InChr);
	Setup(InChr, 1);

	static TSharedPtr<FJsonObject> AllParts;
	if (!AllParts) { FString Text; AllParts = MakeShared<FJsonObject>(); if (FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/parts.json")))) { TSharedPtr<FJsonObject> O; auto R = TJsonReaderFactory<>::Create(Text); if (FJsonSerializer::Deserialize(R, O) && O) AllParts = O; } }
	const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
	if (AllParts->TryGetArrayField(InChr, Arr)) for (const auto& V : *Arr)
	{
		const TSharedPtr<FJsonObject> O = V->AsObject(); if (!O) continue;
		const FString File = O->GetStringField(TEXT("file")); const int32 Mask = (int32)O->GetNumberField(TEXT("mask")); const FName BN(*O->GetStringField(TEXT("bone")));
		if (Mask >= 0 && (!Info->Mask.IsValidIndex(Mask) || !Info->Mask[Mask])) continue;
		if (O->GetBoolField(TEXT("skin")))
		{
			USkeletalMesh* SM = F->Skin(InChr, File); if (!SM) { UE_LOG(LogTemp, Warning, TEXT("Ds: part %s/%s is missing"), *InChr, *File); continue; }
			USkeletalMeshComponent* C = NewObject<USkeletalMeshComponent>(this); C->SetupAttachment(GetMesh()); C->SetSkeletalMesh(SM); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->RegisterComponent(); C->SetLeaderPoseComponent(GetMesh()); F->ApplyMaterials(C); SkinParts.Add(C); if (Mask >= 0) Masked.Emplace(Mask, C); continue;
		}
		UStaticMesh* SM = F->Solid(InChr, File); if (!SM || !GetMesh()->DoesSocketExist(BN)) { UE_LOG(LogTemp, Warning, TEXT("Ds: part %s/%s is missing"), *InChr, *File); continue; }
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this); C->SetupAttachment(GetMesh()); C->SetStaticMesh(SM); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->RegisterComponent();
		C->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, BN); PartMeshes.Add(C);
		if (!File.Contains(TEXT("shield")))
		{

			const FBox B = SM->GetBoundingBox(); const FVector Z = B.GetSize(); const int32 A = Z.X > Z.Y ? (Z.X > Z.Z ? 0 : 2) : (Z.Y > Z.Z ? 1 : 2);
			FVector Tip = FVector::ZeroVector; Tip[A] = FMath::Abs(B.Max[A]) > FMath::Abs(B.Min[A]) ? B.Max[A] : B.Min[A]; Reach.Add({ BN, Tip });
		}
	}

	if (UMaterialInterface* Rim = DsForm::Rim(DsForm::EWho::Creature, DsGive::Form(this)))
	{
		TInlineComponentArray<UMeshComponent*> Worn(this); for (UMeshComponent* C : Worn) if (C->IsA<USkeletalMeshComponent>() || PartMeshes.Contains(C)) { C->SetOverlayMaterial(Rim); if (UStaticMeshComponent* Sm = Cast<UStaticMeshComponent>(C)) Sm->SetForceDisableNanite(true); }
	}

	static TSharedPtr<FJsonObject> AllDmy; if (!AllDmy) { FString Text; AllDmy = MakeShared<FJsonObject>(); if (FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/dmy.json")))) { TSharedPtr<FJsonObject> O; auto R = TJsonReaderFactory<>::Create(Text); if (FJsonSerializer::Deserialize(R, O) && O) AllDmy = O; } }
	static bool bMoreDmy = false; if (!bMoreDmy) { bMoreDmy = true; FString Text; if (FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/dmy_more.json")))) { TSharedPtr<FJsonObject> O; auto R = TJsonReaderFactory<>::Create(Text); if (FJsonSerializer::Deserialize(R, O) && O) for (const auto& V : O->Values) { const FString Key(*V.Key); const TSharedPtr<FJsonObject>* Old; if (!AllDmy->TryGetObjectField(Key, Old) || !(*Old)->Values.Num()) AllDmy->SetField(Key, V.Value); } } }
	const TSharedPtr<FJsonObject>* Mine; if (Body && AllDmy->TryGetObjectField(InChr, Mine)) for (const auto& V : (*Mine)->Values)
	{
		const auto& Q = V.Value->AsArray(); const FName BN(*Q[0]->AsString()); const FReferenceSkeleton& R = Body->GetRefSkeleton(); int32 I = R.FindBoneIndex(BN); if (I < 0) continue;
		FTransform T = FTransform::Identity; for (; I >= 0; I = R.GetParentIndex(I)) T *= R.GetRefBonePose()[I]; Dmy.Add(FCString::Atoi(*FString(*V.Key)), { BN, T.InverseTransformPositionNoScale(FVector(Q[1]->AsNumber(), Q[2]->AsNumber(), Q[3]->AsNumber())) });
	}

	if (Body && Reach.Num() == 0)
	{
		auto Built = [this, Body](const TCHAR* Bone, const FVector& Tip)
		{
			const FReferenceSkeleton& R = Body->GetRefSkeleton(); int32 B = R.FindBoneIndex(Bone); if (B < 0) { UE_LOG(LogTemp, Warning, TEXT("Ds: no bone %s"), Bone); return; }
			FTransform T = FTransform::Identity; for (int32 i = B; i >= 0; i = R.GetParentIndex(i)) T *= R.GetRefBonePose()[i];
			Reach.Add({ FName(Bone), T.InverseTransformPositionNoScale(Tip) }); UE_LOG(LogTemp, Display, TEXT("Ds: %s reaches %.0f cm, grip at %s"), Bone, Reach.Last().Value.Size(), *T.GetTranslation().ToString());
		};
		if (InChr == TEXT("c1030")) Built(TEXT("r_wepon"), FVector(264.7, -298.1, 86.7));
		else if (InChr == TEXT("c5000")) Built(TEXT("yari"), FVector(62.0, -290.1, 166.2));
	}

	Grow();
	if (InChr == TEXT("c1030")) GetCharacterMovement()->bCanWalkOffLedges = true;
	bBoss = InChr == TEXT("c5001") || InChr == TEXT("c1030"); bArena = bBoss || InChr == TEXT("c5000");
	if (InChr == TEXT("c3050")) Wing(true);
	SetActorRotation(FRotator(0, HomeYaw, 0));
	Play(HasClip(Rest()) ? Rest() : 0, 0, true);
}

int32 ADsEnemy::ClipFor(int32 MoveId) const
{
	if (!Info) return MoveId;

	const int32 K = Info->Aoff + MoveId + (bWings && !bAir && MoveId < 10000 ? 10000 : 0);
	if (HasClip(K)) return K;

	return MoveId;
}

static FVector DsFeet(const ADsFighter* F) { return F->GetActorLocation() - FVector(0, 0, F->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()); }

bool ADsEnemy::CanSee(const ADsFighter* V) const
{
	if (!V || !Info) return false;
	const FVector D = DsFeet(V) - Feet(); const double Dist = D.Size() / 100, Both = (GetCapsuleComponent()->GetScaledCapsuleRadius() + V->GetCapsuleComponent()->GetScaledCapsuleRadius()) / 100;
	if (Info->Nose > 0 && Dist < Info->Nose + Both) return true;
	if (Dist >= Info->Eye * DsMagic::Eye(this, V) + Both) return false;
	const FRotator R = D.Rotation(); if (FMath::Abs(FRotator::NormalizeAxis(R.Yaw - GetActorRotation().Yaw)) > Info->EyeSide || FMath::Abs(FRotator::NormalizeAxis(R.Pitch)) > Info->EyeUp) return false;
	FHitResult H; FCollisionQueryParams Q(NAME_None, false, this); Q.AddIgnoredActor(V); const FVector Head = Feet() + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 1.8);
	FCollisionResponseParams Rp; Rp.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore); return !GetWorld()->LineTraceSingleByChannel(H, Head, V->Chest(), ECC_GameTraceChannel2, Q, Rp);
}

FString ADsEnemy::SightOf(const ADsFighter* V) const
{
	if (!V || !Info) return FString(); const FVector D = DsFeet(V) - Feet(); const FRotator R = D.Rotation(); const double Both = (GetCapsuleComponent()->GetScaledCapsuleRadius() + V->GetCapsuleComponent()->GetScaledCapsuleRadius()) / 100, Dist = D.Size() / 100;
	const bool bNear = Dist < Info->Eye * DsMagic::Eye(this, V) + Both, bAngle = FMath::Abs(FRotator::NormalizeAxis(R.Yaw - GetActorRotation().Yaw)) <= Info->EyeSide && FMath::Abs(FRotator::NormalizeAxis(R.Pitch)) <= Info->EyeUp;
	FHitResult H; FCollisionQueryParams Q(NAME_None, false, this); Q.AddIgnoredActor(V); FCollisionResponseParams Rp; Rp.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore); const bool bWall = GetWorld()->LineTraceSingleByChannel(H, Feet() + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 1.8), V->Chest(), ECC_GameTraceChannel2, Q, Rp); const UStaticMeshComponent* On = Cast<UStaticMeshComponent>(H.GetComponent());
	return FString::Printf(TEXT("%.1f m off, eye %.1f nose %.1f fight %.1f, near enough %d, within its angles %d, between: %s, sees him %d, aware %d"), Dist, Info->Eye, Info->Nose, Info->Start, bNear, bAngle, !bWall ? TEXT("nothing") : On ? *GetNameSafe(On->GetStaticMesh()) : *GetNameSafe(H.GetComponent()), CanSee(V), Aware);
}

void ADsEnemy::Look()
{
	for (FKnown& K : Known) if (K.Gone <= 0) K.Gone = FMath::Max(0.01f, Info->SeeFor / (K.Who.IsValid() && DsMagic::Eye(this, K.Who.Get()) < 1 ? 5.f : 1.f));
	for (const TWeakObjectPtr<ADsFighter>& P : All())
	{
		ADsFighter* V = P.Get(); if (!V || V == this || V->GetWorld() != GetWorld() || V->bDead || V->IsHidden() || !Hostile(this, V) || !CanSee(V)) continue;
		FKnown* K = Known.FindByPredicate([V](const FKnown& X) { return X.Who.Get() == V; }); if (!K) { K = &Known.AddDefaulted_GetRef(); K->Who = V; } K->Gone = 0;
	}

	if (Known.Num() < 2) return;
	auto Worth = [this](const FKnown& K)
	{
		const ADsFighter* V = K.Who.Get(); if (!V) return -1.0; if (K.bHeld) return 1000.0; int32 n = 0; for (const TWeakObjectPtr<ADsFighter>& P : All()) if (const ADsEnemy* E = Cast<ADsEnemy>(P.Get())) if (E != this && E->Team == Team && !E->bDead && E->Target.Get() == V) ++n;
		const bool bDraws = V->IsPlayerControlled() && (Ds::Save.Ring[0] == 119 || Ds::Save.Ring[1] == 119);
		return (1 - FMath::Min(1.0, DistTo(V) / 100.0)) * (1 + K.Hit / 3) * (1 - 0.2 * FMath::Max(0, n - 1) / 16) * (1 + 0.1 * K.First / 8) + (bDraws ? 10 : 0);
	};
	for (FKnown& K : Known) K.Worth = Worth(K); Known.StableSort([](const FKnown& A, const FKnown& B) { return A.Worth > B.Worth; });
}

void ADsEnemy::Listen()
{
	const double T = GetWorld()->GetTimeSeconds(); double Best = MAX_dbl;
	for (const FNoise& N : Noises())
	{
		const ADsFighter* V = N.By.Get(); if (!V || V == this || V->GetWorld() != GetWorld() || V->bDead || T > N.Till || !Hostile(this, V)) continue;
		const double D = FVector::Dist(N.At, Feet()) / 100 - (GetCapsuleComponent()->GetScaledCapsuleRadius() + V->GetCapsuleComponent()->GetScaledCapsuleRadius()) / 100; if (D < N.R - Info->Cut && D < Best) { Best = D; HeardAt = N.At; HeardFor = Info->HearFor; }
	}
}

void ADsEnemy::Sense(float Dt)
{
	ADsFighter* Now1 = Target.Get();

	if (bAlert && Now1 && !Now1->bDead && (Now1 != Chosen.Get() || Aware != 3)) { Known.RemoveAll([Now1](const FKnown& K) { return K.Who.Get() == Now1 || K.bHeld; }); FKnown K; K.Who = Now1; K.bFight = K.bHeld = true; Known.Insert(K, 0); if (Aware != 3) { Told = 0; Noticed = 0; bReplan = true; } Aware = 3; }
	else if (Aware == 3 && !bAlert) { Known.Reset(); HeardFor = 0; Aware = 0; Target = nullptr; Chosen = nullptr; }
	for (int32 i = Known.Num() - 1; i >= 0; --i)
	{
		FKnown& K = Known[i]; ADsFighter* V = K.Who.Get(); bool bGone = !V || V->bDead || V->GetWorld() != GetWorld() || !Hostile(this, V);
		if (K.Gone > 0 && !K.bHeld && (!bArena || Info->Eye <= 0) && (K.Gone -= Dt) <= 0) bGone = true;
		if (bGone) { Known.RemoveAt(i); continue; }
		K.Hit = FMath::Max(0.f, K.Hit - Dt); K.First = FMath::Max(0.f, K.First - Dt); if (!K.bFight && DistTo(V) < Info->Start) K.bFight = true;
	}
	if ((LookIn -= Dt) <= 0) { LookIn = FMath::FRandRange(1.f, 1.2f); Look(); }
	for (int32 i = 0; i < Known.Num(); ++i) { FKnown& K = Known[i]; if (i == 0 && !K.bFirst) K.First = 8; K.bFirst = i == 0; }
	if (Known.Num()) HeardFor = 0; else { HeardFor = FMath::Max(0.f, HeardFor - Dt); Listen(); }
	const int32 Was = Aware; Aware = Known.Num() ? (Known[0].bFight ? 3 : 2) : HeardFor > 0 ? 1 : 0; Target = Known.Num() ? Known[0].Who : nullptr; Chosen = Target; bAlert = Aware == 3;
	if (Aware == Was) return; if (Was == 3) WitTold |= 1u << 18; if (Aware == 3) { Told = 0; Noticed = 0; }
	if (Aware == 3 || ((Aware == 0 || (Aware == 1 ? Info->ToCaution : Info->ToFind) != 0) && !(GoalState == 0 && Goals.Num()))) bReplan = true;
	static const TCHAR* const What[] = { TEXT("knows of nobody"), TEXT("hears something"), TEXT("sees"), TEXT("fights") }; const double D = Target.IsValid() ? DistTo(Target.Get()) : Aware == 1 ? FVector::Dist(HeardAt, Feet()) / 100 : 0;
	UE_LOG(LogTemp, Display, TEXT("Ds: %s (%d) %s%s, %.1f m"), *Chr, Ent, What[Aware], !Target.IsValid() ? TEXT("") : Target->IsPlayerControlled() ? TEXT(" the player") : *(TEXT(" ") + Target->Chr), D);
}

void ADsEnemy::EndFight() { if (bPlanned) Script(TEXT("_Terminate")); bPlanned = bShield = false; Recs.Reset(); }

const TPair<FString, FString>* ADsEnemy::Wit() const { return Info && !bPerson && !Mind && GoalState != 0 ? Ds::Minds.Find(Info->Think) : nullptr; }

bool ADsEnemy::HelpNear(float Dist) const
{
	const double T = GetWorld()->GetTimeSeconds();
	for (const TWeakObjectPtr<ADsFighter>& P : All()) if (const ADsEnemy* E = Cast<ADsEnemy>(P.Get())) if (E != this && E->GetWorld() == GetWorld() && E->Team == Team && T - E->HurtAt < 3 && E->Target.IsValid() && DistTo(E) < Dist) return true;
	return false;
}

void ADsEnemy::Own(uint32 What)
{
	const TPair<FString, FString>* W = Wit(); if (!W) return; const FString Name = What ? W->Value : W->Key; Later = 0; if (!What) { EndFight(); WaitGoal = 0; bRuns = bHelps = false; } TArray<double> Old(Numbers, 8);
	Ds::Lua.Host = [this](int32 Obj, const FString& M, const TArray<FDsVal>& A) { return Ask(Obj, M, A); };
	bool bThrows = false; Ds::Lua.Own = [this, &bThrows](const FString& N, const TArray<FDsVal>& A)
	{
		if (N == TEXT("UROKO_EasySetup2")) { if (Aware == 3) Later = 1; else if (Aware == 2 && Target.IsValid()) bThrows = true; else { WaitGoal = 0; Later = 2; bHelps = true; } return true; }
		if (N == TEXT("UROKO_EasySetup")) { WaitGoal = A.IsValidIndex(1) ? A[1].I() : 0; Later = 2; bHelps = true; return true; }
		if (N == TEXT("COMMON_EasySetup3_SetRunNonBattle")) { bRuns = true; Later = 1; return true; }
		if (N == TEXT("COMMON_EasySetup3")) { Later = 1; return true; } return false;
	};
	Event = What; Ds::Lua.Call(Name, { FDsVal::Make(FDsVal::Obj, 1), FDsVal::Make(FDsVal::Obj, 2) }); Event = 0; Ds::Lua.Own = nullptr; if (bThrows && !What) { Ds::Lua.Call(Name.Replace(TEXT("_Logic"), TEXT("_AddCautionAndFindGoal")), { FDsVal::Make(FDsVal::Obj, 1) }); static int32 Lines = 0; if (Lines++ < 12) UE_LOG(LogTemp, Display, TEXT("Ds: %s (npc %d) sees somebody from its place: goal %d"), *Chr, NpcId, Goals.Num() ? Goals[0].Id : -1); } Ds::Lua.Host = nullptr;
	for (FDsGoal& G : Goals) if (G.Id == Info->Goal && !G.bStarted) G.Id = 95010;
	if (What) for (int32 I = 0; I < 8; ++I) if (Old[I] != Numbers[I]) { UE_LOG(LogTemp, Display, TEXT("Ds: %s (%d) minds what happened (%x): number %d is %.0f"), *Chr, Ent, What, I, Numbers[I]); if (Goals.Num() && Goals[0].Life < 0 && (Goals[0].Id < 100 || Goals[0].Id == 2000)) bReplan = true; break; }
	if (Later) Common(); if (!What && !Goals.Num()) Simple(2000, 0.5f, { -2 });
}

void ADsEnemy::Plan()
{
	const bool bPosed = !Stirred() && (EventLoop >= 0 || EventStay >= 0) && Info && (Info->Think == 207002 || Info->Think == 210005);
	if (Wit() && !bPosed) Own(0); else { WaitGoal = Later = 0; bRuns = false; Common(); }
}

void ADsEnemy::Common()
{
	if (Later == 2 && Aware < 3)
	{
		EndFight(); const bool bHome = FVector::Dist(Feet(), HomePos) < 200 && !(Route.Num() && bRouteSelf), bTurned = FMath::Abs(FRotator::NormalizeAxis(GetActorRotation().Yaw - HomeYaw)) < 8;
		if (bHome && bTurned && WaitGoal && EventLoop < 0 && EventStay < 0) Simple(WaitGoal, -1, {}); else Simple(5, 3, {}); return;
	}
	const double Out = FVector::Dist(Feet(), HomePos) / 100, D = Target.IsValid() ? (double)Gap(Target.Get()) : FMath::Max(0.0, FVector::Dist(HeardAt, Feet()) - GetCapsuleComponent()->GetScaledCapsuleRadius()) / 100;
	if (!bArena && (Out > Info->MaxHome || D >= (Out > Info->Home ? Info->BatHome : Info->Home))) { EndFight(); Simple(5, Info->IdleLife, {}); return; }
	if (Aware == 3) { ScriptActivate(); return; }
	EndFight(); const int32 A = Aware == 1 ? Info->ToCaution : Info->ToFind;
	if ((A == 2 || A == 3) && D > 2) Simple(2019, -1, { 0, 0, 1.5, 0, A == 2 ? 1.0 : 0.0 }); else if (A >= 1 && A <= 3) Simple(2, -1, { 0, 0 }); else if (A == 4) Simple(Aware == 1 ? Info->CautionGoal : Info->FindGoal, -1, {}); else Simple(5, -1, {});
}

float ADsEnemy::Gap(const ADsFighter* V) const { return V ? FMath::Max(0.f, (float)FVector::Dist(GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), V->GetActorLocation() - FVector(0, 0, V->GetCapsuleComponent()->GetScaledCapsuleHalfHeight())) - GetCapsuleComponent()->GetScaledCapsuleRadius()) / 100 : 999.f; }

int32 ADsEnemy::TeamCount(int32 Type, int32 T, float Dist) const
{
	int32 N = 0;
	for (const TWeakObjectPtr<ADsFighter>& P : All())
	{
		const ADsEnemy* E = Cast<ADsEnemy>(P.Get()); if (!E || E == this || E->bDead || E->GetWorld() != GetWorld() || E->Team != Team || (T >= 0 && E->Target != Target) || !E->Goals.Num() || (Dist > 0 && DistTo(E) > Dist)) continue;
		if (Type > 2) { if (E->Recs.Contains(Type)) ++N; continue; }
		const FDsGoal& G = E->Goals[0]; if (Type == 0 ? G.Id >= 2100 && G.Id <= 2112 && G.Id != 2101 : (Type == 1 || Type == 2) && G.Id == 2017 && (G.N(1) > 0) == (Type == 2)) ++N;
	}
	return N;
}

void ADsEnemy::Ranks(UWorld* W)
{
	static TWeakObjectPtr<UWorld> Last; static double At = 0; const double T = W->GetTimeSeconds(); if (Last.Get() == W && T >= At && T < At + 1.0) return; Last = W; At = T;
	TArray<TPair<double, ADsEnemy*>> L; TMap<const ADsFighter*, int32> Sum;
	for (const TWeakObjectPtr<ADsFighter>& P : All()) if (ADsEnemy* E = Cast<ADsEnemy>(P.Get())) if (E->GetWorld() == W) { E->Rank = -1; if (E->Info && !E->bDead && !E->bAway && E->bAlert && E->Target.IsValid() && !E->Target->bDead) L.Emplace(FVector::DistSquared(E->GetActorLocation(), E->Target->GetActorLocation()), E); }
	L.Sort([](const TPair<double, ADsEnemy*>& A, const TPair<double, ADsEnemy*>& B) { return A.Key < B.Key; });
	for (const auto& P : L) { int32& S = Sum.FindOrAdd(P.Value->Target.Get()); S += P.Value->Info->Weight; P.Value->Rank = S <= 100 ? 0 : S <= 200 ? 1 : 2; }
}

bool ADsEnemy::PlaceOf(int32 T, int32 Dir, float Metres, FVector& Out) const
{
	const ADsFighter* F = T == -1 ? this : T >= 0 && T < 10 ? Target.Get() : T == 20 ? EventWho.Get() : nullptr; double Yaw = HomeYaw;
	if (F) { Out = DsFeet(F); Yaw = F->GetActorRotation().Yaw; } else if (T >= 0 && T < 10 && Aware == 1) Out = HeardAt; else if (!Spot(T, Out)) return false;
	if (Dir > 0 && Metres > 0) { const int32 S = Dir > 4 ? Dir - 4 : Dir; Out += FRotator(0, Yaw + (S == 2 ? 180 : S == 3 ? -90 : S == 4 ? 90 : 0), 0).Vector() * Metres * 100; } return true;
}

static bool DsOnSide(const ADsFighter* A, const ADsFighter* B, int32 Dir, double Angle, double Dist)
{
	if (!A || !B) return false; const FVector D = DsFeet(B) - DsFeet(A); if (D.Size() > Dist * 100) return false; const FVector X = A->GetActorForwardVector(), Y = A->GetActorRightVector();
	const FVector Side = Dir == 2 || Dir == 6 ? -X : Dir == 3 || Dir == 7 ? -Y : Dir == 4 || Dir == 8 ? Y : X; return (Side | D.GetSafeNormal()) > FMath::Cos(FMath::DegreesToRadians(Angle / 2)) || Angle >= 360;
}

bool ADsEnemy::InZone(int32 Key) const
{
	const FZone* Z = Zones.Find(Key); if (!Z) return false; auto Who = [this](int32 T) -> const ADsFighter* { return T == -1 ? this : T >= 0 && T < 10 ? Target.Get() : nullptr; }; const ADsFighter* A = Who(Z->A);
	if (Z->Region >= 0) { const ADsEvents* Ev = ADsEvents::Of(GetWorld()); return A && Ev && Ev->In(Z->Region, DsFeet(A)); } return Z->Dist > 0 && DsOnSide(A, Who(Z->B), Z->Dir, Z->Angle, Z->Dist);
}

void ADsEnemy::Leaks(const FString& M)
{
	if (bDead || !M.Contains(TEXT("HeelDamageLevel"))) return; const int32 k = M.StartsWith(TEXT("Left")) ? 0 : 1; const FName Bn = k ? TEXT("r_calf") : TEXT("l_calf"); const FVector At = GetMesh()->GetSocketLocation(Bn);
	for (const TCHAR* N : { TEXT("_c5010_soul_foot_dmg_"), TEXT("c5010_foot_damage_metal") }) DsSound::Cue(this, N, At, GetMesh(), 1, Bn); LeakOn |= 1 << k; LeakIn = 0;
}

void ADsEnemy::Shed(USkeletalMeshComponent* C)
{
	FString N; if (!C || !C->GetSkeletalMeshAsset() || !C->GetSkeletalMeshAsset()->GetName().Split(TEXT("part_"), nullptr, &N)) return; if (!N.Split(TEXT("_instalod"), &N, nullptr)) return;
	UDsFiles* Fs = UDsFiles::Get(this); UStaticMesh* S = Fs ? Fs->Solid(Chr, TEXT("wp_") + N + TEXT("_dynamic_instalod0")) : nullptr; if (!S) return;
	const FString Bn = FString::Printf(TEXT("%s_calfArmor0%d"), N.Contains(TEXT("_l_")) ? TEXT("l") : TEXT("r"), N.Contains(TEXT("_top_")) ? 2 : 3); if (!GetMesh()->DoesSocketExist(FName(*Bn))) return;
	const FTransform X = GetMesh()->GetSocketTransform(FName(*Bn), RTS_World); const FBox Bx = S->GetBoundingBox(); FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; AActor* D = GetWorld()->SpawnActor<AActor>(X.GetLocation(), FRotator::ZeroRotator, Sp); if (!D) return;
	UBoxComponent* B = NewObject<UBoxComponent>(D); D->SetRootComponent(B); B->SetBoxExtent((Bx.GetExtent() * 0.85f).ComponentMax(FVector(3))); B->SetWorldTransform(FTransform(X.GetRotation(), X.TransformPosition(Bx.GetCenter()))); B->RegisterComponent();
	UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(D); M->SetStaticMesh(S); M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetWorldTransform(FTransform(X.GetRotation(), X.GetLocation())); M->RegisterComponent(); DsCleanLib::Stored(M); M->SetCustomPrimitiveDataVector4(0, FVector4(1, 1, 1, 1)); M->AttachToComponent(B, FAttachmentTransformRules::KeepWorldTransform);
	B->SetCollisionObjectType(ECC_PhysicsBody); B->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics); B->SetCollisionResponseToAllChannels(ECR_Ignore); for (const ECollisionChannel Ch : { ECC_WorldStatic, ECC_WorldDynamic, ECC_PhysicsBody }) B->SetCollisionResponseToChannel(Ch, ECR_Block);
	B->SetUseCCD(true); B->SetSimulatePhysics(true); B->SetMassOverrideInKg(NAME_None, 100); const FVector Out = (X.TransformPosition(Bx.GetCenter()) - GetMesh()->GetBoneLocation(N.Contains(TEXT("_l_")) ? FName(TEXT("l_calf")) : FName(TEXT("r_calf")))).GetSafeNormal2D();
	B->SetPhysicsLinearVelocity(Out * 160 + FVector(0, 0, 90)); B->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * 150); D->Tags.Add(TEXT("shed")); DsSound::Cue(this, TEXT("char_c5010_foot_armor_break"), X.GetLocation()); Shedded.Add(D); UE_LOG(LogTemp, Display, TEXT("Ds: %s loses %s, %.0f cm from its bone"), *Chr, *N, Bx.GetCenter().Size());
}

void ADsEnemy::DispMask(int32 Bits)
{
	for (const auto& P : Masked) if (USkeletalMeshComponent* C = P.Value.Get())
	{
		const bool bOn = ((Bits >> P.Key) & 1) != 0; FHid* H = Hid.FindByPredicate([C](const FHid& X) { return X.C.Get() == C; }); const bool bWas = H ? H->bSeen : C->IsVisible(); if (bWas && !bOn && !bDead) Shed(C); else if (bOn && !bWas) { for (const auto& D : Shedded) if (AActor* A = D.Get()) A->Destroy(); Shedded.Reset(); }
		if (H) H->bSeen = bOn; else C->SetVisibility(bOn);
	}
}

FDsVal ADsEnemy::Ask(int32 Obj, const FString& M, const TArray<FDsVal>& A)
{
	auto N = [&A](int32 I, double D = 0) { return A.IsValidIndex(I) ? A[I].N : D; };
	auto Who = [this](int32 T) -> const ADsFighter* { return T == -1 ? this : T >= 0 && T < 10 ? Target.Get() : T == 20 ? EventWho.Get() : nullptr; };
	if (M == TEXT("AddSubGoal") || M == TEXT("AddTopGoal"))
	{
		if (Goals.Num() > 40) return FDsVal(); FDsGoal G; G.Id = (int32)N(0); G.Life = (float)N(1, -1); for (int32 i = 2; i < A.Num(); ++i) G.P.Add(A[i]);
		if (InsertAt >= 0) Goals.Insert(G, FMath::Min(InsertAt++, Goals.Num())); else Goals.Add(G); return FDsVal();
	}

	if (M == TEXT("ClearSubGoal")) { if (InsertAt >= 0) { Goals.RemoveAt(0, FMath::Min(InsertAt, Goals.Num())); InsertAt = 0; } else Drop(); return FDsVal(); }

	if (M == TEXT("GetDist")) { const int32 T = (int32)N(0); FVector P; if (T == -1) return FDsVal(0.0); if ((T >= 0 && T < 10) || Who(T)) return FDsVal((double)Gap(Who(T))); return FDsVal(PlaceOf(T, 0, 0, P) ? FMath::Max(0.0, FVector::Dist(Feet(), P) - GetCapsuleComponent()->GetScaledCapsuleRadius()) / 100 : -1.0); }
	if (M == TEXT("GetDistY")) { FVector P; return FDsVal(PlaceOf((int32)N(0), 0, 0, P) ? FMath::Abs(P.Z - Feet().Z) / 100.0 : -1.0); }
	if (M == TEXT("IsInsideTargetRegion")) { const ADsFighter* V = Who((int32)N(0)); const ADsEvents* Ev = ADsEvents::Of(GetWorld()); return FDsVal(V && Ev && Ev->In((int32)N(1), V->GetActorLocation() - FVector(0, 0, V->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()))); }

	if (M == TEXT("GetDistYSigned")) { FVector P; return FDsVal(PlaceOf((int32)N(0), 0, 0, P) ? (P.Z - Feet().Z) / 100.0 : -1.0); }
	if (M == TEXT("GetRandam_Int")) { const int32 L = (int32)N(0), H = (int32)N(1, N(0)); return FDsVal((double)FMath::RandRange(FMath::Min(L, H), FMath::Max(L, H))); }
	if (M == TEXT("GetRandam_Float")) return FDsVal((double)FMath::FRandRange(N(0), N(1, N(0))));
	if (M == TEXT("GetHpRate")) { const ADsFighter* V = Who((int32)N(0)); return FDsVal(V ? (double)V->Hp / FMath::Max(1.f, V->HpMax) : 1.0); }
	if (M == TEXT("IsTargetGuard")) { const ADsFighter* V = Who((int32)N(0)); return FDsVal(V && V->bGuard); }
	if (M == TEXT("IsInterupt")) return FDsVal(((Event >> FMath::Clamp((int32)N(0, 31), 0, 31)) & 1u) != 0);

	if (M == TEXT("IsInsideTargetEx")) return FDsVal(DsOnSide(Who((int32)N(0)), Who((int32)N(1)), (int32)N(2), N(3, 360), N(4, 1e6)));
	if (M == TEXT("IsInsideTarget")) return FDsVal(DsOnSide(this, Who((int32)N(0)), (int32)N(1), N(2, 360), N(3, 1e6)));

	if (M == TEXT("IsLookToTarget")) return FDsVal(Target.IsValid() && Facing(Target->GetActorLocation(), (float)(A.Num() > 1 ? N(1, 10) : N(0, 10))));

	if (M == TEXT("GetDistParam")) { const int32 I = (int32)N(0, 4); return FDsVal(I == 0 ? (double)Info->Near : I == 1 ? (double)Info->Mid : I == 2 ? (double)Info->Far : I == 3 ? (double)Info->Out : I == 4 ? 3.4e38 : -1.0); }
	if (M == TEXT("GetDistXZ")) { FVector P; return FDsVal(PlaceOf((int32)N(0), 0, 0, P) ? FVector::Dist2D(P, Feet()) / 100.0 : -1.0); }
	if (M == TEXT("GetTeamRecordCount") && (int32)N(0) == 4) return FDsVal(HelpNear((float)N(2, 10)) ? 1.0 : 0.0);
	if (M == TEXT("GetTeamRecordCount")) return FDsVal((double)TeamCount((int32)N(0), (int32)N(1), (float)N(2)));
	if (M == TEXT("AddGoalScopedTeamRecord") || M == TEXT("AddTeamRecord")) { Recs.AddUnique((int32)N(0)); return FDsVal(); }

	if (M == TEXT("GetTeamOrder")) return FDsVal((double)Rank);
	if (M == TEXT("GetMyBlockID")) return FDsVal((double)MapPart);

	if (M == TEXT("ChangeMoveAnimParam") || M == TEXT("BP_ChangeMoveAnimParamLazy")) { const int32 K = (int32)N(0); MoveSet = K >= 0 && K < 3 ? K : 0; return FDsVal(); }

	if (M == TEXT("Replaning")) { bReplan = true; return FDsVal(); }
	if (M == TEXT("StartGuard")) { bShield = N(0, -1) > 0; return FDsVal(); }
	if (M == TEXT("EndGuard")) { bShield = false; return FDsVal(); }

	if (M == TEXT("AddObserveArea")) { FZone Z; Z.A = (int32)N(1, -1); Z.B = (int32)N(2, -1); Z.Dir = (int32)N(3); Z.Angle = (float)N(4, 360); Z.Dist = (float)N(5); Zones.Add((int32)N(0), Z); return FDsVal(); }
	if (M == TEXT("AddObserveRegion")) { FZone Z; Z.A = (int32)N(1, -1); Z.Region = (int32)N(2, -1); if (Z.Region >= 0) Zones.Add(100 + (int32)N(0), Z); return FDsVal(); }
	if (M == TEXT("DeleteObserveArea") || M == TEXT("DeleteObserveRegion")) { Zones.Remove((int32)N(0) + (M.EndsWith(TEXT("Region")) ? 100 : 0)); return FDsVal(); }
	if (M == TEXT("IsInsideObserveArea") || M == TEXT("IsInsideObserveRegion")) return FDsVal(InZone((int32)N(0) + (M.EndsWith(TEXT("Region")) ? 100 : 0)));

	if (M == TEXT("IsVisibleTarget")) return FDsVal((int32)N(0) != 0 || CanSee(Target.Get()));
	if (M == TEXT("GetDamageLastFrame")) return FDsVal((double)HurtSum);

	if (M == TEXT("IsStartAttack")) return FDsVal(Striking() && Busy());
	if (M == TEXT("IsFinishAttack")) return FDsVal(!Striking() || !Busy());
	if (M == TEXT("IsHitAttack")) return FDsVal(bLanded);
	if (M == TEXT("IsEnableComboAttack")) return FDsVal(ComboOpen());
	if (M == TEXT("IsBattleState")) return FDsVal(bAlert && Target.IsValid()); if (M == TEXT("IsSearchTarget")) return FDsVal(Aware > 0); if (M == TEXT("IsCautionState")) return FDsVal(Aware == 1); if (M == TEXT("IsFindState")) return FDsVal(Aware == 2);
	if (M == TEXT("HasParalysis")) { const ADsFighter* V = Who((int32)N(0)); return FDsVal(V && V->Numb()); }
	if (M == TEXT("SetAIFixedMoveTarget")) { Landing(); return FDsVal(); }
	if (M == TEXT("IsLanding") && bWings) return FDsVal(!bAir);
	if (M == TEXT("IsLanding")) return FDsVal(GetCharacterMovement()->IsMovingOnGround() && (!Target.IsValid() || FMath::Abs(DsFeet(Target.Get()).Z - Feet().Z) < 150));
	if (M == TEXT("GetTimer")) { const int32 I = (int32)N(0) + (Obj == 2 ? 4 : 0); return FDsVal(I >= 0 && I < 8 ? FMath::Max(0.0, (double)Timers[I] - GetWorld()->GetTimeSeconds()) : 0.0); }
	if (M == TEXT("ShiftCurrTargetBattleState")) { if (Known.Num()) Known[0].bFight = true; return FDsVal(); }
	if (M == TEXT("AddFriendAttackedTarget"))
	{
		const double T = GetWorld()->GetTimeSeconds();
		for (const TWeakObjectPtr<ADsFighter>& P : All()) if (const ADsEnemy* E = Cast<ADsEnemy>(P.Get())) if (E != this && E->GetWorld() == GetWorld() && E->Team == Team && T - E->HurtAt < 3 && E->Target.IsValid() && DistTo(E) < 16)
		{
			ADsFighter* V = E->Target.Get(); FKnown* K = Known.FindByPredicate([V](const FKnown& X) { return X.Who.Get() == V; }); if (!K) { K = &Known.AddDefaulted_GetRef(); K->Who = V; K->Gone = FMath::Max(1.f, Info->SeeFor); } K->bFight = true; break;
		}
		return FDsVal();
	}
	if (M == TEXT("GetReplanningGoalAction")) return FDsVal((double)(Aware == 1 ? Info->ToCaution : Aware == 2 ? Info->ToFind : 0));
	if (M == TEXT("GetEventRequest")) { const int32* V = Asked.Find((int32)N(0)); return FDsVal((double)(V ? *V : -1)); }

	const int32 Tm = Obj == 2 ? 4 : 0, Nm = Obj == 2 ? 8 : 0;
	if (M == TEXT("SetTimer")) { const int32 I = (int32)N(0) + Tm; if (I >= Tm && I < Tm + 4) Timers[I] = GetWorld()->GetTimeSeconds() + (float)N(1); return FDsVal(); }
	if (M == TEXT("IsFinishTimer")) { const int32 I = (int32)N(0) + Tm; return FDsVal(I < Tm || I >= Tm + 4 || GetWorld()->GetTimeSeconds() >= Timers[I]); }
	if (M == TEXT("SetNumber")) { const int32 I = (int32)N(0) + Nm; if (I >= Nm && I < Nm + 8) Numbers[I] = N(1); return FDsVal(); }
	if (M == TEXT("GetNumber")) { const int32 I = (int32)N(0) + Nm; return FDsVal(I >= Nm && I < Nm + 8 ? Numbers[I] : 0.0); }

	if (M == TEXT("GetLife")) return FDsVal((double)SubLife);
	if (M == TEXT("GetParam")) return FDsVal(SubPar.IsValidIndex((int32)N(0)) ? SubPar[(int32)N(0)].N : 0.0);
	if (M == TEXT("GetLastSubGoalResult")) return FDsVal(1.0);

	if (M == TEXT("GetNpcThinkParamID")) return FDsVal((double)(Mind == 210000 ? 210004 : Info->Think ? Info->Think : NpcId));
	if (M == TEXT("GetExcelParam")) switch ((int32)N(0)) { case 1: return FDsVal((double)Info->MaxHome); case 2: return FDsVal((double)Info->Home); case 3: return FDsVal((double)Info->BatHome); case 5: return FDsVal((double)Info->Start); case 8: return FDsVal((double)Info->Goal); default: return FDsVal(0.0); }

	static TSet<FString> Unknown; bool bOld = false; Unknown.Add(M, &bOld); if (!bOld) UE_LOG(LogTemp, Display, TEXT("Ds: script question %s (%s) is not answered"), *M, *Chr);
	if (M.StartsWith(TEXT("Is"), ESearchCase::CaseSensitive) || M.StartsWith(TEXT("Has"), ESearchCase::CaseSensitive)) return FDsVal(false);
	return FDsVal(0.0);
}

FDsVal ADsEnemy::Script(const TCHAR* Part)
{
	const FString* Name = Info ? Ds::Lua.Goals.Find(Mind ? Mind : Info->Goal) : nullptr; return Name ? RunLua(*Name + Part) : FDsVal();
}

FDsVal ADsEnemy::RunLua(const FString& Function)
{
	Ds::Lua.Host = [this](int32 Obj, const FString& M, const TArray<FDsVal>& A) { return Ask(Obj, M, A); };
	const FDsVal R = Ds::Lua.Call(Function, { FDsVal::Make(FDsVal::Obj, 1), FDsVal::Make(FDsVal::Obj, 2) }); Ds::Lua.Host = nullptr; return R;
}

void ADsEnemy::Drop() { for (const FDsGoal& G : Goals) if (G.Id == 95003) Over.Add(G.Name); Goals.Reset(); }

void ADsEnemy::Simple(int32 Id, float Life, std::initializer_list<double> P) { FDsGoal G; G.Id = Id; G.Life = Life; for (double V : P) G.P.Add(FDsVal(V)); Goals.Add(G); }

void ADsEnemy::ScriptActivate()
{
	if (!Info) return; if (bPlanned) Script(TEXT("_Terminate")); bPlanned = true; Recs.Reset(); SubLife = -1; for (int32 i = 4; i < 8; ++i) Timers[i] = 0; for (int32 i = 8; i < 16; ++i) Numbers[i] = 0;
	Script(TEXT("_Activate")); if (!Goals.Num()) Simple(2000, 0.5f, { 0 });
}

bool ADsEnemy::Tell(uint32 What)
{
	if (!What || !bAlert || bDead || bDeaf || !bLogic || GoalState == 0) return false; Event = What; bool b = false;
	const int32 K = Goals.IndexOfByPredicate([](const FDsGoal& G) { return G.Id == 95003; });
	if (K != INDEX_NONE) { const FString Name = Goals[K].Name; SubPar = Goals[K].P; SubLife = Goals[K].Life; InsertAt = K; b = RunLua(Name + TEXT("_Interupt")).True(); InsertAt = -1; SubLife = -1; }
	if (!b && (bPlanned || !Wit())) b = Script(TEXT("_Interupt")).True(); Event = 0; if (b) UE_LOG(LogTemp, Display, TEXT("Ds: %s answers what happened (%x) with goal %d"), *Chr, What, Goals.Num() ? Goals[0].Id : -1); return b;
}

void ADsEnemy::Heard(ADsFighter* By, int32 What)
{
	if (!bAlert || bDead || Target.Get() != By || What < 0 || What > 31) return;

	if (What == 1) { Noticed = 1; React = FMath::FRandRange(0.2f, 0.7f); return; }
	if (What == 9) bBroke = true;
	Told |= 1u << What;
}

void ADsEnemy::Points(int32 Judge, TArray<FSeg>& Out) const
{
	const TMap<int32, FDsBeh>* Beh = Ds::NBeh.Find(Var); const FDsBeh* H = Beh ? Beh->Find(Judge) : nullptr; const FDsAtk* A = H && H->Ref == 0 ? Ds::Atk.Find(H->Atk) : nullptr; if (!A) return;
	auto At = [this](const TPair<FName, FVector>& P) { return GetMesh()->GetBoneLocation(P.Key) + GetMesh()->GetBoneQuaternion(P.Key).RotateVector(P.Value); };
	for (const FVector& S : A->Shape) { const auto* P = Dmy.Find((int32)S.Y); if (!P) continue; const auto* Q = Dmy.Find((int32)S.Z); const FVector X = At(*P); Out.Add({ X, Q ? At(*Q) : X, (float)S.X * 100 }); }
}

FDsBlow ADsEnemy::BlowFor(int32 Judge)
{

	FDsBlow B; const TMap<int32, FDsBeh>* Beh = Ds::NBeh.Find(Var); const FDsBeh* H = Beh ? Beh->Find(Judge) : nullptr; if (!H) { Beh = Ds::NBeh.Find(Var / 1000 * 1000); H = Beh ? Beh->Find(Judge) : nullptr; }
	const FDsAtk* A = H && H->Ref == 0 ? Ds::Atk.Find(H->Atk) : nullptr; if (!A) return B;
	B.Phys = A->Phys * Ngp.Atk.X; B.Mag = A->Mag * Ngp.Atk.Y; B.Fire = A->Fire * Ngp.Atk.Z; B.Stam = A->Stam * Ngp.Stam; B.Push = A->Push; B.Lvl = A->Lvl; B.Rad = A->Rad; B.Of(*A); if (const TArray<int32>* Se = DsMagic::BlowHits(H->Atk)) B.Se = *Se; return B;
}

void ADsEnemy::Fire(int32 Judge)
{
	const TMap<int32, FDsBeh>* Beh = Ds::NBeh.Find(Var); const FDsBeh* H = Beh ? Beh->Find(Judge) : nullptr; if (!H || H->Ref != 1) return;
	const FDsShot* S = Ds::Shot.Find(H->Atk); if (!S) return;
	FVector Src = Chest() + GetActorForwardVector() * 60; if (const int32 Mk = ADsShot::Mark(Chr, Cur, Judge)) if (const auto* P = Dmy.Find(Mk)) Src = GetMesh()->GetBoneLocation(P->Key) + GetMesh()->GetBoneQuaternion(P->Key).RotateVector(P->Value); FVector Goal = Target.IsValid() ? Target->Chest() : Src + GetActorForwardVector() * 100; if (const ADsField::FFly* Fl = ADsField::Fly(H->Atk); Fl && Target.IsValid() && WasAt.Num() && (Fl->Sfx == 601 || Fl->Sfx == 22614)) { const double Then = GetWorld()->GetTimeSeconds() - 0.6; Goal = WasAt[0].Value; for (const auto& Q : WasAt) if (Q.Key <= Then) Goal = Q.Value; Goal.Z -= 40; }
	FVector Dir = Target.IsValid() ? (Goal - Src).GetSafeNormal() : GetActorForwardVector();
	if (bStuck) { const float Off = FRotator::NormalizeAxis(Dir.Rotation().Yaw - GetActorRotation().Yaw); if (FMath::Abs(Off) > 60) Dir = FRotator(0, GetActorRotation().Yaw + FMath::Clamp(Off, -60.f, 60.f), 0).Vector(); }
	ADsShot::Loose(this, H->Atk, Src, Src + Dir * FMath::Max(300.f, S->Dist * 100), FVector::ZeroVector, nullptr, Ngp.Atk);
}

int32 ADsEnemy::Made() const { return ADsField::Stuff(TEXT('N'), NpcId); }
FVector ADsEnemy::GuardCut() const { return Info ? FVector(Info->GP, Info->GM, Info->GF) : FVector(50, 0, 0); }
float ADsEnemy::GuardStam() const { return Info ? Info->GS : 20; }

static const FDsWep* DsGuardOf(const ADsFighter* F) { const FDsPerson* P = F->bPerson ? Ds::Person(F->Ent, F) : nullptr; return P ? Ds::Wep.Find(P->Left ? P->Left : P->Right) : nullptr; }
int32 ADsEnemy::GuardLevel() const { if (bPerson) { const FDsWep* W = DsGuardOf(this); return W ? W->GuardLv : 0; } return Info ? Info->GuardLv : 0; }
int32 ADsEnemy::GuardFloor(int32 Lvl) const { const FDsWep* W = bPerson ? DsGuardOf(this) : nullptr; return W ? Ds::GuardFloor(Lvl, W->Mot, false) : -1000; }
bool ADsEnemy::NoHurt0() const { return Info && Info->bNoHurt0; }

FVector2f ADsEnemy::PushRate(bool bBlock) const
{
	if (!bPerson) return Info ? FVector2f(Info->PushCut + (bBlock ? Info->PushGuard : 0), Info->PoiseUp / 100) : FVector2f::ZeroVector;
	FVector2f R = FVector2f::ZeroVector; if (const FDsPerson* P = Ds::Person(Ent, this)) for (int32 K : P->Arm) if (const FDsArm* A = Ds::Arm.Find(K)) R.X += A->PushCut;
	if (bBlock) if (const FDsWep* W = DsGuardOf(this)) R += FVector2f(W->PushGuard, W->PushBack);
	return R;
}

FVector ADsEnemy::DefenceTo(const FDsBlow& B) const { FVector D = Defence(); if (Info && !bPerson && B.Type >= 0 && B.Type < 3) D.X *= (100 + Info->DefKind[B.Type]) / 100; return D; }
FVector ADsEnemy::Defence() const { return Info ? FVector(Info->Def, Info->DefM, Info->DefF) : FVector(80, 80, 80); }

void ADsEnemy::Take(const FDsBlow& B, ADsFighter* From, const FVector& Where)
{
	if (bDead || DsOnline::Elsewhere(this, B, From, Where)) return;

	{ const int32 Id = Cur % 10000; if (!bLoopCur && Cur >= 0 && (Id == 160 || Id == 9930 || (Id >= 2000 && Id <= 2100)) && !Ended()) bGuard = false; }
	bCaught = false; const float Had = Hp; const bool bNew = Target.Get() != From; FDsBlow Q = B; if (bFirm || (bStuck && Chr != TEXT("c5000"))) { Q.Lvl = 0; Q.Push = 0; }   EventStay = -1; if (EventFlinch >= 0 && HasClip(EventFlinch) && !Q.bCritical) { Q.Lvl = 0; Super::Take(Q, From, Where); if (!bDead) Do(EventFlinch, 0.1f); EventFlinch = -1; } else Super::Take(Q, From, Where);
	if (!From || bDead || !bLogic || !Hostile(this, From)) return;

	HurtSum += FMath::Max(0.f, Had - Hp); FKnown* K = Known.FindByPredicate([From](const FKnown& X) { return X.Who.Get() == From; }); if (!K) { K = &Known.AddDefaulted_GetRef(); K->Who = From; } K->bFight = true; K->Hit = 3; K->Gone = 0; HurtAt = GetWorld()->GetTimeSeconds(); WitTold |= (bCaught ? 1u << 5 : 1u << 2) | (bNew ? 1u << 3 : 0u); if (bAlert) Told |= (bCaught ? 1u << 5 : 1u << 2) | (bNew ? 1u << 3 : 0u);
}

void ADsEnemy::Blocked(ADsFighter* By, bool bBroken) { bCaught = true; }

bool ADsEnemy::PairLives() const
{
	if (Chr != TEXT("c3040") || (Ent != 807 && Ent != 817)) return false;
	for (const auto& W : ADsFighter::All()) if (const ADsEnemy* E = Cast<ADsEnemy>(W.Get())) if (E != this && E->GetWorld() == GetWorld() && (E->Ent == 807 || E->Ent == 817) && !E->bDead) return true;
	return false;
}

void ADsEnemy::Die(ADsFighter* By)
{
	if (bDead) return; for (int32& Lk : Leak) if (Lk) { DsSound::Stop(this, Lk, 1.f); Lk = 0; } if (bAir) Wing(false);
	Super::Die(By);
	if (PoseDies()) {} else if (Down == 2 && HasClip(9700)) { Down = 4; Do(9700, 0.2f); MarkDeath(); }
	DsOnline::Fell(this, By); const bool bHis = !DsOnline::Guest(); Goals.Reset(); if (By && (By->Team == 10 || bBoss) && bHis) Ds::Killed(NpcId, Ds::MapName(GetWorld()));

	if (Info && Laid != 2 && bHis) { int32 k = 0; for (int32 Lot : Info->Lots) if (const TPair<FDsLot, int32>* L = Ds::Fixed.Find(Lot)) if (!L->Value || !Ds::Save.Flags.Contains(L->Value)) { if (L->Value) Ds::Save.Flags.Add(L->Value); ADsWorld::Drop(GetWorld(), L->Key.Cat, L->Key.Id, L->Key.Num, GetActorLocation() + FRotator(0, 72.f * k, 0).Vector() * (k ? 70.f : 0.f), ADsWorld::Rarity(Lot)); ++k; } }
	const APlayerController* const Own = GetWorld()->GetFirstPlayerController(); ADsPlayer* const Mine = Own ? Cast<ADsPlayer>(Own->GetPawn()) : nullptr; ADsFighter* const For = By && By != this && Team != 10 && Mine && !Mine->bDead && (By->Chr.StartsWith(TEXT("c5130")) || By->Chr.StartsWith(TEXT("c5120"))) ? (ADsFighter*)Mine : By;
	if (Info && Info->Souls > 0 && For && For->Team == 10)
	{
		Ds::Save.Souls += FMath::RoundToInt32(Info->Souls * Ngp.Souls * DsMagic::Souls(For));   if (ADsPlayer* Pl = Cast<ADsPlayer>(For); Pl && Pl->IsPlayerControlled()) ADsSouls::Fly(Pl, GetActorLocation()); if (For != By) UE_LOG(LogTemp, Display, TEXT("Ds: %s fell to the dragon: %d souls"), *Chr, FMath::RoundToInt32(Info->Souls * Ngp.Souls * DsMagic::Souls(For)));
	}

	if (Info && Laid != 2 && bHis && (Laid == 1 || (Info->Souls > 0 && For && For->Team == 10))) for (int32 Lot : Info->Lots) { const FDsLot L = Ds::Roll(Lot); if (L.Cat != DsNone && L.Id > 0) ADsWorld::Drop(GetWorld(), L.Cat, L.Id, L.Num, GetActorLocation(), ADsWorld::Rarity(Lot)); }

	if (bBoss && bHis && !PairLives())
	{
		static const TMap<FString, int32> Area = [] { TMap<FString, int32> M; for (const TArray<FString>& R : DsTables::Rows(TEXT("areasouls.txt"))) if (R.Num() > 1) M.Add(R[0], FCString::Atoi(*R[1])); return M; }();
		const int32* S = Area.Find(Chr); if (!S && Ds::MapName(GetWorld()) == TEXT("Latria")) S = Area.Find(TEXT("Latria"));   const int32 Give2 = S ? *S : 0; ADsEvents* Ev = ADsEvents::Of(GetWorld()); const bool bLater = Ev && Ev->Owe(Chr == TEXT("c3040") ? 807 : Ent, Give2); if (!bLater) Ds::Save.Souls += Give2; UE_LOG(LogTemp, Display, TEXT("Ds: %s fallen, area souls %d%s"), *Chr, Give2, bLater ? TEXT(", given when the script says so") : TEXT(""));
	}
	if (bBoss) Give(TEXT("@boss"));
	UE_LOG(LogTemp, Display, TEXT("Ds: %s (%d) killed, %d souls"), *Chr, NpcId, Info ? Info->Souls : 0);
}

void ADsEnemy::BeginPlay() { Super::BeginPlay(); }

void ADsEnemy::Seller()
{
	USkeletalMeshComponent* M = GetMesh(); const USkeletalMesh* S = M->GetSkeletalMeshAsset(); if (!S) return; int32 Kept = 0, Gone = 0;
	const FSkeletalMeshRenderData* Rd = S->GetResourceForRendering(); UMaterialInterface* Head = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ds/MI/c2000_dregling_merchant_head.c2000_dregling_merchant_head"), nullptr, LOAD_NoWarn | LOAD_Quiet); if (!Head) Head = DsCleanLib::Surface(TEXT("/Game/Ds/MI/c2000_dregling_merchant_head.c2000_dregling_merchant_head"));
	for (int32 i = 0; i < S->GetMaterials().Num(); ++i)
	{
		const FString N = S->GetMaterials()[i].MaterialSlotName.ToString().ToLower(); const bool bHead = N.Contains(TEXT("head")) || N.Contains(TEXT("eye")) || N.Contains(TEXT("teeth"));
		if (bHead) { ++Kept; if (Head && N.Contains(TEXT("head"))) M->SetMaterial(i, Head); continue; }
		++Gone; if (Rd) for (int32 L = 0; L < Rd->LODRenderData.Num(); ++L) for (int32 k = 0; k < Rd->LODRenderData[L].RenderSections.Num(); ++k) if (Rd->LODRenderData[L].RenderSections[k].MaterialIndex == i) M->ShowMaterialSection(i, k, false, L);
	}
	UE_LOG(LogTemp, Display, TEXT("Ds: merchant: %d parts of the head kept, %d of the body replaced, own skin %d"), Kept, Gone, Head ? 1 : 0); Add(TEXT("part_c2000_dregling_merchant"));
}

void ADsEnemy::Add(const FString& File)
{
	UDsFiles* F = UDsFiles::Get(this); USkeletalMesh* SM = F ? F->Skin(Chr, File) : nullptr; if (!SM) { UE_LOG(LogTemp, Warning, TEXT("Ds: part %s/%s is missing"), *Chr, *File); return; }
	USkeletalMeshComponent* C = NewObject<USkeletalMeshComponent>(this); C->SetupAttachment(GetMesh()); C->SetSkeletalMesh(SM); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->RegisterComponent(); C->SetLeaderPoseComponent(GetMesh()); F->ApplyMaterials(C); SkinParts.Add(C);
}

void ADsEnemy::Unseen(bool b)
{
	USkeletalMeshComponent* Me = GetMesh(); if (!Me) return;
	if (b)
	{
		TArray<USceneComponent*> Cs; Me->GetChildrenComponents(true, Cs); Cs.Add(Me);
		for (USceneComponent* X : Cs)
		{
			const bool bS = X->GetVisibleFlag(), bT = X->IsComponentTickEnabled(); if (!bS && !bT) continue;
			FHid* H = Hid.FindByPredicate([X](const FHid& Q) { return Q.C.Get() == X; }); if (!H) { H = &Hid.AddDefaulted_GetRef(); H->C = X; } H->bSeen |= bS; H->bTick |= bT;
			if (bS) X->SetVisibility(false); if (bT) X->SetComponentTickEnabled(false);
		}
		return;
	}
	if (!Hid.Num()) return; const TArray<FHid> L = MoveTemp(Hid); Hid.Reset();
	for (const FHid& H : L) if (USceneComponent* X = H.C.Get()) if (H.bTick) X->SetComponentTickEnabled(true);
	Me->TickAnimation(0, false); Me->RefreshBoneTransforms();
	for (const FHid& H : L) if (USceneComponent* X = H.C.Get()) if (H.bSeen && !(bBare && X == Me)) X->SetVisibility(true);
}

void ADsEnemy::Away(bool b, bool bHome)
{
	if (b == bAway) return; bAway = b; SetActorHiddenInGame(b); SetActorEnableCollision(!b); SetActorTickEnabled(!b); GetCharacterMovement()->SetComponentTickEnabled(!b);
	if (!b) { if (bHome) SetActorLocationAndRotation(HomePos + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3), FRotator(0, HomeYaw, 0), false, nullptr, ETeleportType::TeleportPhysics); Unseen(false); GetCharacterMovement()->SetComponentTickEnabled(true); Sleep = 0; }
}

void ADsEnemy::EventGoal(int32 Id, float Life, bool bWalk) { Drop(); FDsGoal G; G.Id = Id == 2019 ? 90001 : Id == 2001 ? 90003 : 90002; G.Life = Life >= 0 ? Life : Id == 2019 && EventNear < 330 ? -1 : 60; G.P.Add(FDsVal(bWalk ? 1.0 : 0.0)); Goals.Add(G); GoalState = 0; }

static int32 DsNavTri(const FDsMapData& M, const FVector& P)
{
	int32 Best = -1; double BD = 1e18;
	for (int32 i = 0; i < M.Tri.Num(); ++i)
	{
		if (FMath::Abs(M.Mid[i].Z - P.Z) > 500) continue; const double Near = FVector::Dist(M.Mid[i], P) - M.Wide[i]; if (Near > 0 && Near * Near >= BD) continue;
		const FVector Q = Ds::OnTri(M, i, P); const double D = FVector::DistSquared2D(Q, P) + FMath::Square(Q.Z - P.Z) * 2; if (D < BD) { BD = D; Best = i; }
	}
	return BD < FMath::Square(400.0) ? Best : -1;
}

bool ADsEnemy::Barred(const FVector& Dir, float Dt)
{
	if (bAir) return false;
	if ((BarAt -= Dt) > 0 && (Dir | BarDir) > 0.9) return bBar; BarAt = 0.1f; BarDir = Dir; bBar = false; const FDsMapData* M = Ds::Maps.Find(Ds::MapName(GetWorld())); if (!M || !M->Tri.Num()) return false;
	const FVector Me = GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), To = Me + Dir.GetSafeNormal2D() * GetCapsuleComponent()->GetScaledCapsuleRadius(); bool bMe = false, bTo = false;
	auto In = [](const FVector& P, const FVector& A, const FVector& B, const FVector& C) { auto Cr = [&P](const FVector& X, const FVector& Y) { return (Y.X - X.X) * (P.Y - X.Y) - (Y.Y - X.Y) * (P.X - X.X); }; const double a = Cr(A, B), b = Cr(B, C), c = Cr(C, A); return (a >= -1 && b >= -1 && c >= -1) || (a <= 1 && b <= 1 && c <= 1); };
	for (int32 i = 0; i < M->Tri.Num() && !(bMe && bTo); ++i)
	{
		if (FMath::Abs(M->Mid[i].Z - Me.Z) > 300) continue; const FVector A(M->V[M->Tri[i].I[0]]), B(M->V[M->Tri[i].I[1]]), C(M->V[M->Tri[i].I[2]]); bMe |= In(Me, A, B, C); bTo |= In(To, A, B, C);
	}
	return bBar = bMe && !bTo;
}

bool ADsEnemy::Ground(const FVector& Dir, float Metres) const
{
	const FDsMapData* M = Ds::Maps.Find(Ds::MapName(GetWorld())); if (!M || !M->Tri.Num()) return true; const FVector Me = Feet(), D = Dir.GetSafeNormal2D(); TArray<FVector> P; for (float S = 0; S < Metres + 0.01f; S += 0.5f) P.Add(Me + D * S * 100); TArray<bool> bIn; bIn.Init(false, P.Num());
	auto In = [](const FVector& Q, const FVector& A, const FVector& B, const FVector& C) { auto Cr = [&Q](const FVector& X, const FVector& Y) { return (Y.X - X.X) * (Q.Y - X.Y) - (Y.Y - X.Y) * (Q.X - X.X); }; const double a = Cr(A, B), b = Cr(B, C), c = Cr(C, A); return (a >= -1 && b >= -1 && c >= -1) || (a <= 1 && b <= 1 && c <= 1); };
	for (int32 i = 0; i < M->Tri.Num(); ++i)
	{
		if (FMath::Abs(M->Mid[i].Z - Me.Z) > 300 || FVector::DistSquared2D(M->Mid[i], Me) > FMath::Square(Metres * 100 + 3000.0)) continue; const FVector A(M->V[M->Tri[i].I[0]]), B(M->V[M->Tri[i].I[1]]), C(M->V[M->Tri[i].I[2]]);
		for (int32 k = 0; k < P.Num(); ++k) if (!bIn[k] && In(P[k], A, B, C)) bIn[k] = true;
	}
	return !bIn[0] || !bIn.Contains(false);
}

FVector ADsEnemy::Next(const FVector& To)
{
	if (bAir) return PathAt = To;
	PathAge += FMath::Max(GetWorld()->GetDeltaSeconds(), GetActorTickInterval()); const FVector Me = GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	if (bNoWay && PathAge < 1.2f) return PathAt = To;
	if (PathAge < 0.4f && FVector::Dist2D(Me, PathAt) > 40) return PathAt;
	bNoWay = false;
	const FVector Was = PathAt; PathAge = FMath::FRandRange(0.f, 0.15f); PathAt = To; const FDsMapData* M = Ds::Maps.Find(Ds::MapName(GetWorld())); if (!M || !M->Tri.Num()) return To;
	const TSet<int32>& Ledge = DsOrder::Drops(Ds::MapName(GetWorld())); const bool bWas = bLeap; bLeap = false;
	const int32 S = DsNavTri(*M, Me), E = DsNavTri(*M, To);

	if (bWas && S >= 0 && !Ledge.Contains(S) && GetCharacterMovement()->IsMovingOnGround() && Me.Z - Ds::OnTri(*M, S, Me).Z > 100) if (const FVector On = (Was - Me).GetSafeNormal2D(); !On.IsZero()) { bLeap = true; return PathAt = Me + On * 120; }
	if (S < 0 || E < 0 || S == E) return To;
	struct FOpen { double F; int32 I; bool operator<(const FOpen& O) const { return F < O.F; } }; TArray<FOpen> Open; TMap<int32, double> G; TMap<int32, int32> From; Open.HeapPush({ 0, S }); G.Add(S, 0); bool bOk = false; int32 Steps = 0;
	while (Open.Num() && ++Steps < 6000)
	{
		FOpen O; Open.HeapPop(O); if (O.I == E) { bOk = true; break; } const double D = G[O.I];
		for (int32 j = 0; j < 3; ++j) { const int32 K = M->Tri[O.I].N[j]; if (K < 0 || (Ledge.Num() && (Ledge.Contains(K) || Ledge.Contains(O.I)) && M->Mid[K].Z > M->Mid[O.I].Z + 5)) continue;   const double N = D + FVector::Dist(M->Mid[O.I], M->Mid[K]) + (M->DoorW[O.I * 3 + j] < 10 ? 500 : 0);   const double* Old = G.Find(K); if (Old && *Old <= N) continue; G.Add(K, N); From.Add(K, O.I); Open.HeapPush({ N + FVector::Dist(M->Mid[K], M->Mid[E]), K }); }
	}
	if (!bOk) { bNoWay = true; return To; }
	TArray<int32> Way; for (int32 I = E; I != S; I = From[I]) Way.Insert(I, 0); Way.Insert(S, 0);
	auto Gate = [M, &Way](int32 i, FVector& A, FVector& B) { const int32 t = Way[i]; int32 J = -1; for (int32 j = 0; j < 3; ++j) if (M->Tri[t].N[j] == Way[i + 1] && (J < 0 || M->DoorW[t * 3 + j] > M->DoorW[t * 3 + J])) J = j; if (J < 0) return false; A = FVector(M->Door[(t * 3 + J) * 2]); B = FVector(M->Door[(t * 3 + J) * 2 + 1]); return true; };

	if (Ledge.Num()) for (int32 i = 0; i + 1 < Way.Num(); ++i)
	{
		if (!Ledge.Contains(Way[i]) || Ledge.Contains(Way[i + 1])) continue; double Top = -1e9; for (int32 k = i; k >= 0 && Ledge.Contains(Way[k]); --k) for (int32 v : M->Tri[Way[k]].I) Top = FMath::Max(Top, (double)M->V[v].Z); if (FMath::Abs(Top - Me.Z) > 150) continue; FVector A, B; if (!Gate(i, A, B)) break;
		A.Z = B.Z = Me.Z; const FVector Dg = (B - A).GetSafeNormal() * FMath::Min(40.0, FVector::Dist(A, B) * 0.4), Q = FMath::ClosestPointOnSegment(Me, A + Dg, B - Dg); if (FVector::Dist2D(Q, Me) > 160) break;
		FVector Out(-(B - A).Y, (B - A).X, 0); Out.Normalize(); if ((Out | (M->Mid[Way[i + 1]] - A)) < 0) Out = -Out; bLeap = true; if (!bWas) UE_LOG(LogTemp, Display, TEXT("Ds: %s (%d) goes over the ledge at %s"), *Chr, Ent, *Q.ToCompactString()); return PathAt = Q + Out * 120;
	}

	auto Cr = [](const FVector& A, const FVector& B) { return A.X * B.Y - A.Y * B.X; }; TArray<FVector> Da, Db;
	for (int32 i = 0; i + 1 < Way.Num(); ++i)
	{
		FVector A, B; if (!Gate(i, A, B)) return To; if (Cr(M->Mid[Way[i + 1]] - M->Mid[Way[i]], A - B) > 0) Swap(A, B);
		const double W = FVector::Dist2D(A, B), In = W > 1 ? FMath::Min(0.45, GetCapsuleComponent()->GetScaledCapsuleRadius() * 1.1 / W) : 0; Da.Add(FMath::Lerp(A, B, In)); Db.Add(FMath::Lerp(B, A, In));
	}
	Da.Add(To); Db.Add(To); FVector Ap = Me, L = Me, R = Me; bool bSet = false; int32 iL = 0, iR = 0;
	for (int32 i = 0, Safe = 0; i < Da.Num() && Safe < 4000; ++Safe)
	{
		const FVector A1 = Da[i], B1 = Db[i]; if (i + 1 < Da.Num() && FVector::Dist2D((A1 + B1) / 2, Ap) < 25) { ++i; continue; }
		if (!bSet) { L = A1; R = B1; iL = iR = i++; bSet = true; continue; }
		const bool bR = Cr(R - Ap, A1 - Ap) > 0, bL = !bR && Cr(L - Ap, B1 - Ap) < 0;
		if (bR || bL) { const FVector C = bR ? R : L; if (FVector::Dist2D(C, Me) > 45) return PathAt = C; Ap = C; i = (bR ? iR : iL) + 1; bSet = false; continue; }
		if (Cr(L - Ap, A1 - Ap) >= 0) { L = A1; iL = i; } if (Cr(R - Ap, B1 - Ap) <= 0) { R = B1; iR = i; } ++i;
	}
	return To;
}

int32 ADsEnemy::Pas(int32 Side, bool bWalk) const
{
	if (const FDsGait* Q = Info && !bPerson ? Ds::Gaits.Find(Info->Gait[FMath::Clamp(MoveSet, 0, 2)]) : nullptr) for (const int32 K : { bWalk ? -1 : Q->Dash[Side], Q->Walk[Side] }) if (K >= 0 && HasClip(ClipFor(K))) return ClipFor(K);

	const int32 K = ClipFor(bGuard && !bPerson && HasClip(ClipFor(9100 + Side)) ? 9100 + Side : Side == 0 && !bWalk ? 500 : 200 + Side); return HasClip(K) ? K : ClipFor(200);
}

int32 ADsEnemy::Rest() const
{
	const FDsGait* Q = Info && !bPerson ? Ds::Gaits.Find(Info->Gait[FMath::Clamp(MoveSet, 0, 2)]) : nullptr; return Q && Q->Stay >= 0 && HasClip(ClipFor(Q->Stay)) ? ClipFor(Q->Stay) : ClipFor(bGuard && !bPerson && HasClip(ClipFor(9900)) ? 9900 : 0);
}

void ADsEnemy::Walk(const FVector& To, const FVector& Look, bool bWalk, float Dt)
{
	if (Busy()) { if (!WalkOpen()) return; bBusy = false; }
	if (Fly(To, Look, bWalk, Dt)) return; Sets(); FaceTo(Look, Dt, Turn); const FVector Go = (To - GetActorLocation()).GetSafeNormal2D(); if (bStuck || Go.IsZero()) return;

	const double Rel = FRotator::NormalizeAxis(Go.Rotation().Yaw - GetActorRotation().Yaw); const int32 Side = FMath::Abs(Rel) <= 45 ? 0 : FMath::Abs(Rel) >= 135 ? 1 : Rel < 0 ? 2 : 3, K = Pas(Side, bWalk); if (!HasClip(K)) return;
	if (bLeap && Side == 0) GetCharacterMovement()->bCanWalkOffLedges = true; Play(K, 0.2f, true); const float V = Pace(K); GetCharacterMovement()->MaxWalkSpeed = V > 30 ? V : 150; AddMovementInput(Go, 1, true);

	const bool bHits = Info && (Info->Smash > 0 || (bPerson && Info->Smash == 0)), bEnds = Info && Info->WallHome > 0 && !bPerson;
	if ((!bHits && !bEnds) || !GetCharacterMovement()->IsMovingOnGround()) return; StuckFor = GetVelocity().Size2D() < GetCharacterMovement()->MaxWalkSpeed * 0.2f ? StuckFor + Dt : 0; if (StuckFor < 0.3f) return; StuckFor = 0;
	FHitResult H; FCollisionQueryParams Q(NAME_None, false, this); const FVector Me = GetActorLocation(); const UCapsuleComponent* C = GetCapsuleComponent(); const ADsBreak* Br = ADsBreak::Of(GetWorld());
	if (FMath::Abs(Rel) < 45 && GetWorld()->SweepSingleByChannel(H, Me, Me + Go * 50, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(C->GetScaledCapsuleRadius() * 0.9f, C->GetScaledCapsuleHalfHeight() * 0.7f), Q) && !Cast<APawn>(H.GetActor()))
		if (H.GetComponent() && H.GetComponent()->GetCollisionObjectType() == ECC_Vehicle) bWalled = bEnds && !bArena;
		else if (Br && bHits && Br->Touch(H.ImpactPoint))
		{

			if (FVector::Dist2D(Me, BlowAt) > 100) { BlowAt = Me; Blows = 0; } if (++Blows <= 6) { bSmash = true; UE_LOG(LogTemp, Display, TEXT("Ds: %s (%d) strikes what stands in its way"), *Chr, Ent); }
		}
}

void ADsEnemy::Stand(float Dt, bool bLook)
{
	if (bAlert && EventStay >= 900000) EventStay = -1; if (Busy()) return; int32 Ev = EventLoop >= 0 ? EventLoop : !Stirred() ? EventStay : -1; if (Ev >= 0 && Ev < 10000 && Ev == EventStay) { const int32 Sp = Speak && HasClip(780000 + Ev) ? 780000 + Ev : 770000 + Ev; if (HasClip(Sp)) Ev = Sp; } Sets(); const int32 K = Ev >= 0 && HasClip(Ev) ? Ev : Rest();
	if (bLook && (Target.IsValid() || Aware == 1)) { const FVector At = Target.IsValid() ? Target->GetActorLocation() : HeardAt; if (K == Rest()) Steps(At); FaceTo(At, Dt, Turn); }
	if (Stepped < 0 || Cur != Stepped || Ended()) { Stepped = -1; Play(K, 0.25f, true); }
}

void ADsEnemy::Steps(const FVector& At)
{
	if (bPerson || !Info || (Stepped >= 0 && Cur == Stepped && !Ended())) return; const FDsGait* Q = Ds::Gaits.Find(Info->Gait[FMath::Clamp(MoveSet, 0, 2)]); if (!Q || (At - GetActorLocation()).SizeSquared2D() < 25) return;
	const float To = FRotator::NormalizeAxis((At - GetActorLocation()).Rotation().Yaw - GetActorRotation().Yaw); if (FMath::Abs(To) < 90) return;
	const int32 S = ClipFor(Q->Turn[(To < 0 ? 0 : 1) + (FMath::Abs(To) >= 150 ? 2 : 0)]); if (HasClip(S) && Play(S, 0.15f, false)) Stepped = S;
}

void ADsEnemy::Unfold()
{
	auto Put = [this](int32 At, int32 Id, float Life, std::initializer_list<double> P) { FDsGoal Q; Q.Id = Id; Q.Life = Life; for (double V : P) Q.P.Add(FDsVal(V)); Goals.Insert(Q, At); };
	for (int32 n = 0; n < 4 && Goals.Num(); ++n)
	{
		{ const int32 Id = Goals[0].Id; if (Id != 2107 && Id != 2108 && Id != 2109 && Id != 2114) return; } const FDsGoal G = Goals[0]; FVector P;
		switch (G.Id)
		{

		case 2108: Goals.RemoveAt(0); Put(0, 2100, 5, { 7, -2, 4 }); return;

		case 2109: Goals.RemoveAt(0); Put(0, 2015, 10, { G.N(0), G.N(1), G.N(0), 0, G.N(3, -1) }); Put(1, 2110, 10, { G.N(2), G.N(0), 4 }); return;

		case 2114: Goals.RemoveAt(0); if (!(PlaceOf((int32)G.N(1), 0, 0, P) && Facing(P, (float)G.N(2, 10)))) { Put(0, 2106, G.Life, { G.N(0), G.N(1), 4, 0 }); return; } break;

		case 2107:
		{
			const double Now2 = GetWorld()->GetTimeSeconds(); if (!G.bStarted) { Goals[0].bStarted = true; Goals[0].Yaw0 = (float)Now2; } else if (Gap(Target.Get()) < G.N(2)) { Goals.RemoveAt(0); break; } else if (G.Life >= 0 && Now2 - G.Yaw0 > G.Life) { Drop(); return; }
			Put(0, 2020, 5, { G.N(0), G.N(1), G.N(2) }); return;
		}
		default: return;
		}
	}
}

bool ADsEnemy::RunGoal(float Dt)
{
	if (!Busy() || MindOpen()) Unfold();
	if (!Goals.Num()) return false;
	FDsGoal& G = Goals[0]; G.T += Dt; ADsFighter* V = Target.Get(); const float D = Gap(V); bool bDone = false; const FVector Me = GetActorLocation(), Foot = Feet();
	const bool bHolds = bShield && bAlert; auto Guard = [&](int32 I) { bGuard = !Busy() && (bHolds || G.N(I, -1) > 0); };
	auto Fail = [&]() { Drop(); bGuard = bHolds && !Busy(); return false; };
	if (G.Id >= 2100 && G.Id <= 2112 && G.Id != 2101)
	{

		if (!G.bStarted)
		{
			if (Busy() && !MindOpen()) { if (G.T > 8) Goals.RemoveAt(0); return false; }

			const bool bOwn = G.Id == 2106 || G.Id == 2112; const float Half = G.Id == 2112 && G.N(4, -1) >= 0 ? (float)G.N(4) : bOwn ? 10.f : 45.f, Most = bOwn && G.N(3) >= 0 ? (float)G.N(3) : 1.5f; FVector To;
			if (G.Id != 2104 && G.Id != 2105 && G.N(1) >= 0 && PlaceOf((int32)G.N(1), 0, 0, To) && !Facing(To, Half) && G.Yaw0 < Most) { G.Yaw0 += Dt; if (!Busy()) Stand(Dt, false); if (!Busy() || MindOpen()) FaceTo(To, Dt, Turn); return false; }
			if (Chr == TEXT("c5000"))
			{
				static TWeakObjectPtr<UWorld> In; static double Stab = -99, Throw = -99; const double Tn = GetWorld()->GetTimeSeconds(); if (In.Get() != GetWorld()) { In = GetWorld(); Stab = Throw = -99; }
				const bool bFar = (int32)G.N(0) == 3010; double& L = bFar ? Throw : Stab;
				if (bFar || D < 4.5f) { if (Tn >= L && Tn - L < (bFar ? 7.0 : 3.0)) { Goals.RemoveAt(0); return false; } L = Tn; }
			}
			const int32 K = Strike((int32)G.N(0)); if (!HasClip(K)) { static TSet<FString> Said; bool bSaid = false; Said.Add(FString::Printf(TEXT("%s %d"), *Chr, K), &bSaid); if (!bSaid) UE_LOG(LogTemp, Warning, TEXT("Ds: %s has no move %d"), *Chr, K); Goals.RemoveAt(0); return false; }

			const double T = GetWorld()->GetTimeSeconds(); ++Strikes; UE_LOG(LogTemp, Display, TEXT("Ds: %s strikes %d (goal %d) at %.1f m, %.2f s after the last, %s, rank %d"), *Chr, K, G.Id, D, StruckAt < 0 ? 0.0 : T - StruckAt, Busy() ? TEXT("out of the running clip") : TEXT("from standing"), Rank);
			StruckAt = T; bLanded = bBroke = false; bGuard = false; Do(K, 0.1f); StruckCur = Cur; G.bStarted = true; G.T = 0;

			if (G.Id == 2105 && D >= G.N(2)) Drop(); return false;
		}
		FVector To; if (Mv && G.Id != 2104 && G.N(1) >= 0 && !Ds::NoTurn(Chr, Cur, Now(), Mv->Hold) && PlaceOf((int32)G.N(1), 0, 0, To)) FaceTo(To, Dt, Turn);

		if (!(!Busy() || !Striking() || ((G.Id == 2102 || G.Id == 2103 || G.Id == 2110) && ComboOpen()))) return false;

		if (G.Id == 2103 && !bBroke) return Fail();

		if (!bLanded && G.P.Num() > 2 && (G.Id == 2100 || G.Id == 2102 || G.Id == 2104 || G.Id == 2106 || (G.Id == 2112 && !G.B(5)))) { const int32 Kd = (int32)G.N(2, 4); const float Lim = Kd == 0 ? Info->Near : Kd == 1 ? Info->Mid : Kd == 2 ? Info->Far : Kd == 3 ? Info->Out : MAX_flt; if (Kd >= 0 && Kd < 4 && D > Lim) return Fail(); }
		Goals.RemoveAt(0); return true;
	}

	if (Busy() && !MindOpen()) { G.T -= Dt; return false; }
	if (G.Life >= 0 && G.T > G.Life && G.Id != 95003) { if (G.Id == 90001) GoalState = -1; if (G.Id >= 90002) GoalState = 1;

		const bool bFine = G.Id == 2000 || G.Id == 2101 || ((G.Id == 2017 || G.Id == 2002) && G.B(4)) || G.Id >= 90000 || G.Id < 100;
		if (!bFine) return Fail(); Goals.RemoveAt(0); bGuard = bHolds && !Busy(); return true; }
	if (bWings && (G.Id == 2021 || G.Id == 305083 || G.Id == 305094 || G.Id == 305095)) { if (!Wings(G, Dt)) return false; Goals.RemoveAt(0); return true; }
	const FVector At = V ? V->GetActorLocation() : HomePos, Away = (Me - At).GetSafeNormal2D();
	switch (G.Id)
	{
	case 2015: case 2019:
	{

		const bool bTo = G.Id == 2015; if (bTo) Guard(4); const int32 S = bTo ? 0 : (int32)G.N(1); const double Far = G.N(bTo ? 1 : 2), R = GetCapsuleComponent()->GetScaledCapsuleRadius(); FVector To;
		if (!PlaceOf((int32)G.N(0), S, (float)Far, To) || (S > 0 ? FVector::Dist2D(Foot, To) <= FMath::Max(R, 25.0) : FMath::Max(0.0, FVector::Dist(Foot, To) - R) / 100 <= Far)) { bDone = true; if ((int32)G.N(0) == 103) NextPoint(); } else Walk(Next(To), PathAt, G.B(bTo ? 3 : 4), Dt); break;
	}

	case 2016: Guard(4); if (!V || D >= G.N(1) || Barred(Away, Dt)) bDone = true; else if (G.N(2) == -1) Walk(Me + Away * 200, Me + Away * 200, G.B(3), Dt); else Walk(Me + Away * 200, At, G.B(3), Dt); break;
	case 2018: Guard(5); if (!V || (D >= G.N(1) && D <= G.N(2))) bDone = true; else if (D < G.N(1)) { if (Barred(Away, Dt)) bDone = true; else Walk(Me + Away * 200, At, G.B(4), Dt); } else Walk(Next(DsFeet(V)), PathAt, G.B(4), Dt); break;
	case 2017:
	{

		Guard(5); if (!V) { bDone = true; break; } const float Y = (Me - At).Rotation().Yaw; if (!G.bStarted) { G.bStarted = true; G.Yaw0 = Y; } const bool bR = G.N(1) > 0;
		if (FMath::Abs(FRotator::NormalizeAxis(Y - G.Yaw0)) >= FMath::Max(5.0, G.N(2, 30))) { bDone = true; break; }
		const FVector F = (At - Me).GetSafeNormal2D(), Sd = FVector(-F.Y, F.X, 0) * (bR ? 1 : -1); if (Barred(Sd, Dt)) { bDone = true; break; } Walk(Me + Sd * 200, At, G.B(3), Dt); break;
	}
	case 2002:
	{

		Guard(5); if (!V) { bDone = true; break; } const int32 S = (int32)G.N(1); const double Off = FRotator::NormalizeAxis((Me - At).Rotation().Yaw - V->GetActorRotation().Yaw - (S == 2 ? 180 : S == 3 ? -90 : S == 4 ? 90 : 0));
		if (FMath::Abs(Off) <= G.N(2, 30) / 2) { bDone = true; break; } const bool bR = Off > 0; const FVector F = (At - Me).GetSafeNormal2D(), Sd = FVector(-F.Y, F.X, 0) * (bR ? 1 : -1);
		if (Barred(Sd, Dt)) bDone = true; else Walk(Me + Sd * 200, At, G.B(3), Dt); break;
	}

	case 2001: { FVector To; if (!PlaceOf((int32)G.N(0), 0, 0, To)) { bDone = true; break; } Stand(Dt, false); if (!Busy()) FaceTo(To, Dt, Turn); bDone = Facing(To, G.N(1) > 0 ? (float)G.N(1) : 10.f); break; }
	case 95010: Goals.RemoveAt(0); ScriptActivate(); return true;
	case 90001: if (FVector::Dist2D(Me, EventAt) < EventNear) { GoalState = 1; bDone = true; } else Walk(Next(EventAt), PathAt, G.B(0), Dt); break;
	case 90002: Stand(Dt, true); break;
	case 90003: { FVector P; if (!Spot(20, P) || Facing(P, 10)) { GoalState = 1; bDone = true; } else { Stand(Dt, false); if (!Busy()) FaceTo(P, Dt, Turn); } break; }

	case 95003: SubPar = G.P; RunLua(FString(G.Name) + TEXT("_Terminate")); bDone = true; break;
	case 2101: if (Busy()) bBusy = false;   bGuard = true; Stand(Dt, true); break;
	case 2014: case 2020: case 2113:
		if (!G.bStarted)
		{

			FVector To; if (G.Id == 2020 && G.N(1) >= 0 && G.Yaw0 < (G.N(2) < 0 ? 1.5f : (float)G.N(2)) && PlaceOf((int32)G.N(1), 0, 0, To) && !Facing(To, 10)) { G.Yaw0 += Dt; Stand(Dt, false); FaceTo(To, Dt, Turn); break; }
			const int32 S = (int32)G.N(3); if (G.Id == 2020 && G.N(4) > 0 && !Ground(S == 2 ? -GetActorForwardVector() : S == 3 ? -GetActorRightVector() : S == 4 ? GetActorRightVector() : GetActorForwardVector(), (float)G.N(4))) return Fail();
			const int32 K = Strike((int32)G.N(0)); G.bStarted = true; if (HasClip(K)) { bGuard = false; Do(K, 0.1f); StruckCur = Cur; return false; }
		}
		bDone = !Busy() || !Striking() || ComboOpen(); break;
	case 4:
	{
		bGuard = false; const FVector H = HomePos; if (FVector::Dist2D(Me, H) < 80) bDone = true; else Walk(Next(H), PathAt, true, Dt); break;
	}

	case 5: bGuard = false; if (!Rounds(Dt)) { Stand(Dt, false); if (!Busy() && FMath::Abs(FRotator::NormalizeAxis(GetActorRotation().Yaw - HomeYaw)) > 5) FaceTo(Me + FRotator(0, HomeYaw, 0).Vector() * 100, Dt, 60); } break;

	case 0: case 1: case 2: case 3: case 2000: bGuard = bHolds && !Busy(); Stand(Dt, (G.Id == 2000 && G.N(0) >= 0) || (G.Id == 2 && G.N(1, -1) >= 0 && G.N(1) < 10)); if (G.Life < 0 && G.T > 1) bDone = true; break;
	default:

		if (const FString* S = Ds::Lua.Goals.Find(G.Id))
		{

			const FString Name = *S; const float L = G.Life; FDsGoal E; E.Id = 95003; E.Name = Name; E.P = G.P; E.Life = L; SubPar = E.P; SubLife = L; Goals[0] = E; InsertAt = 0; RunLua(Name + TEXT("_Activate")); InsertAt = -1; SubLife = -1; return true;
		}
		bDone = true; break;
	}
	if (bDone && Goals.Num()) { Goals.RemoveAt(0); bGuard = bHolds && !Busy(); }
	return bDone;
}

bool ADsEnemy::Downed()
{
	if (Chr != TEXT("c5010") || !HasClip(9910) || !HasClip(9900) || !HasClip(9920)) return false;
	const int32* C = Command.Find(0); ADsEvents* Ev = ADsEvents::Of(GetWorld());
	if (Down == 0) { if (!C || *C != 850) return false; Command.Remove(0); Down = 1; Goals.Reset(); bGuard = false; Do(9910, 0.2f); UE_LOG(LogTemp, Display, TEXT("Ds: %s falls (command 850)"), *Chr); if (Ev) Ev->Said(this, 1101); return true; }
	if (Down == 1) { if (!Ended()) return true; Down = 2; if (Play(9900, 0.2f, true)) bBusy = true; return true; }
	if (Down == 2) { if (!C || *C != 851) return true; Command.Remove(0); Down = 3; Do(9920, 0.2f); UE_LOG(LogTemp, Display, TEXT("Ds: %s gets up (command 851)"), *Chr); return true; }
	if (Down == 3) { if (!Ended()) return true; Down = 0; bBusy = false; Goals.Reset(); if (Ev) Ev->Said(this, 1100); return false; }
	return false;
}

void ADsEnemy::Think(float Dt)
{
	if (!Info || bDead) return;
	if (Downed() || Posed()) return;
	if (!bLogic) { Stand(Dt, false); return; }
	Ranks(GetWorld()); if (Order(Dt)) return;   Sets();
	Sense(Dt);

	if (!Busy() || MindOpen())
	{
		if (bAlert && Target.IsValid())
		{
			if (Noticed > 0) { Noticed -= Dt; if (Noticed > 0 && Noticed < 1 - React) { Noticed = 0; Told |= 1u << 1; } }
			for (const auto& P : Zones) if (InZone(P.Key)) { Told |= 1u << 16; break; }
			if (Told) { const uint32 Q = Told; Told = 0; Tell(Q); } HurtSum = 0;
		}

		if (bSmash) { bSmash = false; if (!bDeaf) Drop(); Simple(2104, -1, { (double)Info->Smash, -2, 4 }); if (Goals.Num() > 1) { const FDsGoal G = Goals.Pop(); Goals.Insert(G, 0); } bReplan = false; }

		if (bWalled) { bWalled = false; if (GoalState != 0) { UE_LOG(LogTemp, Display, TEXT("Ds: %s (%d) comes to the end of its ground"), *Chr, Ent); Drop(); EndFight(); Simple(4, Info->WallHome, {}); bReplan = false; } }
		if (bReplan)
		{
			bReplan = false; Drop(); if (GoalState == 0) GoalState = -1; bGuard = bShield && bAlert && !Busy(); if (!bAlert) EndFight();
			if (Aware == 0 && !(Route.Num() && bRouteSelf) && FVector::Dist(Feet(), HomePos) > 500) Simple(4, 60, {});
		}
		if (Over.Num()) { const TArray<FString> O = MoveTemp(Over); Over.Reset(); for (const FString& F : O) RunLua(F + TEXT("_Terminate")); }
		if (const TPair<FString, FString>* W = Wit())
		{
			if (bHelps && !bAlert && (HelpIn -= Dt) <= 0) { HelpIn = 0.5; if (HelpNear(16)) WitTold |= 1u << 19; }
			for (const auto& P : Zones) if (InZone(P.Key)) { WitTold |= 1u << 16; break; }
			if (WitTold) { const uint32 Q = WitTold; WitTold = 0; Own(Q); }
			if (!Goals.Num()) Plan();
		}
		else if (Aware > 0 && !Goals.Num()) Plan();
	}

	if (Goals.Num())
	{
		for (int32 n = 0, Ends = 0; n < 10 && Ends < 2 && Goals.Num(); ++n) { const int32 Id = Goals[0].Id; if (!RunGoal(n ? 0.f : Dt)) break; if (Id != 95003 && Id < 100000) ++Ends; }
	}
	else if (!bAlert && !Busy() && Rounds(Dt)) {}
	else if (!Busy()) { bGuard = false; Stand(Dt, false); if (!bAlert && FMath::Abs(FRotator::NormalizeAxis(GetActorRotation().Yaw - HomeYaw)) > 5) FaceTo(GetActorLocation() + FRotator(0, HomeYaw, 0).Vector() * 100, Dt, 60); }
	if (!Busy()) Stam = FMath::Min(StamMax, Stam + StamRec * Dt);
}

void ADsEnemy::Tick(float Dt)
{
	Super::Tick(Dt);
	if (LeakOn && !bDead && (LeakIn -= Dt) <= 0) { LeakIn = 0.3f; for (int32 k = 0; k < 2; ++k) if ((LeakOn & (1 << k)) && (!Leak[k] || !DsSound::Alive(this, Leak[k]))) { const FName Bn = k ? TEXT("r_calf") : TEXT("l_calf"); Leak[k] = DsSound::Cue(this, TEXT("c5010_soul_foot_dmg_lp"), GetMesh()->GetSocketLocation(Bn), GetMesh(), 1, Bn); } }
	if (!Info) return;
	if (bDead) PoseLies();

	if (bDead && Down == 1 && Ended()) { Down = 4; Do(9700, 0.2f); } else if (bDead && Down == 4 && Ended() && HasClip(9710)) { Down = 5; if (Play(9710, 0.2f, true)) bBusy = true; }

	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const float PlayerDist = FMath::Min(PC && PC->GetPawn() ? float(FVector::Dist(GetActorLocation(), PC->GetPawn()->GetActorLocation()) / 100) : 999.f, DsOnline::Hosts() ? float(DsOnline::Nearest(GetActorLocation())) : 999.f);
	if (bAway) return;
	if (!bFreed && (Settled += Dt) > 1.5f)
	{
		bFreed = true; UCapsuleComponent* K = GetCapsuleComponent(); FCollisionQueryParams Q(NAME_None, false, this); FCollisionResponseParams A; K->InitSweepCollisionParams(Q, A); TArray<FOverlapResult> Ov; TSet<UPrimitiveComponent*> In; GetWorld()->OverlapMultiByChannel(Ov, K->GetComponentLocation(), FQuat::Identity, K->GetCollisionObjectType(), K->GetCollisionShape(), Q, A);
		for (const FOverlapResult& X : Ov) if (UPrimitiveComponent* B = X.GetComponent()) if (X.bBlockingHit && Cast<ADsObj>(B->GetOwner())) In.Add(B);
		if (In.Num() > 2) { for (UPrimitiveComponent* B : In) K->IgnoreComponentWhenMoving(B, true); UE_LOG(LogTemp, Display, TEXT("Ds: %s %d stands in %d things of the level: they do not stop it"), *Chr, Ent, In.Num()); }
	}
	if (!bLogic && !bDead)
	{
		UCharacterMovementComponent* Walk0 = GetCharacterMovement(); const bool bStill = PlayerDist > 70 && GetWorld()->GetTimeSeconds() > Awaited + 1 && Settled > 2.5f && Walk0->IsMovingOnGround() && Walk0->Velocity.IsNearlyZero(1) && GetPendingMovementInputVector().IsNearlyZero();
		if (bStill != bStands) { bStands = bStill; Walk0->SetComponentTickEnabled(!bStill); }
	}
	else if (bStands) { bStands = false; GetCharacterMovement()->SetComponentTickEnabled(true); }
	if (Target.IsValid() && bAlert) { const double Tn = GetWorld()->GetTimeSeconds(); WasAt.Emplace(Tn, Target->Chest()); int32 Old = 0; while (Old < WasAt.Num() - 1 && WasAt[Old].Key < Tn - 1.2) ++Old; if (Old > 8) WasAt.RemoveAt(0, Old); } else WasAt.Reset();
	if (Chr == TEXT("c3110") && Cur == 3301 && !bDead)
	{
		if (Now() > 1.05f && GetMesh()->GetVisibleFlag()) GetMesh()->SetVisibility(false, false);
		if (Now() >= 1.5f) { if (ADsEvents* Ev = ADsEvents::Of(GetWorld())) Ev->Said(this, 1000); DsGive::Rest(this); UE_LOG(LogTemp, Display, TEXT("Ds: the crystal lizard %d is gone"), Ent); Away(true, false); return; }
	}
	const bool bWaits = bArena && !bAlert && (Chr == TEXT("c5000") || Chr == TEXT("c5001"));
	if (PlayerDist > 70 && (!bArena || bWaits) && bLogic && GetWorld()->GetTimeSeconds() > Awaited) { if (!bDead) { Sleep += Dt; if (Sleep > 2) { DsGive::Rest(this); SetActorTickEnabled(false); GetCharacterMovement()->SetComponentTickEnabled(false); Unseen(true); } } return; }
	if (Sleep > 0) { Sleep = 0; SetActorTickEnabled(true); GetCharacterMovement()->SetComponentTickEnabled(true); Unseen(false); }

	if (PlayerDist < 40 && GetMesh()->VisibilityBasedAnimTickOption == EVisibilityBasedAnimTickOption::AlwaysTickPose) GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	{
		const bool bIdle = PlayerDist > 25 && !bArena && !bBoss && !Ds::InView(GetWorld(), GetActorLocation(), 300);
		if (bIdle != bSlowly)
		{
			bSlowly = bIdle; const float G = bIdle ? 0.045f + 0.015f * FMath::Frac(GetUniqueID() * 0.618f) : 0.f; SetActorTickInterval(G); GetCharacterMovement()->SetComponentTickIntervalAndCooldown(G);
			TInlineComponentArray<USkeletalMeshComponent*> Cs; GetComponents(Cs); for (USkeletalMeshComponent* X : Cs) X->SetComponentTickIntervalAndCooldown(G);
		}
	}

	if (DsOnline::Guest() && DsOnline::Follow(this, Dt)) return; if (Winged(Dt)) return; if (!bWings && FallsDown(Dt)) return;
	Think(Dt);
}

int32 ADsEnemy::Held(int32 K) const
{
	if (!bRides || Chr != TEXT("c5000")) return K;
	switch (K) { case 0: return 9001; case 3000: case 3010: case 3020: case 3030: case 3300: return K + 1; case 2000: case 2001: case 2002: case 2004: case 2005: case 2006: case 2007: return 2014; case 2010: case 2011: case 2012: case 2013: return 2015 + (K - 2010); default: return K; }
}
