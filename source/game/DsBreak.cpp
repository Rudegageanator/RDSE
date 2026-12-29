#include "DsBreak.h"
#include "DsGuest.h"
#include "DsOnline.h"
#include "DsField.h"
#include "DsCleanLib.h"
#include "DsData.h"
#include "DsEvents.h"
#include "DsFighter.h"
#include "DsFiles2.h"
#include "DsPieces.h"
#include "DsScene.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

typedef TSharedPtr<FJsonObject> FBrJ;
static FVector BrVec(const TArray<TSharedPtr<FJsonValue>>& A, int32 i = 0) { return A.Num() >= i + 3 ? FVector(A[i]->AsNumber(), A[i + 1]->AsNumber(), A[i + 2]->AsNumber()) : FVector::ZeroVector; }

ADsDebris::ADsDebris() { PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.TickGroup = TG_PostPhysics; RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); Skin = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("Skin")); Skin->SetupAttachment(RootComponent); Skin->SetCollisionEnabled(ECollisionEnabled::NoCollision); }

void ADsDebris::Tick(float Dt)
{
	Super::Tick(Dt); T += Dt; bool bAny = false; for (int32 i = 0; i < Bodies.Num(); ++i) if (Bodies[i]) { if (!Whole) Skin->SetBoneTransformByName(Bones[i], From[i] * Bodies[i]->GetComponentTransform(), EBoneSpaces::WorldSpace); bAny |= Bodies[i]->IsAnyRigidBodyAwake(); }

	if (!bRest && Looks < 8 && T > 0.15f * (Looks + 1))
	{
		++Looks; FCollisionQueryParams Q(NAME_None, false, this); const FCollisionObjectQueryParams Still(ECC_WorldStatic);
		for (UBoxComponent* B : Bodies) if (B)
		{
			FHitResult H; const FVector P = B->GetComponentLocation(); if (P.Z > Floor + 40 || !GetWorld()->LineTraceSingleByObjectType(H, FVector(P.X, P.Y, Floor + 60), P, Still, Q) || H.bStartPenetrating || H.ImpactNormal.Z < 0.3) continue;
			++Back; B->SetWorldLocation(H.ImpactPoint + FVector(0, 0, B->Bounds.BoxExtent.Z + 1), false, nullptr, ETeleportType::TeleportPhysics); FVector V = B->GetPhysicsLinearVelocity(); V.Z = 0; B->SetPhysicsLinearVelocity(V * 0.5);
		}
	}
	if (T > 8 || (T > 1.5f && !bAny)) Rest();
}

void ADsDebris::Rest()
{
	if (bRest) return; bRest = true; if (Bodies.Num()) { double Lo = 1e9, Hi = -1e9, Far = 0; const FVector At = GetActorLocation(); for (const UBoxComponent* B : Bodies) if (B) { const FVector D = B->GetComponentLocation() - At; Lo = FMath::Min(Lo, D.Z); Hi = FMath::Max(Hi, D.Z); Far = FMath::Max(Far, D.Size2D()); } UE_LOG(LogTemp, Display, TEXT("Ds: %d pieces of %s lie still after %.1f s, %.0f to %.0f cm above where it stood, up to %.0f cm away; %d times one was taken back out of the floor"), Bodies.Num(), Whole ? *GetNameSafe(Whole->GetStaticMesh()) : *GetNameSafe(Skin->GetSkinnedAsset()), T, Lo, Hi, Far, Back); }
	if (Whole) { Whole->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform); } for (UBoxComponent* B : Bodies) if (B) B->DestroyComponent(); Bodies.Reset(); SetActorTickEnabled(false);
}

static TWeakObjectPtr<ADsBreak> GBreak;
ADsBreak* ADsBreak::Of(const UWorld* W) { ADsBreak* B = GBreak.Get(); return B && B->GetWorld() == W ? B : nullptr; }
ADsBreak::ADsBreak() { PrimaryActorTick.bCanEverTick = true; }
void ADsBreak::EndPlay(const EEndPlayReason::Type R) { ADsFighter::Sweeping().Remove(OnSweep); FWorldDelegates::LevelAddedToWorld.Remove(OnLevel); Super::EndPlay(R); }

bool ADsBreak::Begin(const FString& Map)
{
	FString T; FBrJ J; if (!FFileHelper::LoadFileToString(T, *(FPaths::ProjectContentDir() / TEXT("Ds/Data") / (TEXT("brk_") + Map + TEXT(".json")))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(T), J) || !J) return false; GBreak = this;
	for (const auto& V : J->GetArrayField(TEXT("kinds")))
	{
		const auto& A = V->AsArray(); FKind K; K.By = (uint8)A[0]->AsNumber(); K.In = A[1]->AsNumber(); K.Out = A[2]->AsNumber(); K.V0 = A[3]->AsNumber(); K.V1 = A[4]->AsNumber(); K.bBoom = A[5]->AsNumber() != 0; K.bBlocks = A[6]->AsNumber() != 0; for (const auto& S : A[7]->AsArray()) K.Sound.Add(S->AsString()); Kinds.Add(K);
	}
	for (const auto& E : J->GetObjectField(TEXT("sounds"))->Values) { TArray<TArray<FTake>>& L = Sounds.Add(FString(*E.Key)); for (const auto& V : E.Value->AsArray()) { TArray<FTake>& T1 = L.AddDefaulted_GetRef(); for (const auto& W : V->AsArray()) T1.Add({ W->AsArray()[0]->AsString(), (float)W->AsArray()[1]->AsNumber() }); } }
	for (const auto& V : J->GetArrayField(TEXT("models")))
	{
		const FBrJ O = V->AsObject(); FModel M; M.Name = O->GetStringField(TEXT("n")); M.Friction = O->GetNumberField(TEXT("f")); M.Bounce = O->GetNumberField(TEXT("b")); M.bWhole = O->GetNumberField(TEXT("s")) != 0;
		for (const auto& W : O->GetArrayField(TEXT("p"))) { const auto& A = W->AsArray(); FPiece P; P.Bone = FName(*A[0]->AsString()); P.Mid = BrVec(A, 1); P.Half = BrVec(A, 4); P.Off = BrVec(A, 7); P.Q = FQuat(A[10]->AsNumber(), A[11]->AsNumber(), A[12]->AsNumber(), A[13]->AsNumber()); P.Mass = A[14]->AsNumber(); P.bRound = A[15]->AsNumber() != 0; M.P.Add(P); } Models.Add(M);
	}
	for (const auto& V : J->GetArrayField(TEXT("places")))
	{
		const FBrJ O = V->AsObject(); FThing P; P.Kind = (int32)O->GetNumberField(TEXT("k")); P.Model = (int32)O->GetNumberField(TEXT("m")); const auto& A = O->GetArrayField(TEXT("t")); P.X = FTransform(FQuat(A[3]->AsNumber(), A[4]->AsNumber(), A[5]->AsNumber(), A[6]->AsNumber()), BrVec(A), BrVec(A, 7));
		const TArray<TSharedPtr<FJsonValue>>* L; if (O->TryGetArrayField(TEXT("l"), L)) for (const auto& X : *L) P.With.Add((int32)X->AsNumber()); Things.Add(P);
	}
	const int32 Found = Scan(nullptr); Body(FThing());
	OnLevel = FWorldDelegates::LevelAddedToWorld.AddWeakLambda(this, [this](ULevel* L, UWorld* W) { if (W == GetWorld() && L) { const int32 n = Scan(L); if (n) UE_LOG(LogTemp, Display, TEXT("Ds: %d more things that break in a level streamed in"), n); } });
	OnSweep = ADsFighter::Sweeping().AddUObject(this, &ADsBreak::Sweep); UE_LOG(LogTemp, Display, TEXT("Ds: %d things that break, %d of them stand in the level"), Things.Num(), Found); return Found > 0 || Things.Num() > 0;
}

int32 ADsBreak::Scan(const ULevel* Only)
{
	int32 Found = 0, Bodied = 0; static const FString Pre = TEXT("brk_"), Mine = TEXT("brkb_");
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It) if (!Only || It->GetLevel() == Only) for (const FName& G : It->Tags)
	{
		const FString S = G.ToString(); if (S.StartsWith(Mine)) { const int32 b = FCString::Atoi(*S.Mid(5)); if (Things.IsValidIndex(b)) { Things[b].Own.AddUnique(*It); ++Bodied; } continue; } if (!S.StartsWith(Pre)) continue; const int32 i = FCString::Atoi(*S.Mid(4)); if (!Things.IsValidIndex(i)) continue; FThing& P = Things[i]; P.A = *It; P.Space = It->GetStaticMeshComponent()->Bounds.GetBox(); ++Found;

		if (!Kinds[P.Kind].bBlocks) It->GetStaticMeshComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		const FIntVector A(FMath::FloorToInt(P.Space.Min.X / 400), FMath::FloorToInt(P.Space.Min.Y / 400), FMath::FloorToInt(P.Space.Min.Z / 400)), B(FMath::FloorToInt(P.Space.Max.X / 400), FMath::FloorToInt(P.Space.Max.Y / 400), FMath::FloorToInt(P.Space.Max.Z / 400));
		for (int32 x = A.X; x <= B.X; ++x) for (int32 y = A.Y; y <= B.Y; ++y) for (int32 z = A.Z; z <= B.Z; ++z) Cells.FindOrAdd(FIntVector(x, y, z)).Add(i);
	}
	if (Bodied) UE_LOG(LogTemp, Display, TEXT("Ds: %d bodies of things that break"), Bodied); return Found;
}
void ADsBreak::Free(const FThing& G) { for (const TWeakObjectPtr<AStaticMeshActor>& W : G.Own) if (AStaticMeshActor* A = W.Get()) A->SetActorEnableCollision(false); }

void ADsBreak::Near(const FBox& B, TArray<int32>& Out) const
{
	for (int32 x = FMath::FloorToInt(B.Min.X / 400); x <= FMath::FloorToInt(B.Max.X / 400); ++x) for (int32 y = FMath::FloorToInt(B.Min.Y / 400); y <= FMath::FloorToInt(B.Max.Y / 400); ++y) for (int32 z = FMath::FloorToInt(B.Min.Z / 400); z <= FMath::FloorToInt(B.Max.Z / 400); ++z)
		if (const TArray<int32>* L = Cells.Find(FIntVector(x, y, z))) for (int32 i : *L) if (!Things[i].bGone && Things[i].Space.Intersect(B)) Out.AddUnique(i);
}
int32 ADsBreak::At(const FVector& P, float R) const { int32 Best = -1; double BD = R; for (int32 i = 0; i < Things.Num(); ++i) if (!Things[i].bGone && Things[i].A.IsValid()) { const double D = FVector::Dist(Things[i].X.GetLocation(), P); if (D < BD) { BD = D; Best = i; } } return Best; }

void ADsBreak::Sweep(ADsFighter* By, const FVector& A, const FVector& B, float R, bool bFire)
{
	TGuardValue<int32> Alight(Burn, bFire ? 1 : 0); TArray<int32> L; Near(FBox({ A, B }).ExpandBy(R), L);
	for (int32 i : L) { const FBox X = Things[i].Space.ExpandBy(R * 0.6f); bool bIn = false; FVector At = A; for (int32 k = 0; k <= 8 && !bIn; ++k) { At = FMath::Lerp(A, B, k / 8.f); bIn = X.IsInsideOrOn(At); } if (bIn && (Kinds[Things[i].Kind].By & (Attack | Arrow))) Smash(i, By ? By->GetActorLocation() : At, By); }
}

void ADsBreak::Gone(int32 i)
{
	if (!Things.IsValidIndex(i) || Things[i].bGone) return; FThing& G = Things[i]; G.bGone = true; if (AStaticMeshActor* A = G.A.Get()) { A->SetActorHiddenInGame(true); A->SetActorEnableCollision(false); } Body(G);
}
void ADsBreak::Crush(const FBox& X, const FVector& From) { TArray<int32> L; Near(X, L); for (int32 i : L) if (!Things[i].bGone && Things[i].Space.Intersect(X)) Smash(i, From, nullptr); }
void ADsBreak::Blast(const FVector& P, float R, ADsFighter* By) { ADsScene::FireAt(this, P, P, R); TGuardValue<int32> Alight(Burn, 1); TArray<int32> L; Near(FBox(P - FVector(R), P + FVector(R)), L); for (int32 i : L) if (FVector::Dist(Things[i].Space.GetClosestPointTo(P), P) < R) Smash(i, P, By); }

void ADsBreak::Push(ADsFighter* V, float Dt)
{
	const UCapsuleComponent* C = V->GetCapsuleComponent(); const FVector L = V->GetActorLocation(); const float R = C->GetScaledCapsuleRadius(), H = C->GetScaledCapsuleHalfHeight(); const int32 K = V->Cur % 10000; uint8 How = 0;
	if (V->GetVelocity().Size2D() > 40) How |= Walk; if (!V->bLoopCur && K >= 690 && K < 750 && V->Now() < V->CurLen() * 0.7f) How |= Roll;
	if (V->GetCharacterMovement()->IsFalling()) { if (!bFell) { bFell = true; FallZ = L.Z; } FallZ = FMath::Max(FallZ, (float)L.Z); if (FallZ - L.Z > 120) How |= Fall; } else if (bFell) { if (FallZ - L.Z > 120) How |= Fall; bFell = false; }
	if (!How) return; const FVector Go = (How & Roll) ? V->GetActorForwardVector() * 22 : FVector::ZeroVector; TArray<int32> Hit; Near(FBox(L - FVector(R + 8, R + 8, H + 12), L + FVector(R + 8, R + 8, H)).ShiftBy(Go), Hit);

	for (int32 i : Hit) if ((Kinds[Things[i].Kind].By | Roll) & How) Smash(i, L, V);
}

void ADsBreak::Tick(float Dt)
{
	Super::Tick(Dt); const APlayerController* PC = GetWorld()->GetFirstPlayerController(); ADsFighter* P = PC ? Cast<ADsFighter>(PC->GetPawn()) : nullptr; if (P && !P->bDead) Push(P, Dt);

	if (Debris.Num() > 70) for (int32 i = 0; i < Debris.Num(); ++i) if (!Debris[i] || !Debris[i]->WasRecentlyRendered(0.5f) || Debris.Num() > 140) { if (Debris[i]) Debris[i]->Destroy(); Debris.RemoveAt(i); break; }
}

namespace
{

	TArray<FString> DsBreakWords(const FString& Name)
	{
		TArray<FString> W, R; Name.ToLower().ParseIntoArray(W, TEXT("_")); for (const FString& S : W) { bool bHash = S.Len() == 8; for (const TCHAR C : S) if (!FChar::IsHexDigit(C)) { bHash = false; break; } if (!bHash && S != TEXT("collision") && S != TEXT("havok") && S != TEXT("pf")) R.Add(S); } return R;
	}
	FIntVector DsBodyCell(const FVector& P) { return FIntVector(FMath::FloorToInt(P.X / 50), FMath::FloorToInt(P.Y / 50), FMath::FloorToInt(P.Z / 50)); }
	FString DsShapeName(const UStaticMesh* M) { return UDsPieces::Named(M).ToString(); }
}

void ADsBreak::Body(const FThing& G)
{
	if (!bBodies)
	{
		bBodies = true; const double T0 = FPlatformTime::Seconds(); TMap<FString, TArray<FVector>> Rows; TArray<FString> Ls, W; int32 N = 0; FFileHelper::LoadFileToStringArray(Ls, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/brkbody.txt")));
		for (const FString& L : Ls) { W.Reset(); L.ParseIntoArrayWS(W); if (W.Num() > 4 && !W[0].StartsWith(TEXT("#"))) Rows.FindOrAdd(W[1]).Add(FVector(FCString::Atod(*W[2]), FCString::Atod(*W[3]), FCString::Atod(*W[4]))); }
		for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
		{
			if (!It->Tags.Contains(TEXT("tut_col"))) continue; const TArray<FVector>* Q = Rows.Find(DsShapeName(It->GetStaticMeshComponent()->GetStaticMesh())); if (!Q) continue; const FVector P = It->GetActorLocation();
			for (const FVector& X : *Q) if (FVector::DistSquared(X, P) < 4) { Bodies.FindOrAdd(DsBodyCell(P)).Add(*It); ++N; break; }
		}
		UE_LOG(LogTemp, Display, TEXT("Ds: %d hidden shapes belong to things that break, %.3f s"), N, FPlatformTime::Seconds() - T0);
	}
	Free(G); const AStaticMeshActor* A = G.A.Get(); if (!A || !Bodies.Num()) return; const FVector P = A->GetActorLocation(); const FIntVector C0 = DsBodyCell(P);

	TArray<int32> L; Near(FBox(P - FVector(5), P + FVector(5)).ExpandBy(150), L); TArray<TPair<TArray<FString>, bool>> Here; for (int32 k : L) if (const AStaticMeshActor* B = Things[k].A.Get()) if (FVector::DistSquared(B->GetActorLocation(), P) < 4) if (const UStaticMesh* M = B->GetStaticMeshComponent()->GetStaticMesh()) Here.Emplace(DsBreakWords(DsShapeName(M)), Things[k].bGone);
	for (int32 x = -1; x <= 1; ++x) for (int32 y = -1; y <= 1; ++y) for (int32 z = -1; z <= 1; ++z) if (const TArray<TWeakObjectPtr<AStaticMeshActor>>* Q = Bodies.Find(C0 + FIntVector(x, y, z))) for (const TWeakObjectPtr<AStaticMeshActor>& W : *Q)
	{
		AStaticMeshActor* B = W.Get(); if (!B || !B->GetActorEnableCollision() || FVector::DistSquared(B->GetActorLocation(), P) > 4) continue; const TArray<FString> N = DsBreakWords(DsShapeName(B->GetStaticMeshComponent()->GetStaticMesh())); int32 Best = -1; bool bGone = Here.Num() == 0;
		for (const auto& H : Here) { int32 S = 0; for (const FString& X : N) S += H.Key.Contains(X); if (S > Best) { Best = S; bGone = H.Value; } else if (S == Best) bGone |= H.Value; }
		if (bGone) { B->SetActorEnableCollision(false); UE_LOG(LogTemp, Display, TEXT("Ds: its hidden shape %s goes too"), *DsShapeName(B->GetStaticMeshComponent()->GetStaticMesh())); }
	}
}

void ADsBreak::Smash(int32 i, const FVector& From, ADsFighter* By)
{
	if (!Things.IsValidIndex(i) || Things[i].bGone) return; DsOnline::Broke(i, From);   const bool bUp = Kinds[Things[i].Kind].bBoom && Burn;
	FThing& G = Things[i]; G.bGone = true; ++Broken; ADsDebris* Bits = nullptr; const FKind& K = Kinds[G.Kind]; if (AStaticMeshActor* A = G.A.Get()) { A->SetActorHiddenInGame(true); A->SetActorEnableCollision(false); }
	Body(G); const FVector Where = G.Space.IsValid ? G.Space.GetCenter() : G.X.GetLocation(); ADsField::Broke(this, G.Space.IsValid ? G.Space : FBox(Where - FVector(40), Where + FVector(40))); for (const FString& S : K.Sound) if (const TArray<TArray<FTake>>* L = Sounds.Find(S)) for (const TArray<FTake>& T : *L) if (T.Num()) { const FTake& X = T[FMath::RandRange(0, T.Num() - 1)]; DsSnd::Asset(this, TEXT("/Game/Ds/brk/snd/") + X.W + TEXT(".") + X.W, Where, X.V, 3000); }
	if (Models.IsValidIndex(G.Model) && Models[G.Model].bWhole)
	{

		AStaticMeshActor* A = G.A.Get(); FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; ADsDebris* D = A ? GetWorld()->SpawnActor<ADsDebris>(A->GetActorLocation(), FRotator::ZeroRotator, Sp) : nullptr;
		if (D)
		{
			UStaticMesh* S = A->GetStaticMeshComponent()->GetStaticMesh(); const FBox Bx = S->GetBoundingBox(); const FTransform X = A->GetActorTransform(); UBoxComponent* B = NewObject<UBoxComponent>(D); B->SetBoxExtent((Bx.GetExtent() * X.GetScale3D().GetAbs() * 0.9f).ComponentMax(FVector(2))); B->SetWorldTransform(FTransform(X.GetRotation(), X.TransformPosition(Bx.GetCenter()))); B->RegisterComponent();
			D->Whole = NewObject<UStaticMeshComponent>(D); D->Whole->SetStaticMesh(S); for (int32 k = 0; k < A->GetStaticMeshComponent()->GetNumMaterials(); ++k) D->Whole->SetMaterial(k, A->GetStaticMeshComponent()->GetMaterial(k)); D->Whole->SetCollisionEnabled(ECollisionEnabled::NoCollision); D->Whole->SetWorldTransform(X); D->Whole->RegisterComponent(); UDsPieces::Copy(A->GetStaticMeshComponent(), D->Whole); D->Whole->AttachToComponent(B, FAttachmentTransformRules::KeepWorldTransform);
			B->SetCollisionObjectType(ECC_PhysicsBody); B->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics); B->SetCollisionResponseToAllChannels(ECR_Ignore); for (ECollisionChannel Ch : { ECC_WorldStatic, ECC_WorldDynamic, ECC_PhysicsBody }) B->SetCollisionResponseToChannel(Ch, ECR_Block); B->SetUseCCD(true); B->SetSimulatePhysics(true); B->SetMassOverrideInKg(NAME_None, 20); D->Floor = Bx.TransformBy(X).Min.Z;
			FVector Away = (Where - From).GetSafeNormal2D(); if (Away.IsNearlyZero()) Away = FMath::VRand().GetSafeNormal2D(); B->SetPhysicsLinearVelocity(Away * FMath::FRandRange(180.f, 300.f) + FVector(0, 0, 120)); B->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * 220); D->Bodies.Add(B); D->Bones.Add(NAME_None); D->From.Add(FTransform::Identity); Debris.Add(D); Bits = D;
		}
	}
	else if (Models.IsValidIndex(G.Model))
	{
		const FModel& M = Models[G.Model]; USkeletalMesh* S = UDsFiles::Get(this)->Skin(TEXT("brk"), TEXT("SK_") + M.Name); FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ADsDebris* D = S ? GetWorld()->SpawnActor<ADsDebris>(G.X.GetLocation(), G.X.Rotator(), Sp) : nullptr)
		{
			D->Floor = G.Space.IsValid ? G.Space.Min.Z : G.X.GetLocation().Z; D->SetActorScale3D(G.X.GetScale3D()); D->Skin->SetSkinnedAssetAndUpdate(S); const TArray<FSkeletalMaterial>& Ms = S->GetMaterials(); for (int32 k = 0; k < Ms.Num(); ++k) { const FString Mn = Ms[k].MaterialSlotName.ToString(); if (UMaterialInterface* X = UDsFiles::Get(this)->LevelSurface(Mn)) D->Skin->SetMaterial(k, X); } DsCleanLib::Stored(D->Skin); D->Skin->SetCustomPrimitiveDataVector4(0, FVector4(1, 1, 1, 1));   UPhysicalMaterial* Ph = NewObject<UPhysicalMaterial>(D); Ph->Friction = M.Friction; Ph->Restitution = M.Bounce; FVector Away = (Where - From).GetSafeNormal2D(); if (Away.IsNearlyZero()) Away = FVector::UpVector; const FVector Hit = Where - Away * FMath::Min(60.0, G.Space.GetExtent().Size2D());
			for (const FPiece& P : M.P)
			{
				const FTransform Bone = D->Skin->GetBoneTransformByName(P.Bone, EBoneSpaces::WorldSpace); const FTransform& Cx = D->Skin->GetComponentTransform(); const FTransform At(Cx.GetRotation() * P.Q, Cx.TransformPosition(P.Mid + P.Off));
				UBoxComponent* B = NewObject<UBoxComponent>(D); B->SetBoxExtent((P.Half * G.X.GetScale3D().GetAbs()).ComponentMax(FVector(1.2))); B->SetWorldTransform(FTransform(At.GetRotation(), At.GetLocation())); B->RegisterComponent();
				B->SetCollisionObjectType(ECC_PhysicsBody); B->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics); B->SetCollisionResponseToAllChannels(ECR_Ignore); B->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block); B->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block); if (M.P.Num() <= 24) B->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);
				B->SetPhysMaterialOverride(Ph); B->SetUseCCD(true); B->SetSimulatePhysics(true); B->SetMassOverrideInKg(NAME_None, FMath::Clamp(P.Mass, 0.2f, 60.f));

				const FVector V = At.GetLocation() - Hit; const float Dm = V.Size() / 100, a = FMath::Clamp((Dm - K.In) / FMath::Max(0.01f, K.Out - K.In), 0.f, 1.f), Sv = FMath::Lerp(K.V0, K.V1, a) * 100;
				B->SetPhysicsLinearVelocity((V.GetSafeNormal() + Away * 0.5f + FVector(0, 0, 0.25f)).GetSafeNormal() * Sv * FMath::FRandRange(0.7f, 1.f)); B->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * Sv * 0.8f);
				D->Bodies.Add(B); D->Bones.Add(P.Bone); D->From.Add(Bone.GetRelativeTransform(FTransform(At.GetRotation(), At.GetLocation())));
			}
			Debris.Add(D); Bits = D;
		}
		else { if (!S) UE_LOG(LogTemp, Warning, TEXT("Ds: no pieces for %s"), *M.Name); }
	}
	UE_LOG(LogTemp, Display, TEXT("Ds: broke %d %s%s, %d so far"), i, Models.IsValidIndex(G.Model) ? *Models[G.Model].Name : TEXT("-"), K.bBoom ? TEXT(" (powder)") : TEXT(""), Broken);
	ADsScene::Broke(this, i, Burn, Bits);
	if (ADsEvents* E = ADsEvents::Of(GetWorld())) E->Twin(G.X.GetLocation(), Models.IsValidIndex(G.Model) ? Models[G.Model].Name : FString(), bUp);
	const TArray<int32> W = G.With; for (int32 k : W) Smash(k, From, By);
	if (bUp) if (ADsEvents* E = ADsEvents::Of(GetWorld())) E->Powder(Where, By);
}

void ADsBreak::Tell(const FVector& P, float R) const { for (const ADsDebris* D : Debris) if (IsValid(D) && FVector::Dist(D->GetActorLocation(), P) < R) UE_LOG(LogTemp, Display, TEXT("Ds: TOUR near pieces of %s at %s, %s for %.1f s, seen %d"), D->Whole ? *GetNameSafe(D->Whole->GetStaticMesh()) : *GetNameSafe(D->Skin->GetSkinnedAsset()), *(D->Whole ? D->Whole->Bounds.Origin : D->Skin->Bounds.Origin).ToCompactString(), D->bRest ? TEXT("at rest") : TEXT("falling"), D->T, D->WasRecentlyRendered(1.f)); for (int32 i = 0; i < Things.Num(); ++i) if (!Things[i].bGone && FVector::Dist(Things[i].X.GetLocation(), P) < R) UE_LOG(LogTemp, Display, TEXT("Ds: TOUR near %d %s at %s, breaks by %d"), i, *Models[Things[i].Model].Name, *Things[i].X.GetLocation().ToCompactString(), Kinds[Things[i].Kind].By); }
