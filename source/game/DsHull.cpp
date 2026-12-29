#include "DsHull.h"
#include "DsCleanSolid.h"
#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "PhysicsEngine/BodySetup.h"
#include "UObject/UObjectIterator.h"

struct FDsHullPart { FString Bone; TArray<FVector3f> V; TArray<uint32> X; };
static TMap<FString, TArray<FDsHullPart>>& DsHulls()
{
	static TMap<FString, TArray<FDsHullPart>> All; static bool bRead = false; if (bRead) return All; bRead = true; TArray<FString> L; const FString File = FPaths::ProjectContentDir() / TEXT("Ds/Data/objcol.txt"); if (FParse::Param(FCommandLine::Get(), TEXT("OldBoxes")) || !FPaths::FileExists(File)) return All; FFileHelper::LoadFileToStringArray(L, *File); TArray<FDsHullPart>* Now = nullptr;
	for (const FString& S : L)
	{
		TArray<FString> W; S.ParseIntoArrayWS(W); if (W.Num() < 2) continue; if (W[0] == TEXT("N") || W[0] == TEXT("O")) { Now = &All.Add(W[1]); continue; } if (W[0] != TEXT("m") || !Now) continue;
		FDsHullPart& P = Now->AddDefaulted_GetRef(); P.Bone = W[1]; const int32 N = FCString::Atoi(*W[2]); for (int32 i = 0; i < N && 5 + i * 3 < W.Num(); ++i) P.V.Emplace(FCString::Atof(*W[3 + i * 3]), FCString::Atof(*W[4 + i * 3]), FCString::Atof(*W[5 + i * 3])); for (int32 i = 3 + N * 3; i < W.Num(); ++i) P.X.Add(uint32(FCString::Atoi(*W[i])));
	}
	UE_LOG(LogTemp, Display, TEXT("Ds: %d kinds of objects know their own shape"), All.Num()); return All;
}
int32 UDsHull::Known(const FString& Model) { const TArray<FDsHullPart>* P = DsHulls().Find(Model); return P ? P->Num() : -1; }

int32 UDsHull::Put(AActor* A, USkeletalMeshComponent* Skin, const FString& Model, TArray<TObjectPtr<UPrimitiveComponent>>& Out)
{
	const TArray<FDsHullPart>* L = DsHulls().Find(Model); if (!L) return -1; const USkeletalMesh* M = Skin ? Skin->GetSkeletalMeshAsset() : nullptr; int32 Lone = 0;
	for (const FDsHullPart& P : *L)
	{
		int32 B = INDEX_NONE; if (M) for (const FString& N : { P.Bone, TEXT("_") + P.Bone, Model + TEXT("_") + P.Bone, P.Bone.Replace(TEXT("_h"), TEXT("")) }) if (B == INDEX_NONE) B = M->GetRefSkeleton().FindBoneIndex(FName(*N)); if (B == INDEX_NONE && P.Bone != Model) ++Lone;
		const FTransform At = B == INDEX_NONE ? FTransform::Identity : FAnimationRuntime::GetComponentSpaceTransformRefPose(M->GetRefSkeleton(), B).Inverse(); UDsHull* C = NewObject<UDsHull>(A, NAME_None, RF_Transient); for (const FVector3f& V : P.V) C->Box += FVector(V);
		C->Shape = NewObject<UBodySetup>(C, NAME_None, RF_Transient); C->Shape->bDoubleSidedGeometry = true; DsCleanSolid::Give(C->Shape, DsCleanSolid::Build(P.V, P.X, TArray<uint16>())); C->SetMobility(EComponentMobility::Movable);
		if (Skin) C->SetupAttachment(Skin, B == INDEX_NONE ? NAME_None : M->GetRefSkeleton().GetBoneName(B)); else C->SetupAttachment(A->GetRootComponent()); C->SetRelativeTransform(At); C->SetGenerateOverlapEvents(false); C->SetCollisionProfileName(TEXT("BlockAll")); C->RegisterComponent(); Out.Add(C);
	}
	if (Lone) UE_LOG(LogTemp, Display, TEXT("Ds: %s: %d bodies without a bone of their name"), *Model, Lone); return L->Num();
}

void UDsHull::Check(UWorld* W)
{
	int32 N = 0, Off = 0, Ok = 0; for (TObjectIterator<UDsHull> I; I; ++I)
	{
		UDsHull* C = *I; if (C->GetWorld() != W || !C->IsRegistered()) continue; if (C->GetCollisionEnabled() == ECollisionEnabled::NoCollision || (C->GetOwner() && !C->GetOwner()->GetActorEnableCollision())) { ++Off; continue; }
		++N; const FTransform T = C->GetComponentTransform(); const FVector O = C->Box.GetCenter(), H = C->Box.GetExtent(); bool bHit = false;
		for (int32 a = 0; a < 3 && !bHit; ++a) for (int32 k = 0; k < 9 && !bHit; ++k) { FVector A = O; A[(a + 1) % 3] += H[(a + 1) % 3] * 0.6 * (k % 3 - 1); A[(a + 2) % 3] += H[(a + 2) % 3] * 0.6 * (k / 3 - 1); FVector B = A; A[a] -= H[a] + 60; B[a] += H[a] + 60; FHitResult R; bHit = C->SweepComponent(R, T.TransformPosition(A), T.TransformPosition(B), FQuat::Identity, FCollisionShape::MakeSphere(20)); }
		Ok += bHit; if (!bHit) UE_LOG(LogTemp, Warning, TEXT("Ds: HULL nothing stopped at %s of %s"), *C->GetName(), *GetNameSafe(C->GetOwner()));
	}
	UE_LOG(LogTemp, Display, TEXT("Ds: HULLS %d stand, %d of them stop a probe, %d switched off"), N, Ok, Off);
}
