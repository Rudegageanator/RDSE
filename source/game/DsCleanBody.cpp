#include "DsCleanBody.h"
#include "DsCleanLib.h"
#include "DsCleanUV.h"
#include "DsData.h"
#include "Animation/AnimationPoseData.h"
#include "Animation/AnimCurveTypes.h"
#include "Animation/AttributesRuntime.h"
#include "Animation/MorphTarget.h"
#include "Animation/SkeletalMeshActor.h"
#include "Animation/Skeleton.h"
#include "Async/Async.h"
#include "Async/MappedFileHandle.h"
#include "BoneContainer.h"
#include "BonePose.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkinnedAssetCommon.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformFileManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/ScopeRWLock.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "ReferenceSkeleton.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "UObject/Package.h"

struct FDsBodyMove { FString Name; float Fps = 30; uint32 N = 0, Size = 0; uint64 At = 0; TArray<uint8> D; TAtomic<bool> bIn{ false }; };
struct FDsBodyShape { FString Name; TArray<FString> Slots, Morphs; TArray<uint16> Bones; FBox3f Box; TArray<float> Q; uint64 At = 0, Size = 0; };
struct FDsBodyFile
{
	FString Path, Name; uint32 Data = 0; TArray<FName> Bone; TArray<int32> Up; TArray<FTransform> Rest; TArray<FDsBodyShape> Shapes; TIndirectArray<FDsBodyMove> Moves; USkeleton* Skel = nullptr;
	FRWLock Lock; TMap<FObjectKey, TSharedPtr<TArray<int32>>> Maps;

	TSharedPtr<TArray<int32>> Map(const USkeleton* S)
	{
		const FObjectKey K(S); { FReadScopeLock L(Lock); if (const auto* M = Maps.Find(K)) return *M; }
		TSharedPtr<TArray<int32>> M = MakeShared<TArray<int32>>(); for (const FName& N : Bone) M->Add(S ? S->GetReferenceSkeleton().FindBoneIndex(N) : INDEX_NONE); FWriteScopeLock L(Lock); return Maps.Add(K, M);
	}

	TArray64<uint8> All; TAtomic<bool> bAll{ false }, bAsked{ false };

	TUniquePtr<IMappedFileHandle> Laid; TUniquePtr<IMappedFileRegion> Lie; const uint8* Base = nullptr;
	static void Ahead(const TSharedPtr<FDsBodyFile>& B)
	{
		if (!B->Moves.Num() || B->bAsked.Exchange(true)) return;
		Async(EAsyncExecution::ThreadPool, [B] { const int64 From = B->Moves[0].At, To = B->Moves.Last().At + B->Moves.Last().Size; TUniquePtr<FArchive> A(IFileManager::Get().CreateFileReader(*B->Path)); if (!A) return; A->Seek(B->Data + From);
			FOpenMappedResult Op = FPlatformFileManager::Get().GetPlatformFile().OpenMappedEx(*B->Path); if (Op.HasValue()) { B->Laid = Op.StealValue(); if (B->Laid) B->Lie.Reset(B->Laid->MapRegion(B->Data + From, To - From)); }
			if (B->Lie && B->Lie->GetMappedPtr() && B->Lie->GetMappedSize() >= To - From) { B->Base = B->Lie->GetMappedPtr(); TArray<uint8> Q; Q.SetNumUninitialized(1 << 20); for (int64 P = From; P < To && !A->IsError(); P += Q.Num()) A->Serialize(Q.GetData(), FMath::Min<int64>(Q.Num(), To - P));   }
			else { B->All.SetNumUninitialized(To - From); A->Serialize(B->All.GetData(), To - From); B->Base = B->All.GetData(); }
			if (!A->IsError()) B->bAll = true; });
	}

	const uint8* In(int32 I)
	{
		FDsBodyMove& M = Moves[I]; if (bAll) return Base + (M.At - Moves[0].At); if (M.bIn) return M.D.GetData(); FWriteScopeLock L(Lock); if (M.bIn) return M.D.GetData();
		TUniquePtr<FArchive> A(IFileManager::Get().CreateFileReader(*Path)); M.D.SetNumZeroed(M.Size); if (A) { A->Seek(Data + M.At); A->Serialize(M.D.GetData(), M.Size); } M.bIn = true; return M.D.GetData();
	}
};

namespace
{
	TMap<FString, TSharedPtr<FDsBodyFile>> GFiles;   TMap<FString, TPair<TSharedPtr<FDsBodyFile>, int32>> GOurs;
	FString Word(FArchive& R) { uint16 N = 0; R << N; TArray<ANSICHAR> B; B.SetNumZeroed(N + 1); R.Serialize(B.GetData(), N); return FString(B.GetData()); }
	uint32 Num(FArchive& R) { uint32 N = 0; R << N; return N; }
	FString Folder()
	{
		FString F; if (FParse::Value(FCommandLine::Get(), TEXT("CleanBody="), F)) return F;
		const FString Inst = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Clean"));
		TArray<FString> L; IFileManager::Get().FindFiles(L, *(Inst / TEXT("*.dsb")), true, false); if (L.Num()) return Inst;
		return FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("../clean/out/body"));
	}

	TSharedPtr<FDsBodyFile> Open(const FString& File)
	{
		TUniquePtr<FArchive> Ar(IFileManager::Get().CreateFileReader(*File)); char Mg[4] = {}; if (Ar) Ar->Serialize(Mg, 4); if (!Ar || FMemory::Memcmp(Mg, "DSB1", 4)) return nullptr;
		FArchive& F = *Ar; const uint32 Nb = Num(F), Nm = Num(F), Nc = Num(F), Ver = Num(F), Hd = Num(F); if (Ver != 1) return nullptr; TArray<uint8> H; H.SetNumUninitialized(Hd - 24); F.Serialize(H.GetData(), H.Num()); FMemoryReader R(H);
		TSharedPtr<FDsBodyFile> B = MakeShared<FDsBodyFile>(); B->Path = File; B->Name = FPaths::GetBaseFilename(File).ToLower(); B->Data = Hd;
		for (uint32 i = 0; i < Nb; ++i) { B->Bone.Add(FName(*Word(R))); int32 P; R << P; float V[10]; R.Serialize(V, 40); B->Up.Add(P); B->Rest.Add(FTransform(FQuat(V[0], V[1], V[2], V[3]).GetNormalized(), FVector(V[4], V[5], V[6]), FVector(V[7], V[8], V[9]))); }
		for (uint32 i = 0; i < Nm; ++i)
		{
			FDsBodyShape& S = B->Shapes.AddDefaulted_GetRef(); S.Name = Word(R); uint32 N = Num(R); while (N--) S.Slots.Add(Word(R)); N = Num(R); S.Bones.SetNumUninitialized(N); R.Serialize(S.Bones.GetData(), N * 2);
			float X[6]; R.Serialize(X, 24); S.Box = FBox3f(FVector3f(X[0], X[1], X[2]), FVector3f(X[3], X[4], X[5])); N = Num(R); S.Q.SetNumUninitialized(N); R.Serialize(S.Q.GetData(), N * 4); N = Num(R); while (N--) S.Morphs.Add(Word(R)); R << S.At << S.Size;
		}
		for (uint32 i = 0; i < Nc; ++i) { FDsBodyMove* M = new FDsBodyMove(); B->Moves.Add(M); M->Name = Word(R); R << M->Fps; M->N = Num(R); R << M->At; M->Size = Num(R); }
		return B;
	}

	FString Fold(const FDsBodyFile& B) { FString L, R; return B.Name.Split(TEXT("__"), &L, &R) ? L : B.Name; }
	FString PathOf(const FDsBodyFile& B, const FString& Name) { const FString F = Fold(B); return FString(TEXT("/Game/Ds/")) + (F.Len() > 1 && F[0] == 'o' && FChar::IsDigit(F[1]) ? TEXT("obj/") : TEXT("")) + F + TEXT("/dsclean/") + Name + TEXT(".") + Name; }
	UPackage* Pack(const FDsBodyFile& B, const FString& Name) { UPackage* P = CreatePackage(*FPackageName::ObjectPathToPackageName(PathOf(B, Name))); P->SetFlags(RF_Transient); P->AddToRoot(); return P; }

	void Bones(FReferenceSkeleton& S, const FDsBodyFile& B, const TArray<uint16>* Only)
	{
		TArray<int32> At; At.Init(INDEX_NONE, B.Bone.Num()); FReferenceSkeletonModifier M(S, nullptr); int32 K = 0;
		for (int32 i = 0; i < B.Bone.Num(); ++i) { if (Only && !Only->Contains((uint16)i)) continue; At[i] = K++; M.Add(FMeshBoneInfo(B.Bone[i], B.Bone[i].ToString(), B.Up[i] >= 0 ? At[B.Up[i]] : INDEX_NONE), B.Rest[i]); }
	}
	USkeleton* Skeleton(FDsBodyFile& B)
	{
		if (B.Skel) return B.Skel; USkeletalMesh* All = NewObject<USkeletalMesh>(GetTransientPackage()); { FReferenceSkeleton S; Bones(S, B, nullptr); All->SetRefSkeleton(S); }
		B.Skel = NewObject<USkeleton>(Pack(B, B.Name + TEXT("_Skeleton")), FName(*(B.Name + TEXT("_Skeleton"))), RF_Public); B.Skel->AddToRoot(); B.Skel->MergeAllBonesToBoneTree(All, false); return B.Skel;
	}
	template<class T> const T* Take(const uint8*& P, int64 N) { const T* R = (const T*)P; P += N * sizeof(T); return R; }
	constexpr int32 MostBones = 256;
	struct FParts { TArray<FVector3f> Pos, Nor; TArray<FVector4f> Tan; TArray<FVector2f> Uv; TArray<uint8> Bi, Bw; TArray<uint32> Ix; };
	bool Split(FParts& O, FSkeletalMeshLODRenderData& L, const FVector3f* Pos, const FVector3f* Nor, const float* Tan, const FVector2f* Uv, const uint16* Bi, const uint8* Bw, const uint32* Ix)
	{
		if (!L.RenderSections.ContainsByPredicate([](const FSkelMeshRenderSection& R) { return R.BoneMap.Num() > MostBones; })) return false;
		struct FOld { uint16 MaterialIndex; uint32 BaseIndex, NumTriangles; TArray<FBoneIndexType> BoneMap; }; TArray<FOld> Was; for (const FSkelMeshRenderSection& R : L.RenderSections) Was.Add({ R.MaterialIndex, R.BaseIndex, R.NumTriangles, R.BoneMap }); L.RenderSections.Empty();
		for (const FOld& R : Was)
		{
			struct FGroup { TMap<uint16, uint8> Bone; TArray<uint32> Tri; }; TArray<FGroup> Gs;
			for (uint32 t = 0; t < R.NumTriangles; ++t)
			{
				TArray<uint16, TInlineAllocator<12>> Need; for (int32 c = 0; c < 3; ++c) { const uint32 V = Ix[R.BaseIndex + t * 3 + c]; for (int32 k = 0; k < 4; ++k) if (Bw[V * 4 + k]) Need.AddUnique(Bi[V * 4 + k]); }
				int32 At = INDEX_NONE; for (int32 g = 0; g < Gs.Num() && At < 0; ++g) { int32 New = 0; for (uint16 B : Need) New += !Gs[g].Bone.Contains(B); if (!New) At = g; }
				for (int32 g = 0; g < Gs.Num() && At < 0; ++g) { int32 New = 0; for (uint16 B : Need) New += !Gs[g].Bone.Contains(B); if (Gs[g].Bone.Num() + New <= MostBones) At = g; }
				if (At < 0) At = Gs.AddDefaulted(); for (uint16 B : Need) if (!Gs[At].Bone.Contains(B)) Gs[At].Bone.Add(B, (uint8)Gs[At].Bone.Num()); Gs[At].Tri.Add(t);
			}
			for (const FGroup& G : Gs)
			{
				FSkelMeshRenderSection& N = L.RenderSections.AddDefaulted_GetRef(); N.MaterialIndex = R.MaterialIndex; N.BaseIndex = O.Ix.Num(); N.NumTriangles = G.Tri.Num(); N.BaseVertexIndex = O.Pos.Num(); N.MaxBoneInfluences = 4; N.bCastShadow = true; N.bVisibleInRayTracing = true;
				N.BoneMap.SetNumZeroed(G.Bone.Num()); for (const auto& B : G.Bone) N.BoneMap[B.Value] = R.BoneMap[B.Key]; TMap<uint32, uint32> To;
				for (uint32 t : G.Tri) for (int32 c = 0; c < 3; ++c)
				{
					const uint32 V = Ix[R.BaseIndex + t * 3 + c]; uint32* I = To.Find(V);
					if (!I) { I = &To.Add(V, O.Pos.Num()); O.Pos.Add(Pos[V]); O.Nor.Add(Nor[V]); { const float* F = Tan + V * 4; O.Tan.Add(FVector4f(F[0], F[1], F[2], F[3])); } O.Uv.Add(Uv[V]); for (int32 k = 0; k < 4; ++k) { O.Bi.Add(Bw[V * 4 + k] ? G.Bone[Bi[V * 4 + k]] : 0); O.Bw.Add(Bw[V * 4 + k]); } }
					O.Ix.Add(*I);
				}
				N.NumVertices = O.Pos.Num() - N.BaseVertexIndex;
			}
		}
		return true;
	}
	void Level(const uint8*& P, FSkeletalMeshLODRenderData& L, const FDsBodyShape& S, USkeletalMesh* Mesh, TArray<UMorphTarget*>& Morphs, int32 Lod)
	{
		const uint32* H = Take<uint32>(P, 4); uint32 V = H[0], I = H[1]; const uint32 Ns = H[2]; bool bBig = (H[3] & 1) != 0; const bool bPaint = (H[3] & 2) != 0; TArray<const uint16*> Map;
		for (uint32 s = 0; s < Ns; ++s)
		{
			const uint32* Q = Take<uint32>(P, 6); FSkelMeshRenderSection& R = L.RenderSections.AddDefaulted_GetRef(); R.MaterialIndex = (uint16)Q[0]; R.BaseIndex = Q[1]; R.NumTriangles = Q[2]; R.BaseVertexIndex = Q[3]; R.NumVertices = Q[4]; R.MaxBoneInfluences = 4; R.bCastShadow = true; R.bVisibleInRayTracing = true;
			const uint16* B = Take<uint16>(P, Q[5]); if (Q[5] & 1) P += 2; R.BoneMap.Append(B, Q[5]); for (uint32 k = 0; k < Q[5]; ++k) L.ActiveBoneIndices.AddUnique(B[k]);
		}
		const FVector3f* Pos = Take<FVector3f>(P, V); const FVector3f* Nor = Take<FVector3f>(P, V); const FVector4f* Tan = Take<FVector4f>(P, V); const FVector2f* Uv = Take<FVector2f>(P, V); const uint8* Bi = P; P += int64(V) * (bBig ? 8 : 4); const uint8* Bw = Take<uint8>(P, int64(V) * 4); const uint32* Ix = Take<uint32>(P, I);
		if (bPaint) { const uint8* C4 = Take<uint8>(P, int64(V) * 4); TArray<FColor> C; C.SetNumUninitialized(V); for (uint32 v = 0; v < V; ++v) C[v] = FColor(C4[v * 4], C4[v * 4 + 1], C4[v * 4 + 2], C4[v * 4 + 3]); L.StaticVertexBuffers.ColorVertexBuffer.InitFromColorArray(C.GetData(), V, sizeof(FColor), true); Mesh->SetHasVertexColors(true); }
		FParts Cut; if (bBig && !S.Morphs.Num() && Split(Cut, L, Pos, Nor, (const float*)Tan, Uv, (const uint16*)Bi, Bw, Ix)) { Pos = Cut.Pos.GetData(); Nor = Cut.Nor.GetData(); Tan = Cut.Tan.GetData(); Uv = Cut.Uv.GetData(); Bi = Cut.Bi.GetData(); Bw = Cut.Bw.GetData(); Ix = Cut.Ix.GetData(); V = Cut.Pos.Num(); I = Cut.Ix.Num(); bBig = false; }
		L.StaticVertexBuffers.PositionVertexBuffer.Init(TArray<FVector3f>(Pos, V), true); FStaticMeshVertexBuffer& Vb = L.StaticVertexBuffers.StaticMeshVertexBuffer; Vb.SetUseFullPrecisionUVs(true); Vb.Init(V, 1, true); TArray<FSkinWeightInfo> W; W.SetNumZeroed(V);
		for (uint32 v = 0; v < V; ++v)
		{
			const FVector3f N = Nor[v], T(Tan[v]); Vb.SetVertexTangents(v, T, FVector3f::CrossProduct(N, T) * Tan[v].W, N); Vb.SetVertexUV(v, 0, Uv[v]);
			for (int32 k = 0; k < 4; ++k) { W[v].InfluenceBones[k] = bBig ? ((const uint16*)Bi)[v * 4 + k] : Bi[v * 4 + k]; W[v].InfluenceWeights[k] = Bw[v * 4 + k] * 257; }
		}
		L.SkinWeightVertexBuffer.SetNeedsCPUAccess(true); L.SkinWeightVertexBuffer.SetMaxBoneInfluences(4); L.SkinWeightVertexBuffer.SetUse16BitBoneIndex(bBig); L.SkinWeightVertexBuffer = W;
		L.MultiSizeIndexContainer.RebuildIndexBuffer(V > 65535 ? 4 : 2, TArray<uint32>(Ix, I)); L.BuffersSize = V * 44 + I * (V > 65535 ? 4 : 2);
		const FReferenceSkeleton& Rs = Mesh->GetRefSkeleton(); for (int32 k = 0; k < L.ActiveBoneIndices.Num(); ++k) { const int32 U = Rs.GetParentIndex(L.ActiveBoneIndices[k]); if (U >= 0) L.ActiveBoneIndices.AddUnique((FBoneIndexType)U); } L.ActiveBoneIndices.Sort(); for (int32 k = 0; k < Rs.GetRawBoneNum(); ++k) L.RequiredBones.Add((FBoneIndexType)k);
		for (int32 m = 0; m < S.Morphs.Num(); ++m)
		{
			const uint32 N = *Take<uint32>(P, 1); struct FRow { uint32 V; FVector3f P, N; }; const FRow* R = Take<FRow>(P, N); TArray<FMorphTargetLODModel>& Ls = Morphs[m]->GetMorphLODModels(); while (Ls.Num() <= Lod) Ls.AddDefaulted(); FMorphTargetLODModel& O = Ls[Lod];
			O.NumBaseMeshVerts = V; O.NumVertices = N; O.Vertices.SetNum(N); TSet<int32> Se; for (uint32 k = 0; k < N; ++k) { O.Vertices[k].PositionDelta = R[k].P; O.Vertices[k].TangentZDelta = R[k].N; O.Vertices[k].SourceIdx = R[k].V; }
			for (int32 s = 0; s < L.RenderSections.Num(); ++s) { const uint32 A = L.RenderSections[s].BaseVertexIndex, Z = A + L.RenderSections[s].NumVertices; for (uint32 k = 0; k < N; ++k) if (R[k].V >= A && R[k].V < Z) { Se.Add(s); break; } } O.SectionIndices = Se.Array();
		}
	}

	void Pieces(USkeletalMesh* M)
	{
		const FSkeletalMeshLODRenderData& L = M->GetResourceForRendering()->LODRenderData[0]; const auto& Pb = L.StaticVertexBuffers.PositionVertexBuffer; TMap<int32, FBox> Bx; const TArray<FMatrix44f>& Iv = M->GetRefBasesInvMatrix();
		for (const FSkelMeshRenderSection& R : L.RenderSections) for (uint32 v = R.BaseVertexIndex; v < R.BaseVertexIndex + R.NumVertices; ++v) { const int32 I = R.BoneMap[L.SkinWeightVertexBuffer.GetBoneIndex(v, 0)]; Bx.FindOrAdd(I, FBox(ForceInit)) += FVector(Iv[I].TransformPosition(Pb.VertexPosition(v))); }
		UPhysicsAsset* PA = NewObject<UPhysicsAsset>(M, NAME_None); for (const auto& P : Bx)
		{
			USkeletalBodySetup* S = NewObject<USkeletalBodySetup>(PA); S->BoneName = M->GetRefSkeleton().GetBoneName(P.Key); S->PhysicsType = PhysType_Default; S->CollisionTraceFlag = CTF_UseSimpleAsComplex; const FVector Z = (P.Value.GetSize() * 0.9).ComponentMax(FVector(1)); FKBoxElem E(Z.X, Z.Y, Z.Z); E.Center = P.Value.GetCenter(); S->AggGeom.BoxElems.Add(E); PA->SkeletalBodySetups.Add(S);
		}
		PA->UpdateBodySetupIndexMap(); PA->UpdateBoundsBodiesArray(); M->SetPhysicsAsset(PA);
	}
	USkeletalMesh* Body(const TSharedPtr<FDsBodyFile>& B, int32 At)
	{
		const double T0 = FPlatformTime::Seconds(); const FDsBodyShape& S = B->Shapes[At]; TArray<uint8> D; TUniquePtr<FArchive> A(IFileManager::Get().CreateFileReader(*B->Path)); if (!A) return nullptr; D.SetNumUninitialized(S.Size); A->Seek(B->Data + S.At); A->Serialize(D.GetData(), D.Num()); const uint8* P = D.GetData();
		USkeleton* Sk = Skeleton(*B); USkeletalMesh* M = NewObject<USkeletalMesh>(Pack(*B, S.Name), FName(*S.Name), RF_Public); M->AddToRoot(); { FReferenceSkeleton R; Bones(R, *B, &S.Bones); M->SetRefSkeleton(R); } M->SetSkeleton(Sk); M->CalculateInvRefMatrices(); M->NeverStream = true;
		TArray<FSkeletalMaterial> Ms; for (const FString& N : S.Slots) { const FString Mp = TEXT("/Game/Ds/MI/") + N + TEXT(".") + N; UMaterialInterface* Mi = FPackageName::DoesPackageExist(TEXT("/Game/Ds/MI/") + N) ? LoadObject<UMaterialInterface>(nullptr, *Mp, nullptr, LOAD_NoWarn | LOAD_Quiet) : DsCleanLib::Surface(Mp); Ms.Add(FSkeletalMaterial(Mi, FName(*N), FName(*N))); } M->SetMaterials(Ms);
		M->SetImportedBounds(FBoxSphereBounds(FBox(FVector(S.Box.Min), FVector(S.Box.Max)))); TArray<UMorphTarget*> Mo; for (const FString& N : S.Morphs) Mo.Add(NewObject<UMorphTarget>(M, FName(*N)));
		M->AllocateResourceForRendering(); FSkeletalMeshRenderData* Rd = M->GetResourceForRendering(); const float Rad = M->GetBounds().SphereRadius / 100; int32 Tri = 0;
		for (int32 l = 0; l < S.Q.Num(); ++l)
		{
			FSkeletalMeshLODInfo& I = M->AddLODInfo(); I.ScreenSize = FPerPlatformFloat(l ? S.Q[l] * Rad : 1.f); I.LODHysteresis = 0.02f * I.ScreenSize.Default; I.bAllowCPUAccess = true; I.MorphTargetPositionErrorTolerance = 0.5f;
			FSkeletalMeshLODRenderData* L = new FSkeletalMeshLODRenderData(); Rd->LODRenderData.Add(L); Level(P, *L, S, M, Mo, l); if (!l) for (const auto& R : L->RenderSections) Tri += R.NumTriangles;
		}
		{
			TArray<FSkeletalMaterial> Mx = M->GetMaterials(); for (FSkeletalMaterial& X : Mx) X.UVChannelData = FMeshUVChannelInfo(0.f);
			for (int32 l = Rd->LODRenderData.Num() - 1; l >= 0; --l) { const FSkeletalMeshLODRenderData& L = Rd->LODRenderData[l]; const FRawStaticIndexBuffer16or32Interface* Ix = L.MultiSizeIndexContainer.GetIndexBuffer(); if (!Ix) continue; const int32 Ni = Ix->Num(); for (const FSkelMeshRenderSection& Sc : L.RenderSections) if (Mx.IsValidIndex(Sc.MaterialIndex) && Sc.NumTriangles) Mx[Sc.MaterialIndex].UVChannelData = DsCleanUV::Measure(L.StaticVertexBuffers.PositionVertexBuffer, L.StaticVertexBuffers.StaticMeshVertexBuffer, [Ix, Ni](int32 i) { return i < Ni ? Ix->Get(i) : MAX_uint32; }, Sc.BaseIndex, Sc.NumTriangles); }
			M->SetMaterials(Mx); static int32 Told = 0; for (const FSkeletalMaterial& X : Mx) if (X.UVChannelData.LocalUVDensities[0] < 1 && ++Told <= 12) UE_LOG(LogTemp, Warning, TEXT("Ds: CLEANBODY %s: the picture of %s has no size on the body (%.3f), it will stay coarse"), *S.Name, *X.MaterialSlotName.ToString(), X.UVChannelData.LocalUVDensities[0]);
		}
		Rd->NumInlinedLODs = Rd->NumNonOptionalLODs = (uint8)S.Q.Num(); for (UMorphTarget* X : Mo) if (X->HasValidData()) { X->BaseSkelMesh = M; M->GetMorphTargets().Add(X); } M->InitMorphTargets(); if (B->Name.EndsWith(TEXT("_broken"))) Pieces(M); M->InitResources();
		UE_LOG(LogTemp, Display, TEXT("Ds: CLEANBODY %s/%s: %d bones, %d triangles, %d steps, %d shapes of the face, %.1f ms"), *B->Name, *S.Name, S.Bones.Num(), Tri, S.Q.Num(), M->GetMorphTargets().Num(), (FPlatformTime::Seconds() - T0) * 1000); return M;
	}
	UDsCleanClip* Clip(const TSharedPtr<FDsBodyFile>& B, int32 At)
	{
		const FDsBodyMove& M = B->Moves[At]; UDsCleanClip* C = NewObject<UDsCleanClip>(Pack(*B, M.Name), FName(*M.Name), RF_Public); C->File = B; C->At = At; C->Num = (int32)M.N; C->Fps = M.Fps; C->Len = M.N > 1 ? (M.N - 1) / M.Fps : 1 / M.Fps; FString L, R; const TSharedPtr<FDsBodyFile>* Of = B->Name.Split(TEXT("__"), &L, &R) ? GFiles.Find(R) : nullptr;   C->SetSkeleton(Skeleton(Of ? **Of : *B)); FDsBodyFile::Ahead(B); return C;
	}
	void Scan()
	{
		static bool bDone = false; if (bDone) return; bDone = true; const double T0 = FPlatformTime::Seconds(); TArray<FString> L; const FString Dir = Folder(); IFileManager::Get().FindFiles(L, *(Dir / TEXT("*.dsb")), true, false); int32 Nm = 0, Nc = 0;
		for (const FString& F : L) if (TSharedPtr<FDsBodyFile> B = Open(Dir / F))
		{
			GFiles.Add(B->Name, B); const FString K = Fold(*B); Nm += B->Shapes.Num(); Nc += B->Moves.Num();
			for (int32 i = 0; i < B->Shapes.Num(); ++i) GOurs.Add(K + TEXT("/") + B->Shapes[i].Name.ToLower(), { B, i }); for (int32 i = 0; i < B->Moves.Num(); ++i) GOurs.Add(K + TEXT("/") + B->Moves[i].Name.ToLower(), { B, -1 - i });
		}
		UE_LOG(LogTemp, Display, TEXT("Ds: CLEANBODY %d files with %d bodies and pieces, %d moves, read in %.1f ms"), GFiles.Num(), Nm, Nc, (FPlatformTime::Seconds() - T0) * 1000);
	}
	UObject* MakeOurs(const FString& Key)
	{
		const auto* O = GOurs.Find(Key); if (!O) return nullptr; const FString& N = O->Value >= 0 ? O->Key->Shapes[O->Value].Name : O->Key->Moves[-1 - O->Value].Name;
		if (UObject* X = StaticFindObject(UObject::StaticClass(), nullptr, *PathOf(*O->Key, N))) return X; return O->Value >= 0 ? (UObject*)Body(O->Key, O->Value) : (UObject*)Clip(O->Key, -1 - O->Value);
	}

	struct FReader
	{
		const uint16* L[5]; int32 C[5]; const int16* Qs; const float* Ps; const uint8* F; int32 Row, A = 0, Z = 0; float W = 0;
		FReader(const uint8* D, int32 N, double At)
		{
			const uint16* H = (const uint16*)D; const uint8* P = D + 12; int32 S = 0; for (int32 k = 0; k < 5; ++k) { C[k] = H[k]; L[k] = (const uint16*)P; P += C[k] * 2; S += C[k]; } if (S & 1) P += 2;
			Qs = (const int16*)P; P += C[1] * 8; Ps = (const float*)P; P += C[3] * 12; F = P; Row = C[0] * 8 + C[2] * 12 + C[4] * 12; const double X = FMath::Clamp(At, 0.0, double(N - 1)); A = FMath::FloorToInt32(X); Z = FMath::Min(A + 1, N - 1); W = float(X - A);
		}
		static FQuat Q(const int16* V) { return FQuat(V[0] / 32767.0, V[1] / 32767.0, V[2] / 32767.0, V[3] / 32767.0); }
		static FVector V3(const float* V) { return FVector(V[0], V[1], V[2]); }
		FQuat Turn(int32 i) const { const FQuat X = Q((const int16*)(F + int64(Row) * A) + i * 4), Y = Q((const int16*)(F + int64(Row) * Z) + i * 4); FQuat R = FQuat::FastLerp(X, Y, W); R.Normalize(); return R; }
		FQuat Still(int32 i) const { return Q(Qs + i * 4).GetNormalized(); }
		FVector Lie(int32 Off, int32 i) const { return FMath::Lerp(V3((const float*)(F + int64(Row) * A + Off) + i * 3), V3((const float*)(F + int64(Row) * Z + Off) + i * 3), W); }
		FVector Go(int32 i) const { return Lie(C[0] * 8, i); }
		FVector Size(int32 i) const { return Lie(C[0] * 8 + C[2] * 12, i); }
	};
}

void UDsCleanClip::GetAnimationPose(FAnimationPoseData& Out, const FAnimExtractContext& X) const
{
	FCompactPose& P = Out.GetPose(); P.ResetToRefPose(); if (!File) return; const FBoneContainer& BC = P.GetBoneContainer(); const FReader R(File->In(At), Num, X.CurrentTime * Fps);
	TSharedPtr<TArray<int32>> Map; if (BC.GetSkeletonAsset() != File->Skel) Map = File->Map(BC.GetSkeletonAsset());
	auto Ix = [&](int32 b) { const int32 S = Map ? (*Map)[b] : b; return S < 0 ? FCompactPoseBoneIndex(INDEX_NONE) : BC.GetCompactPoseIndexFromSkeletonPoseIndex(FSkeletonPoseBoneIndex(S)); };
	TArray<int32, TInlineAllocator<512>> To; const int32 N = File->Bone.Num(); To.SetNumUninitialized(N); for (int32 b = 0; b < N; ++b) { const FCompactPoseBoneIndex I = Ix(b); To[b] = I.GetInt(); if (I.GetInt() >= 0) P[I] = File->Rest[b]; }
	for (int32 i = 0; i < R.C[0]; ++i) if (const int32 I = To[R.L[0][i]]; I >= 0) P[FCompactPoseBoneIndex(I)].SetRotation(R.Turn(i));
	for (int32 i = 0; i < R.C[1]; ++i) if (const int32 I = To[R.L[1][i]]; I >= 0) P[FCompactPoseBoneIndex(I)].SetRotation(R.Still(i));
	for (int32 i = 0; i < R.C[2]; ++i) if (const int32 I = To[R.L[2][i]]; I >= 0) P[FCompactPoseBoneIndex(I)].SetTranslation(R.Go(i));
	for (int32 i = 0; i < R.C[3]; ++i) if (const int32 I = To[R.L[3][i]]; I >= 0) P[FCompactPoseBoneIndex(I)].SetTranslation(FReader::V3(R.Ps + i * 3));
	for (int32 i = 0; i < R.C[4]; ++i) if (const int32 I = To[R.L[4][i]]; I >= 0) P[FCompactPoseBoneIndex(I)].SetScale3D(R.Size(i));
}

FTransform UDsCleanClip::Root(double T) const
{
	if (!File) return FTransform::Identity; FTransform O = File->Rest[0]; const FReader R(File->In(At), Num, T * Fps);
	if (R.C[0] && !R.L[0][0]) O.SetRotation(R.Turn(0)); if (R.C[1] && !R.L[1][0]) O.SetRotation(R.Still(0)); if (R.C[2] && !R.L[2][0]) O.SetTranslation(R.Go(0)); if (R.C[3] && !R.L[3][0]) O.SetTranslation(FReader::V3(R.Ps)); return O;
}

bool DsCleanBody::On()
{
	static const bool b = []
	{
		if (FParse::Param(FCommandLine::Get(), TEXT("CleanBodyTest"))) return false;
		if (FCString::Strifind(FCommandLine::Get(), TEXT("-CleanBody")) != nullptr) return true;
		if (FPackageName::DoesPackageExist(TEXT("/Game/Ds/c2000/c2000_moves/c2000_moves/SkeletalMeshes/c2000_moves"))) return false;
		TArray<FString> L; IFileManager::Get().FindFiles(L, *(Folder() / TEXT("*.dsb")), true, false); return L.Num() > 0;
	}();
	return b;
}
void DsCleanBody::List(TMap<FString, FSoftObjectPath>& Where)
{
	if (!On()) return; Scan(); int32 New = 0, Same = 0;
	for (const auto& O : GOurs) { const bool bBody = O.Value.Value >= 0; const FString K = (bBody ? TEXT("skeletalmesh:") : TEXT("animsequence:")) + O.Key; (Where.Contains(K) ? Same : New)++; Where.Add(K, FSoftObjectPath(PathOf(*O.Value.Key, bBody ? O.Value.Key->Shapes[O.Value.Value].Name : O.Value.Key->Moves[-1 - O.Value.Value].Name))); }
	UE_LOG(LogTemp, Display, TEXT("Ds: CLEANBODY %d in place of imported ones, %d that were not imported under this name"), Same, New);
}
TArray<FString> DsCleanBody::Moves(const FString& Folder)
{
	TArray<FString> L; if (!On()) return L; Scan(); const FString K = Folder.ToLower() + TEXT("/"); for (const auto& O : GOurs) if (O.Value.Value < 0 && O.Key.StartsWith(K)) L.Add(PathOf(*O.Value.Key, O.Value.Key->Moves[-1 - O.Value.Value].Name)); return L;
}
UObject* DsCleanBody::Make(const FString& Path)
{
	if (!On() || !Path.StartsWith(TEXT("/Game/Ds/"))) return nullptr; Scan(); TArray<FString> P; Path.ParseIntoArray(P, TEXT("/")); const int32 K = P.Num() > 3 && P[2] == TEXT("obj") ? 3 : 2; if (P.Num() <= K + 1) return nullptr;
	return MakeOurs((P[K] + TEXT("/") + FPaths::GetBaseFilename(Path)).ToLower());
}

namespace
{
	void Pose(const USkeletalMesh* M, const UAnimSequence* S, double T, TMap<FName, FTransform>& Out, double& Ms)
	{
		FMemMark Mk(FMemStack::Get()); TArray<FBoneIndexType> Rb; const FReferenceSkeleton& Rs = M->GetRefSkeleton(); for (int32 i = 0; i < Rs.GetNum(); ++i) Rb.Add((FBoneIndexType)i); FBoneContainer BC(Rb, UE::Anim::FCurveFilterSettings(), *const_cast<USkeletalMesh*>(M));
		FCompactPose P; P.SetBoneContainer(&BC); FBlendedCurve C; C.InitFrom(BC); UE::Anim::FStackAttributeContainer A; FAnimationPoseData D(P, C, A); const double T0 = FPlatformTime::Seconds(); P.ResetToRefPose(); S->GetAnimationPose(D, FAnimExtractContext(T)); Ms += (FPlatformTime::Seconds() - T0) * 1000;
		TArray<FTransform> W; W.SetNum(P.GetNumBones()); for (const FCompactPoseBoneIndex I : P.ForEachBoneIndex()) { const FCompactPoseBoneIndex U = BC.GetParentBoneIndex(I); W[I.GetInt()] = U.GetInt() >= 0 ? P[I] * W[U.GetInt()] : P[I]; Out.Add(Rs.GetBoneName(BC.MakeMeshPoseIndex(I).GetInt()), W[I.GetInt()]); }
	}
	void Check(const TArray<FString>& A, UWorld* W)
	{
		UDsFiles* Fi = UDsFiles::Get(W->GetFirstPlayerController()); if (!Fi || !A.Num()) return; Scan(); if (A[0] == TEXT("all")) { TArray<FString> K; GFiles.GetKeys(K); K.Sort(); for (const FString& N : K) Check({ N }, W); return; } const TSharedPtr<FDsBodyFile>* Bp = GFiles.Find(A[0].ToLower()); if (!Bp) { UE_LOG(LogTemp, Warning, TEXT("Ds: CLEANBODY no file %s"), *A[0]); return; } const TSharedPtr<FDsBodyFile> B = *Bp;
		USkeletalMesh* First = nullptr; USkeletalMesh* Old1 = nullptr;
		for (int32 i = 0; i < B->Shapes.Num(); ++i)
		{
			const FDsBodyShape& S = B->Shapes[i]; USkeletalMesh* O = Fi->Skin(Fold(*B), S.Name); USkeletalMesh* N = Cast<USkeletalMesh>(MakeOurs(Fold(*B) + TEXT("/") + S.Name.ToLower())); if (!O || !N) { UE_LOG(LogTemp, Display, TEXT("Ds: CLEANBODY CHECK %s: imported %d ours %d"), *S.Name, O != nullptr, N != nullptr); continue; }
			if (!First || S.Name.EndsWith(TEXT("_moves"))) { First = N; Old1 = O; } const FReferenceSkeleton &X = O->GetRefSkeleton(), &Y = N->GetRefSkeleton(); double Dp = 0, Dr = 0; int32 Miss = 0; for (int32 b = 0; b < X.GetNum(); ++b) { const int32 c = Y.FindBoneIndex(X.GetBoneName(b)); if (c < 0) { ++Miss; continue; } Dp = FMath::Max(Dp, FVector::Dist(X.GetRefBonePose()[b].GetLocation(), Y.GetRefBonePose()[c].GetLocation())); Dr = FMath::Max(Dr, (double)FMath::RadiansToDegrees(X.GetRefBonePose()[b].GetRotation().AngularDistance(Y.GetRefBonePose()[c].GetRotation()))); }
			if (O->GetMorphTargets().Num() || N->GetMorphTargets().Num())
			{
				int32 No = 0, Cmp = 0; double Wd = 0; FString Wn, Ls; TMap<FIntVector, FVector3f> Om; const auto& Po = O->GetResourceForRendering()->LODRenderData[0].StaticVertexBuffers.PositionVertexBuffer; const auto& Pn = N->GetResourceForRendering()->LODRenderData[0].StaticVertexBuffers.PositionVertexBuffer; auto Cell = [](const FVector3f& V) { return FIntVector(FMath::RoundToInt(V.X * 200), FMath::RoundToInt(V.Y * 200), FMath::RoundToInt(V.Z * 200)); };
				for (const UMorphTarget* Ma : O->GetMorphTargets())
				{
					const UMorphTarget* Mb = N->FindMorphTarget(Ma->GetFName()); if (!Mb) { ++No; Ls += TEXT(" ") + Ma->GetName(); continue; } if (++Cmp % 9) continue; Om.Reset();
					for (FMorphTargetDeltaIterator I = Ma->GetDeltaIteratorForLOD(0); !I.AtEnd(); ++I) Om.Add(Cell(Po.VertexPosition(I->SourceIdx)), I->PositionDelta); double D = 0; for (FMorphTargetDeltaIterator I = Mb->GetDeltaIteratorForLOD(0); !I.AtEnd(); ++I) if (const FVector3f* V = Om.Find(Cell(Pn.VertexPosition(I->SourceIdx)))) D = FMath::Max(D, (double)FVector3f::Dist(*V, I->PositionDelta)); if (D > Wd) { Wd = D; Wn = Ma->GetName(); }
				}
				UE_LOG(LogTemp, Display, TEXT("Ds: CLEANBODY CHECK shapes of %s: imported %d ours %d, not ours %d:%s; every ninth compared vertex by vertex, largest difference %.4f cm (%s)"), *S.Name, O->GetMorphTargets().Num(), N->GetMorphTargets().Num(), No, *Ls.Left(300), Wd, *Wn);
			}
			auto Tri = [](const USkeletalMesh* M) { FString R; for (const auto& L : M->GetResourceForRendering()->LODRenderData) { int32 T = 0; for (const auto& Q : L.RenderSections) T += Q.NumTriangles; R += FString::Printf(TEXT(" %d/%d"), T, L.GetNumVertices()); } return R; };
			TArray<FString> So, Sn; for (const auto& Q : O->GetMaterials()) So.Add(Q.MaterialSlotName.ToString().ToLower()); for (const auto& Q : N->GetMaterials()) Sn.Add(Q.MaterialSlotName.ToString().ToLower()); So.Sort(); Sn.Sort();
			UE_LOG(LogTemp, Display, TEXT("Ds: CLEANBODY CHECK %s: bones %d ours %d, missing %d, rest pose differs %.4f cm %.4f deg; triangles/vertices%s ours%s; surfaces %s; box %s ours %s"), *S.Name, X.GetNum(), Y.GetNum(), Miss, Dp, Dr, *Tri(O), *Tri(N), So == Sn ? TEXT("same") : *(FString::Join(So, TEXT(",")) + TEXT(" ours ") + FString::Join(Sn, TEXT(","))), *O->GetBounds().BoxExtent.ToCompactString(), *N->GetBounds().BoxExtent.ToCompactString());
		}
		if (!First) return; TSet<FString> Had; int32 Nc = 0, Bad = 0; double Mo = 0, Mn = 0, Wp = 0, Wr = 0; int64 Poses = 0; TArray<TPair<double, FString>> Worst; TArray<FString> Only;
		for (const auto& Q : Fi->Clips(Fold(*B)))
		{
			const UAnimSequence* O = Q.Value; if (!O || Had.Contains(O->GetName())) continue; Had.Add(O->GetName()); const UAnimSequence* N = Cast<UAnimSequence>(MakeOurs(Fold(*B) + TEXT("/") + O->GetName().ToLower())); if (!N) { Only.Add(O->GetName()); continue; } ++Nc; double Cp = 0, Cr = 0; FName Wb; if (const UDsCleanClip* Cc = Cast<UDsCleanClip>(N)) Cc->Root(0);
			const double L = FMath::Min(O->GetPlayLength(), N->GetPlayLength()); if (FMath::Abs(O->GetPlayLength() - N->GetPlayLength()) > 0.002) { Cp = 1000 + FMath::Abs(O->GetPlayLength() - N->GetPlayLength()); }
			for (int32 k = 0; k < 9; ++k) { TMap<FName, FTransform> Po, Pn; const double T = L * k / 8.3; Pose(Old1, O, T, Po, Mo); Pose(First, N, T, Pn, Mn); ++Poses; for (const auto& R : Po) if (const FTransform* U = Pn.Find(R.Key)) { const double Dp = FVector::Dist(R.Value.GetLocation(), U->GetLocation()); if (Dp > Cp) { Cp = Dp; Wb = R.Key; } Cr = FMath::Max(Cr, (double)FMath::RadiansToDegrees(R.Value.GetRotation().AngularDistance(U->GetRotation()))); } }
			{ const FTransform X = O->ExtractRootTrackTransform(FAnimExtractContext(L * 0.7), nullptr), Y = DsCleanBody::Root(N, L * 0.7); const double Dp = FVector::Dist(X.GetLocation(), Y.GetLocation()); if (Dp > Cp) { Cp = Dp; Wb = TEXT("ROOT"); } }
			if (Cp > 5 && Cp < 100000 && Nc < 9) for (int32 k = 0; k < 3; ++k) { TMap<FName, FTransform> Po, Pn; const double T = L * k * 0.5; double X = 0; Pose(Old1, O, T, Po, X); Pose(First, N, T, Pn, X); if (Po.Contains(Wb) && Pn.Contains(Wb)) UE_LOG(LogTemp, Display, TEXT("Ds: CLEANBODY CHECK look %s %s at %.2f s of %.3f / %.3f: imported %s ours %s; root moves %d lock %d, parent of it %s"), *O->GetName(), *Wb.ToString(), T, O->GetPlayLength(), N->GetPlayLength(), *Po[Wb].ToHumanReadableString().Replace(LINE_TERMINATOR, TEXT(" ")), *Pn[Wb].ToHumanReadableString().Replace(LINE_TERMINATOR, TEXT(" ")), O->bEnableRootMotion, O->bForceRootLock, *First->GetRefSkeleton().GetBoneName(FMath::Max(0, First->GetRefSkeleton().GetParentIndex(First->GetRefSkeleton().FindBoneIndex(Wb)))).ToString()); }
			Wp = FMath::Max(Wp, Cp); Wr = FMath::Max(Wr, Cr); if (Cp > 0.25) ++Bad; Worst.Add({ Cp, FString::Printf(TEXT("%s %.3f cm %.2f deg %s"), *O->GetName(), Cp, Cr, *Wb.ToString()) });
		}
		Worst.Sort([](const auto& X, const auto& Y) { return X.Key > Y.Key; }); for (int32 k = 0; k < FMath::Min(6, Worst.Num()); ++k) UE_LOG(LogTemp, Display, TEXT("Ds: CLEANBODY CHECK worst %s"), *Worst[k].Value); Only.Sort();
		UE_LOG(LogTemp, Display, TEXT("Ds: CLEANBODY CHECK %s: %d moves compared at 9 times each, %d off by more than 0.25 cm, middle one %.3f cm; a pose costs %.4f ms, ours %.4f ms; imported only %d: %s"), *A[0], Nc, Bad, Worst.Num() ? Worst[Worst.Num() / 2].Key : 0.0, Poses ? Mo / Poses : 0, Poses ? Mn / Poses : 0, Only.Num(), *FString::Join(Only, TEXT(" ")).Left(1500));
	}

	void Show(const TArray<FString>& A, UWorld* W)
	{
		static TArray<TWeakObjectPtr<AActor>> Old;   if (Old.Num() == 3 && Old[0].IsValid() && Old[1].IsValid()) { USkeletalMeshComponent* X = Cast<ASkeletalMeshActor>(Old[0].Get())->GetSkeletalMeshComponent(); const USkeletalMeshComponent* Y = Cast<ASkeletalMeshActor>(Old[1].Get())->GetSkeletalMeshComponent(); double D = 0; FName At; TArray<FName> Bn; X->GetBoneNames(Bn); for (const FName& N : Bn) if (Y->GetBoneIndex(N) >= 0) { const double E1 = FVector::Dist(X->GetSocketTransform(N, RTS_Component).GetLocation(), Y->GetSocketTransform(N, RTS_Component).GetLocation()); if (E1 > D) { D = E1; At = N; } } UE_LOG(LogTemp, Display, TEXT("Ds: CLEANBODY CHECK drawn %s: %d bones, largest difference %.3f cm at %s"), *GetNameSafe(Y->GetSkeletalMeshAsset()), Bn.Num(), D, *At.ToString()); }
		for (auto& O : Old) if (O.IsValid()) O->Destroy(); Old.Reset(); APlayerController* Pc = W->GetFirstPlayerController(); UDsFiles* Fi = UDsFiles::Get(Pc); if (A.Num() < 4 || !Fi) return; Scan(); const APawn* Pw = Pc->GetPawn(); static FVector E; static FRotator R; if (Pw && !Pw->IsHidden()) { E = Pw->GetActorLocation(); R = FRotator(0, Pw->GetActorRotation().Yaw, 0); }
		const float T = FCString::Atof(*A[3]), D = A.Num() > 4 ? FCString::Atof(*A[4]) : 350.f; const double Z = E.Z - 96; UAnimSequence* Io = nullptr; for (const auto& Q : Fi->Clips(A[0])) if (Q.Value && Q.Value->GetName().EndsWith(A[2])) Io = Q.Value;
		for (int32 k = 0; k < 2; ++k)
		{
			USkeletalMesh* M = k ? Cast<USkeletalMesh>(MakeOurs((A[0] + TEXT("/") + A[1]).ToLower())) : Fi->Skin(A[0], A[1]); UAnimSequence* S = Io; if (k && Io) S = Cast<UAnimSequence>(MakeOurs((A[0] + TEXT("/") + Io->GetName()).ToLower())); if (!M || !S) { UE_LOG(LogTemp, Warning, TEXT("Ds: CLEANBODY SHOW %d: body %d move %d"), k, M != nullptr, S != nullptr); continue; }
			FVector At = E + R.Vector() * D + FRotationMatrix(R).GetScaledAxis(EAxis::Y) * D * (k ? 0.25 : -0.25); At.Z = Z; ASkeletalMeshActor* X = W->SpawnActor<ASkeletalMeshActor>(At, R + FRotator(0, 120, 0)); USkeletalMeshComponent* C = X->GetSkeletalMeshComponent(); C->SetMobility(EComponentMobility::Movable); C->SetSkeletalMesh(M); Fi->ApplyMaterials(C); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetBoundsScale(4);
			C->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones; C->PlayAnimation(S, true); if (T >= 0) { C->SetPlayRate(0); C->SetPosition(T, false); } Old.Add(X);
		}
		ACameraActor* Cam = W->SpawnActor<ACameraActor>(E + FVector(0, 0, D * 0.12), R); Cam->GetCameraComponent()->SetFieldOfView(60); Cam->GetCameraComponent()->bConstrainAspectRatio = false; Pc->GetPawn()->SetActorHiddenInGame(true); Pc->SetViewTarget(Cam); Old.Add(Cam);
	}
	FAutoConsoleCommandWithWorldAndArgs GCheck(TEXT("DsBodyCheck"), TEXT("bones, moves and surfaces of a .dsb against the imported ones"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Check));
	FAutoConsoleCommandWithWorldAndArgs GShow(TEXT("DsBodyShow"), TEXT("imported and clean body side by side"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Show));
}
