#pragma once
#include "CoreMinimal.h"

struct NEXUSUE_API FDsFxField
{
	FString Name, Kind, Src;
	int32 W = 0, H = 0, D = 0; int64 Offset = 0, Bytes = 0; bool bRepeat = false;
	TArray<FString> Users;
	struct FPlace { FString Level; FVector Centre = FVector::ZeroVector, Size = FVector::ZeroVector; };
	TArray<FPlace> Boxes;
	TArray<uint8> Voxels;

	bool Load() const;
	void Unload() const;
	static void UnloadAll();

	FVector4f Sample(const FVector3f& Uvw) const;

	bool SampleWorld(const FVector& At, int32 B, FVector4f& Out) const;

	static FVector3f DecodeWind(const FVector4f& Raw, float Strength = 1.f);

	bool WindAt(const FVector& At, int32 B, FVector& OutUe, float Strength = 1.f) const;

	static const FDsFxField* Find(const FString& FieldName);
	static const FDsFxField* WindOf(const FString& Level, int32* BoxIndex = nullptr);
	static TArray<const FDsFxField*> OfEffect(const FString& Cprt);
	static const TArray<FDsFxField>& All();

	static FString DdsPath(const FDsFxField& F) { return TEXT("E:/DemonsSouls/data/textures_dds/") + F.Src; }
};
