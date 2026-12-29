#pragma once

#include "CoreMinimal.h"
#include "MeshUVChannelInfo.h"
#include "Rendering/PositionVertexBuffer.h"
#include "Rendering/StaticMeshVertexBuffer.h"

namespace DsCleanUV
{

	template <class FIndex> FMeshUVChannelInfo Measure(const FPositionVertexBuffer& P, const FStaticMeshVertexBuffer& V, FIndex&& Ix, int32 First, int32 Tris)
	{
		FMeshUVChannelInfo Out(0.f); const int32 Ch = FMath::Min<int32>(V.GetNumTexCoords(), MAX_TEXCOORDS), Step = FMath::Max(1, Tris / 512); const uint32 N = FMath::Min(P.GetNumVertices(), V.GetNumVertices());
		for (int32 c = 0; c < Ch; ++c)
		{
			TArray<FVector2f, TInlineAllocator<512>> L; float All = 0;
			for (int32 t = 0; t < Tris; t += Step)
			{
				const uint32 a = Ix(First + t * 3), b = Ix(First + t * 3 + 1), d = Ix(First + t * 3 + 2); if (a >= N || b >= N || d >= N) continue; const FVector3f O = P.VertexPosition(a); const FVector2f Q = V.GetVertexUV(a, c), U = V.GetVertexUV(b, c) - Q, W = V.GetVertexUV(d, c) - Q;
				const float A = ((P.VertexPosition(b) - O) ^ (P.VertexPosition(d) - O)).Size(), Uv = FMath::Abs(U.X * W.Y - U.Y * W.X); if (A < 1e-4f || Uv < 1e-9f) continue; const float R = FMath::Sqrt(A); L.Add(FVector2f(FMath::Sqrt(A / Uv), R)); All += R;
			}
			L.Sort([](const FVector2f& X, const FVector2f& Y) { return X.X < Y.X; }); float At = 0, S = 0, G = 0; for (const FVector2f& X : L) { const float Mid = At + X.Y / 2; At += X.Y; if (L.Num() > 10 && (Mid < 0.1f * All || Mid > 0.9f * All)) continue; S += X.X * X.Y; G += X.Y; }
			Out.LocalUVDensities[c] = G > 0 ? S / G : 0;
		}
		return Out;
	}
}
