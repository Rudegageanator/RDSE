#include "DsEvents.h"
#include "DsRest.h"
#include "TimerManager.h"
#include "DsParts.h"
#include "DsTables.h"
#include "DsGuest.h"
#include "DsOnline.h"
#include "DsCleanBody.h"
#include "DsCleanLib.h"
#include "Internationalization/Regex.h"
#include "DsAgain.h"
#include "DsFogPage.h"
#include "DsField.h"
#include "DsFilm.h"
#include "DsPages.h"
#include "DsBreak.h"
#include "DsEnemy.h"
#include "DsFx.h"
#include "DsPlayer.h"
#include "DsTravel.h"
#include "DsWords.h"
#include "DsWorld.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "DsHull.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

typedef TSharedPtr<FJsonObject> FEvJ;
static FEvJ DsJson(const FString& Name)
{
	static TMap<FString, FEvJ> All; if (const FEvJ* O = All.Find(Name)) return *O; FString T; FEvJ O; if (FFileHelper::LoadFileToString(T, *(FPaths::ProjectContentDir() / TEXT("Ds/Data") / Name))) FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(T), O);
	if (!O) { O = MakeShared<FJsonObject>(); UE_LOG(LogTemp, Warning, TEXT("Ds: no %s"), *Name); } All.Add(Name, O); return O;
}
static FVector DsVec(const TArray<TSharedPtr<FJsonValue>>& A) { return A.Num() >= 3 ? FVector(A[0]->AsNumber(), A[1]->AsNumber(), A[2]->AsNumber()) : FVector::ZeroVector; }

struct FDsPieceGrid
{
	static constexpr double Cell = 128;
	const UWorld* W = nullptr; TArray<AStaticMeshActor*> All; TMap<FIntVector, TArray<int32>> At;
	static FIntVector Of(const FVector& P) { return FIntVector(FMath::FloorToInt32(P.X / Cell), FMath::FloorToInt32(P.Y / Cell), FMath::FloorToInt32(P.Z / Cell)); }
	explicit FDsPieceGrid(UWorld* In) : W(In) { for (TActorIterator<AStaticMeshActor> It(In); It; ++It) { At.FindOrAdd(Of(It->GetActorLocation())).Add(All.Num()); All.Add(*It); } }
	TArray<int32> Near(const FVector& P) const { TArray<int32> R; const FIntVector C = Of(P); for (int32 x = -1; x <= 1; ++x) for (int32 y = -1; y <= 1; ++y) for (int32 z = -1; z <= 1; ++z) if (const TArray<int32>* L = At.Find(C + FIntVector(x, y, z))) R.Append(*L); R.Sort(); return R; }
};
static FDsPieceGrid* GPieces = nullptr;

FBoxSphereBounds UDsObjSkin::CalcBounds(const FTransform& T) const
{
	const USkeletalMesh* M = GetSkeletalMeshAsset(); const FSkeletalMeshRenderData* D = M ? M->GetResourceForRendering() : nullptr; const TArray<FTransform>& S = GetComponentSpaceTransforms();
	if (!D || !D->LODRenderData.Num() || S.Num() != M->GetRefSkeleton().GetNum()) return Super::CalcBounds(T);
	const TArray<FMatrix44f>& Iv = M->GetRefBasesInvMatrix(); const FBox Own = M->GetBounds().GetBox(); FBox B(ForceInit); TSet<int32> Had;
	for (const FSkelMeshRenderSection& R : D->LODRenderData[0].RenderSections) for (const FBoneIndexType I : R.BoneMap) if (S.IsValidIndex(I) && Iv.IsValidIndex(I) && !Had.Contains(I)) { Had.Add(I); B += Own.TransformBy(FMatrix(Iv[I]) * S[I].ToMatrixWithScale()); }
	return B.IsValid ? FBoxSphereBounds(B).TransformBy(T) : Super::CalcBounds(T);
}

ADsObj::ADsObj() { PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.bStartWithTickEnabled = false; RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); RootComponent->SetMobility(EComponentMobility::Movable); }

static bool DsOldBody(const FString& M) { static const TSet<FString> S = { TEXT("o1101"), TEXT("o2195"), TEXT("o2471"), TEXT("o4219"), TEXT("o5200"), TEXT("o5210"), TEXT("o5220"), TEXT("o5230"), TEXT("o5290") }; return S.Contains(M); }

struct FDsPerch { FVector At; FQuat Q; int32 Sit = 0; };
static const FDsPerch* DsPerch(const UWorld* W, int32 Id)
{
	static TMap<FString, TMap<int32, FDsPerch>> All; static bool bRead = false;
	if (!bRead) { bRead = true; TArray<FString> Ls, X; FFileHelper::LoadFileToStringArray(Ls, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/crow.txt"))); for (const FString& L : Ls) { if (!L.StartsWith(TEXT("C "))) continue; X.Reset(); L.ParseIntoArrayWS(X); if (X.Num() < 11) continue; auto N = [&X](int32 I) { return FCString::Atod(*X[I]); }; FDsPerch& P = All.FindOrAdd(X[1]).Add(FCString::Atoi(*X[2])); P.At = FVector(N(3), N(4), N(5)); P.Q = FQuat(N(6), N(7), N(8), N(9)).GetNormalized(); P.Sit = FCString::Atoi(*X[10]); } }
	const FString M = UWorld::RemovePIEPrefix(W->GetMapName()); for (const auto& G : All) if (M.StartsWith(G.Key)) return G.Value.Find(Id); return nullptr;
}

void ADsObj::Init(int32 InId, const FString& InModel)
{
	Id = InId; Model = InModel; if (Model == TEXT("o5995")) if (const FDsPerch* P = DsPerch(GetWorld(), Id)) { SetActorLocationAndRotation(P->At, P->Q); Sit = P->Sit; } UDsFiles* F = UDsFiles::Get(this); const FEvJ All = DsJson(TEXT("objects.json")); const FEvJ* O = nullptr; const bool bKnown = All->TryGetObjectField(Model, O);
	if (bKnown) { const FEvJ* Mk; if ((*O)->TryGetObjectField(TEXT("marks"), Mk)) for (const auto& P : (*Mk)->Values) { const auto& A = P.Value->AsArray(); if (A.Num() >= 4) Marks.Add(FCString::Atoi(*FString(*P.Key)), FTransform(FRotator(0, A[3]->AsNumber(), 0), DsVec(A))); } }

	if (Model.StartsWith(TEXT("o25")) || Model.StartsWith(TEXT("o811")) || (bKnown && (*O)->HasField(TEXT("size"))))
	{

		const TArray<TSharedPtr<FJsonValue>>* Z = nullptr; FVector S(20, 260, 320); if (bKnown && (*O)->TryGetArrayField(TEXT("size"), Z)) S = DsVec(*Z);
		if (bKnown) for (const TCHAR* By : { TEXT("sizes"), TEXT("size_by_ent"), TEXT("size_by_entity") }) { const FEvJ* M = nullptr; const TArray<TSharedPtr<FJsonValue>>* Ze = nullptr; if ((*O)->TryGetObjectField(By, M) && (*M)->TryGetArrayField(FString::FromInt(Id), Ze)) { S = DsVec(*Ze); break; } }
		FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ADsFog* G = GetWorld()->SpawnActor<ADsFog>(GetActorLocation(), GetActorRotation() + FRotator(0, S.X > S.Y ? 90 : 0, 0), Sp)) { G->Init(FMath::Max(S.X, S.Y), S.Z, true); G->bScript = true; Fog = G; } return;
	}

	{
		struct FPt { int32 Id = 0; FName Bone; FTransform At; }; static TMap<FString, TArray<FPt>> All2; static bool bRead = false;
		if (!bRead) { bRead = true; TArray<FString> Ls, W; FFileHelper::LoadFileToStringArray(Ls, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/objdmy.txt"))); for (const FString& X : Ls) { W.Reset(); X.ParseIntoArrayWS(W); if (W.Num() < 7) continue; FPt P; P.Id = FCString::Atoi(*W[1]); P.Bone = FName(*W[2]); P.At = FTransform(FRotator(0, FCString::Atof(*W[6]), 0), FVector(FCString::Atod(*W[3]), FCString::Atod(*W[4]), FCString::Atod(*W[5]))); All2.FindOrAdd(W[0]).Add(P); } }
		if (const TArray<FPt>* L2 = All2.Find(Model)) for (const FPt& P : *L2) if (P.Id < 190) { if (!Marks.Contains(P.Id)) Marks.Add(P.Id, P.At); Hangs.Add(P.Id, P.Bone); }
	}

	if (Model.StartsWith(TEXT("o014"))) if (const ADsBreak* Br = ADsBreak::Of(GetWorld())) if (Br->At(GetActorLocation(), 70) >= 0) { UE_LOG(LogTemp, Display, TEXT("Ds: object %d %s is a powder barrel of the level"), Id, *Model); return; }
	USkeletalMesh* K = F->Skin(Model, TEXT("SK_") + Model); UStaticMesh* S = K ? nullptr : F->Solid(Model, TEXT("SM_") + Model);
	if (K)
	{
		Skin = NewObject<UDsObjSkin>(this); Skin->SetupAttachment(RootComponent); Skin->SetSkeletalMesh(K); Skin->RegisterComponent(); Skin->SetCollisionEnabled(ECollisionEnabled::NoCollision); Skin->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		Skin->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones; Set = &F->Clips(Model);
	}

	if (Skin) { Skin->SetGenerateOverlapEvents(false); F->ApplyMaterials(Skin); F->Dress(Skin, Model); if (Model == TEXT("o5995")) Skin->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered; }
	if (S) { DsCleanLib::Bodies({ S }); Solid = NewObject<UStaticMeshComponent>(this); Solid->SetMobility(EComponentMobility::Movable); Solid->SetupAttachment(RootComponent); Solid->SetStaticMesh(S); Solid->RegisterComponent(); F->Dress(Solid, Model); Solid->SetCollisionProfileName(TEXT("BlockAll")); }
	const int32 Own = bKnown && Skin && (*O)->HasField(TEXT("boxes")) && Model != TEXT("o5995") ? UDsHull::Put(this, Skin, Model, Hulls) : -1;
	const TArray<TSharedPtr<FJsonValue>>* Bx; if (Own < 0 && bKnown && Skin && Model != TEXT("o5995") && (*O)->TryGetArrayField(TEXT("boxes"), Bx)) for (const auto& V : *Bx)
	{

		const FEvJ B = V->AsObject(); const FName Bone(*B->GetStringField(TEXT("bone"))); UBoxComponent* C = NewObject<UBoxComponent>(this); C->SetupAttachment(Skin, Bone); C->SetBoxExtent(DsVec(B->GetArrayField(TEXT("half"))));
		const auto& Q = B->GetArrayField(TEXT("quat")); C->SetRelativeLocationAndRotation(DsVec(B->GetArrayField(TEXT("mid"))), FQuat(Q[0]->AsNumber(), Q[1]->AsNumber(), Q[2]->AsNumber(), Q[3]->AsNumber()));
		C->SetGenerateOverlapEvents(false); C->RegisterComponent(); C->SetCollisionProfileName(TEXT("BlockAll")); Boxes.Add(C);
	}

	if (GPieces && GPieces->W == GetWorld()) { for (int32 Ix : GPieces->Near(GetActorLocation())) { AStaticMeshActor* It = GPieces->All[Ix]; const UStaticMesh* X = It->GetStaticMeshComponent()->GetStaticMesh(); if (X && FVector::Dist(It->GetActorLocation(), GetActorLocation()) < 60 && X->GetPathName().Contains(Model)) Old.Add(It); } }
	else for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It) { const UStaticMesh* X = It->GetStaticMeshComponent()->GetStaticMesh(); if (X && FVector::Dist(It->GetActorLocation(), GetActorLocation()) < 60 && X->GetPathName().Contains(Model)) Old.Add(*It); }
	const int32 Copies = Old.Num(); const bool bOldBody = DsOldBody(Model);
	if (bOldBody) { if (Skin) Skin->SetVisibility(false, false); if (Solid) Solid->SetVisibility(false, false); for (AStaticMeshActor* A : Old) A->SetActorEnableCollision(false); }
	else if (K || S)
	{

		const bool bShape = !Solid && !Boxes.Num() && !Hulls.Num() && !Model.StartsWith(TEXT("o03")) && !Model.StartsWith(TEXT("o04")) && Model != TEXT("o3110");
		for (AStaticMeshActor* A : Old)
		{
			const FString Pn = A->GetStaticMeshComponent()->GetStaticMesh()->GetPathName(); A->SetActorHiddenInGame(true);
			if (bShape && Pn.Contains(TEXT("/COL/")) && !Pn.Contains(TEXT("ladder")) && !Pn.Contains(TEXT("hatch"))) { Hard.Add(A); UE_LOG(LogTemp, Display, TEXT("Ds: object %d %s keeps the level's shape %s"), Id, *Model, *A->GetStaticMeshComponent()->GetStaticMesh()->GetName()); }
			else A->SetActorEnableCollision(false);
		}
		Old.Reset();
	}
	else for (int32 i = Old.Num() - 1; i >= 0 && Old.Num() > 1; --i) if (Old[i]->GetStaticMeshComponent()->GetStaticMesh()->GetName().Contains(TEXT("havok"))) { Old[i]->SetActorHiddenInGame(true); Old[i]->SetActorEnableCollision(false); Old.RemoveAt(i); }
	Rest(); if (Sit >= 0 && Skin && Move(Sit)) { Play(Sit, true); T = FMath::FRandRange(0.f, L); } Pose(); UE_LOG(LogTemp, Display, TEXT("Ds: object %d %s: %s, %d moves, %d boxes, %d own shapes, %d marks, %d copies in the level"), Id, *Model, bOldBody ? TEXT("old game's body, not drawn") : K ? TEXT("own body") : S ? TEXT("solid") : Copies ? TEXT("from the level") : TEXT("nothing to show"), Set ? Set->Num() : 0, Boxes.Num(), Hulls.Num(), Marks.Num(), Copies);
}

void ADsObj::Rest()
{
	if (!Skin || !Move(0) || !Move(1)) return; static TMap<FString, bool> Known; const bool* Was = Known.Find(Model);
	if (!Was)
	{
		auto Look = [this](int32 K, bool bEnd)
		{
			UAnimSequence* A = *Move(K); Skin->PlayAnimation(A, false); Skin->SetPlayRate(0); Skin->SetPosition(bEnd ? A->GetPlayLength() : 0, false); Skin->TickAnimation(0, false); Skin->RefreshBoneTransforms();
			TArray<FVector> P; for (const FTransform& X : Skin->GetComponentSpaceTransforms()) P.Add(X.TransformPosition(FVector(100))); return P;
		};
		auto Far = [](const TArray<FVector>& A, const TArray<FVector>& B) { double D = 0; for (int32 i = 0; i < FMath::Min(A.Num(), B.Num()); ++i) D = FMath::Max(D, FVector::Dist(A[i], B[i])); return D; };
		const TArray<FVector> A = Look(0, false), B = Look(0, true), C = Look(1, false), E = Look(1, true); const bool b = Far(A, B) < 1 && Far(A, E) < 5 && Far(A, C) > 20;
		if (b) UE_LOG(LogTemp, Display, TEXT("Ds: %s rests at the start of its first move (%.0f cm from its move 0)"), *Model, Far(A, C)); Was = &Known.Add(Model, b);
	}
	bShut = *Was;
}

bool ADsObj::Play(int32 K, bool bLoop)
{
	if (Model == TEXT("o5995") && K >= 200 && K < 300 && !Move(200)) K = K == 200 ? 10 : K - 191;
	Cur = K; T = 0; bOver = false; bLoopCur = bLoop; const TObjectPtr<UAnimSequence>* A = Move(K); L = A ? (*A)->GetPlayLength() : 0.5f; SetActorTickEnabled(true); Pose();
	if (!A) UE_LOG(LogTemp, Display, TEXT("Ds: object %d %s has no move %d"), Id, *Model, K);
	if (!A && K == 1 && Shatter()) { Show(false); return true; } return A != nullptr;
}
const TObjectPtr<UAnimSequence>* ADsObj::Move(int32 K)
{
	if (K > 200 && K < 204 && Model == TEXT("o5995")) K = 200;
	if (const TObjectPtr<UAnimSequence>* A = Set ? Set->Find(K) : nullptr) return A;
	if (!bNamed)
	{

		static TMap<FString, TArray<TPair<int32, FSoftObjectPath>>> Known; bNamed = true; const TArray<TPair<int32, FSoftObjectPath>>* Had = Known.Find(Model);
		if (!Had)
		{
			TArray<TPair<int32, FSoftObjectPath>>& New = Known.Add(Model); TArray<FAssetData> Ls; FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get().GetAssetsByPath(FName(*(TEXT("/Game/Ds/obj/") + Model)), Ls, true);
			for (const FAssetData& D : Ls) if (D.AssetClassPath.GetAssetName() == TEXT("AnimSequence"))
			{
				const FString N = D.AssetName.ToString().ToLower(); const int32 Nr = N.Contains(TEXT("broken")) ? 2 : N.Contains(TEXT("break")) ? 1 : N.EndsWith(TEXT("idle")) ? 0 : -1; if (Nr >= 0) New.Emplace(Nr, D.ToSoftObjectPath());
			}
			for (const FString& O : DsCleanBody::Moves(Model)) { const FString N = FPaths::GetBaseFilename(O).ToLower(); const int32 Nr = N.Contains(TEXT("broken")) ? 2 : N.Contains(TEXT("break")) ? 1 : N.EndsWith(TEXT("idle")) ? 0 : -1; if (Nr >= 0) New.Emplace(Nr, FSoftObjectPath(O)); }
			Had = &New;
		}
		for (const auto& P : *Had) if (!Named.Contains(P.Key)) if (UAnimSequence* S = DsCleanBody::Load<UAnimSequence>(P.Value.ToString())) Named.Add(P.Key, S);
		if (Named.Num()) UE_LOG(LogTemp, Display, TEXT("Ds: %s moves by name: %d"), *Model, Named.Num());
	}
	return Named.Find(K);
}
bool ADsObj::Shatter()
{
	if (bShattered) return true; USkeletalMesh* M = DsCleanBody::Load<USkeletalMesh>(*FString::Printf(TEXT("/Game/Ds/obj/%s_broken/SK_%s_broken.SK_%s_broken"), *Model, *Model, *Model)); if (!M || !M->GetPhysicsAsset()) return false;
	const USceneComponent* Was = Skin ? (USceneComponent*)Skin : Solid ? (USceneComponent*)Solid : GetRootComponent(); AActor* H = GetWorld()->SpawnActor<AActor>(); if (!H || !Was) return false;
	USkeletalMeshComponent* C = NewObject<USkeletalMeshComponent>(H); H->SetRootComponent(C); C->SetSkeletalMesh(M); C->RegisterComponent(); C->SetWorldTransform(Was->GetComponentTransform());
	if (UDsFiles* F = UDsFiles::Get(this)) { F->ApplyMaterials(C); F->Dress(C, Model + TEXT("_broken")); }
	C->SetCollisionProfileName(TEXT("PhysicsActor")); C->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore); C->SetSimulatePhysics(true); C->WakeAllRigidBodies();
	{
		TWeakObjectPtr<USkeletalMeshComponent> Cw = C; const double Low = C->GetComponentLocation().Z - 3000; TSharedRef<int32> Turns = MakeShared<int32>(0); const int32 Me = Id;
		FTimerHandle Th; FTimerDelegate Td; TSharedRef<FTimerHandle> Hd = MakeShared<FTimerHandle>(); TWeakObjectPtr<UWorld> Ww = GetWorld();
		Td.BindLambda([Cw, Low, Turns, Me, Hd, Ww]()
		{
			USkeletalMeshComponent* X = Cw.Get(); UWorld* W = Ww.Get(); if (!X || !W) return; int32 Lost = 0, Awake = 0, There = 0; TArray<int32> Out;
			for (FBodyInstance* B : X->Bodies) if (B && B->IsValidBodyInstance()) { ++There; if (B->GetUnrealWorldTransform().GetLocation().Z < Low) { ++Lost; Out.Add(B->InstanceBoneIndex); } else Awake += B->IsInstanceAwake(); }
			if (Lost >= There) { UE_LOG(LogTemp, Display, TEXT("Ds: the pieces of object %d have fallen out of the world"), Me); if (AActor* A = X->GetOwner()) A->Destroy(); FTimerHandle Mine = *Hd; W->GetTimerManager().ClearTimer(Mine); return; }
			for (int32 I : Out) X->HideBone(I, PBO_Term);
			if (++*Turns < 24 && Awake) return; X->PutAllRigidBodiesToSleep(); X->SetComponentTickEnabled(false); DsRest::Still(X, true); UE_LOG(LogTemp, Display, TEXT("Ds: the pieces of object %d lie still, %.0f cm across"), Me, X->Bounds.SphereRadius); FTimerHandle Mine = *Hd; W->GetTimerManager().ClearTimer(Mine);
		});
		GetWorld()->GetTimerManager().SetTimer(*Hd, Td, 0.5f, true, 1.f);
	}
	bShattered = true; UE_LOG(LogTemp, Display, TEXT("Ds: object %d %s breaks into %d pieces"), Id, *Model, M->GetPhysicsAsset()->SkeletalBodySetups.Num()); return true;
}
void ADsObj::End(int32 K) { Play(K); T = L; bOver = true; Pose(); }

void ADsObj::Pose()
{
	if (!Skin) return; const TObjectPtr<UAnimSequence>* A = Move(Cur >= 0 ? Cur : bShut ? 1 : 0); if (!A) return;
	UAnimSingleNodeInstance* N = Skin->GetSingleNodeInstance(); if (!N || N->GetCurrentAsset() != A->Get()) { Skin->PlayAnimation(*A, false); Skin->SetPlayRate(0); }
	if (!bShut && !Move(0))
	{
		static TMap<FString, FTransform> Turned; const FString Key = FString::Printf(TEXT("%s %d"), *Model, Cur); const FTransform* Q = Turned.Find(Key);
		if (!Q)
		{
			const FReferenceSkeleton* Rs = Skin->GetSkinnedAsset() ? &Skin->GetSkinnedAsset()->GetRefSkeleton() : nullptr; int32 Bn = Rs ? Rs->FindBoneIndex(FName(*Model)) : INDEX_NONE; if (Bn == INDEX_NONE) Bn = 0;
			auto At = [&](float Sec) { Skin->SetPosition(Sec, false); Skin->TickAnimation(0, false); Skin->RefreshBoneTransforms(); return Skin->GetComponentSpaceTransforms().IsValidIndex(Bn) ? Skin->GetComponentSpaceTransforms()[Bn] : FTransform::Identity; };
			FTransform Ref = FTransform::Identity; if (Rs) for (int32 b = Bn; b != INDEX_NONE && Rs->GetRefBonePose().IsValidIndex(b); b = Rs->GetParentIndex(b)) Ref = Ref * Rs->GetRefBonePose()[b];
			const FTransform T0 = At(0), T1 = At((*A)->GetPlayLength()); const float Off = FMath::RadiansToDegrees(T0.GetRotation().AngularDistance(Ref.GetRotation())); const bool bOff = Off > 5 && FMath::RadiansToDegrees(T0.GetRotation().AngularDistance(T1.GetRotation())) < 1;
			FTransform Back = T0.Inverse() * Ref; Back.SetScale3D(FVector(1)); Q = &Turned.Add(Key, bOff ? Back : FTransform::Identity); if (bOff) UE_LOG(LogTemp, Display, TEXT("Ds: %s: move %d turns its bone %s by %.0f degrees against the body: %s"), *Model, Cur, Rs ? *Rs->GetBoneName(Bn).ToString() : TEXT("?"), Off, *Back.ToHumanReadableString().Replace(TEXT("\n"), TEXT(" ")));
		}
		Skin->SetRelativeTransform(*Q);
	}
	Skin->SetPosition(FMath::Min(T, (*A)->GetPlayLength()), false);

	if (!Skin->IsComponentTickEnabled()) { Skin->TickAnimation(0, false); Skin->RefreshBoneTransforms(); }
}

void ADsObj::Tick(float Dt) { Super::Tick(Dt); T += Dt;
	if (Model == TEXT("o5995") && Cur >= 200 && Cur < 204 && T >= L && Move(Cur + 100)) { const float Over = T - L; const int32 To = Cur + 100; Play(To); T = Over; }
	if (Sit >= 0 && Cur == Sit && bLoopCur && Skin && !Skin->WasRecentlyRendered(0.5f)) { T = FMath::Fmod(T, FMath::Max(L, 0.1f)); return; }
	if (T >= L) { if (bLoopCur) T = FMath::Fmod(T, FMath::Max(L, 0.1f)); else { T = L; bOver = true; SetActorTickEnabled(false); } } Pose();

	if (bRolls && bShown) if (ADsBreak* Br = ADsBreak::Of(GetWorld()))
	{

		const FBox X = Space(); const FVector Go = LastBox.IsValid ? X.GetCenter() - LastBox.GetCenter() : FVector::ZeroVector; const int32 N = FMath::Clamp(FMath::CeilToInt(Go.Size() / FMath::Max(20.0, X.GetExtent().GetMin())), 1, 40); LastBox = X;
		for (int32 k = N - 1; k >= 0; --k) Br->Crush(X.ShiftBy(-Go * (double(k) / N)), GetActorLocation());
	} }
void ADsObj::Show(bool b) { bShown = b; SetActorHiddenInGame(!b || bFar); for (AStaticMeshActor* A : Old) A->SetActorHiddenInGame(!b || bFar); if (Fog.IsValid()) Fog->Set(b, bSolid); }
void ADsObj::Far(bool b) { if (b == bFar) return; bFar = b; SetActorHiddenInGame(!bShown || b); for (AStaticMeshActor* A : Old) A->SetActorHiddenInGame(!bShown || b); }
void ADsObj::Hit(bool b) { bSolid = b; SetActorEnableCollision(b); for (AStaticMeshActor* A : Old) A->SetActorEnableCollision(b); for (AStaticMeshActor* A : Hard) A->SetActorEnableCollision(b); if (Fog.IsValid()) Fog->Set(bShown, b); }
void ADsObj::Glow(bool b)
{
	if (b && !Shine) Shine = ADsField::Play(this, TEXT("loot_keys_099110"), Space().GetCenter(), GetActorRotation()); else if (!b) ADsField::End(this, Shine);
}
bool ADsObj::Mark(int32 N, FTransform& Out) const
{
	const FTransform* P = Marks.Find(N); if (!P) return false; Out = *P * FTransform(GetActorRotation(), GetActorLocation());

	const FName* B = Skin && Skin->GetSkeletalMeshAsset() ? Hangs.Find(N) : nullptr; if (!B) return true;
	const FReferenceSkeleton& R = Skin->GetSkeletalMeshAsset()->GetRefSkeleton(); int32 I = R.FindBoneIndex(*B); if (I < 0) return true;
	FTransform Rest = FTransform::Identity; for (; I >= 0; I = R.GetParentIndex(I)) Rest *= R.GetRefBonePose()[I];
	Out = P->GetRelativeTransform(Rest) * Skin->GetSocketTransform(*B); return true;
}
FBox ADsObj::Space() const
{
	FBox B(ForceInit); for (const UBoxComponent* C : Boxes) B += C->Bounds.GetBox(); for (const UPrimitiveComponent* C : Hulls) B += C->Bounds.GetBox(); if (!B.IsValid && Skin) B = Skin->Bounds.GetBox(); if (Solid) B += Solid->Bounds.GetBox(); for (const AStaticMeshActor* A : Old) B += A->GetStaticMeshComponent()->Bounds.GetBox();
	return B.IsValid ? B : FBox::BuildAABB(GetActorLocation() + FVector(0, 0, 40), FVector(40));
}

static TWeakObjectPtr<ADsEvents> GEvents;
ADsEvents* ADsEvents::Of(const UWorld* W) { ADsEvents* E = GEvents.Get(); return E && E->GetWorld() == W ? E : nullptr; }
ADsEvents::ADsEvents() { PrimaryActorTick.bCanEverTick = true; }
bool ADsEvents::Owe(int32 Boss, int32 Souls) { if (!bBegun || !Clears.Contains(Boss)) return false; Owed += Souls; return true; }
void ADsEvents::Pay() { if (!Owed) return; Ds::Save.Souls += Owed; UE_LOG(LogTemp, Display, TEXT("Ds: the fallen demon's souls: %d"), Owed); Owed = 0; Ds::Store(); }
void ADsEvents::EndPlay(const EEndPlayReason::Type R) { Pay();   ADsFighter::PartRate = nullptr; ADsFighter::Hurting().Remove(OnHurt); ADsFighter::Sweeping().Remove(OnSweep); Super::EndPlay(R); }
FString ADsEvents::Text(int32 Msg) const { const FString* T = Texts.Find(Msg); return T ? *T : FString(); }
bool ADsEvents::Flag(int32 Id) const { return Ds::Save.Flags.Contains(Id); }
bool ADsEvents::Attr(int32 A) { return (A & ((DsOnline::Session() ? 1 : 2) | (DsOnline::Guest() ? 8 : 4) | (DsOnline::Guest() ? DsOnline::Side() == 1 ? 64 : 128 : Ds::Save.bSoulForm ? 32 : 16))) != 0; }
FVector ADsEvents::FeetOf(const ADsFighter* V) { return V->GetActorLocation() - FVector(0, 0, V->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()); }

bool ADsEvents::Things(const FString& Map, TFunctionRef<bool()> Full)
{
	const FEvJ J = DsJson(TEXT("ev.json")); const FEvJ* Lv = nullptr, *Lx = nullptr; if (!Ds::Maps.Find(Map) || !J->TryGetObjectField(TEXT("levels"), Lv) || !(*Lv)->TryGetObjectField(Map, Lx) || !FPaths::FileExists(FPaths::ProjectContentDir() / TEXT("Ds/Data") / (TEXT("ev_") + Map + TEXT(".lua")))) return true;
	GEvents = this; const TArray<TSharedPtr<FJsonValue>>& L = (*Lx)->GetArrayField(TEXT("obj")); if (ThingAt >= L.Num()) return true; FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (!Pieces) Pieces = MakeShared<FDsPieceGrid>(GetWorld()); TGuardValue<FDsPieceGrid*> Known(GPieces, Pieces.Get());
	if (!PartOf.Num()) for (const auto& Pt : (*Lv)->Values)
	{
		const FString Pn(*FString(*Pt.Key)); if (Pn == Map || !Pn.StartsWith(Map) || Pn.Mid(Map.Len()).IsEmpty() || !Pn.Mid(Map.Len()).IsNumeric()) continue; const TArray<TSharedPtr<FJsonValue>>* Po; if (!Pt.Value->AsObject()->TryGetArrayField(TEXT("obj"), Po)) continue;
		for (const auto& Ob : *Po) { const FEvJ O = Ob->AsObject(); const FVector At = DsVec(O->GetArrayField(TEXT("pos"))); PartOf.Add(FString::Printf(TEXT("%d %d %d %d"), (int32)O->GetNumberField(TEXT("id")), FMath::RoundToInt(At.X / 5), FMath::RoundToInt(At.Y / 5), FMath::RoundToInt(At.Z / 5)), Pn); }
	}
	for (; ThingAt < L.Num(); ++ThingAt)
	{
		if (Full()) return false; const FEvJ O = L[ThingAt]->AsObject(); const int32 Id = (int32)O->GetNumberField(TEXT("id")); ADsObj* A = GetWorld()->SpawnActor<ADsObj>(DsVec(O->GetArrayField(TEXT("pos"))), FRotator(0, O->GetNumberField(TEXT("yaw")), 0), Sp); const TArray<TSharedPtr<FJsonValue>>* Q; if (A && O->TryGetArrayField(TEXT("q"), Q) && Q->Num() == 4) A->SetActorRotation(FQuat((*Q)[0]->AsNumber(), (*Q)[1]->AsNumber(), (*Q)[2]->AsNumber(), (*Q)[3]->AsNumber())); if (A) { A->Init(Id, O->GetStringField(TEXT("n"))); A->Part = PartOf.FindRef(FString::Printf(TEXT("%d %d %d %d"), Id, FMath::RoundToInt(A->GetActorLocation().X / 5), FMath::RoundToInt(A->GetActorLocation().Y / 5), FMath::RoundToInt(A->GetActorLocation().Z / 5))); Objs.Add(Id, A); }
	}
	Pieces.Reset(); return true;
}

bool ADsEvents::Begin(const FString& Map)
{
	MapName = Map; M = Ds::Maps.Find(Map); const FEvJ J = DsJson(TEXT("ev.json")); const FEvJ* Lv, *Lx, *T; if (!M || !J->TryGetObjectField(TEXT("levels"), Lv) || !(*Lv)->TryGetObjectField(Map, Lx)) return false;
	FString S; if (!FFileHelper::LoadFileToString(S, *(FPaths::ProjectContentDir() / TEXT("Ds/Data") / (TEXT("ev_") + Map + TEXT(".lua"))))) return false; GEvents = this;

	if (Map == TEXT("Nexus")) { FString Deep; if (FFileHelper::LoadFileToString(Deep, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/ev_NexusDeep_own.lua")))) S += TEXT("\n") + Deep; }
	if (J->TryGetObjectField(TEXT("text"), T)) for (const auto& P : (*T)->Values) Texts.Add(FCString::Atoi(*FString(*P.Key)), P.Value->AsString());
	{ FString Clear; if (FFileHelper::LoadFileToString(Clear, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/ev_clear.lua")))) { FRegexMatcher Rx(FRegexPattern(TEXT("proxy:CustomLuaCallStart\\( *4050 *, *(\\d+)")), S); while (Rx.FindNext()) Clears.Add(FCString::Atoi(*Rx.GetCaptureGroup(1))); if (Clears.Num()) S += TEXT("\n") + Clear; } } S += TEXT("\nfunction Lua_MultiDoping(proxy,id) proxy:X_Doping(id) end\n");
	Things(Map, [] { return false; });
	const TArray<TSharedPtr<FJsonValue>>* Co; if (J->TryGetArrayField(TEXT("core"), Co)) for (const auto& V : *Co) { const TArray<TSharedPtr<FJsonValue>>& Q = V->AsArray(); CorePts.Add(DsVec(Q)); if (Q.Num() >= 9) CoreTurn.Add(FRotationMatrix::MakeFromXZ(FVector(Q[3]->AsNumber(), Q[4]->AsNumber(), Q[5]->AsNumber()), FVector(Q[6]->AsNumber(), Q[7]->AsNumber(), Q[8]->AsNumber())).ToQuat()); }
	Verbs(); VerbsPeople(); VerbsPhalanx(); VerbsWorlds(); VerbsStatue(); Lua.bLoops = true; Lua.Host = [this](int32 Obj, const FString& Mt, const TArray<FDsVal>& A) -> FDsVal
	{
		if (Obj == 2) { if (Mt == TEXT("IsNetMessage")) return FDsVal(Now.bNet); if (Mt == TEXT("GetPlayID")) return FDsVal((double)(Now.bNet ? Now.By : DsOnline::Mine())); if (Mt == TEXT("GetParam1")) return FDsVal((double)Now.Ev); if (Mt == TEXT("GetParam2")) return FDsVal((double)Now.Obj); if (Mt == TEXT("GetParam3")) return FDsVal((double)Now.P3); return FDsVal(0.0); }
		if (const FDo* F = Do.Find(Mt)) return (*F)(A);
		if (!Missing.Contains(Mt)) { Missing.Add(Mt); UE_LOG(LogTemp, Display, TEXT("Ds: script asks for %s, not done here"), *Mt); } return FDsVal();
	};

	for (const auto& G : Ds::Lua.Vars()) if (G.Value.T == FDsVal::Num) Lua.Put(G.Key, G.Value);
	bRevivesItself = S.Contains(TEXT("proxy:RevivePlayer()"));
	if (!Lua.Load(S)) { UE_LOG(LogTemp, Error, TEXT("Ds: event script of %s: %s"), *Map, *Lua.Error); return false; }
	Lua.Put(TEXT("param"), FDsVal::Make(FDsVal::Obj, 2)); OnHurt = ADsFighter::Hurting().AddUObject(this, &ADsEvents::Hurt); OnSweep = ADsFighter::Sweeping().AddWeakLambda(this, [this](ADsFighter* By, const FVector& A, const FVector& B, float R, bool bF) { Sweep(By, A, B, R, bF); });

	static const TMap<FString, TArray<FString>> WorldParts = { { TEXT("Boletaria"), { TEXT("m02_02"), TEXT("m02_03") } }, { TEXT("Stonefang"), { TEXT("m06_00"), TEXT("m06_01"), TEXT("m06_02") } },
		{ TEXT("Latria"), { TEXT("m04_00"), TEXT("m04_01"), TEXT("m04_02") } }, { TEXT("Storms"), { TEXT("m03_00"), TEXT("m03_01"), TEXT("m03_02"), TEXT("m03_03") } }, { TEXT("Valley"), { TEXT("m05_00"), TEXT("m05_01"), TEXT("m05_02") } } };
	static const TMap<FString, FString> PartLevel = { { TEXT("Boletaria12"), TEXT("m02_01") }, { TEXT("Boletaria13"), TEXT("m02_02") }, { TEXT("Boletaria14"), TEXT("m02_03") },
		{ TEXT("Stonefang21"), TEXT("m06_00") }, { TEXT("Stonefang22"), TEXT("m06_01") }, { TEXT("Stonefang23"), TEXT("m06_02") }, { TEXT("Latria31"), TEXT("m04_00") }, { TEXT("Latria32"), TEXT("m04_01") }, { TEXT("Latria33"), TEXT("m04_02") },
		{ TEXT("Storms40"), TEXT("m03_00") }, { TEXT("Storms41"), TEXT("m03_01") }, { TEXT("Storms42"), TEXT("m03_02") }, { TEXT("Storms43"), TEXT("m03_03") }, { TEXT("Valley51"), TEXT("m05_00") }, { TEXT("Valley52"), TEXT("m05_01") }, { TEXT("Valley53"), TEXT("m05_02") } };
	const TArray<FString>* MoreParts = Map == TEXT("Boletaria") ? nullptr : WorldParts.Find(Map);
	FString First = Map == TEXT("Nexus") ? TEXT("Initialize_m01_00_00_00") : TEXT("Initialize_m02_00_00_00");
	if (const FString* Pl = PartLevel.Find(Map)) First = TEXT("Initialize_") + *Pl + TEXT("_00_00"); else if (MoreParts && MoreParts->Num()) First = TEXT("Initialize_") + (*MoreParts)[0] + TEXT("_00_00"); (*Lx)->TryGetStringField(TEXT("start"), First); if ((*Lx)->TryGetStringField(TEXT("hall"), HallFn) && Flag(14160)) First = HallFn;
	bBegun = true; Lua.Call(First, { FDsVal::Make(FDsVal::Obj, 1) }); { const FString Boss = TEXT("EventBoss_") + First; if (First.StartsWith(TEXT("Initialize_")) && Lua.Has(Boss)) Lua.Call(Boss, { FDsVal::Make(FDsVal::Obj, 1) }); }   Starts.Add({ 4060, 0, 0, true }); if (Lua.Has(TEXT("ClearListen"))) Lua.Call(TEXT("ClearListen"), { FDsVal::Make(FDsVal::Obj, 1) });

	if (Map == TEXT("Nexus") && Lua.Has(TEXT("Initialize_NexusDeep"))) Lua.Call(TEXT("Initialize_NexusDeep"), { FDsVal::Make(FDsVal::Obj, 1) });

	if (Map == TEXT("Boletaria")) if (ADsFog* G = GetWorld()->SpawnActor<ADsFog>(FVector(-1600, 47964, 4898), FRotator(0, -90, 0))) { G->Init(470, 720, true); G->bScript = true; Veil = G; }
	if (Map == TEXT("Boletaria") && Lua.Has(TEXT("Initialize_m02_01_00_00"))) { Lua.Call(TEXT("Initialize_m02_01_00_00"), { FDsVal::Make(FDsVal::Obj, 1) }); if (Lua.Has(TEXT("EventBoss_Initialize_m02_01_00_00"))) Lua.Call(TEXT("EventBoss_Initialize_m02_01_00_00"), { FDsVal::Make(FDsVal::Obj, 1) }); ADsFighter::PartRate = [this](ADsFighter* V, const FVector& W, float H, bool bS) { return BodyRate(V, W, H, bS); }; }

	{
		TArray<FString> Rest; if (Map == TEXT("Boletaria")) Rest = WorldParts.FindChecked(TEXT("Boletaria")); else if (MoreParts) Rest = *MoreParts;
		for (const FString& Pt : Rest)
		{
			const FString Fn = TEXT("Initialize_") + Pt + TEXT("_00_00"); if (Fn == First || !Lua.Has(Fn)) continue;
			Lua.Call(Fn, { FDsVal::Make(FDsVal::Obj, 1) }); const FString Bs = TEXT("EventBoss_") + Fn; if (Lua.Has(Bs)) Lua.Call(Bs, { FDsVal::Make(FDsVal::Obj, 1) });
		}
	}
	UE_LOG(LogTemp, Display, TEXT("Ds: event script of %s runs: %d objects, %d conditions, %d flags set%s%s"), *Map, Objs.Num(), Regs.Num(), Ds::Save.Flags.Num(), Lua.Error.IsEmpty() ? TEXT("") : TEXT(", error "), *Lua.Error); return true;
}

static ADsFighter* DsWhoIs(const UWorld* W, int32 Id)
{
	static TMap<int32, TWeakObjectPtr<ADsFighter>> By; static uint64 At = 0; static int32 Had = -1; static TWeakObjectPtr<const UWorld> Of; static TSet<int32> None; const auto& All = ADsFighter::All();
	auto Learn = [&]() { By.Reset(); None.Reset(); At = GFrameCounter; Had = All.Num(); Of = W; for (const TWeakObjectPtr<ADsFighter>& P : All) if (P.IsValid() && P->Ent > 0 && P->GetWorld() == W) if (!By.Contains(P->Ent)) By.Add(P->Ent, P); };
	bool bNew = false; if (At != GFrameCounter || Had != All.Num() || Of.Get() != W) { Learn(); bNew = true; }
	const TWeakObjectPtr<ADsFighter>* F = By.Find(Id); if (F && F->IsValid() && (*F)->Ent == Id) return F->Get(); if (!F && (bNew || None.Contains(Id))) return nullptr;
	for (const TWeakObjectPtr<ADsFighter>& P : All) if (P.IsValid() && P->Ent == Id && P->GetWorld() == W) { By.Add(Id, P); return P.Get(); } None.Add(Id); return nullptr;
}
ADsFighter* ADsEvents::Who(int32 Id) const
{
	if (Id > 10000 && Id < 10010 && DsOnline::Session()) return DsOnline::Player(GetWorld(), Id - 10001);
	if (Id >= 10000 && Id < 10010) { const APlayerController* C = GetWorld()->GetFirstPlayerController(); return C ? Cast<ADsFighter>(C->GetPawn()) : nullptr; }
	return Id > 0 ? DsWhoIs(GetWorld(), Id) : nullptr;
}
bool ADsEvents::Same(int32 Asked, const ADsFighter* V) const { return Asked == -1 || (V && Who(Asked) == V); }
const FDsPlace* ADsEvents::Region(int32 Id) const
{
	if (!M) return nullptr; static TMap<int32, int32> By; static const void* Of = nullptr; static int32 Had = -1; if (Of != M->Points.GetData() || Had != M->Points.Num()) { Of = M->Points.GetData(); Had = M->Points.Num(); By.Reset(); for (int32 i = 0; i < Had; ++i) if (!By.Contains(M->Points[i].Ent)) By.Add(M->Points[i].Ent, i); }
	const int32* F = By.Find(Id); return F ? &M->Points[*F] : nullptr;
}
bool ADsEvents::Place(int32 Id, FVector& At) const { if (const ADsFighter* V = Who(Id)) { At = V->GetActorLocation(); return true; } if (const ADsObj* O = Thing(Id)) { At = O->GetActorLocation(); return true; } if (const FDsPlace* R = Region(Id)) { At = R->Pos; return true; } return false; }

bool ADsEvents::Inside(int32 Id, const FVector& At, float More) const
{
	const FDsPlace* R = Region(Id); if (!R) return false; const FVector D = FRotator(0, -R->Yaw, 0).RotateVector(At - R->Pos), Z = R->Dim * 100;

	if (R->Shape == 2) return D.Size() < Z.X + More;
	if (R->Shape == 3) return D.Size2D() < Z.X + More && D.Z > -60 - More && D.Z < Z.Y + More;
	if (R->Shape == 5) return FMath::Abs(D.Y) < Z.X / 2 + More && FMath::Abs(D.X) < Z.Y / 2 + More && D.Z > -60 - More && D.Z < Z.Z + More;
	return D.Size() < 100 + More;
}

void ADsEvents::Put(EOn K, const TArray<FDsVal>& A, int32 W, int32 O, int32 Fn, int32 Once, TFunctionRef<void(FReg&)> More)
{

	const int32 Id = A.Num() ? A[0].I() : 0; const bool bStep = K == EOn::Time || K == EOn::ObjEnd || K == EOn::ChrEnd || K == EOn::Turned || K == EOn::Dialog || K == EOn::Call || K == EOn::Custom; if (Flag(Id) && !Repeat && !bStep) return; auto N = [&A](int32 I) { return A.IsValidIndex(I) ? A[I].I() : 0; };
	TSharedPtr<FReg> R = MakeShared<FReg>(); R->K = K; R->Id = Id; R->bNet = NoNet <= 0; if (W >= 0) R->Who = N(W); if (O >= 0) R->Obj = N(O); if (A.IsValidIndex(Fn)) R->Fn = A[Fn].S; if (A.IsValidIndex(Once)) R->bOnce = A[Once].N != 0; More(*R); Regs.Add(R);
}

void ADsEvents::Call(const FString& Fn, const FPar& P)
{
	if (!Lua.Has(Fn)) { if (!Fn.IsEmpty() && !Missing.Contains(Fn)) { Missing.Add(Fn); UE_LOG(LogTemp, Display, TEXT("Ds: event handler %s is not in this level"), *Fn); } return; }
	const FPar Keep = Now; Now = P; { TGuardValue<int32> No(NoNet, 0); Lua.Call(Fn, { FDsVal::Make(FDsVal::Obj, 1), FDsVal::Make(FDsVal::Obj, 2) }); } Now = Keep; if (!Lua.Error.IsEmpty()) { UE_LOG(LogTemp, Warning, TEXT("Ds: %s: %s"), *Fn, *Lua.Error); Lua.Error.Empty(); }
}

void ADsEvents::Said(ADsFighter* V, int32 Msg)
{
	if (!V || !V->Ent) return; UE_LOG(LogTemp, Display, TEXT("Ds: %s (%d) says %d"), *V->Chr, V->Ent, Msg); const TArray<TSharedPtr<FReg>> L = Regs;
	for (const auto& R : L) if (!R->bGone && R->K == EOn::Msg && R->Who == V->Ent && R->Par == Msg) Fire(R, V->Ent);
}

static FString DsRan(int32 Id, int32 Par, bool bCall, const FString& Fn, int32 Obj, int32 P3) { return FString::Printf(TEXT("%d|%d|%s|%d|%d"), Id, Par, bCall ? TEXT("*") : *Fn, Obj, P3); }
void ADsEvents::Fire(TSharedPtr<FReg> R, int32 Obj, int32 P3)
{
	if (R->bGone) return; if (R->bOnce) { R->bGone = R->bUsed = true; Regs.Remove(R); }
	if (R->Fn != TEXT("dummy") && R->Fn != TEXT("CheckPointIn_AttrCheck") && R->K != EOn::Func && (R->bOnce || !R->bTold)) { R->bTold = true; UE_LOG(LogTemp, Display, TEXT("Ds: event %d -> %s"), R->Id, *R->Fn); }
	FPar P; P.Ev = R->Id; P.Obj = Obj ? Obj : R->Obj ? R->Obj : R->Who; P.P3 = P3; P.bNet = NetBy >= 0; P.By = FMath::Max(0, NetBy);
	if (DsOnline::Session()) { Ran.Add(DsRan(R->Id, R->Par, R->K == EOn::Call || R->K == EOn::Custom, R->Fn, Obj, P3), FPlatformTime::Seconds()); if (R->bNet && NetBy < 0) DsOnline::Event(R->Id, (int32)R->K, R->Par, R->Fn, Obj, P3); }
	TGuardValue<int32> Nb(NetBy, -1); Call(R->Fn, P);
}

void ADsEvents::Remote(int32 By, int32 Id, int32 Kind, int32 Par, const FString& Fn, int32 Obj, int32 P3)
{
	const bool bCall = Kind == (int32)EOn::Call || Kind == (int32)EOn::Custom; if (!bBegun || Leaving >= 0 || (Id == 4050 && Kind == (int32)EOn::Custom)) return; TArray<TSharedPtr<FReg>> L;
	for (const auto& X : Regs) if (!X->bGone && X->Id == Id && (int32)X->K == Kind && (Kind == (int32)EOn::Custom || X->Par == Par) && (bCall || X->Fn == Fn)) { L.Add(X); if (!bCall) break; } if (!L.Num()) return;
	const EOn K = L[0]->K; if (!DsOnline::Guest() && !bCall && K != EOn::Act && K != EOn::ActIn && K != EOn::In && K != EOn::JustIn && K != EOn::JustOut && K != EOn::Near && K != EOn::Far && K != EOn::Struck && K != EOn::Fire && K != EOn::Broke) return;
	const bool bStep = K == EOn::Time || K == EOn::ObjEnd || K == EOn::ChrEnd || K == EOn::Turned || K == EOn::Dialog || K == EOn::Func; if (bStep && !L[0]->bOnce) return;
	if (bCall || !L[0]->bOnce) if (const double* T = Ran.Find(DsRan(Id, L[0]->Par, bCall, Fn, Obj, P3)); T && FPlatformTime::Seconds() - *T < 1) return; UE_LOG(LogTemp, Display, TEXT("Ds: online: event %d -> %s from player %d"), Id, *L[0]->Fn, By); TGuardValue<int32> Nb(NetBy, By); for (const auto& R : L) Fire(R, Obj, P3);
}
void ADsEvents::Deliver(int32 Id, int32 Par, int32 P3) { Starts.Add({ Id, Par, P3, false }); DsOnline::Event(Id, (int32)EOn::Call, Par, FString(), P3 ? P3 : Par, P3); }

void ADsEvents::Warp(int32 Id, const FVector& Feet, float Yaw)
{
	ADsFighter* V = Who(Id); if (!V) { if (ADsObj* O = Thing(Id)) O->SetActorLocationAndRotation(Feet, FRotator(0, Yaw, 0)); return; }
	V->SetActorLocationAndRotation(Feet + FVector(0, 0, V->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 3), FRotator(0, Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics); V->GetCharacterMovement()->Velocity = FVector::ZeroVector;
	if (ADsEnemy* E = Cast<ADsEnemy>(V)) { E->HomePos = Feet; E->HomeYaw = Yaw; }
}

void ADsEvents::Leave(FName Map, FName At, float In)
{
	if (DsOnline::Guest()) return;
	if (Leaving >= 0) return; LeaveTo = Map; LeaveAt = At; Leaving = In; Ds::Store();
}

float ADsEvents::BodyRate(ADsFighter* V, const FVector& Where, float H, bool bShot)
{
	if (!Bodies.Num() || !V || !V->GetMesh()) return 1; USkeletalMeshComponent* Sk = V->GetMesh(); bool bAny = false; for (const auto& B : Bodies) if (Who(B.Value.Chr) == V) { bAny = true; break; } if (!bAny) return 1;
	for (FName Bn = ADsFighter::StruckBone != NAME_None && Sk->GetBoneIndex(ADsFighter::StruckBone) != INDEX_NONE ? ADsFighter::StruckBone : Sk->FindClosestBone(Where); Bn != NAME_None; Bn = Sk->GetParentBone(Bn))
	{
		const FString L = Bn.ToString().ToLower();
		for (auto& B : Bodies)
		{
			FBody& D = B.Value; if (Who(D.Chr) != V) continue;
			for (const FString& X : D.Ignore) if (L.StartsWith(X)) return 0;
			for (const FString& X : D.Bones) if (L.StartsWith(X))
			{
				if (D.bArmed && !(D.bOnce && D.bUsed)) { D.Hp -= H; if (D.Hp <= 0) { D.bArmed = !D.bOnce; D.bUsed = true; BodyDue.AddUnique(B.Key); } }
				UE_LOG(LogTemp, Display, TEXT("Ds: part %d (%s) hit, %.1f left, x%.2f"), B.Key, *L, D.Hp, D.Rate * (bShot ? D.Shot : 1)); return D.Rate * (bShot ? D.Shot : 1);
			}
		}
	}
	return 1;
}

void ADsEvents::Hurt(ADsFighter* V, ADsFighter* By, float N, bool bFire)
{
	if (!V || V->GetWorld() != GetWorld() || !V->Ent) return; const TArray<TSharedPtr<FReg>> L = Regs;
	for (const auto& R : L)
	{
		if (R->bGone || R->Who != V->Ent) continue; if (R->K == EOn::Struck && Same(R->Obj, By)) Fire(R, V->Ent); else if (R->K == EOn::Fire && bFire) Fire(R, V->Ent);
		else if (R->K == EOn::Hurt && Same(R->Obj, By)) { R->Acc += N; if (R->Acc >= V->HpMax * R->Dist) Fire(R, V->Ent); }
	}
}

void ADsEvents::Struck(int32 Id, ADsFighter* By, bool bFire)
{
	TArray<TSharedPtr<FReg>> L = Regs; for (const auto& R : L) if (!R->bGone && R->Who == Id && (R->K == EOn::Struck || (R->K == EOn::Fire && bFire))) Fire(R, Id);
	ADsObj* O = Thing(Id); if (!O || O->bBroken) return; bool bBreaks = false; for (const auto& R : L) if (!R->bGone && R->K == EOn::Broke && R->Who == Id) bBreaks = true; if (!bBreaks) return;
	O->bBroken = true; if (!O->Play(1)) O->Show(false); O->Hit(false); L = Regs; for (const auto& R : L) if (!R->bGone && R->K == EOn::Broke && R->Who == Id) Fire(R, Id);
}

bool ADsEvents::Sweep(ADsFighter* By, const FVector& A, const FVector& B, float R, bool bFire)
{
	bool bAny = false; TArray<int32> Ids; Objs.GetKeys(Ids);
	for (int32 Id : Ids)
	{
		ADsObj* O = Thing(Id); if (!O || !O->bShown || O->bBroken || O->Fog.IsValid() || FVector::DistSquared(O->GetActorLocation(), A) > FMath::Square(900.)) continue;
		const FBox X = O->Space().ExpandBy(R); bool bIn = false; for (int32 k = 0; k <= 6 && !bIn; ++k) bIn = X.IsInsideOrOn(FMath::Lerp(A, B, k / 6.f)); if (bIn) { bAny = true; Struck(Id, By, bFire); }
	}
	return bAny;
}

void ADsEvents::Burst(const FVector& At, float R, const FDsAtk& A, ADsFighter* By)
{
	FDsBlow B; B.Phys = A.Phys; B.Mag = A.Mag; B.Fire = A.Fire; B.Stam = A.Stam; B.Push = A.Push; B.Lvl = A.Lvl; B.bShot = true; B.Of(A);
	const TArray<TWeakObjectPtr<ADsFighter>> L = ADsFighter::All(); for (const auto& P : L) if (P.IsValid() && P->GetWorld() == GetWorld() && !P->bDead && FVector::Dist(P->GetActorLocation(), At) < R + 50 && !P->Harmless()) P->Take(B, nullptr, At);
	if (AActor* H = GetWorld()->SpawnActor<AActor>())
	{
		USceneComponent* C = NewObject<USceneComponent>(H); H->SetRootComponent(C); C->RegisterComponent(); H->SetActorLocation(At); H->SetLifeSpan(1.2f);
		ADsField::Play(this, TEXT("destroyable_exploding_barrel_f096108"), At - FVector(0, 0, 45));
	}
	if (ADsBreak* Br = ADsBreak::Of(GetWorld())) Br->Blast(At, R, By);
	TArray<int32> Ids; Objs.GetKeys(Ids); for (int32 Id : Ids) { const ADsObj* O = Thing(Id); const double D = O ? FVector::Dist(O->GetActorLocation() + FVector(0, 0, 50), At) : 1e9; if (O && !O->bBroken && O->bShown && D < R && D > 5) Struck(Id, By, A.Fire > 0); }
}

void ADsEvents::Twin(const FVector& At, const FString& Name, bool bUp)
{
	if (Name.IsEmpty()) return; TArray<int32> Ids; for (const auto& P : Objs) if (P.Value && !P.Value->bBroken && P.Value->Model.Len() && Name.StartsWith(P.Value->Model) && FVector::Dist(P.Value->GetActorLocation(), At) < 60) Ids.Add(P.Key);
	for (int32 Id : Ids)
	{
		ADsObj* O = Thing(Id); if (!O || O->bBroken || (bUp && O->Model.StartsWith(TEXT("o014")))) continue;
		O->bBroken = true; O->Show(false); O->Hit(false); UE_LOG(LogTemp, Display, TEXT("Ds: object %d %s breaks with its other copy"), Id, *O->Model);
		const TArray<TSharedPtr<FReg>> L = Regs; for (const auto& R : L) if (!R->bGone && R->K == EOn::Broke && R->Who == Id) Fire(R, Id);
	}
}

void ADsEvents::Powder(const FVector& At, ADsFighter* By)
{

	for (const auto& P : Objs) if (P.Value && !P.Value->bBroken && P.Value->Model.StartsWith(TEXT("o014")) && FVector::Dist(P.Value->GetActorLocation() + FVector(0, 0, 50), At) < 90) { const int32 Id = P.Key; Struck(Id, By, true); if (Thing(Id)->bBroken) return; Thing(Id)->bBroken = true; break; }
	if (const FDsAtk* A = Ds::Atk.Find(10190)) Burst(At, 300, *A, By);
}

bool ADsEvents::Offer(ADsPlayer* P, bool bYes)
{
	const bool bGuest = DsOnline::Guest();
	if (!bBegun || FilmId || Leaving >= 0 || Hall >= 0 || P->Busy() || FPlatformTime::Seconds() < Ignore) return false; const FVector Feet = FeetOf(P), Fwd = P->GetActorForwardVector(); TSharedPtr<FReg> Best; double BD = 1e9;
	for (const auto& R : Regs)
	{
		if (bGuest && R->Help >= 10010100 && R->Help <= 10010102) continue;
		if (R->K == EOn::ActIn) { if (Inside(R->Obj, Feet)) { Best = R; break; } continue; }
		if (R->K != EOn::Act) continue; FVector O; FTransform Mk; const ADsObj* X = Thing(R->Obj); if (!Place(R->Obj, O) || (X && !X->bShown)) continue; if (X && !R->Off.IsZero()) O += X->GetActorRotation().RotateVector(R->Off); double D = 1e9;
		if (X && X->Mark(191, Mk))
		{

			const FVector S = Mk.GetLocation(), N = (O - S).GetSafeNormal2D(); D = FMath::Min(FVector::Dist2D(S, Feet), FVector::Dist2D(O, Feet));
			if (D > FMath::Max(R->Dist, 1.f) * 100 || FMath::Abs(S.Z - Feet.Z) > 160 || FMath::Abs(S.Z - Feet.Z) > 1000 || ((Feet - O).GetSafeNormal2D() | (S - O).GetSafeNormal2D()) < -0.2) continue;
			if ((Fwd | Mk.GetRotation().GetForwardVector()) < 0.2 && (Fwd | N) < 0.2) continue;
		}
		else if (X && X->Fog.IsValid())
		{
			const FVector V = Feet - O; D = FMath::Abs(V | X->Fog->GetActorForwardVector()); if (D > R->Dist * 100 || FMath::Abs(V | X->Fog->GetActorRightVector()) > X->Fog->Wide / 2 || FMath::Abs(V.Z) > 200) continue;
		}
		else { D = FVector::Dist2D(O, Feet); if (D > R->Dist * 100 + 20 || FMath::Abs(O.Z - Feet.Z) > 200 || (D > 40 && !P->Facing(O, 80))) continue; }
		if (D < BD) { BD = D; Best = R; }
	}
	if (!Best) return false; P->Action = Text(Best->Help); if (P->Action.IsEmpty()) P->Action = DSW(4654B0C7); if (bYes) Fire(Best); return true;
}

void ADsEvents::Poll(float Dt)
{
	const ADsFighter* P = Who(10000); const TArray<TSharedPtr<FReg>> L = Regs;
	for (const auto& R : L)
	{
		if (R->bGone) continue;
		auto In = [&]() { const ADsFighter* V = Who(R->Who); return V && !V->bDead && Inside(R->Obj, FeetOf(V)); };
		auto Far = [&]() { FVector A, B; return Place(R->Who, A) && Place(R->Obj, B) ? FVector::Dist(A, B) / 100 : -1.0; };
		switch (R->K)
		{
		case EOn::Time: R->Sec -= Dt; if (R->Sec <= 0) { if (!R->bOnce) R->Sec = R->Dist; Fire(R); } break;
		case EOn::In: if (In()) Fire(R); break;
		case EOn::JustIn: { const bool b = In(), bWas = R->bIn; R->bIn = b; if (b && !bWas) Fire(R); break; }
		case EOn::JustOut: { const bool b = In(), bWas = R->bIn; R->bIn = b; if (!b && bWas) Fire(R); break; }
		case EOn::Net: if (P && Inside(R->Obj, FeetOf(P))) Ds::Save.Flags.Add(R->Id); else Ds::Save.Flags.Remove(R->Id); break;
		case EOn::Func: { const FPar Keep = Now; Now = FPar(); Now.Ev = R->Id; const bool b = Lua.Call(R->Check, { FDsVal::Make(FDsVal::Obj, 1), FDsVal::Make(FDsVal::Obj, 2) }).True(); Now = Keep; if (b) Fire(R); break; }
		case EOn::Near: { const double D = Far(); if (D >= 0 && D <= R->Dist) Fire(R); break; }
		case EOn::Far: if (Far() > R->Dist) Fire(R); break;
		case EOn::ObjEnd: { const ADsObj* O = Thing(R->Who); if (!O || O->bOver || O->Cur < 0) Fire(R); break; }
		case EOn::ChrEnd:
		{
			const ADsFighter* V = Who(R->Who); R->Sec += Dt; if (!V || V->bDead) break;

			if (ADsEnemy* E = Cast<ADsEnemy>(Who(R->Who))) if (!E->bAway) { E->Awaited = E->GetWorld()->GetTimeSeconds() + 0.5; if (!E->IsActorTickEnabled()) { E->SetActorTickEnabled(true); E->Unseen(false); E->GetCharacterMovement()->SetComponentTickEnabled(true); } }
			const bool bOn = R->Par < 0 || V->Cur == R->Par || V->Cur % 10000 == R->Par;
			if (bOn && !V->bLoopCur && !V->Ended()) R->bIn = true; else if (R->bIn || R->Sec > 0.6f) Fire(R); break;
		}
		case EOn::Turned: { ADsFighter* V = Who(R->Who); FVector A; if (!V || !Place(R->Obj, A)) { Fire(R); break; } V->FaceTo(A, Dt, 500); R->Sec += Dt; if (V->Facing(A, 8) || R->Sec > 1) Fire(R); break; }
		case EOn::Dead: { const ADsFighter* V = Who(R->Who); if (V && V->Fallen()) Fire(R); break; }
		case EOn::Hp: { const ADsFighter* V = Who(R->Who); if (V && V->Hp <= V->HpMax * R->Dist) Fire(R); break; }
		case EOn::Dialog:
			if (!R->bIn)
			{
				R->bIn = true; FString T = Text(R->Help); if (DsWords::Foreign()) T = DsWords::Of(T); int32 a;
				while ((a = T.Find(TEXT("<?gdsparam@"))) >= 0) { const int32 b = T.Find(TEXT("?>"), ESearchCase::CaseSensitive, ESearchDir::FromStart, a); if (b < 0) break; T = T.Left(a) + Ds::NameOf(DsGoods, FCString::Atoi(*T.Mid(a + 11))) + T.Mid(b + 2); }
				if (ADsPlayer* Y = Cast<ADsPlayer>(Who(10000))) Y->Say(T);
			}
			R->Sec += Dt; if (R->Sec > (R->Par == 2 ? 0.4f : 2.5f)) Fire(R); break;
		default: break;
		}
	}
}

void ADsEvents::Settle(const UWorld* W) { if (ADsEvents* E = Of(W)) if (E->bBegun && !DsFogPage::Building()) E->Deaths(true); }
void ADsEvents::Deaths(bool bAll)
{
	const TArray<TSharedPtr<FReg>> L = Regs; for (const auto& R : L) if (!R->bGone && R->K == EOn::Dead) if (const ADsFighter* V = Who(R->Who); V && V->bDead && !V->IsPlayerControlled() && (bAll || V->Fallen())) Fire(R);
}

void ADsEvents::FarThings()
{
	const UWorld* W = GetWorld(); const APlayerController* PC = W->GetFirstPlayerController(); const UDsParts* Pa = W->GetSubsystem<UDsParts>(); if (!PC || !PC->PlayerCameraManager || !Pa || !Pa->Knows()) return;
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation(); auto Gone = [&](const FVector& At, const FString& Part, TArray<int32>& Near, bool& bAsked) { if (FVector::DistSquared(At, Eye) < FMath::Square(5000.0)) return false; if (!bAsked) { bAsked = true; for (const float R : { 500.f, 1500.f, 4000.f }) { Pa->Beside(At, R, Near); if (Near.Num()) break; } } return Near.Num() ? !Pa->AnyDrawn(Near) : !Part.IsEmpty() && !Pa->Shown(Part) && FVector::DistSquared(At, Eye) > FMath::Square(7000.0); };
	int32 N = 0; for (const auto& X : Objs) if (ADsObj* O = X.Value.Get()) { const bool b = Gone(O->GetActorLocation(), O->Part, O->Beside, O->bAsked); N += b; if (b != O->bFar) O->Far(b); }
	static const TSet<FString> Kings = { TEXT("c1030"), TEXT("c3040"), TEXT("c4050"), TEXT("c5001"), TEXT("c5010"), TEXT("c5020"), TEXT("c5030"), TEXT("c5040"), TEXT("c5080"), TEXT("c5090"), TEXT("c5100"), TEXT("c5110"), TEXT("c6020"), TEXT("c6030"), TEXT("c6040"), TEXT("c6050"), TEXT("c7230") }; const FString Here = Pa->Here();
	int32 Nb = 0; FString Who1; for (const auto& P : ADsFighter::All()) if (ADsEnemy* E = Cast<ADsEnemy>(P.Get())) if (E->GetWorld() == W && !E->bAway && (E->bArena || !E->bLogic || E->bBeyond || Kings.Contains(E->Chr)))
	{
		if (!E->bPartAsked && Kings.Contains(E->Chr)) { E->HomePart = Pa->PartAt(E->HomePos); E->bPartAsked = !E->HomePart.IsEmpty(); }
		const bool bOther = !Here.IsEmpty() && !E->HomePart.IsEmpty() && E->HomePart != Here && FVector::DistSquared(E->GetActorLocation(), Eye) > FMath::Square(8000.0);
		const bool b = bOther || (!E->bAlert && Gone(E->GetActorLocation(), FString(), E->Beside, E->bAsked)); Nb += b; if (b) Who1 += TEXT(" ") + E->Chr; if (b ? (bOther || E->Sleep <= 0) && E->GetMesh()->GetVisibleFlag() : E->bBeyond && E->Sleep <= 0) E->Unseen(b); E->bBeyond = b && (bOther || E->Sleep <= 0); }
	if (ADsField* F = ADsField::Of(this)) F->FarDoors(Pa, Eye); if (N != FarWas || Nb != FarFoes) { FarWas = N; FarFoes = Nb; UE_LOG(LogTemp, Display, TEXT("Ds: far away and not drawn: %d things of %d, %d creatures%s"), N, Objs.Num(), Nb, *Who1); }
}

void ADsEvents::Tick(float Dt)
{
	Super::Tick(Dt); if (!bBegun || DsFogPage::Building()) return;
	if ((FarIn -= Dt) <= 0) { FarIn = 0.4f; FarThings(); }
	if (Leaving < 1e8f) if (const ADsFighter* Pd = Who(10000); Leaving >= 0 || (Pd && Pd->bDead)) Deaths(Leaving >= 0 && Leaving <= Dt);
	if (bStonePage && !DsPage::IsOpen())
	{
		bStonePage = false; ADsPlayer* P = Cast<ADsPlayer>(Who(10000)); if (P) P->bMenu = false;
		if (DsPage::Chosen() && Leaving < 0)
		{
			const int32 Pl = DsPage::Place();
			if (P) { P->bMenu = true; P->Do(P->HasClip(8283) ? 8283 : 6220, 0.15f); }

			LeaveTo = Pl == -2 ? FName(TEXT("Nexus")) : ADsMode::PlaceLevel(Pl); LeaveAt = ADsMode::PlaceArrive(Pl); Leaving = 3.0f; Ds::Store();
			if (Pl == -2) { static const TMap<FString, FName> Back = { { TEXT("Boletaria"), TEXT("nexus_1006") }, { TEXT("Stonefang"), TEXT("nexus_1010") }, { TEXT("Latria"), TEXT("nexus_1008") }, { TEXT("Storms"), TEXT("nexus_1007") }, { TEXT("Valley"), TEXT("nexus_1009") } }; LeaveAt = Back.FindRef(Ds::MapName(GetWorld())); }
		}
	}
	if (Leaving >= 0) { Leaving -= Dt; if (Leaving < 0.4f && DsFogPage::Up() <= 0) DsFogPage::Rise(0.35f); if (Leaving <= 0) { ADsMode::ArriveAt = LeaveAt; DsAgain::Open(this, LeaveTo);   Leaving = 1e9f; } return; }
	if (Hall >= 0)
	{
		Hall -= Dt; if (Hall > 0) return; Hall = -1; Regs.Reset(); Starts.Reset(); ADsField::End(this, Loot); ADsPlayer* Y = Cast<ADsPlayer>(Who(10000)); if (!Y) return; Y->bHeld = false; ADsMode::Land(Y, TEXT("m08_01_start"));
		if (APlayerController* C = GetWorld()->GetFirstPlayerController()) if (C->PlayerCameraManager) C->PlayerCameraManager->StartCameraFade(1, 0, 0.6f, FLinearColor::Black, false, false);
		Lua.Call(HallFn, { FDsVal::Make(FDsVal::Obj, 1) }); Starts.Add({ 4060, 0, 0, true }); if (Lua.Has(TEXT("ClearListen"))) Lua.Call(TEXT("ClearListen"), { FDsVal::Make(FDsVal::Obj, 1) }); UE_LOG(LogTemp, Display, TEXT("Ds: %s runs: %d conditions%s%s"), *HallFn, Regs.Num(), Lua.Error.IsEmpty() ? TEXT("") : TEXT(", error "), *Lua.Error); return;
	}
	const ADsFighter* P = Who(10000); if (!P || P->bDead) return;
	const TArray<FStart> Q = MoveTemp(Starts); Starts.Reset();
	for (const FStart& S : Q)
	{
		if (S.bCustom && S.Id == 4050) { if (DsOnline::Guest()) continue; if (S.Par == 828 && !Owed && DsOnline::Monked()) for (const TArray<FString>& Rw : DsTables::Rows(TEXT("areasouls.txt"))) if (Rw.Num() > 1 && Rw[0] == TEXT("Latria")) Owed = FCString::Atoi(*Rw[1]); DsOnline::Cleared(Owed); }
		bool bAny = false; for (const auto& R : S.L) if (!R->bUsed) { bAny = true; const bool bOff = R->bGone; R->bGone = false; Fire(R, S.bCustom ? S.Par : S.P3 ? S.P3 : S.Par, S.P3); if (bOff) R->bGone = true; }
		const TArray<TSharedPtr<FReg>> L = S.L.Num() ? TArray<TSharedPtr<FReg>>() : Regs; for (const auto& R : L) if (!R->bGone && R->Id == S.Id && ((S.bCustom && R->K == EOn::Custom) || (!S.bCustom && R->K == EOn::Call && R->Par == S.Par))) { bAny = true; Fire(R, S.bCustom ? S.Par : S.P3 ? S.P3 : S.Par, S.P3); }

		if (!bAny && S.bCustom && S.Id == 4013) if (const FDo* Move = Do.Find(TEXT("BP_PlayAnimationEx"))) { (*Move)({ FDsVal((double)S.Par), FDsVal((double)S.P3) }); UE_LOG(LogTemp, Display, TEXT("Ds: together: %d plays %d"), S.Par, S.P3); }
		if (!bAny && !S.bCustom && S.Par == 1 && (S.Id == 4010 || S.Id == 4012)) if (ADsFighter* Y = Who(10000)) { const int32 K = S.Id == 4010 ? 7520 : 7410; if (Y->HasClip(K)) Y->Do(K, 0.15f); }
		if (!bAny && S.Id == 4014) if (ADsFighter* Y = Who(10000)) Y->Do(Y->HasClip(7416) ? 7416 : 7410, 0.15f);
	}
	{ const TArray<int32> Due = MoveTemp(BodyDue); BodyDue.Reset(); for (int32 Id : Due) if (const FBody* D = Bodies.Find(Id)) { UE_LOG(LogTemp, Display, TEXT("Ds: part %d used up: %s"), Id, *D->Fn); Call(D->Fn, { Id, D->Chr, 0 }); } }

	if (!bIn12 && MapName == TEXT("Boletaria") && Lua.Has(TEXT("Initialize_m02_01_00_00")) && P->GetActorLocation().Y > 5062)
	{
		FHitResult Hf; FCollisionQueryParams Qp; Qp.AddIgnoredActor(P); const FVector At = P->GetActorLocation();
		if (GetWorld()->LineTraceSingleByChannel(Hf, At, At - FVector(0, 0, 400), ECC_Visibility, Qp) && Hf.GetActor() && (Hf.GetActor()->ActorHasTag(TEXT("b12")) || (Hf.GetActor()->GetLevel() && Hf.GetActor()->GetLevel()->GetOutermost()->GetName().Contains(TEXT("Boletaria12"))))) { bIn12 = true; Starts.Add({ 4060, 1, 0, true }); UE_LOG(LogTemp, Display, TEXT("Ds: into 1-2 on %s"), *Hf.GetActor()->GetName()); }
	}
	if ((Gauge != 0) != bGauged) { bGauged = Gauge != 0; if (bGauged) DsOnline::BossArea(); }
	Film(Dt); if (!FilmId) Poll(Dt); Phalanx(Dt);

	for (auto It = Corpses.CreateIterator(); It; ++It)
	{
		const ADsFighter* V = Who(It->Value); if (!V || !V->bDead) continue; int32 Left = 0;
		for (TActorIterator<ADsPickup> Pk(GetWorld()); Pk; ++Pk) if (Pk->Tag.IsEmpty() && !Pk->Event && FVector::Dist2D(Pk->GetActorLocation(), V->GetActorLocation()) < 150) { Pk->Event = It->Key; ++Left; }
		UE_LOG(LogTemp, Display, TEXT("Ds: the body of %d leaves %d things; taking them calls event %d"), It->Value, Left, It->Key); It.RemoveCurrent();
	}
}

void ADsEvents::Film(float Dt)
{
	if (!FilmId) return; FilmT += Dt; if (Film_ ? !Film_->Over() : FilmT < FilmL) return;   if (Film_) Film_->Stop(); Film_ = nullptr; if (ADsPlayer* P = Cast<ADsPlayer>(Who(10000))) P->Soak = 1; const int32 Id = FilmEv; FilmId = 0; if (ADsPlayer* P = Cast<ADsPlayer>(Who(10000))) P->bHeld = false;
	const TArray<TSharedPtr<FReg>> L = Regs; for (const auto& R : L) if (!R->bGone && R->K == EOn::Call && R->Id == Id && R->Par == 100) Fire(R, 100);
}

void ADsEvents::Swap(float Dt, const FTransform& X)
{
	const int32 N = CorePts.Num();
	if (Beside.Num() != N)
	{
		Beside.Init(FIntVector4(-1, -1, -1, -1), N);
		for (int32 k = 0; k < N; ++k)
		{
			double Best[4] = { 230, 230, 230, 230 };
			for (int32 j = 0; j < N; ++j) if (j != k)
			{
				const double D = FVector::Dist(CorePts[j], CorePts[k]), Dz = CorePts[j].Z - CorePts[k].Z, Da = FRotator::NormalizeAxis(FMath::RadiansToDegrees(FMath::Atan2(CorePts[j].Y, CorePts[j].X) - FMath::Atan2(CorePts[k].Y, CorePts[k].X)));
				auto Take = [&](int32 Side, bool bFits) { if (bFits && D < Best[Side]) { Best[Side] = D; Beside[k][Side] = j; } };
				Take(0, Dz > 4 && FMath::Abs(Da) < 35); Take(1, Da > 4 && Da < 90 && FMath::Abs(Dz) < 35); Take(2, Da < -4 && Da > -90 && FMath::Abs(Dz) < 35); Take(3, Dz < -4 && FMath::Abs(Da) < 35);
			}
		}
	}
	for (auto& P : Jrs) { P.Value.Slide = FMath::Max(0.f, P.Value.Slide - Dt); P.Value.Rest = FMath::Max(0.f, P.Value.Rest - Dt); }
	if ((SwapRest -= Dt) > 0) return;
	const ADsEnemy* Core = Cast<ADsEnemy>(Who(800)); const ADsFighter* To = Core ? Core->Target.Get() : nullptr; if (!To) return;
	TArray<int32> Held; Held.Init(-1, N); for (const auto& P : Jrs) { const FJr& J = P.Value; const ADsFighter* E = Who(P.Key); if (E && !E->bDead) { if (J.Dmy >= 0 && J.State >= 2 && J.State <= 4) Held[J.Dmy] = P.Key; if (J.Reserve >= 0) Held[J.Reserve] = P.Key; } }
	auto Far = [&](int32 k) { return k >= 0 && Held[k] < 0 && !OverNeck(k) ? FVector::Dist(X.TransformPosition(CorePts[k]), To->GetActorLocation()) : 50000.0; };
	for (int32 k = 0; k < N; ++k)
	{
		FJr* J = Held[k] >= 0 ? Jrs.Find(Held[k]) : nullptr; ADsEnemy* E = J && J->Dmy == k && J->State == 4 && J->Slide <= 0 && J->Rest <= 0 ? Cast<ADsEnemy>(Who(Held[k])) : nullptr; if (!E || E->Busy()) continue;
		const double Own = FVector::Dist(E->GetActorLocation(), To->GetActorLocation()), L = Far(Beside[k][1]), R = Far(Beside[k][2]); int32 Go = -1, Side = 2;
		if (Own > L && L <= R) { Go = Beside[k][1]; Side = 1; } else if (Own > R) Go = Beside[k][2]; else for (const int32 q : { 3, 0 }) if (Beside[k][q] >= 0 && Held[Beside[k][q]] < 0 && !OverNeck(Beside[k][q])) { Go = Beside[k][q]; break; }
		if (Go < 0) continue;
		J->Dmy = Go; J->Slide = 2; J->Rest = 1; SwapRest = 0.1f; E->Do((CorePts[Go].Z > 1 ? 9110 : 9100) + Side, 0.15f); return;
	}
}

void ADsEvents::NeckGlow(float Dt)
{
	if (MapName != TEXT("Boletaria") || (GreenIn -= Dt) > 0) return; GreenIn = 0.5f; ADsFighter* Core = Who(800); const APlayerController* Pc = GetWorld()->GetFirstPlayerController(); const bool bNear = Core && !Core->bDead && !Core->IsHidden() && Pc && Pc->PlayerCameraManager && FVector::DistSquared(Pc->PlayerCameraManager->GetCameraLocation(), Core->GetActorLocation()) < FMath::Square(Green ? 6000.0 : 4500.0);
	static const FName Neck(TEXT("core_head")); if (bNear && !Green) Green = ADsField::Play(this, TEXT("phalanx_glow"), Core->GetMesh()->GetSocketLocation(Neck) + FVector(0, 0, 60), FRotator::ZeroRotator, Core->GetMesh(), Neck); else if (!bNear && Green) { ADsField::End(this, Green); Green = 0; }
}

void ADsEvents::Phalanx(float Dt)
{
	NeckGlow(Dt);
	if (!Jrs.Num()) return; ADsFighter* Core = Who(800); if (!Core) return; const FTransform X = Core->GetMesh()->GetComponentTransform();
	int32 On = 0; for (const auto& P : Jrs) if (P.Value.Dmy >= 0 && P.Value.State >= 2 && P.Value.State <= 4) ++On; const int32 Say = On * 31 / 17; if (ADsEnemy* C = Cast<ADsEnemy>(Core)) C->Asked.Add(1, Say); if (bJrsRun && !Core->bDead) Swap(Dt, X);

	for (auto& P : Jrs)
	{
		ADsEnemy* E = Cast<ADsEnemy>(Who(P.Key)); FJr& J = P.Value; if (!E) continue; E->Asked.Add(1, Say); E->Asked.Add(0, J.Dmy >= 0 && J.State >= 2 && J.State <= 4 ? 10 : 30); const bool bOn = !E->bDead && !Core->bDead && J.Dmy >= 0 && J.State >= 2 && J.State <= 4;
		E->bRides = bOn && CorePts[J.Dmy].Z > 1;
		if (bOn != E->bStuck)
		{
			E->bStuck = bOn; E->Asked.Add(0, bOn ? 10 : 30); E->GetCapsuleComponent()->IgnoreActorWhenMoving(Core, bOn); Core->GetCapsuleComponent()->IgnoreActorWhenMoving(E, bOn); E->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, bOn ? ECR_Ignore : ECR_Block); E->GetCharacterMovement()->SetMovementMode(bOn ? MOVE_None : MOVE_Falling);
			if (!bOn) { J.Fall = 0; E->SetActorRotation(FRotator(0, E->GetActorRotation().Yaw, 0)); if (!E->bDead) E->LaunchCharacter((E->GetActorLocation() - Core->GetActorLocation()).GetSafeNormal2D() * 260 + FVector(0, 0, 120), true, true); }
		}
		if (bOn)
		{

			const FVector At = X.TransformPosition(CorePts[J.Dmy]), Out = (At - Core->GetActorLocation()).GetSafeNormal2D(); const FQuat Turn = CoreTurn.IsValidIndex(J.Dmy) ? X.GetRotation() * CoreTurn[J.Dmy] : FRotator(0, Out.Rotation().Yaw, 0).Quaternion(); const FVector To = At + Turn.GetUpVector() * E->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(); const float How = J.Slide > 0 ? FMath::Min(1.f, Dt / J.Slide) : FMath::Min(1.f, Dt * (J.State == 2 ? 4 : 12));
			E->SetActorLocationAndRotation(FMath::Lerp(E->GetActorLocation(), To, How), FQuat::Slerp(E->GetActorQuat(), Turn, How).GetNormalized(), false);
		}
		else if (J.State == 5) J.Fall = E->GetCharacterMovement()->IsMovingOnGround() ? J.Fall + Dt : 0;
	}
}

bool ADsEvents::CallFn(const FString& F) { if (!Lua.Has(F)) return false; Lua.Call(F, { FDsVal::Make(FDsVal::Obj, 1) }); return true; }
