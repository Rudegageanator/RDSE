#include "DsCleanSurf.h"
#include "DsCleanSurface.h"
#include "DsCleanJit.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/VolumeTexture.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Serialization/MemoryReader.h"
#include "TextureResource.h"
#include "Misc/PackageName.h"
#include "UObject/StrongObjectPtr.h"

namespace DsCleanSurfIn
{
	FVector GOrg(0), GSize(0); TStrongObjectPtr<UTexture> GA, GD; TMap<FString, TStrongObjectPtr<UMaterialInterface>> GFound;
	FString Word2(FArchive& R) { uint16 N = 0; R << N; TArray<ANSICHAR> B; B.SetNumZeroed(N + 1); R.Serialize(B.GetData(), N); return FString(B.GetData()); }
	UMaterialInterface* Get(const FString& Path) { return FPackageName::DoesPackageExist(Path) ? LoadObject<UMaterialInterface>(nullptr, *Path) : nullptr; }
	UMaterialInterface* Bare(const FString& Name) { for (const TCHAR* F : { TEXT("/Game/Ds/lyr/"), TEXT("/Game/Nexus/M/"), TEXT("/Game/Tutorial/M/"), TEXT("/Game/Ds/lv6/"), TEXT("/Game/Ds/M/"), TEXT("/Game/Ds/dcl/"), TEXT("/Game/Ds/sky/"), TEXT("/Game/Boletaria13/M/"), TEXT("/Game/Boletaria/M/") }) if (UMaterialInterface* M = Get(F + Name)) return M; return nullptr; }

	struct FProgram { uint8 Places = 32, Marks = 0; TArray<FVector4f> Rows; TStrongObjectPtr<UTexture2D> Sheet; };
	TMap<FString, FProgram> GOps;
	UTexture2D* Sheet(FProgram& P)
	{
		if (P.Sheet) return P.Sheet.Get(); if (!P.Rows.Num()) return nullptr;
		constexpr int32 W = 256; const int32 H = (P.Rows.Num() + W - 1) / W; TArray<FVector4f> D = P.Rows; D.SetNumZeroed(W * H);
		UTexture2D* T = UTexture2D::CreateTransient(W, H, PF_A32B32G32R32F); T->SRGB = false; T->Filter = TF_Nearest; T->NeverStream = true; FTexture2DMipMap& M = T->GetPlatformData()->Mips[0]; FMemory::Memcpy(M.BulkData.Lock(LOCK_READ_WRITE), D.GetData(), D.Num() * 16); M.BulkData.Unlock(); M.BulkData.SetBulkDataFlags(BULKDATA_SingleUse); T->UpdateResource(); P.Sheet.Reset(T); P.Rows.Empty(); return T;
	}
}
using namespace DsCleanSurfIn;

bool DsCleanSurf::Programs(const FString& File)
{
	TArray<uint8> B; if (!FFileHelper::LoadFileToArray(B, *File) || B.Num() < 8 || FMemory::Memcmp(B.GetData(), "DSO2", 4)) { UE_LOG(LogTemp, Warning, TEXT("Ds: CLEAN no surface programs in %s"), *File); return false; }
	FMemoryReader R(B); R.Seek(4); uint32 N = 0; R << N;
	for (uint32 i = 0; i < N && !R.IsError(); ++i) { const FString Nm = Word2(R); FProgram P; uint16 C = 0; R << P.Places << P.Marks << C; P.Rows.SetNumUninitialized(C); R.Serialize(P.Rows.GetData(), C * 16); if (!GOps.Contains(Nm)) GOps.Add(Nm, MoveTemp(P)); }
	UE_LOG(LogTemp, Display, TEXT("Ds: CLEAN %d surface programs made on this PC"), GOps.Num()); return true;
}

UMaterialInterface* DsCleanSurf::Master(const FString& Name, uint8 Marks)
{
	const bool bTwo = (Marks & TwoSided) != 0; const FString Key = Name + (bTwo ? TEXT("_2s") : TEXT("_1s")); if (const auto* F = GFound.Find(Key)) return F->Get();
	UMaterialInterface* M = Get(TEXT("/Game/Ds/clean/") + Key); if (!M) M = Get(TEXT("/Game/Ds/clean/") + Name); if (!M) M = Bare(Name);
	if (!M) { UE_LOG(LogTemp, Warning, TEXT("Ds: CLEAN no master %s, the plain one stands in"), *Name); M = Bare(TEXT("M_plain")); }
	GFound.Add(Key, TStrongObjectPtr<UMaterialInterface>(M)); return M;
}

static bool GWet = false;
void DsCleanSurf::Light(const FVector& Origin, const FVector& Size, UTexture* A, UTexture* D, bool bWater) { GWet = bWater; GOrg = Origin; GSize = Size; GA.Reset(A); GD.Reset(D); }

static UMaterialInterface* MakeOn(UMaterialInterface* B, const TMap<FString, UTexture*>& Pictures, const TMap<FString, float>& Numbers, const TMap<FString, FLinearColor>& Colours)
{
	if (!B) return nullptr; TMap<FString, UTexture*> V; TMap<FString, FLinearColor> C = Colours;
	if (GA && GD && (GWet || !B->GetName().StartsWith(TEXT("M_ops_water")))) { V.Add(TEXT("GiA"), GA.Get()); V.Add(TEXT("GiD"), GD.Get()); C.Add(TEXT("GiO"), FLinearColor(GOrg.X, GOrg.Y, GOrg.Z, 0)); C.Add(TEXT("GiS"), FLinearColor(GSize.X, GSize.Y, GSize.Z, 0)); }
	UDsCleanSurface* M = UDsCleanSurface::Make(B, Pictures, V, Numbers, C);
	M->AddToRoot(); return M;
}

UMaterialInterface* DsCleanSurf::Make(const FString& Name, const TMap<FString, UTexture*>& Pictures, const TMap<FString, float>& Numbers, const TMap<FString, FLinearColor>& Colours, uint8 Marks)
{
	if (Name.StartsWith(TEXT("ops_")))
	{
		FProgram* P = GOps.Find(Name); UTexture2D* T = P ? Sheet(*P) : nullptr; const bool bCube = P && (P->Marks & 1); TMap<FString, UTexture*> Q = Pictures; if (T) Q.Add(TEXT("Prog"), T); else UE_LOG(LogTemp, Warning, TEXT("Ds: CLEAN no program %s"), *Name);
		static const TCHAR* Kind[] = { TEXT(""), TEXT("_water"), TEXT("_glass"), TEXT("_light"), TEXT("_sky") }; const int32 Kd = P ? FMath::Min((P->Marks >> 1) & 7, 4) : 0;
		if (!T) return Make(TEXT("M_plain"), Q, Numbers, Colours, Marks);
		return MakeOn(DsCleanJit::For(Master(FString::Printf(TEXT("M_ops%s%s%s%s%d"), Kind[Kd], P->Marks & 16 ? TEXT("_move") : TEXT(""), Marks & Cut ? TEXT("_cut") : TEXT(""), bCube ? TEXT("_cube") : TEXT(""), bCube ? FMath::Max<int32>(16, P->Places) : (int32)P->Places), Marks), Name), Q, Numbers, Colours);
	}
	return MakeOn(Master(Name, Marks), Pictures, Numbers, Colours);
}

UMaterialInterface* DsCleanSurf::Read(FArchive& R, const TArray<UTexture*>& Pics)
{
	const FString Name = Word2(R); uint8 Marks = 0; uint16 N = 0; R << Marks; TMap<FString, UTexture*> P; TMap<FString, float> F; TMap<FString, FLinearColor> C;
	R << N; for (uint16 i = 0; i < N; ++i) { const FString K = Word2(R); int32 T = -1; R << T; if (Pics.IsValidIndex(T)) P.Add(K, Pics[T]); }
	R << N; for (uint16 i = 0; i < N; ++i) { const FString K = Word2(R); float V = 0; R << V; F.Add(K, V); }
	R << N; for (uint16 i = 0; i < N; ++i) { const FString K = Word2(R); FLinearColor V; R << V.R << V.G << V.B << V.A; C.Add(K, V); }
	return Make(Name, P, F, C, Marks);
}

void DsCleanSurf::Piece(UPrimitiveComponent* C, const FVector4f& Own) { if (C) C->SetCustomPrimitiveDataVector4(0, FVector4(Own.X + 1, Own.Y + 1, Own.Z + 1, Own.W + 1)); }
