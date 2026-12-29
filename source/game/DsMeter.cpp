#include "DsMeter.h"
#include "PostProcess/PostProcessMaterialInputs.h"
#include "ScreenPass.h"
#include "RenderGraphUtils.h"
#include "GenerateMips.h"
#include "RHIGPUReadback.h"

std::atomic<float> FDsMeter::Mean{ -1.f };
std::atomic<int32> FDsMeter::Count{ 0 };
std::atomic<bool> FDsMeter::bWanted{ false };

void FDsMeter::Start()
{
	static TSharedPtr<FDsMeter, ESPMode::ThreadSafe> One;
	if (!One.IsValid()) One = FSceneViewExtensions::NewExtension<FDsMeter>();
}

FDsMeter::~FDsMeter() { for (FSlot& S : Slots) delete S.R; }

void FDsMeter::SubscribeToPostProcessingPass(EPostProcessingPass Pass, const FSceneView& View, FPostProcessingPassDelegateArray& Out, bool bEnabled)
{

	if (bWanted && Pass == EPostProcessingPass::MotionBlur && View.bIsGameView) Out.Add(FPostProcessingPassDelegate::CreateRaw(this, &FDsMeter::Measure));
}

FScreenPassTexture FDsMeter::Measure(FRDGBuilder& G, const FSceneView& V, const FPostProcessMaterialInputs& In)
{

	for (FSlot& S : Slots)
	{
		if (!S.bBusy || !S.R->IsReady()) continue;
		int32 Pitch = 0; const FFloat16Color* P = static_cast<const FFloat16Color*>(S.R->Lock(Pitch)); TArray<float> Y; Y.Reserve(S.N.X * S.N.Y);
		if (P) for (int32 y = 0; y < S.N.Y; ++y) for (int32 x = 0; x < S.N.X; ++x) { const FFloat16Color& C = P[y * Pitch + x]; const float L = 0.2125f * C.R.GetFloat() + 0.7154f * C.G.GetFloat() + 0.0721f * C.B.GetFloat(); if (FMath::IsFinite(L) && L >= 0) Y.Add(L); }
		S.R->Unlock(); S.bBusy = false;
		if (Y.Num() < 2) continue;
		Y.Sort(); const int32 A = Y.Num() * 30 / 100, B = FMath::Max(A + 1, Y.Num() * 85 / 100); double Sum = 0; for (int32 i = A; i < B; ++i) Sum += Y[i];
		Mean = (float)(Sum / (B - A) / FMath::Max(S.Pre, 1e-8f)); ++Count;
	}
	const FScreenPassTextureSlice Sc = In.GetInput(EPostProcessMaterialInput::SceneColor);
	FSlot* Free = nullptr; for (FSlot& S : Slots) if (!S.bBusy) { Free = &S; break; }
	const FIntPoint Size = Sc.ViewRect.Size();
	if (Free && Sc.IsValid() && Size.X >= 32 && Size.Y >= 32)
	{

		FRDGTextureRef T = G.CreateTexture(FRDGTextureDesc::Create2D(Size, PF_FloatRGBA, FClearValueBinding::None, TexCreate_ShaderResource | TexCreate_RenderTargetable | TexCreate_UAV, 5), TEXT("DsMeter.Copy"));
		AddDrawTexturePass(G, FScreenPassViewInfo(V), Sc, FScreenPassRenderTarget(T, FIntRect(FIntPoint::ZeroValue, Size), ERenderTargetLoadAction::ENoAction));
		FGenerateMips::Execute(G, V.GetFeatureLevel(), T, FGenerateMipsParams{});
		const FIntPoint N(FMath::Max(1, Size.X >> 4), FMath::Max(1, Size.Y >> 4));
		FRDGTextureRef Small = G.CreateTexture(FRDGTextureDesc::Create2D(N, PF_FloatRGBA, FClearValueBinding::None, TexCreate_ShaderResource), TEXT("DsMeter.Tiles"));
		FRHICopyTextureInfo Ci; Ci.SourceMipIndex = 4; Ci.Size = FIntVector(N.X, N.Y, 1); AddCopyTexturePass(G, T, Small, Ci);

		if (Free->R && Free->N != N) { static int32 Told = 0; if (Told++ < 12) UE_LOG(LogTemp, Display, TEXT("Ds: the exposure meter's buffer %d is made anew, %d x %d -> %d x %d"), int32(Free - Slots), Free->N.X, Free->N.Y, N.X, N.Y); delete Free->R; Free->R = nullptr; }
		if (!Free->R) Free->R = new FRHIGPUTextureReadback(TEXT("DsMeter"));
		AddEnqueueCopyPass(G, Free->R, Small);

		const float Pre = V.GetLastEyeAdaptationExposure(); Free->Pre = Pre > 0 ? Pre : 1.f; Free->N = N; Free->bBusy = true;
	}
	return In.ReturnUntouchedSceneColorForPostProcessing(G);
}
