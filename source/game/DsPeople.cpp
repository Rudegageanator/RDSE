#include "DsPeople.h"
#include "DsBind.h"
#include "DsMagic.h"
#include "DsForm.h"
#include "DsCleanLib.h"
#include "DsAgain.h"
#include "DsFace.h"
#include "DsField.h"
#include "DsData.h"
#include "DsEvents.h"
#include "DsFiles2.h"
#include "DsMenu.h"
#include "DsPages.h"
#include "DsPlayer.h"
#include "DsWords.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

typedef TSharedPtr<FJsonValue> FPv;

struct FDsLend { int32 Old[8]; FDsLend(const int32* S) { FMemory::Memcpy(Old, Ds::Save.Stat, sizeof(Old)); FMemory::Memcpy(Ds::Save.Stat, S, sizeof(Old)); } ~FDsLend() { FMemory::Memcpy(Ds::Save.Stat, Old, sizeof(Old)); } };

static int32 RestClip(const ADsPerson* A, const FDsPerson* P)
{
	struct FRow { const TCHAR* World; int32 Ent, Clip; };
	static const FRow Rows[] = {
		{ TEXT("Nexus"), 687, 7700 }, { TEXT("Nexus"), 611, 7701 }, { TEXT("Nexus"), 683, 7703 }, { TEXT("Nexus"), 688, 7705 }, { TEXT("Nexus"), 617, 7706 }, { TEXT("Nexus"), 693, 7708 }, { TEXT("Nexus"), 690, 7710 }, { TEXT("Nexus"), 682, 7715 },
		{ TEXT("Storms"), 633, 7702 }, { TEXT("Stonefang"), 661, 7709 }, { TEXT("Boletaria"), 620, 7711 }, { TEXT("Boletaria"), 626, 7712 }
	};
	const FString W = Ds::ScopeOf(Ds::MapName(A->GetWorld())); for (const FRow& R : Rows) if (R.Ent == P->Ent && W == R.World && A->HasClip(R.Clip)) return R.Clip;
	return P->Stay;
}

void ADsPerson::Become(int32 InEnt, const FVector& Home, float Yaw)
{
	Me = Ds::Person(InEnt, this); if (!Me) return; Ent = InEnt; Init(TEXT("knight"), Me->Npc, Home, Yaw); Team = Team0 = Me->Team; bPerson = true; EventStay = Sits = RestClip(this, Me); EventFlinch = Me->Flinch; Wear();
	if (Info) { Hp = HpMax = Info->Hp; ShownHp = Hp; } Play(ClipFor(0), 0, true);
	UE_LOG(LogTemp, Display, TEXT("Ds: %s (%d) stands at %s, %.0f life"), *Me->Name, Ent, *Home.ToString(), HpMax);
}

void ADsPerson::Tick(float Dt)
{
	Super::Tick(Dt); if (!Me) return;

	const bool bRest = !bAlert && !bDead && Sits >= 0 && EventStay == Sits;
	if (bRest && !bSeated) { bSeated = true; GetCharacterMovement()->StopMovementImmediately(); GetCharacterMovement()->SetMovementMode(MOVE_None); if (FVector::Dist2D(GetActorLocation(), HomePos) < 150) SetActorLocation(HomePos + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), false, nullptr, ETeleportType::TeleportPhysics); }
	else if (!bRest && bSeated) { bSeated = false; GetCharacterMovement()->SetDefaultMovementMode(); }
	if (const bool b = bSeated && (Sits == 7615 || Sits == 7703); b != bLedge) { bLedge = b; GetMesh()->SetRelativeLocation(FVector(b ? -40.4f : 0.f, 0, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() - 2 - (b ? 88.4f : 0.f))); }

	if (bSeated && GetMesh()->GetSkeletalMeshAsset())
	{
		if (const APawn* You = UGameplayStatics::GetPlayerPawn(this, 0); (FootAsk -= Dt) <= 0 && You && FVector::DistSquared(You->GetActorLocation(), GetActorLocation()) < 9e6)
		{
			FootAsk = 2; const FReferenceSkeleton& R = GetMesh()->GetSkeletalMeshAsset()->GetRefSkeleton(); FCollisionQueryParams Q(TEXT("DsFeetSit"), false, this); for (const auto& V : All()) if (V.IsValid() && FVector::DistSquared(V->GetActorLocation(), GetActorLocation()) < 90000) Q.AddIgnoredActor(V.Get());
			const TCHAR* const Fb[2] = { TEXT("l_foot"), TEXT("r_foot") };
			for (int32 k = 0; k < 2; ++k)
			{
				int32 i = R.FindBoneIndex(Fb[k]); if (i < 0) continue; FTransform T = FTransform::Identity; for (; i >= 0; i = R.GetParentIndex(i)) T = T * R.GetRefBonePose()[i];
				FVector P = GetMesh()->GetSocketLocation(Fb[k]); P.Z -= FootUp[k]; FHitResult H; const float Was = FootUp[k]; float Up = 40;   const FVector Toe = GetMesh()->GetSocketLocation(k ? TEXT("r_toe0") : TEXT("l_toe0"));
				for (const FVector& X : { P, FVector(Toe.X, Toe.Y, P.Z) }) Up = FMath::Min(Up, ADsField::Feet(GetWorld(), H, X + FVector(0, 0, 45), X - FVector(0, 0, 30), Q) && H.ImpactNormal.Z > 0.7 ? FMath::Max(0.f, float(H.ImpactPoint.Z + T.GetLocation().Z - P.Z)) : 0.f);
				FootUp[k] = Up;
				if (FMath::Abs(FootUp[k] - Was) > 1) UE_LOG(LogTemp, Display, TEXT("Ds: %s sits: %s comes up %.1f cm onto %s"), *Me->Name, Fb[k], FootUp[k], *GetNameSafe(H.GetActor()));
			}
		}
		FootDrop[0] = -FootUp[0]; FootDrop[1] = -FootUp[1]; HipDrop = 0;
	}

	if (bGuard && Set)
	{
		const FDsWep* L = Ds::Wep.Find(Me->Left); const TObjectPtr<UAnimSequence>* G = Set->Find(ClipFor(L && L->Mot == 47 && HasClip(3) ? 3 : 1));
		if (G && Upper.Seq != G->Get()) { Upper = FDsLayer(); Upper.Seq = G->Get(); Upper.bLoop = true; }
	}
	UpperW = bDead ? 0 : FMath::FInterpTo(UpperW, bGuard && !Busy() ? 1.f : 0.f, Dt, 12);
	const int32 K = Cur % 10000; const bool bFree = !bAlert && !bDead && ((K >= 7600 && K <= 7645 && K % 5 == 0) || (K >= 7700 && K <= 7711 && K != 7710) || K == 7715); if (!Hid.Num()) for (UStaticMeshComponent* C : { RHand.Get(), LHand.Get() }) if (C && C->IsVisible() == bFree) C->SetVisibility(!bFree);
}

float ADsPerson::Loud() const { return Me && Ds::Clanks(Me->Arm[1]) ? 1.5f : 1.f; }

void ADsPerson::Wear()
{
	UDsFiles* F = UDsFiles::Get(this); if (!F || !Me) return; bBare = true; GetMesh()->SetVisibility(false, false); GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	USkeletalMesh* M[4] = {}; for (int32 i = 0; i < 4; ++i) if (const FDsArm* A = Ds::Arm.Find(Me->Arm[i])) M[i] = F->Armour(A->Model, i, A->Sex, Me->bFemale);
	USkeletalMesh* Body = F->Skin(TEXT("armor"), Me->bFemale ? TEXT("f_naked") : TEXT("m_naked")); USkeletalMesh* Face = Me->Head.IsEmpty() ? nullptr : F->Skin(TEXT("face"), Me->Head); if (!Face) Face = F->Skin(TEXT("face"), Me->bFemale ? TEXT("f_face") : TEXT("m_face"));
	for (USkeletalMesh* X : { M[0], M[1], M[2], M[3], Body, Face }) if (X)
	{
		USkeletalMeshComponent* C = NewObject<USkeletalMeshComponent>(this); C->SetupAttachment(GetMesh()); C->SetSkeletalMesh(X); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->RegisterComponent(); C->SetLeaderPoseComponent(GetMesh()); C->bUseAttachParentBound = true; Worn.Add(C); F->ApplyMaterials(C);
		if (X == Body) for (int32 k = 0; k < X->GetMaterials().Num(); ++k)
		{
			const FString N = X->GetMaterials()[k].MaterialSlotName.ToString();
			if ((N.EndsWith(TEXT("_bd")) && M[1]) || (N.Contains(TEXT("bra")) && M[1]) || ((N.EndsWith(TEXT("_lg")) || N.Contains(TEXT("shorts"))) && M[3]) || (N.EndsWith(TEXT("_am")) && M[2]) || (Face && (N.EndsWith(TEXT("_head")) || N == TEXT("cc_eyes")))) for (int32 L = 0; L < X->GetLODNum(); ++L) C->ShowMaterialSection(k, k, false, L);
		}

		if (X == Face && !Me->Head.IsEmpty())
		{
			static TMap<FString, TArray<float>> Eyes; static bool bRead = false; if (!bRead) { bRead = true; TArray<FString> L, W; FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/eyes.txt"))); for (const FString& R : L) if (R.ParseIntoArrayWS(W) >= 10) { TArray<float>& V = Eyes.Add(W[0]); for (int32 i = 1; i < 10; ++i) V.Add(FCString::Atof(*W[i])); } }
			if (const TArray<float>* V = Eyes.Find(Me->Head)) for (int32 k = 0; k < C->GetNumMaterials(); ++k) if (X->GetMaterials()[k].MaterialSlotName == TEXT("cc_eyes")) if (UMaterialInstanceDynamic* D = C->CreateDynamicMaterialInstance(k))
			{
				D->SetVectorParameterValue(TEXT("ColA"), FLinearColor((*V)[0], (*V)[1], (*V)[2])); D->SetVectorParameterValue(TEXT("ColB"), FLinearColor((*V)[3], (*V)[4], (*V)[5]));
			}
		}

		if ((Ent == 231 || Me->Draw == 2) && !DsForm::Known(DsForm::EWho::People, 3))   for (int32 k = 0; k < C->GetNumMaterials(); ++k) if (UMaterialInstanceDynamic* D = C->CreateDynamicMaterialInstance(k)) D->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.10f, 0.004f, 0.004f));
	}
	const FDsWep* R = Ds::Wep.Find(Me->Right); const FDsWep* L = Ds::Wep.Find(Me->Left); Arm(RHand, R ? F->Weapon(R->Model) : nullptr, TEXT("r_weapon")); Arm(LHand, L ? F->Weapon(L->Model) : nullptr, L && L->Cat >= 10 ? TEXT("l_shield") : TEXT("l_weapon"));

	if (UMaterialInterface* Rim = DsForm::Rim(DsForm::EWho::People, Me->Draw == 1 ? 2 : Ent == 231 || Me->Draw == 2 ? 3 : 0))
	{
		for (USkeletalMeshComponent* C : Worn) C->SetOverlayMaterial(Rim);
		for (UStaticMeshComponent* C : { RHand.Get(), LHand.Get() }) if (C) { C->SetForceDisableNanite(true); C->SetOverlayMaterial(Rim); }
	}
}

int32 ADsPerson::Family() const { const FDsWep* W = Me ? Ds::Wep.Find(Me->Right) : nullptr; const int32 M = W ? W->Mot : 23; return HasClip(M * 10000 + 3000) ? M : M == 26 || M == 29 || M == 35 ? 25 : 23; }

int32 ADsPerson::ClipFor(int32 K) const { if (K < 1000 && Me && Me->Idle && HasClip(Me->Idle + K)) return Me->Idle + K; return K; }

int32 ADsPerson::Strike(int32 O)
{
	const int32 F = Family() * 10000, N = Cur % 10000; const bool bMine = Cur / 10000 == Family();
	switch (O)
	{
	case 0: case 3: return F + (bMine && (N == 3000 || N == 3002) && HasClip(F + 3001) ? 3001 : bMine && N == 3001 && HasClip(F + 3002) ? 3002 : 3000);
	case 1: return F + (bMine && N == 3300 && HasClip(F + 3310) ? 3310 : 3300);
	case 2: return HasClip(F + 3500) ? F + 3500 : F + 3000;
	case 4: return 0; case 5: return HasClip(485100) ? 485100 : 0; case 7: Hp = FMath::Min(HpMax, Hp + HpMax * 0.4f); return 7501;
	case 9: return 700; case 10: return 701; case 11: return 702; case 12: return 703; case 17: case 18: case 19: case 20: return 680;
	default: return O;
	}
}

FDsBlow ADsPerson::BlowFor(int32 J)
{
	FDsBlow B; const FDsWep* W = Me ? Ds::Wep.Find(Me->Right) : nullptr; if (!W) return B; const TMap<int32, FDsBeh>* V = Ds::PBeh.Find(W->Var); if (!V) V = Ds::PBeh.Find(W->Var / 1000 * 1000); if (!V) V = Ds::PBeh.Find(23000);
	FDsAtk A; A.CP = A.CM = A.CF = A.CS = 1; if (const FDsBeh* H = V ? V->Find(J) : nullptr) if (const FDsAtk* X = Ds::PAtk.Find(H->Atk)) A = *X; FVector R; { FDsLend L(Me->Stat); R = Ds::Rating(*W); }
	B.Phys = (R.X * A.CP + A.Phys) * Me->Atk.X; B.Mag = (R.Y * A.CM + A.Mag) * Me->Atk.Y; B.Fire = (R.Z * A.CF + A.Fire) * Me->Atk.Z; B.Stam = (W->St + A.Stam) * FMath::Max(1.f, A.CS) * Me->End; B.Lvl = FMath::Max(1, A.Lvl); B.Push = A.Push; B.Rad = A.Rad; B.Of(A); if (const TArray<int32>* Se = DsMagic::WepHits(W->Id)) B.Se = *Se; return B;
}
FVector ADsPerson::GuardCut() const { const FDsWep* W = Me ? Ds::Wep.Find(Me->Left ? Me->Left : Me->Right) : nullptr; return W ? FVector(W->GP, W->GM, W->GF) : FVector(30, 0, 0); }
int32 ADsPerson::GuardWep() const { return Me ? (Me->Left ? Me->Left : Me->Right) : 0; }
float ADsPerson::GuardStam() const { const FDsWep* W = Me ? Ds::Wep.Find(Me->Left ? Me->Left : Me->Right) : nullptr; return W ? W->GS : 20; }
FVector ADsPerson::Defence() const { if (!Me) return FVector(80); FVector D; { FDsLend L(Me->Stat); D = Ds::BaseDefence(); } for (int32 K : Me->Arm) if (const FDsArm* A = Ds::Arm.Find(K)) D += FVector(A->Phys, A->Mag, A->Fire); return D * Me->Dfn; }
void ADsPerson::Take(const FDsBlow& B, ADsFighter* From, const FVector& Where) { FDsBlow Q = B; if (Me) { Q.Phys *= Me->Cut.X; Q.Mag *= Me->Cut.Y; Q.Fire *= Me->Cut.Z; } Super::Take(Q, From, Where); }

static TArray<TWeakObjectPtr<ADsTalk>> GTalks;
struct FDsLine { FString T; TArray<TPair<FString, float>> W; int32 Move = 0; bool bLoop = false; };
static TMap<int32, FDsLine> GLines; static TSharedPtr<FJsonObject> GTalkFile; static TMap<int32, FString> GUi;

static void LoadTalks()
{
	if (GTalkFile) return; FString T; GTalkFile = MakeShared<FJsonObject>(); TSharedPtr<FJsonObject> J; if (!FFileHelper::LoadFileToString(T, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/talk.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(T), J) || !J) return; GTalkFile = J;
	for (const auto& P : J->GetObjectField(TEXT("lines"))->Values)
	{
		const TSharedPtr<FJsonObject> O = P.Value->AsObject(); FDsLine L; L.T = O->GetStringField(TEXT("t")); for (const FPv& V : O->GetArrayField(TEXT("w"))) L.W.Add({ V->AsArray()[0]->AsString(), (float)V->AsArray()[1]->AsNumber() });
		const TSharedPtr<FJsonObject>* M; if (O->TryGetObjectField(TEXT("m"), M)) { L.Move = (int32)(*M)->GetNumberField(TEXT("id")); L.bLoop = (*M)->GetNumberField(TEXT("loop")) != 0; } GLines.Add(FCString::Atoi(*FString(*P.Key)), L);
	}
	for (const auto& P : J->GetObjectField(TEXT("ui"))->Values) GUi.Add(FCString::Atoi(*FString(*P.Key)), P.Value->AsString());
}

ADsTalk::ADsTalk() { PrimaryActorTick.bCanEverTick = true; }
void ADsTalk::EndPlay(const EEndPlayReason::Type R) { ADsFighter::Hurting().Remove(OnHurt); if (Voice) Voice->Stop(); Super::EndPlay(R); }

bool ADsTalk::Begin(int32 InId, ADsEnemy* InWho)
{
	LoadTalks(); Id = InId; Who = InWho; const TSharedPtr<FJsonObject>* All = nullptr; const TSharedPtr<FJsonObject>* T = nullptr; if (!GTalkFile->TryGetObjectField(TEXT("talks"), All) || !(*All)->TryGetObjectField(FString::FromInt(Id), T)) return false;
	for (const auto& P : (*T)->GetObjectField(TEXT("states"))->Values)
	{
		const TSharedPtr<FJsonObject> O = P.Value->AsObject(); FState S; S.Do = O->GetArrayField(TEXT("do")); S.Leave = O->GetArrayField(TEXT("leave"));
		for (const FPv& V : O->GetArrayField(TEXT("next"))) { const TSharedPtr<FJsonObject> Q = V->AsObject(); FNext N; N.To = (int32)Q->GetNumberField(TEXT("to")); N.C = Q->TryGetField(TEXT("c")); N.Do = Q->GetArrayField(TEXT("do")); S.Next.Add(N); } States.Add(FCString::Atoi(*FString(*P.Key)), S);
	}
	Now = (int32)(*T)->GetNumberField(TEXT("start")); GTalks.RemoveAll([](const TWeakObjectPtr<ADsTalk>& X) { return !X.IsValid(); }); GTalks.Add(this); if (States.Contains(Now)) Run(States[Now].Do);
	OnHurt = ADsFighter::Hurting().AddWeakLambda(this, [this](ADsFighter* V, ADsFighter* By, float N, bool) { if (V != Who.Get()) return; bWasHit = true; if (By && By->IsPlayerControlled()) bByPlayer = true; }); return States.Num() > 0;
}

static ADsPlayer* Hero(const AActor* A) { const APlayerController* PC = A->GetWorld()->GetFirstPlayerController(); return PC ? Cast<ADsPlayer>(PC->GetPawn()) : nullptr; }

double ADsTalk::Ask(const FPv& V) const
{
	if (!V) return 1; if (V->Type == EJson::Number) return V->AsNumber(); if (V->Type == EJson::Boolean) return V->AsBool(); if (V->Type != EJson::Array) return 0; const TArray<FPv>& A = V->AsArray(); if (!A.Num()) return 0; const FString O = A[0]->AsString(); auto N = [&](int32 i) { return A.IsValidIndex(i) ? Ask(A[i]) : 0.0; };
	if (O == TEXT("and")) { for (int32 i = 1; i < A.Num(); ++i) if (Ask(A[i]) == 0) return 0; return 1; } if (O == TEXT("or")) { for (int32 i = 1; i < A.Num(); ++i) if (Ask(A[i]) != 0) return 1; return 0; }
	if (O == TEXT("==")) return N(1) == N(2); if (O == TEXT("!=")) return N(1) != N(2); if (O == TEXT("<=")) return N(1) <= N(2); if (O == TEXT(">=")) return N(1) >= N(2); if (O == TEXT("<")) return N(1) < N(2); if (O == TEXT(">")) return N(1) > N(2);
	const ADsEnemy* E = Who.Get(); const ADsPlayer* P = Hero(this); if (!E || !P) return 0; const FVector D = E->GetActorLocation() - P->GetActorLocation(); const bool bHere = !E->bAway && !E->IsHidden();
	if (O == TEXT("dist")) return bHere ? D.Size() / 100 : 999; if (O == TEXT("angle")) return bHere ? FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(P->GetActorForwardVector() | D.GetSafeNormal2D(), -1.0, 1.0))) : 180;
	if (O == TEXT("flag")) { const ADsEvents* Ev = ADsEvents::Of(GetWorld()); return Ev ? Ev->Flag((int32)N(1)) : Ds::Save.Flags.Contains((int32)N(1)); }
	if (O == TEXT("talk_pressed")) return bPressed; if (O == TEXT("prompt_on")) return bPrompt; if (O == TEXT("talk_done")) return bDone; if (O == TEXT("was_hit")) return bWasHit; if (O == TEXT("hit_by_player")) return bByPlayer;
	if (O == TEXT("rested")) return GetWorld()->GetTimeSeconds() >= RestAt; if (O == TEXT("self_dead")) return E->bDead; if (O == TEXT("player_dead")) return P->bDead; if (O == TEXT("self_hp")) return 100.0 * E->Hp / FMath::Max(1.f, E->HpMax);
	if (O == TEXT("self_busy")) return 0; if (O == TEXT("player_is_phantom")) return 0; if (O == TEXT("player_type")) return Ds::Save.bSoulForm ? 8 : 0; if (O == TEXT("choice")) return Choice; if (O == TEXT("menu_open")) return ((int32)N(1) == 11 && bShop) || (PageNr && PageNr == (int32)N(1));
	if (O == TEXT("yes_no")) return Answer; if (O == TEXT("talk_lock") || O == TEXT("num34")) return 0; if (O == TEXT("no_talk_active")) { for (const TWeakObjectPtr<ADsTalk>& T : GTalks) if (T.IsValid() && T->GetWorld() == GetWorld() && T->Line >= 0) return 0; return 1; }

	if (O == TEXT("has_item") || O == TEXT("owns_item")) { const int32 K = (int32)N(1), X = (int32)N(2); return K == 0 ? Ds::Save.Weps.Contains(X) : K == 1 ? Ds::Save.Arms.Contains(X) : K == 2 ? Ds::Save.Rings.Contains(X) : Ds::Save.Goods.FindRef(X) > 0; }
	if (O == TEXT("player_stat")) { const int32 K = (int32)N(1); return K == 8 ? Ds::Save.Souls : K >= 0 && K < 8 ? Ds::Save.Stat[K] : 0; }
	 if (O == TEXT("menu_nothing_done")) return !bBought; if (O == TEXT("player_moved")) return D.Size() > 300;
	if (O == TEXT("other_talking")) { for (const TWeakObjectPtr<ADsTalk>& T : GTalks) if (T.IsValid() && T.Get() != this && T->GetWorld() == GetWorld() && T->Line >= 0) return 1; return 0; }
	UE_LOG(LogTemp, Warning, TEXT("Ds: talk asks for '%s'"), *O); return 0;
}

void ADsTalk::OpenPage(int32 Nr, int32 From, int32 To, int32 Mode)
{
	if (PageNr) DsPage::Close(); PageNr = 0; if (!Nr) return;
	if (DsPage::Open(GetWorld()->GetFirstPlayerController(), Nr, From, To, Mode)) { PageNr = Nr; PageWas = DsPage::State(); Hold(true); } else UE_LOG(LogTemp, Warning, TEXT("Ds: talk opens menu %d, there is no such page"), Nr);
}
static double GLetGo = -1;
bool ADsTalk::JustLetGo(const UWorld* W) { return W && FPlatformTime::Seconds() - GLetGo < 0.4;   }
bool ADsTalk::Engaged(const UWorld* W, const AActor* P) { if (!W || !P) return false; if (Busy(W) || JustLetGo(W)) return true; for (const TWeakObjectPtr<ADsTalk>& T : GTalks) if (T.IsValid() && T->GetWorld() == W && T->Who.IsValid() && (T->Line >= 0 || T->bPrompt) && FVector::Dist(T->Who->GetActorLocation(), P->GetActorLocation()) < 500) return true; return false; }
void ADsTalk::Hold(bool b) { if (b == bHeld) return; bHeld = b; if (!b) GLetGo = FPlatformTime::Seconds(); if (ADsPlayer* P = Hero(this)) P->bMenu = b; }
void ADsTalk::Hush(bool bRest) { if (Voice) { Voice->Stop(); Voice = nullptr; } if (ADsEnemy* F = Who.Get()) DsFaceAnim::Stop(F); if (Line >= 0) if (ADsEnemy* E = Who.Get()) if (const FDsLine* L = GLines.Find(Line)) if (L->Move && E->EventLoop == L->Move) E->EventLoop = -1; Line = -1; Words.Empty(); if (bRest) RestAt = GetWorld()->GetTimeSeconds() + 2.5; }

bool ADsTalk::Say(int32 K)
{
	const FDsLine* L = GLines.Find(K); if (!L) return false; Hush(false); Line = K; Words = L->T.Replace(TEXT("\n"), TEXT(" ")); LineT = 0; LineL = 2; ADsEnemy* E = Who.Get(); if (!E) return true;
	if (L->W.Num()) { const auto& W = L->W[FMath::RandRange(0, L->W.Num() - 1)]; LineL = DsWords::VoiceTime(W.Key, W.Value); Voice = DsSnd::Speak(E, DsWords::VoiceFile(TEXT("Ds/voice"), W.Key), E->GetActorLocation() + FVector(0, 0, 70), E->GetRootComponent()); DsFaceAnim::Say(E, W.Key); }
	if (L->Move && E->HasClip(L->Move)) { if (L->bLoop) { E->EventLoop = L->Move; E->Play(L->Move, 0.25f, true); } else E->Do(L->Move, 0.2f); } UE_LOG(LogTemp, Display, TEXT("Ds: %d says %d '%s' %.1f s"), Id, K, *Words, LineL); return true;
}

static FString Named(FString T)
{
	if (DsWords::Foreign()) T = DsWords::Of(T);
	for (const bool bWep : { false, true }) for (int32 A; (A = T.Find(bWep ? TEXT("<?wepparam@") : TEXT("<?gdsparam@"))) >= 0;) { const int32 B = T.Find(TEXT("?>"), ESearchCase::CaseSensitive, ESearchDir::FromStart, A); if (B < 0) break; T = T.Left(A) + Ds::NameOf(bWep ? DsWeapon : DsGoods, FCString::Atoi(*T.Mid(A + 11))) + T.Mid(B + 2); }
	return T;
}

void ADsTalk::Run(const TArray<FPv>& L)
{
	for (const FPv& V : L)
	{
		const TSharedPtr<FJsonObject> O = V->AsObject(); const FString D = O->GetStringField(TEXT("do")); auto N = [&O](const TCHAR* K) { double X = 0; O->TryGetNumberField(FStringView(K), X); return (int32)X; };
		if (D == TEXT("prompt")) { bPrompt = N(TEXT("text_id")) >= 0; bPressed = false; } else if (D == TEXT("say")) { bDone = false; if (!Say(N(TEXT("first")))) bDone = true; }
		else if (D == TEXT("set_flag")) { if (N(TEXT("value"))) Ds::Save.Flags.Add(N(TEXT("id"))); else Ds::Save.Flags.Remove(N(TEXT("id"))); Ds::Store(); } else if (D == TEXT("event")) { if (ADsEvents* E = ADsEvents::Of(GetWorld())) E->Said(N(TEXT("id"))); }
		else if (D == TEXT("stop")) Hush(true); else if (D == TEXT("rest_done")) RestAt = GetWorld()->GetTimeSeconds() + 2.5; else if (D == TEXT("forget")) bDone = false; else if (D == TEXT("forget_hit")) bWasHit = bByPlayer = false;
		else if (D == TEXT("add_choice")) { if (N(TEXT("text_id")) == 15000050) continue;   const FString* T = GUi.Find(N(TEXT("text_id"))); Choices.Add({ N(TEXT("id")), T ? *T : FString() }); } else if (D == TEXT("open_choices")) { bMenu = true; Choice = -1; Sel = 0; Hold(true); } else if (D == TEXT("clear_choices") || D == TEXT("close_choices")) { bMenu = false; Choices.Reset(); }
		else if (D == TEXT("open_shop")) OpenPage(11, N(TEXT("first")), N(TEXT("last"))); else if (D == TEXT("close_menus")) { bShop = bMenu = false; Choices.Reset(); } else if (D == TEXT("reset_menu_done")) bBought = false;
		else if (D == TEXT("ask")) { auto Ui = [](int32 K) { const FString* T = GUi.Find(K); return T ? Named(*T) : FString(); }; Question = Ui(N(TEXT("text_id"))); Choices.Reset(); Choices.Add({ 1, Ui(N(TEXT("yes_text_id"))) }); Choices.Add({ 2, Ui(N(TEXT("no_text_id"))) }); Answer = -1;   Sel = N(TEXT("default")) == 2 ? 1 : 0; bAsk = bMenu = true; Hold(true); }
		else if (D == TEXT("close_ask")) { if (bAsk) { bAsk = bMenu = false; Choices.Reset(); } }
		else if (D == TEXT("open_level_up")) OpenPage(23); else if (D == TEXT("open_storage")) OpenPage(12); else if (D == TEXT("open_storage_mode")) OpenPage(13, 0, 0, N(TEXT("mode"))); else if (D == TEXT("open_menu26")) OpenPage(26); else if (D == TEXT("open_menu49")) OpenPage(49);
		else if (D == TEXT("open_learn")) OpenPage(24, N(TEXT("first")), N(TEXT("last"))); else if (D == TEXT("open_attune")) OpenPage(25); else if (D == TEXT("open_menu45")) OpenPage(45); else if (D == TEXT("open_menu46")) OpenPage(46, N(TEXT("first")), N(TEXT("last")));
		if (D == TEXT("close_menus") && PageNr) OpenPage(0);
	}
	if (!bMenu && !bShop && !PageNr) Hold(false);
}

void ADsTalk::Enter(int32 S) { if (States.Contains(Now)) Run(States[Now].Leave); UE_LOG(LogTemp, Display, TEXT("Ds: talk %d goes %d -> %d"), Id, Now, S); Now = S; Choice = 0; if (States.Contains(S)) Run(States[S].Do); }

void ADsTalk::Tick(float Dt)
{
	Super::Tick(Dt); ADsEnemy* E = Who.Get(); ADsPlayer* P = Hero(this); if (!E || !P || DsAgain::Age(GetWorld()) < 1.5) return;
	if (Line >= 0) { LineT += Dt; if (LineT > LineL + 0.15f) { const int32 K = Line + 1; if (!GLines.Contains(K)) { Hush(true); bDone = true; } else Say(K); } }
	E->Speak = Line >= 0;
	if (PageNr)
	{

		if (!DsPage::IsOpen()) { PageNr = 0; if (DsPage::State() != PageWas) bBought = true; if (!bMenu && !bShop) Hold(false); }
	}

	if (Line >= 0 && !E->bAlert && !E->bDead && E->EventStay < 0 && E->EventLoop < 0 && FVector::Dist(E->GetActorLocation(), P->GetActorLocation()) < 500) E->FaceTo(P->GetActorLocation(), Dt, 160);
	for (int32 k = 0; k < 6; ++k) { const FState* S = States.Find(Now); if (!S) break; int32 To = -1; for (const FNext& N : S->Next) if (Ask(N.C) != 0) { To = N.To; Run(N.Do); break; } if (To < 0) break; Enter(To); } bPressed = false;
}

bool ADsTalk::Busy(const UWorld* W) { for (const TWeakObjectPtr<ADsTalk>& T : GTalks) if (T.IsValid() && T->GetWorld() == W && (T->bMenu || T->bShop || T->PageNr)) return true; return false; }

int32 ADsTalk::Close(const UWorld* W, const ADsPlayer* P)
{
	int32 R = 0; for (const TWeakObjectPtr<ADsTalk>& X : GTalks)
	{
		const ADsTalk* T = X.Get(); if (!T || !P || T->GetWorld() != W || !T->Who.IsValid() || T->Who->bDead) continue; if (T->bPrompt) R = 1;
		if ((T->bMenu || T->bShop || T->PageNr || (T->Line >= 0 && !T->bPrompt)) && !ADsFighter::Hostile(P, T->Who.Get()) && FVector::Dist2D(T->Who->GetActorLocation(), P->GetActorLocation()) <= 200) return 2;
	}
	return R;
}

bool ADsTalk::Offer(const UWorld* W, ADsPlayer* P, bool bYes)
{
	for (const TWeakObjectPtr<ADsTalk>& X : GTalks)
	{
		ADsTalk* T = X.Get(); if (!T || T->GetWorld() != W) continue;

		if (T->Line >= 0 && !T->bPrompt && T->Who.IsValid() && FVector::Dist(T->Who->GetActorLocation(), P->GetActorLocation()) < 500 && !ADsFighter::Hostile(P, T->Who.Get())) { if (bYes && T->LineT > 0.3f) T->LineT = 1e6f; return true; }
		if (T->bPrompt && T->Who.IsValid() && !T->Who->bDead) { P->Action = DSW(A5D96732); if (bYes) T->bPressed = true; return true; }
	}
	return false;
}

void ADsTalk::Draw(UDsMenu* Art, UCanvas* C, APlayerController* PC, float Dt)
{
	if (DsPage::IsOpen()) return;
	for (const TWeakObjectPtr<ADsTalk>& X : GTalks) if (ADsTalk* T = X.Get()) if (T->GetWorld() == PC->GetWorld() && (T->Line >= 0 || T->bMenu || T->bShop)) T->Show(Art, C, PC, Dt);
}

void ADsTalk::Show(UDsMenu* Art, UCanvas* C, APlayerController* PC, float Dt)
{
	if (!Art || !Art->Begin(C, PC)) return; if (Line >= 0) Art->Subtitle(Words, true); if (!bMenu && !bShop) return; const bool bNew = GFrameCounter > ListAt + 1; ListAt = GFrameCounter;
	auto Hit = [PC, bNew](std::initializer_list<FKey> L) { if (!bNew) for (const FKey& K : L) if (DsBind::Menu(PC, K)) return true; return false; }; const bool bYes = Hit({ EKeys::E, EKeys::Enter, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom }), bNo = Hit({ EKeys::Escape, EKeys::BackSpace, EKeys::Q, EKeys::Gamepad_FaceButton_Right }), bUp = Hit({ EKeys::W, EKeys::Up, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up }), bDn = Hit({ EKeys::S, EKeys::Down, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down });
	const FLinearColor On(0.9f, 0.82f, 0.55f), Off(0.62f, 0.6f, 0.55f); const float WasA = Art->A; Art->A = 1;
	if (bShop)
	{
		TArray<const FDsSale*> L; for (const FDsSale& S : Ds::Shop) if (S.Row >= First && S.Row <= Last) L.Add(&S); const int32 Vis = 7, N = L.Num(); if (bUp && N) Sel = (Sel + N - 1) % N; if (bDn && N) Sel = (Sel + 1) % N; const int32 Top = FMath::Clamp(Sel - Vis / 2, 0, FMath::Max(0, N - Vis));
		Art->Popup(560, 330, 2720, 1380, true); Art->Text(DSW(2EFC14E1), 1920, 410, 72, On, 1); auto Cat = [](const FDsSale& S) { return S.Type == 3 ? (int32)DsGoods : S.Type; };
		for (int32 i = 0; i < Vis && Top + i < N; ++i)
		{
			const FDsSale& S = *L[Top + i]; const float Y = 490 + i * 150; const bool bS = Top + i == Sel; const bool bCan = Ds::Save.Souls >= S.Price; if (bS) { Art->Img(TEXT("InvSelected_Glow"), 640, Y + 3, 2560, 144, FLinearColor(0.2f, 0.6f, 0.6f)); Art->Img(TEXT("InvSelected_Outline"), 630, Y - 3, 2580, 156, FLinearColor(0.2f, 0.6f, 0.6f)); }
			if (UTexture2D* Pic = Art->Files->Pic(Ds::ImgOf(Cat(S), S.Id))) Art->Tile(Pic, 680, Y + 12, 126, 126, FLinearColor::White); Art->Text(Ds::NameOf(Cat(S), S.Id), 860, Y + 75, 54, bS ? On : FLinearColor::White); Art->Text(FString::FormatAsNumber(S.Price), 3120, Y + 75, 54, bCan ? FLinearColor::White : FLinearColor(0.7f, 0.12f, 0.1f), 2);
		}
		Art->Text(FString::Printf(DSW(CCD7CB88) TEXT("  %s"), *FString::FormatAsNumber(Ds::Save.Souls)), 3120, 1620, 54, On, 2); if (N && L[Sel]) { const int32* Have = Cat(*L[Sel]) == DsGoods ? Ds::Save.Goods.Find(L[Sel]->Id) : nullptr; Art->Text(FString::Printf(DSW(0EC928FB) TEXT("  %d"), Have ? *Have : 0), 680, 1620, 54, Off); }
		Art->Legend({ { TEXT("E"), DSWX(DE406DED, u) }, { TEXT("esc"), DSW(C5904AEE) } });
		if (bYes && N) { const FDsSale& S = *L[Sel]; if (Ds::Save.Souls >= S.Price) { Ds::Save.Souls -= S.Price; Ds::Give(Cat(S), S.Id, 1); bBought = true; Ds::Store(); if (ADsPlayer* P = Hero(this)) P->Found(Cat(S), S.Id, 1); UE_LOG(LogTemp, Display, TEXT("Ds: bought %d for %d"), S.Id, S.Price); } }
		if (bNo) { bShop = false; }
	}
	else
	{
		const int32 N = Choices.Num(); if (!N) { Art->A = WasA; return; } if (bUp) Sel = (Sel + N - 1) % N; if (bDn) Sel = (Sel + 1) % N; const float H = 130 + N * 110, Y0 = 1080 - H / 2; Art->Popup(1400, Y0, 1040, H, true); if (bAsk) Art->Text(Question, 1920, Y0 - 60, 59, On, 1);
		for (int32 i = 0; i < N; ++i) { const float Y = Y0 + 65 + i * 110; if (i == Sel) Art->Img(TEXT("InvSelected_Glow"), 1460, Y + 5, 920, 100, FLinearColor(0.2f, 0.6f, 0.6f)); Art->Text(Choices[i].Value, 1920, Y + 55, 59, i == Sel ? On : Off, 1); }
		if (bAsk) { if (bYes || bNo) { Answer = bNo ? 2 : Choices[Sel].Key; bAsk = bMenu = false; Choices.Reset(); Hold(false); } } else if (bYes) Choice = Choices[Sel].Key; else if (bNo) Choice = 0;
	}
	Art->A = WasA;
}
