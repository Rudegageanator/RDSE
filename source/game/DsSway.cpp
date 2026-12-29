#include "DsSway.h"
#include "DsData.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

static TSharedPtr<FDsSwayKit> DsSwayOf(const FString& Map, const FString& Model)
{
	static FString Read; static TMap<FString, TSharedPtr<FDsSwayKit>> All; if (Read != Map)
	{
		Read = Map; All.Reset(); TArray<FString> L; const FString File = FPaths::ProjectContentDir() / TEXT("Ds/Data/sway_") + Map + TEXT(".txt"); if (FPaths::FileExists(File)) FFileHelper::LoadFileToStringArray(L, *File); TSharedPtr<FDsSwayKit> K; TArray<FDsSwayKit::FPlace> Places;
		for (const FString& S : L)
		{
			TArray<FString> W; S.ParseIntoArrayWS(W); if (W.Num() < 2) continue; auto F = [&W](int32 i) { return W.IsValidIndex(i) ? FCString::Atod(*W[i]) : 0.; };
			if (W[0] == TEXT("M")) K = All.Add(W[1], MakeShared<FDsSwayKit>());
			else if (W[0] == TEXT("C") && K) { FDsSwayKit::FClip& C = K->Clips.AddDefaulted_GetRef(); C.Name = W[1]; C.N = int32(F(2)); C.Fps = float(F(3)); }
			else if (W[0] == TEXT("b") && K && K->Clips.Num()) { FDsSwayKit::FClip& C = K->Clips.Last(); if (W.Num() < 2 + C.N * 7) continue; FDsSwayKit::FTrack& T = C.T.AddDefaulted_GetRef(); T.Bone = FName(*W[1]); for (int32 n = 0; n < C.N; ++n) { const int32 i = 2 + n * 7; T.Q.Add(FQuat(F(i), F(i + 1), F(i + 2), F(i + 3)).GetNormalized()); T.P.Add(FVector(F(i + 4), F(i + 5), F(i + 6))); } }
			else if (W[0] == TEXT("P") && W.Num() >= 20) { auto V = [&F](int32 i) { return FVector(F(i), F(i + 1), F(i + 2)); }; Places.Add({ V(2), W[1], FTransform(FMatrix(V(8), V(11), V(14), FVector::ZeroVector).ToQuat(), V(5)), V(17) }); }
		}
		for (auto& X : All) X.Value->Places = Places;
	}
	const TSharedPtr<FDsSwayKit>* K = All.Find(Model); return K ? *K : nullptr;
}

struct FDsSwayProxy : public FAnimInstanceProxy
{
	const UAnimSequence* Rest = nullptr; TSharedPtr<FDsSwayKit> Kit; TArray<TPair<int32, float>> Go; float Now = 0; TArray<TArray<int32>> Ix; uint16 Serial = 0; const void* For = nullptr;
	FDsSwayProxy(UAnimInstance* I) : FAnimInstanceProxy(I) {}
	virtual void PreUpdate(UAnimInstance* I, float Dt) override
	{
		FAnimInstanceProxy::PreUpdate(I, Dt); const UDsSwayAnim* A = Cast<UDsSwayAnim>(I); if (!A) return; Rest = A->Rest; Kit = A->Kit; Now = A->Now; Go.Reset(); for (int32 k = 0; k < A->On.Num(); ++k) if (A->On[k] >= 0) Go.Emplace(k, A->On[k]);
	}
	virtual bool Evaluate(FPoseContext& O) override
	{
		if (!Rest || !Kit) { O.ResetToRefPose(); return true; } FAnimationPoseData D(O); O.Pose.ResetToRefPose(); Rest->GetAnimationPose(D, FAnimExtractContext(double(FMath::Fmod(Now, FMath::Max(0.01f, Rest->GetPlayLength()))), false, {}, true));
		const FBoneContainer& BC = O.Pose.GetBoneContainer(); if (For != &BC || Serial != BC.GetSerialNumber()) { For = &BC; Serial = BC.GetSerialNumber(); Ix.SetNum(Kit->Clips.Num()); for (int32 c = 0; c < Ix.Num(); ++c) { Ix[c].Reset(); for (const auto& T : Kit->Clips[c].T) { const int32 M = BC.GetReferenceSkeleton().FindBoneIndex(T.Bone); Ix[c].Add(M == INDEX_NONE ? -1 : BC.MakeCompactPoseIndex(FMeshPoseBoneIndex(M)).GetInt()); } } }
		for (const auto& G : Go)
		{
			const FDsSwayKit::FClip& C = Kit->Clips[G.Key]; const float F = FMath::Clamp(G.Value * C.Fps, 0.f, float(C.N - 1)); const int32 a = FMath::Min(int32(F), C.N - 1), b = FMath::Min(a + 1, C.N - 1); const float U = F - a;
			for (int32 t = 0; t < C.T.Num(); ++t) if (const int32 i = Ix[G.Key][t]; i >= 0) { FTransform& B = O.Pose[FCompactPoseBoneIndex(i)]; const FQuat Q = B.GetRotation(); B.SetTranslation(B.GetTranslation() + Q.RotateVector(FMath::Lerp(C.T[t].P[a], C.T[t].P[b], U))); B.SetRotation((Q * FQuat::Slerp(C.T[t].Q[a], C.T[t].Q[b], U)).GetNormalized()); }
		}
		return true;
	}
};
FAnimInstanceProxy* UDsSwayAnim::CreateAnimInstanceProxy() { return new FDsSwayProxy(this); }

bool UDsSwayAnim::Put(USkeletalMeshComponent* K, const FString& Model, const FVector& P, UAnimSequence* Idle)
{
	TSharedPtr<FDsSwayKit> Kt = DsSwayOf(Ds::MapName(K->GetWorld()), Model); if (!Kt || !Kt->Clips.Num() || !Idle) return false;
	K->SetAnimationMode(EAnimationMode::AnimationBlueprint); K->SetAnimInstanceClass(StaticClass()); UDsSwayAnim* A = Cast<UDsSwayAnim>(K->GetAnimInstance()); if (!A) return false; A->Rest = Idle; A->Kit = Kt; A->On.Init(-1, Kt->Clips.Num());
	for (const FDsSwayKit::FPlace& Q : Kt->Places) if (FVector::DistSquared(Q.Of, P) < 25) { const int32 c = Kt->Clips.IndexOfByPredicate([&Q](const FDsSwayKit::FClip& C) { return C.Name == Q.Clip; }); if (c >= 0) A->Steps.Add({ c, Q.At, Q.Half, false }); }
	UE_LOG(LogTemp, Display, TEXT("Ds: SWAY %s: %d movements, %d places to step on"), *Model, Kt->Clips.Num(), A->Steps.Num()); return true;
}

void UDsSwayAnim::NativeUpdateAnimation(float Dt)
{
	Super::NativeUpdateAnimation(Dt); Now += Dt; if (!Kit) return; for (int32 k = 0; k < On.Num(); ++k) if (On[k] >= 0 && (On[k] += Dt) > Kit->Clips[k].Len()) On[k] = -1;
	const ACharacter* Me = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(GetSkelMeshComponent(), 0)); if (!Me) return; const float H = Me->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), R = Me->GetCapsuleComponent()->GetScaledCapsuleRadius(); const FVector C = Me->GetActorLocation();
	for (FDsSwayKit::FStep& S : Steps) { const FVector Q = S.At.InverseTransformPositionNoScale(C); const bool bIn = FMath::Abs(Q.X) < S.Half.X + R && FMath::Abs(Q.Y) < S.Half.Y + R && FMath::Abs(Q.Z) < S.Half.Z + H; if (bIn && !S.bIn) { On[S.Clip] = 0; UE_LOG(LogTemp, Display, TEXT("Ds: SWAY %s begins"), *Kit->Clips[S.Clip].Name); } S.bIn = bIn; }
}
