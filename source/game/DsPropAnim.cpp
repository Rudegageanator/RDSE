#include "DsPropAnim.h"
#include "DsCleanLib.h"
#include "DsCleanBody.h"
#include "DsData.h"
#include "DsMeshCloth.h"
#include "DsPieces.h"
#include "DsSway.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/Level.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	struct FPropAt { FVector P; FString Key, Clip; };
	struct FPropTable { bool bRead = false; TMap<FString, TArray<FPropAt>> ByMesh; TMap<FString, FString> MeshPath; TMap<FString, TMap<FString, FString>> ClipPath; };
	FPropTable GProps;

	const FPropTable& Props()
	{
		if (GProps.bRead) return GProps; GProps.bRead = true; FString Text; TSharedPtr<FJsonObject> J;
		if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/prop_anim.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) || !J) { UE_LOG(LogTemp, Warning, TEXT("PROPANIM prop_anim.json missing or broken")); return GProps; }
		for (const auto& P : J->GetObjectField(TEXT("props"))->Values)
		{
			const TSharedPtr<FJsonObject> O = P.Value->AsObject(); GProps.MeshPath.Add(P.Key, O->GetStringField(TEXT("mesh")));
			TMap<FString, FString>& C = GProps.ClipPath.Add(P.Key); for (const auto& Q : O->GetObjectField(TEXT("clips"))->Values) C.Add(Q.Key, Q.Value->AsObject()->GetStringField(TEXT("path")));
		}
		for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("inst")))
		{
			const TArray<TSharedPtr<FJsonValue>>& A = V->AsArray(); if (A.Num() < 6) continue;
			GProps.ByMesh.FindOrAdd(A[3]->AsString()).Add({ FVector(A[0]->AsNumber(), A[1]->AsNumber(), A[2]->AsNumber()), A[4]->AsString(), A[5]->AsString() });
		}
		UE_LOG(LogTemp, Display, TEXT("PROPANIM table: %d props, %d static pieces named"), GProps.MeshPath.Num(), GProps.ByMesh.Num()); return GProps;
	}

	const double Near = 2.0;
}

void UDsPropAnim::OnWorldBeginPlay(UWorld& W)
{
	Super::OnWorldBeginPlay(W);
	for (ULevel* L : W.GetLevels()) Scan(L);
	Added = FWorldDelegates::LevelAddedToWorld.AddWeakLambda(this, [this](ULevel* L, UWorld* In) { if (In == GetWorld()) Scan(L); });
}

void UDsPropAnim::Deinitialize()
{
	FWorldDelegates::LevelAddedToWorld.Remove(Added); Done.Reset(); Super::Deinitialize();
}

void UDsPropAnim::Scan(ULevel* L)
{
	const FPropTable& T = Props(); if (!L || T.ByMesh.IsEmpty()) return; int32 Made = 0, Missing = 0, Bare = 0;
	for (AActor* A : L->Actors)
	{
		if (!A) continue; TArray<UStaticMeshComponent*> Cs; A->GetComponents(Cs);
		for (UStaticMeshComponent* S : Cs)
		{
			UStaticMesh* M = S ? S->GetStaticMesh() : nullptr; const TArray<FPropAt>* At = M ? T.ByMesh.Find(UDsPieces::Named(M).ToString()) : nullptr; if (!At || Done.Contains(S)) continue;
			const FVector P = S->GetComponentLocation(); const FPropAt* Hit = nullptr; for (const FPropAt& X : *At) if (FVector::Dist(X.P, P) <= Near) { Hit = &X; break; } if (!Hit) continue;
			const FString* MP = T.MeshPath.Find(Hit->Key); const TMap<FString, FString>* CP = T.ClipPath.Find(Hit->Key); const FString* AP = CP ? CP->Find(Hit->Clip) : nullptr;
			USkeletalMesh* SK = MP ? DsCleanBody::Load<USkeletalMesh>(**MP) : nullptr; UAnimSequence* Seq = AP ? DsCleanBody::Load<UAnimSequence>(**AP) : nullptr;
			if (!SK || !Seq) { ++Missing; continue; }
			USkeletalMeshComponent* K = NewObject<USkeletalMeshComponent>(A, NAME_None, RF_Transient); K->SetSkeletalMesh(SK); K->SetupAttachment(S); K->SetRelativeTransform(FTransform::Identity);
			K->SetCollisionEnabled(ECollisionEnabled::NoCollision); K->SetCastShadow(S->CastShadow); K->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;

			const TArray<FSkeletalMaterial>& Sm = SK->GetMaterials();
			for (int32 i = 0; i < Sm.Num(); ++i) { const int32 j = S->GetMaterialIndex(Sm[i].MaterialSlotName); UMaterialInterface* X = j != INDEX_NONE ? S->GetMaterial(j) : UDsFiles::Get(A)->LevelSurface(Sm[i].MaterialSlotName.ToString()); if (X) K->SetMaterial(i, X); else ++Bare; }
			K->RegisterComponent(); DsCleanLib::Stored(K); UDsPieces::Copy(S, K); if (!UDsSwayAnim::Put(K, Hit->Key, P, Seq)) K->PlayAnimation(Seq, true);

			UDsMeshCloth::Watch(K);
			S->SetVisibility(false, false); S->SetCastShadow(false); Done.Add(S); ++Made;
		}
	}
	if (Made || Missing) UE_LOG(LogTemp, Display, TEXT("PROPANIM level %s: %d props moving, %d without imported assets (run tools/propanim_ue.sh), %d slots without a surface, %d in all"), *L->GetOuter()->GetName(), Made, Missing, Bare, Done.Num());
}
