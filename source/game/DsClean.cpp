#include "DsCleanLib.h"
#include "Algo/Reverse.h"
#include "Async/ParallelFor.h"
#include "DsCleanPic.h"
#include "DsCleanSolid.h"
#include "DsCleanSurf.h"
#include "DsCleanSurface.h"
#include "DsCleanUV.h"
#include "DsVram.h"
#include "DsMenu.h"
#include "HAL/IConsoleManager.h"
#include "RenderCommandFence.h"
#include "UObject/UObjectArray.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/Texture2D.h"
#include "Engine/VolumeTexture.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMemory.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "PhysicsEngine/BodySetup.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/MemoryReader.h"
#include "StaticMeshResources.h"
#include "Tasks/Task.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectHash.h"

template<typename T, typename T::type M> struct FDsRob { friend typename T::type DsRenderDataOf(T) { return M; } };
struct FDsRenderDataTag { typedef TUniquePtr<FStaticMeshRenderData> UStaticMesh::* type; friend type DsRenderDataOf(FDsRenderDataTag); };
PRAGMA_DISABLE_DEPRECATION_WARNINGS
template struct FDsRob<FDsRenderDataTag, &UStaticMesh::RenderData>;
PRAGMA_ENABLE_DEPRECATION_WARNINGS

namespace
{
	struct FLibShape { FString Name; TArray<int32> Slots; TArray<float> Sizes; FBox3f Box; int64 At = 0, Size = 0; TArray<uint8> Data; TStrongObjectPtr<UStaticMesh> Mesh; };
	struct FLib
	{
		FString World, File; TArray<FString> Packs; TArray<int64> PicAt, SurfAt; TArray<FString> SurfName; TArray<UTexture*> Pics; TArray<UMaterialInterface*> Surfs; TMap<uint64, UMaterialInterface*> Other;   int32 Box = -1; TArray<FLibShape> Shapes; TMap<FString, int32> Names; TArray<uint8> Head;
		TArray<TUniquePtr<FArchive>> PackFile; TArray<TPair<FString, int32>> PicNames; TMap<FString, int32> SurfNames; TMap<int32, TUniquePtr<FStaticMeshRenderData>> Done;   double Pt = 0, St = 0, Mt = 0; int32 Np = 0, Ns = 0, Nm = 0; int64 Tri = 0;
	};
	TUniquePtr<FLib> GLib, GThings, GMore;

	FString LibWord(FArchive& R) { uint16 N = 0; R << N; TArray<ANSICHAR> B; B.SetNumZeroed(N + 1); R.Serialize(B.GetData(), N); return FString(UTF8_TO_TCHAR(B.GetData())); }
	uint32 LibNum(FArchive& R) { uint32 N = 0; R << N; return N; }
	template<class T> T LibOf(FArchive& R) { T V{}; R.Serialize(&V, sizeof(T)); return V; }

	FString WorldOf(const FString& Part) { FString W = Part; while (W.Len() && FChar::IsDigit(W[W.Len() - 1])) W.LeftChopInline(1); if (W == TEXT("NexusDeep")) W = TEXT("Nexus"); return W; }

	void SkipSurf(FArchive& R) { LibWord(R); LibOf<uint8>(R); uint16 N = 0; R << N; for (uint16 i = 0; i < N; ++i) { LibWord(R); LibNum(R); } R << N; for (uint16 i = 0; i < N; ++i) { LibWord(R); LibNum(R); } R << N; for (uint16 i = 0; i < N; ++i) { LibWord(R); LibOf<FVector4f>(R); } }

	TUniquePtr<FLib> Head(const FString& W)
	{
		const double T0 = FPlatformTime::Seconds(); TUniquePtr<FLib> Up = MakeUnique<FLib>(); FLib& L = *Up; L.World = W; const FString File = DsCleanLib::Folder() / W + TEXT(".dsr"); TUniquePtr<FArchive> A(IFileManager::Get().CreateFileReader(*File, FILEREAD_Silent));
		char Mg[4] = {}; if (A) A->Serialize(Mg, 4); if (!A || FMemory::Memcmp(Mg, "DSR4", 4)) { UE_LOG(LogTemp, Warning, TEXT("Ds: CLEAN no library %s"), *File); return Up; }

		FArchive& R = *A; const uint32 Nk = LibNum(R), Nt = LibNum(R), Nm = LibNum(R), Ns = LibNum(R), Nn = LibNum(R); int64 Part0 = FMath::Min<int64>(R.TotalSize(), 64ll << 20); L.Head.SetNumUninitialized(Part0); R.Seek(0); R.Serialize(L.Head.GetData(), Part0); FMemoryReader M(L.Head); M.Seek(24);
		for (uint32 i = 0; i < Nk; ++i) L.Packs.Add(LibWord(M)); L.PackFile.SetNum(Nk);
		for (uint32 i = 0; i < Nt; ++i) { L.PicAt.Add(M.Tell()); LibWord(M); M.Seek(M.Tell() + 32); } L.Pics.SetNumZeroed(Nt);
		for (uint32 i = 0; i < Nm; ++i) { L.SurfName.Add(LibWord(M)); L.SurfAt.Add(M.Tell()); SkipSurf(M); } L.Surfs.SetNumZeroed(Nm);
		for (uint32 i = 0; i < Ns && !M.IsError(); ++i)
		{
			FLibShape& S = L.Shapes.AddDefaulted_GetRef(); S.Name = LibWord(M); S.Slots.SetNumUninitialized(LibNum(M)); M.Serialize(S.Slots.GetData(), S.Slots.Num() * 4); S.Sizes.SetNumUninitialized(LibNum(M)); M.Serialize(S.Sizes.GetData(), S.Sizes.Num() * 4);
			const FVector3f a = LibOf<FVector3f>(M), b = LibOf<FVector3f>(M); S.Box = FBox3f(a, b); S.At = LibOf<int64>(M); S.Size = LibOf<int64>(M);
		}
		L.Names.Reserve(Nn); for (uint32 i = 0; i < Nn && !M.IsError(); ++i) { const FString N = LibWord(M); L.Names.Add(N, (int32)LibNum(M)); }
		if (W == TEXT("Things") || W == TEXT("More")) { uint32 K = LibNum(M); for (uint32 i = 0; i < K && !M.IsError(); ++i) { FString N = LibWord(M); const int32 At = (int32)LibNum(M); L.PicNames.Emplace(MoveTemp(N), At); } K = LibNum(M); for (uint32 i = 0; i < K && !M.IsError(); ++i) { const FString N = LibWord(M); L.SurfNames.Add(N, (int32)LibNum(M)); } }
		if (M.IsError()) { UE_LOG(LogTemp, Warning, TEXT("Ds: CLEAN the head of %s cannot be read"), *File); return Up; }
		{ const int64 Used = M.Tell(); if (Used < L.Head.Num()) { TArray<uint8> Own(L.Head.GetData(), (int32)Used); L.Head = MoveTemp(Own); } }
		const FString Prog = DsCleanLib::Folder() / W + TEXT(".ops"); if (FPaths::FileExists(Prog)) DsCleanSurf::Programs(Prog);
		L.File = File; UE_LOG(LogTemp, Display, TEXT("Ds: CLEAN library %s: %d shapes, %d names, %d surfaces, %d pictures, head read in %.2f s"), *W, Ns, Nn, Nm, Nt, FPlatformTime::Seconds() - T0); return Up;
	}
	int32 BoxNo(const FString& Name); FString BoxOf(const FString& Part);
	FLib* Open(const FString& Part) { const FString W = WorldOf(Part); if (!GLib || GLib->World != W) { GLib = Head(W); GLib->Box = BoxNo(BoxOf(Part)); } return GLib->File.IsEmpty() ? nullptr : GLib.Get(); }

	  TMap<FString, TUniquePtr<FLib>> GLent;
	void Release(FLib& L) { for (UTexture* T : L.Pics) if (T) T->RemoveFromRoot(); for (UMaterialInterface* M : L.Surfs) if (M) M->RemoveFromRoot(); for (const auto& M : L.Other) if (M.Value) M.Value->RemoveFromRoot(); }

	UTexture* Pic(FLib& L, int32 i)
	{
		if (!L.Pics.IsValidIndex(i)) return nullptr; if (L.Pics[i]) return L.Pics[i]; const double T0 = FPlatformTime::Seconds();

		FMemoryReader M(L.Head); M.Seek(L.PicAt[i]); LibWord(M); M.Seek(M.Tell() + 28); const int32 K = (int32)LibNum(M); if (!L.Packs.IsValidIndex(K)) return nullptr;
		const FString File = DsCleanLib::Folder() / L.Packs[K] + TEXT(".dsp"); if (!L.PackFile[K]) L.PackFile[K].Reset(IFileManager::Get().CreateFileReader(*File, FILEREAD_Silent)); if (!L.PackFile[K]) { UE_LOG(LogTemp, Warning, TEXT("Ds: CLEAN %s is missing"), *File); return nullptr; }
		FString Name; M.Seek(L.PicAt[i]); L.Pics[i] = UDsCleanMips::Read(M, File, Name, 128, L.PackFile[K].Get()); ++L.Np; L.Pt += FPlatformTime::Seconds() - T0; return L.Pics[i];
	}

	struct FBox1 { FString Name; FVector O = FVector::ZeroVector, S = FVector::OneVector; TStrongObjectPtr<UVolumeTexture> A, D; bool bThere = false; }; TArray<TUniquePtr<FBox1>> GBoxes;
	FString BoxOf(const FString& Part)
	{
		static const TMap<FString, FString> Of = { { TEXT("NexusDeep"), TEXT("Nexus") }, { TEXT("Boletaria12"), TEXT("Boletaria") }, { TEXT("Boletaria14"), TEXT("Boletaria13") } }; if (const FString* B = Of.Find(Part)) return *B;
		return Part.StartsWith(TEXT("Stonefang")) ? TEXT("Stonefang21") : Part.StartsWith(TEXT("Latria")) ? TEXT("Latria31") : Part.StartsWith(TEXT("Storms")) ? TEXT("Storms41") : Part.StartsWith(TEXT("Valley")) ? TEXT("Valley51") : *Part;
	}

	UVolumeTexture* Volume(const FString& File, const FString& Name)
	{
		TArray64<uint8> B; if (!FFileHelper::LoadFileToArray(B, *File, FILEREAD_Silent) || B.Num() < 148) return nullptr; const uint32* H = (const uint32*)B.GetData(); const int32 Y = H[3], X = H[4], Z = H[6]; const uint32 F = H[32]; const int64 N = int64(X) * Y * Z; const bool bLight = F == 10; if ((!bLight && F != 28) || B.Num() < 148 + N * (bLight ? 8 : 4)) return nullptr;
		UVolumeTexture* T = UVolumeTexture::CreateTransient(X, Y, Z, bLight ? PF_FloatR11G11B10 : PF_R8G8B8A8); if (!T) return nullptr; T->SRGB = false; T->Filter = TF_Trilinear; T->AddressMode = TA_Clamp; T->NeverStream = true; FTexture2DMipMap& M = T->GetPlatformData()->Mips[0]; uint8* D = (uint8*)M.BulkData.Lock(LOCK_READ_WRITE); const uint8* Q = B.GetData() + 148;
		if (!bLight) FMemory::Memcpy(D, Q, N * 4); else ParallelFor(Z, [&](int32 z) { const int64 A = int64(X) * Y * z; const uint16* V = (const uint16*)Q + A * 4; uint32* O = (uint32*)D + A; auto E = [](uint16 h, int32 Cut) -> uint32 { return h & 0x8000 ? 0u : FMath::Min<uint32>(h + (1u << (Cut - 1)), 0x7bffu) >> Cut; };   for (int64 i = 0; i < int64(X) * Y; ++i) O[i] = E(V[i * 4], 4) | E(V[i * 4 + 1], 4) << 11 | E(V[i * 4 + 2], 5) << 22; });
		M.BulkData.Unlock(); M.BulkData.SetBulkDataFlags(BULKDATA_SingleUse); T->UpdateResource(); FString Pk, Nm; if (Name.Split(TEXT("."), &Pk, &Nm)) { T->Rename(*Nm, CreatePackage(*Pk), REN_DontCreateRedirectors | REN_NonTransactional); T->SetFlags(RF_Public); } return T;
	}
	int32 BoxNo(const FString& Name)
	{
		for (int32 i = 0; i < GBoxes.Num(); ++i) if (GBoxes[i]->Name == Name) return i; const double T0 = FPlatformTime::Seconds(); FBox1& B = *GBoxes.Add_GetRef(MakeUnique<FBox1>()); B.Name = Name; const FString F = FPaths::ProjectContentDir() / TEXT("Ds/gi") / Name; FString J; TSharedPtr<FJsonObject> O;
		if (!FFileHelper::LoadFileToString(J, *(F + TEXT(".json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(J), O) || !O) { UE_LOG(LogTemp, Warning, TEXT("Ds: CLEAN no stored light %s"), *F); return GBoxes.Num() - 1; }
		auto V = [&O](const TCHAR* K) { const TArray<TSharedPtr<FJsonValue>>* A = nullptr; return O->TryGetArrayField(K, A) && A->Num() == 3 ? FVector((*A)[0]->AsNumber(), (*A)[1]->AsNumber(), (*A)[2]->AsNumber()) : FVector::OneVector; }; B.O = V(TEXT("origin_cm")); if (Name == TEXT("Nexus") && B.O.Z > 20000) B.O.Z -= 48000;   B.S = V(TEXT("size_cm"));
		B.A.Reset(Volume(F + TEXT("_A.dds"), FString::Printf(TEXT("/Game/%s/GI/VT_gi_A.VT_gi_A"), *Name))); B.D.Reset(Volume(F + TEXT("_D.dds"), FString::Printf(TEXT("/Game/%s/GI/VT_gi_D.VT_gi_D"), *Name))); B.bThere = B.A && B.D;
		UE_LOG(LogTemp, Display, TEXT("Ds: CLEAN stored light %s: %s, %.2f s"), *Name, B.bThere ? *FString::Printf(TEXT("%d x %d x %d"), B.A->GetSizeX(), B.A->GetSizeY(), B.A->GetSizeZ()) : TEXT("not there"), FPlatformTime::Seconds() - T0); return GBoxes.Num() - 1;
	}
	void Lit(int32 Box) { if (GBoxes.IsValidIndex(Box) && GBoxes[Box]->bThere) DsCleanSurf::Light(GBoxes[Box]->O, GBoxes[Box]->S, GBoxes[Box]->A.Get(), GBoxes[Box]->D.Get(), GBoxes[Box]->Name.StartsWith(TEXT("Boletaria"))); else DsCleanSurf::Light(FVector::ZeroVector, FVector::OneVector, nullptr, nullptr); }

	FLib* TheMore();
	UMaterialInterface* Surf(FLib& L, int32 i, int32 Box = -1)
	{
		if (&L != GMore.Get() && L.SurfName.IsValidIndex(i) && !((Box < 0 || Box == L.Box) && L.Surfs[i])) if (FLib* X = TheMore()) if (const int32* k = X->SurfNames.Find(TEXT("/Game/Ds/inst/") + L.SurfName[i] + TEXT(".") + L.SurfName[i])) { UMaterialInterface* V = Surf(*X, *k, Box < 0 ? L.Box : Box); if (V) { if (&L == GThings.Get() && (Box < 0 || Box == L.Box)) L.Surfs[i] = V; return V; } }
		if (!L.Surfs.IsValidIndex(i)) return nullptr; const bool bOwn = Box < 0 || Box == L.Box; UMaterialInterface*& Got = bOwn ? L.Surfs[i] : L.Other.FindOrAdd(uint64(Box) << 32 | uint32(i)); if (Got) return Got; Lit(bOwn ? L.Box : Box);
		FMemoryReader M(L.Head); M.Seek(L.SurfAt[i]); LibWord(M); LibOf<uint8>(M); uint16 N = 0; M << N; for (uint16 k = 0; k < N; ++k) { LibWord(M); Pic(L, (int32)LibNum(M)); }
		const double T0 = FPlatformTime::Seconds(); M.Seek(L.SurfAt[i]); UMaterialInterface* Mi = DsCleanSurf::Read(M, L.Pics); ++L.Ns; L.St += FPlatformTime::Seconds() - T0; if (UDsCleanSurface* Dy = Cast<UDsCleanSurface>(Mi)) Dy->Rename(*MakeUniqueObjectName(Dy->GetOuter(), UDsCleanSurface::StaticClass(), FName(*L.SurfName[i])).ToString(), nullptr, REN_DontCreateRedirectors | REN_NonTransactional);   if (bOwn) L.Surfs[i] = Mi; else L.Other.Add(uint64(Box) << 32 | uint32(i), Mi); return Mi;
	}

	bool LibStep(const uint8*& P, const uint8* End, FStaticMeshLODResources& O, bool bCpu, int64& Tri)
	{
		const uint32* H = (const uint32*)P; const uint32 V = H[0], I = H[1], Ns = H[2], Marks = H[3]; P += 40; const uint32* Sc = (const uint32*)P; P += Ns * 20; const uint32 Nu = Marks & 2 ? 2 : 1; const bool bBig = (Marks & 4) != 0;
		if (P + int64(V) * (20 + Nu * 4 + (Marks & 1 ? 4 : 0)) + int64(I) * (bBig ? 4 : 2) > End) return false;
		for (uint32 s = 0; s < Ns; ++s, Sc += 5) { FStaticMeshSection& S = O.Sections.AddDefaulted_GetRef(); S.MaterialIndex = (int32)Sc[0]; S.FirstIndex = Sc[1]; S.NumTriangles = Sc[2]; S.MinVertexIndex = Sc[3]; S.MaxVertexIndex = Sc[4]; S.bCastShadow = S.bVisibleInRayTracing = S.bAffectDistanceFieldLighting = true; S.bEnableCollision = bCpu; Tri += Sc[2]; }
		O.VertexBuffers.PositionVertexBuffer.Init(V, bCpu); FMemory::Memcpy(O.VertexBuffers.PositionVertexBuffer.GetVertexData(), P, int64(V) * 12); P += int64(V) * 12;
		FStaticMeshVertexBuffer& B = O.VertexBuffers.StaticMeshVertexBuffer; B.SetUseFullPrecisionUVs(false); B.SetUseHighPrecisionTangentBasis(false); B.Init(V, Nu, bCpu); check(B.GetTangentSize() == int64(V) * 8 && B.GetTexCoordSize() == int64(V) * Nu * 4);
		FMemory::Memcpy(B.GetTangentData(), P, int64(V) * 8); P += int64(V) * 8; FMemory::Memcpy(B.GetTexCoordData(), P, int64(V) * Nu * 4); P += int64(V) * Nu * 4;
		if (Marks & 1) { TArray<FColor> C; C.SetNumUninitialized(V); for (uint32 v = 0; v < V; ++v) C[v] = FColor(P[v * 4], P[v * 4 + 1], P[v * 4 + 2], P[v * 4 + 3]); O.VertexBuffers.ColorVertexBuffer.InitFromColorArray(C.GetData(), V, sizeof(FColor), bCpu); P += int64(V) * 4; }
		TArray<uint32> X; X.SetNumUninitialized(I); if (bBig) FMemory::Memcpy(X.GetData(), P, int64(I) * 4); else for (uint32 i = 0; i < I; ++i) X[i] = ((const uint16*)P)[i]; P += int64(I) * (bBig ? 4 : 2); P = Align(P, 4);
		O.IndexBuffer.TrySetAllowCPUAccess(bCpu); O.IndexBuffer.SetIndices(X, bBig ? EIndexBufferStride::Force32Bit : EIndexBufferStride::Force16Bit);
		O.bHasDepthOnlyIndices = O.bHasReversedIndices = O.bHasReversedDepthOnlyIndices = false; O.bHasColorVertexData = (Marks & 1) != 0; O.bBuffersInlined = true; O.BuffersSize = V * (20 + Nu * 4 + (Marks & 1 ? 4 : 0)) + I * (bBig ? 4 : 2);   return true;
	}
	void Ahead(FLib& Lib, TArray<int32> Want);
	bool Solid(const FString& World) { return World == TEXT("TutorialDragon"); }

	TArray<int32> Worth(const TArray<float>& Q, int32 N)
	{
		static const bool bAll = FParse::Param(FCommandLine::Get(), TEXT("KeepSteps")); TArray<int32> K; if (N < 1) return K; K.Add(0); float Top = N > 1 ? Q[1] : 0;
		for (int32 l = 1; l < N; ++l) { if (!bAll && l < N - 1 && Q[l + 1] * 1.2f > Top) continue; K.Add(l); Top = l + 1 < N ? Q[l + 1] : 0; } return K;
	}

	bool LibPass(const uint8*& P, const uint8* End)
	{
		const uint32* H = (const uint32*)P; const int64 V = H[0], I = H[1], Ns = H[2]; const uint32 Marks = H[3]; const int64 Z = 40 + Ns * 20 + V * (20 + (Marks & 2 ? 2 : 1) * 4 + (Marks & 1 ? 4 : 0)) + I * (Marks & 4 ? 4 : 2); if (P + Z > End) return false; P = Align(P + Z, 4); return true;
	}

	std::atomic<bool> bRough{ false };
	void Thin(TUniquePtr<FStaticMeshRenderData>& U, int32 Most = MAX_int32)
	{
		FStaticMeshRenderData& D = *U; auto Wears = [](const FStaticMeshLODResources& R) { TSet<int32> W; for (const FStaticMeshSection& Sc : R.Sections) if (Sc.NumTriangles) W.Add(Sc.MaterialIndex); return W; };
		const int32 N = D.LODResources.Num(); if (N < 2) return; const TSet<int32> All = Wears(D.LODResources[0]); int32 F = 0; for (int32 l = FMath::Min(N - 1, Most); l > 0 && !F; --l) { const TSet<int32> W = Wears(D.LODResources[l]); if (W.Num() == All.Num() && W.Includes(All)) F = l; }
		if (!F) return; TUniquePtr<FStaticMeshRenderData> E = MakeUnique<FStaticMeshRenderData>(); E->AllocateLODResources(N - F); for (int32 l = 0; l < N - F; ++l) { Swap(E->LODResources.GetData()[l], D.LODResources.GetData()[l + F]); E->ScreenSize[l] = D.ScreenSize[l + F]; }
		E->Bounds = D.Bounds; E->NumInlinedLODs = (uint8)(N - F); E->CurrentFirstLODIdx = 0; U = MoveTemp(E);
	}
	TUniquePtr<FStaticMeshRenderData> Fill(const FString& World, const FLibShape& S, int64& Tri)
	{
		TUniquePtr<FStaticMeshRenderData> D = MakeUnique<FStaticMeshRenderData>(); const int32 All = FMath::Min(S.Sizes.Num(), (int32)MAX_STATIC_MESH_LODS); const TArray<int32> K = Worth(S.Sizes, All); const int32 N = K.Num(); D->AllocateLODResources(N); const uint8* P = S.Data.GetData(); const uint8* End = P + S.Data.Num(); int64 T1 = 0;
		for (int32 l = 0, k = 0; l < All; ++l) { if (k >= N || K[k] != l) { if (!LibPass(P, End)) return nullptr; continue; } if (!LibStep(P, End, D->LODResources[k], Solid(World), k ? T1 : Tri)) return nullptr; D->ScreenSize[k++].Default = S.Sizes[l]; }
		D->Bounds = FBoxSphereBounds(FBox(FVector(S.Box.Min), FVector(S.Box.Max))); D->NumInlinedLODs = (uint8)N; D->CurrentFirstLODIdx = 0; if (!Solid(World) && World != TEXT("Things") && World != TEXT("More")) { if (bRough) Thin(D); else if (const int32 Gb = DsOpt::VramGb(); Gb && Gb <= 6) Thin(D, Gb <= 5 ? 2 : 1); } return D;
	}

	struct FBack { TUniquePtr<FStaticMeshRenderData> D; std::atomic<int32> State{ 0 };   UE::Tasks::FTask Task; bool bHusk = false; FRenderCommandFence Laid; };
	struct FLean
	{
		struct FSeen { bool bIn = false; float Near = 1e9f; };
		const FLib* Lib = nullptr; TArray<TWeakObjectPtr<UStaticMeshComponent>> All; int32 At = 0, Round = 0, Late = 0, Born = 0; TMap<const UStaticMesh*, FSeen> Now, Last; TMap<const UStaticMesh*, int32> Of; TMap<int32, TSharedPtr<FBack>> Out; TArray<int32> Drop; TMap<int32, TArray<TWeakObjectPtr<UStaticMeshComponent>>> By;   TMap<const UStaticMesh*, double> Touched;   int64 Gone = 0; TArray<int32> Bare;   TArray<TPair<TWeakObjectPtr<UStaticMeshComponent>, double>> Fresh;   TWeakObjectPtr<UWorld> W; int32 Tight = -1; bool bFirst = false; float Said = 0; double Next = 0, List = 0;
	} GLean;

	struct FBirths : FUObjectArray::FUObjectCreateListener
	{
		FCriticalSection Cs; TArray<int32> L; bool bOn = false;
		virtual void NotifyUObjectCreated(const UObjectBase* O, int32 I) override { const UClass* C = O->GetClass(); if (C && C->IsChildOf(UStaticMeshComponent::StaticClass())) { FScopeLock Lock(&Cs); L.Add(I); } }
		virtual void OnUObjectArrayShutdown() override { if (bOn) { bOn = false; GUObjectArray.RemoveUObjectCreateListener(this); } }
		void On() { if (!bOn) { bOn = true; GUObjectArray.AddUObjectCreateListener(this); } }
		TArray<int32> Take() { FScopeLock Lock(&Cs); return MoveTemp(L); }
	} GBirths;

	TUniquePtr<FStaticMeshRenderData> Husk(const FStaticMeshRenderData& D)
	{
		TUniquePtr<FStaticMeshRenderData> H = MakeUnique<FStaticMeshRenderData>(); const int32 N = D.LODResources.Num(); H->AllocateLODResources(N); for (int32 k = 0; k < N; ++k) { H->LODResources[k].Sections = D.LODResources[k].Sections; H->ScreenSize[k] = D.ScreenSize[k]; }
		H->Bounds = D.Bounds; H->NumInlinedLODs = D.NumInlinedLODs; H->CurrentFirstLODIdx = 0; return H;
	}
	void Lay(UStaticMesh* M, FBack& B) { TUniquePtr<FStaticMeshRenderData> H = Husk(*M->GetRenderData()); M->SetRenderData(MoveTemp(H)); M->InitResources(); B.Laid.BeginFence(); B.bHusk = true; }

	struct FGrave { TUniquePtr<FStaticMeshRenderData> D; TUniquePtr<FRenderCommandFence> F; };
	TArray<FGrave> GGraves;
	void Take(UStaticMesh* M, FBack& B)
	{
		TUniquePtr<FStaticMeshRenderData> H = Husk(*M->GetRenderData()); FGrave& G = GGraves.AddDefaulted_GetRef(); G.D = MoveTemp(M->*DsRenderDataOf(FDsRenderDataTag())); G.D->ReleaseResources(); G.F = MakeUnique<FRenderCommandFence>(); G.F->BeginFence();
		M->SetRenderData(MoveTemp(H)); M->InitResources(); B.Laid.BeginFence(); B.bHusk = true;
	}
	void Bury(bool bAll) { for (int32 k = GGraves.Num() - 1; k >= 0; --k) { if (!GGraves[k].F->IsFenceComplete()) { if (!bAll) continue; GGraves[k].F->Wait(); } GGraves.RemoveAtSwap(k, EAllowShrinking::No); } }

	void Ask(FLib& L, int32 i)
	{
		TSharedPtr<FBack>* P = GLean.Out.Find(i); if (!P || (*P)->State != 0) return; TSharedPtr<FBack> B = *P; const FLibShape& S = L.Shapes[i]; TSharedPtr<FLibShape> T = MakeShared<FLibShape>(); T->Name = S.Name; T->Sizes = S.Sizes; T->Box = S.Box; T->At = S.At; T->Size = S.Size; B->State = 1;
		B->Task = UE::Tasks::Launch(UE_SOURCE_LOCATION, [B, T, File = L.File, World = L.World]
		{
			int64 Tri = 0; TUniquePtr<FArchive> A(IFileManager::Get().CreateFileReader(*File, FILEREAD_Silent)); if (A) { T->Data.SetNumUninitialized(T->Size); A->Seek(T->At); A->Serialize(T->Data.GetData(), T->Size); B->D = Fill(World, *T, Tri); T->Data.Empty(); } B->State = B->D ? 2 : 3;
		});
	}

	bool Home(FLib& L, int32 i, bool bWait)
	{
		TSharedPtr<FBack>* P = GLean.Out.Find(i); if (!P) return true; TSharedPtr<FBack> B = *P; UStaticMesh* M = L.Shapes[i].Mesh.Get(); Ask(L, i); if (B->State == 1) { if (!bWait) return false; B->Task.Wait(); }
		if (B->State != 2 || !M) { UE_LOG(LogTemp, Warning, TEXT("Ds: CLEAN shape %s cannot be read again"), *L.Shapes[i].Name); GLean.Out.Remove(i); return true; }
		{ FRenderCommandFence& F = B->bHusk ? B->Laid : M->ReleaseResourcesFence; if (!F.IsFenceComplete()) { if (!bWait) return false; F.Wait(); } }
		M->SetRenderData(MoveTemp(B->D)); if (IsRayTracingAllowed() && M->bSupportRayTracing) M->GetRenderData()->InitializeRayTracingRepresentationFromRenderingLODs(); M->InitResources(); GLean.Gone -= L.Shapes[i].Size; GLean.Out.Remove(i); return true;
	}

	void HomeAll(FLib& L, const TArray<int32>& R) { for (int32 k = 0; k < R.Num(); k += 128) { const int32 E = FMath::Min(R.Num(), k + 128); for (int32 i = k; i < E; ++i) Ask(L, R[i]); for (int32 i = k; i < E; ++i) Home(L, R[i], true); } }

	void LayBare(FLib& L, bool bWait)
	{
		for (int32 k = GLean.Bare.Num() - 1; k >= 0; --k)
		{
			const int32 i = GLean.Bare[k]; TSharedPtr<FBack>* P = GLean.Out.Find(i); UStaticMesh* M = L.Shapes[i].Mesh.Get(); if (!P || !M || (*P)->bHusk) { GLean.Bare.RemoveAtSwap(k); continue; }
			if (!M->ReleaseResourcesFence.IsFenceComplete()) { if (!bWait) continue; M->ReleaseResourcesFence.Wait(); } Lay(M, **P); GLean.Bare.RemoveAtSwap(k);
		}
	}

	void Afresh(FLib& L)
	{
		FLean& Q = GLean; if (Q.Lib != &L) return; LayBare(L, true); Q.All.Reset(); Q.At = 0; Q.Round = 0; Q.List = 0; Q.Next = 0; Q.Now.Reset(); Q.Last.Reset(); Q.Drop.Reset(); Q.By.Reset(); Q.Touched.Reset(); Q.Fresh.Reset(); Q.W.Reset(); Q.bFirst = false;
		UE_LOG(LogTemp, Display, TEXT("Ds: VRAM %s is loaded again, %d shapes (%lld MB) are away"), *L.World, Q.Out.Num(), Q.Gone >> 20);
	}

	bool Narrow(FLib& L)
	{
		if (&L != GLib.Get() || Solid(L.World)) return false; if (GLean.Lib != &L) { for (auto& X : GLean.Out) if (X.Value->State == 1) X.Value->Task.Wait(); GLean = FLean(); GLean.Lib = &L; }
		if (GLean.Tight < 0)
		{
			int64 B = 0, U = 0, Sum = 0; for (const FLibShape& S : L.Shapes) Sum += S.Size; const IConsoleVariable* C = IConsoleManager::Get().FindConsoleVariable(TEXT("ds.Vram")); GLean.Tight = C && (C->GetInt() & 2) && DsVram::Ask(B, U) && (Sum >> 20) * 10 > B ? 1 : 0; if (GLean.Tight) GBirths.On();
			UE_LOG(LogTemp, Display, TEXT("Ds: VRAM %s: its shapes take %lld MB, Windows allows us %lld MB: %s"), *L.World, Sum >> 20, B, GLean.Tight ? TEXT("only what is shown goes on the card") : TEXT("all of them go on the card"));
		}
		return GLean.Tight == 1 && !GLean.bFirst;
	}
	void Forget() { Bury(true); for (auto& X : GLean.Out) if (X.Value->State == 1) X.Value->Task.Wait(); GLean = FLean(); }

	UStaticMesh* Make(FLib& L, int32 At, const FString& Path)
	{
		FLibShape& S = L.Shapes[At]; if (S.Mesh) return S.Mesh.Get(); TUniquePtr<FStaticMeshRenderData> D; if (auto* Q = L.Done.Find(At)) { D = MoveTemp(*Q); L.Done.Remove(At); }
		if (!D) { TUniquePtr<FArchive> A(IFileManager::Get().CreateFileReader(*L.File, FILEREAD_Silent)); if (!A) return nullptr; S.Data.SetNumUninitialized(S.Size); A->Seek(S.At); A->Serialize(S.Data.GetData(), S.Size); D = Fill(L.World, S, L.Tri); S.Data.Empty(); }
		if (!D) { UE_LOG(LogTemp, Warning, TEXT("Ds: CLEAN shape %s cannot be read"), *S.Name); return nullptr; }
		TArray<FStaticMaterial> Ms; for (int32 i = 0; i < S.Slots.Num(); ++i) { const FName N(*FString::Printf(TEXT("m%d"), i)); FStaticMaterial& Mt = Ms.Emplace_GetRef(Surf(L, S.Slots[i]), N);
#if WITH_EDITORONLY_DATA
			Mt.ImportedMaterialSlotName = N;
#else
			(void)Mt;
#endif
		}
		for (FStaticMaterial& X : Ms) X.UVChannelData = FMeshUVChannelInfo(0.f);
		for (int32 l = D->LODResources.Num() - 1; l >= 0; --l) { const FStaticMeshLODResources& R = D->LODResources[l]; const FIndexArrayView Ix = R.IndexBuffer.GetArrayView(); for (const FStaticMeshSection& Sc : R.Sections) if (Ms.IsValidIndex(Sc.MaterialIndex) && Sc.NumTriangles) Ms[Sc.MaterialIndex].UVChannelData = DsCleanUV::Measure(R.VertexBuffers.PositionVertexBuffer, R.VertexBuffers.StaticMeshVertexBuffer, [&Ix](int32 i) { return i < Ix.Num() ? Ix[i] : MAX_uint32; }, Sc.FirstIndex, Sc.NumTriangles); }
		const double T0 = FPlatformTime::Seconds(); FString Pk, Nm; if (!Path.Split(TEXT("."), &Pk, &Nm)) return nullptr; UStaticMesh* M = NewObject<UStaticMesh>(CreatePackage(*Pk), *Nm, RF_Public | RF_Transient); S.Mesh.Reset(M);
		M->NeverStream = true; M->bAllowCPUAccess = Solid(L.World); M->bGenerateMeshDistanceField = false; M->SetStaticMaterials(Ms); M->SetRenderData(MoveTemp(D));
		if (Narrow(L)) { TSharedPtr<FBack> B = MakeShared<FBack>(); Lay(M, *B); GLean.Out.Add(At, B); GLean.Gone += S.Size; }
		else { if (IsRayTracingAllowed() && M->bSupportRayTracing) M->GetRenderData()->InitializeRayTracingRepresentationFromRenderingLODs(); M->InitResources(); }
		M->CalculateExtendedBounds();
		if (Solid(L.World))
		{
			const FStaticMeshLODResources& R = M->GetRenderData()->LODResources[0]; const FPositionVertexBuffer& Q = R.VertexBuffers.PositionVertexBuffer; const FIndexArrayView Ix = R.IndexBuffer.GetArrayView(); TArray<FVector3f> V; V.SetNumUninitialized(Q.GetNumVertices()); for (int32 v = 0; v < V.Num(); ++v) V[v] = Q.VertexPosition(v);
			TArray<uint32> X; TArray<uint16> Mt; for (const FStaticMeshSection& Sc : R.Sections) if (Sc.bEnableCollision) for (uint32 t = 0; t < Sc.NumTriangles; ++t) { for (uint32 k = 0; k < 3; ++k) X.Add(Ix[Sc.FirstIndex + t * 3 + k]); Mt.Add((uint16)Sc.MaterialIndex); }
			M->CreateBodySetup(); DsCleanSolid::Give(M->GetBodySetup(), DsCleanSolid::Build(V, X, MoveTemp(Mt)));
		}
		++L.Nm; L.Mt += FPlatformTime::Seconds() - T0; return M;
	}

	int32 Which(FLib*& L, const FString& Path)
	{
		TArray<FString> P; Path.ParseIntoArray(P, TEXT("/")); L = nullptr; if (P.Num() < 5 || P[0] != TEXT("Game") || P[2] != TEXT("SM")) return -1; L = Open(P[1]); const FString N = P[1] + TEXT("/") + P[3]; if (FLib* X = TheMore()) if (const int32* K = X->Names.Find(N)) { L = X; return *K; } const int32* I = L ? L->Names.Find(N) : nullptr; return I ? *I : -1;
	}
}

FString DsCleanLib::Folder()
{
	static const FString D = [] { FString F; if (FParse::Value(FCommandLine::Get(), TEXT("CleanDir="), F)) return F; F = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Clean")); return FPaths::DirectoryExists(F) ? F : FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("../clean/out")); }(); return D;
}

void DsCleanLib::Rough(bool b) { bRough = b; }
void DsCleanLib::Leave(const FString& To)
{
	if (!GLib || GLib->World == WorldOf(To)) return; const FString Was = GLib->World; const double T0 = FPlatformTime::Seconds(); FlushRenderingCommands(); World(To); UE_LOG(LogTemp, Display, TEXT("Ds: %s is unloaded before %s comes, %.2f s"), *Was, *To, FPlatformTime::Seconds() - T0);
}
void DsCleanLib::World(const FString& Part) { if (GLib && GLib->World == WorldOf(Part)) Afresh(*GLib); if (GLib && GLib->World != WorldOf(Part)) { Forget(); Release(*GLib); for (auto& P : GLent) if (P.Value) Release(*P.Value); GLent.Empty(); if (GThings) { for (const auto& M : GThings->Other) if (M.Value) M.Value->RemoveFromRoot(); GThings->Other.Empty(); } if (GMore) { for (const auto& M : GMore->Other) if (M.Value) M.Value->RemoveFromRoot(); GMore->Other.Empty(); }   GLib.Reset(); GBoxes.Empty(); } }

bool DsCleanLib::Here(const UStaticMesh* M, bool bWait) { if (!M || !GLib || GLean.Lib != GLib.Get()) return true; GLean.Touched.Add(M, FPlatformTime::Seconds()); if (!GLean.Out.Num()) return true; const int32* i = GLean.Of.Find(M); return !i || Home(*GLib, *i, bWait); }
void DsCleanLib::Touch(const UStaticMesh* M) { if (M && GLib && GLean.Lib == GLib.Get()) GLean.Touched.Add(M, FPlatformTime::Seconds()); }
void DsCleanLib::Fetch(const UStaticMesh* M) { if (!M || !GLib || !GLean.Out.Num() || GLean.Lib != GLib.Get()) return; if (const int32* i = GLean.Of.Find(M)) Ask(*GLib, *i); }

void DsCleanLib::Whole()
{
	FLib* L = GLib.Get(); if (!L || GLean.Lib != L || !GLean.Out.Num()) return; TArray<int32> R; for (const auto& X : GLean.Out) { if (X.Value->State >= 2) R.Add(X.Key); if (R.Num() >= 60) break; } GLean.Drop.Reset(); int32 n = 0; for (int32 i : R) Home(*L, i, false);
	for (const auto& X : GLean.Out) if (X.Value->State == 0) { Ask(*L, X.Key); if (++n >= 60) break; }
}

void DsCleanLib::First(UWorld* W)
{
	FLib* L = GLib.Get(); FLean& Q = GLean; if (!L || Q.Lib != L || Q.bFirst || !W) return; Q.bFirst = true; Q.W = W; if (!Q.Out.Num()) return; const double T0 = FPlatformTime::Seconds(); GBirths.Take();
	Q.Of.Reset(); for (int32 i = 0; i < L->Shapes.Num(); ++i) if (const UStaticMesh* M = L->Shapes[i].Mesh.Get()) Q.Of.Add(M, i);
	TArray<UObject*> O; GetObjectsOfClass(UStaticMeshComponent::StaticClass(), O, true, RF_ClassDefaultObject, EInternalObjectFlags::Garbage); TArray<UStaticMeshComponent*> Show; TSet<int32> Want; int64 Mb = 0;
	for (UObject* X : O) { UStaticMeshComponent* C = static_cast<UStaticMeshComponent*>(X); if (C->GetWorld() != W || !C->IsRegistered() || !C->ShouldComponentAddToScene()) continue; const UStaticMesh* M = C->GetStaticMesh(); const int32* i = M ? Q.Of.Find(M) : nullptr; if (i && Q.Out.Contains(*i)) { Want.Add(*i); Show.Add(C); } }
	const TArray<int32> R = Want.Array(); for (int32 i : R) Mb += L->Shapes[i].Size; HomeAll(*L, R); for (UStaticMeshComponent* C : Show) C->MarkRenderStateDirty();
	UE_LOG(LogTemp, Display, TEXT("Ds: VRAM %d shapes (%lld MB) go on the card for %d pieces that are shown, %d (%lld MB) stay away, %.2f s"), R.Num(), Mb >> 20, Show.Num(), Q.Out.Num(), Q.Gone >> 20, FPlatformTime::Seconds() - T0);
}

static void LeanFresh(FLib& L, UWorld* W, double Now)
{
	FLean& Q = GLean; for (int32 I : GBirths.Take()) { FUObjectItem* X = GUObjectArray.IndexToObject(I); UObject* O = X ? static_cast<UObject*>(X->GetObject()) : nullptr; if (UStaticMeshComponent* C = O && IsValid(O) ? Cast<UStaticMeshComponent>(O) : nullptr) if (!C->IsTemplate()) { Q.Fresh.Emplace(C, Now); Q.All.Add(C); } }
	for (int32 k = Q.Fresh.Num() - 1; k >= 0; --k)
	{
		UStaticMeshComponent* C = Q.Fresh[k].Key.Get(); bool bDone = !C || Now - Q.Fresh[k].Value > 5; if (C && C->IsRegistered() && C->GetWorld() == W) if (const UStaticMesh* M = C->GetStaticMesh())
		{
			const int32* i = Q.Of.Find(M); if (i) Q.Touched.Add(M, Now);   if (!i) bDone = true; else if (C->ShouldComponentAddToScene()) { if (Q.Out.Contains(*i)) { ++Q.Born; Home(L, *i, true); C->MarkRenderStateDirty(); } bDone = true; }
		}
		if (bDone) Q.Fresh.RemoveAtSwap(k, EAllowShrinking::No);
	}
}

static void LeanShown(UActorComponent& X)
{
	if (!GLean.Out.Num() || !GLib || GLean.Lib != GLib.Get() || !IsInGameThread()) return; UStaticMeshComponent* C = Cast<UStaticMeshComponent>(&X); const UStaticMesh* M = C ? C->GetStaticMesh() : nullptr; const int32* i = M ? GLean.Of.Find(M) : nullptr;
	if (i && GLean.Out.Contains(*i) && C->ShouldComponentAddToScene()) { ++GLean.Born; Home(*GLib, *i, true); }
}

void DsCleanLib::Lean(UWorld* W, const FVector& Eye, int64 Over, bool bNews)
{
	FLib* L = GLib.Get(); if (!L || L->File.IsEmpty() || Solid(L->World) || !W) return; FLean& Q = GLean; if (Q.Lib != L) { Forget(); Q.Lib = L; Q.bFirst = true; } if (!Q.bFirst && W->GetTimeSeconds() > 2) First(W); if (!Q.bFirst || (Over <= 0 && !Q.Out.Num())) { GBirths.Take(); return; }
	const double Now = FPlatformTime::Seconds(); GBirths.On(); Bury(false); LayBare(*L, false);
	static bool bHears = false; if (!bHears) { bHears = true; UActorComponent::MarkRenderStateDirtyEvent.AddStatic(&LeanShown); }
	if (Q.W.Get() != W) { Q.W = W; Q.All.Reset(); Q.At = 0; Q.Round = 0; Q.List = 0; Q.Now.Reset(); Q.Last.Reset(); Q.Drop.Reset(); Q.By.Reset(); Q.Fresh.Reset(); }
	LeanFresh(*L, W, Now);
	if (Q.At >= Q.All.Num())
	{

		if (Q.All.Num()) { Q.Last = MoveTemp(Q.Now); Q.Now.Reset(); ++Q.Round; } Q.At = 0; if (Now > Q.List || !Q.All.Num()) {   Q.List = Now + 15; Q.All.Reset(); TArray<UObject*> O; GetObjectsOfClass(UStaticMeshComponent::StaticClass(), O, true, RF_ClassDefaultObject, EInternalObjectFlags::Garbage); Q.All.Reserve(O.Num()); for (UObject* X : O) if (X->GetWorld() == W) Q.All.Add(static_cast<UStaticMeshComponent*>(X)); }
		Q.Of.Reset(); for (int32 i = 0; i < L->Shapes.Num(); ++i) if (const UStaticMesh* M = L->Shapes[i].Mesh.Get()) Q.Of.Add(M, i);
		for (const auto& X : Q.Last) if (const int32* i = Q.Of.Find(X.Key)) if (X.Value.Near < 3500 && Q.Out.Contains(*i)) Ask(*L, *i);
	}
	if (bNews && Over > 0 && Q.Round > 1 && Now > Q.Next)
	{
		TArray<TPair<float, int32>> C; for (const auto& X : Q.Last) if (!X.Value.bIn && X.Value.Near > 4500) if (const int32* i = Q.Of.Find(X.Key)) if (!Q.Out.Contains(*i)) C.Emplace(X.Value.Near, *i);
		C.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key > B.Key; }); Q.Drop.Reset(); int64 Sum = 0; for (const auto& X : C) { if (Sum > Over << 20) break; Sum += L->Shapes[X.Value].Size; Q.Drop.Add(X.Value); } Algo::Reverse(Q.Drop);
		Q.By.Reset(); for (int32 i : Q.Drop) Q.By.Add(i); if (Q.Drop.Num()) { TArray<UObject*> O; GetObjectsOfClass(UStaticMeshComponent::StaticClass(), O, true, RF_ClassDefaultObject, EInternalObjectFlags::Garbage);   for (UObject* X : O) { UStaticMeshComponent* K = static_cast<UStaticMeshComponent*>(X); const UStaticMesh* W1 = K->GetStaticMesh(); if (const int32* i = W1 ? Q.Of.Find(W1) : nullptr) if (auto* B = Q.By.Find(*i)) B->Add(K); } } Q.Next = Now + 6;
	}
	for (int32 n = 0, Per = Over > 0 ? 2500 : 600; n < Per && Q.At < Q.All.Num(); ++n)
	{
		UStaticMeshComponent* C = Q.All[Q.At++].Get(); if (!C || !C->IsRegistered()) continue; const UStaticMesh* M = C->GetStaticMesh(); const int32* i = M ? Q.Of.Find(M) : nullptr; if (!i) continue; FLean::FSeen& X = Q.Now.FindOrAdd(M);
		if (C->SceneProxy || C->ShouldComponentAddToScene()) { X.bIn = true; if (Q.Out.Contains(*i)) { if (++Q.Late <= 40) UE_LOG(LogTemp, Display, TEXT("Ds: VRAM late: %s of %s (%s)"), *L->Shapes[*i].Name, *GetNameSafe(C->GetOwner()), *C->GetName()); Home(*L, *i, true); C->MarkRenderStateDirty(); } }
		X.Near = FMath::Min(X.Near, FMath::Sqrt((float)C->Bounds.GetBox().ComputeSquaredDistanceToPoint(Eye)));
	}
	for (int64 B = 0; Q.Drop.Num() && B < 48 << 20; )
	{
		const int32 i = Q.Drop.Pop(EAllowShrinking::No); UStaticMesh* M = L->Shapes[i].Mesh.Get(); if (!M || Q.Out.Contains(i)) continue; if (const FLean::FSeen* X = Q.Now.Find(M)) if (X->bIn || X->Near < 4500) continue;

		const double* T = Q.Touched.Find(M); bool bWorn = T && Now - *T < 8; if (!bWorn) if (const auto* B2 = Q.By.Find(i)) for (const auto& X : *B2) if (const UStaticMeshComponent* K = X.Get()) if (K->GetStaticMesh() == M && (K->SceneProxy || K->ShouldComponentAddToScene())) { bWorn = true; break; } if (bWorn) continue;
		TSharedPtr<FBack> Bk = MakeShared<FBack>(); Take(M, *Bk); Q.Out.Add(i, Bk); Q.Gone += L->Shapes[i].Size; B += L->Shapes[i].Size;
	}
	{ int32 n = 0; TArray<int32, TInlineAllocator<8>> R; for (const auto& X : Q.Out) if (X.Value->State == 2) { R.Add(X.Key); if (++n >= 6) break; } for (int32 i : R) Home(*L, i, false); }
	if ((Q.Said += FApp::GetDeltaTime()) > 10) { Q.Said = 0; UE_LOG(LogTemp, Display, TEXT("Ds: VRAM %d of %d shapes are not on the card (%lld MB), %d came late, %d were fetched for pieces just made"), Q.Out.Num(), Q.Of.Num(), Q.Gone >> 20, Q.Late, Q.Born); }
}

bool DsCleanLib::Light(const FString& Map) { FLib* L = GLib && GLib->World == WorldOf(Map) ? GLib.Get() : nullptr; return L && GBoxes.IsValidIndex(L->Box) && GBoxes[L->Box]->bThere; }
void DsCleanLib::Dress(UStaticMeshComponent* C, const FString& Path)
{
	TArray<FString> P; Path.ParseIntoArray(P, TEXT("/")); if (!C || P.Num() < 5 || P[2] != TEXT("SM")) return; FLib* L = nullptr; const int32 i = Which(L, Path); if (i < 0) return; const int32 B = BoxNo(BoxOf(P[1])); if (B == L->Box || !GBoxes[B]->bThere) return;
	for (int32 k = 0; k < L->Shapes[i].Slots.Num(); ++k) if (UMaterialInterface* M = Surf(*L, L->Shapes[i].Slots[k], B)) C->SetMaterial(k, M);
}

void DsCleanLib::Stored(UMeshComponent* C)
{
	static const bool bNo = FParse::Param(FCommandLine::Get(), TEXT("NoStored"));   FLib* L = GThings.Get(); if (bNo || !C || !L || !GLib) return; const FVector P = C->GetComponentLocation(); int32 Box = GBoxes.IsValidIndex(GLib->Box) && GBoxes[GLib->Box]->bThere ? GLib->Box : -1; double Small = 1e300;
	for (int32 i = 0; i < GBoxes.Num(); ++i) if (const FBox1& B = *GBoxes[i]; B.bThere && FBox(B.O, B.O + B.S).IsInsideOrOn(P) && B.S.X * B.S.Y * B.S.Z < Small) { Small = B.S.X * B.S.Y * B.S.Z; Box = i; }
	if (Box >= 0) for (int32 k = 0; k < C->GetNumMaterials(); ++k) if (UMaterialInterface* M = C->GetMaterial(k)) for (FLib* Q : { GMore.Get(), L }) if (Q) { const int32 i = Q->Surfs.Find(M); if (i != INDEX_NONE) { if (UMaterialInterface* X = Surf(*Q, i, Box)) C->SetMaterial(k, X); break; } }
}

void DsCleanLib::Ready(const TArray<FString>& Paths)
{
	FLib* L = nullptr; TArray<int32> Want; for (const FString& P : Paths) { FLib* K = nullptr; const int32 i = Which(K, P); if (i >= 0 && K != GMore.Get()) { L = K; Want.AddUnique(i); } } if (L) Ahead(*L, Want);
}

namespace
{
	void Ahead(FLib& Lib, TArray<int32> Want)
	{
	const double T0 = FPlatformTime::Seconds(); FLib* L = &Lib; Want.RemoveAll([L](int32 i) { return L->Shapes[i].Mesh || L->Done.Contains(i); }); if (!Want.Num()) return;
	Want.Sort([L](int32 a, int32 b) { return L->Shapes[a].At < L->Shapes[b].At; }); TArray<TUniquePtr<FStaticMeshRenderData>> D; D.SetNum(Want.Num()); TArray<int64> Tri; Tri.SetNumZeroed(Want.Num()); FThreadSafeCounter64 Bytes; const FString File = L->File; const FLib& C = *L;
	ParallelFor(Want.Num(), [&](int32 k) { FLibShape& S = L->Shapes[Want[k]]; TUniquePtr<FArchive> A(IFileManager::Get().CreateFileReader(*File, FILEREAD_Silent)); if (!A) return; S.Data.SetNumUninitialized(S.Size); A->Seek(S.At); A->Serialize(S.Data.GetData(), S.Size); D[k] = Fill(C.World, S, Tri[k]); S.Data.Empty(); Bytes.Add(S.Size); }, EParallelForFlags::Unbalanced);
	for (int32 k = 0; k < Want.Num(); ++k) { L->Tri += Tri[k]; if (D[k]) L->Done.Add(Want[k], MoveTemp(D[k])); }
	UE_LOG(LogTemp, Display, TEXT("Ds: CLEAN %d shapes of %s filled ahead, %.0f MB, %.2f s"), Want.Num(), *L->World, Bytes.GetValue() / 1e6, FPlatformTime::Seconds() - T0);
	}
	FLib* TheThings() { if (!GThings) GThings = Head(TEXT("Things")); return GThings->File.IsEmpty() ? nullptr : GThings.Get(); }

	FLib* TheMore() { if (!GMore) { if (FPaths::FileExists(DsCleanLib::Folder() / TEXT("More.dsr"))) GMore = Head(TEXT("More")); else GMore = MakeUnique<FLib>(); } return GMore->File.IsEmpty() ? nullptr : GMore.Get(); }
}

void DsCleanLib::Things(TMap<FString, FSoftObjectPath>& Where)
{
	static bool bDone = false; FLib* L = TheThings(); if (!L) return; FLib* const X = TheMore(); const double T0 = FPlatformTime::Seconds();
	if (!bDone)
	{
		bDone = true; TArray<int32> All; for (const auto& N : L->Names) if (!X || !X->Names.Contains(N.Key)) All.AddUnique(N.Value); Ahead(*L, All); int32 P = 0, S = 0;
		for (const auto& N : L->PicNames) { FString Pk, Nm; if (N.Key.StartsWith(TEXT("/Game/Ds/T/")) && !N.Key.Contains(TEXT("cc_env_"))) continue;   if (N.Key.StartsWith(TEXT("/Game/Ds/bshadow/"))) continue;   if (!N.Key.Split(TEXT("."), &Pk, &Nm) || FPackageName::DoesPackageExist(Pk)) continue; if (UTexture* T = Pic(*L, N.Value)) { if (T->GetOuter() != GetTransientPackage()) { UTexture* const One = L->Pics[N.Value]; L->Pics[N.Value] = nullptr; T = Pic(*L, N.Value); L->Pics[N.Value] = One; if (!T) continue; }   UPackage* Q = CreatePackage(*Pk); if (T->GetOuter() == GetTransientPackage()) { T->Rename(*Nm, Q, REN_DontCreateRedirectors | REN_NonTransactional); T->SetFlags(RF_Public); ++P; } } }
		for (const auto& N : L->Names) { FString Pk, Nm; if (N.Key.Split(TEXT("."), &Pk, &Nm) && !FPackageName::DoesPackageExist(Pk)) { const int32* const K = X ? X->Names.Find(N.Key) : nullptr; if (K ? Make(*X, *K, N.Key) : Make(*L, N.Value, N.Key)) ++S; } }

		if (UMaterialInterface* G = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ds/gobo/M_gobo.M_gobo"), nullptr, LOAD_NoWarn | LOAD_Quiet)) for (const auto& N : L->PicNames)
		{
			FString A, Nm; if (!N.Key.StartsWith(TEXT("/Game/Ds/gobo/T_")) || !N.Key.Split(TEXT(".T_"), &A, &Nm) || !L->Pics[N.Value]) continue;
			UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(G, CreatePackage(*(TEXT("/Game/Ds/gobo/MI_") + Nm)), FName(*(TEXT("MI_") + Nm))); M->SetFlags(RF_Public); M->SetTextureParameterValue(TEXT("Gobo"), L->Pics[N.Value]); M->AddToRoot();
		}
		UE_LOG(LogTemp, Display, TEXT("Ds: CLEAN things: %d pictures and %d shapes stand under their names, %d surfaces of bodies wait, %.2f s"), P, S, L->SurfNames.Num(), FPlatformTime::Seconds() - T0);
	}
	for (const auto& N : L->Names) { TArray<FString> P; N.Key.ParseIntoArray(P, TEXT("/")); if (P.Num() < 4) continue; Where.Add((TEXT("staticmesh:") + P[P[2] == TEXT("obj") && P.Num() > 4 ? 3 : 2] + TEXT("/") + FPaths::GetBaseFilename(N.Key)).ToLower(), [&] { const int32* const K = X ? X->Names.Find(N.Key) : nullptr; const FLibShape& S = K ? X->Shapes[*K] : L->Shapes[N.Value]; return FSoftObjectPath(S.Mesh ? S.Mesh->GetPathName() : N.Key); }()); }
}

static TSet<TObjectKey<UStaticMesh>> GGiven;
bool DsCleanLib::Given(const UStaticMesh* M) { return M && GGiven.Contains(M); }
int32 DsCleanLib::Bodies(const TArray<UStaticMesh*>& Shapes, int32 Most)
{
	struct FDo { const FLib* L; const FLibShape* S; UStaticMesh* M; DsCleanSolid::FMade D; int32 Tris = 0; }; TArray<FDo> Do; TSet<UStaticMesh*> W; for (UStaticMesh* M : Shapes) if (M && !M->GetBodySetup()) W.Add(M); if (!W.Num()) return 0; const double T0 = FPlatformTime::Seconds(); const uint64 M0 = FPlatformMemory::GetStats().UsedPhysical;
	for (const FLib* L : { GLib.Get(), GThings.Get(), GMore.Get() }) if (L) for (const FLibShape& S : L->Shapes) if (UStaticMesh* M = S.Mesh.Get()) if (W.Contains(M)) { FDo& Q = Do.AddDefaulted_GetRef(); Q.L = L; Q.S = &S; Q.M = M; }
	ParallelFor(Do.Num(), [&](int32 i)
	{
		FDo& Q = Do[i]; TArray<uint8> B; TUniquePtr<FArchive> A(IFileManager::Get().CreateFileReader(*Q.L->File, FILEREAD_Silent)); if (!A) return; B.SetNumUninitialized(Q.S->Size); A->Seek(Q.S->At); A->Serialize(B.GetData(), Q.S->Size);

		const uint8* P = B.GetData(); const uint8* const End = P + B.Num(); const int32 N = FMath::Min(Q.S->Sizes.Num(), (int32)MAX_STATIC_MESH_LODS);
		for (int32 l = 0; l < N && P + 40 <= End; ++l)
		{
			const uint32* H = (const uint32*)P; const uint32 V = H[0], I = H[1], Ns = H[2], Marks = H[3]; const bool bBig = (Marks & 4) != 0; const uint32* Sc = (const uint32*)(P + 40); const uint8* Vx = P + 40 + int64(Ns) * 20; const uint8* Ix = Vx + int64(V) * (20 + (Marks & 2 ? 8 : 4) + (Marks & 1 ? 4 : 0)); const uint8* Nx = Align(Ix + int64(I) * (bBig ? 4 : 2), 4); if (Nx > End) return;
			if (Most > 0 && I / 3 > (uint32)Most && l + 1 < N) { P = Nx; continue; }
			TArray<uint32> X; TArray<uint16> Mt; X.Reserve(I); Mt.Reserve(I / 3); for (uint32 s = 0; s < Ns; ++s, Sc += 5) for (uint32 t = 0; t < Sc[2]; ++t) { for (uint32 k = 0; k < 3; ++k) { const uint32 At = Sc[1] + t * 3 + k; X.Add(bBig ? ((const uint32*)Ix)[At] : ((const uint16*)Ix)[At]); } Mt.Add((uint16)Sc[0]); }
			Q.Tris = Mt.Num(); Q.D = DsCleanSolid::Build(MakeArrayView((const FVector3f*)Vx, V), X, MoveTemp(Mt)); return;
		}
	}, EParallelForFlags::Unbalanced);
	int32 Nr = 0; int64 Tri = 0; for (FDo& Q : Do) { if (!Q.D.Tri) { UE_LOG(LogTemp, Warning, TEXT("Ds: CLEAN no body for %s"), *Q.S->Name); continue; } Q.M->CreateBodySetup(); if (UBodySetup* B = Q.M->GetBodySetup()) { B->bDoubleSidedGeometry = true; DsCleanSolid::Give(B, MoveTemp(Q.D)); GGiven.Add(Q.M); ++Nr; Tri += Q.Tris; } }
	if (Nr > 1) UE_LOG(LogTemp, Display, TEXT("Ds: CLEAN %d shapes got a body, %.2f million triangles, %.0f MB, %.2f s"), Nr, Tri / 1e6, (double(FPlatformMemory::GetStats().UsedPhysical) - double(M0)) / 1048576, FPlatformTime::Seconds() - T0); return Nr;
}

UStaticMesh* DsCleanLib::Thing(const FString& Path) { FLib* L = TheMore(); const int32* I = L ? L->Names.Find(Path) : nullptr; if (!I) { L = TheThings(); I = L ? L->Names.Find(Path) : nullptr; } return I ? Make(*L, *I, Path) : nullptr; }

UTexture* DsCleanLib::Picture(const FString& Path)
{
	static TMap<FString, int32> At; FLib* L = TheThings(); if (!L) return nullptr; if (!At.Num()) for (const auto& N : L->PicNames) At.Add(N.Key.ToLower(), N.Value);
	const int32* I = At.Find(Path.ToLower()); return I ? Pic(*L, *I) : nullptr;
}

UMaterialInterface* DsCleanLib::Surface(const FString& Path) { FLib* L = TheThings(); const int32* I = L ? L->SurfNames.Find(Path) : nullptr; if (!I) { L = TheMore(); I = L ? L->SurfNames.Find(Path) : nullptr; } return I ? Surf(*L, *I) : nullptr; }

UTexture* DsCleanLib::Loose(const FString& Path)
{
	static TMap<FString, TWeakObjectPtr<UTexture>> Worn; if (const auto* W = Worn.Find(Path)) if (UTexture* T = W->Get()) return T; FLib* L = TheThings(); auto Look = [&Path](const FLib* X) { return X ? X->PicNames.FindByPredicate([&Path](const TPair<FString, int32>& P) { return P.Key == Path; }) : nullptr; }; const TPair<FString, int32>* N = Look(L); if (!N) { L = TheMore(); N = Look(L); } if (!N) return nullptr;
	UTexture* const One = L->Pics[N->Value]; L->Pics[N->Value] = nullptr; UTexture* T = Pic(*L, N->Value); L->Pics[N->Value] = One; if (T) { T->RemoveFromRoot(); Worn.Add(Path, T); UE_LOG(LogTemp, Display, TEXT("Ds: CLEAN picture %s is read for the one who wears it"), *FPaths::GetBaseFilename(Path)); } return T;
}

static const TMap<FString, TArray<float>>& LookNumbers()
{
	static TMap<FString, TArray<float>> N; static bool bRead = false; if (bRead) return N; bRead = true;
	TArray<FString> L; FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/look_numbers.txt")));
	for (const FString& S : L) { TArray<FString> A; S.ParseIntoArrayWS(A); if (A.Num() < 3) continue; TArray<float>& V = N.Add(A[0] + TEXT(" ") + A[1]); for (int32 i = 2; i < A.Num(); ++i) V.Add(FCString::Atof(*A[i])); }
	return N;
}

const TArray<float>& DsCleanLib::Numbers(const FString& Material, const FString& Parameter) { static const TArray<float> No; const TArray<float>* V = LookNumbers().Find(Material + TEXT(" ") + Parameter); return V ? *V : No; }

UMaterialInterface* DsCleanLib::Own(const FString& Path)
{
	static TMap<FString, TStrongObjectPtr<UMaterialInterface>> Made; if (const TStrongObjectPtr<UMaterialInterface>* M = Made.Find(Path)) return M->Get();
	UMaterialInterface* Master = LoadObject<UMaterialInterface>(nullptr, *Path); FLib* L = Master ? TheThings() : nullptr; UMaterialInterface* Out = Master;
	if (L)
	{

		static const struct { const TCHAR* M; const TCHAR* K; const TCHAR* T; } Which[] = {
			{ TEXT("soulform"), TEXT("Tex"), TEXT("/Game/Ds/fxp/T_soulform_clouds.T_soulform_clouds") },
			{ TEXT("slime"), TEXT("T0"), TEXT("/Game/Ds/dcl/T_cmn_bol_organic_slime_a_col_2f07ebb9.T_cmn_bol_organic_slime_a_col_2f07ebb9") },
			{ TEXT("slime"), TEXT("T250"), TEXT("/Game/Ds/dcl/T_cmn_bol_organic_slime_a_nml_6b600b71.T_cmn_bol_organic_slime_a_nml_6b600b71") } };
		const FString Me = FPackageName::ObjectPathToObjectName(Path).RightChop(2); TMap<FString, UTexture*> Pics; TMap<FString, float> Nums; TMap<FString, FLinearColor> Cols;
		for (const auto& W : Which) if (Me == W.M) { const auto* I = L->PicNames.FindByPredicate([&W](const TPair<FString, int32>& P) { return P.Key == W.T; }); if (UTexture* T = I ? Pic(*L, I->Value) : nullptr) Pics.Add(W.K, T); else UE_LOG(LogTemp, Warning, TEXT("Ds: CLEAN %s has no picture %s"), *Me, W.T); }
		for (const auto& N : LookNumbers()) { FString A, K; if (!N.Key.Split(TEXT(" "), &A, &K) || A != Me) continue; const TArray<float>& V = N.Value; if (V.Num() == 1) Nums.Add(K, V[0]); else Cols.Add(K, FLinearColor(V[0], V[1], V.Num() > 2 ? V[2] : 0.f, V.Num() > 3 ? V[3] : 1.f)); }
		if (Pics.Num() || Nums.Num() || Cols.Num()) { UDsCleanSurface* C = UDsCleanSurface::Make(Master, Pics, {}, Nums, Cols); C->bLoose = false; Out = C; UE_LOG(LogTemp, Display, TEXT("Ds: CLEAN %s of ours with %d pictures, %d numbers"), *Me, Pics.Num(), Nums.Num() + Cols.Num()); }
	}
	Made.Add(Path, TStrongObjectPtr<UMaterialInterface>(Out)); return Out;
}

UStaticMesh* DsCleanLib::Borrow(const FString& Path)
{
	TArray<FString> P; Path.ParseIntoArray(P, TEXT("/")); if (P.Num() < 5 || P[0] != TEXT("Game") || P[2] != TEXT("SM")) return nullptr; const FString W = WorldOf(P[1]); if (!GLib || GLib->World == W) return Find(Path);
	TUniquePtr<FLib>& L = GLent.FindOrAdd(W); if (!L) { L = Head(W); L->Box = GLib->Box;   } if (L->File.IsEmpty()) return nullptr;
	const int32* I = L->Names.Find(P[1] + TEXT("/") + P[3]); return I ? Make(*L, *I, Path) : nullptr;
}

UStaticMesh* DsCleanLib::Find(const FString& Path)
{
	FLib* L = nullptr; const int32 i = Which(L, Path); if (i < 0) return nullptr; UStaticMesh* M = Make(*L, i, Path); if (M && GLean.Lib == L && GLean.bFirst) Home(*L, i, true);
	static int32 Said = 0; if (M && L->Nm / 500 != Said) { Said = L->Nm / 500; UE_LOG(LogTemp, Display, TEXT("Ds: CLEAN %s so far: %d shapes (%.1f million triangles) in %.2f s, %d surfaces in %.2f s, %d pictures in %.2f s"), *L->World, L->Nm, L->Tri / 1e6, L->Mt, L->Ns, L->St, L->Np, L->Pt); }
	return M;
}
