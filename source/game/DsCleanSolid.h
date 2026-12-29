#pragma once

#include "CoreMinimal.h"
#include "Chaos/TriangleMeshImplicitObject.h"
#include "Interface_CollisionDataProviderCore.h"
#include "PhysicsEngine/BodySetup.h"

namespace Chaos { namespace Cooking { ENGINE_API Chaos::FTriangleMeshImplicitObjectPtr BuildSingleTrimesh(const FTriMeshCollisionData& Desc, TArray<int32>& OutFaceRemap, TArray<int32>& OutVertexRemap); } }

namespace DsCleanSolid
{
	struct FMade { Chaos::FTriangleMeshImplicitObjectPtr Tri; TArray<int32> Faces; };

	inline FMade Build(TConstArrayView<FVector3f> P, TConstArrayView<uint32> X, TArray<uint16>&& Mat)
	{
		FMade M; FTriMeshCollisionData D; D.Vertices = TArray<FVector3f>(P); D.Indices.Reserve(X.Num() / 3); const uint32 N = (uint32)P.Num(); TArray<uint16> Of; Of.Reserve(X.Num() / 3); TArray<int32> Was; Was.Reserve(X.Num() / 3);
		for (int32 t = 0; t + 2 < X.Num(); t += 3) { if (X[t] >= N || X[t + 1] >= N || X[t + 2] >= N || X[t] == X[t + 1] || X[t + 1] == X[t + 2] || X[t] == X[t + 2]) continue; FTriIndices& I = D.Indices.AddDefaulted_GetRef(); I.v0 = (int32)X[t]; I.v1 = (int32)X[t + 1]; I.v2 = (int32)X[t + 2]; Of.Add(Mat.IsValidIndex(t / 3) ? Mat[t / 3] : 0); Was.Add(t / 3); }
		if (!D.Indices.Num()) return M; D.MaterialIndices = MoveTemp(Of); D.bFlipNormals = true; D.bDeformableMesh = false; D.bFastCook = true; TArray<int32> V; M.Tri = Chaos::Cooking::BuildSingleTrimesh(D, M.Faces, V);
		if (Was.Num() * 3 != X.Num()) for (int32& F : M.Faces) if (Was.IsValidIndex(F)) F = Was[F];   return M;
	}

	inline void Give(UBodySetup* B, FMade&& M)
	{
		if (!B) return; B->CollisionTraceFlag = CTF_UseComplexAsSimple; B->ClearPhysicsMeshes(); if (M.Tri) B->TriMeshGeometries.Add(MoveTemp(M.Tri)); B->FaceRemap = MoveTemp(M.Faces); B->bHasCookedCollisionData = true; B->bCreatedPhysicsMeshes = true;
	}
}
