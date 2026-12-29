#include "DsFxRun.h"
#include <atomic>
#include "ID3D12DynamicRHI.h"
#include "RenderingThread.h"
#include "RHICommandList.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Containers/Ticker.h"
#include "SceneViewExtension.h"
#include "SceneView.h"
#include "SceneManagement.h"
#include "SceneTexturesConfig.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "PostProcess/PostProcessInputs.h"
#include "HAL/PlatformTime.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/SkeletalMesh.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ScopeLock.h"
#include "RHIResourceUtils.h"
#include "DsFxQuads.h"

namespace
{
	enum : uint32
	{
		kMem = 1, kChunkTab = 2, kResTab = 3, kMiss = 4, kNullMem = 5, kDirty = 6, kLines = 7, kSampTab = 8, kQuadsUav = 9, kQuadTexUav = 299,
		kNullSrv = 10, kNullUav = 40, kLod = 105, kTex0 = 300, kHeapSize = 2048, kSamp0 = 2, kSampHeap = 64,
	};
	constexpr uint64 kResTabBytes = 1024 * 16, kSampTabBytes = 1024 * 16, kMissBytes = 1024 * 1024, kMissCap = 21000;

	struct FProbe { FString Name; uint64 Off = 0, Bytes = 0, BackOff = 0; };
	struct FTex { uint32 A[4] = {}, B[4] = {}, Usage = 0, Kind = 0; FString Dds; };
	struct FSamp { uint32 S[4] = {}, Usage = 0; };
	struct FDraw { uint64 Vs = 0, Ps = 0, Ind = 0; uint32 Prim = 0, Blend = 0; uint32 VsUd[16] = {}, PsUd[16] = {}; };
	constexpr uint32 kRtW = 3840, kRtH = 2160;
	struct FDisp { uint64 Hash = 0; uint32 G[3] = {}; uint64 Ind = 0; uint32 Ud[16] = {}; };
	struct FPack
	{
		FString Dir;
		TArray64<uint8> Mem;
		TMap<uint64, int64> Delta;
		uint64 Base = 0; uint32 NChunks = 0;
		TArray<FDisp> List;
		TArray<FProbe> Probe;
		TMap<uint64, TArray<uint8>> Dxil;
		TArray<FTex> Tex;
		TArray<FSamp> Samp;
		TArray<FDraw> Draws;
		TMap<uint64, TArray<uint8>> GfxDxil;
		int32 Times = 1;
		bool bLive = false;
		uint64 Packed(uint64 A) const { const int64* D = Delta.Find(A >> 26); return D ? uint64(int64(A & 0x3ffffff) + *D) : ~0ull; }
	};

	struct FRun
	{
		TRefCountPtr<ID3D12RootSignature> Root;
		TRefCountPtr<ID3D12CommandSignature> DispSig;
		TRefCountPtr<ID3D12DescriptorHeap> Heap, SampHeap;
		TRefCountPtr<ID3D12Resource> Mem, AuxR, AuxW, Up, Arg, Back;
		TArray<TRefCountPtr<ID3D12Resource>> Tex, TexUp;
		TArray<TRefCountPtr<ID3D12Resource>> Rw; TMap<uint64, int32> RwAt;
		TRefCountPtr<ID3D12RootSignature> GfxRoot;
		TRefCountPtr<ID3D12CommandSignature> DrawSig;
		TMap<uint64, TRefCountPtr<ID3D12PipelineState>> GfxPso;
		TArray<TRefCountPtr<ID3D12Resource>> Rt;
		TRefCountPtr<ID3D12DescriptorHeap> RtvHeap;
		TRefCountPtr<ID3D12Fence> Fence;
		uint64 FenceVal = 0;
		TMap<uint64, TRefCountPtr<ID3D12PipelineState>> Pso;
		uint64 BackBytes = 0;
	};
	FRun* GRun = nullptr;
	uint64 GUploadSignal = 0;

	TRefCountPtr<ID3D12Resource> Buf(ID3D12Device* Dev, uint64 Bytes, D3D12_HEAP_TYPE Heap, D3D12_RESOURCE_STATES St, bool bUav)
	{
		D3D12_HEAP_PROPERTIES Hp{}; Hp.Type = Heap;
		D3D12_RESOURCE_DESC Rd{}; Rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER; Rd.Width = FMath::Max<uint64>(Bytes, 256);
		Rd.Height = 1; Rd.DepthOrArraySize = 1; Rd.MipLevels = 1; Rd.SampleDesc.Count = 1; Rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
		Rd.Flags = bUav ? D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS : D3D12_RESOURCE_FLAG_NONE;
		TRefCountPtr<ID3D12Resource> R;
		if (FAILED(Dev->CreateCommittedResource(&Hp, D3D12_HEAP_FLAG_NONE, &Rd, St, nullptr, IID_PPV_ARGS(R.GetInitReference()))))
			UE_LOG(LogTemp, Error, TEXT("Ds: FXRUN buffer of %llu bytes failed"), Bytes);
		return R;
	}
	D3D12_CPU_DESCRIPTOR_HANDLE Slot(ID3D12Device* Dev, ID3D12DescriptorHeap* H, uint32 I)
	{
		D3D12_CPU_DESCRIPTOR_HANDLE C = H->GetCPUDescriptorHandleForHeapStart();
		C.ptr += SIZE_T(I) * Dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
		return C;
	}
	void RawUav(ID3D12Device* Dev, ID3D12DescriptorHeap* H, uint32 I, ID3D12Resource* R, uint64 Off, uint64 Bytes)
	{
		D3D12_UNORDERED_ACCESS_VIEW_DESC U{}; U.Format = DXGI_FORMAT_R32_TYPELESS; U.ViewDimension = D3D12_UAV_DIMENSION_BUFFER;
		U.Buffer.FirstElement = Off / 4; U.Buffer.NumElements = UINT(Bytes / 4); U.Buffer.Flags = D3D12_BUFFER_UAV_FLAG_RAW;
		Dev->CreateUnorderedAccessView(R, nullptr, &U, Slot(Dev, H, I));
	}
	void RawSrv(ID3D12Device* Dev, ID3D12DescriptorHeap* H, uint32 I, ID3D12Resource* R, uint64 Off, uint64 Bytes)
	{
		D3D12_SHADER_RESOURCE_VIEW_DESC S{}; S.Format = DXGI_FORMAT_R32_TYPELESS; S.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
		S.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
		S.Buffer.FirstElement = Off / 4; S.Buffer.NumElements = UINT(Bytes / 4); S.Buffer.Flags = D3D12_BUFFER_SRV_FLAG_RAW;
		Dev->CreateShaderResourceView(R, &S, Slot(Dev, H, I));
	}
	void Barrier(ID3D12GraphicsCommandList* CL, ID3D12Resource* R, D3D12_RESOURCE_STATES A, D3D12_RESOURCE_STATES B)
	{
		D3D12_RESOURCE_BARRIER X{}; X.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION; X.Transition.pResource = R;
		X.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES; X.Transition.StateBefore = A; X.Transition.StateAfter = B;
		CL->ResourceBarrier(1, &X);
	}
	void UavBarrier(ID3D12GraphicsCommandList* CL, ID3D12Resource* R)
	{
		D3D12_RESOURCE_BARRIER X{}; X.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV; X.UAV.pResource = R; CL->ResourceBarrier(1, &X);
	}

	void RwRead(ID3D12GraphicsCommandList* CL, const TArray<TRefCountPtr<ID3D12Resource>>& Rw, bool bToRead)
	{
		const D3D12_RESOURCE_STATES Sr = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
		for (const auto& T : Rw) if (T) Barrier(CL, T, bToRead ? D3D12_RESOURCE_STATE_UNORDERED_ACCESS : Sr, bToRead ? Sr : D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	}

	uint32 HMix(uint32 h, uint32 x) { return (h ^ x) * 16777619u; }
	uint32 HMix2(uint32 h, uint32 x) { h += x * 0x85ebca6bu; return ((h << 13) | (h >> 19)) * 5u + 0xe6546b64u; }
	void HashKey(const uint32 A[4], const uint32 Bin[4], uint32 Usage, uint32& H1, uint32& H2)
	{
		uint32 B[4] = {Bin[0], Bin[1], Bin[2], Bin[3]};
		if ((Usage & 0x20u) == 0u) { B[1] &= ~0x02000000u; B[2] &= ~0xFFu; }
		H1 = 2166136261u; H2 = 0x9e3779b9u;
		for (int k = 0; k < 4; ++k) { H1 = HMix(H1, A[k]); H2 = HMix2(H2, A[k]); }
		for (int k = 0; k < 4; ++k) { H1 = HMix(H1, B[k]); H2 = HMix2(H2, B[k]); }
		H1 = HMix(H1, Usage); H2 = HMix2(H2, Usage);
	}
	uint32 TableSlot(uint32 h1, uint32 h2) { uint32 h = h1 ^ h2; h ^= h >> 16; h *= 0x85ebca6bu; h ^= h >> 13; h *= 0xc2b2ae35u; h ^= h >> 16; return h; }
	void TablePut(uint32* T, uint32 Mask, uint32 H1, uint32 H2, uint32 Z, uint32 W)
	{
		const uint32 Ts = TableSlot(H1, H2);
		for (uint32 p = 0; p < 8; ++p) { uint32* E = T + ((Ts + p) & Mask) * 4; if ((E[0] == 0 && E[1] == 0) || (E[0] == H1 && E[1] == H2)) { E[0] = H1; E[1] = H2; E[2] = Z; E[3] = W; return; } }
		UE_LOG(LogTemp, Warning, TEXT("Ds: FXRUN table full near slot %u"), Ts & Mask);
	}

	D3D12_SAMPLER_DESC Sampler(const uint32* s, bool bCmp)
	{
		const uint32 Clamp[3] = {s[0] & 7, (s[0] >> 3) & 7, (s[0] >> 6) & 7}, Aniso = (s[0] >> 9) & 7, Cmpf = (s[0] >> 12) & 7;
		int32 Bias = int32(s[2] & 0x3FFF); if (Bias & 0x2000) Bias -= 0x4000;
		const uint32 Mag = (s[2] >> 20) & 3, Min = (s[2] >> 22) & 3, Mip = (s[2] >> 26) & 3, Border = (s[3] >> 30) & 3;
		static const D3D12_TEXTURE_ADDRESS_MODE Am[8] = {D3D12_TEXTURE_ADDRESS_MODE_WRAP, D3D12_TEXTURE_ADDRESS_MODE_MIRROR, D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
			D3D12_TEXTURE_ADDRESS_MODE_MIRROR_ONCE, D3D12_TEXTURE_ADDRESS_MODE_CLAMP, D3D12_TEXTURE_ADDRESS_MODE_MIRROR_ONCE, D3D12_TEXTURE_ADDRESS_MODE_BORDER, D3D12_TEXTURE_ADDRESS_MODE_MIRROR_ONCE};
		D3D12_SAMPLER_DESC Sd{};
		const D3D12_FILTER_REDUCTION_TYPE Red = bCmp ? D3D12_FILTER_REDUCTION_TYPE_COMPARISON : D3D12_FILTER_REDUCTION_TYPE_STANDARD;
		if (Aniso && (Min >= 2 || Mag >= 2)) { Sd.Filter = D3D12_ENCODE_ANISOTROPIC_FILTER(Red); Sd.MaxAnisotropy = FMath::Min(1u << Aniso, 16u); }
		else
		{
			auto Lin = [](uint32 f) { return (f & 1) ? D3D12_FILTER_TYPE_LINEAR : D3D12_FILTER_TYPE_POINT; };
			Sd.Filter = D3D12_ENCODE_BASIC_FILTER(Lin(Min), Lin(Mag), Mip == 2 ? D3D12_FILTER_TYPE_LINEAR : D3D12_FILTER_TYPE_POINT, Red);
			Sd.MaxAnisotropy = 1;
		}
		Sd.AddressU = Am[Clamp[0]]; Sd.AddressV = Am[Clamp[1]]; Sd.AddressW = Am[Clamp[2]];
		Sd.MipLODBias = float(Bias) / 256.0f;
		Sd.ComparisonFunc = bCmp ? D3D12_COMPARISON_FUNC(Cmpf + 1) : D3D12_COMPARISON_FUNC_NEVER;
		const float Bc = Border == 2 ? 1.0f : 0.0f, Ba = Border == 0 ? 0.0f : 1.0f;
		Sd.BorderColor[0] = Sd.BorderColor[1] = Sd.BorderColor[2] = Bc; Sd.BorderColor[3] = Ba;
		Sd.MinLOD = float(s[1] & 0xFFF) / 256.0f;
		Sd.MaxLOD = Mip == 0 ? Sd.MinLOD : float((s[1] >> 12) & 0xFFF) / 256.0f;
		return Sd;
	}

	D3D12_SRV_DIMENSION LoadDds(ID3D12Device* Dev, const FString& Path, TRefCountPtr<ID3D12Resource>& Out, TRefCountPtr<ID3D12Resource>& Up,
		TArray<D3D12_PLACED_SUBRESOURCE_FOOTPRINT>& Fp, DXGI_FORMAT& Fmt, uint32& Mips, uint32& Layers)
	{
		if (Path.StartsWith(TEXT("array:")))
		{
			TArray<FString> L; FFileHelper::LoadFileToStringArray(L, *Path.Mid(6));
			if (L.Num() < 2) return D3D12_SRV_DIMENSION_UNKNOWN;
			TArray<FString> H0; L[0].ParseIntoArrayWS(H0);
			if (H0.Num() < 5) return D3D12_SRV_DIMENSION_UNKNOWN;
			Layers = FCString::Atoi(*H0[0]); const uint32 Ww = FCString::Atoi(*H0[1]), Hh = FCString::Atoi(*H0[2]); Fmt = DXGI_FORMAT(FCString::Atoi(*H0[3])); Mips = FCString::Atoi(*H0[4]);
			D3D12_RESOURCE_DESC Rd{}; Rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D; Rd.Width = Ww; Rd.Height = Hh; Rd.DepthOrArraySize = UINT16(Layers);
			Rd.MipLevels = UINT16(Mips); Rd.Format = Fmt; Rd.SampleDesc.Count = 1;
			D3D12_HEAP_PROPERTIES Hp{}; Hp.Type = D3D12_HEAP_TYPE_DEFAULT;
			if (FAILED(Dev->CreateCommittedResource(&Hp, D3D12_HEAP_FLAG_NONE, &Rd, D3D12_RESOURCE_STATE_COMMON, nullptr, IID_PPV_ARGS(Out.GetInitReference())))) return D3D12_SRV_DIMENSION_UNKNOWN;
			const uint32 NSub = Mips * Layers;
			Fp.SetNum(NSub); TArray<UINT> Rows; Rows.SetNum(NSub); TArray<UINT64> RowBytes; RowBytes.SetNum(NSub); UINT64 Total = 0;
			Dev->GetCopyableFootprints(&Rd, 0, NSub, 0, Fp.GetData(), Rows.GetData(), RowBytes.GetData(), &Total);
			Up = Buf(Dev, Total, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ, false);
			if (!Up) return D3D12_SRV_DIMENSION_UNKNOWN;
			uint8* Map = nullptr; D3D12_RANGE None{0, 0}; Up->Map(0, &None, reinterpret_cast<void**>(&Map));
			FMemory::Memzero(Map, Total);
			int32 Filled = 0;
			for (int32 li = 1; li < L.Num(); ++li)
			{
				TArray<FString> W; L[li].ParseIntoArray(W, TEXT("\t"));
				if (W.Num() < 2) continue;
				const uint32 Layer = FCString::Atoi(*W[0]); if (Layer >= Layers) continue;
				TArray64<uint8> F;
				if (!FFileHelper::LoadFileToArray(F, *W[1]) || F.Num() < 148) continue;
				const uint32* Hd = reinterpret_cast<const uint32*>(F.GetData());
				if (Hd[3] != Hh || Hd[4] != Ww || DXGI_FORMAT(Hd[32]) != Fmt) { UE_LOG(LogTemp, Warning, TEXT("Ds: FXRUN array layer %u: %s is not %ux%u fmt %d"), Layer, *W[1], Ww, Hh, int(Fmt)); continue; }
				const uint32 FMips = FMath::Max(1u, Hd[7]);
				int64 Src = 148;
				for (uint32 m = 0; m < FMips; ++m)
				{
					const bool bKeep = m < Mips; const uint32 i = Layer * Mips + m;
					const uint32 Bw = FMath::Max(1u, Ww >> m), Bh = FMath::Max(1u, Hh >> m);
					const bool bBc = Fmt >= 70 && Fmt <= 84 || Fmt >= 94 && Fmt <= 99;
					const uint32 BlkB = (Fmt >= 70 && Fmt <= 72) || (Fmt >= 79 && Fmt <= 81) ? 8 : 16;
					const uint64 RowB = bBc ? uint64((Bw + 3) / 4) * BlkB : uint64(Bw) * 4; const uint32 NRows = bBc ? (Bh + 3) / 4 : Bh;
					for (uint32 r = 0; r < NRows; ++r)
					{
						if (Src + int64(RowB) > F.Num()) break;
						if (bKeep && r < Rows[i]) FMemory::Memcpy(Map + Fp[i].Offset + uint64(r) * Fp[i].Footprint.RowPitch, F.GetData() + Src, FMath::Min<uint64>(RowB, RowBytes[i]));
						Src += RowB;
					}
				}
				++Filled;
			}
			Up->Unmap(0, nullptr);
			UE_LOG(LogTemp, Log, TEXT("Ds: FXRUN particle texture array: %d of %u layers from original files"), Filled, Layers);
			return D3D12_SRV_DIMENSION_TEXTURE2DARRAY;
		}
		if (Path.StartsWith(TEXT("const:")))
		{
			TArray<FString> V; Path.Mid(6).ParseIntoArray(V, TEXT(","));
			const bool b3 = V.Num() > 4 && V[4] == TEXT("3d");
			float Px[4] = {0, 0, 0, 0}; for (int k = 0; k < 4 && k < V.Num(); ++k) Px[k] = FCString::Atof(*V[k]);
			D3D12_RESOURCE_DESC Rd{}; Rd.Dimension = b3 ? D3D12_RESOURCE_DIMENSION_TEXTURE3D : D3D12_RESOURCE_DIMENSION_TEXTURE2D;
			Rd.Width = 1; Rd.Height = 1; Rd.DepthOrArraySize = 1; Rd.MipLevels = 1; Rd.Format = DXGI_FORMAT_R32G32B32A32_FLOAT; Rd.SampleDesc.Count = 1;
			D3D12_HEAP_PROPERTIES Hp{}; Hp.Type = D3D12_HEAP_TYPE_DEFAULT;
			if (FAILED(Dev->CreateCommittedResource(&Hp, D3D12_HEAP_FLAG_NONE, &Rd, D3D12_RESOURCE_STATE_COMMON, nullptr, IID_PPV_ARGS(Out.GetInitReference())))) return D3D12_SRV_DIMENSION_UNKNOWN;
			Fp.SetNum(1); UINT Rows = 0; UINT64 RowB = 0, Total = 0;
			Dev->GetCopyableFootprints(&Rd, 0, 1, 0, Fp.GetData(), &Rows, &RowB, &Total);
			Up = Buf(Dev, Total, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ, false);
			uint8* Map = nullptr; D3D12_RANGE None{0, 0}; Up->Map(0, &None, reinterpret_cast<void**>(&Map)); FMemory::Memcpy(Map + Fp[0].Offset, Px, 16); Up->Unmap(0, nullptr);
			Fmt = Rd.Format; Mips = 1; Layers = 1;
			return b3 ? D3D12_SRV_DIMENSION_TEXTURE3D : D3D12_SRV_DIMENSION_TEXTURE2D;
		}
		TArray64<uint8> F;
		if (!FFileHelper::LoadFileToArray(F, *Path) || F.Num() < 148) return D3D12_SRV_DIMENSION_UNKNOWN;
		const uint32* H = reinterpret_cast<const uint32*>(F.GetData());
		if (H[0] != 0x20534444 || H[21] != 0x30315844) return D3D12_SRV_DIMENSION_UNKNOWN;
		const uint32 Hh = H[3], Ww = H[4], Dd = FMath::Max(1u, H[6]); Mips = FMath::Max(1u, H[7]);
		Fmt = DXGI_FORMAT(H[32]); const uint32 Dim = H[33], Misc = H[34]; Layers = FMath::Max(1u, H[35]) * ((Misc & 4) ? 6u : 1u);
		const bool b3d = Dim == 4;
		D3D12_RESOURCE_DESC Rd{}; Rd.Dimension = b3d ? D3D12_RESOURCE_DIMENSION_TEXTURE3D : D3D12_RESOURCE_DIMENSION_TEXTURE2D;
		Rd.Width = Ww; Rd.Height = Hh; Rd.DepthOrArraySize = UINT16(b3d ? Dd : Layers); Rd.MipLevels = UINT16(Mips); Rd.Format = Fmt; Rd.SampleDesc.Count = 1;
		D3D12_HEAP_PROPERTIES Hp{}; Hp.Type = D3D12_HEAP_TYPE_DEFAULT;
		if (FAILED(Dev->CreateCommittedResource(&Hp, D3D12_HEAP_FLAG_NONE, &Rd, D3D12_RESOURCE_STATE_COMMON, nullptr, IID_PPV_ARGS(Out.GetInitReference())))) return D3D12_SRV_DIMENSION_UNKNOWN;
		const uint32 NSub = Mips * (b3d ? 1 : Layers);
		Fp.SetNum(NSub); TArray<UINT> Rows; Rows.SetNum(NSub); TArray<UINT64> RowBytes; RowBytes.SetNum(NSub); UINT64 Total = 0;
		Dev->GetCopyableFootprints(&Rd, 0, NSub, 0, Fp.GetData(), Rows.GetData(), RowBytes.GetData(), &Total);
		Up = Buf(Dev, Total, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ, false);
		if (!Up) return D3D12_SRV_DIMENSION_UNKNOWN;
		uint8* Map = nullptr; D3D12_RANGE None{0, 0}; Up->Map(0, &None, reinterpret_cast<void**>(&Map));
		int64 Src = 148;
		for (uint32 i = 0; i < NSub; ++i)
		{
			const uint32 Slices = b3d ? Fp[i].Footprint.Depth : 1;
			for (uint32 z = 0; z < Slices; ++z)
				for (uint32 r = 0; r < Rows[i]; ++r)
				{
					if (Src + int64(RowBytes[i]) > F.Num()) { Up->Unmap(0, nullptr); return D3D12_SRV_DIMENSION_UNKNOWN; }
					FMemory::Memcpy(Map + Fp[i].Offset + (uint64(z) * Rows[i] + r) * Fp[i].Footprint.RowPitch, F.GetData() + Src, RowBytes[i]);
					Src += RowBytes[i];
				}
		}
		Up->Unmap(0, nullptr);
		if (b3d) return D3D12_SRV_DIMENSION_TEXTURE3D;
		return Layers > 1 ? D3D12_SRV_DIMENSION_TEXTURE2DARRAY : D3D12_SRV_DIMENSION_TEXTURE2D;
	}

	bool Load(FPack& P)
	{
		if (!FFileHelper::LoadFileToArray(P.Mem, *(P.Dir / TEXT("mem.bin")))) return false;
		TArray<FString> L;
		FFileHelper::LoadFileToStringArray(L, *(P.Dir / TEXT("base.txt")));
		if (!L.Num()) return false;
		{ TArray<FString> W; L[0].ParseIntoArrayWS(W); P.Base = FCString::Strtoui64(*W[0], nullptr, 16); P.NChunks = (uint32)FCString::Atoi(*W[1]); }
		FFileHelper::LoadFileToStringArray(L, *(P.Dir / TEXT("chunks.txt")));
		for (const FString& S : L) { TArray<FString> W; S.ParseIntoArrayWS(W); if (W.Num() == 2) P.Delta.Add(FCString::Strtoui64(*W[0], nullptr, 10), FCString::Atoi64(*W[1])); }
		FFileHelper::LoadFileToStringArray(L, *(P.Dir / TEXT("list.txt")));
		for (const FString& S : L)
		{
			TArray<FString> W; S.ParseIntoArrayWS(W);
			if (W.Num() < 21) continue;
			FDisp D; D.Hash = FCString::Strtoui64(*W[0], nullptr, 16);
			for (int32 k = 0; k < 3; ++k) D.G[k] = (uint32)FCString::Atoi(*W[1 + k]);
			D.Ind = FCString::Strtoui64(*W[4], nullptr, 16);
			for (int32 k = 0; k < 16; ++k) D.Ud[k] = (uint32)FCString::Strtoui64(*W[5 + k], nullptr, 16);
			P.List.Add(D);
			if (!P.Dxil.Contains(D.Hash))
			{
				TArray<uint8> B;
				if (!FFileHelper::LoadFileToArray(B, *(P.Dir / TEXT("dxil") / (W[0] + TEXT(".dxil"))))) { UE_LOG(LogTemp, Error, TEXT("Ds: FXRUN no dxil %s"), *W[0]); return false; }
				P.Dxil.Add(D.Hash, MoveTemp(B));
			}
		}
		L.Reset(); FFileHelper::LoadFileToStringArray(L, *(P.Dir / TEXT("draws.txt")));
		for (const FString& S : L)
		{
			TArray<FString> W; S.ParseIntoArrayWS(W);
			if (W.Num() < 38) continue;
			FDraw Dr; Dr.Vs = FCString::Strtoui64(*W[0], nullptr, 16); Dr.Ps = FCString::Strtoui64(*W[1], nullptr, 16); Dr.Ind = FCString::Strtoui64(*W[2], nullptr, 16);
			Dr.Prim = (uint32)FCString::Atoi(*W[3]); Dr.Blend = (uint32)FCString::Strtoui64(*W[4], nullptr, 16);
			for (int32 k = 0; k < 16; ++k) { Dr.VsUd[k] = (uint32)FCString::Strtoui64(*W[6 + k], nullptr, 16); Dr.PsUd[k] = (uint32)FCString::Strtoui64(*W[22 + k], nullptr, 16); }
			for (int32 k = 0; k < 2; ++k)
				if (!P.GfxDxil.Contains(k ? Dr.Ps : Dr.Vs))
				{
					TArray<uint8> B;
					if (!FFileHelper::LoadFileToArray(B, *(P.Dir / TEXT("dxil") / (W[k] + TEXT(".dxil"))))) { UE_LOG(LogTemp, Error, TEXT("Ds: FXRUN no dxil %s"), *W[k]); return false; }
					P.GfxDxil.Add(k ? Dr.Ps : Dr.Vs, MoveTemp(B));
				}
			P.Draws.Add(Dr);
		}
		L.Reset(); FFileHelper::LoadFileToStringArray(L, *(P.Dir / TEXT("textures.txt")));
		for (const FString& S : L)
		{
			TArray<FString> W; S.ParseIntoArray(W, TEXT("\t"));
			if (W.Num() < 4) continue;
			TArray<FString> X; W[0].ParseIntoArrayWS(X);
			if (X.Num() < 10) continue;
			if (X[0] == TEXT("tex")) { FTex T; for (int k = 0; k < 4; ++k) { T.A[k] = (uint32)FCString::Strtoui64(*X[1 + k], nullptr, 16); T.B[k] = (uint32)FCString::Strtoui64(*X[5 + k], nullptr, 16); }
				T.Usage = (uint32)FCString::Strtoui64(*X[9], nullptr, 16); T.Kind = (uint32)FCString::Atoi(*W[1]); T.Dds = W[3]; P.Tex.Add(T); }
		}
		for (const FString& S : L)
		{
			TArray<FString> X; S.ParseIntoArrayWS(X);
			if (X.Num() >= 6 && X[0] == TEXT("samp")) { FSamp Q; for (int k = 0; k < 4; ++k) Q.S[k] = (uint32)FCString::Strtoui64(*X[1 + k], nullptr, 16); Q.Usage = (uint32)FCString::Strtoui64(*X[5], nullptr, 16); P.Samp.Add(Q); }
		}
		FFileHelper::LoadFileToStringArray(L, *(P.Dir / TEXT("probe.txt")));
		for (const FString& S : L) { TArray<FString> W; S.ParseIntoArrayWS(W); if (W.Num() == 3) { FProbe Q; Q.Name = W[0]; Q.Off = FCString::Strtoui64(*W[1], nullptr, 10); Q.Bytes = FCString::Strtoui64(*W[2], nullptr, 10); P.Probe.Add(Q); } }
		return P.List.Num() > 0;
	}

	bool Init(ID3D12Device* Dev)
	{
		if (GRun) return true;
		FRun* R = new FRun;

		D3D12_ROOT_PARAMETER1 Rp{}; Rp.ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
		Rp.Constants.ShaderRegister = 0; Rp.Constants.RegisterSpace = 0; Rp.Constants.Num32BitValues = 38; Rp.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
		D3D12_VERSIONED_ROOT_SIGNATURE_DESC Rs{}; Rs.Version = D3D_ROOT_SIGNATURE_VERSION_1_1;
		Rs.Desc_1_1.NumParameters = 1; Rs.Desc_1_1.pParameters = &Rp;
		Rs.Desc_1_1.Flags = D3D12_ROOT_SIGNATURE_FLAG_CBV_SRV_UAV_HEAP_DIRECTLY_INDEXED | D3D12_ROOT_SIGNATURE_FLAG_SAMPLER_HEAP_DIRECTLY_INDEXED;
		TRefCountPtr<ID3DBlob> Blob, Err;
		if (FAILED(D3D12SerializeVersionedRootSignature(&Rs, Blob.GetInitReference(), Err.GetInitReference())) ||
			FAILED(Dev->CreateRootSignature(0, Blob->GetBufferPointer(), Blob->GetBufferSize(), IID_PPV_ARGS(R->Root.GetInitReference()))))
		{ UE_LOG(LogTemp, Error, TEXT("Ds: FXRUN root signature failed")); delete R; return false; }
		D3D12_INDIRECT_ARGUMENT_DESC Ia{}; Ia.Type = D3D12_INDIRECT_ARGUMENT_TYPE_DISPATCH;
		D3D12_COMMAND_SIGNATURE_DESC Cs{}; Cs.ByteStride = sizeof(D3D12_DISPATCH_ARGUMENTS); Cs.NumArgumentDescs = 1; Cs.pArgumentDescs = &Ia;
		if (FAILED(Dev->CreateCommandSignature(&Cs, nullptr, IID_PPV_ARGS(R->DispSig.GetInitReference())))) { delete R; return false; }
		D3D12_DESCRIPTOR_HEAP_DESC Hd{}; Hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV; Hd.NumDescriptors = kHeapSize; Hd.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
		if (FAILED(Dev->CreateDescriptorHeap(&Hd, IID_PPV_ARGS(R->Heap.GetInitReference())))) { delete R; return false; }
		Hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER; Hd.NumDescriptors = kSampHeap;
		if (FAILED(Dev->CreateDescriptorHeap(&Hd, IID_PPV_ARGS(R->SampHeap.GetInitReference())))) { delete R; return false; }
		if (FAILED(Dev->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(R->Fence.GetInitReference())))) { delete R; return false; }
		{
			D3D12_ROOT_PARAMETER1 Gp[2]{};
			for (int k = 0; k < 2; ++k) { Gp[k].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS; Gp[k].Constants = {0, 0, 32}; Gp[k].ShaderVisibility = k == 0 ? D3D12_SHADER_VISIBILITY_VERTEX : D3D12_SHADER_VISIBILITY_PIXEL; }
			D3D12_VERSIONED_ROOT_SIGNATURE_DESC Grs{D3D_ROOT_SIGNATURE_VERSION_1_1};
			Grs.Desc_1_1.NumParameters = 2; Grs.Desc_1_1.pParameters = Gp;
			Grs.Desc_1_1.Flags = D3D12_ROOT_SIGNATURE_FLAG_CBV_SRV_UAV_HEAP_DIRECTLY_INDEXED | D3D12_ROOT_SIGNATURE_FLAG_SAMPLER_HEAP_DIRECTLY_INDEXED;
			TRefCountPtr<ID3DBlob> Gb, Ge;
			if (FAILED(D3D12SerializeVersionedRootSignature(&Grs, Gb.GetInitReference(), Ge.GetInitReference())) ||
				FAILED(Dev->CreateRootSignature(0, Gb->GetBufferPointer(), Gb->GetBufferSize(), IID_PPV_ARGS(R->GfxRoot.GetInitReference()))))
			{ UE_LOG(LogTemp, Error, TEXT("Ds: FXRUN graphics root signature failed")); delete R; return false; }
			D3D12_INDIRECT_ARGUMENT_DESC Da{}; Da.Type = D3D12_INDIRECT_ARGUMENT_TYPE_DRAW;
			D3D12_COMMAND_SIGNATURE_DESC Dc{}; Dc.ByteStride = sizeof(D3D12_DRAW_ARGUMENTS); Dc.NumArgumentDescs = 1; Dc.pArgumentDescs = &Da;
			if (FAILED(Dev->CreateCommandSignature(&Dc, nullptr, IID_PPV_ARGS(R->DrawSig.GetInitReference())))) { delete R; return false; }
			D3D12_DESCRIPTOR_HEAP_DESC Rh{}; Rh.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV; Rh.NumDescriptors = 16;
			if (FAILED(Dev->CreateDescriptorHeap(&Rh, IID_PPV_ARGS(R->RtvHeap.GetInitReference())))) { delete R; return false; }
		}

		D3D12_UNORDERED_ACCESS_VIEW_DESC Raw{}; Raw.Format = DXGI_FORMAT_R32_TYPELESS; Raw.ViewDimension = D3D12_UAV_DIMENSION_BUFFER;
		Raw.Buffer.NumElements = 1; Raw.Buffer.Flags = D3D12_BUFFER_UAV_FLAG_RAW;
		for (uint32 i = 0; i < kHeapSize; ++i) Dev->CreateUnorderedAccessView(nullptr, nullptr, &Raw, Slot(Dev, R->Heap, i));
		const DXGI_FORMAT Kinds[3] = {DXGI_FORMAT_R32G32B32A32_FLOAT, DXGI_FORMAT_R32G32B32A32_UINT, DXGI_FORMAT_R32G32B32A32_SINT};
		const D3D12_SRV_DIMENSION Sd[8] = {D3D12_SRV_DIMENSION_TEXTURE1D, D3D12_SRV_DIMENSION_TEXTURE2D, D3D12_SRV_DIMENSION_TEXTURE3D, D3D12_SRV_DIMENSION_TEXTURE2DARRAY,
			D3D12_SRV_DIMENSION_TEXTURE1DARRAY, D3D12_SRV_DIMENSION_TEXTURE2DARRAY, D3D12_SRV_DIMENSION_TEXTURE2DMS, D3D12_SRV_DIMENSION_TEXTURE2DMSARRAY};
		const D3D12_UAV_DIMENSION Ud[8] = {D3D12_UAV_DIMENSION_TEXTURE1D, D3D12_UAV_DIMENSION_TEXTURE2D, D3D12_UAV_DIMENSION_TEXTURE3D, D3D12_UAV_DIMENSION_TEXTURE2DARRAY,
			D3D12_UAV_DIMENSION_TEXTURE1DARRAY, D3D12_UAV_DIMENSION_TEXTURE2DARRAY, D3D12_UAV_DIMENSION_TEXTURE2D, D3D12_UAV_DIMENSION_TEXTURE2D};
		for (uint32 d = 0; d < 8; ++d)
			for (uint32 k = 0; k < 3; ++k)
			{
				D3D12_SHADER_RESOURCE_VIEW_DESC S{}; S.Format = Kinds[k]; S.ViewDimension = Sd[d]; S.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
				if (Sd[d] == D3D12_SRV_DIMENSION_TEXTURE1D) S.Texture1D.MipLevels = 1;
				else if (Sd[d] == D3D12_SRV_DIMENSION_TEXTURE2D) S.Texture2D.MipLevels = 1;
				else if (Sd[d] == D3D12_SRV_DIMENSION_TEXTURE3D) S.Texture3D.MipLevels = 1;
				else if (Sd[d] == D3D12_SRV_DIMENSION_TEXTURE2DARRAY) { S.Texture2DArray.MipLevels = 1; S.Texture2DArray.ArraySize = 1; }
				else if (Sd[d] == D3D12_SRV_DIMENSION_TEXTURE1DARRAY) { S.Texture1DArray.MipLevels = 1; S.Texture1DArray.ArraySize = 1; }
				else if (Sd[d] == D3D12_SRV_DIMENSION_TEXTURE2DMSARRAY) S.Texture2DMSArray.ArraySize = 1;
				Dev->CreateShaderResourceView(nullptr, &S, Slot(Dev, R->Heap, kNullSrv + d * 3 + k));
				D3D12_UNORDERED_ACCESS_VIEW_DESC U{}; U.Format = Kinds[k]; U.ViewDimension = Ud[d];
				if (Ud[d] == D3D12_UAV_DIMENSION_TEXTURE3D) U.Texture3D.WSize = 1;
				else if (Ud[d] == D3D12_UAV_DIMENSION_TEXTURE2DARRAY) U.Texture2DArray.ArraySize = 1;
				else if (Ud[d] == D3D12_UAV_DIMENSION_TEXTURE1DARRAY) U.Texture1DArray.ArraySize = 1;
				Dev->CreateUnorderedAccessView(nullptr, nullptr, &U, Slot(Dev, R->Heap, kNullUav + d * 3 + k));
			}
		D3D12_SAMPLER_DESC Smp{}; Smp.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR; Smp.AddressU = Smp.AddressV = Smp.AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
		Smp.MaxAnisotropy = 1; Smp.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER; Smp.MaxLOD = D3D12_FLOAT32_MAX;
		D3D12_CPU_DESCRIPTOR_HANDLE Sh = R->SampHeap->GetCPUDescriptorHandleForHeapStart();
		Dev->CreateSampler(&Smp, Sh);
		Smp.Filter = D3D12_FILTER_COMPARISON_MIN_MAG_MIP_LINEAR; Smp.ComparisonFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
		Sh.ptr += Dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER);
		Dev->CreateSampler(&Smp, Sh);
		GRun = R;
		return true;
	}

	void Run(FRHICommandListImmediate& RHICmdList, TSharedPtr<FPack> P)
	{
		ID3D12DynamicRHI* D = GetID3D12DynamicRHI();
		if (!D) { UE_LOG(LogTemp, Error, TEXT("Ds: FXRUN needs the D3D12 RHI")); return; }
		ID3D12Device* Dev = D->RHIGetDevice(0);
		if (!Init(Dev)) return;
		FRun& R = *GRun;
		for (const auto& It : P->Dxil)
			if (!R.Pso.Contains(It.Key) && !P->GfxDxil.Contains(It.Key))
			{
				D3D12_COMPUTE_PIPELINE_STATE_DESC Pd{}; Pd.pRootSignature = R.Root; Pd.CS.pShaderBytecode = It.Value.GetData(); Pd.CS.BytecodeLength = It.Value.Num();
				TRefCountPtr<ID3D12PipelineState> Ps;
				if (FAILED(Dev->CreateComputePipelineState(&Pd, IID_PPV_ARGS(Ps.GetInitReference())))) { UE_LOG(LogTemp, Error, TEXT("Ds: FXRUN pipeline %016llx failed"), It.Key); return; }
				R.Pso.Add(It.Key, Ps);
			}

		auto BlendF = [](uint32 f, bool a) -> D3D12_BLEND {
			switch (f) { case 0: return D3D12_BLEND_ZERO; case 1: return D3D12_BLEND_ONE; case 2: return a ? D3D12_BLEND_SRC_ALPHA : D3D12_BLEND_SRC_COLOR;
				case 3: return a ? D3D12_BLEND_INV_SRC_ALPHA : D3D12_BLEND_INV_SRC_COLOR; case 4: return D3D12_BLEND_SRC_ALPHA; case 5: return D3D12_BLEND_INV_SRC_ALPHA;
				case 6: return D3D12_BLEND_DEST_ALPHA; case 7: return D3D12_BLEND_INV_DEST_ALPHA; case 8: return a ? D3D12_BLEND_DEST_ALPHA : D3D12_BLEND_DEST_COLOR;
				case 9: return a ? D3D12_BLEND_INV_DEST_ALPHA : D3D12_BLEND_INV_DEST_COLOR; default: return D3D12_BLEND_ONE; } };
		for (const FDraw& Dr : P->Draws)
		{
			if (P->bLive) break;
			const uint64 Key = Dr.Vs ^ (Dr.Ps * 31) ^ (uint64(Dr.Blend) << 7);
			if (R.GfxPso.Contains(Key)) continue;
			const TArray<uint8>& Vb = P->GfxDxil[Dr.Vs]; const TArray<uint8>& Pb = P->GfxDxil[Dr.Ps];
			D3D12_GRAPHICS_PIPELINE_STATE_DESC G{};
			G.pRootSignature = R.GfxRoot; G.VS = {Vb.GetData(), SIZE_T(Vb.Num())}; G.PS = {Pb.GetData(), SIZE_T(Pb.Num())};
			const uint32 Bc = Dr.Blend; const bool bSep = (Bc >> 29) & 1;
			D3D12_RENDER_TARGET_BLEND_DESC& B0 = G.BlendState.RenderTarget[0];
			B0.BlendEnable = (Bc >> 30) & 1; B0.SrcBlend = BlendF(Bc & 31, false); B0.DestBlend = BlendF((Bc >> 8) & 31, false); B0.BlendOp = D3D12_BLEND_OP_ADD;
			B0.SrcBlendAlpha = BlendF(bSep ? (Bc >> 16) & 31 : Bc & 31, true); B0.DestBlendAlpha = BlendF(bSep ? (Bc >> 24) & 31 : (Bc >> 8) & 31, true); B0.BlendOpAlpha = D3D12_BLEND_OP_ADD;
			B0.RenderTargetWriteMask = 15; G.BlendState.RenderTarget[1].RenderTargetWriteMask = 15; G.BlendState.IndependentBlendEnable = 1;
			G.SampleMask = ~0u;
			G.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID; G.RasterizerState.CullMode = D3D12_CULL_MODE_NONE; G.RasterizerState.DepthClipEnable = 1;
			G.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
			G.NumRenderTargets = 2; G.RTVFormats[0] = DXGI_FORMAT_R16G16B16A16_FLOAT; G.RTVFormats[1] = DXGI_FORMAT_R8G8B8A8_UNORM; G.SampleDesc.Count = 1;
			TRefCountPtr<ID3D12PipelineState> Ps;
			const HRESULT Hr = Dev->CreateGraphicsPipelineState(&G, IID_PPV_ARGS(Ps.GetInitReference()));
			if (FAILED(Hr)) { UE_LOG(LogTemp, Error, TEXT("Ds: FXRUN draw pipeline %016llx/%016llx failed 0x%08x"), Dr.Vs, Dr.Ps, uint32(Hr)); return; }
			R.GfxPso.Add(Key, Ps);
		}
		R.Rt.Reset();
		for (int32 i = 0; i < P->Draws.Num() && i < 8 && !P->bLive; ++i)
			for (int32 k = 0; k < 2; ++k)
			{
				D3D12_RESOURCE_DESC Rd{}; Rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D; Rd.Width = kRtW; Rd.Height = kRtH; Rd.DepthOrArraySize = 1; Rd.MipLevels = 1;
				Rd.Format = k ? DXGI_FORMAT_R8G8B8A8_UNORM : DXGI_FORMAT_R16G16B16A16_FLOAT; Rd.SampleDesc.Count = 1; Rd.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
				D3D12_CLEAR_VALUE Cv{}; Cv.Format = Rd.Format;
				D3D12_HEAP_PROPERTIES Hp{}; Hp.Type = D3D12_HEAP_TYPE_DEFAULT;
				TRefCountPtr<ID3D12Resource> T;
				Dev->CreateCommittedResource(&Hp, D3D12_HEAP_FLAG_NONE, &Rd, D3D12_RESOURCE_STATE_RENDER_TARGET, &Cv, IID_PPV_ARGS(T.GetInitReference()));
				D3D12_CPU_DESCRIPTOR_HANDLE H = R.RtvHeap->GetCPUDescriptorHandleForHeapStart(); H.ptr += SIZE_T(i * 2 + k) * Dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
				Dev->CreateRenderTargetView(T, nullptr, H);
				R.Rt.Add(T);
			}

		const uint64 MemBytes = Align(uint64(P->Mem.Num()), 65536);
		const uint64 ChunkBytes = uint64(P->NChunks) * 1024 * 8;
		const uint64 AuxRBytes = ChunkBytes + kResTabBytes + kSampTabBytes;
		const uint64 DirtyBytes = Align(uint64(P->NChunks) * 16384 / 8, 256), LinesBytes = Align(uint64(P->NChunks) * (1ull << 20) / 8, 256);
		const uint64 MissOff = 0, NullOff = kMissBytes, LodOff = NullOff + 65536, DirtyOff = LodOff + 65536, LinesOff = DirtyOff + DirtyBytes;
		const uint64 AuxWBytes = LinesOff + LinesBytes;
		R.Mem = Buf(Dev, MemBytes, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_COMMON, true);
		R.AuxR = Buf(Dev, AuxRBytes, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_COMMON, false);
		R.AuxW = Buf(Dev, AuxWBytes, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, true);
		R.Up = Buf(Dev, MemBytes + AuxRBytes, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ, false);
		R.Arg = Buf(Dev, 256, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_COMMON, false);

		TSharedPtr<TArray<TArray<D3D12_PLACED_SUBRESOURCE_FOOTPRINT>>> Fps = MakeShared<TArray<TArray<D3D12_PLACED_SUBRESOURCE_FOOTPRINT>>>();
		R.Tex.Reset(); R.TexUp.Reset(); int32 TexOk = 0;
		for (int32 i = 0; i < P->Tex.Num() && i < int32(kHeapSize - kTex0); ++i)
		{
			TRefCountPtr<ID3D12Resource> T, U; TArray<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> Fp; DXGI_FORMAT Fmt = DXGI_FORMAT_UNKNOWN; uint32 Mips = 1, Layers = 1;
			if (P->Tex[i].Dds.StartsWith(TEXT("rw:")))
			{

				TArray<FString> X; P->Tex[i].Dds.ParseIntoArray(X, TEXT(":"));
				if (X.Num() >= 7)
				{
					const uint64 Ad = FCString::Strtoui64(*X[1], nullptr, 16);
					const uint32 Rw_ = FCString::Atoi(*X[2]), Rh = FCString::Atoi(*X[3]), Rm = FMath::Max(1, FCString::Atoi(*X[4])), Mip = FCString::Atoi(*X[6]);
					const DXGI_FORMAT Rf = DXGI_FORMAT(FCString::Atoi(*X[5]));
					int32* Have = R.RwAt.Find(Ad);
					if (!Have)
					{
						D3D12_RESOURCE_DESC Rd{}; Rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D; Rd.Width = Rw_; Rd.Height = Rh; Rd.DepthOrArraySize = 1; Rd.MipLevels = UINT16(Rm);
						Rd.Format = Rf; Rd.SampleDesc.Count = 1; Rd.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
						D3D12_HEAP_PROPERTIES Hp{}; Hp.Type = D3D12_HEAP_TYPE_DEFAULT; TRefCountPtr<ID3D12Resource> Nw;
						if (SUCCEEDED(Dev->CreateCommittedResource(&Hp, D3D12_HEAP_FLAG_NONE, &Rd, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, nullptr, IID_PPV_ARGS(Nw.GetInitReference()))))
						{ R.RwAt.Add(Ad, R.Rw.Add(Nw)); Have = R.RwAt.Find(Ad); }
					}
					if (Have)
					{
						ID3D12Resource* Res = R.Rw[*Have];
						if (P->Tex[i].Usage & 0x10)
						{
							D3D12_UNORDERED_ACCESS_VIEW_DESC Uv{}; Uv.Format = Rf; Uv.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D; Uv.Texture2D.MipSlice = Mip;
							Dev->CreateUnorderedAccessView(Res, nullptr, &Uv, Slot(Dev, R.Heap, kTex0 + i));
						}
						else
						{
							D3D12_SHADER_RESOURCE_VIEW_DESC Sv{}; Sv.Format = Rf; Sv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D; Sv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING; Sv.Texture2D.MipLevels = Rm;
							Dev->CreateShaderResourceView(Res, &Sv, Slot(Dev, R.Heap, kTex0 + i));
						}
						++TexOk; R.Tex.Add(Res); R.TexUp.Add(nullptr); Fps->Add({}); continue;
					}
				}
				UE_LOG(LogTemp, Warning, TEXT("Ds: FXRUN written image not made: %s"), *P->Tex[i].Dds);
				R.Tex.Add(nullptr); R.TexUp.Add(nullptr); Fps->Add({}); continue;
			}
			const D3D12_SRV_DIMENSION Dm = LoadDds(Dev, P->Tex[i].Dds, T, U, Fp, Fmt, Mips, Layers);
			if (Dm == D3D12_SRV_DIMENSION_UNKNOWN) { UE_LOG(LogTemp, Warning, TEXT("Ds: FXRUN texture not loaded: %s"), *P->Tex[i].Dds); T = nullptr; U = nullptr; Fp.Reset(); }
			else
			{
				D3D12_SHADER_RESOURCE_VIEW_DESC S{}; S.Format = Fmt; S.ViewDimension = Dm; S.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
				if (Dm == D3D12_SRV_DIMENSION_TEXTURE3D) S.Texture3D.MipLevels = Mips;
				else if (Dm == D3D12_SRV_DIMENSION_TEXTURE2DARRAY) { S.Texture2DArray.MipLevels = Mips; S.Texture2DArray.ArraySize = Layers; }
				else S.Texture2D.MipLevels = Mips;
				Dev->CreateShaderResourceView(T, &S, Slot(Dev, R.Heap, kTex0 + i)); ++TexOk;
			}
			R.Tex.Add(T); R.TexUp.Add(U); Fps->Add(MoveTemp(Fp));
		}
		for (int32 i = 0; i < P->Samp.Num() && i < int32(kSampHeap - kSamp0); ++i)
		{
			const D3D12_SAMPLER_DESC Sd = Sampler(P->Samp[i].S, (P->Samp[i].Usage & 0x40) != 0);
			D3D12_CPU_DESCRIPTOR_HANDLE Sh = R.SampHeap->GetCPUDescriptorHandleForHeapStart();
			Sh.ptr += SIZE_T(kSamp0 + i) * Dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER);
			Dev->CreateSampler(&Sd, Sh);
		}
		UE_LOG(LogTemp, Log, TEXT("Ds: FXRUN textures %d of %d loaded, samplers %d"), TexOk, P->Tex.Num(), P->Samp.Num());
		uint64 Back = 0;
		for (FProbe& Q : P->Probe) { Q.BackOff = Back; Back += Align(Q.Bytes, 256); }
		const uint64 MissBack = Back; Back += kMissBytes;
		const uint64 ArgsBack = Back; Back += 256;
		const uint64 RtPitch = Align(uint64(kRtW) * 8, 256), RtBytes = RtPitch * kRtH;
		Back = Align(Back, 512);
		const uint64 RtBack = Back; Back += P->bLive ? 0 : RtBytes * FMath::Min(P->Draws.Num(), 8);
		R.Back = Buf(Dev, Back, D3D12_HEAP_TYPE_READBACK, D3D12_RESOURCE_STATE_COPY_DEST, false); R.BackBytes = Back;
		if (!R.Mem || !R.AuxR || !R.AuxW || !R.Up || !R.Arg || !R.Back) return;
		{
			uint8* Map = nullptr; D3D12_RANGE None{0, 0};
			R.Up->Map(0, &None, reinterpret_cast<void**>(&Map));
			FMemory::Memcpy(Map, P->Mem.GetData(), P->Mem.Num());
			uint32* Ct = reinterpret_cast<uint32*>(Map + MemBytes);
			const uint64 C0 = P->Base >> 26;
			for (uint64 c = 0; c < P->NChunks; ++c)
			{
				const int64* Dl = P->Delta.Find(C0 + c);
				for (uint32 p = 0; p < 1024; ++p) { Ct[(c * 1024 + p) * 2] = Dl ? kMem : kNullMem; Ct[(c * 1024 + p) * 2 + 1] = Dl ? uint32(*Dl) : 0u; }
			}
			FMemory::Memzero(Map + MemBytes + ChunkBytes, kResTabBytes + kSampTabBytes);
			uint32* ResT = reinterpret_cast<uint32*>(Map + MemBytes + ChunkBytes);
			uint32* SampT = reinterpret_cast<uint32*>(Map + MemBytes + ChunkBytes + kResTabBytes);
			for (int32 i = 0; i < P->Tex.Num() && i < int32(kHeapSize - kTex0); ++i)
			{
				const FTex& T = P->Tex[i];
				if (!R.Tex.IsValidIndex(i) || !R.Tex[i]) continue;
				uint32 H1, H2; HashKey(T.A, T.B, T.Usage, H1, H2);
				TablePut(ResT, uint32(kResTabBytes / 16 - 1), H1, H2, kTex0 + i, T.Kind);
			}
			for (int32 i = 0; i < P->Samp.Num() && i < int32(kSampHeap - kSamp0); ++i)
			{
				const FSamp& Q = P->Samp[i]; const uint32 Z[4] = {0, 0, 0, 0};
				uint32 H1, H2; HashKey(Q.S, Z, Q.Usage, H1, H2);
				TablePut(SampT, uint32(kSampTabBytes / 16 - 1), H1, H2, kSamp0 + i, 0);
			}
			R.Up->Unmap(0, nullptr);
		}
		RawUav(Dev, R.Heap, kMem, R.Mem, 0, MemBytes);
		RawSrv(Dev, R.Heap, kChunkTab, R.AuxR, 0, ChunkBytes);
		RawSrv(Dev, R.Heap, kResTab, R.AuxR, ChunkBytes, kResTabBytes);
		RawSrv(Dev, R.Heap, kSampTab, R.AuxR, ChunkBytes + kResTabBytes, kSampTabBytes);
		RawUav(Dev, R.Heap, kMiss, R.AuxW, MissOff, kMissBytes);
		RawUav(Dev, R.Heap, kNullMem, R.AuxW, NullOff, 65536);
		RawUav(Dev, R.Heap, kLod, R.AuxW, LodOff, 65536);
		RawUav(Dev, R.Heap, kDirty, R.AuxW, DirtyOff, DirtyBytes);
		RawUav(Dev, R.Heap, kLines, R.AuxW, LinesOff, LinesBytes);

		const uint64 Signal = ++R.FenceVal;
		GUploadSignal = Signal;
		RHICmdList.EnqueueLambda([P, MemBytes, ChunkBytes, AuxRBytes, MissBack, Signal, Fps, ArgsBack, RtPitch, RtBytes, RtBack](FRHICommandList& Cmd)
		{
			FRun& R = *GRun;
			ID3D12DynamicRHI* D = GetID3D12DynamicRHI();
			ID3D12GraphicsCommandList* CL = D->RHIGetGraphicsCommandList(Cmd, 0);
			Barrier(CL, R.Mem, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_COPY_DEST);
			Barrier(CL, R.AuxR, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_COPY_DEST);
			CL->CopyBufferRegion(R.Mem, 0, R.Up, 0, P->Mem.Num());
			CL->CopyBufferRegion(R.AuxR, 0, R.Up, MemBytes, AuxRBytes);
			for (int32 i = 0; i < R.Tex.Num(); ++i)
			{
				if (!R.Tex[i] || !R.TexUp[i]) continue;
				Barrier(CL, R.Tex[i], D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_COPY_DEST);
				for (int32 s2 = 0; s2 < (*Fps)[i].Num(); ++s2)
				{
					D3D12_TEXTURE_COPY_LOCATION Dst{}; Dst.pResource = R.Tex[i]; Dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX; Dst.SubresourceIndex = s2;
					D3D12_TEXTURE_COPY_LOCATION Src{}; Src.pResource = R.TexUp[i]; Src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT; Src.PlacedFootprint = (*Fps)[i][s2];
					CL->CopyTextureRegion(&Dst, 0, 0, 0, &Src, nullptr);
				}
				Barrier(CL, R.Tex[i], D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
			}
			Barrier(CL, R.Mem, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
			Barrier(CL, R.AuxR, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
			ID3D12DescriptorHeap* Heaps[2] = {R.Heap, R.SampHeap};
			CL->SetDescriptorHeaps(2, Heaps);
			CL->SetComputeRootSignature(R.Root);
			uint32 K[38] = {};
			K[0] = kChunkTab; K[1] = uint32(P->Base); K[2] = uint32(P->Base >> 32); K[3] = P->NChunks;
			K[4] = kResTab; K[5] = uint32(kResTabBytes / 16 - 1); K[6] = kMiss; K[7] = kMissCap;
			K[8] = kNullSrv; K[9] = kNullUav; K[10] = 0; K[11] = kSampTab; K[12] = uint32(kSampTabBytes / 16 - 1);
			K[13] = kNullMem; K[14] = kDirty; K[15] = kLines;
			K[32] = K[33] = K[34] = 0xffffffffu; K[35] = 0; K[36] = 0; K[37] = 0;
			D3D12_RESOURCE_STATES ArgSt = D3D12_RESOURCE_STATE_COMMON;
			int32 Ran = 0, Ind = 0, Skipped = 0;
			for (int32 t = 0; t < P->Times; ++t)
				for (const FDisp& Dp : P->List)
				{
					FMemory::Memcpy(&K[16], Dp.Ud, sizeof(Dp.Ud));
					CL->SetPipelineState(R.Pso[Dp.Hash]);
					CL->SetComputeRoot32BitConstants(0, 38, K, 0);
					if (Dp.Ind)
					{
						const uint64 Po = P->Packed(Dp.Ind);
						if (Po == ~0ull) { ++Skipped; continue; }
						Barrier(CL, R.Mem, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE);
						if (ArgSt != D3D12_RESOURCE_STATE_COPY_DEST) { Barrier(CL, R.Arg, ArgSt, D3D12_RESOURCE_STATE_COPY_DEST); ArgSt = D3D12_RESOURCE_STATE_COPY_DEST; }
						CL->CopyBufferRegion(R.Arg, 0, R.Mem, Po, 12);
						Barrier(CL, R.Mem, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
						Barrier(CL, R.Arg, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT); ArgSt = D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT;
						CL->ExecuteIndirect(R.DispSig, 1, R.Arg, 0, nullptr, 0);
						++Ind;
					}
					else CL->Dispatch(Dp.G[0], Dp.G[1], Dp.G[2]);
					UavBarrier(CL, nullptr);
					++Ran;
				}
			int32 Drawn = 0;
			if (P->Draws.Num() && !P->bLive)
			{
				RwRead(CL, R.Rw, true);
				CL->SetGraphicsRootSignature(R.GfxRoot);
				D3D12_VIEWPORT Vp{0, 0, float(kRtW), float(kRtH), 0, 1}; D3D12_RECT Sc{0, 0, LONG(kRtW), LONG(kRtH)};
				CL->RSSetViewports(1, &Vp); CL->RSSetScissorRects(1, &Sc);
				for (int32 i = 0; i < P->Draws.Num() && i < 8; ++i)
				{
					const FDraw& Dr = P->Draws[i];
					const uint64 Po = P->Packed(Dr.Ind);
					if (Po == ~0ull) continue;
					D3D12_CPU_DESCRIPTOR_HANDLE H = R.RtvHeap->GetCPUDescriptorHandleForHeapStart();
					const UINT Inc = GetID3D12DynamicRHI()->RHIGetDevice(0)->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
					H.ptr += SIZE_T(i * 2) * Inc;
					const float Zero[4] = {0, 0, 0, 0};
					D3D12_CPU_DESCRIPTOR_HANDLE H1 = H; H1.ptr += Inc;
					CL->ClearRenderTargetView(H, Zero, 0, nullptr); CL->ClearRenderTargetView(H1, Zero, 0, nullptr);
					CL->OMSetRenderTargets(2, &H, 1, nullptr);
					CL->SetPipelineState(R.GfxPso[Dr.Vs ^ (Dr.Ps * 31) ^ (uint64(Dr.Blend) << 7)]);
					CL->IASetPrimitiveTopology(Dr.Prim == 6 ? D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP : Dr.Prim == 5 ? D3D_PRIMITIVE_TOPOLOGY_UNDEFINED : D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
					FMemory::Memcpy(&K[16], Dr.VsUd, 64); CL->SetGraphicsRoot32BitConstants(0, 32, K, 0);
					FMemory::Memcpy(&K[16], Dr.PsUd, 64); CL->SetGraphicsRoot32BitConstants(1, 32, K, 0);
					Barrier(CL, R.Mem, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE);
					if (ArgSt != D3D12_RESOURCE_STATE_COPY_DEST) { Barrier(CL, R.Arg, ArgSt, D3D12_RESOURCE_STATE_COPY_DEST); ArgSt = D3D12_RESOURCE_STATE_COPY_DEST; }
					CL->CopyBufferRegion(R.Arg, 64, R.Mem, Po, 16);
					CL->CopyBufferRegion(R.Back, ArgsBack + i * 16, R.Mem, Po, 16);
					Barrier(CL, R.Mem, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
					Barrier(CL, R.Arg, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT); ArgSt = D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT;
					CL->ExecuteIndirect(R.DrawSig, 1, R.Arg, 64, nullptr, 0);
					UavBarrier(CL, nullptr);
					Barrier(CL, R.Rt[i * 2], D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_SOURCE);
					D3D12_TEXTURE_COPY_LOCATION Src{}; Src.pResource = R.Rt[i * 2]; Src.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX; Src.SubresourceIndex = 0;
					D3D12_TEXTURE_COPY_LOCATION Dst{}; Dst.pResource = R.Back; Dst.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
					Dst.PlacedFootprint.Offset = RtBack + RtBytes * i; Dst.PlacedFootprint.Footprint = {DXGI_FORMAT_R16G16B16A16_FLOAT, kRtW, kRtH, 1, UINT(RtPitch)};
					CL->CopyTextureRegion(&Dst, 0, 0, 0, &Src, nullptr);
					Barrier(CL, R.Rt[i * 2], D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
					++Drawn;
				}
				RwRead(CL, R.Rw, false);
			}
			Barrier(CL, R.Mem, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE);
			Barrier(CL, R.AuxW, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE);
			for (const FProbe& Q : P->Probe) if (Q.Off + Q.Bytes <= uint64(P->Mem.Num())) CL->CopyBufferRegion(R.Back, Q.BackOff, R.Mem, Q.Off, Q.Bytes);
			CL->CopyBufferRegion(R.Back, MissBack, R.AuxW, 0, kMissBytes);
			Barrier(CL, R.AuxW, D3D12_RESOURCE_STATE_COPY_SOURCE, P->bLive ? D3D12_RESOURCE_STATE_COMMON : D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
			Barrier(CL, R.Mem, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_COMMON);
			Barrier(CL, R.AuxR, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COMMON);
			if (ArgSt != D3D12_RESOURCE_STATE_COMMON) Barrier(CL, R.Arg, ArgSt, D3D12_RESOURCE_STATE_COMMON);
			D->RHIFinishExternalComputeWork(Cmd, 0, CL);
			D->RHISignalManualFence(Cmd, R.Fence, Signal);
			UE_LOG(LogTemp, Log, TEXT("Ds: FXRUN recorded %d dispatches (%d indirect, %d skipped: indirect words outside the pack), %d particle draws"), Ran, Ind, Skipped, Drawn);
		});

		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([P, Signal, MissBack, ArgsBack, RtPitch, RtBytes, RtBack](float) -> bool
		{
			FRun& R = *GRun;
			if (R.Fence->GetCompletedValue() < Signal) return true;
			if (P->bLive) return false;
			uint8* Map = nullptr; D3D12_RANGE All{0, SIZE_T(R.BackBytes)};
			if (FAILED(R.Back->Map(0, &All, reinterpret_cast<void**>(&Map)))) return false;
			int64 Live = 0;
			for (const FProbe& Q : P->Probe)
			{
				TArrayView<const uint8> V(Map + Q.BackOff, int32(Q.Bytes));
				FFileHelper::SaveArrayToFile(V, *(P->Dir / (TEXT("rb_") + Q.Name + TEXT(".bin"))));
				if (Q.Name == TEXT("quads"))
					for (uint64 o = 0; o + 120 <= Q.Bytes; o += 120)
					{
						float Op; FMemory::Memcpy(&Op, Map + Q.BackOff + o + 28, 4);
						if (Op > 0.f) ++Live;
					}
			}
			for (int32 i = 0; i < P->Draws.Num() && i < 8 && !P->bLive; ++i)
			{
				const uint32* A = reinterpret_cast<const uint32*>(Map + ArgsBack + i * 16);
				TArray<uint8> Img; Img.SetNumUninitialized(16 + int32(RtBytes));
				const uint32 Hd[4] = {kRtW, kRtH, uint32(RtPitch), 0}; FMemory::Memcpy(Img.GetData(), Hd, 16);
				FMemory::Memcpy(Img.GetData() + 16, Map + RtBack + RtBytes * i, RtBytes);
				FFileHelper::SaveArrayToFile(Img, *(P->Dir / FString::Printf(TEXT("rb_draw%d.bin"), i)));
				UE_LOG(LogTemp, Log, TEXT("Ds: FXRUN draw %d args: vertices %u instances %u first %u/%u"), i, A[0], A[1], A[2], A[3]);
			}
			uint32 Misses = 0; FMemory::Memcpy(&Misses, Map + MissBack, 4);
			TArrayView<const uint8> Mv(Map + MissBack, int32(kMissBytes));
			FFileHelper::SaveArrayToFile(Mv, *(P->Dir / TEXT("rb_miss.bin")));
			D3D12_RANGE None{0, 0}; R.Back->Unmap(0, &None);
			UE_LOG(LogTemp, Log, TEXT("Ds: FXRUN done: %s x%d, quad records with opacity > 0: %lld, texture/sampler misses: %u (read back into rb_*.bin)"),
				*FPaths::GetCleanFilename(P->Dir), P->Times, Live, Misses);
			return false;
		}));
	}
}

void DsFxRun::Replay(const FString& Frame, int32 Times)
{
	TSharedPtr<FPack> P = MakeShared<FPack>();
	P->Dir = FPaths::ProjectSavedDir() / TEXT("FxReplay") / Frame;
	P->Times = FMath::Max(1, Times);
	if (!Load(*P)) { UE_LOG(LogTemp, Error, TEXT("Ds: FXRUN could not load %s"), *P->Dir); return; }
	UE_LOG(LogTemp, Log, TEXT("Ds: FXRUN %s: %lld bytes, %d chunks, %d dispatches, %d programs"), *Frame, P->Mem.Num(), P->Delta.Num(), P->List.Num(), P->Dxil.Num());
	ENQUEUE_RENDER_COMMAND(DsFxReplay)([P](FRHICommandListImmediate& RHICmdList) { Run(RHICmdList, P); });
}

namespace
{
	struct FLiveRec { uint64 Off = 0; uint32 Stride = 0, Count = 0; TArray<uint8> Orig; };

	struct FLiveSkin
	{
		uint64 RecOff = ~0ull; uint32 Nv = 0; TArray<uint64> PosOff, NrmOff; FString Name;
		TArray<FName> Bone; TArray<FMatrix44f> BindG;
		TArray<FVector3f> P, Nn; TArray<uint16> B; TArray<float> W;
		TArray<uint8> OutPos, OutNrm; bool bHave = false; int32 Logged = 0;
	};
	struct FLive
	{
		TSharedPtr<FPack> P;
		TRefCountPtr<FRDGPooledBuffer> Quads; bool bQuadsView = false; TMap<uint64, TRefCountPtr<ID3D12PipelineState>> ExpPso;
		FTextureRHIRef Data; TRefCountPtr<IPooledRenderTarget> DataRt; bool bDataView = false; FTextureRHIRef Arr[8];
		TArray<FLiveRec> Rec; uint64 Frm = ~0ull; TArray<uint64> VsBlk;
		uint32 T0Ms = 0; FVector3f C0 = FVector3f::ZeroVector; float B0[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
		float Qr[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; FVector3f Ca = FVector3f::ZeroVector;
		bool bWorld = false;
		bool bAnchored = false; FVector3f Delta = FVector3f::ZeroVector; double TStart = 0, TLast = 0;
		TRefCountPtr<ID3D12CommandQueue> Q;
		TRefCountPtr<ID3D12CommandAllocator> Alloc[3];
		TRefCountPtr<ID3D12GraphicsCommandList> CL;
		TRefCountPtr<ID3D12Fence> Ready, Done;
		uint64 N = 0;
		TRefCountPtr<ID3D12Resource> PatchUp[3]; uint64 PatchBytes = 0;
		TRefCountPtr<ID3D12Resource> ArgBack[3]; uint64 ArgFrame[3] = {}; uint64 QuadOff = ~0ull, CountOff = ~0ull;
		FTextureRHIRef Color, Depth; TRefCountPtr<ID3D12Resource> Aux;
		TRefCountPtr<ID3D12DescriptorHeap> Rtv, Dsv;
		FIntPoint Extent = FIntPoint::ZeroValue; EPixelFormat ColorFmt = PF_Unknown, DepthFmt = PF_Unknown;
		DXGI_FORMAT RtvFmt = DXGI_FORMAT_UNKNOWN, DsvFmt = DXGI_FORMAT_UNKNOWN;
		TMap<uint64, TRefCountPtr<ID3D12PipelineState>> Pso;
		bool bWaitedUpload = false; int32 Logged = 0;
		TArray<FLiveSkin> Skin; FCriticalSection SkinLock; bool bFit = false; FMatrix Conv = FMatrix::Identity;
	};
	FLive* GLive = nullptr;

	void PoseSkins(FLive& L)
	{
		if (!L.Skin.Num() || !GEngine) return;
		UWorld* Wd = nullptr;
		for (const FWorldContext& C : GEngine->GetWorldContexts()) if (C.World() && C.World()->IsGameWorld()) { Wd = C.World(); break; }
		ACharacter* Ch = Wd ? UGameplayStatics::GetPlayerCharacter(Wd, 0) : nullptr;
		USkeletalMeshComponent* Sk = Ch ? Ch->GetMesh() : nullptr;
		if (!Sk || !Sk->GetSkeletalMeshAsset()) { static int32 Nl = 0; if (Nl++ < 3) UE_LOG(LogTemp, Warning, TEXT("Ds: FXLIVE skin: no player mesh yet")); return; }
		const FReferenceSkeleton& Ref = Sk->GetSkeletalMeshAsset()->GetRefSkeleton();
		TArray<FTransform> RefCs; RefCs.SetNum(Ref.GetNum());
		for (int32 i = 0; i < Ref.GetNum(); ++i) { const int32 Pa = Ref.GetParentIndex(i); RefCs[i] = Pa >= 0 ? Ref.GetRefBonePose()[i] * RefCs[Pa] : Ref.GetRefBonePose()[i]; }
		if (!L.bFit)
		{

			double Mm[4][4] = {}, Bb[3][4] = {}; int32 Np = 0;
			for (const FLiveSkin& S : L.Skin)
				for (int32 b = 0; b < S.Bone.Num(); ++b)
				{
					const int32 Ui = Ref.FindBoneIndex(S.Bone[b]); if (Ui < 0) continue;
					const double G[4] = {S.BindG[b].M[0][3], S.BindG[b].M[1][3], S.BindG[b].M[2][3], 1.0};
					const FVector U = RefCs[Ui].GetLocation();
					for (int r = 0; r < 4; ++r) for (int c = 0; c < 4; ++c) Mm[r][c] += G[r] * G[c];
					for (int c = 0; c < 4; ++c) { Bb[0][c] += U.X * G[c]; Bb[1][c] += U.Y * G[c]; Bb[2][c] += U.Z * G[c]; }
					++Np;
				}
			if (Np < 4) { UE_LOG(LogTemp, Warning, TEXT("Ds: FXLIVE skin: only %d bones found on the player, no pose"), Np); L.Skin.Reset(); return; }
			FMatrix Mi; for (int r = 0; r < 4; ++r) for (int c = 0; c < 4; ++c) Mi.M[r][c] = Mm[r][c];
			Mi = Mi.Inverse();
			FMatrix A = FMatrix::Identity;
			for (int r = 0; r < 3; ++r) for (int c = 0; c < 4; ++c) { double v = 0; for (int k = 0; k < 4; ++k) v += Bb[r][k] * Mi.M[k][c]; A.M[r][c] = v; }
			A.M[3][0] = A.M[3][1] = A.M[3][2] = 0; A.M[3][3] = 1;
			double Er = 0;
			for (const FLiveSkin& S : L.Skin)
				for (int32 b = 0; b < S.Bone.Num(); ++b)
				{
					const int32 Ui = Ref.FindBoneIndex(S.Bone[b]); if (Ui < 0) continue;
					const double G[3] = {S.BindG[b].M[0][3], S.BindG[b].M[1][3], S.BindG[b].M[2][3]};
					FVector Fv; for (int r = 0; r < 3; ++r) Fv[r] = A.M[r][0] * G[0] + A.M[r][1] * G[1] + A.M[r][2] * G[2] + A.M[r][3];
					Er = FMath::Max(Er, (Fv - RefCs[Ui].GetLocation()).Size());
				}
			L.Conv = A; L.bFit = true;
			UE_LOG(LogTemp, Log, TEXT("Ds: FXLIVE skin: game -> Unreal fitted on %d bones, worst bone off by %.2f cm; rows %.3f %.3f %.3f | %.3f %.3f %.3f | %.3f %.3f %.3f"), Np, Er,
				A.M[0][0], A.M[0][1], A.M[0][2], A.M[1][0], A.M[1][1], A.M[1][2], A.M[2][0], A.M[2][1], A.M[2][2]);
		}
		const FMatrix& A = L.Conv;
		auto Ap = [&](const FVector3f& G) { return FVector(A.M[0][0] * G.X + A.M[0][1] * G.Y + A.M[0][2] * G.Z + A.M[0][3], A.M[1][0] * G.X + A.M[1][1] * G.Y + A.M[1][2] * G.Z + A.M[1][3], A.M[2][0] * G.X + A.M[2][1] * G.Y + A.M[2][2] * G.Z + A.M[2][3]); };
		auto Av = [&](const FVector3f& G) { return FVector(A.M[0][0] * G.X + A.M[0][1] * G.Y + A.M[0][2] * G.Z, A.M[1][0] * G.X + A.M[1][1] * G.Y + A.M[1][2] * G.Z, A.M[2][0] * G.X + A.M[2][1] * G.Y + A.M[2][2] * G.Z); };
		for (FLiveSkin& S : L.Skin)
		{

			const FLiveRec* Rc = nullptr; for (const FLiveRec& X : L.Rec) if (X.Off == S.RecOff) { Rc = &X; break; }
			if (!Rc || Rc->Orig.Num() < 48) { if (S.Logged++ < 1) UE_LOG(LogTemp, Warning, TEXT("Ds: FXLIVE skin %s: its record array is not patched"), *S.Name); continue; }
			float Rm[12]; FMemory::Memcpy(Rm, Rc->Orig.GetData(), 48);
			for (int Mo = 0; Mo < 1; ++Mo)
			{

				if (!L.bWorld) { float O[12]; for (int r = 0; r < 3; ++r) for (int c = 0; c < 4; ++c) { float v = 0; for (int k = 0; k < 3; ++k) v += L.Qr[r * 3 + k] * (c < 3 ? Rm[k * 4 + c] : Rm[k * 4 + 3] - L.C0[k]); O[r * 4 + c] = c < 3 ? v : v + L.Ca[r]; } FMemory::Memcpy(Rm, O, 48); }
			}
			const FMatrix R3 = [&] { FMatrix X = FMatrix::Identity; for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) X.M[r][c] = Rm[c * 4 + r]; return X; }().Inverse();
			const FVector Tg(Rm[3], Rm[7], Rm[11]);
			TArray<FMatrix> Sm; Sm.SetNum(S.Bone.Num());
			for (int32 b = 0; b < S.Bone.Num(); ++b)
			{
				const int32 Ui = Ref.FindBoneIndex(S.Bone[b]); const int32 Ci = Sk->GetBoneIndex(S.Bone[b]);
				Sm[b] = (Ui >= 0 && Ci != INDEX_NONE) ? RefCs[Ui].ToMatrixWithScale().Inverse() * Sk->GetBoneTransform(Ci).ToMatrixWithScale() : Sk->GetComponentTransform().ToMatrixWithScale();
			}
			TArray<uint8> Op, On; Op.SetNumUninitialized(S.Nv * 12); On.SetNumUninitialized(S.Nv * 4);
			float* Pp = reinterpret_cast<float*>(Op.GetData());
			for (uint32 v = 0; v < S.Nv; ++v)
			{
				const FVector Vr = Ap(S.P[v]), Nr = Av(S.Nn[v]);
				FVector Vw = FVector::ZeroVector, Nw = FVector::ZeroVector; double Ws = 0;
				for (int k = 0; k < 4; ++k) { const float Wk = S.W[v * 4 + k]; if (Wk <= 0) continue; const FMatrix& M = Sm[S.B[v * 4 + k]]; Vw += Wk * M.TransformPosition(Vr); Nw += Wk * M.TransformVector(Nr); Ws += Wk; }
				if (Ws > 0) Vw /= Ws; else Vw = Sk->GetComponentTransform().TransformPosition(Vr);
				const FVector G(Vw.X / 100.0, Vw.Z / 100.0, Vw.Y / 100.0), Gn(Nw.X, Nw.Z, Nw.Y);
				const FVector Mp = R3.TransformVector(G - Tg); FVector Mn = R3.TransformVector(Gn).GetSafeNormal();
				Pp[v * 3] = float(Mp.X); Pp[v * 3 + 1] = float(Mp.Y); Pp[v * 3 + 2] = float(Mp.Z);
				if (v == 0 && (S.Logged < 3 || (GFrameCounter % 300) == 0))
				{
					UE_LOG(LogTemp, Log, TEXT("Ds: FXLIVE skin %s pose: vertex 0 unreal %.1f %.1f %.1f, game world %.3f %.3f %.3f, own space %.3f %.3f %.3f; record at %.3f %.3f %.3f"),
						*S.Name, Vw.X, Vw.Y, Vw.Z, G.X, G.Y, G.Z, Mp.X, Mp.Y, Mp.Z, Tg.X, Tg.Y, Tg.Z);
					++S.Logged;
				}
				for (int k = 0; k < 3; ++k) On[v * 4 + k] = uint8(FMath::Clamp(FMath::RoundToInt((Mn[k] * 0.5 + 0.5) * 255.0), 0, 255));
				On[v * 4 + 3] = 255;
			}
			FScopeLock Lk(&L.SkinLock); S.OutPos = MoveTemp(Op); S.OutNrm = MoveTemp(On); S.bHave = true;
		}
	}
	std::atomic<bool> GLiveDepth{true};
	std::atomic<bool> GLiveDraw{true};
	std::atomic<bool> GLiveOnList{false};
	std::atomic<float> GLiveGain{1.f};

	DXGI_FORMAT ViewFmt(DXGI_FORMAT F, bool bDepth)
	{
		switch (F)
		{
		case DXGI_FORMAT_R16G16B16A16_TYPELESS: return DXGI_FORMAT_R16G16B16A16_FLOAT;
		case DXGI_FORMAT_R32G32B32A32_TYPELESS: return DXGI_FORMAT_R32G32B32A32_FLOAT;
		case DXGI_FORMAT_R10G10B10A2_TYPELESS: return DXGI_FORMAT_R10G10B10A2_UNORM;
		case DXGI_FORMAT_R8G8B8A8_TYPELESS: return DXGI_FORMAT_R8G8B8A8_UNORM;
		case DXGI_FORMAT_R32G8X24_TYPELESS: return DXGI_FORMAT_D32_FLOAT_S8X24_UINT;
		case DXGI_FORMAT_R24G8_TYPELESS: return DXGI_FORMAT_D24_UNORM_S8_UINT;
		case DXGI_FORMAT_R32_TYPELESS: return bDepth ? DXGI_FORMAT_D32_FLOAT : DXGI_FORMAT_R32_FLOAT;
		case DXGI_FORMAT_R16_TYPELESS: return bDepth ? DXGI_FORMAT_D16_UNORM : DXGI_FORMAT_R16_UNORM;
		default: return F;
		}
	}

	void TexBarrier(ID3D12GraphicsCommandList7* C7, ID3D12Resource* R, D3D12_BARRIER_LAYOUT From, D3D12_BARRIER_LAYOUT To,
		D3D12_BARRIER_SYNC SB, D3D12_BARRIER_SYNC SA, D3D12_BARRIER_ACCESS AB, D3D12_BARRIER_ACCESS AA)
	{
		D3D12_TEXTURE_BARRIER B{}; B.SyncBefore = SB; B.SyncAfter = SA; B.AccessBefore = AB; B.AccessAfter = AA; B.LayoutBefore = From; B.LayoutAfter = To;
		B.pResource = R; B.Subresources.IndexOrFirstMipLevel = 0xffffffff; B.Flags = D3D12_TEXTURE_BARRIER_FLAG_NONE;
		D3D12_BARRIER_GROUP G{}; G.Type = D3D12_BARRIER_TYPE_TEXTURE; G.NumBarriers = 1; G.pTextureBarriers = &B;
		C7->Barrier(1, &G);
	}

	struct FLiveView { FVector Origin = FVector::ZeroVector; FRotator Rot = FRotator::ZeroRotator; FMatrix Vp = FMatrix::Identity; float Pre = 1.f; };
	FLiveView LiveViewOf(const FSceneView& View)
	{
		FLiveView V; V.Origin = View.ViewMatrices.GetViewOrigin(); V.Rot = View.ViewRotation; V.Vp = View.ViewMatrices.GetViewProjectionMatrix();
		V.Pre = View.State ? View.State->GetPreExposure() : 1.f; return V;
	}

	void LiveFrame(const FLiveView& View, const FIntRect& VR, ID3D12GraphicsCommandList* Ext = nullptr, uint64 NIn = 0)
	{
		FLive& L = *GLive; FRun& R = *GRun; FPack& P = *L.P;
		ID3D12DynamicRHI* D = GetID3D12DynamicRHI(); ID3D12Device* Dev = D->RHIGetDevice(0);
		const uint64 N = NIn ? NIn : L.N; const int32 Slot = int32(N % 3);
		if (N > 3 && L.Done->GetCompletedValue() < N - 3)
		{
			HANDLE E = CreateEventW(nullptr, 0, 0, nullptr); L.Done->SetEventOnCompletion(N - 3, E); WaitForSingleObject(E, 2000); CloseHandle(E);
		}
		if (L.ArgFrame[Slot] && (L.ArgFrame[Slot] < 5 || L.ArgFrame[Slot] % 60 == 0))
		{
			uint32* A = nullptr; D3D12_RANGE Rr{0, 16384};
			if (SUCCEEDED(L.ArgBack[Slot]->Map(0, &Rr, reinterpret_cast<void**>(&A))))
			{
				UE_LOG(LogTemp, Log, TEXT("Ds: FXLIVE frame %llu draw args: %u x %u, %u x %u"), L.ArgFrame[Slot], A[16], A[17], A[20], A[21]);
				if (L.ArgFrame[Slot] % 60 == 0)
					FFileHelper::SaveArrayToFile(TArrayView<const uint8>(reinterpret_cast<const uint8*>(A), 512 + 120 * 128), *(L.P->Dir / FString::Printf(TEXT("rb_live_%llu.bin"), L.ArgFrame[Slot])));
				D3D12_RANGE None0{0, 0}; L.ArgBack[Slot]->Unmap(0, &None0);
			}
		}
		if (!Ext) { L.Alloc[Slot]->Reset(); L.CL->Reset(L.Alloc[Slot], nullptr); }
		ID3D12GraphicsCommandList* CL = Ext ? Ext : L.CL.GetReference();
		TRefCountPtr<ID3D12GraphicsCommandList7> C7; CL->QueryInterface(IID_PPV_ARGS(C7.GetInitReference()));

		const double Now = FPlatformTime::Seconds();
		if (L.TStart == 0) { L.TStart = Now; L.TLast = Now; }
		const float Dt = FMath::Clamp(float(Now - L.TLast), 0.0001f, 0.25f); L.TLast = Now;
		const FVector Co = View.Origin;
		const FVector3f Cg(float(Co.X / 100.0), float(Co.Z / 100.0), float(Co.Y / 100.0));
		const FRotationMatrix Rm(View.Rot);
		const FVector Fu = Rm.GetScaledAxis(EAxis::X), Uu = Rm.GetScaledAxis(EAxis::Z);
		const FVector3f Fg(float(Fu.X), float(Fu.Z), float(Fu.Y)), Ug(float(Uu.X), float(Uu.Z), float(Uu.Y));
		const FVector3f Bg = -Fg, Rg = FVector3f::CrossProduct(Ug, Bg);
		if (!L.bAnchored && L.bWorld) { L.Ca = L.C0; L.Delta = FVector3f::ZeroVector; L.bAnchored = true; }
		if (!L.bAnchored)
		{

			const float Bc[9] = {Rg.X, Ug.X, Bg.X, Rg.Y, Ug.Y, Bg.Y, Rg.Z, Ug.Z, Bg.Z};
			for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c)
				L.Qr[r * 3 + c] = Bc[r * 3 + 0] * L.B0[c * 3 + 0] + Bc[r * 3 + 1] * L.B0[c * 3 + 1] + Bc[r * 3 + 2] * L.B0[c * 3 + 2];
			L.Ca = Cg; L.Delta = Cg - L.C0; L.bAnchored = true;
		}
		uint8* M = nullptr; D3D12_RANGE None{0, 0}; L.PatchUp[Slot]->Map(0, &None, reinterpret_cast<void**>(&M));
		uint64 Po = 0;
		struct FCopy { uint64 Dst, Src, Bytes; }; TArray<FCopy> Copies;
		auto Put = [&](uint64 Dst, const void* Src, uint64 Bytes) { FMemory::Memcpy(M + Po, Src, Bytes); Copies.Add({Dst, Po, Bytes}); Po = Align(Po + Bytes, 16); };
		if (L.Frm != ~0ull)
		{
			const uint32 Tms = L.T0Ms + uint32((Now - L.TStart) * 1000.0);
			const float Inv = 1.f / Dt;
			for (const uint64 Co3 : {0ull, 16ull, 32ull}) { Put(L.Frm + Co3, &Tms, 4); Put(L.Frm + Co3 + 4, &Dt, 4); Put(L.Frm + Co3 + 8, &Inv, 4); }
			const float Cam[12] = {Rg.X, Ug.X, Bg.X, Cg.X, Rg.Y, Ug.Y, Bg.Y, Cg.Y, Rg.Z, Ug.Z, Bg.Z, Cg.Z};
			Put(L.Frm + 7600, Cam, 48);
		}
		{

			const uint32 Zero = 0;
			if (L.CountOff != ~0ull) Put(L.CountOff + 24, &Zero, 4);
			for (const FDraw& Dr : P.Draws) { const uint64 Pk = P.Packed(Dr.Ind); if (Pk != ~0ull) Put(Pk + 4, &Zero, 4); }
		}
		const FMatrix& Vp = View.Vp;
		float Mx[16];
		for (int j = 0; j < 4; ++j)
		{
			Mx[j * 4 + 0] = float(Vp.M[0][j]); Mx[j * 4 + 1] = float(Vp.M[2][j]); Mx[j * 4 + 2] = float(Vp.M[1][j]); Mx[j * 4 + 3] = float(Vp.M[3][j] / 100.0);
		}
		const float Vs[4] = {float(VR.Width()), float(VR.Height()), 1.f / float(VR.Width()), 1.f / float(VR.Height())};
		for (uint64 B : L.VsBlk) { Put(B, Mx, 64); Put(B + 64, Vs, 16); }
		for (const FLiveRec& Rc : L.Rec)
		{
			TArray<uint8> A = Rc.Orig;
			for (uint32 i = 0; i < Rc.Count; ++i)
			{
				uint8* E = A.GetData() + uint64(i) * Rc.Stride;
				{

					const float* Mm = reinterpret_cast<const float*>(E); bool bOk = true;
					for (int r = 0; r < 3 && bOk; ++r) { const float Lq = Mm[r * 4] * Mm[r * 4] + Mm[r * 4 + 1] * Mm[r * 4 + 1] + Mm[r * 4 + 2] * Mm[r * 4 + 2]; bOk = Lq > 1e-4f && Lq < 1e4f && FMath::IsFinite(Mm[r * 4 + 3]) && FMath::Abs(Mm[r * 4 + 3]) < 1e5f; }
					if (!bOk) continue;
				}
				for (const int Mo : {0, 96})
				{
					float* Mm = reinterpret_cast<float*>(E + Mo); float O[12];
					for (int r = 0; r < 3; ++r)
						for (int c = 0; c < 4; ++c)
						{
							float v = 0;
							for (int k = 0; k < 3; ++k) v += L.Qr[r * 3 + k] * (c < 3 ? Mm[k * 4 + c] : Mm[k * 4 + 3] - L.C0[k]);
							O[r * 4 + c] = c < 3 ? v : v + L.Ca[r];
						}
					FMemory::Memcpy(Mm, O, 48);
				}
			}
			Put(Rc.Off, A.GetData(), A.Num());
		}
		{
			FScopeLock Lk(&L.SkinLock);
			for (const FLiveSkin& S : L.Skin)
			{
				if (!S.bHave) continue;
				for (uint64 O : S.PosOff) Put(O, S.OutPos.GetData(), S.OutPos.Num());
				for (uint64 O : S.NrmOff) Put(O, S.OutNrm.GetData(), S.OutNrm.Num());
			}
		}
		L.PatchUp[Slot]->Unmap(0, nullptr);

		if (!Ext)
		{
			if (!L.bWaitedUpload) { L.Q->Wait(R.Fence, GUploadSignal); L.bWaitedUpload = true; }
			L.Q->Wait(L.Ready, N);
		}

		Barrier(CL, R.Mem, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_COPY_DEST);
		for (const FCopy& Cp : Copies) CL->CopyBufferRegion(R.Mem, Cp.Dst, L.PatchUp[Slot], Cp.Src, Cp.Bytes);
		Barrier(CL, R.Mem, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
		Barrier(CL, R.AuxR, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
		Barrier(CL, R.AuxW, D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
		ID3D12DescriptorHeap* Heaps[2] = {R.Heap, R.SampHeap};
		CL->SetDescriptorHeaps(2, Heaps);
		CL->SetComputeRootSignature(R.Root);
		uint32 K[38] = {};
		K[0] = kChunkTab; K[1] = uint32(P.Base); K[2] = uint32(P.Base >> 32); K[3] = P.NChunks;
		K[4] = kResTab; K[5] = uint32(kResTabBytes / 16 - 1); K[6] = kMiss; K[7] = kMissCap;
		K[8] = kNullSrv; K[9] = kNullUav; K[10] = 0; K[11] = kSampTab; K[12] = uint32(kSampTabBytes / 16 - 1);
		K[13] = kNullMem; K[14] = kDirty; K[15] = kLines;
		K[32] = K[33] = K[34] = 0xffffffffu;
		D3D12_RESOURCE_STATES ArgSt = D3D12_RESOURCE_STATE_COMMON;
		auto ArgsFrom = [&](uint64 PackedOff, uint64 ArgOff, uint64 Bytes)
		{
			Barrier(CL, R.Mem, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE);
			if (ArgSt != D3D12_RESOURCE_STATE_COPY_DEST) { Barrier(CL, R.Arg, ArgSt, D3D12_RESOURCE_STATE_COPY_DEST); ArgSt = D3D12_RESOURCE_STATE_COPY_DEST; }
			CL->CopyBufferRegion(R.Arg, ArgOff, R.Mem, PackedOff, Bytes);
			Barrier(CL, R.Mem, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
			Barrier(CL, R.Arg, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT); ArgSt = D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT;
		};
		for (const FDisp& Dp : P.List)
		{
			FMemory::Memcpy(&K[16], Dp.Ud, sizeof(Dp.Ud));
			CL->SetPipelineState(R.Pso[Dp.Hash]);
			CL->SetComputeRoot32BitConstants(0, 38, K, 0);
			if (Dp.Ind)
			{
				const uint64 Pk = P.Packed(Dp.Ind);
				if (Pk == ~0ull) continue;
				ArgsFrom(Pk, 0, 12);
				CL->ExecuteIndirect(R.DispSig, 1, R.Arg, 0, nullptr, 0);
			}
			else CL->Dispatch(Dp.G[0], Dp.G[1], Dp.G[2]);
			UavBarrier(CL, nullptr);
		}

		if (Ext && L.Quads.IsValid())
		{
			ID3D12Resource* Qr = D->RHIGetResource(L.Quads->GetRHI());
			if (Qr && !L.bQuadsView) { RawUav(Dev, R.Heap, kQuadsUav, Qr, 0, uint64(DsFxRun::QuadHeader) + uint64(DsFxRun::QuadCap) * DsFxRun::QuadBytes); L.bQuadsView = true; }

			const FMatrix44f Iv(View.Vp.Inverse());
			uint8* M2 = nullptr; D3D12_RANGE None2{0, 0};
			if (Qr && SUCCEEDED(L.PatchUp[Slot]->Map(0, &None2, reinterpret_cast<void**>(&M2))))
			{
				FMemory::Memcpy(M2 + Po, &Iv.M[0][0], 64); L.PatchUp[Slot]->Unmap(0, nullptr);

				auto BufB = [&](D3D12_BARRIER_SYNC Sb, D3D12_BARRIER_ACCESS Ab, D3D12_BARRIER_SYNC Sa, D3D12_BARRIER_ACCESS Aa)
				{
					D3D12_BUFFER_BARRIER Bb{}; Bb.SyncBefore = Sb; Bb.SyncAfter = Sa; Bb.AccessBefore = Ab; Bb.AccessAfter = Aa; Bb.pResource = Qr; Bb.Offset = 0; Bb.Size = UINT64_MAX;
					D3D12_BARRIER_GROUP G{}; G.Type = D3D12_BARRIER_TYPE_BUFFER; G.NumBarriers = 1; G.pBufferBarriers = &Bb; C7->Barrier(1, &G);
				};
				if (C7)
				{
					BufB(D3D12_BARRIER_SYNC_COMPUTE_SHADING, D3D12_BARRIER_ACCESS_UNORDERED_ACCESS, D3D12_BARRIER_SYNC_COPY, D3D12_BARRIER_ACCESS_COPY_DEST);
					CL->CopyBufferRegion(Qr, 256, L.PatchUp[Slot], Po, 64);
					BufB(D3D12_BARRIER_SYNC_COPY, D3D12_BARRIER_ACCESS_COPY_DEST, D3D12_BARRIER_SYNC_COMPUTE_SHADING, D3D12_BARRIER_ACCESS_UNORDERED_ACCESS);
				}
			}
			if (L.Data && !L.bDataView)
			{
				if (ID3D12Resource* Dr = D->RHIGetResource(L.Data))
				{
					D3D12_UNORDERED_ACCESS_VIEW_DESC U{}; U.Format = DXGI_FORMAT_R32G32B32A32_FLOAT; U.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
					Dev->CreateUnorderedAccessView(Dr, nullptr, &U, ::Slot(Dev, R.Heap, kQuadTexUav));    L.bDataView = true;
				}
			}
			const uint32 Per = DsFxRun::QuadCap / uint32(FMath::Clamp(P.Draws.Num(), 1, int32(DsFxRun::QuadSlots)));
			for (int32 i = 0; Qr && i < P.Draws.Num() && i < int32(DsFxRun::QuadSlots); ++i)
			{
				const FDraw& Dr = P.Draws[i];
				TRefCountPtr<ID3D12PipelineState>* Ps = L.ExpPso.Find(Dr.Vs);
				if (!Ps)
				{
					TArray<uint8> B; TRefCountPtr<ID3D12PipelineState> Np;
					if (FFileHelper::LoadFileToArray(B, *FString::Printf(TEXT("E:/DemonsSouls/cache/hlsl/%016llx_expand.dxil"), Dr.Vs)))
					{
						D3D12_COMPUTE_PIPELINE_STATE_DESC Pd{}; Pd.pRootSignature = R.Root; Pd.CS.pShaderBytecode = B.GetData(); Pd.CS.BytecodeLength = B.Num();
						if (FAILED(Dev->CreateComputePipelineState(&Pd, IID_PPV_ARGS(Np.GetInitReference())))) Np = nullptr;
					}
					UE_LOG(LogTemp, Log, TEXT("Ds: FXLIVE corner step for draw program %016llx: %s"), Dr.Vs, Np ? TEXT("ready") : TEXT("MISSING (bash fxexpand/build.sh)"));
					Ps = &L.ExpPso.Add(Dr.Vs, Np);
				}
				if (!Ps->IsValid()) continue;
				FMemory::Memcpy(&K[16], Dr.VsUd, 64);

				K[16 + 4] = kQuadsUav; K[16 + 5] = Per * uint32(i); K[16 + 6] = uint32(Dr.Ind); K[16 + 7] = uint32(Dr.Ind >> 32); K[16 + 8] = Per * uint32(i + 1); K[16 + 9] = uint32(i); K[16 + 10] = L.bDataView ? kQuadTexUav : 0u;
				CL->SetPipelineState(*Ps);
				CL->SetComputeRoot32BitConstants(0, 38, K, 0);
				CL->Dispatch(Per * 4 / 64, 1, 1);
			}
			UavBarrier(CL, nullptr);
		}

		ID3D12Resource* Col = D->RHIGetResource(L.Color); ID3D12Resource* Dep = D->RHIGetResource(L.Depth);
		if (!Ext && C7 && Col && Dep)
		{
			RwRead(CL, R.Rw, true);
			TexBarrier(C7, Col, D3D12_BARRIER_LAYOUT_DIRECT_QUEUE_COPY_SOURCE, D3D12_BARRIER_LAYOUT_RENDER_TARGET, D3D12_BARRIER_SYNC_NONE, D3D12_BARRIER_SYNC_RENDER_TARGET, D3D12_BARRIER_ACCESS_NO_ACCESS, D3D12_BARRIER_ACCESS_RENDER_TARGET);
			TexBarrier(C7, Dep, D3D12_BARRIER_LAYOUT_DIRECT_QUEUE_COPY_SOURCE, D3D12_BARRIER_LAYOUT_DEPTH_STENCIL_READ, D3D12_BARRIER_SYNC_NONE, D3D12_BARRIER_SYNC_DEPTH_STENCIL, D3D12_BARRIER_ACCESS_NO_ACCESS, D3D12_BARRIER_ACCESS_DEPTH_STENCIL_READ);
			D3D12_CPU_DESCRIPTOR_HANDLE Rt[2] = {L.Rtv->GetCPUDescriptorHandleForHeapStart(), L.Rtv->GetCPUDescriptorHandleForHeapStart()};
			Rt[1].ptr += Dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
			const D3D12_CPU_DESCRIPTOR_HANDLE Ds = L.Dsv->GetCPUDescriptorHandleForHeapStart();
			CL->OMSetRenderTargets(2, Rt, 0, &Ds);
			if (!GLiveDepth.load()) { const float Mg[4] = {4, 0, 4, 1}; const D3D12_RECT Sq{VR.Min.X + 40, VR.Min.Y + 120, VR.Min.X + 104, VR.Min.Y + 184}; CL->ClearRenderTargetView(Rt[0], Mg, 1, &Sq); }
			CL->SetGraphicsRootSignature(R.GfxRoot);
			D3D12_VIEWPORT Vw{float(VR.Min.X), float(VR.Min.Y), float(VR.Width()), float(VR.Height()), 0, 1}; D3D12_RECT Sc{VR.Min.X, VR.Min.Y, VR.Max.X, VR.Max.Y};
			CL->RSSetViewports(1, &Vw); CL->RSSetScissorRects(1, &Sc);
			const float Pre = View.Pre;
			const float Gn = Pre * GLiveGain.load(); const float Bf[4] = {Gn, Gn, Gn, 1.f}; CL->OMSetBlendFactor(Bf);
			for (int32 i = 0; i < P.Draws.Num() && GLiveDraw.load(); ++i)
			{
				const FDraw& Dr = P.Draws[i];
				const uint64 Pk = P.Packed(Dr.Ind);
				const uint64 Key = (Dr.Vs ^ (Dr.Ps * 31) ^ (uint64(Dr.Blend) << 7) ^ (uint64(L.RtvFmt) << 40) ^ (uint64(L.DsvFmt) << 50)) ^ (GLiveDepth.load() ? 0 : (1ull << 63));
				TRefCountPtr<ID3D12PipelineState>* Ps = L.Pso.Find(Key);
				if (Pk == ~0ull || !Ps) continue;
				CL->SetPipelineState(*Ps);
				CL->IASetPrimitiveTopology(Dr.Prim == 6 ? D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP : D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
				FMemory::Memcpy(&K[16], Dr.VsUd, 64); CL->SetGraphicsRoot32BitConstants(0, 32, K, 0);
				FMemory::Memcpy(&K[16], Dr.PsUd, 64); CL->SetGraphicsRoot32BitConstants(1, 32, K, 0);
				ArgsFrom(Pk, 64 + 16 * (i & 7), 16);
				CL->ExecuteIndirect(R.DrawSig, 1, R.Arg, 64 + 16 * (i & 7), nullptr, 0);
				UavBarrier(CL, R.Mem);
			}
			TexBarrier(C7, Col, D3D12_BARRIER_LAYOUT_RENDER_TARGET, D3D12_BARRIER_LAYOUT_DIRECT_QUEUE_COPY_SOURCE, D3D12_BARRIER_SYNC_RENDER_TARGET, D3D12_BARRIER_SYNC_NONE, D3D12_BARRIER_ACCESS_RENDER_TARGET, D3D12_BARRIER_ACCESS_NO_ACCESS);
			RwRead(CL, R.Rw, false);
			TexBarrier(C7, Dep, D3D12_BARRIER_LAYOUT_DEPTH_STENCIL_READ, D3D12_BARRIER_LAYOUT_DIRECT_QUEUE_COPY_SOURCE, D3D12_BARRIER_SYNC_DEPTH_STENCIL, D3D12_BARRIER_SYNC_NONE, D3D12_BARRIER_ACCESS_DEPTH_STENCIL_READ, D3D12_BARRIER_ACCESS_NO_ACCESS);
		}
		if (ArgSt != D3D12_RESOURCE_STATE_COPY_SOURCE) Barrier(CL, R.Arg, ArgSt, D3D12_RESOURCE_STATE_COPY_SOURCE);
		CL->CopyBufferRegion(L.ArgBack[Slot], 0, R.Arg, 0, 256); L.ArgFrame[Slot] = N;
		if (L.QuadOff != ~0ull && L.CountOff != ~0ull)
		{
			Barrier(CL, R.Mem, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE);
			CL->CopyBufferRegion(L.ArgBack[Slot], 256, R.Mem, L.CountOff, 112);
			CL->CopyBufferRegion(L.ArgBack[Slot], 512, R.Mem, L.QuadOff, 120 * 128);
			Barrier(CL, R.Mem, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
		}
		Barrier(CL, R.Arg, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_COMMON);
		Barrier(CL, R.Mem, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);
		Barrier(CL, R.AuxR, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COMMON);
		Barrier(CL, R.AuxW, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COMMON);
		if (!Ext)
		{
			CL->Close();
			ID3D12CommandList* Lists[1] = {CL};
			L.Q->ExecuteCommandLists(1, Lists);
			L.Q->Signal(L.Done, N);
		}
		if (L.Logged < 3) { ++L.Logged; UE_LOG(LogTemp, Log, TEXT("Ds: FXLIVE frame %llu: %d dispatches, %d draws, view %dx%d, pre-exposure %.3f, offset %.1f %.1f %.1f m"), N, P.List.Num(), P.Draws.Num(), VR.Width(), VR.Height(), View.Pre, L.Delta.X, L.Delta.Y, L.Delta.Z); }
	}

	bool LiveTargets(FRHICommandListBase& RHICmdList, FRDGTextureRef SC, FRDGTextureRef SD)
	{
		FLive& L = *GLive; FRun& R = *GRun;
		const FIntPoint Ext = SC->Desc.Extent;
		if (L.Color && L.Extent == Ext && L.ColorFmt == SC->Desc.Format && L.DepthFmt == SD->Desc.Format) return true;
		ID3D12DynamicRHI* D = GetID3D12DynamicRHI(); ID3D12Device* Dev = D->RHIGetDevice(0);
		const FRHITextureCreateDesc Cd = FRHITextureCreateDesc::Create2D(TEXT("DsFxColor"), Ext, SC->Desc.Format)
			.SetFlags(ETextureCreateFlags::RenderTargetable | ETextureCreateFlags::ShaderResource).SetInitialState(ERHIAccess::CopySrc);
		const FRHITextureCreateDesc Dd = FRHITextureCreateDesc::Create2D(TEXT("DsFxDepth"), Ext, SD->Desc.Format)
			.SetFlags(ETextureCreateFlags::DepthStencilTargetable | ETextureCreateFlags::ShaderResource).SetClearValue(FClearValueBinding::DepthFar).SetInitialState(ERHIAccess::CopySrc);
		L.Color = RHICmdList.CreateTexture(Cd); L.Depth = RHICmdList.CreateTexture(Dd);
		ID3D12Resource* Col = D->RHIGetResource(L.Color); ID3D12Resource* Dep = D->RHIGetResource(L.Depth);
		if (!Col || !Dep) return false;
		L.RtvFmt = ViewFmt(Col->GetDesc().Format, false); L.DsvFmt = ViewFmt(Dep->GetDesc().Format, true);
		D3D12_RESOURCE_DESC Ad{}; Ad.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D; Ad.Width = Ext.X; Ad.Height = Ext.Y; Ad.DepthOrArraySize = 1; Ad.MipLevels = 1;
		Ad.Format = DXGI_FORMAT_R8G8B8A8_UNORM; Ad.SampleDesc.Count = 1; Ad.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
		D3D12_HEAP_PROPERTIES Hp{}; Hp.Type = D3D12_HEAP_TYPE_DEFAULT; D3D12_CLEAR_VALUE Cv{}; Cv.Format = Ad.Format;
		L.Aux = nullptr; Dev->CreateCommittedResource(&Hp, D3D12_HEAP_FLAG_NONE, &Ad, D3D12_RESOURCE_STATE_RENDER_TARGET, &Cv, IID_PPV_ARGS(L.Aux.GetInitReference()));
		D3D12_RENDER_TARGET_VIEW_DESC Rv{}; Rv.Format = L.RtvFmt; Rv.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
		D3D12_CPU_DESCRIPTOR_HANDLE H = L.Rtv->GetCPUDescriptorHandleForHeapStart();
		Dev->CreateRenderTargetView(Col, &Rv, H); H.ptr += Dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV); Dev->CreateRenderTargetView(L.Aux, nullptr, H);
		D3D12_DEPTH_STENCIL_VIEW_DESC Dv{}; Dv.Format = L.DsvFmt; Dv.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D; Dv.Flags = D3D12_DSV_FLAG_READ_ONLY_DEPTH | (L.DsvFmt == DXGI_FORMAT_D32_FLOAT || L.DsvFmt == DXGI_FORMAT_D16_UNORM ? D3D12_DSV_FLAG_NONE : D3D12_DSV_FLAG_READ_ONLY_STENCIL);
		Dev->CreateDepthStencilView(Dep, &Dv, L.Dsv->GetCPUDescriptorHandleForHeapStart());
		for (int32 Dm = 0; Dm < 2; ++Dm)
		for (const FDraw& Dr : L.P->Draws)
		{
			const uint64 Key = (Dr.Vs ^ (Dr.Ps * 31) ^ (uint64(Dr.Blend) << 7) ^ (uint64(L.RtvFmt) << 40) ^ (uint64(L.DsvFmt) << 50)) ^ (Dm ? (1ull << 63) : 0);
			if (L.Pso.Contains(Key)) continue;
			const TArray<uint8>& Vb = L.P->GfxDxil[Dr.Vs]; const TArray<uint8>& Pb = L.P->GfxDxil[Dr.Ps];
			D3D12_GRAPHICS_PIPELINE_STATE_DESC G{};
			G.pRootSignature = R.GfxRoot; G.VS = {Vb.GetData(), SIZE_T(Vb.Num())}; G.PS = {Pb.GetData(), SIZE_T(Pb.Num())};
			const uint32 Bc = Dr.Blend; const bool bSep = (Bc >> 29) & 1;
			auto BlendF = [](uint32 f, bool a) -> D3D12_BLEND {
				switch (f) { case 0: return D3D12_BLEND_ZERO; case 1: return D3D12_BLEND_ONE; case 2: return a ? D3D12_BLEND_SRC_ALPHA : D3D12_BLEND_SRC_COLOR;
					case 3: return a ? D3D12_BLEND_INV_SRC_ALPHA : D3D12_BLEND_INV_SRC_COLOR; case 4: return D3D12_BLEND_SRC_ALPHA; case 5: return D3D12_BLEND_INV_SRC_ALPHA;
					case 6: return D3D12_BLEND_DEST_ALPHA; case 7: return D3D12_BLEND_INV_DEST_ALPHA; default: return D3D12_BLEND_ONE; } };
			D3D12_RENDER_TARGET_BLEND_DESC& B0 = G.BlendState.RenderTarget[0];
			B0.BlendEnable = (Bc >> 30) & 1;

			B0.SrcBlend = (Bc & 31) == 1 ? D3D12_BLEND_BLEND_FACTOR : BlendF(Bc & 31, false); B0.DestBlend = BlendF((Bc >> 8) & 31, false); B0.BlendOp = D3D12_BLEND_OP_ADD;
			B0.SrcBlendAlpha = BlendF(bSep ? (Bc >> 16) & 31 : Bc & 31, true); B0.DestBlendAlpha = BlendF(bSep ? (Bc >> 24) & 31 : (Bc >> 8) & 31, true); B0.BlendOpAlpha = D3D12_BLEND_OP_ADD;
			B0.RenderTargetWriteMask = 7;
			G.BlendState.RenderTarget[1].RenderTargetWriteMask = 15; G.BlendState.IndependentBlendEnable = 1;
			G.SampleMask = ~0u;
			G.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID; G.RasterizerState.CullMode = D3D12_CULL_MODE_NONE; G.RasterizerState.DepthClipEnable = 1;
			G.DepthStencilState.DepthEnable = Dm ? 0 : 1; G.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO; G.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_GREATER_EQUAL;
			G.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
			G.NumRenderTargets = 2; G.RTVFormats[0] = L.RtvFmt; G.RTVFormats[1] = DXGI_FORMAT_R8G8B8A8_UNORM; G.DSVFormat = L.DsvFmt; G.SampleDesc.Count = 1;
			TRefCountPtr<ID3D12PipelineState> Ps;
			const HRESULT Hr = Dev->CreateGraphicsPipelineState(&G, IID_PPV_ARGS(Ps.GetInitReference()));
			if (FAILED(Hr)) { UE_LOG(LogTemp, Error, TEXT("Ds: FXLIVE draw pipeline failed 0x%08x (rtv %d dsv %d)"), uint32(Hr), int(L.RtvFmt), int(L.DsvFmt)); return false; }
			L.Pso.Add(Key, Ps);
		}
		L.Extent = Ext; L.ColorFmt = SC->Desc.Format; L.DepthFmt = SD->Desc.Format;
		UE_LOG(LogTemp, Log, TEXT("Ds: FXLIVE targets %dx%d colour %d depth %d"), Ext.X, Ext.Y, int(L.RtvFmt), int(L.DsvFmt));
		return true;
	}

	BEGIN_SHADER_PARAMETER_STRUCT(FDsFxQuadsParams, )
		RDG_BUFFER_ACCESS(Quads, ERHIAccess::UAVCompute)
		RDG_TEXTURE_ACCESS(Data, ERHIAccess::UAVCompute)
	END_SHADER_PARAMETER_STRUCT()
	BEGIN_SHADER_PARAMETER_STRUCT(FDsFxLiveParams, )
		RDG_TEXTURE_ACCESS(Color, ERHIAccess::CopySrc)
		RDG_TEXTURE_ACCESS(Depth, ERHIAccess::CopySrc)
	END_SHADER_PARAMETER_STRUCT()

	class FDsFxView : public FSceneViewExtensionBase
	{
	public:
		FDsFxView(const FAutoRegister& Ar) : FSceneViewExtensionBase(Ar) {}
		virtual void SetupViewFamily(FSceneViewFamily&) override {}
		virtual void SetupView(FSceneViewFamily&, FSceneView&) override {}
		virtual void BeginRenderViewFamily(FSceneViewFamily&) override {}
		virtual void PrePostProcessPass_RenderThread(FRDGBuilder& GraphBuilder, const FSceneView& View, const FPostProcessingInputs& Inputs) override
		{
			if (!GLive || !GRun || !GUploadSignal || View.bIsSceneCapture || View.bIsReflectionCapture || !Inputs.SceneTextures) return;
			FLive& L = *GLive;
			if (GLiveOnList.load())
			{

				FIntRect VR = View.UnscaledViewRect; if (VR.Width() <= 0 || VR.Height() <= 0) return;
				const uint64 N = ++L.N; const FLiveView V = LiveViewOf(View); const bool bFirst = !L.bWaitedUpload; L.bWaitedUpload = true;
				ID3D12Fence* Done = L.Done; ID3D12Fence* Up = GRun->Fence; const uint64 UpV = GUploadSignal;
				FDsFxQuadsParams* Qp = GraphBuilder.AllocParameters<FDsFxQuadsParams>();
				Qp->Quads = L.Quads.IsValid() ? GraphBuilder.RegisterExternalBuffer(L.Quads) : nullptr;
				Qp->Data = L.DataRt.IsValid() ? GraphBuilder.RegisterExternalTexture(L.DataRt) : nullptr;
				if (Qp->Data) GraphBuilder.SetTextureAccessFinal(Qp->Data, ERHIAccess::SRVMask);
				GraphBuilder.AddPass(RDG_EVENT_NAME("DsFxOnList"), Qp, ERDGPassFlags::Compute | ERDGPassFlags::NeverCull, [V, VR, N, bFirst, Done, Up, UpV](FRHICommandList& Cmd)
				{
					Cmd.EnqueueLambda([V, VR, N, bFirst, Done, Up, UpV](FRHICommandList& C)
					{
						ID3D12DynamicRHI* D = GetID3D12DynamicRHI();
						if (bFirst) D->RHIWaitManualFence(C, Up, UpV);
						ID3D12GraphicsCommandList* CL = D->RHIGetGraphicsCommandList(C, 0);
						LiveFrame(V, VR, CL, N);
						D->RHIFinishExternalComputeWork(C, 0, CL);
						D->RHISignalManualFence(C, Done, N);
					});
				});
				return;
			}
			FRDGTextureRef SC = Inputs.SceneTextures->GetParameters()->SceneColorTexture;
			FRDGTextureRef SD = Inputs.SceneTextures->GetParameters()->SceneDepthTexture;
			if (!SC || !SD || !LiveTargets(GraphBuilder.RHICmdList, SC, SD)) return;
			FIntRect VR = View.UnscaledViewRect; VR.Max.X = FMath::Min(VR.Max.X, L.Extent.X); VR.Max.Y = FMath::Min(VR.Max.Y, L.Extent.Y);
			if (VR.Width() <= 0 || VR.Height() <= 0) return;
			const uint64 N = ++L.N;
			FRDGTextureRef C = GraphBuilder.RegisterExternalTexture(CreateRenderTarget(L.Color, TEXT("DsFxColor")));
			FRDGTextureRef Dp = GraphBuilder.RegisterExternalTexture(CreateRenderTarget(L.Depth, TEXT("DsFxDepth")));
			{
				FDsFxLiveParams* Pa = GraphBuilder.AllocParameters<FDsFxLiveParams>(); Pa->Color = C; Pa->Depth = Dp;
				ID3D12Fence* Done = L.Done;
				GraphBuilder.AddPass(RDG_EVENT_NAME("DsFxWaitPrevious"), Pa, ERDGPassFlags::Copy | ERDGPassFlags::NeverCull, [Done, N](FRHICommandList& Cmd)
				{ Cmd.EnqueueLambda([Done, N](FRHICommandList& C) { if (N > 1) GetID3D12DynamicRHI()->RHIWaitManualFence(C, Done, N - 1); }); });
			}
			AddCopyTexturePass(GraphBuilder, SC, C);
			AddCopyTexturePass(GraphBuilder, SD, Dp);
			{
				FDsFxLiveParams* Pa = GraphBuilder.AllocParameters<FDsFxLiveParams>(); Pa->Color = C; Pa->Depth = Dp;
				ID3D12Fence* Ready = L.Ready;
				GraphBuilder.AddPass(RDG_EVENT_NAME("DsFxReady"), Pa, ERDGPassFlags::Copy | ERDGPassFlags::NeverCull, [Ready, N](FRHICommandList& Cmd)
				{ Cmd.EnqueueLambda([Ready, N](FRHICommandList& C) { GetID3D12DynamicRHI()->RHISignalManualFence(C, Ready, N); }); });
			}
			LiveFrame(LiveViewOf(View), VR);
			{
				FDsFxLiveParams* Pa = GraphBuilder.AllocParameters<FDsFxLiveParams>(); Pa->Color = C; Pa->Depth = Dp;
				ID3D12Fence* Done = L.Done;
				GraphBuilder.AddPass(RDG_EVENT_NAME("DsFxDone"), Pa, ERDGPassFlags::Copy | ERDGPassFlags::NeverCull, [Done, N](FRHICommandList& Cmd)
				{ Cmd.EnqueueLambda([Done, N](FRHICommandList& C) { GetID3D12DynamicRHI()->RHIWaitManualFence(C, Done, N); }); });
			}
			FRHICopyTextureInfo Ci; Ci.Size = FIntVector(VR.Width(), VR.Height(), 1); Ci.SourcePosition = FIntVector(VR.Min.X, VR.Min.Y, 0); Ci.DestPosition = Ci.SourcePosition;
			AddCopyTexturePass(GraphBuilder, C, SC, Ci);
			GraphBuilder.SetTextureAccessFinal(C, ERHIAccess::CopySrc);
			GraphBuilder.SetTextureAccessFinal(Dp, ERHIAccess::CopySrc);
		}
	};
	TSharedPtr<FDsFxView, ESPMode::ThreadSafe> GLiveView;
}

TRefCountPtr<FRDGPooledBuffer> DsFxRun::Quads() { return GLive ? GLive->Quads : nullptr; }
FTextureRHIRef DsFxRun::DrawTexture(int32 Slot) { if (!GLive) return nullptr; return Slot < 0 ? GLive->Data : (Slot < 8 ? GLive->Arr[Slot] : nullptr); }

void DsFxRun::Live(const FString& FrameArg)
{
	TArray<FString> Wd; FrameArg.ParseIntoArrayWS(Wd); const FString Frame = Wd.Num() ? Wd[0] : FrameArg; const bool bWorld = Wd.Contains(TEXT("world"));
	if (Frame == TEXT("nodepth") || Frame == TEXT("depth")) { GLiveDepth = Frame == TEXT("depth"); UE_LOG(LogTemp, Log, TEXT("Ds: FXLIVE depth test %s"), *Frame); return; }
	if (Frame == TEXT("bright") || Frame == TEXT("normal")) { GLiveGain = Frame == TEXT("bright") ? 1000.f : 1.f; UE_LOG(LogTemp, Log, TEXT("Ds: FXLIVE gain %s"), *Frame); return; }
	if (Frame == TEXT("off") || Frame == TEXT("on")) { GLiveDraw = Frame == TEXT("on"); UE_LOG(LogTemp, Log, TEXT("Ds: FXLIVE draw %s"), *Frame); return; }
	if (Frame == TEXT("onlist") || Frame == TEXT("queue")) { GLiveOnList = Frame == TEXT("onlist"); UE_LOG(LogTemp, Log, TEXT("Ds: FXLIVE chain on %s"), Frame == TEXT("onlist") ? TEXT("Unreal's command list") : TEXT("own queue")); return; }
	if (GLiveView) { UE_LOG(LogTemp, Warning, TEXT("Ds: FXLIVE already running")); return; }
	TSharedPtr<FPack> P = MakeShared<FPack>();
	P->Dir = FPaths::ProjectSavedDir() / TEXT("FxReplay") / Frame;
	P->Times = 0; P->bLive = true;
	if (!Load(*P)) { UE_LOG(LogTemp, Error, TEXT("Ds: FXLIVE could not load %s"), *P->Dir); return; }
	FLive* L = new FLive; L->P = P; L->bWorld = bWorld;
	TArray<FString> Lines; FFileHelper::LoadFileToStringArray(Lines, *(P->Dir / TEXT("live.txt")));
	for (const FString& S : Lines)
	{
		TArray<FString> W; S.ParseIntoArrayWS(W);
		if (W.Num() >= 2 && W[0] == TEXT("frm") && L->Frm == ~0ull) L->Frm = FCString::Strtoui64(*W[1], nullptr, 10);
		else if (W.Num() >= 2 && W[0] == TEXT("vsblk")) L->VsBlk.Add(FCString::Strtoui64(*W[1], nullptr, 10));
		else if (W.Num() >= 4 && W[0] == TEXT("rec"))
		{
			FLiveRec Rc; Rc.Off = FCString::Strtoui64(*W[1], nullptr, 10); Rc.Stride = FCString::Atoi(*W[2]); Rc.Count = FCString::Atoi(*W[3]);
			const uint64 Bytes = uint64(Rc.Stride) * Rc.Count;
			if (Rc.Off + Bytes <= uint64(P->Mem.Num())) { Rc.Orig.Append(P->Mem.GetData() + Rc.Off, int32(Bytes)); L->Rec.Add(MoveTemp(Rc)); }
		}
	}
	if (L->Frm != ~0ull && L->Frm + 7648 <= uint64(P->Mem.Num()))
	{
		FMemory::Memcpy(&L->T0Ms, P->Mem.GetData() + L->Frm, 4);
		const float* Cam = reinterpret_cast<const float*>(P->Mem.GetData() + L->Frm + 7600);
		L->C0 = FVector3f(Cam[3], Cam[7], Cam[11]);
		const float Bb[9] = {Cam[0], Cam[1], Cam[2], Cam[4], Cam[5], Cam[6], Cam[8], Cam[9], Cam[10]}; FMemory::Memcpy(L->B0, Bb, sizeof(Bb));
	}

	if (L->T0Ms)
	{
		constexpr uint32 kRecentMs = 3000; uint32 Lo = ~0u; int32 Nr = 0;
		auto Live_ = [](const uint8* E) { const float* Mm = reinterpret_cast<const float*>(E); for (int r = 0; r < 3; ++r) { const float Lq = Mm[r * 4] * Mm[r * 4] + Mm[r * 4 + 1] * Mm[r * 4 + 1] + Mm[r * 4 + 2] * Mm[r * 4 + 2]; if (!(Lq > 1e-4f && Lq < 1e4f)) return false; } return true; };
		for (FLiveRec& Rc : L->Rec) if (Rc.Stride >= 212) for (uint32 i = 0; i < Rc.Count; ++i)
		{
			const uint8* E = Rc.Orig.GetData() + uint64(i) * Rc.Stride; uint32 B; FMemory::Memcpy(&B, E + 196, 4);
			if (Live_(E) && B <= L->T0Ms && L->T0Ms - B <= kRecentMs) Lo = FMath::Min(Lo, B);
		}
		if (Lo != ~0u)
		{
			const uint32 Sh = L->T0Ms - Lo;
			for (FLiveRec& Rc : L->Rec) if (Rc.Stride >= 212) for (uint32 i = 0; i < Rc.Count; ++i)
			{
				uint8* E = Rc.Orig.GetData() + uint64(i) * Rc.Stride; uint32 B; FMemory::Memcpy(&B, E + 196, 4);
				if (Live_(E) && B <= L->T0Ms && L->T0Ms - B <= kRecentMs) { B += Sh; FMemory::Memcpy(E + 196, &B, 4); ++Nr; }
			}
			UE_LOG(LogTemp, Log, TEXT("Ds: FXLIVE %d effect records started again at the live start (born up to %u ms before the capture)"), Nr, Sh);
		}
	}
	for (const FProbe& Q : P->Probe) { if (Q.Name == TEXT("quads")) L->QuadOff = Q.Off; else if (Q.Name == TEXT("count28")) L->CountOff = Q.Off; }
	for (const FString& S : Lines)
	{
		TArray<FString> W; S.ParseIntoArrayWS(W);
		if (W.Num() < 8 || W[0] != TEXT("skin") || W[6] == TEXT("-") || W[1] == TEXT("-1")) continue;
		TArray<uint8> F; if (!FFileHelper::LoadFileToArray(F, *(P->Dir / (TEXT("skin_") + W[7] + TEXT(".bin")))) || F.Num() < 12) continue;
		const uint32* H = reinterpret_cast<const uint32*>(F.GetData());
		FLiveSkin K; K.RecOff = FCString::Strtoui64(*W[1], nullptr, 10); K.Nv = FCString::Atoi(*W[2]); K.Name = FPaths::GetBaseFilename(W[6]);
		if (H[0] != 0x4e4b5344 || H[1] != K.Nv) continue;
		const uint32 Nb = H[2]; const uint8* Q = F.GetData() + 12;
		if (uint64(F.Num()) < 12 + uint64(Nb) * 112 + uint64(K.Nv) * (12 + 12 + 8 + 16)) continue;
		for (uint32 b = 0; b < Nb; ++b)
		{
			K.Bone.Add(FName(ANSI_TO_TCHAR(reinterpret_cast<const char*>(Q)))); const float* Mx = reinterpret_cast<const float*>(Q + 64);
			FMatrix44f Bm = FMatrix44f::Identity; for (int r = 0; r < 3; ++r) for (int c = 0; c < 4; ++c) Bm.M[r][c] = Mx[r * 4 + c]; K.BindG.Add(Bm); Q += 112;
		}
		K.P.SetNumUninitialized(K.Nv); FMemory::Memcpy(K.P.GetData(), Q, K.Nv * 12); Q += K.Nv * 12;
		K.Nn.SetNumUninitialized(K.Nv); FMemory::Memcpy(K.Nn.GetData(), Q, K.Nv * 12); Q += K.Nv * 12;
		K.B.SetNumUninitialized(K.Nv * 4); FMemory::Memcpy(K.B.GetData(), Q, K.Nv * 8); Q += K.Nv * 8;
		K.W.SetNumUninitialized(K.Nv * 4); FMemory::Memcpy(K.W.GetData(), Q, K.Nv * 16);
		auto Offs = [](const FString& X, TArray<uint64>& O) { if (X == TEXT("-")) return; TArray<FString> Z; X.ParseIntoArray(Z, TEXT(",")); for (const FString& z : Z) O.Add(FCString::Strtoui64(*z, nullptr, 10)); };
		Offs(W[3], K.PosOff); Offs(W[4], K.NrmOff);
		UE_LOG(LogTemp, Log, TEXT("Ds: FXLIVE skin %s: %u vertices, %d bones, %d position and %d normal streams"), *K.Name, K.Nv, K.Bone.Num(), K.PosOff.Num(), K.NrmOff.Num());
		L->Skin.Add(MoveTemp(K));
	}
	uint64 Patch = 4096 + 160 * uint64(L->VsBlk.Num()); for (const FLiveRec& Rc : L->Rec) Patch += Align(uint64(Rc.Orig.Num()), 16);
	for (const FLiveSkin& K : L->Skin) Patch += (K.PosOff.Num() + 1) * Align(uint64(K.Nv) * 12, 16) + (K.NrmOff.Num() + 1) * Align(uint64(K.Nv) * 4, 16);
	L->PatchBytes = Patch;
	UE_LOG(LogTemp, Log, TEXT("Ds: FXLIVE %s: %d record arrays, %d draw blocks, frame block %s, captured camera %.2f %.2f %.2f"), *Frame, L->Rec.Num(), L->VsBlk.Num(),
		L->Frm != ~0ull ? TEXT("yes") : TEXT("no"), L->C0.X, L->C0.Y, L->C0.Z);
	ENQUEUE_RENDER_COMMAND(DsFxLiveInit)([P, L](FRHICommandListImmediate& RHICmdList)
	{
		Run(RHICmdList, P);
		if (!GRun || !GUploadSignal) { UE_LOG(LogTemp, Error, TEXT("Ds: FXLIVE set-up failed")); return; }
		{

			const uint32 Bytes = DsFxRun::QuadHeader + DsFxRun::QuadCap * DsFxRun::QuadBytes;
			const FRHIBufferCreateDesc Bd = FRHIBufferCreateDesc::Create(TEXT("DsFxQuads"), Bytes, 4, BUF_UnorderedAccess | BUF_ShaderResource | BUF_ByteAddressBuffer).DetermineInitialState();
			FBufferRHIRef B = UE::RHIResourceUtils::CreateBufferZeroed(RHICmdList, Bd);
			L->Quads = new FRDGPooledBuffer(RHICmdList, B, FRDGBufferDesc::CreateByteAddressDesc(Bytes), Bytes / 4, TEXT("DsFxQuads"));
		}
		{

			const FRHITextureCreateDesc Td = FRHITextureCreateDesc::Create2D(TEXT("DsFxQuadData"), FIntPoint(DsFxRun::DataW, DsFxRun::DataH), PF_A32B32G32R32F)
				.SetFlags(ETextureCreateFlags::ShaderResource | ETextureCreateFlags::UAV).SetInitialState(ERHIAccess::UAVCompute);
			L->Data = RHICmdList.CreateTexture(Td);
			FUnorderedAccessViewRHIRef Uv = RHICmdList.CreateUnorderedAccessView(L->Data, FRHIViewDesc::CreateTextureUAV().SetDimensionFromTexture(L->Data));
			RHICmdList.ClearUAVFloat(Uv, FVector4f(0, 0, 0, 0));
			RHICmdList.Transition(FRHITransitionInfo(L->Data, ERHIAccess::UAVCompute, ERHIAccess::SRVMask));
			L->DataRt = CreateRenderTarget(L->Data, TEXT("DsFxQuadData"));

			FRun& R = *GRun; FPack& Pk = *P; int32 Got = 0;
			if (Pk.Draws.Num())
			{
				auto Rd64 = [&](uint64 A) -> uint64 { const uint64 O = Pk.Packed(A); uint64 X = 0; if (O != ~0ull && O + 8 <= uint64(Pk.Mem.Num())) FMemory::Memcpy(&X, Pk.Mem.GetData() + O, 8); return X; };
				const FDraw& D0 = Pk.Draws[0];
				const uint64 Blk = Rd64(uint64(D0.PsUd[0]) | (uint64(D0.PsUd[1] & 0xffff) << 32));
				for (int32 k = 0; Blk && k < 8; ++k)
				{
					const uint64 O = Pk.Packed(Blk + 344 + 32 * k); if (O == ~0ull || O + 32 > uint64(Pk.Mem.Num())) continue;
					uint32 Tw[2]; FMemory::Memcpy(Tw, Pk.Mem.GetData() + O, 8);
					const uint64 Base = (uint64(Tw[0]) | (uint64(Tw[1] & 0xff) << 32)) << 8;
					for (int32 i = 0; i < Pk.Tex.Num() && i < R.Tex.Num(); ++i)
					{
						const uint64 Bi = (uint64(Pk.Tex[i].A[0]) | (uint64(Pk.Tex[i].A[1] & 0xff) << 32)) << 8;
						if (Bi != Base || !R.Tex[i]) continue;
						const D3D12_RESOURCE_DESC Dd = R.Tex[i]->GetDesc();
						const EPixelFormat Pf = (Dd.Format == DXGI_FORMAT_BC3_UNORM_SRGB || Dd.Format == DXGI_FORMAT_BC3_UNORM || Dd.Format == DXGI_FORMAT_BC3_TYPELESS) ? PF_DXT5
							: (Dd.Format == DXGI_FORMAT_BC1_UNORM_SRGB || Dd.Format == DXGI_FORMAT_BC1_UNORM || Dd.Format == DXGI_FORMAT_BC1_TYPELESS) ? PF_DXT1
							: (Dd.Format == DXGI_FORMAT_BC7_UNORM_SRGB || Dd.Format == DXGI_FORMAT_BC7_UNORM || Dd.Format == DXGI_FORMAT_BC7_TYPELESS) ? PF_BC7 : PF_Unknown;
						const bool bSrgb = Dd.Format == DXGI_FORMAT_BC3_UNORM_SRGB || Dd.Format == DXGI_FORMAT_BC1_UNORM_SRGB || Dd.Format == DXGI_FORMAT_BC7_UNORM_SRGB;
						if (Pf == PF_Unknown || Dd.DepthOrArraySize < 2) { UE_LOG(LogTemp, Warning, TEXT("Ds: FXQUADS slot %d: texture format %d / %d layers not wrapped"), k, int32(Dd.Format), int32(Dd.DepthOrArraySize)); break; }
						L->Arr[k] = GetID3D12DynamicRHI()->RHICreateTexture2DArrayFromResource(Pf, ETextureCreateFlags::ShaderResource | (bSrgb ? ETextureCreateFlags::SRGB : ETextureCreateFlags::None), FClearValueBinding::None, R.Tex[i]);
						++Got; break;
					}
				}
			}
			UE_LOG(LogTemp, Log, TEXT("Ds: FXQUADS data picture %ux%u, %d of 8 draw texture slots found"), DsFxRun::DataW, DsFxRun::DataH, Got);
		}
		ID3D12Device* Dev = GetID3D12DynamicRHI()->RHIGetDevice(0);
		D3D12_COMMAND_QUEUE_DESC Qd{}; Qd.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
		Dev->CreateCommandQueue(&Qd, IID_PPV_ARGS(L->Q.GetInitReference()));
		for (int i = 0; i < 3; ++i)
		{
			Dev->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(L->Alloc[i].GetInitReference()));
			L->PatchUp[i] = Buf(Dev, L->PatchBytes, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ, false);
			L->ArgBack[i] = Buf(Dev, 16384, D3D12_HEAP_TYPE_READBACK, D3D12_RESOURCE_STATE_COPY_DEST, false);
		}
		Dev->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, L->Alloc[0], nullptr, IID_PPV_ARGS(L->CL.GetInitReference()));
		L->CL->Close();
		Dev->CreateFence(0, D3D12_FENCE_FLAG_SHARED, IID_PPV_ARGS(L->Ready.GetInitReference()));
		Dev->CreateFence(0, D3D12_FENCE_FLAG_SHARED, IID_PPV_ARGS(L->Done.GetInitReference()));
		D3D12_DESCRIPTOR_HEAP_DESC Hd{}; Hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV; Hd.NumDescriptors = 2;
		Dev->CreateDescriptorHeap(&Hd, IID_PPV_ARGS(L->Rtv.GetInitReference()));
		Hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV; Hd.NumDescriptors = 1;
		Dev->CreateDescriptorHeap(&Hd, IID_PPV_ARGS(L->Dsv.GetInitReference()));
		GLive = L;
	});
	GLiveView = FSceneViewExtensions::NewExtension<FDsFxView>();

	if (GEngine) for (const FWorldContext& C : GEngine->GetWorldContexts()) if (C.World() && C.World()->IsGameWorld()) { ADsFxQuads::Ensure(C.World()); break; }
	if (L->Skin.Num())
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([L](float) -> bool { PoseSkins(*L); return true; }));
}
