#include "DsQuads.h"
#include "Async/ParallelFor.h"
#include "DynamicMeshBuilder.h"
#include "LocalVertexFactory.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Materials/MaterialRenderProxy.h"
#include "Misc/CoreDelegates.h"
#include "PrimitiveSceneProxy.h"
#include "PrimitiveViewRelevance.h"
#include "RenderingThread.h"
#include "SceneInterface.h"
#include "SceneManagement.h"
#include "SceneView.h"
#include "StaticMeshResources.h"

struct FDsQuadBlob { TArray<FVector3f> Pos; TArray<UDsQuads::FUv> Uv; };

struct FDsQuadPool
{
	FStaticMeshVertexBuffers V; FDynamicMeshIndexBuffer32 Ix; TUniquePtr<FLocalVertexFactory> Vf; int32 Cap = 0; uint32 Stamp = 0;
	void Free() { if (!Cap) return; Cap = 0; Vf->ReleaseResource(); Vf.Reset(); Ix.ReleaseResource(); V.PositionVertexBuffer.ReleaseResource(); V.StaticMeshVertexBuffer.ReleaseResource(); }
	void Room(FRHICommandListImmediate& R, int32 Quads)
	{
		if (Quads <= Cap) return; Free(); Cap = FMath::Max(32768, (int32)FMath::RoundUpToPowerOfTwo(Quads)); const int32 N = Cap * 4;
		V.PositionVertexBuffer.Init(N, false); V.StaticMeshVertexBuffer.Init(N, 4, false); check(sizeof(UDsQuads::FUv) * N == V.StaticMeshVertexBuffer.GetTexCoordSize());
		FMemory::Memzero(V.PositionVertexBuffer.GetVertexData(), N * sizeof(FVector3f)); FMemory::Memzero(V.StaticMeshVertexBuffer.GetTexCoordData(), V.StaticMeshVertexBuffer.GetTexCoordSize());
		for (int32 i = 0; i < N; ++i) V.StaticMeshVertexBuffer.SetVertexTangents(i, FVector3f(1, 0, 0), FVector3f(0, 1, 0), FVector3f(0, 0, 1));
		Ix.Indices.SetNumUninitialized(Cap * 6); for (int32 q = 0; q < Cap; ++q) { const uint32 b = q * 4; uint32* I = &Ix.Indices[q * 6]; I[0] = b; I[1] = b + 1; I[2] = b + 2; I[3] = b; I[4] = b + 2; I[5] = b + 3; }
		Vf = MakeUnique<FLocalVertexFactory>(GMaxRHIFeatureLevel, "DsQuads"); V.PositionVertexBuffer.InitResource(R); V.StaticMeshVertexBuffer.InitResource(R); Ix.InitResource(R);
		FLocalVertexFactory::FDataType D; V.PositionVertexBuffer.BindPositionVertexBuffer(Vf.Get(), D); V.StaticMeshVertexBuffer.BindTangentVertexBuffer(Vf.Get(), D); V.StaticMeshVertexBuffer.BindPackedTexCoordVertexBuffer(Vf.Get(), D); V.StaticMeshVertexBuffer.BindLightMapVertexBuffer(Vf.Get(), D, 0); FColorVertexBuffer::BindDefaultColorVertexBuffer(Vf.Get(), D, FColorVertexBuffer::NullBindStride::ZeroForDefaultBufferBind);
		Vf->SetData(R, D); Vf->InitResource(R); UE_LOG(LogTemp, Display, TEXT("Ds: room for %d effect pictures on the card"), Cap);
	}
	static void Copy(FRHICommandListImmediate& R, FRHIBuffer* To, const void* From, int64 Size)
	{
		uint8* D = static_cast<uint8*>(R.LockBuffer(To, 0, Size, RLM_WriteOnly)); const int64 Bit = 1 << 20; ParallelFor(int32((Size + Bit - 1) / Bit), [&](int32 i) { FMemory::Memcpy(D + i * Bit, static_cast<const uint8*>(From) + i * Bit, FMath::Min(Bit, Size - i * Bit)); }, Size < 2 * Bit ? EParallelForFlags::ForceSingleThread : EParallelForFlags::None); R.UnlockBuffer(To);
	}
	void Fill(FRHICommandListImmediate& R, const FDsQuadBlob& B)
	{
		if (!B.Pos.Num()) return; Room(R, B.Pos.Num() / 4); Copy(R, V.PositionVertexBuffer.VertexBufferRHI, B.Pos.GetData(), B.Pos.NumBytes()); Copy(R, V.StaticMeshVertexBuffer.TexCoordVertexBuffer.VertexBufferRHI, B.Uv.GetData(), B.Uv.NumBytes());
	}
};
static FDsQuadPool* GDsQuads = nullptr;
static FCriticalSection GDsQuadsLock; static TSet<const FPrimitiveSceneProxy*> GDsQuadsLive;

class FDsQuadsProxy final : public FPrimitiveSceneProxy
{
public:
	virtual SIZE_T GetTypeHash() const override { static size_t Unique; return reinterpret_cast<size_t>(&Unique); }
	FDsQuadsProxy(UDsQuads* C) : FPrimitiveSceneProxy(C), Rel(C->GetMaterialRelevance(GetScene().GetShaderPlatform())), First(C->First), Count(C->Count), Stamp(C->Stamp) { UMaterialInterface* M = C->GetMaterial(0); Mat = (M ? M : UMaterial::GetDefaultMaterial(MD_Surface))->GetRenderProxy(); FScopeLock K(&GDsQuadsLock); GDsQuadsLive.Add(this); }
	virtual ~FDsQuadsProxy() override { FScopeLock K(&GDsQuadsLock); GDsQuadsLive.Remove(this); }
	virtual void GetDynamicMeshElements(const TArray<const FSceneView*>& Views, const FSceneViewFamily& Family, uint32 Map, FMeshElementCollector& Col) const override
	{
		if (!GDsQuads || !Count || Stamp != GDsQuads->Stamp || First + Count > GDsQuads->Cap) return;
		for (int32 v = 0; v < Views.Num(); ++v) if (Map & (1 << v))
		{
			FMeshBatch& M = Col.AllocateMesh(); FMeshBatchElement& E = M.Elements[0]; E.IndexBuffer = &GDsQuads->Ix; E.FirstIndex = First * 6; E.NumPrimitives = Count * 2; E.MinVertexIndex = First * 4; E.MaxVertexIndex = (First + Count) * 4 - 1;
			M.VertexFactory = GDsQuads->Vf.Get(); M.MaterialRenderProxy = Mat; M.ReverseCulling = IsLocalToWorldDeterminantNegative(); M.Type = PT_TriangleList; M.DepthPriorityGroup = SDPG_World; M.bCanApplyViewModeOverrides = false; Col.AddMesh(v, M);
		}
	}
	virtual FPrimitiveViewRelevance GetViewRelevance(const FSceneView* View) const override
	{
		FPrimitiveViewRelevance R; R.bDrawRelevance = IsShown(View); R.bShadowRelevance = IsShadowCast(View); R.bDynamicRelevance = true; R.bRenderInMainPass = ShouldRenderInMainPass(); R.bUsesLightingChannels = GetLightingChannelMask() != GetDefaultLightingChannelMask(); R.bRenderCustomDepth = ShouldRenderCustomDepth();
		Rel.SetPrimitiveViewRelevance(R); R.bVelocityRelevance = DrawsVelocity() && R.bOpaque && R.bRenderInMainPass; return R;
	}
	virtual bool CanBeOccluded() const override { return !Rel.bDisableDepthTest; }
	virtual uint32 GetMemoryFootprint() const override { return sizeof(*this) + GetAllocatedSize(); }
	FMaterialRenderProxy* Mat; FMaterialRelevance Rel; int32 First, Count; uint32 Stamp;
};

UDsQuads::UDsQuads()
{
	PrimaryComponentTick.bCanEverTick = false; CastShadow = false; bVisibleInRayTracing = false; bAffectDistanceFieldLighting = false; SetGenerateOverlapEvents(false); SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

FPrimitiveSceneProxy* UDsQuads::CreateSceneProxy() { return new FDsQuadsProxy(this); }
FBoxSphereBounds UDsQuads::CalcBounds(const FTransform& T) const { return Box.IsValid ? FBoxSphereBounds(FBox(Box)).TransformBy(T) : FBoxSphereBounds(T.GetLocation(), FVector(1), 1); }

void UDsQuads::Take(const FDsCorner* V, int32 Quads)
{
	Pos.SetNumUninitialized(Quads * 4, EAllowShrinking::No); Uv.SetNumUninitialized(Quads * 4, EAllowShrinking::No); FBox3f B(ForceInit); int32 K = 0;
	for (int32 q = 0; q < Quads; ++q, V += 4)
	{
		if (!(V[0].D.Y > 0 || V[1].D.Y > 0)) continue;
		for (int32 c = 0; c < 4; ++c, ++K) { Pos[K] = V[c].P; B += V[c].P; FPlatformMath::WideVectorStoreHalf(reinterpret_cast<uint16*>(Uv[K].V), &V[c].A.X); }
	}
	Pos.SetNum(K, EAllowShrinking::No); Uv.SetNum(K, EAllowShrinking::No); Fresh = B;
}

void UDsQuads::Send(const TArray<UDsQuads*>& L)
{
	check(IsInGameThread()); static uint32 Round = 0; static bool bLast = false; if (!L.Num() && !bLast) return; bLast = L.Num() > 0; ++Round; int32 N = 0;
	static TArray<TSharedPtr<FDsQuadBlob, ESPMode::ThreadSafe>> Blobs; TSharedPtr<FDsQuadBlob, ESPMode::ThreadSafe> B; for (auto& X : Blobs) if (X.IsUnique()) { B = X; break; } if (!B) { B = MakeShared<FDsQuadBlob, ESPMode::ThreadSafe>(); Blobs.Add(B); }
	struct FPut { FDsQuadsProxy* P; int32 First, Count; }; TArray<FPut> Puts; Puts.Reserve(L.Num());
	for (UDsQuads* M : L)
	{
		M->First = N; M->Count = M->Quads(); M->Stamp = Round; N += M->Count; if (!M->Count) continue;

		if (!M->Box.IsValid || !M->Box.IsInsideOrOn(M->Fresh.Min) || !M->Box.IsInsideOrOn(M->Fresh.Max) || M->Box.GetExtent().GetMax() > 2 * M->Fresh.GetExtent().GetMax() + 40) { M->Box = M->Fresh.ExpandBy(M->Fresh.GetExtent() * 0.25f + FVector3f(5)); M->UpdateBounds(); M->MarkRenderTransformDirty(); }
		if (FPrimitiveSceneProxy* P = M->GetSceneProxy()) Puts.Add({ static_cast<FDsQuadsProxy*>(P), M->First, M->Count });
	}
	B->Pos.SetNumUninitialized(N * 4, EAllowShrinking::No); B->Uv.SetNumUninitialized(N * 4, EAllowShrinking::No); FDsQuadBlob& To = *B;
	ParallelFor(FMath::DivideAndRoundUp(L.Num(), 32), [&](int32 p) { for (int32 i = p * 32; i < FMath::Min(L.Num(), p * 32 + 32); ++i) { const UDsQuads* M = L[i]; if (!M->Count) continue; FMemory::Memcpy(&To.Pos[M->First * 4], M->Pos.GetData(), M->Pos.NumBytes()); FMemory::Memcpy(&To.Uv[M->First * 4], M->Uv.GetData(), M->Uv.NumBytes()); } }, L.Num() <= 32 ? EParallelForFlags::ForceSingleThread : EParallelForFlags::Unbalanced);
	static const bool bExit = (FCoreDelegates::OnEnginePreExit.AddLambda([] { Blobs.Empty(); ENQUEUE_RENDER_COMMAND(DsQuadsFree)([](FRHICommandListImmediate&) { if (GDsQuads) { GDsQuads->Free(); delete GDsQuads; GDsQuads = nullptr; } }); FlushRenderingCommands(); }), true);
	ENQUEUE_RENDER_COMMAND(DsQuadsSend)([B = MoveTemp(B), Puts = MoveTemp(Puts), Nr = Round](FRHICommandListImmediate& R) { if (!GDsQuads) GDsQuads = new FDsQuadPool; GDsQuads->Fill(R, *B); GDsQuads->Stamp = Nr; int32 Lost = 0; { FScopeLock K(&GDsQuadsLock); for (const FPut& X : Puts) { if (!GDsQuadsLive.Contains(X.P)) { ++Lost; continue; } X.P->First = X.First; X.P->Count = X.Count; X.P->Stamp = Nr; } } if (Lost) UE_LOG(LogTemp, Warning, TEXT("Ds: %d effect layers were gone before their numbers came"), Lost); });
}
