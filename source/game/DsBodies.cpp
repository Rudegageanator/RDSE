#include "DsWorld.h"
#include "DsAgain.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

typedef TSharedPtr<FJsonObject> FBo;
static FBo Bodies()
{
	static FBo O; if (O) return O; FString T; if (FFileHelper::LoadFileToString(T, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/bodies.json")))) FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(T), O);
	if (!O) { UE_LOG(LogTemp, Warning, TEXT("Ds: bodies.json is missing")); O = MakeShared<FJsonObject>(); } return O;
}
static FVector V3(const FBo& O, const TCHAR* K) { FVector R = FVector::ZeroVector; const TArray<TSharedPtr<FJsonValue>>* A = nullptr; if (O->TryGetArrayField(FStringView(K), A)) for (int32 i = 0; i < 3 && i < A->Num(); ++i) R[i] = (*A)[i]->AsNumber(); return R; }

int32 ADsWorld::Rarity(int32 Lot) { const FBo* R = nullptr; int32 N = 0; return Bodies()->TryGetObjectField(TEXT("rar"), R) && (*R)->TryGetNumberField(FString::FromInt(Lot), N) ? N : 0; }

static TMap<int32, TWeakObjectPtr<AActor>> GLaid;
void DsShowBody(UWorld* W, int32 Ent, bool bShow) { if (const TWeakObjectPtr<AActor>* A = GLaid.Find(Ent)) if (AActor* X = A->Get(); X && X->GetWorld() == W) X->SetActorHiddenInGame(!bShow); }

static AActor* Lay(UWorld* W, const FString& Mesh, const FVector& At, const FQuat& Q, const FVector& S)
{
	UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *Mesh); if (!M) { UE_LOG(LogTemp, Warning, TEXT("Ds: no body %s"), *Mesh); return nullptr; }
	AStaticMeshActor* A = W->SpawnActor<AStaticMeshActor>(At, Q.Rotator()); if (!A) return nullptr; UStaticMeshComponent* C = A->GetStaticMeshComponent(); C->SetMobility(EComponentMobility::Movable); C->SetStaticMesh(M); C->SetReceivesDecals(false); A->SetActorScale3D(S);
	C->SetCollisionEnabled(Mesh.Contains(TEXT("horse")) ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision); return A;
}

bool ADsWorld::SpawnBodies()
{
	const FBo* Ms = nullptr; const FBo* M = nullptr; if (!Bodies()->TryGetObjectField(TEXT("maps"), Ms) || !(*Ms)->TryGetObjectField(Ds::MapName(GetWorld()), M)) return true;

	TArray<TPair<FString, FVector>> Hide; const TArray<TSharedPtr<FJsonValue>>* A = nullptr; if ((*M)->TryGetArrayField(TEXT("hide"), A)) for (const auto& V : *A) { const FBo O = V->AsObject(); Hide.Add({ O->GetStringField(TEXT("mesh")), V3(O, TEXT("pos")) }); }
	int32 Gone = 0; if (DsAgain::First(GetWorld()))   for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It) if (const UStaticMesh* S = It->GetStaticMeshComponent()->GetStaticMesh()) for (const auto& H : Hide) if (S->GetName().StartsWith(H.Key) && FVector::Dist2D(It->GetActorLocation(), H.Value) < 15) { It->Destroy(); ++Gone; break; }
	if ((*M)->TryGetArrayField(TEXT("place"), A)) for (; OutAt < A->Num(); ++OutAt) { if (OutFull()) return false; const FBo O = (*A)[OutAt]->AsObject(); Lay(GetWorld(), O->GetStringField(TEXT("mesh")), V3(O, TEXT("pos")), FMatrix(V3(O, TEXT("ax")), V3(O, TEXT("ay")), V3(O, TEXT("az")), FVector::ZeroVector).ToQuat(), V3(O, TEXT("s"))); }
	UE_LOG(LogTemp, Display, TEXT("Ds: %d bodies laid down, %d standing ones taken away (of %d)"), OutAt, Gone, Hide.Num()); return true;
}

static void Hung(const UWorld* W, const FBo& M, const FVector& Top, FVector& Use, FVector& Orb)
{
	const TArray<TSharedPtr<FJsonValue>>* A = nullptr; if (!M->TryGetArrayField(TEXT("place"), A)) return;
	for (const auto& V : *A)
	{
		const FBo O = V->AsObject(); const FString N = O->GetStringField(TEXT("mesh")); if (!N.EndsWith(TEXT("deadprisoner_0031"))) continue;
		const FVector P = V3(O, TEXT("pos")); if (FVector::Dist2D(P, Top) > 30 || P.Z > Top.Z - 300 || P.Z < Top.Z - 1500) continue;
		const UStaticMesh* S = LoadObject<UStaticMesh>(nullptr, *N); if (!S) return;
		const FBox B = S->GetBoundingBox().TransformBy(FTransform(FMatrix(V3(O, TEXT("ax")), V3(O, TEXT("ay")), V3(O, TEXT("az")), FVector::ZeroVector).ToQuat(), P, V3(O, TEXT("s"))));
		const FVector C = B.GetCenter(); FHitResult H; const FVector Low(C.X, C.Y, B.Min.Z + 40); const bool bFloor = W->LineTraceSingleByChannel(H, Low, Low - FVector(0, 0, 500), ECC_Pawn);
		Use = bFloor ? H.ImpactPoint + FVector(0, 0, 5) : FVector(C.X, C.Y, B.Min.Z); Orb = FVector(C.X, C.Y, B.Min.Z + FMath::Min(90.0, B.GetSize().Z * 0.5));
		UE_LOG(LogTemp, Display, TEXT("Ds: item of a hanging body: body %.0f..%.0f, floor %s %.0f"), B.Min.Z, B.Max.Z, bFloor ? *GetNameSafe(H.GetActor()) : TEXT("none"), Use.Z); return;
	}
}

bool ADsWorld::SpawnTreasure()
{
	const FString Map = Ds::MapName(GetWorld()); const FDsMapData* M = Ds::Maps.Find(Map); if (!M) return true; TMap<int32, FBo> By; const FBo* Ms = nullptr; const FBo* Q = nullptr; const TArray<TSharedPtr<FJsonValue>>* A = nullptr;
	if (Bodies()->TryGetObjectField(TEXT("maps"), Ms) && (*Ms)->TryGetObjectField(Map, Q) && (*Q)->TryGetArrayField(TEXT("treasure"), A)) for (const auto& V : *A) By.Add((int32)V->AsObject()->GetNumberField(TEXT("ent")), V->AsObject());
	for (; OutAt < M->Treasure.Num(); ++OutAt)
	{
		if (OutFull()) return false; const FDsPlace& P = M->Treasure[OutAt]; FVector At = P.Pos, Use = P.Pos + FVector(0, 0, 5), Orb = P.Pos + FVector(0, 0, 40); int32 R = 1;
		if (const FBo* B = By.Find(P.Ent))
		{
			At = V3(*B, TEXT("pos")); Use = At + V3(*B, TEXT("use")); Orb = At + V3(*B, TEXT("glow")); (*B)->TryGetNumberField(TEXT("rar"), R); const FVector T = V3(*B, TEXT("rot")); const FString Mesh = (*B)->GetStringField(TEXT("mesh"));
			if (!Mesh.IsEmpty()) GLaid.Add(P.Ent, Lay(GetWorld(), Mesh, At, FRotator(T.X, T.Y, T.Z).Quaternion(), FVector::OneVector));
			else Hung(GetWorld(), *Q, At, Use, Orb);
		}
		const FString Key = Map + TEXT("_") + FString::FromInt(P.Ent); if (Ds::Save.Taken.Contains(Key)) continue; ADsPickup* PU = nullptr;
		for (int32 Lot : P.Lots)
		{
			const FDsLot L = Ds::Roll(Lot); if (L.Cat == DsNone || L.Id == 0) continue;
			if (PU) { PU->More.Add(L); continue; }
			FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; PU = GetWorld()->SpawnActor<ADsPickup>(Orb, FRotator::ZeroRotator, Sp); if (!PU) break;
			PU->Cat = L.Cat; PU->ItemId = L.Id; PU->Num = L.Num; PU->Tag = Key; PU->Use = Use; PU->Rar = R;
		}
	}
	return true;
}
