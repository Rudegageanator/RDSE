#include "DsRagdoll.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "PhysicsEngine/PhysicsConstraintTemplate.h"
#include "PhysicsEngine/AggregateGeom.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/Package.h"

namespace
{
typedef TSharedPtr<FJsonObject> FRj;
typedef TArray<TSharedPtr<FJsonValue>> FRa;

FRj RagRoot()
{
	static FRj O; if (O) return O; FString T;
	if (FFileHelper::LoadFileToString(T, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/ragdoll.json")))) FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(T), O);
	if (!O) { UE_LOG(LogTemp, Warning, TEXT("Ds: ragdoll.json is missing")); O = MakeShared<FJsonObject>(); } return O;
}
FVector RagVec(const TSharedPtr<FJsonValue>& J)
{
	FVector R = FVector::ZeroVector; const FRa* A = nullptr; if (J.IsValid() && J->TryGetArray(A)) for (int32 i = 0; i < 3 && i < A->Num(); ++i) R[i] = (*A)[i]->AsNumber(); return R;
}
FVector RagVec(const FRj& O, const TCHAR* K) { return O.IsValid() ? RagVec(O->TryGetField(K)) : FVector::ZeroVector; }
double RagNum(const FRj& O, const TCHAR* K, double D = 0) { double V = D; return O.IsValid() && O->TryGetNumberField(K, V) ? V : D; }

FTransform RagFrame(const FRj& F) { return F.IsValid() ? FTransform(FMatrix(RagVec(F, TEXT("x")), RagVec(F, TEXT("y")), RagVec(F, TEXT("z")), RagVec(F, TEXT("o")))) : FTransform::Identity; }

FName RagBone(const FReferenceSkeleton& Ref, const FRj& B)
{
	FString N; if (B->TryGetStringField(TEXT("bone"), N) && Ref.FindBoneIndex(FName(*N)) != INDEX_NONE) return FName(*N);
	const FRa* A = nullptr; if (B->TryGetArrayField(TEXT("ancestors"), A)) for (const TSharedPtr<FJsonValue>& X : *A) { const FName F(*X->AsString()); if (Ref.FindBoneIndex(F) != INDEX_NONE) return F; }
	return NAME_None;
}

EFrictionCombineMode::Type RagCombine(int32 P) { return P == 1 ? EFrictionCombineMode::Min : P == 2 ? EFrictionCombineMode::Max : EFrictionCombineMode::Average; }
UPhysicalMaterial* RagMaterial(const FRj& B)
{
	static TMap<FString, UPhysicalMaterial*> Cache;
	const double Fr = RagNum(B, TEXT("friction"), 0.5), SFr = RagNum(B, TEXT("static_friction"), Fr), Re = RagNum(B, TEXT("restitution"));
	const int32 FC = (int32)RagNum(B, TEXT("friction_combine"), 0), RC = (int32)RagNum(B, TEXT("restitution_combine"), 0);
	const FString K = FString::Printf(TEXT("%.4f_%.4f_%.4f_%d_%d"), Fr, SFr, Re, FC, RC);
	if (UPhysicalMaterial** Found = Cache.Find(K)) return *Found;
	UPhysicalMaterial* M = NewObject<UPhysicalMaterial>(GetTransientPackage()); M->AddToRoot();
	M->Friction = Fr; M->StaticFriction = SFr; M->Restitution = Re;
	M->bOverrideFrictionCombineMode = true; M->FrictionCombineMode = RagCombine(FC); M->bOverrideRestitutionCombineMode = true; M->RestitutionCombineMode = RagCombine(RC);
	Cache.Add(K, M); return M;
}

void RagShape(FKAggregateGeom& G, const FRj& S)
{
	const FString T = S->GetStringField(TEXT("t"));
	if (T == TEXT("capsule"))
	{
		const FVector A = RagVec(S, TEXT("a")), B = RagVec(S, TEXT("b")); const double R = RagNum(S, TEXT("r")); const FVector D = B - A; const double L = D.Size();
		if (L < 0.01) { FKSphereElem E(R); E.Center = (A + B) * 0.5; G.SphereElems.Add(E); return; }
		FKSphylElem E(R, L); E.Center = (A + B) * 0.5; E.Rotation = FRotationMatrix::MakeFromZ(D / L).Rotator(); G.SphylElems.Add(E);
	}
	else if (T == TEXT("sphere")) { FKSphereElem E(RagNum(S, TEXT("r"))); E.Center = RagVec(S, TEXT("c")); G.SphereElems.Add(E); }
	else if (T == TEXT("box"))
	{
		const FVector H = RagVec(S, TEXT("half")); const FTransform F = RagFrame(S->GetObjectField(TEXT("frame")));
		FKBoxElem E(2 * H.X, 2 * H.Y, 2 * H.Z); E.Center = F.GetLocation(); E.Rotation = F.Rotator(); G.BoxElems.Add(E);
	}
	else if (T == TEXT("convex"))
	{
		const FRa* A = nullptr; if (!S->TryGetArrayField(TEXT("v"), A) || A->Num() < 4) return;
		FKConvexElem E; for (const TSharedPtr<FJsonValue>& P : *A) E.VertexData.Add(RagVec(P)); E.UpdateElemBox(); G.ConvexElems.Add(E);
	}

}

EAngularConstraintMotion RagMotion(double Half) { return Half >= 179.5 ? ACM_Free : Half <= 0.25 ? ACM_Locked : ACM_Limited; }

UPhysicsAsset* RagBuild(const FRj& Group, const FString& Key, USkeletalMeshComponent* M, const FString& File)
{
	USkeletalMesh* Mesh = M ? Cast<USkeletalMesh>(M->GetSkinnedAsset()) : nullptr; if (!Mesh || !Group.IsValid()) return nullptr;
	static TMap<FString, UPhysicsAsset*> Built;
	const FRj* G = nullptr; if (!Group->TryGetObjectField(Key, G)) return nullptr;
	FString F = File; if (F.IsEmpty()) (*G)->TryGetStringField(TEXT("default"), F);
	const FRj* Files = nullptr; const FRj* R = nullptr; if (!(*G)->TryGetObjectField(TEXT("files"), Files) || !(*Files)->TryGetObjectField(F, R)) return nullptr;
	const FString CacheKey = F + TEXT("|") + Mesh->GetPathName(); if (UPhysicsAsset** Found = Built.Find(CacheKey)) return *Found;

	const FReferenceSkeleton& Ref = Mesh->GetRefSkeleton();

	UObject* Own = M->GetWorld() && M->GetWorld()->GetGameInstance() ? (UObject*)M->GetWorld()->GetGameInstance() : (UObject*)GetTransientPackage();
	UPhysicsAsset* PA = NewObject<UPhysicsAsset>(Own, MakeUniqueObjectName(Own, UPhysicsAsset::StaticClass(), FName(*(TEXT("PA_ragdoll_") + F)))); PA->AddToRoot();
	TMap<FString, FName> BodyBone; TMap<FName, USkeletalBodySetup*> ByBone;
	const FRa* Bodies = nullptr; (*R)->TryGetArrayField(TEXT("bodies"), Bodies);
	if (Bodies) for (const TSharedPtr<FJsonValue>& BV : *Bodies)
	{
		const FRj B = BV->AsObject(); const FName Bone = RagBone(Ref, B); if (Bone.IsNone()) continue;
		BodyBone.Add(B->GetStringField(TEXT("name")), Bone);
		USkeletalBodySetup*& BS = ByBone.FindOrAdd(Bone);
		const bool bNew = BS == nullptr;
		if (bNew)
		{
			BS = NewObject<USkeletalBodySetup>(PA); BS->BoneName = Bone;
			BS->PhysicsType = RagNum(B, TEXT("motion_type"), 2) == 2 ? PhysType_Default : PhysType_Kinematic;
			BS->PhysMaterial = RagMaterial(B);
			BS->DefaultInstance.LinearDamping = RagNum(B, TEXT("lin_damp")); BS->DefaultInstance.AngularDamping = RagNum(B, TEXT("ang_damp"));
			if (RagNum(B, TEXT("gravity"), 1) == 0) BS->DefaultInstance.SetEnableGravity(false);
			PA->SkeletalBodySetups.Add(BS);
		}

		const double Mass = RagNum(B, TEXT("mass")) + (bNew ? 0.0 : (BS->DefaultInstance.bOverrideMass ? BS->DefaultInstance.GetMassOverride() : 0.0));
		if (Mass > 0) BS->DefaultInstance.SetMassOverride(Mass, true);
		const FRa* Shapes = nullptr; if (B->TryGetArrayField(TEXT("shapes"), Shapes)) for (const TSharedPtr<FJsonValue>& S : *Shapes) RagShape(BS->AggGeom, S->AsObject());
	}
	for (USkeletalBodySetup* BS : PA->SkeletalBodySetups) { BS->InvalidatePhysicsData(); BS->CreatePhysicsMeshes(); }

	const FRa* Joints = nullptr; (*R)->TryGetArrayField(TEXT("joints"), Joints);
	if (Joints) for (const TSharedPtr<FJsonValue>& JV : *Joints)
	{
		const FRj J = JV->AsObject(); const FName* C = BodyBone.Find(J->GetStringField(TEXT("child"))); const FName* P = BodyBone.Find(J->GetStringField(TEXT("parent")));
		if (!C || !P || *C == *P) continue;

		auto ToBone = [&](const FRj& B, const TCHAR* BoneKey, FName Have, const FRj& Fr) {
			FTransform T = RagFrame(Fr); FString Want; if (!B->TryGetStringField(BoneKey, Want) || FName(*Want) == Have) return T;
			const int32 W = Ref.FindBoneIndex(FName(*Want)), H = Ref.FindBoneIndex(Have); if (W == INDEX_NONE || H == INDEX_NONE) return T;
			auto CS = [&](int32 i) { FTransform X = FTransform::Identity; while (i != INDEX_NONE) { X = X * Ref.GetRefBonePose()[i]; i = Ref.GetParentIndex(i); } return X; };
			return T * CS(W) * CS(H).Inverse(); };
		UPhysicsConstraintTemplate* CT = NewObject<UPhysicsConstraintTemplate>(PA); FConstraintInstance& CI = CT->DefaultInstance;
		CI.JointName = *C; CI.ConstraintBone1 = *C; CI.ConstraintBone2 = *P;
		CI.SetRefFrame(EConstraintFrame::Frame1, ToBone(J, TEXT("child_bone"), *C, J->GetObjectField(TEXT("child_frame"))));
		CI.SetRefFrame(EConstraintFrame::Frame2, ToBone(J, TEXT("parent_bone"), *P, J->GetObjectField(TEXT("parent_frame"))));
		CI.SetLinearXLimit(LCM_Locked, 0); CI.SetLinearYLimit(LCM_Locked, 0); CI.SetLinearZLimit(LCM_Locked, 0);
		const double S1 = RagNum(J, TEXT("swing1_half")), S2 = RagNum(J, TEXT("swing2_half")), Tw = RagNum(J, TEXT("twist_half"), 180);
		CI.SetAngularSwing1Limit(RagMotion(S1), FMath::Min(S1, 180.0)); CI.SetAngularSwing2Limit(RagMotion(S2), FMath::Min(S2, 180.0)); CI.SetAngularTwistLimit(RagMotion(Tw), FMath::Min(Tw, 180.0));
		CI.SetDisableCollision(true);
#if WITH_EDITOR
		CT->SetDefaultProfile(CI);
#endif
		PA->ConstraintSetup.Add(CT);
	}
	PA->UpdateBodySetupIndexMap(); PA->UpdateBoundsBodiesArray();
	UE_LOG(LogTemp, Display, TEXT("Ds: ragdoll %s on %s: %d bodies, %d joints"), *F, *Mesh->GetName(), PA->SkeletalBodySetups.Num(), PA->ConstraintSetup.Num());
	Built.Add(CacheKey, PA); return PA;
}
}

UPhysicsAsset* DsRagdoll::Build(const FString& Chr, USkeletalMeshComponent* M, const FString& File)
{
	const FRj* G = nullptr; return RagRoot()->TryGetObjectField(TEXT("characters"), G) ? RagBuild(*G, Chr, M, File) : nullptr;
}

UPhysicsAsset* DsRagdoll::BuildProp(const FString& Prop, USkeletalMeshComponent* M, const FString& File)
{
	const FRj* G = nullptr; return RagRoot()->TryGetObjectField(TEXT("props"), G) ? RagBuild(*G, Prop, M, File) : nullptr;
}

void DsRagdoll::Limbs(const FString& Chr, USkeletalMeshComponent* M, TArray<FDsLimb>& Out)
{
	USkeletalMesh* Mesh = M ? Cast<USkeletalMesh>(M->GetSkinnedAsset()) : nullptr; const FRj* G = nullptr; const FRj* C = nullptr; const FRj* Files = nullptr; const FRj* R = nullptr; FString F; const FRa* Bodies = nullptr;
	if (!Mesh || !RagRoot()->TryGetObjectField(TEXT("characters"), G) || !(*G)->TryGetObjectField(Chr, C) || !(*C)->TryGetStringField(TEXT("default"), F) || !(*C)->TryGetObjectField(TEXT("files"), Files) || !(*Files)->TryGetObjectField(F, R) || !(*R)->TryGetArrayField(TEXT("bodies"), Bodies)) return;
	const FReferenceSkeleton& Ref = Mesh->GetRefSkeleton();
	for (const TSharedPtr<FJsonValue>& BV : *Bodies)
	{
		const FRj B = BV->AsObject(); FName Bone = RagBone(Ref, B); if (Bone.IsNone() && B->GetStringField(TEXT("bone")) == TEXT("master") && Ref.FindBoneIndex(TEXT("pelvis")) != INDEX_NONE) Bone = TEXT("pelvis"); const FRa* Sh = nullptr; if (Bone.IsNone() || !B->TryGetArrayField(TEXT("shapes"), Sh)) continue;
		const FString Nm = B->GetStringField(TEXT("name")).ToLower(); const bool bArms = Nm.Contains(TEXT("weapon")) || Nm.Contains(TEXT("wepon"));
		for (const TSharedPtr<FJsonValue>& SV : *Sh)
		{
			const FRj S = SV->AsObject(); const FString T = S->GetStringField(TEXT("t")); FDsLimb L; L.Bone = Bone; L.bArms = bArms;
			if (T == TEXT("capsule")) { L.A = RagVec(S, TEXT("a")); L.B = RagVec(S, TEXT("b")); L.R = RagNum(S, TEXT("r")); }
			else if (T == TEXT("sphere")) { L.A = L.B = RagVec(S, TEXT("c")); L.R = RagNum(S, TEXT("r")); }
			else if (T == TEXT("box")) { L.bBox = true; L.Half = RagVec(S, TEXT("half")); L.Box = RagFrame(S->GetObjectField(TEXT("frame"))); }
			else if (T == TEXT("convex"))
			{
				const FRa* Vs = nullptr; if (!S->TryGetArrayField(TEXT("v"), Vs) || Vs->Num() < 4) continue; TArray<FVector> P; for (const TSharedPtr<FJsonValue>& V : *Vs) P.Add(RagVec(V));
				auto Fit = [&P](const FQuat& Q, FBox& X) { X = FBox(ForceInit); for (const FVector& V : P) X += Q.UnrotateVector(V); const FVector E = X.GetSize(); return E.X * E.Y * E.Z; };
				FQuat Q = FQuat::Identity; FBox Bx; double Least = Fit(Q, Bx);
				for (const double Step : { 5.0, 1.0 }) for (int32 Pass = 0; Pass < 2; ++Pass) for (int32 a = 0; a < 3; ++a)
				{
					FVector Ax = FVector::ZeroVector; Ax[a] = 1; const FQuat Q0 = Q; for (int32 k = -9; k <= 9; ++k) { const FQuat T1 = Q0 * FQuat(Ax, FMath::DegreesToRadians(k * Step)); FBox X; const double V = Fit(T1, X); if (V < Least - 0.01) { Least = V; Q = T1; Bx = X; } }
				}
				L.bBox = true; L.Half = Bx.GetExtent(); L.Box = FTransform(Q, Q.RotateVector(Bx.GetCenter()));
			}
			else continue;
			Out.Add(L);
		}
	}
}
