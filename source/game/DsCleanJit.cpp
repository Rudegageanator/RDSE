#include "DsCleanJit.h"
#include "DsCleanLib.h"
#include "Engine/Engine.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformFileManager.h"
#include "MaterialShared.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Misc/CommandLine.h"
#include "Misc/Compression.h"
#include "Misc/CoreDelegates.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Containers/Ticker.h"
#include "Serialization/MemoryReader.h"
#include "PipelineStateCache.h"
#include "RenderingThread.h"
#include "RHIStaticStates.h"
#include "Shader.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectGlobals.h"

#if !WITH_EDITOR && PLATFORM_WINDOWS && IS_MONOLITHIC

#include "DynamicRHI.h"
#include "D3D12Shader.h"

namespace DsCleanJitIn
{
	TAutoConsoleVariable<int32> CvJit(TEXT("ds.Jit"), 3, TEXT("Finished programs for the surface lists: 1 for the pixels, 2 for the rays, 3 both, 0 none (read when a surface is made)."));

	template<typename T, typename T::Type M> struct TOpen { friend typename T::Type Way(T) { return M; } };
#define DSOPEN(Name, Class, Member, ...) struct Name { using Type = __VA_ARGS__ Class::*; friend Type Way(Name); }; template struct TOpen<Name, &Class::Member>;
	DSOPEN(FWayResource, FShaderMapBase, Resource, TRefCountPtr<FShaderMapResource>)
	DSOPEN(FWayPointers, FShaderMapBase, PointerTable, FShaderMapPointerTable*)
	DSOPEN(FWayContent, FShaderMapBase, Content, TMemoryImageObject<FShaderMapContent>)
	DSOPEN(FWayId, FMaterialShaderMap, ShaderMapId, FMaterialShaderMapId)
	DSOPEN(FWayOwn, UMaterialInstance, StaticPermutationMaterialResources, TArray<FMaterialResource*>)
#undef DSOPEN
	struct FWayParent { using Type = bool (UMaterialInstance::*)(UMaterialInterface*, bool); friend Type Way(FWayParent); }; template struct TOpen<FWayParent, &UMaterialInstance::SetParentInternal>;

	struct FMark { uint64 A = 0, B = 0; bool operator==(const FMark& O) const { return A == O.A && B == O.B; } friend uint32 GetTypeHash(const FMark& K) { return ::GetTypeHash(K.A ^ K.B); } };

	FMark MarkOf(const TArray<uint8>& Code) { FMark K; if (Code.Num() > 20) { FMemory::Memcpy(&K.A, Code.GetData() + 4, 8); FMemory::Memcpy(&K.B, Code.GetData() + 12, 8); } return K; }

	struct FPiece { int64 At = 0; uint32 Packed = 0, Size = 0; };
	struct FList { TMap<FMark, FPiece> Of; };
	struct FBook { bool bOpen = false, bThere = false; TUniquePtr<IFileHandle> File; FCriticalSection Lock; TMap<FString, FList> Lists; TSet<FMark> Made; } GBook;
	std::atomic<int32> NPut{ 0 }, NBad{ 0 }; int32 NParents = 0, NWithout = 0; TMap<FString, TStrongObjectPtr<UMaterialInstanceConstant>> GParents; TSet<FString> GWithout;

	FString Guard() { return FPaths::ProjectSavedDir() / TEXT("ds_jit_try.txt"); } FString GMe; bool bRest = false;
	void Write(int32 N) { FFileHelper::SaveStringToFile(FString::Printf(TEXT("%d|%s"), N, *GMe), *Guard()); }
	bool Dare(const FString& Book)
	{
		GMe = GRHIAdapterName + TEXT(" ") + GRHIAdapterUserDriverVersion + TEXT(" ") + LexToString(IFileManager::Get().GetTimeStamp(*Book).ToUnixTimestamp()) + TEXT(" ") + LexToString(IFileManager::Get().GetTimeStamp(FPlatformProcess::ExecutablePath()).ToUnixTimestamp()); FString S, N; int32 T = 0; if (FFileHelper::LoadFileToString(S, *Guard()) && S.Split(TEXT("|"), &N, &S) && S == GMe) T = FCString::Atoi(*N);
		if (T == 2 || T > 4) { bRest = T == 2; UE_LOG(LogTemp, Warning, TEXT("Ds: JIT an earlier start ended before a level stood, the finished surface programs stay out this time (%d; delete %s to try again)"), T, *Guard()); return false; }
		Write(T + 1); return true;
	}

	void Open()
	{
		FBook& B = GBook; if (B.bOpen) return; B.bOpen = true;
		if (!GDynamicRHI || GDynamicRHI->GetInterfaceType() != ERHIInterfaceType::D3D12) { UE_LOG(LogTemp, Display, TEXT("Ds: JIT not on this kind of graphics interface")); return; }
		if (FParse::Param(FCommandLine::Get(), TEXT("NoJit"))) return;
		FString F; if (!FParse::Value(FCommandLine::Get(), TEXT("Dsj="), F)) F = DsCleanLib::Folder() / TEXT("Surfaces.dsj"); IPlatformFile& P = FPlatformFileManager::Get().GetPlatformFile(); B.File.Reset(P.OpenRead(*F)); if (!B.File) { UE_LOG(LogTemp, Display, TEXT("Ds: JIT no finished surface programs (%s), the material carries the lists out itself"), *F); return; }
		uint32 H[3] = {}; if (!B.File->Read((uint8*)H, 12) || H[0] != 0x314A5344 || H[1] > 64u << 20) { UE_LOG(LogTemp, Warning, TEXT("Ds: JIT %s is not what it should be"), *F); B.File.Reset(); return; }
		TArray<uint8> M; M.SetNumUninitialized(H[1]); if (!B.File->Read(M.GetData(), M.Num())) { B.File.Reset(); return; }
		FMemoryReader R(M); TArray<FMark> T; T.SetNum(H[2]); for (FMark& K : T) R << K.A << K.B; uint32 N = 0; R << N;
		for (uint32 i = 0; i < N && !R.IsError(); ++i)
		{
			uint16 L = 0; R << L; TArray<ANSICHAR> W; W.SetNumZeroed(L + 1); R.Serialize(W.GetData(), L); FList& Q = B.Lists.Add(FString(W.GetData())); uint32 C = 0; R << C;
			for (uint32 k = 0; k < C && !R.IsError(); ++k) { uint32 I = 0; FPiece S; R << I << S.At << S.Packed << S.Size; if (T.IsValidIndex(I)) Q.Of.Add(T[I], S); }
		}
		for (const FMark& K : T) B.Made.Add(K);
		if (R.IsError() || !B.Lists.Num()) { B.File.Reset(); B.Lists.Reset(); return; }
		if (!Dare(F)) { B.File.Reset(); B.Lists.Reset(); return; }
		B.bThere = true; UE_LOG(LogTemp, Display, TEXT("Ds: JIT finished programs for %d surface lists, %d machines"), B.Lists.Num(), T.Num());
	}

	bool Load(const FPiece& S, TArray<uint8>& Out)
	{
		TArray<uint8> Z; Z.SetNumUninitialized(S.Packed); { FScopeLock L(&GBook.Lock); if (!GBook.File || !GBook.File->Seek(S.At) || !GBook.File->Read(Z.GetData(), Z.Num())) return false; }
		Out.SetNumUninitialized(S.Size); return FCompression::UncompressMemory(NAME_Zlib, Out.GetData(), Out.Num(), Z.GetData(), Z.Num()) && Out.Num() > 32 && Out[0] == 'D' && Out[1] == 'X' && Out[2] == 'B' && Out[3] == 'C';
	}

	class FListShaders; TArray<FListShaders*> GShaders;

	class FListShaders final : public FShaderMapResource
	{
	public:
		FListShaders(FShaderMapResource* InFrom, const FList& InList, const FString& InName) : FShaderMapResource(InFrom->GetPlatform(), InFrom->GetNumShaders()), From(InFrom), List(InList), Name(InName) { GShaders.Add(this); }
		void Part() { From = nullptr; }
		virtual FSHAHash GetShaderHash(int32 I) override { return From ? From->GetShaderHash(I) : FSHAHash(); }
		virtual void PreloadShader(int32 I, FGraphEventArray& Out) override { if (From) From->PreloadShader(I, Out); }
		virtual void PreloadShaderMap(FGraphEventArray& Out) override { if (From) From->PreloadShaderMap(Out); }
		virtual int32 GetGroupIndexForShader(int32 I) const override { return From ? From->GetGroupIndexForShader(I) : INDEX_NONE; }
		virtual int32 GetLibraryId() const override { return From ? From->GetLibraryId() : INDEX_NONE; }
		virtual int32 GetLibraryShaderIndex(int32 I) const override { return From ? From->GetLibraryShaderIndex(I) : INDEX_NONE; }
		virtual uint32 GetShaderSizeBytes(int32 I) const override { return From ? From->GetShaderSizeBytes(I) : 0; }
		virtual FSHAHash GetShaderMapHash() const override { return From ? From->GetShaderMapHash() : FSHAHash(); }
		virtual uint32 GetSizeBytes() const override { return sizeof(*this) + GetAllocatedSize(); }
		virtual FString GetFriendlyName() const override { return TEXT("DsJit ") + Name; }
	protected:
		virtual FRHIShader* CreateRHIShaderOrCrash(int32 I, bool bRequired) override
		{
			FRHIShader* O = From ? From->GetShader(I, bRequired) : nullptr; if (!O) return nullptr;
			if (O->GetFrequency() == SF_Pixel && Ways & 1) if (FRHIShader* N = Finished(static_cast<FD3D12PixelShader*>(O), [] { return new FD3D12PixelShader(); })) return N;
#if D3D12_RHI_RAYTRACING
			if (O->GetFrequency() == SF_RayHitGroup && Ways & 2)
			{
				FD3D12RayTracingShader* H = static_cast<FD3D12RayTracingShader*>(O);
				if (FRHIShader* N = Finished(H, [H] { FD3D12RayTracingShader* N = new FD3D12RayTracingShader(SF_RayHitGroup); N->RayTracingPayloadType = H->RayTracingPayloadType; N->RayTracingPayloadSize = H->RayTracingPayloadSize; N->LocalBindingDataSize = H->LocalBindingDataSize; N->LocalRootSignature = H->LocalRootSignature; N->EntryPoint = H->EntryPoint; N->AnyHitEntryPoint = H->AnyHitEntryPoint; N->IntersectionEntryPoint = H->IntersectionEntryPoint; return N; })) return N;
			}
#endif
			O->AddRef(); return O;
		}
	private:
		template<typename T, typename F> FRHIShader* Finished(T* O, F Fresh) const
		{
			const FPiece* S = List.Of.Find(MarkOf(O->Code)); if (!S) return nullptr; TArray<uint8> C; if (!Load(*S, C)) { ++NBad; return nullptr; }
			T* N = Fresh(); static_cast<FD3D12ShaderData&>(*N) = static_cast<const FD3D12ShaderData&>(*O); static_cast<FRHIShaderData&>(*N) = static_cast<const FRHIShaderData&>(*O); N->Code = MoveTemp(C);
			N->SetNoDerivativeOps(O->HasNoDerivativeOps()); N->SetShaderBundleUsage(O->HasShaderBundleUsage()); FSHAHash H; FSHA1::HashBuffer(N->Code.GetData(), N->Code.Num(), H.Hash); N->SetHash(H);
#if RHI_INCLUDE_SHADER_DEBUG_DATA
			N->Debug.ShaderName = O->Debug.ShaderName + TEXT(" ") + Name; N->Debug.UniformBufferNames = O->Debug.UniformBufferNames; N->DebugStrideValidationData = O->DebugStrideValidationData; N->DebugSRVTypeValidationData = O->DebugSRVTypeValidationData; N->DebugUAVTypeValidationData = O->DebugUAVTypeValidationData; N->DebugUBSizeValidationData = O->DebugUBSizeValidationData;
#endif
			N->AddRef(); ++NPut; return N;
		}
		TRefCountPtr<FShaderMapResource> From; const FList& List; FString Name; const int32 Ways = CvJit.GetValueOnGameThread();
	};

	class FListMap final : public FMaterialShaderMap
	{
	public:
		FListMap(FMaterialShaderMap* From, const FList& L, const FString& Name)
		{
			this->*Way(FWayId()) = From->*Way(FWayId()); this->*Way(FWayContent()) = From->*Way(FWayContent()); this->*Way(FWayPointers()) = (From->*Way(FWayPointers()))->Clone();
			FShaderMapResource* R = new FListShaders(From->GetResource(), L, Name); this->*Way(FWayResource()) = R; BeginInitResource(R); PostFinalizeContent(); AddRef();
		}
	};

	int32 Taken(FMaterialShaderMap* Mine, FMaterialShaderMap* Plain)
	{
		auto Try = [](FMaterialShaderMap* M, bool& bHad)
		{
			TMap<FShaderId, TShaderRef<FShader>> L; M->GetShaderList(L); FRHIShader* V = nullptr; FRHIShader* P = nullptr;
			for (const auto& X : L) if (X.Key.VFType && !FCString::Strcmp(X.Key.VFType->GetName(), TEXT("FLocalVertexFactory"))) { const FString N = X.Key.Type->GetName(); if (N == TEXT("TBasePassVSFNoLightMapPolicy")) V = X.Value.GetRHIShaderBase(SF_Vertex); else if (N == TEXT("TBasePassPSFNoLightMapPolicy")) P = X.Value.GetRHIShaderBase(SF_Pixel); }
			bHad = V && P; if (!bHad) return false; bool bOk = false;
			ENQUEUE_RENDER_COMMAND(DsJitTry)([V, P, &bOk](FRHICommandListImmediate&)
			{
				FVertexDeclarationElementList E; for (uint8 i = 0; i < 16; ++i) E.Add(FVertexElement(0, i * 16, VET_Float4, i, 256));
				FGraphicsPipelineStateInitializer I; I.BoundShaderState.VertexDeclarationRHI = RHICreateVertexDeclaration(E); I.BoundShaderState.VertexShaderRHI = static_cast<FRHIVertexShader*>(V); I.BoundShaderState.PixelShaderRHI = static_cast<FRHIPixelShader*>(P); I.PrimitiveType = PT_TriangleList; I.NumSamples = 1;
				I.BlendState = TStaticBlendState<>::GetRHI(); I.RasterizerState = TStaticRasterizerState<>::GetRHI(); I.DepthStencilState = TStaticDepthStencilState<false, CF_Always>::GetRHI(); I.RenderTargetsEnabled = 8; for (int32 i = 0; i < 8; ++i) { I.RenderTargetFormats[i] = (uint8)PF_FloatRGBA; I.RenderTargetFlags[i] = TexCreate_RenderTargetable; }
				bOk = RHICreateGraphicsPipelineState(I).IsValid();
			});
			FlushRenderingCommands(); return bOk;
		};
		bool bHad = false, bToo = false; const int32 Was = NPut.load(); const bool bMine = Try(Mine, bHad); if (!bHad || NPut.load() == Was) return 0; if (bMine) { UE_LOG(LogTemp, Display, TEXT("Ds: JIT the first finished program is taken by %s"), *GRHIAdapterName); return 1; }
		if (!Try(Plain, bToo)) { UE_LOG(LogTemp, Display, TEXT("Ds: JIT the try says nothing here (the material's own program is refused in it as well)")); return 1; }
		UE_LOG(LogTemp, Warning, TEXT("Ds: JIT this computer refuses the finished surface programs (%s, driver %s): the material carries the lists out itself"), *GRHIAdapterName, *GRHIAdapterUserDriverVersion); return -1;
	}
}
using namespace DsCleanJitIn;

UMaterialInterface* DsCleanJit::For(UMaterialInterface* Base, const FString& List)
{
	if (!Base || !CvJit.GetValueOnGameThread()) return Base; Open(); if (!GBook.bThere) return Base;
	const FString Key = Base->GetName() + TEXT(" ") + List; if (const auto* P = GParents.Find(Key)) return P->Get(); if (GWithout.Contains(Key)) return Base;
	const FList* L = GBook.Lists.Find(List); FMaterialResource* R = L ? Base->GetMaterialResource(GMaxRHIShaderPlatform) : nullptr; FMaterialShaderMap* M = R ? R->GetGameThreadShaderMap() : nullptr;
	if (!M || !M->GetResource() || !M->GetFrozenContentSize()) { GWithout.Add(Key); ++NWithout; if (NWithout < 9) UE_LOG(LogTemp, Display, TEXT("Ds: JIT no finished program for %s"), *Key); return Base; }
	FListMap* Mine = new FListMap(M, *L, List); static bool bTried = false; if (!bTried) { const int32 T = Taken(Mine, M); bTried = T != 0; if (T < 0) { GBook.bThere = false; IFileManager::Get().Delete(*Guard(), false, false, true); return Base; } }
	UMaterialInstanceConstant* J = NewObject<UMaterialInstanceConstant>(GetTransientPackage(), FName(*(TEXT("DsJit_") + Base->GetName() + TEXT("_") + List)));
	J->Parent = Base; J->UpdateOverridableBaseProperties();
	FMaterialResource* Q = new FMaterialResource(); Q->SetMaterial(Base->GetMaterial(), J, GMaxRHIShaderPlatform); Q->SetInlineShaderMap(Mine); Q->SetGameThreadShaderMap(Q->GetGameThreadShaderMap());
	(J->*Way(FWayOwn())).Add(Q); J->bHasStaticPermutationResource = true; J->Parent = nullptr; (J->*Way(FWayParent()))(Base, false); J->AddToRoot(); GParents.Add(Key, TStrongObjectPtr<UMaterialInstanceConstant>(J)); ++NParents; return J;
}

void DsCleanJit::Tell()
{
	if (GBook.bThere) UE_LOG(LogTemp, Display, TEXT("Ds: JIT %d surface kinds with finished programs, %d without; %d programs put in, %d unreadable"), NParents, NWithout, NPut.load(), NBad.load());
	if (NParents && !NPut.load()) UE_LOG(LogTemp, Warning, TEXT("Ds: JIT none of the finished programs fits: they were made for other shaders than this game has (clean/make_jit_codes.py after every cook that changes M_ops); the material carries the lists out itself"));
}

void DsCleanJit::Codes(const FString& File)
{
#if !UE_BUILD_SHIPPING
	FString T; TArray<uint8> B; TMap<FMark, int32> At; int32 N = 0;
	for (const TCHAR* K : { TEXT(""), TEXT("_water"), TEXT("_water_move"), TEXT("_glass"), TEXT("_light"), TEXT("_sky"), TEXT("_cut"), TEXT("_sky_cut"), TEXT("_cube"), TEXT("_cut_cube"), TEXT("_glass_cube") }) for (int32 P : { 5, 8, 16, 32 }) for (const TCHAR* E : { TEXT(""), TEXT("_2s"), TEXT("_gone") })
	{
		const FString Nm = FString::Printf(TEXT("M_ops%s%d%s"), K, P, E); UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Ds/clean/%s.%s"), *Nm, *Nm), nullptr, LOAD_NoWarn | LOAD_Quiet); FMaterialResource* R = M ? M->GetMaterialResource(GMaxRHIShaderPlatform) : nullptr;
		FMaterialShaderMap* S = R ? R->GetGameThreadShaderMap() : nullptr; if (!S) continue; TMap<FShaderId, TShaderRef<FShader>> L; S->GetShaderList(L); ++N;
		for (const auto& X : L)
		{
			const EShaderFrequency F = X.Key.Type->GetFrequency(); if (F != SF_Pixel && F != SF_RayHitGroup) continue; FRHIShader* O = X.Value.GetRHIShaderBase(F); if (!O) continue;
			const TArray<uint8>& C = F == SF_Pixel ? static_cast<FD3D12PixelShader*>(O)->Code : static_cast<FD3D12RayTracingShader*>(O)->Code; int32* I = At.Find(MarkOf(C)); if (!I) { I = &At.Add(MarkOf(C), At.Num()); int32 Z = C.Num(); B.Append((uint8*)&Z, 4); B.Append(C); }
			T += FString::Printf(TEXT("%s|%s|%s|%d|%d|%d|%d\n"), *Nm, X.Key.VFType ? X.Key.VFType->GetName() : TEXT("-"), X.Key.Type->GetName(), X.Key.PermutationId, (int32)F, *I, C.Num());
		}
	}
	FFileHelper::SaveStringToFile(T, *(File + TEXT(".txt"))); FFileHelper::SaveArrayToFile(B, *(File + TEXT(".bin"))); UE_LOG(LogTemp, Display, TEXT("Ds: JIT %d materials, %d different programs, %.1f MB written to %s"), N, At.Num(), B.Num() / 1048576.f, *File);
#endif
}

static struct FDsJitAuto { FDsJitAuto() { FCoreDelegates::OnPostEngineInit.AddLambda([]
{
	FString F; if (FParse::Value(FCommandLine::Get(), TEXT("JitCodes="), F)) { DsCleanJit::Codes(F); FPlatformMisc::RequestExit(false); return; }
	FCoreDelegates::OnEnginePreExit.AddLambda([] { if (GBook.bThere) IFileManager::Get().Delete(*Guard(), false, false, true); FlushRenderingCommands(); for (FListShaders* S : GShaders) S->Part(); });
	FCoreUObjectDelegates::PostLoadMapWithWorld.AddLambda([](UWorld*) { FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float) { DsCleanJit::Tell(); if (NPut.load()) IFileManager::Get().Delete(*Guard(), false, false, true); else if (bRest) Write(3); return false; }), 20.f); });
}); } } GDsJitAuto;

#else
UMaterialInterface* DsCleanJit::For(UMaterialInterface* Base, const FString&) { return Base; }
void DsCleanJit::Tell() {}
void DsCleanJit::Codes(const FString&) {}
#endif
