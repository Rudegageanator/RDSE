#pragma once
#include "CoreMinimal.h"
#include "SceneViewExtension.h"
#include <atomic>

class FRHIGPUTextureReadback;

class FDsMeter : public FSceneViewExtensionBase
{
public:
	FDsMeter(const FAutoRegister& R) : FSceneViewExtensionBase(R) {}
	virtual ~FDsMeter() override;
	virtual void SetupViewFamily(FSceneViewFamily&) override {}
	virtual void SetupView(FSceneViewFamily&, FSceneView&) override {}
	virtual void BeginRenderViewFamily(FSceneViewFamily&) override {}
	virtual void SubscribeToPostProcessingPass(EPostProcessingPass Pass, const FSceneView& View, FPostProcessingPassDelegateArray& Out, bool bEnabled) override;

	static std::atomic<float> Mean;
	static std::atomic<int32> Count;

	static void Start();   static std::atomic<bool> bWanted;

private:
	FScreenPassTexture Measure(FRDGBuilder& G, const FSceneView& V, const FPostProcessMaterialInputs& In);
	struct FSlot { FRHIGPUTextureReadback* R = nullptr; float Pre = 1; FIntPoint N = FIntPoint::ZeroValue; bool bBusy = false; };
	FSlot Slots[4];
};
