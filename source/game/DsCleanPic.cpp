#include "DsCleanPic.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureCube.h"
#include "HAL/FileManager.h"
#include "RenderUtils.h"
#include "Streaming/TextureMipDataProvider.h"
#include "TextureResource.h"
#include UE_INLINE_GENERATED_CPP_BY_NAME(DsCleanPic)

class FDsCleanMip : public FTextureMipDataProvider
{
	FString File; TArray<int64> At, Size;
public:
	FDsCleanMip(const UTexture* T, const UDsCleanMips& M) : FTextureMipDataProvider(T, ETickState::Init, ETickThread::Async), File(M.File), At(M.At), Size(M.Size) {}
	virtual void Init(const FTextureUpdateContext&, const FTextureUpdateSyncOptions&) override { AdvanceTo(ETickState::GetMips, ETickThread::Async); }
	virtual int32 GetMips(const FTextureUpdateContext& C, int32 First, const FTextureMipInfoArray& L, const FTextureUpdateSyncOptions&) override
	{
		TUniquePtr<FArchive> R(IFileManager::Get().CreateFileReader(*File, FILEREAD_Silent)); AdvanceTo(ETickState::PollMips, ETickThread::Async); if (!R) { UE_LOG(LogTemp, Warning, TEXT("Ds: CLEAN %s is gone"), *File); return First; }
		int32 M = First; TArray<uint8> B; for (; M < L.Num(); ++M)
		{
			if (!At.IsValidIndex(M)) break; const FTextureMipInfo& I = L[M]; const FPixelFormatInfo& P = GPixelFormats[I.Format]; const int64 Row = int64(FMath::DivideAndRoundUp<int32>(I.SizeX, P.BlockSizeX)) * P.BlockBytes; const int32 Rows = FMath::DivideAndRoundUp<int32>(I.SizeY, P.BlockSizeY); if (Row * Rows > Size[M]) break;
			R->Seek(At[M]); uint8* D = static_cast<uint8*>(I.DestData); if (!I.RowPitch || I.RowPitch == Row) R->Serialize(D, Row * Rows); else { B.SetNumUninitialized(Row * Rows); R->Serialize(B.GetData(), Row * Rows); for (int32 y = 0; y < Rows; ++y) FMemory::Memcpy(D + int64(I.RowPitch) * y, B.GetData() + Row * y, Row); }
		}
		return M;
	}
	virtual bool PollMips(const FTextureUpdateSyncOptions&) override { AdvanceTo(ETickState::Done, ETickThread::None); return true; }
	virtual void CleanUp(const FTextureUpdateSyncOptions&) override { AdvanceTo(ETickState::Done, ETickThread::None); } virtual void Cancel(const FTextureUpdateSyncOptions&) override {} virtual ETickThread GetCancelThread() const override { return ETickThread::None; }
};
FTextureMipDataProvider* UDsCleanMips::AllocateMipDataProvider(UTexture* Asset) { return new FDsCleanMip(Asset, *this); }

UTexture* UDsCleanMips::Read(FArchive& R, const FString& InFile, FString& Name, uint32 Keep, FArchive* Pack)
{
	uint16 N = 0; R << N; TArray<ANSICHAR> Z; Z.SetNumZeroed(N + 1); R.Serialize(Z.GetData(), N); Name = FString(Z.GetData()); uint32 W, H, F, Mips, Bytes; R << W << H << F << Mips << Bytes; int64 Off = R.Tell(); if (Pack) R << Off; const int64 End = Off + Bytes, After = Pack ? R.Tell() : End; FArchive& Q = Pack ? *Pack : R; const bool bSix = (Mips >> 8) == 6; Mips &= 255; if (!W || !H) return nullptr;
	if (uint64(FMath::Min(W, H)) * Keep < 4ull * FMath::Max(W, H)) Keep = 0xffffffffu;
	const EPixelFormat P = F == 98 || F == 99 ? PF_BC7 : F == 71 || F == 72 ? PF_DXT1 : F == 77 || F == 78 ? PF_DXT5 : F == 80 ? PF_BC4 : F == 83 ? PF_BC5 : F == 95 ? PF_BC6H : F == 28 || F == 29 ? PF_R8G8B8A8 : F == 41 ? PF_R32_FLOAT : PF_Unknown; const bool bLinear = !(F == 99 || F == 72 || F == 78 || F == 29);
	if (P == PF_Unknown) { UE_LOG(LogTemp, Warning, TEXT("Ds: CLEAN picture %s: format %u is not known"), *Name, F); R.Seek(After); return nullptr; }
	if (bSix)
	{

		UTextureCube* T = UTextureCube::CreateTransient(W, H, P, MakeUniqueObjectName(GetTransientPackage(), UTextureCube::StaticClass(), FName(*(TEXT("clean_") + Name)))); if (!T) { R.Seek(After); return nullptr; }
		T->SRGB = !bLinear; T->Filter = TF_Trilinear; T->NeverStream = true; FTexturePlatformData* D = T->GetPlatformData(); D->Mips.Empty(); TArray<uint8> B; B.SetNumUninitialized(Bytes); Q.Seek(Off); Q.Serialize(B.GetData(), Bytes); const int64 Side = Bytes / 6; int64 At = 0;
		for (uint32 m = 0; m < Mips; ++m)
		{
			const int64 S = CalcTextureMipMapSize(W, H, P, m); if (At + S > Side) break; FTexture2DMipMap* M = new FTexture2DMipMap(FMath::Max(1u, W >> m), FMath::Max(1u, H >> m), 1); D->Mips.Add(M);
			M->BulkData.Lock(LOCK_READ_WRITE); uint8* To = (uint8*)M->BulkData.Realloc(S * 6); for (int32 f = 0; f < 6; ++f) FMemory::Memcpy(To + S * f, B.GetData() + Side * f + At, S); M->BulkData.Unlock(); M->BulkData.SetBulkDataFlags(BULKDATA_SingleUse); At += S;
		}
		R.Seek(After); T->AddToRoot(); T->UpdateResource(); return T;
	}
	UTexture2D* T = UTexture2D::CreateTransient(W, H, P, MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), FName(*(TEXT("clean_") + Name)))); T->SRGB = !bLinear; T->Filter = TF_Trilinear; FTexturePlatformData* D = T->GetPlatformData(); D->Mips.Empty(); UDsCleanMips* U = NewObject<UDsCleanMips>(T); U->File = InFile; int64 At = Off; int32 Far = 0;
	for (uint32 m = 0; m < Mips; ++m)
	{
		const uint32 X = FMath::Max(1u, W >> m), Y = FMath::Max(1u, H >> m); const int64 S = CalcTextureMipMapSize(W, H, P, m); if (At + S > End) break; FTexture2DMipMap* M = new FTexture2DMipMap(X, Y, 1); D->Mips.Add(M); U->At.Add(At); U->Size.Add(S);
		if (FMath::Max(X, Y) <= Keep || m + 1 == Mips) { Q.Seek(At); M->BulkData.Lock(LOCK_READ_WRITE); Q.Serialize(M->BulkData.Realloc(S), S); M->BulkData.Unlock(); M->BulkData.SetBulkDataFlags(BULKDATA_SingleUse);   } else { ++Far; M->BulkData.SetBulkDataFlags(BULKDATA_PayloadAtEndOfFile);   } At += S;
	}
	R.Seek(After); if (Far) { T->NeverStream = false; T->AddAssetUserData(U); } else T->NeverStream = true; T->AddToRoot(); T->UpdateResource(); if (Far) T->LinkStreaming(); return T;
}
