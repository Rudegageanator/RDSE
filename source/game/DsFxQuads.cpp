#include "DsFxQuads.h"
#include "DsFxRun.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TextureResource.h"
#include "RenderUtils.h"
#include "RHIStaticStates.h"
#include "GlobalRenderResources.h"
#include "EngineUtils.h"

namespace
{
	class FDsRhiTexRes : public FTextureResource
	{
	public:
		FDsRhiTexRes(int32 InSlot, uint32 InW, uint32 InH, bool bInArray, FTextureReferenceRHIRef Ref) : Slot(InSlot), W(InW), H(InH), bArray(bInArray) { SetTextureReference(Ref); }
		virtual void InitRHI(FRHICommandListBase& RHICmdList) override
		{
			TextureRHI = DsFxRun::DrawTexture(Slot);
			if (!TextureRHI) TextureRHI = bArray ? GBlackArrayTexture->TextureRHI : GBlackTexture->TextureRHI;

			SamplerStateRHI = Slot < 0 ? TStaticSamplerState<SF_Point, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI() : TStaticSamplerState<SF_Trilinear, AM_Wrap, AM_Wrap, AM_Wrap>::GetRHI();
			if (GetTextureReference()) RHICmdList.UpdateTextureReference(GetTextureReference(), TextureRHI);
		}
		virtual void ReleaseRHI() override
		{
			if (GetTextureReference()) FRHICommandListImmediate::Get().UpdateTextureReference(GetTextureReference(), nullptr);
			FTextureResource::ReleaseRHI();
		}
		virtual uint32 GetSizeX() const override { return W; }
		virtual uint32 GetSizeY() const override { return H; }
	private:
		int32 Slot; uint32 W, H; bool bArray;
	};
}

FTextureResource* UDsRhiTexture::CreateResource() { return new FDsRhiTexRes(Slot, W, H, bArray, TextureReference.TextureReferenceRHI); }

ADsFxQuads::ADsFxQuads()
{
	PrimaryActorTick.bCanEverTick = false;
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Quads"));
	RootComponent = Mesh;
	Mesh->SetCastShadow(false); Mesh->bReceivesDecals = false; Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->bUseAsOccluder = false; Mesh->bNeverDistanceCull = true; Mesh->bRenderInDepthPass = false;
}

void ADsFxQuads::BeginPlay()
{
	Super::BeginPlay();

	const int32 Nq = int32(DsFxRun::QuadCap);
	TArray<FVector> V; TArray<int32> I; TArray<FVector> Nm; TArray<FVector2D> U0, U1, E; TArray<FColor> Cl; TArray<FProcMeshTangent> Tg;
	V.Reserve(Nq * 4 + 3); I.Reserve(Nq * 6 + 3); U0.Reserve(Nq * 4 + 3); U1.Reserve(Nq * 4 + 3);
	for (int32 q = 0; q < Nq; ++q)
	{
		for (int32 c = 0; c < 4; ++c) { V.Add(FVector::ZeroVector); U0.Add(FVector2D(c & 1, c >> 1)); U1.Add(FVector2D(q, 0)); }
		const int32 b = q * 4; I.Append({b + 0, b + 1, b + 2, b + 2, b + 1, b + 3});
	}
	const double Far = 2.0e6;
	for (const FVector& P : {FVector(-Far, -Far, -Far), FVector(Far, Far, Far), FVector(Far, -Far, Far)}) { I.Add(V.Num()); V.Add(P); U0.Add(FVector2D::ZeroVector); U1.Add(FVector2D(-1, 0)); }
	Mesh->CreateMeshSection(0, V, I, Nm, U0, U1, E, E, Cl, Tg, false);
	UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ds/Fx/M_DsParticle.M_DsParticle"));
	if (!M) { UE_LOG(LogTemp, Error, TEXT("Ds: FXQUADS no /Game/Ds/Fx/M_DsParticle (run tools/fx_quadmat_ue.py)")); return; }
	Mid = UMaterialInstanceDynamic::Create(M, this);
	auto Make = [&](int32 Slot, uint32 W, uint32 H, uint32 Ly, bool bArr) { UDsRhiTexture* T = NewObject<UDsRhiTexture>(this); T->Slot = Slot; T->W = W; T->H = H; T->Layers = Ly; T->bArray = bArr; T->SRGB = bArr; T->UpdateResource(); Tex.Add(T); return T; };
	Mid->SetTextureParameterValue(TEXT("QuadData"), Make(-1, DsFxRun::DataW, DsFxRun::DataH, 1, false));
	static const uint32 Sz[4] = {128, 256, 512, 1024};
	for (int32 s = 0; s < 4; ++s) Mid->SetTextureParameterValue(FName(*FString::Printf(TEXT("Ar%d"), s)), Make(s, Sz[s], Sz[s], 256, true));
	Mesh->SetMaterial(0, Mid);
	UE_LOG(LogTemp, Log, TEXT("Ds: FXQUADS pool of %d quads drawn by M_DsParticle"), Nq);
}

ADsFxQuads* ADsFxQuads::Ensure(UWorld* World)
{
	if (!World) return nullptr;
	for (TActorIterator<ADsFxQuads> It(World); It; ++It) return *It;
	FActorSpawnParameters Sp; Sp.Name = TEXT("DsFxQuads"); Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World->SpawnActor<ADsFxQuads>(FVector::ZeroVector, FRotator::ZeroRotator, Sp);
}
