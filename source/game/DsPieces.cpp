#include "DsPieces.h"
#include "DsData.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace
{
	struct FPieceRow { FString Map; FVector P; FVector4 V; };
	const TMap<FName, TArray<FPieceRow>>& PieceRows()
	{
		static TMap<FName, TArray<FPieceRow>> T; static bool bRead = false; if (bRead) return T; bRead = true;
		TArray<FString> L, W; FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/inst.txt"))); int32 N = 0;
		for (const FString& S : L)
		{
			W.Reset(); S.ParseIntoArrayWS(W); if (W.Num() < 9 || W[0].StartsWith(TEXT("#"))) continue; auto D = [&W](int32 i) { return FCString::Atod(*W[i]); };
			T.FindOrAdd(FName(*W[1])).Add({ W[0], FVector(D(2), D(3), D(4)), FVector4(D(5) + 1, D(6) + 1, D(7) + 1, D(8) + 1) }); ++N;
		}
		UE_LOG(LogTemp, Display, TEXT("Ds: %d placed pieces have numbers of their own"), N); return T;
	}
	struct FViewRow { FString Map; FVector P; int32 Mask; };
	const TMap<FName, TArray<FViewRow>>& ViewRows()
	{
		static TMap<FName, TArray<FViewRow>> T; static bool bRead = false; if (bRead) return T; bRead = true;
		TArray<FString> L, W; FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/views.txt")));
		for (const FString& S : L) { W.Reset(); S.ParseIntoArrayWS(W); if (W.Num() < 6 || W[0].StartsWith(TEXT("#"))) continue; T.FindOrAdd(FName(*W[1])).Add({ W[0], FVector(FCString::Atod(*W[2]), FCString::Atod(*W[3]), FCString::Atod(*W[4])), FCString::Atoi(*W[5]) }); }
		return T;
	}
}

FName UDsPieces::Named(const UStaticMesh* M)
{
	if (!M) return NAME_None; static TMap<FName, FName> Seen; const FName Key = M->GetOutermost()->GetFName(); if (const FName* N = Seen.Find(Key)) return *N;
	TArray<FString> P; Key.ToString().ParseIntoArray(P, TEXT("/")); return Seen.Add(Key, P.Num() > 4 && (P[2] == TEXT("SM") || P[2] == TEXT("SM_fix") || P[2] == TEXT("COL")) ? FName(*P[3]) : M->GetFName());
}

void UDsPieces::OnWorldBeginPlay(UWorld& W)
{
	Super::OnWorldBeginPlay(W); int32 N = 0; for (ULevel* L : W.GetLevels()) { Views(L); Small(L); N += Scan(L); }
	UE_LOG(LogTemp, Display, TEXT("Ds: %d pieces of %s got their own dirt, moss, snow or char"), N, *Ds::MapName(&W));
	Added = FWorldDelegates::LevelAddedToWorld.AddWeakLambda(this, [this](ULevel* L, UWorld* In) { if (In != GetWorld()) return; Views(L); Small(L); const int32 K = Scan(L); if (K) UE_LOG(LogTemp, Display, TEXT("Ds: %d more pieces got their own dirt, moss, snow or char"), K); });
}

void UDsPieces::Deinitialize() { FWorldDelegates::LevelAddedToWorld.Remove(Added); Super::Deinitialize(); }

int32 UDsPieces::Scan(ULevel* L)
{
	const TMap<FName, TArray<FPieceRow>>& T = PieceRows(); if (!L || T.IsEmpty()) return 0; int32 N = 0; const FString World = Ds::MapName(GetWorld());
	for (AActor* A : L->Actors)
	{
		const AStaticMeshActor* S = Cast<AStaticMeshActor>(A); UStaticMeshComponent* C = S ? S->GetStaticMeshComponent() : nullptr; const UStaticMesh* M = C ? C->GetStaticMesh() : nullptr; if (!M) continue;
		const TArray<FPieceRow>* R = T.Find(Named(M)); if (!R) continue; const FVector P = C->GetComponentLocation();

		for (const FPieceRow& Q : *R) if (FVector::DistSquared(Q.P, P) < 4.0 && (Q.Map.StartsWith(World) || World.StartsWith(Q.Map))) { C->SetCustomPrimitiveDataVector4(0, Q.V); TArray<USceneComponent*> Kids; C->GetChildrenComponents(true, Kids); for (USceneComponent* K : Kids) if (UPrimitiveComponent* X = Cast<UPrimitiveComponent>(K)) Copy(C, X);   ++N; break; }
	}
	return N;
}

void UDsPieces::Small(ULevel* L)
{
	static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("AllPieces")); if (!L || bOff) return; int32 N = 0;
	for (AActor* A : L->Actors)
	{
		const AStaticMeshActor* S = Cast<AStaticMeshActor>(A); UStaticMeshComponent* C = S ? S->GetStaticMeshComponent() : nullptr; if (!C || !C->GetStaticMesh()) continue;
		const float R = C->Bounds.SphereRadius; if (R <= 0 || R > 1200 || C->LDMaxDrawDistance > 0) continue; C->SetCullDistance(R * 1800); ++N;
	}
	if (N) UE_LOG(LogTemp, Display, TEXT("Ds: %d pieces go out of sight when they get too small to see"), N);
}

void UDsPieces::Views(ULevel* L)
{
	const TMap<FName, TArray<FViewRow>>& T = ViewRows(); if (!L || T.IsEmpty()) return; int32 Hid = 0, Lit = 0, Off = 0; const FString World = Ds::MapName(GetWorld());
	for (AActor* A : L->Actors)
	{
		const AStaticMeshActor* S = Cast<AStaticMeshActor>(A); UStaticMeshComponent* C = S ? S->GetStaticMeshComponent() : nullptr; const UStaticMesh* M = C ? C->GetStaticMesh() : nullptr; if (!M) continue;
		const TArray<FViewRow>* R = T.Find(Named(M)); if (!R) continue; const FVector P = C->GetComponentLocation(); const FViewRow* Q = R->FindByPredicate([&](const FViewRow& X) { return FVector::DistSquared(X.P, P) < 4.0 && (X.Map.StartsWith(World) || World.StartsWith(X.Map)); }); if (!Q) continue;
		if (Q->Mask & 2) { if (C->CastShadow) { C->SetCastShadow(false); ++Off; } continue; }
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (!(Q->Mask & 4)) { C->SetCastShadow(false); C->SetVisibility(false); ++Hid; continue; }

		static UMaterialInterface* M2 = nullptr; if (!M2) { M2 = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ds/sky/M_shadow2.M_shadow2")); if (M2) M2->AddToRoot(); }
		static UMaterialInterface* M1 = nullptr; if (!M1) { M1 = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ds/sky/M_shadow1.M_shadow1")); if (M1) M1->AddToRoot(); }
		for (int32 k = 0; k < C->GetNumMaterials(); ++k) { const UMaterialInterface* Mi = C->GetMaterial(k); if (Mi && Mi->GetBlendMode() == BLEND_Masked) continue; if (UMaterialInterface* Mn = M1 && Mi && !Mi->IsTwoSided() ? M1 : M2) C->SetMaterial(k, Mn); } C->SetCastHiddenShadow(true); C->SetHiddenInGame(true); ++Lit;
	}
	if (Hid || Lit || Off) UE_LOG(LogTemp, Display, TEXT("Ds: %s: %d helpers never drawn, %d only throw shadow, %d far pieces throw none"), *L->GetOutermost()->GetName(), Hid, Lit, Off);
}

void UDsPieces::Copy(const UPrimitiveComponent* From, UPrimitiveComponent* To)
{
	if (!From || !To) return; const TArray<float>& D = From->GetCustomPrimitiveData().Data; for (int32 i = 0; i < FMath::Min(4, D.Num()); ++i) To->SetCustomPrimitiveDataFloat(i, D[i]);
}
