#include "DsFighter.h"
#include "DsJudge.h"
#include "DsOnline.h"
#include "DsBlood.h"
#include "DsCleanBody.h"
#include "DsOrder.h"
#include "DsEnemy.h"
#include "DsGive.h"
#include "DsMagic.h"
#include "DsField.h"
#include "DsScene.h"
#include "DsRagdoll.h"
#include "DsCloth.h"
#include "DsMeshCloth.h"
#include "DsJiggle.h"
#include "DsFace.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "DsSound.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "TwoBoneIK.h"
#include "BonePose.h"
#include "Engine/OverlapResult.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/BodyInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

static FTransform DsRootAt(const UAnimSequence* S, double T) { return DsCleanBody::Root(S, T); }

static FQuat DsTurned(const FTransform& R0, const FTransform& R) { const FQuat Q = R.GetRotation() * R0.GetRotation().Inverse(); const FVector F = Q.RotateVector(FVector::ForwardVector); return FQuat(FVector::UpVector, FMath::Atan2(F.Y, F.X)); }

struct FDsProxy : public FAnimInstanceProxy
{
	TArray<FDsLayer> L; FDsLayer Up; float UpW = 0; FName UpFrom; TArray<float> Mask; FName MaskFor; int32 MaskNum = -1; bool bRoot = true;
	float Drop[2] = {0, 0}, Hip = 0;

	DsCloth::FRun Cloth; float ClothDt = 0; DsJiggle::FRun Flesh; DsJiggle::FThrown Thrown;
	TArray<DsFaceAnim::FBone> Face; float FaceW = 0; TMap<FName, int32> FaceIx; const void* FaceBC = nullptr; uint16 FaceSerial = 0;
	FDsProxy(UAnimInstance* I) : FAnimInstanceProxy(I) {}
	virtual void PreUpdate(UAnimInstance* I, float Dt) override
	{
		FAnimInstanceProxy::PreUpdate(I, Dt);
		const ADsFighter* F = Cast<ADsFighter>(I->GetOwningActor());
		if (F) { L = F->Layers; Up = F->Upper; UpW = F->UpperW; UpFrom = F->UpperFrom; Drop[0] = F->FootDrop[0]; Drop[1] = F->FootDrop[1]; Hip = F->HipDrop; }
		const USkeletalMeshComponent* Me = I->GetSkelMeshComponent();
		if (Me && Cloth.Bind(Me->GetSkeletalMeshAsset(), F ? F->Chr : FString())) { ClothDt += Dt; Cloth.Look(Me); }
		DsJiggle::Now(F, Thrown);
		Face.Reset(); FaceW = 0; if (!DsFaceAnim::Bones(I->GetOwningActor(), Face, FaceW)) { Face.Reset(); FaceW = 0; }
	}

	void FaceBones(FPoseContext& O)
	{
		if (!Face.Num() || FaceW <= 0.001f) return; const FBoneContainer& BC = O.Pose.GetBoneContainer();
		if (FaceBC != &BC || FaceSerial != BC.GetSerialNumber()) { FaceIx.Reset(); FaceBC = &BC; FaceSerial = BC.GetSerialNumber(); }
		const float W = FMath::Clamp(FaceW, 0.f, 1.f);
		for (const DsFaceAnim::FBone& B : Face)
		{
			int32* C = FaceIx.Find(B.Name);
			if (!C) { const int32 M = BC.GetReferenceSkeleton().FindBoneIndex(B.Name); C = &FaceIx.Add(B.Name, M == INDEX_NONE ? -1 : BC.MakeCompactPoseIndex(FMeshPoseBoneIndex(M)).GetInt()); }
			if (*C < 0) continue; FTransform& T = O.Pose[FCompactPoseBoneIndex(*C)]; FTransform Goal = B.T; Goal.SetScale3D(T.GetScale3D());
			if (W >= 0.999f) T = Goal; else { const FTransform A = T; T.Blend(A, Goal, W); }
		}
	}

	void Finish(FPoseContext& O)
	{
		FaceBones(O); Flesh.Add(O.Pose, Thrown);
		Cloth.Step(O.Pose, GetComponentTransform(), ClothDt); ClothDt = 0;
	}
	static void Sample(const FDsLayer& A, FPoseContext& O)
	{
		FAnimationPoseData D(O); O.Pose.ResetToRefPose(); A.Seq->GetAnimationPose(D, FAnimExtractContext(A.T, false, {}, A.bLoop));
		FTransform& R = O.Pose[FCompactPoseBoneIndex(0)]; const FQuat Y = DsTurned(A.Root0, R); const FVector P0 = A.Root0.GetTranslation();
		R.SetTranslation(FVector(P0.X, P0.Y, A.bLift ? P0.Z : R.GetTranslation().Z)); R.SetRotation((Y.Inverse() * R.GetRotation()).GetNormalized());
	}

	void Feet(FPoseContext& O)
	{
		const FBoneContainer& BC = O.Pose.GetBoneContainer(); const FReferenceSkeleton& S = BC.GetReferenceSkeleton();
		auto Ix = [&](const TCHAR* N) { const int32 M = S.FindBoneIndex(N); return M == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : BC.MakeCompactPoseIndex(FMeshPoseBoneIndex(M)); };
		const FCompactPoseBoneIndex Pv = Ix(TEXT("pelvis")), Th[2] = {Ix(TEXT("l_thigh")), Ix(TEXT("r_thigh"))}, Ca[2] = {Ix(TEXT("l_calf")), Ix(TEXT("r_calf"))}, Ft[2] = {Ix(TEXT("l_foot")), Ix(TEXT("r_foot"))};
		if (Pv.GetInt() < 0) return; for (int k = 0; k < 2; ++k) if (Th[k].GetInt() < 0 || Ca[k].GetInt() < 0 || Ft[k].GetInt() < 0) return;
		FCSPose<FCompactPose> P; P.InitPose(O.Pose);

		const FCompactPoseBoneIndex Ms = Ix(TEXT("master")); const FCompactPoseBoneIndex Hb = Ms.GetInt() >= 0 ? Ms : Pv;
		FTransform Ph = P.GetComponentSpaceTransform(Hb); Ph.AddToTranslation(FVector(0, 0, -Hip)); TArray<FBoneTransform> Bt; Bt.Add(FBoneTransform(Hb, Ph)); P.SafeSetCSBoneTransforms(Bt);
		for (int k = 0; k < 2; ++k)
		{
			FTransform A = P.GetComponentSpaceTransform(Th[k]), Bn = P.GetComponentSpaceTransform(Ca[k]), E = P.GetComponentSpaceTransform(Ft[k]);
			const FVector Goal = E.GetLocation() + FVector(0, 0, Hip - Drop[k]); const FVector Pole = Bn.GetLocation() + (Bn.GetLocation() - (A.GetLocation() + E.GetLocation()) * 0.5);
			AnimationCore::SolveTwoBoneIK(A, Bn, E, Pole, Goal, false, 1.0, 1.0);
			Bt.Reset(); Bt.Add(FBoneTransform(Th[k], A)); Bt.Add(FBoneTransform(Ca[k], Bn)); Bt.Add(FBoneTransform(Ft[k], E)); Bt.Sort(FCompareBoneTransformIndex()); P.SafeSetCSBoneTransforms(Bt);
		}
		FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(P), O.Pose);
	}
	virtual bool Evaluate(FPoseContext& O) override
	{
		bool bAny = false;
		for (const FDsLayer& A : L)
		{
			if (!A.Seq) continue;
			if (!bAny) { Sample(A, O); bAny = true; continue; }
			FPoseContext B(O), C(O); Sample(A, B); C.Pose = O.Pose; C.Curve = O.Curve; const FAnimationPoseData DA(C), DB(B); FAnimationPoseData DO(O); FAnimationRuntime::BlendTwoPosesTogether(DA, DB, 1 - FMath::SmoothStep(0.f, 1.f, A.W), DO);
		}
		if (!bAny) { O.ResetToRefPose(); Finish(O); return true; }
		if (Up.Seq && UpW > 0.01f)
		{
			const FBoneContainer& BC = O.Pose.GetBoneContainer(); const int32 N = O.Pose.GetNumBones();
			if (MaskFor != UpFrom || MaskNum != N)
			{
				Mask.Init(0, N); MaskFor = UpFrom; MaskNum = N; const FReferenceSkeleton& S = BC.GetReferenceSkeleton();
				for (const FCompactPoseBoneIndex I : O.Pose.ForEachBoneIndex()) { const FCompactPoseBoneIndex Pa = BC.GetParentBoneIndex(I); const bool bIn = S.GetBoneName(BC.MakeMeshPoseIndex(I).GetInt()) == UpFrom || (Pa.GetInt() >= 0 && Mask[Pa.GetInt()] > 0); Mask[I.GetInt()] = bIn ? 1 : 0; }
			}
			TArray<float> W = Mask; for (float& V : W) V *= UpW;
			FPoseContext B(O), C(O); Sample(Up, B); C.Pose = O.Pose; C.Curve = O.Curve; const FAnimationPoseData DA(C), DB(B); FAnimationPoseData DO(O); FAnimationRuntime::BlendTwoPosesTogetherPerBone(DA, DB, W, DO);
		}
		if (Hip > 0.1f || Drop[0] < -0.1f || Drop[1] < -0.1f) Feet(O);
		Finish(O);
		return true;
	}
};
FAnimInstanceProxy* UDsAnim::CreateAnimInstanceProxy() { return new FDsProxy(this); }

struct FDsClothProxy : public FAnimInstanceProxy
{
	TArray<FTransform> Src; TArray<int32> Map; const USkeletalMesh* MapMine = nullptr; const USkeletalMesh* MapSrc = nullptr; bool bSrc = false;
	DsCloth::FRun Cloth; float ClothDt = 0; TArray<FTransform> Cs; DsFaceRide::FPart Ride; TMap<int32, FTransform> Tongue;
	FDsClothProxy(UAnimInstance* I) : FAnimInstanceProxy(I) {}
	virtual void PreUpdate(UAnimInstance* I, float Dt) override
	{
		FAnimInstanceProxy::PreUpdate(I, Dt); bSrc = false;
		const UDsClothAnim* A = Cast<UDsClothAnim>(I); const USkeletalMeshComponent* Me = I->GetSkelMeshComponent(); const USkeletalMeshComponent* S = A ? A->Source.Get() : nullptr;
		const USkeletalMesh* MM = Me ? Me->GetSkeletalMeshAsset() : nullptr; const USkeletalMesh* SM = S ? S->GetSkeletalMeshAsset() : nullptr;
		if (MM && SM)
		{
			if (MM != MapMine || SM != MapSrc)
			{
				MapMine = MM; MapSrc = SM; const FReferenceSkeleton& R = MM->GetRefSkeleton(); const FReferenceSkeleton& RS = SM->GetRefSkeleton(); Map.SetNum(R.GetNum());
				for (int32 i = 0; i < R.GetNum(); ++i) Map[i] = RS.FindBoneIndex(R.GetBoneName(i));
			}
			Src = S->GetComponentSpaceTransforms(); bSrc = Src.Num() > 0;
		}
		const USkeletalMeshComponent* Head = A ? A->Face.Get() : nullptr; Tongue.Reset();
		if (Head && MM && bSrc)
		{
			DsFaceRide::Place(Ride, MM, Head, A->bFemale);

			TArray<DsFaceAnim::FBone> L; float W = 0; const FReferenceSkeleton& R = MM->GetRefSkeleton(); if (DsFaceAnim::Bones(I->GetOwningActor(), L, W)) for (const DsFaceAnim::FBone& X : L) { const int32 k = R.FindBoneIndex(X.Name); if (Map.IsValidIndex(k) && Map[k] < 0) { FTransform Q; Q.Blend(R.GetRefBonePose()[k], X.T, FMath::Clamp(W, 0.f, 1.f)); Tongue.Add(k, Q); } }
		}
		if (Cloth.Bind(MM, FString())) { ClothDt += Dt; Cloth.Look(Me); }
	}
	virtual bool Evaluate(FPoseContext& O) override
	{
		const FBoneContainer& BC = O.Pose.GetBoneContainer(); Cs.SetNum(O.Pose.GetNumBones());
		for (const FCompactPoseBoneIndex I : O.Pose.ForEachBoneIndex())
		{
			const int32 M = BC.MakeMeshPoseIndex(I).GetInt(); const FCompactPoseBoneIndex Pa = BC.GetParentBoneIndex(I); const int32 S = bSrc && Map.IsValidIndex(M) ? Map[M] : -1;
			const FTransform Up = Pa.GetInt() >= 0 ? Cs[Pa.GetInt()] : FTransform::Identity; const FTransform* Own = S >= 0 ? nullptr : Ride.Local.Find(M); if (S < 0 && !Own) Own = Tongue.Find(M);
			Cs[I.GetInt()] = S >= 0 && Src.IsValidIndex(S) ? Src[S] : (Own ? *Own : BC.GetRefPoseTransform(I)) * Up;
			O.Pose[I] = Pa.GetInt() >= 0 ? Cs[I.GetInt()].GetRelativeTransform(Up) : Cs[I.GetInt()];
		}
		Cloth.Step(O.Pose, GetComponentTransform(), ClothDt); ClothDt = 0;
		return true;
	}
};
FAnimInstanceProxy* UDsClothAnim::CreateAnimInstanceProxy() { return new FDsClothProxy(this); }
void UDsClothAnim::Wear(USkeletalMeshComponent* C, USkeletalMeshComponent* Body, USkeletalMeshComponent* Head, bool bWoman)
{
	C->SetLeaderPoseComponent(nullptr); C->SetAnimationMode(EAnimationMode::AnimationBlueprint); C->SetAnimInstanceClass(StaticClass());
	if (UDsClothAnim* A = Cast<UDsClothAnim>(C->GetAnimInstance())) { A->Source = Body; A->Face = Head; A->bFemale = bWoman; }

	C->AddTickPrerequisiteComponent(Body);
}

void ADsFighter::ClothParts(float Dt)
{
	USkeletalMeshComponent* Body = GetMesh(); if (!Body) return; TInlineComponentArray<USkeletalMeshComponent*> L(this);
	if (L.Num() == ClothComps && (ClothScan -= Dt) > 0) return;
	ClothComps = L.Num(); ClothScan = 1;

	for (USkeletalMeshComponent* C : L) UDsMeshCloth::Watch(C);
	if (!DsCloth::On()) return;
	for (USkeletalMeshComponent* C : L)
	{
		if (C == Body || C->LeaderPoseComponent.Get() != Body || !DsCloth::Has(C->GetSkeletalMeshAsset())) continue;
		UDsClothAnim::Wear(C, Body);
		UE_LOG(LogTemp, Display, TEXT("Ds: %s part %s wears cloth bones: own pose from the body + cloth"), *Chr, *C->GetSkeletalMeshAsset()->GetName());
	}
}

TArray<TWeakObjectPtr<ADsFighter>> ADsFighter::Everyone; FString ADsFighter::Begun;

ADsFighter::ADsFighter(const FObjectInitializer& I) : Super(I)
{
	PrimaryActorTick.bCanEverTick = true; bUseControllerRotationYaw = false;
	RHand = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RightHand")); RHand->SetupAttachment(GetMesh()); LHand = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeftHand")); LHand->SetupAttachment(GetMesh());
	for (UStaticMeshComponent* C : { RHand.Get(), LHand.Get() }) { C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCanEverAffectNavigation(false); C->SetGenerateOverlapEvents(false); } GetMesh()->SetGenerateOverlapEvents(false); GetCapsuleComponent()->SetGenerateOverlapEvents(false); GetCharacterMovement()->bAlwaysCheckFloor = false;
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision); GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint); GetMesh()->SetAnimInstanceClass(UDsAnim::StaticClass());
	UCharacterMovementComponent* M = GetCharacterMovement(); M->MaxStepHeight = 45; M->SetWalkableFloorAngle(50); M->bOrientRotationToMovement = false; M->MaxAcceleration = 4000; M->BrakingDecelerationWalking = 3000; M->GravityScale = 1.4f; M->bUseControllerDesiredRotation = false; M->NavAgentProps.bCanCrouch = false;
}

void ADsFighter::EndPlay(const EEndPlayReason::Type R) { Everyone.Remove(this); Going = FGoing(); Super::EndPlay(R); }

void ADsFighter::Setup(const FString& InChr, float Scale)
{
	Chr = InChr; DsCloth::Warm(); UDsMeshCloth::Warm(); DsFaceRide::Warm(); UDsFiles* F = UDsFiles::Get(this); if (!F) return;
	Set = &F->Clips(Chr); Everyone.RemoveAll([](const TWeakObjectPtr<ADsFighter>& P) { return !P.IsValid(); }); Everyone.AddUnique(this);
	GetMesh()->SetRelativeLocationAndRotation(FVector(0, 0, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() - 2), FRotator(0, 90, 0));
	GetMesh()->SetAnimInstanceClass(UDsAnim::StaticClass()); Play(0, 0, true);
}

void ADsFighter::Arm(UStaticMeshComponent* C, UStaticMesh* M, FName Bone)
{
	if (C->GetStaticMesh() != M)
	{
		C->EmptyOverrideMaterials(); for (int32 k = Going.OC.Num() - 1; k >= 0; --k) if (Going.OC[k] == C) { Going.OC.RemoveAt(k); Going.OI.RemoveAt(k); Going.OM.RemoveAt(k); }
	}
	C->SetStaticMesh(M); C->SetVisibility(M != nullptr); if (!M) return;

	C->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, Bone); C->SetRelativeRotation(FRotator(180, 0, 0)); Prev.Reset();
}

float ADsFighter::Len(int32 K) const { const TObjectPtr<UAnimSequence>* S = Set ? Set->Find(Held(K)) : nullptr; return S && *S ? (*S)->GetPlayLength() : 0; }
float ADsFighter::Pace(int32 K) const { const TObjectPtr<UAnimSequence>* S = Set ? Set->Find(Held(K)) : nullptr; if (!S || !*S) return 0; const double L = (*S)->GetPlayLength(); return FVector::Dist2D(DsRootAt(*S, 0).GetTranslation(), DsRootAt(*S, L).GetTranslation()) / FMath::Max(0.05, L); }

bool ADsFighter::Play(int32 K, float Fade, bool bLoop, float Rate, float From)
{
	const int32 Hd = Held(K); const TObjectPtr<UAnimSequence>* S = Set ? Set->Find(Hd) : nullptr; if (!S || !*S) return false;
	if (bLoop && Cur == K && CurHeld == Hd && Layers.Num()) { Layers.Last().Rate = Rate; return true; }
	FDsLayer L; L.Seq = *S; L.T = From; L.bLoop = bLoop; L.Rate = Rate; L.Fade = Fade; L.bLift = bLift || GetCharacterMovement()->MovementMode == MOVE_Flying;   L.W = Fade > 0 && Layers.Num() ? 0.f : 1.f; L.Root0 = DsRootAt(*S, 0);
	if (Fade <= 0) Layers.Reset(); if (Layers.Num() > 3) Layers.RemoveAt(0); Layers.Add(L);
	if (!bLoop) Begun += FString::Printf(TEXT(" %s:%d"), *Chr, K);
	Cur = K; CurHeld = Hd; bLoopCur = bLoop; Mv = Ds::MoveOf(Chr, K); Prev.Reset(); Struck.Reset(); Slots.Reset(); Window = -1; bSwung = false; if (bLoop) bBusy = false; if (!bLoop && Mv && Mv->Hits.Num()) Announce(1); return true;
}

void ADsFighter::Announce(int32 What)
{
	const TArray<TWeakObjectPtr<ADsFighter>> L = Everyone; for (const TWeakObjectPtr<ADsFighter>& P : L) if (ADsFighter* V = P.Get()) if (V != this && !V->bDead && V->GetWorld() == GetWorld()) V->Heard(this, What);
}

TArray<ADsFighter::FNoise>& ADsFighter::Noises() { static TArray<FNoise> L; return L; }

void ADsFighter::Noise(const FVector& At, float R, float For, int32 Row)
{
	const UWorld* W = GetWorld(); const double T = W->GetTimeSeconds(); TArray<FNoise>& L = Noises(); L.RemoveAllSwap([W, T](const FNoise& N) { const ADsFighter* V = N.By.Get(); return !V || V->GetWorld() != W || N.Till < T; });
	FNoise* N = L.FindByPredicate([this, Row](const FNoise& X) { return X.By.Get() == this && X.Row == Row; }); if (!N) N = &L.AddDefaulted_GetRef(); N->By = this; N->At = At; N->R = R; N->Till = T + For; N->Row = Row;
}

void ADsFighter::KeepOut(float Dt)
{
	if (bLift || bDead || Mate.IsValid() || Dt <= 0 || !GetCharacterMovement()->IsMovingOnGround()) return; const FVector L = GetActorLocation(); FVector Push = FVector::ZeroVector; FCollisionQueryParams Q(NAME_None, false, this); for (const TWeakObjectPtr<ADsFighter>& P : Everyone) if (P.IsValid()) Q.AddIgnoredActor(P.Get());
	static const TPair<FName, float> Body[] = { { TEXT("pelvis"), 17.f }, { TEXT("spine2"), 19.f }, { TEXT("spine4"), 19.f }, { TEXT("head"), 18.f } };
	const bool bSame = BodyFor == Cur; BodyFor = Cur;
	for (int32 i = 0; i < 4; ++i)
	{

		const auto& B = Body[i]; FName Bn = B.Key; if (GetMesh()->GetBoneIndex(Bn) == INDEX_NONE) { Bn = *(Chr + TEXT("_") + Bn.ToString()); if (GetMesh()->GetBoneIndex(Bn) == INDEX_NONE) continue; } FVector P = GetMesh()->GetBoneLocation(Bn); const FVector Rel = P - L, Go = bSame ? (Rel - BodyWas[i]).GetClampedToMaxSize(15) : FVector::ZeroVector; BodyWas[i] = Rel; P += Go; const FVector From(L.X, L.Y, P.Z); if (FVector::DistSquared2D(P, From) < 25) continue;
		FHitResult H; if (!GetWorld()->SweepSingleByChannel(H, From, P, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(B.Value), Q) || H.bStartPenetrating) continue;
		const FVector N = H.ImpactNormal.GetSafeNormal2D(); if (N.IsZero() || FMath::Abs(H.ImpactNormal.Z) > 0.7f) continue; const double Deep = FMath::Max(0.0, -((P - H.Location) | N)); if (Deep > Push.Size()) { Push = N * Deep; }
	}
	if (Push.Size() < 0.5) return; WallOff = Push.GetSafeNormal(); WallOffFor = 0.1f; AddActorWorldOffset(Push.GetClampedToMaxSize(1800 * Dt), true);
}

void ADsFighter::Advance(float Dt)
{
	if (!Layers.Num()) return; if (!bLoopCur && !bLed) KeepOut(Dt);
	const double T0 = Layers.Last().T;
	for (FDsLayer& L : Layers) { const double N = L.Seq->GetPlayLength(); L.T += Dt * L.Rate; if (L.bLoop) L.T = N > 0 ? FMath::Fmod(L.T, N) : 0; else L.T = FMath::Min(L.T, N); }
	const int32 Own = Ds::Real(Chr, Cur);
	if (!Silent()) { DsSound::Step(this, T0, Layers.Last().T, Own, CurHeld != Cur ? CurHeld : -1); ADsField::Clip(this, T0, Layers.Last().T, Own); ADsScene::Clip(this, T0, Layers.Last().T, Own); DsGive::Clip(this, T0, Layers.Last().T, Own); }
	FDsLayer& C = Layers.Last(); C.W = C.Fade > 0 ? FMath::Min(1.f, C.W + Dt / C.Fade) : 1; if (C.W >= 1 && Layers.Num() > 1) { const FDsLayer Keep = C; Layers.Reset(); Layers.Add(Keep); }
	FDsLayer& L = Layers.Last(); UCharacterMovementComponent* M = GetCharacterMovement();
	if (!bLoopCur && Dt > 0 && !bLed)
	{

		const FTransform A = DsRootAt(L.Seq, T0), B = DsRootAt(L.Seq, L.T); const FQuat QA = DsTurned(L.Root0, A), QB = DsTurned(L.Root0, B);
		FVector D = GetMesh()->GetComponentQuat().RotateVector(QA.Inverse().RotateVector(B.GetTranslation() - A.GetTranslation())); if (L.bLift) AddActorWorldOffset(D, bSweepLift); D.Z = 0;
		if ((WallOffFor -= Dt) > 0) { const double In = D | WallOff; if (In < 0) D -= WallOff * In; }
		if (M->IsMovingOnGround()) { M->Velocity = FVector(D.X / Dt, D.Y / Dt, 0); M->GroundFriction = 0; M->BrakingDecelerationWalking = 0; }
		const FRotator Y = (QB * QA.Inverse()).Rotator(); if (FMath::Abs(Y.Yaw) > 0.01f) AddActorWorldRotation(FRotator(0, Y.Yaw, 0));
	}
	else { M->GroundFriction = 8; M->BrakingDecelerationWalking = 3000; }
	if (ShoveT > 0 && Dt > 0 && !bLed)
	{

		auto Way = [this](float T) { return T <= 0 ? 0.f : T >= ShoveDec ? T - ShoveDec / 2 : T * T / (2 * ShoveDec); }; const FVector D = Shove * (Way(ShoveT) - Way(ShoveT - Dt)); ShoveT -= Dt;
		if (!bLoopCur && M->IsMovingOnGround()) M->Velocity += D / Dt; else if (!bLimp) AddActorWorldOffset(D, true);
	}

	if (Mv && !bLoopCur) { const FDsMove* const Now0 = Mv; const double T1 = L.T; Swing(T0, T1); if (Mv == Now0) { const auto Shots = Now0->Shots; for (const FDsHit& S : Shots) if (S.S > T0 && S.S <= T1) { Fire(S.J); Announce(10); if (Mv != Now0) break; } } }
}

bool ADsFighter::Hostile(const ADsFighter* A, const ADsFighter* B) { return A && B && A != B && DsOrder::Seeks(A->TeamType, B->TeamType); }
bool ADsFighter::Numb() const { return !bDead && NumbTill > 0 && GetWorld()->GetTimeSeconds() < NumbTill; }
bool ADsFighter::Harmless() const { return bDead || (Mv && !bLoopCur && FDsMove::In(Mv->Inv, Now())); }
bool ADsFighter::Facing(const FVector& At, float H) const { return (GetActorForwardVector() | (At - GetActorLocation()).GetSafeNormal2D()) > FMath::Cos(FMath::DegreesToRadians(H)); }

void ADsFighter::Swing(float T0, float T1)
{
	int32 Most = 0; for (const FDsHit& H : Mv->Hits) Most = FMath::Max(Most, H.Slot); const FDsMove* const Was = Mv; if (Slots.Num() != Most) Slots.SetNum(Most);
	auto Swop = [this](int32 s) { if (!s || !Slots.IsValidIndex(s - 1)) return; FSlot& Q = Slots[s - 1]; ::Swap(Prev, Q.Prev); ::Swap(Struck, Q.Struck); ::Swap(Window, Q.Window); ::Swap(bSwung, Q.bSwung); };
	for (int32 s = 0; s <= Most; ++s) { Swop(s); SwingIn(T0, T1, s); if (!Mv || Mv != Was || Slots.Num() != Most) return;   Swop(s); }
}

void ADsFighter::SwingIn(float T0, float T1, int32 Slot)
{
	auto None = [this]() { if (Struck.Num()) return false; for (const FSlot& Q : Slots) if (Q.Struck.Num()) return false; return true; };
	int32 W = -1; for (int32 i = 0; i < Mv->Hits.Num(); ++i) if (Mv->Hits[i].Slot == Slot && T1 >= Mv->Hits[i].S && T0 <= Mv->Hits[i].E) W = i;
	if (W < 0) { Prev.Reset(); Window2 = -1; if (bSwung) { bSwung = false; if (None()) Announce(6); } return; }
	if (!Slot && (!Prev.Num() || W != Window)) DsGive::Swung(this);
	if (W != Window) { if (bSwung && None()) Announce(6); Window = W; Struck.Reset(); bSwung = true; }

	TArray<FSeg> Seg; const int32 Id = Cur % 10000; const bool bL = bLeft || (Chr == TEXT("knight") && Id >= 5000 && Id < 5300);
	auto Of = [&Seg](const UStaticMeshComponent* C) { if (!C || !C->GetStaticMesh()) return; const FBox B = C->GetStaticMesh()->GetBoundingBox(); const FVector S = B.GetSize(); const int32 A = S.X > S.Y ? (S.X > S.Z ? 0 : 2) : (S.Y > S.Z ? 1 : 2); FVector T = FVector::ZeroVector, O = FVector::ZeroVector; T[A] = FMath::Abs(B.Max[A]) > FMath::Abs(B.Min[A]) ? B.Max[A] : B.Min[A]; O[A] = T[A] * 0.1; Seg.Add({ C->GetComponentTransform().TransformPosition(O), C->GetComponentTransform().TransformPosition(T) }); };
	Points(Mv->Hits[W].J, Seg); const bool bShape = Seg.Num() > 0; if (bShape) {} else if (Reach.Num()) for (const auto& R : Reach) { const FVector A = GetMesh()->GetBoneLocation(R.Key); Seg.Add({ A, A + GetMesh()->GetBoneQuaternion(R.Key).RotateVector(R.Value) }); }
	else Of(bL ? LHand : RHand);
	if (!Seg.Num()) { const FVector A = Chest(); Seg.Add({ A, A + GetActorForwardVector() * (GetCapsuleComponent()->GetScaledCapsuleRadius() + 90) }); }
	if (Prev.Num() != Seg.Num()) Prev = Seg; const TArray<FSeg> Was = Prev;
	FDsBlow B = BlowFor(Mv->Hits[W].J); Enchant(B); const float Rad = FMath::Clamp(B.Rad * 100, 12.f, 400.f);
	SweepLvl = B.Lvl; ON_SCOPE_EXIT { SweepLvl = 1; }; const FDsMove* const Mine = Mv; const int32 CurAt = Cur, Judge = Mv->Hits[W].J; auto Over = [this, Mine, CurAt] { return bDead || Mv != Mine || Cur != CurAt || !Mv; }; for (const FSeg& X : Seg) { Sweeping().Broadcast(this, X.A, X.B, X.R > 0 ? X.R : Rad, B.Fire > 0); if (Over()) return; }
	const FStrike Sk = { Judge, W }; TGuardValue<FStrike> Sg(Striking, Sk); if (!bLed && !IsPlayerControlled() && DsOnline::Hosts()) { TArray<FVector> P0, P1; TArray<float> Rs; for (int32 i = 0; i < Seg.Num(); ++i) { P0.Add(Was[i].A); P0.Add(Was[i].B); P1.Add(Seg[i].A); P1.Add(Seg[i].B); Rs.Add(Seg[i].R > 0 ? Seg[i].R : Rad); } DsJudge::Swept(this, P0, P1, Rs, bShape, B, Judge, W); }
	const TArray<TWeakObjectPtr<ADsFighter>> Now2 = Everyone;

	float Far = 1500.f; for (const FSeg& X : Seg) Far = FMath::Max(Far, FMath::Max(FVector::Dist(X.A, GetActorLocation()), FVector::Dist(X.B, GetActorLocation())) + (X.R > 0 ? X.R : Rad) + 200.f);
	for (const TWeakObjectPtr<ADsFighter>& P : Now2)
	{
		ADsFighter* V = P.Get(); if (!V || V->GetWorld() != GetWorld() || V == this || !DsOrder::Hurts(TeamType, V->TeamType) || (V->TeamType == 9 && !V->bPerson && IsPlayerControlled())   || V->bDead || Struck.Contains(V)) continue;
		const float HH = V->GetCapsuleComponent()->GetScaledCapsuleHalfHeight_WithoutHemisphere(), CR = V->GetCapsuleComponent()->GetScaledCapsuleRadius(); const FVector C = V->GetActorLocation(), U(0, 0, HH);
		if (FVector::DistSquared(C, GetActorLocation()) > FMath::Square(Far)) continue;
		bool bHit = false; FVector At = C; int32 HitSeg = 0;
		FName Bn = NAME_None; if (V->Flesh.Num()) { for (int32 k = 0; k <= 4 && !bHit; ++k) for (int32 i = 0; i < Seg.Num() && !bHit; ++i) { const float A = k / 4.f; if (V->Touched(FMath::Lerp(Was[i].A, Seg[i].A, A), FMath::Lerp(Was[i].B, Seg[i].B, A), Seg[i].R > 0 ? Seg[i].R : Rad, At, Bn)) { bHit = true; HitSeg = i; } } }
		else for (int32 i = 0; i < Seg.Num() && !bHit; ++i) for (int32 k = 0; k <= 4 && !bHit; ++k) { const float A = k / 4.f; FVector X, Y; FMath::SegmentDistToSegmentSafe(FMath::Lerp(Was[i].A, Seg[i].A, A), FMath::Lerp(Was[i].B, Seg[i].B, A), C - U, C + U, X, Y); if (FVector::Dist(X, Y) < CR + (Seg[i].R > 0 ? Seg[i].R : Rad)) { bHit = true; At = X; HitSeg = i; } }
		if (!bHit) continue;
		FHitResult H; FCollisionQueryParams Q(NAME_None, false, this); Q.AddIgnoredActor(V);   if (GetWorld()->LineTraceSingleByChannel(H, bShape ? Seg[HitSeg].A : Chest(), V->Chest(), ECC_Visibility, Q) && !Cast<APawn>(H.GetActor())) continue;
		if (Judge == 450) { if (V->Open(0.f) && V->Facing(GetActorLocation(), 70)) { Struck.Add(V); V->Parried(); DsOnline::Riposte(this, V); } continue; }
		Struck.Add(V);
		if (V->Harmless()) continue; if (Seize(V)) return;
		if (V->Parrying() && Open(0.05f) && V->Facing(GetActorLocation(), 70) && !B.bShot) { Parried(); return; }
		{ const DsJiggle::FWay Way(Was[HitSeg].A, Was[HitSeg].B, Seg[HitSeg].A, Seg[HitSeg].B, At); TGuardValue<FName> Sb(StruckBone, Bn); V->Take(B, this, At); if (Over()) return; }
	}
	const bool bOff = !Slot && Judge != 450 && Walls(Seg); if (Over() || (!Slots.Num() && Slot)) return; Prev = Seg; if (bOff) Prev.Reset();
}

TFunction<float(ADsFighter*, const FVector&, float, bool)> ADsFighter::PartRate;
ADsFighter::FHurting& ADsFighter::Hurting() { static FHurting D; return D; }
FName ADsFighter::StruckBone;
void ADsFighter::Grow()
{
	static const TSet<FString> Big = { TEXT("c2075"), TEXT("c3130"), TEXT("c3180"), TEXT("c4000"), TEXT("c4050"), TEXT("c5010"), TEXT("c5030"), TEXT("c5040"), TEXT("c5070"), TEXT("c5080"), TEXT("c5090"), TEXT("c5100"), TEXT("c6020"), TEXT("c6030"), TEXT("c6031") };
	Flesh.Reset(); for (UPrimitiveComponent* C : Limbs) if (C) C->DestroyComponent(); Limbs.Reset(); if (!Big.Contains(Chr) || FParse::Param(FCommandLine::Get(), TEXT("NoLimbs"))) return; DsRagdoll::Limbs(Chr, GetMesh(), Flesh); if (!Flesh.Num()) return;
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	for (const FDsLimb& L : Flesh)
	{
		if (L.bArms && !L.bBox) continue; UPrimitiveComponent* C = nullptr; FTransform T = L.Box;
		if (L.bBox) { UBoxComponent* X = NewObject<UBoxComponent>(this); X->SetBoxExtent(L.Half, false); C = X; }
		else { UCapsuleComponent* X = NewObject<UCapsuleComponent>(this); const FVector D = L.B - L.A; const double N = D.Size(); X->SetCapsuleSize(L.R, N / 2 + L.R, false); C = X; T = FTransform(N < 0.01 ? FQuat::Identity : FRotationMatrix::MakeFromZ(D / N).ToQuat(), (L.A + L.B) / 2); }
		C->SetupAttachment(GetMesh(), L.Bone); C->SetRelativeTransform(T); C->SetCollisionEnabled(ECollisionEnabled::QueryOnly); C->SetCollisionObjectType(ECC_WorldDynamic); C->SetCollisionResponseToAllChannels(ECR_Ignore); C->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block); C->SetGenerateOverlapEvents(false); C->CanCharacterStepUpOn = ECB_No; C->SetWalkableSlopeOverride(FWalkableSlopeOverride(WalkableSlope_Unwalkable, 0)); C->SetCanEverAffectNavigation(false); C->RegisterComponent(); Limbs.Add(C);
	}
	UE_LOG(LogTemp, Display, TEXT("Ds: %s has a body of %d shapes, %d of them stand in the way"), *Chr, Flesh.Num(), Limbs.Num());
}

bool ADsFighter::Touched(const FVector& A, const FVector& B, float R, FVector& At, FName& Bone) const
{
	double Best = 1e30; bool bArm = true, bAny = false;
	for (const FDsLimb& L : Flesh)
	{
		const FTransform T = GetMesh()->GetSocketTransform(L.Bone); FVector X = A; double D = 1e30;
		if (L.bBox) { const FTransform W = L.Box * T; for (int32 k = 0; k <= 8; ++k) { const FVector P = FMath::Lerp(A, B, k / 8.0), Q = W.InverseTransformPositionNoScale(P), C = FVector(FMath::Clamp(Q.X, -L.Half.X, L.Half.X), FMath::Clamp(Q.Y, -L.Half.Y, L.Half.Y), FMath::Clamp(Q.Z, -L.Half.Z, L.Half.Z)); if (const double E = FVector::Dist(Q, C); E < D) { D = E; X = P; } } }
		else { FVector Y; FMath::SegmentDistToSegmentSafe(A, B + FVector(0, 0, 0.01), T.TransformPositionNoScale(L.A), T.TransformPositionNoScale(L.B) + FVector(0, 0, 0.01), X, Y); D = FVector::Dist(X, Y) - L.R; }
		if (D >= R || (bAny && (bArm != L.bArms ? L.bArms : D >= Best))) continue; bAny = true; bArm = L.bArms; Best = D; At = X; Bone = L.Bone;
	}
	return bAny;
}

int32 ADsFighter::SweepLvl = 1; ADsFighter::FStrike ADsFighter::Striking; ADsFighter::FSweeping& ADsFighter::Sweeping() { static FSweeping D; return D; }

FString ADsFighter::Kind() const { return Chr == TEXT("c1030") ? TEXT("Iron|Blowing|Large") : Chr == TEXT("c5000") ? TEXT("Iron|Piercing|Large") : Chr == TEXT("c5001") ? TEXT("Body|Blowing|Large") : Chr == TEXT("c3110") ? TEXT("Body|Slashing|Small") : TEXT("Iron|Slashing|Small"); }

bool ADsFighter::Open(float More) const { return Mv && !bLoopCur && !bDead && ParriedFor <= 0 && Mv->Parry.Y > 0 && Now() >= Mv->Parry.X && Now() <= Mv->Parry.Y + More && HasClip(2100); }
void ADsFighter::Parried() { Do(2100); ParriedFor = 2.2f; if (bLed) DsOnline::Hold(this); }

void ADsFighter::Take(const FDsBlow& B, ADsFighter* From, const FVector& Where)
{
	if (bDead) return;
	const FVector D = DefenceTo(B); FVector Cut = FVector::ZeroVector; bool bBlock = false, bBreak = false; const FVector Src = From ? From->GetActorLocation() : Where;
	bRepels = false;

	bool bCrush = false;
	if (Guarding() && !B.bCritical && !B.bNoGuard && Facing(Src, 90))
	{
		const float Loss = B.Stam * (1 - GuardStam() / 100);

		if (Stam <= Loss && Stam < GuardFloor(B.Lvl)) { bCrush = true; Stam = FMath::Max(Stam - Loss, -50.f); }
		else
		{
			bBlock = true; Cut = GuardCut() * ((100 + B.Cancel) / 100.0); Stam -= Loss;

			if (Stam <= 0) { bBreak = true; Stam = IsPlayerControlled() || bPerson ? FMath::Max(Stam, -50.f) : StamMax; } else if (!B.bShot) bRepels = FMath::Max(0.f, B.Rep) < GuardRepel();
		}
	}
	float H = Ds::Hurt(B.Phys, D.X) * (1 - Cut.X / 100) + Ds::Hurt(B.Mag, D.Y) * (1 - Cut.Y / 100) + Ds::Hurt(B.Fire, D.Z) * (1 - Cut.Z / 100);
	const FVector Veil = DsMagic::Cut(this) * Taken(); H = float(Ds::Hurt(B.Phys, D.X) * (1 - Cut.X / 100) * Veil.X + Ds::Hurt(B.Mag, D.Y) * (1 - Cut.Y / 100) * Veil.Y + Ds::Hurt(B.Fire, D.Z) * (1 - Cut.Z / 100) * Veil.Z);   const bool bOpen = !B.bCritical && Ds::Weak(Chr, Cur, Now()); if (bOpen) H *= 1.4f;
	H *= Soak; if (PartRate) H *= PartRate(this, Where, H, B.bShot); H = FMath::TruncToFloat(H);   Hp -= H; if (bNoDie && Hp < 1) Hp = 1; LastHurt = GetWorld()->GetTimeSeconds(); const FVector Dir = (Src - GetActorLocation()).GetSafeNormal2D(); LastFrom = Dir;

	const bool bGave = StanceBroken(H), bStill = !(bGave || Ds::Soft(Chr, Cur, Now())) || Ds::Firm(Chr, Cur, Now()) || (H <= 0 && NoHurt0()); const int32 Lvl = bStill ? 0 : bCrush && B.Lvl == 4 ? 7 : B.Lvl;

	const bool bHot = B.Fire > 0 && H > 0 && !bBlock, bLit = bHot && (B.bShot || (IsPlayerControlled() && B.Fire >= FMath::Max(B.Phys, B.Mag))); LastLvl = Lvl; bLastLit = bLit;

	if (const float For = B.PushT + B.PushDec; For > 0 && B.Push > 0 && !bStill)
	{
		const FVector2f Own = PushRate(bBlock); const float C = From ? float(From->GetActorForwardVector() | -Dir) : 1.f, Slant = C < 0 ? 0.4f : FMath::Max(0.4f, C * C), V = B.Push * 100;
		if (Own.X < 1) Knock(-Dir * (V * Slant * (B.bPushAll ? 1.f : 1.f - FMath::Max(0.f, Own.X))), For, B.PushDec);
		if (From && !B.bShot && Own.Y > 0) From->Knock(Dir * (V * Own.Y), For, B.PushDec);
	}
	UE_LOG(LogTemp, Display, TEXT("Ds: %s hits %s for %.0f%s%s, %.0f left"), From ? *From->Chr : TEXT("?"), *Chr, H, bOpen ? TEXT(" (x1.4, open)") : TEXT(""), bBlock ? (bRepels ? TEXT(" (blocked, weapon thrown back)") : bBreak ? TEXT(" (blocked, guard broken)") : TEXT(" (blocked)")) : bCrush ? TEXT(" (through the guard)") : TEXT(""), Hp);
	if (From) { From->HitLanded(this, bBlock); if (!B.bShot) From->Noise(Where, 10, 0.5f, 8); } if (bBlock || bCrush) Announce(bBreak || bCrush ? 9 : 20);
	Hurting().Broadcast(this, From, H, B.Fire > 0); ADsField::Struck(this, From, B.Kind.Len() || B.bShot ? B.Kind : From ? From->Kind() : FString(), Where, Src, bBlock);
	if (bHot) Burn();
	if (B.Se.Num()) DsMagic::Struck(this, B.Se, From, bBlock);
	if (H > 0 && !bBlock) { DsBlood::Splash(this); if (From && From != this && !B.bShot) DsBlood::Splash(From); }
	if (Hp <= 0 && bNoDie) Hp = 1;
	if (Hp <= 0) { Hp = 0; Die(From); return; } LastLvl = 0; bLastLit = false;
	if (bBlock) { DsJiggle::Hit(this, From, B, Where, bBreak ? 3 : 2); if (bBreak) Do(HasClip(160) ? 160 : 9930);
		else
		{

			static const uint8 How[5][8] = { {0,0,0,0,0,0,0,0}, {0,1,3,3,3,3,3,3}, {0,1,1,3,3,1,3,3}, {0,1,1,3,3,1,3,3}, {0,1,1,1,3,1,1,3} }; const int32 K = How[FMath::Clamp(GuardLevel(), 0, 4)][FMath::Clamp(Lvl, 0, 7)];
			if (K) { const int32 Light = HasClip(150) ? 150 : 9600, Heavy = Light + 1, G = K == 3 && HasClip(Heavy) ? Heavy : Light; if (HasClip(G)) Do(G, 0.05f); } else Flinch(Lvl, Dir);
		}
		Blocked(From, bBreak); return; }
	if (Lvl <= 0) { if (H > 0) DsJiggle::Hit(this, From, B, Where, 1); return; }
	Flinch(Lvl, Dir, false, bLit);
}

void ADsFighter::Flinch(int32 L, const FVector& Dir, bool bForce, bool bLit)
{
	if (L <= 0 && !bForce) return;
	const int32 S = SideOf(Dir);

	const bool bC = Chr.StartsWith(TEXT("c")) && !bPerson; if (bC && L >= 7 && !bForce) return;
	int32 K = L <= 1 ? 2000 + FMath::RandRange(0, 2) : L == 2 ? 2004 + S : L == 3 ? 2010 + S : L == 4 ? 2014 + (bC ? 0 : S) : L == 5 ? 2050 + S : L == 6 ? 2040 : 2024 + S;
	if (bLit && (bC ? L > 1 : L <= 1)) { const int32 F2 = FMath::RandBool() ? 2030 : 2035; if (HasClip(F2)) K = F2; else if (HasClip(2030)) K = 2030; } if (!HasClip(K) && L >= 4 && L != 5 && HasClip(2014)) K = 2014;
	if (!HasClip(K)) K = L > 1 && HasClip(2010 + S) ? 2010 + S : 2000; Do(K, 0.05f);
}

int32 ADsFighter::SideOf(const FVector& Dir) const { const float X = GetActorForwardVector() | Dir, Y = GetActorRightVector() | Dir; return FMath::Abs(X) > FMath::Abs(Y) ? (X > 0 ? 2 : 3) : (Y > 0 ? 1 : 0); }

float ADsFighter::FallCost(float H, int32 Dex, float Cut)
{
	if (H < 5) return 0; if (H >= 15) return 1; if (Dex < 0) return FMath::Pow(H / 15, 1.8f) * (100 - Cut) / 100;
	static const float At[5] = { 0, 16, 40, 60, 99 }, Of[5] = { 1, 1, 0.57f, 0.28f, 0.17f }; float K = Of[4]; for (int32 i = 0; i < 4; ++i) if (Dex < At[i + 1]) { K = FMath::Lerp(Of[i], Of[i + 1], (Dex - At[i]) / (At[i + 1] - At[i])); break; }
	return FMath::Pow(H / 27, 2.5f) * K;
}

void ADsFighter::Die(ADsFighter* By)
{
	bDead = true; for (UPrimitiveComponent* C : Limbs) if (C) C->SetCollisionEnabled(ECollisionEnabled::NoCollision); bGuard = false; UpperW = 0; DeadT = 0; DiedAt = GetWorld()->GetTimeSeconds(); GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore); GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	const bool bC = Chr[0] == 'c'; const int32 Own = LastLvl == 4 ? 2207 : LastLvl == 6 ? 2209 : bLastLit ? (FMath::RandBool() ? 2202 : 2203) : FMath::RandBool() ? 2200 : 2205;
	const int32 Man = bC ? -1 : LastLvl == 4 || LastLvl == 7 ? 6005 + SideOf(LastFrom) : bLastLit ? 6030 : DsGive::Form(this) != 0 ? 6020 : 6000;
	for (int32 K : { DieAs, Man, bC ? -1 : 6000, Own, 2200, 2205, 2210 }) if (K > 0 && HasClip(K)) { Do(K, bC && K != DieAs ? 0.2f : 0.05f); break; }
	MarkDeath();
}

void ADsFighter::MarkDeath()
{
	static TMap<FString, float> At; static bool bRead = false;
	if (!bRead) { bRead = true; TArray<FString> L; FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/deadat.txt"))); for (const FString& X : L) { TArray<FString> W; X.ParseIntoArray(W, TEXT(" ")); if (W.Num() == 3 && W[0] != TEXT("#")) At.Add(W[0] + TEXT(" ") + W[1], FCString::Atof(*W[2])); } }
	const float* S = At.Find(FString::Printf(TEXT("%s %d"), *Chr, Ds::Real(Chr, Cur))); DeadMark = S ? *S : 0.f; if (const FDsPair* P = Ds::PairOf(Chr, Cur)) DeadMark = P->Dead >= 0 ? P->Dead : P->Limp >= 0 ? P->Limp : CurLen();
}
bool ADsFighter::Fallen(float After) const { return bDead && GetWorld()->GetTimeSeconds() - DiedAt >= DeadMark + After; }

void ADsFighter::FaceTo(const FVector& At, float Dt, float Speed)
{
	if (const ADsEnemy* E = Cast<ADsEnemy>(this); E && E->bRides) return;
	const FVector D = At - GetActorLocation(); if (D.SizeSquared2D() < 25) return;
	const FRotator R = GetActorRotation(); SetActorRotation(FRotator(0, FMath::FixedTurn(R.Yaw, (float)D.Rotation().Yaw, Speed * Dt), 0));
}

void ADsFighter::Tick(float Dt)
{
	Super::Tick(Dt); if (Mate.IsValid() && GetWorld()->GetTimeSeconds() > MateTill) Part(); Advance(Dt); ParriedFor = FMath::Max(0.f, ParriedFor - Dt); if (const bool bG = Guarding(); bG != bGuardTold) { bGuardTold = bG; Announce(bG ? 7 : 8); }
	if (const int32 Row = bDead || Cur < 0 ? 0 : Ds::NoiseRow(Chr, Chr[0] == 'c' ? Cur : Cur % 10000, Now())) { const FVector2f Q = Ds::NoiseSize(Row); if (Q.X > 0) Noise(GetActorLocation() - FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), Q.X * Loud(), Q.Y, Row); }
	{

		float Want[2] = {0, 0}; bool bLifted = bLift; for (const FDsLayer& A : Layers) bLifted |= A.bLift && A.W > 0.5f;
		const UCharacterMovementComponent* Cm = GetCharacterMovement();
		if (!bDead && !bLifted && Cm && Cm->IsMovingOnGround() && GetMesh()->DoesSocketExist(TEXT("l_foot")))
		{
			const double Bottom = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			FCollisionQueryParams Q(TEXT("DsFeet"), false, this); for (const TWeakObjectPtr<ADsFighter>& F : All()) if (F.IsValid() && FVector::DistSquared(F->GetActorLocation(), GetActorLocation()) < 2000.0 * 2000.0) Q.AddIgnoredActor(F.Get());
			const TCHAR* Fb[2] = {TEXT("l_foot"), TEXT("r_foot")};
			for (int k = 0; k < 2; ++k)
			{
				const FVector P = GetMesh()->GetSocketLocation(Fb[k]); FHitResult H;
				if (ADsField::Feet(GetWorld(), H, FVector(P.X, P.Y, Bottom + 20), FVector(P.X, P.Y, Bottom - 45), Q) && H.ImpactNormal.Z > 0.7)
					Want[k] = FMath::Clamp(float(Bottom - H.ImpactPoint.Z), 0.f, 40.f);
			}
		}
		for (int k = 0; k < 2; ++k) FootDrop[k] = FMath::FInterpTo(FootDrop[k], Want[k], Dt, 14.f);
		HipDrop = FMath::Max(FootDrop[0], FootDrop[1]);
	}
	if (Upper.Seq) { const double N = Upper.Seq->GetPlayLength(); Upper.T = bUpOnce ? FMath::Min(Upper.T + Dt, N) : FMath::Fmod(Upper.T + Dt, N); }
	ShownHp = ShownHp > Hp && GetWorld()->GetTimeSeconds() - LastHurt > 0.8f ? FMath::Max(Hp, ShownHp - HpMax * 0.6f * Dt) : FMath::Max(ShownHp, Hp);
	if (bBusy && !bDead && Ended()) { bBusy = false; MoveEnded(); }

	Body(Dt); DsGive::Tick(this, Dt); ClothParts(Dt);
	if (bDead && !bLimp && CanLimp() && (LimpAt >= 0 ? Now() >= LimpAt || Ended() : (DeadT += Dt) > FMath::Clamp(CurLen() * 0.35f, 0.25f, 0.9f))) Limp();
}

void ADsFighter::Join(ADsFighter* With, double For)
{
	Part(); Mate = With; MateTill = GetWorld()->GetTimeSeconds() + For; GetCapsuleComponent()->IgnoreActorWhenMoving(With, true); ShoveT = 0;
}

void ADsFighter::Part()
{
	if (ADsFighter* M = Mate.Get()) GetCapsuleComponent()->IgnoreActorWhenMoving(M, false);
	Mate = nullptr;
}

void ADsFighter::Limp()
{
	bLimp = true; USkeletalMeshComponent* M = GetMesh();

	if (UPhysicsAsset* PA = DsRagdoll::Build(Chr, M)) M->SetPhysicsAsset(PA, true);
	if (!M->GetPhysicsAsset()) return;
	GetCharacterMovement()->StopMovementImmediately(); GetCharacterMovement()->DisableMovement(); GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	M->SetCollisionObjectType(ECC_PhysicsBody); M->SetCollisionResponseToAllChannels(ECR_Ignore); M->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block); M->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block); M->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
	M->SetAllBodiesSimulatePhysics(true); M->SetPhysicsBlendWeight(1); for (FBodyInstance* B : M->Bodies) if (B) { B->LinearDamping = 0.3f; B->AngularDamping = 2.5f; B->UpdateDampingProperties(); B->SetMaxDepenetrationVelocity(150); } M->WakeAllRigidBodies();
}

bool ADsFighter::Guarding() const
{
	if (bGuard) return true;

	return !IsPlayerControlled() && Chr.StartsWith(TEXT("c")) && Mv && FDsMove::In(Mv->Guard, Now());
}

float ADsFighter::GuardRepel() const
{

	if (bPerson) if (const FDsPerson* P = Ds::Person(Ent, this)) { const FDsWep* L = Ds::Wep.Find(P->Left); return L ? L->GRep : 0; }
	const ADsEnemy* E = Cast<ADsEnemy>(this); if (!E || !E->Info) return 0;
	const TMap<int32, FDsBeh>* Beh = Ds::NBeh.Find(E->Info->Var); const FDsBeh* H = Beh ? Beh->Find(500) : nullptr; if (!H) { Beh = Ds::NBeh.Find(E->Info->Var / 1000 * 1000); H = Beh ? Beh->Find(500) : nullptr; }
	const FDsAtk* A = H && H->Ref == 0 ? Ds::Atk.Find(H->Atk) : nullptr; return A ? A->RDef : 0;
}

bool ADsFighter::StanceBroken(float H)
{

	const ADsEnemy* E = Cast<ADsEnemy>(this); const FDsNpc* N = E ? E->Info : nullptr; if (!N || N->Poise <= 0) return true;
	const float T = GetWorld()->GetTimeSeconds(); if (PoiseHit > 0 && N->PoiseUp > 0) { if (N->PoiseT <= 0) PoiseHit = 0; else if (T >= PoiseAt) { const int32 Times = 1 + int32((T - PoiseAt) / N->PoiseT); PoiseHit = FMath::Max(0.f, PoiseHit - Times * N->PoiseUp); PoiseAt += Times * N->PoiseT; } } if (PoiseHit <= 0 && T >= PoiseAt) PoiseAt = T + N->PoiseT;
	PoiseHit += FMath::Max(0.f, H); if (PoiseHit < N->Poise) return false;
	PoiseHit = 0; return true;
}

void ADsFighter::Enchant(FDsBlow& B) const
{

	const ADsEnemy* E = Cast<ADsEnemy>(this); if (!E || !E->Info || B.bShot || B.Phys <= 0) return;
	for (const int32 Id : E->Info->Sp) if (const FDsSp* P = Ds::Sp.Find(Id)) { B.Phys += P->Phys; B.Mag += P->Mag; B.Fire += P->Fire; }
}
