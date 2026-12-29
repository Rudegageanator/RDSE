#pragma once
#include "Animation/AnimSequence.h"
#include "DsCleanBody.generated.h"

struct FDsBodyFile;

UCLASS(Transient)
class NEXUSUE_API UDsCleanClip : public UAnimSequence
{
	GENERATED_BODY()
public:
	UDsCleanClip(const FObjectInitializer& O) : Super(O) {}
	virtual float GetPlayLength() const override { return Len; }
	virtual int32 GetNumberOfSampledKeys() const override { return Num; }
	virtual void GetAnimationPose(FAnimationPoseData& Out, const FAnimExtractContext& X) const override;
	using UAnimSequence::EvaluateCurveData;
	virtual void EvaluateCurveData(FBlendedCurve&, const FAnimExtractContext&, bool) const override {}
	virtual float EvaluateCurveData(FName, const FAnimExtractContext&, bool) const override { return 0; }
	virtual bool HasCurveData(FName, bool) const override { return false; }

	FTransform Root(double T) const;
	TSharedPtr<FDsBodyFile> File; int32 At = -1, Num = 0; float Len = 0, Fps = 30;
};

namespace DsCleanBody
{
	bool On();

	void List(TMap<FString, FSoftObjectPath>& Where);

	UObject* Make(const FString& Path);

	template<class T> T* Load(const FString& Path) { if (On()) if (T* O = Cast<T>(Make(Path))) return O; return LoadObject<T>(nullptr, *Path); }

	TArray<FString> Moves(const FString& Folder);
	inline FTransform Root(const UAnimSequence* S, double T) { if (const UDsCleanClip* C = Cast<UDsCleanClip>(S)) return C->Root(T); return S ? S->ExtractRootTrackTransform(FAnimExtractContext(T), nullptr) : FTransform::Identity; }
}
