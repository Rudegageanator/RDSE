#include "DsCleanLevel.h"
#include "DsCleanLib.h"
#include "DsCleanSolid.h"
#include "Async/ParallelFor.h"
#include "DsData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/DecalComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/LevelStreaming.h"
#include "Streaming/LevelStreamingDelegates.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/PackageName.h"
#include "DsCut.h"
#include "Misc/Paths.h"
#include "PhysicsEngine/BodySetup.h"
#include "Serialization/MemoryReader.h"
#include "StaticMeshResources.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	TArray<TStrongObjectPtr<UObject>> GKeep; TWeakObjectPtr<UWorld> GWorldOf; TMap<FString, TArray<FString>> GRows; int32 GOld = 0, GNone = 0; TSet<TObjectKey<AActor>> GMade;

	FString DslWord(FArchive& R) { uint16 N = 0; R << N; TArray<ANSICHAR> B; B.SetNumZeroed(N + 1); R.Serialize(B.GetData(), N); return FString(UTF8_TO_TCHAR(B.GetData())); }
	uint32 DslNum(FArchive& R) { uint32 N = 0; R << N; return N; }

	struct FDslShape { FString Path; TArray<FVector3f> P; TArray<uint32> X; TUniquePtr<FStaticMeshRenderData> D; DsCleanSolid::FMade M; };

	void DslShapes(TArray<FDslShape>& L)
	{
		if (!FParse::Param(FCommandLine::Get(), TEXT("NoCut"))) for (FDslShape& S : L) if (S.Path.Contains(TEXT("/COLS/"))) DsCut::Apply(S.Path, S.P, S.X);
		L.RemoveAll([](const FDslShape& S) { UStaticMesh* Old = FindObject<UStaticMesh>(nullptr, *S.Path); if (Old) GKeep.Emplace(Old); return Old || !S.X.Num(); });
		ParallelFor(L.Num(), [&L](int32 i)
		{
			FDslShape& S = L[i]; S.M = DsCleanSolid::Build(S.P, S.X, TArray<uint16>()); S.D = MakeUnique<FStaticMeshRenderData>(); S.D->AllocateLODResources(1); FStaticMeshLODResources& O = S.D->LODResources[0];

			const FBox3f Bx(S.P); const TArray<FVector3f> Q = { Bx.Min, Bx.Min, Bx.Min }; const TArray<uint32> Qx = { 0, 1, 2 }; const uint32 V = 3;
			FStaticMeshSection& C = O.Sections.AddDefaulted_GetRef(); C.MaterialIndex = 0; C.FirstIndex = 0; C.NumTriangles = 1; C.MinVertexIndex = 0; C.MaxVertexIndex = V - 1; C.bEnableCollision = true; C.bCastShadow = C.bVisibleInRayTracing = false;
			O.VertexBuffers.PositionVertexBuffer.Init(Q, true); FStaticMeshVertexBuffer& B = O.VertexBuffers.StaticMeshVertexBuffer; B.Init(V, 1, true); for (uint32 v = 0; v < V; ++v) { B.SetVertexTangents(v, FVector3f(1, 0, 0), FVector3f(0, 1, 0), FVector3f(0, 0, 1)); B.SetVertexUV(v, 0, FVector2f::ZeroVector); }
			O.IndexBuffer.TrySetAllowCPUAccess(true); O.IndexBuffer.SetIndices(Qx, EIndexBufferStride::AutoDetect); O.bHasDepthOnlyIndices = O.bHasReversedIndices = O.bHasReversedDepthOnlyIndices = O.bHasColorVertexData = false; O.bBuffersInlined = true;
			S.D->ScreenSize[0].Default = 1; S.D->Bounds = FBoxSphereBounds(FBox(Bx)); S.P.Empty(); S.X.Empty(); S.D->NumInlinedLODs = 1; S.D->CurrentFirstLODIdx = 0;
		}, EParallelForFlags::Unbalanced);
		for (FDslShape& S : L)
		{
			FString Pk, Nm; if (!S.Path.Split(TEXT("."), &Pk, &Nm) || FindObject<UStaticMesh>(nullptr, *S.Path)) continue; UStaticMesh* M = NewObject<UStaticMesh>(CreatePackage(*Pk), *Nm, RF_Public | RF_Transient); GKeep.Emplace(M);
			TArray<FStaticMaterial> Ms; Ms.Add_GetRef(FStaticMaterial(nullptr, TEXT("collision"))).UVChannelData = FMeshUVChannelInfo(100.f); M->bAllowCPUAccess = true; M->NeverStream = true; M->bGenerateMeshDistanceField = false; M->bSupportRayTracing = false; M->SetStaticMaterials(Ms); M->SetRenderData(MoveTemp(S.D)); M->InitResources(); M->CalculateExtendedBounds();
			M->CreateBodySetup(); if (UBodySetup* B = M->GetBodySetup()) { B->bDoubleSidedGeometry = true; DsCleanSolid::Give(B, MoveTemp(S.M)); }
		}
	}

	UStaticMesh* DslMesh(const FString& Path)
	{
		static TMap<FString, TWeakObjectPtr<UStaticMesh>> Seen; if (const auto* K = Seen.Find(Path)) if (UStaticMesh* M = K->Get()) return M;
		UStaticMesh* M = FindObject<UStaticMesh>(nullptr, *Path); if (!M) M = DsCleanLib::Find(Path);
		if (!M && Path.Contains(TEXT("/SM/deadsoldier_"))) { const FString Pose = Path.Contains(TEXT("/SM/deadsoldier_b")) ? TEXT("SM_deadsoldier_0002") : TEXT("SM_deadsoldier_0001"); M = DsCleanLib::Thing(TEXT("/Game/Ds/corpse/") + Pose + TEXT(".") + Pose); }
	 static const bool bOnly = FParse::Param(FCommandLine::Get(), TEXT("CleanOnly"));
		if (!M && !bOnly)
		{

			TArray<FString> P; Path.ParseIntoArray(P, TEXT("/")); IAssetRegistry& Ar = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get(); TArray<FAssetData> L; if (P.Num() < 4) return nullptr; const FString W = P[1], N = P[3];
			static TArray<FAssetData> Water; static bool bWater = false; if (!bWater) { bWater = true; Ar.ScanPathsSynchronous({ TEXT("/Game/Ds/water") }); Ar.GetAssetsByPath(TEXT("/Game/Ds/water"), Water, true); }
			for (const FAssetData& A : Water) if (A.AssetClassPath == UStaticMesh::StaticClass()->GetClassPathName() && (A.AssetName.ToString() == N || N.StartsWith(A.AssetName.ToString() + TEXT("_")))) { M = Cast<UStaticMesh>(A.GetAsset()); if (M) break; }
			for (const FString& Dir : { TEXT("/Game/") + W + TEXT("/SM_fix/") + N, TEXT("/Game/") + W + TEXT("/SM/") + N, TEXT("/Game/Tutorial/SM/") + N, TEXT("/Game/") + W + TEXT("/Look/dome/") + N })
			{
				if (M) break; L.Reset(); Ar.ScanPathsSynchronous({ Dir }); Ar.GetAssetsByPath(FName(*Dir), L, true); for (const FAssetData& A : L) if (A.AssetClassPath == UStaticMesh::StaticClass()->GetClassPathName()) { M = Cast<UStaticMesh>(A.GetAsset()); if (M) break; }
			}
			if (M) ++GOld;
		}
		if (!M) { ++GNone; UE_LOG(LogTemp, Display, TEXT("Ds: CLEANLEVEL no shape %s"), *Path); } Seen.Add(Path, M); return M;
	}

	void DslSet(UObject* O, const FString& Key, FString V)
	{
		if (!O) return;
		for (int32 At = 0; (At = V.Find(TEXT("/clean."), ESearchCase::CaseSensitive, ESearchDir::FromStart, At)) >= 0;)
		{
			int32 a = At, b = At + 7; while (a > 0 && V[a - 1] != ',' && V[a - 1] != '(' && V[a - 1] != '"') --a; while (b < V.Len() && V[b] != ',' && V[b] != ')' && V[b] != '"') ++b;
			const UStaticMesh* M = DslMesh(V.Mid(a, b - a)); const FString N = M ? M->GetPathName() : FString(TEXT("None")); V = V.Left(a) + N + V.Mid(b); At = a + N.Len();
		}
		FProperty* P = O->GetClass()->FindPropertyByName(*Key); if (!P || !P->ImportText_Direct(*V, P->ContainerPtrToValuePtr<void>(O), O, PPF_None)) UE_LOG(LogTemp, Warning, TEXT("Ds: CLEANLEVEL %s takes no %s=%s"), *O->GetClass()->GetName(), *Key, *V.Left(80));
	}

	struct FDslActor { uint32 W[6]; double N[9]; };

	bool DslFill(UWorld* W, ULevel* Lv, const FString& File)
	{
		const double T0 = FPlatformTime::Seconds(); TArray<uint8> Raw; if (!FFileHelper::LoadFileToArray(Raw, *File)) return false; FMemoryReader R(Raw); char Mg[4] = {}; R.Serialize(Mg, 4); if (FMemory::Memcmp(Mg, "DSL1", 4)) return false;
		TArray<TStrongObjectPtr<UObject>> Before; if (GWorldOf.Get() != W) { Before = MoveTemp(GKeep); GKeep.Reset(); GRows.Reset(); GMade.Reset(); GWorldOf = W; } GOld = GNone = 0;
		const uint32 Ns = DslNum(R); { TArray<FDslShape> L; L.SetNum(Ns); for (FDslShape& S : L) { S.Path = DslWord(R); const uint32 V = DslNum(R), I = DslNum(R); S.P.SetNumUninitialized(V); S.X.SetNumUninitialized(I); R.Serialize(S.P.GetData(), int64(V) * 12); R.Serialize(S.X.GetData(), int64(I) * 4); } DslShapes(L); }
		const double T1 = FPlatformTime::Seconds(); const uint32 Nc = DslNum(R); for (uint32 i = 0; i < Nc; ++i) { const FString K = DslWord(R); TArray<FString> L; DslWord(R).ParseIntoArray(L, TEXT(" ")); GRows.Add(K, L); }
		TArray<FString> Ws; Ws.SetNum(DslNum(R)); for (FString& S : Ws) S = DslWord(R); { TArray<FString> Q; for (const FString& S : Ws) if (S.StartsWith(TEXT("/Game/")) && S.Contains(TEXT("/SM/")) && S.Contains(TEXT("/clean.")) && !S.Contains(TEXT("\n"))) Q.Add(S); DsCleanLib::Ready(Q); } const uint32 Na = DslNum(R); TMap<FString, int32> Did; TMap<uint32, TArray<TPair<FString, FString>>> Props; int32 NoMat = 0; TMap<uint32, UClass*> Cls;
		for (uint32 i = 0; i < Na; ++i)
		{
			FDslActor A; R.Serialize(&A, sizeof(uint32) * 6); R.Serialize(A.N, sizeof(A.N)); const FString& Kind = Ws[A.W[0]]; const bool bCol = Kind == TEXT("tut_col"), bPiece = bCol || Kind == TEXT("StaticMeshActor");
			UClass*& C = Cls.FindOrAdd(A.W[0]); if (!C) { C = bPiece ? AStaticMeshActor::StaticClass() : FindFirstObject<UClass>(*Kind, EFindFirstObjectOptions::NativeFirst); if (!C) { UE_LOG(LogTemp, Warning, TEXT("Ds: CLEANLEVEL no class %s"), *Kind); continue; } }
			UStaticMesh* M = nullptr; UMaterialInterface* Mi = nullptr; if (bPiece) { M = DslMesh(Ws[A.W[4]]); if (!M) continue; }
			else if (A.W[4]) { const FString& P = Ws[A.W[4]]; const FString Full = P + TEXT(".") + FPaths::GetBaseFilename(P); Mi = DsCleanLib::Surface(Full); if (!Mi) Mi = LoadObject<UMaterialInterface>(nullptr, *Full, nullptr, LOAD_NoWarn | LOAD_Quiet); if (!Mi) { ++NoMat; continue; } }
			TArray<TPair<FString, FString>>* Pr = Props.Find(A.W[5]); if (!Pr) { Pr = &Props.Add(A.W[5]); TArray<FString> L; Ws[A.W[5]].ParseIntoArrayLines(L); for (const FString& S : L) { FString K, V; if (S.Split(TEXT("="), &K, &V)) Pr->Emplace(K, V); } }
			FActorSpawnParameters Sp; Sp.OverrideLevel = Lv; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; Sp.ObjectFlags |= RF_Transient;
			Sp.CustomPreSpawnInitalization = [&](AActor* Ac)
			{

				USceneComponent* Ro = Ac->GetRootComponent(); if (Ro) { Ro->SetRelativeRotation_Direct(FRotator::ZeroRotator); Ro->SetRelativeLocation_Direct(FVector::ZeroVector); } TArray<FString> Tg; Ws[A.W[3]].ParseIntoArray(Tg, TEXT(" ")); for (const FString& T : Tg) Ac->Tags.Add(*T);
				if (UStaticMeshComponent* S = bPiece ? Cast<UStaticMeshComponent>(Ro) : nullptr)
				{
					S->SetStaticMesh(M); if (!bCol) DsCleanLib::Dress(S, Ws[A.W[4]]);
					if (bCol) { Ac->SetHidden(true); S->SetCastShadow(false); S->bAffectDistanceFieldLighting = false; S->bAffectDynamicIndirectLighting = false; S->SetVisibleFlag(false); }
				}
				if (UDecalComponent* D = Cast<UDecalComponent>(Ro)) D->SetDecalMaterial(Mi);
				for (const auto& P : *Pr) if (P.Key == TEXT("CollisionEnabled")) { if (UPrimitiveComponent* Q = Cast<UPrimitiveComponent>(Ro)) Q->SetCollisionEnabled(ECollisionEnabled::NoCollision); } else if (P.Key.StartsWith(TEXT("@"))) DslSet(Ac, P.Key.Mid(1), P.Value); else DslSet(Ro, P.Key, P.Value);
			};
			const FTransform X(FRotator(A.N[3], A.N[4], A.N[5]), FVector(A.N[0], A.N[1], A.N[2]), FVector(A.N[6], A.N[7], A.N[8]));
			if (AActor* Ac = W->SpawnActor(C, &X, Sp)) {
				GMade.Add(Ac);
#if WITH_EDITOR
				Ac->SetActorLabel(Ws[A.W[1]], false);
#endif
				++Did.FindOrAdd(Kind);
			}
		}
		FString T; for (const auto& D : Did) T += FString::Printf(TEXT(" %s %d"), *D.Key, D.Value);
		UE_LOG(LogTemp, Display, TEXT("Ds: CLEANLEVEL %s:%s | %d collision shapes in %.2f s, %d filter rows | %d kinds of pieces still today's imported ones, %d missing, %d marks without their surface | all in %.2f s"), *FPaths::GetBaseFilename(File), *T, Ns, T1 - T0, GRows.Num(), GOld, GNone, NoMat, FPlatformTime::Seconds() - T0);
		return true;
	}

	void DslLevel(UWorld* W, ULevel* L, bool bWhole)
	{
		if (!W || !L || !W->IsGameWorld()) return; for (const AActor* A : L->Actors) if (A && A->IsA<AStaticMeshActor>()) return;
		TArray<FString> S; L->GetOutermost()->GetName().ParseIntoArray(S, TEXT("/")); if (S.Num() < 3) return; const FString Name = bWhole ? Ds::MapName(W) : S[1] + (S[2].Contains(TEXT("_Vista")) ? TEXT("_Vista") : TEXT(""));
		const FString F = DsCleanLib::Folder() / Name + TEXT(".dsl"); if (!FPaths::FileExists(F)) { if (S[1] == TEXT("Clean")) UE_LOG(LogTemp, Warning, TEXT("Ds: CLEANLEVEL no %s"), *F); return; }
		if (bWhole) DsCleanLib::World(Name); if (!DslFill(W, L, F)) UE_LOG(LogTemp, Warning, TEXT("Ds: CLEANLEVEL cannot read %s"), *F);
	}
	struct FDsCleanLevelStart
	{
		FDelegateHandle On;

		void Last() { FWorldDelegates::LevelAddedToWorld.Remove(On); On = FWorldDelegates::LevelAddedToWorld.AddLambda([](ULevel* L, UWorld* W) { DslLevel(W, L, false); }); }
		FDsCleanLevelStart()
		{
			FLevelStreamingDelegates::OnLevelStreamingStateChanged.AddLambda([this](UWorld* W, const ULevelStreaming*, ULevel*, ELevelStreamingState, ELevelStreamingState Now) { if (Now == ELevelStreamingState::MakingVisible && W && W->IsGameWorld()) Last(); });
			FWorldDelegates::OnWorldInitializedActors.AddLambda([this](const FActorsInitializedParams& Q)
			{
				Last();
				if (Q.World) DslLevel(Q.World, Q.World->PersistentLevel, true);
			});
		}
	} GCleanLevelStart;
}

bool DsCleanLevel::Of(const AActor* A) { return GMade.Contains(A); }
void DsCleanLevel::Cut(const UWorld* W, TMap<FString, TArray<FString>>& Rows)
{
	if (!W || GWorldOf.Get() != W) return; const FString Of = Ds::MapName(W) + TEXT("/"); for (auto It = Rows.CreateIterator(); It; ++It) if (It.Key().StartsWith(Of)) It.RemoveCurrent(); Rows.Append(GRows);
}
