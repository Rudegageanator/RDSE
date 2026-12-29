#pragma once

#include "CoreMinimal.h"
class UMaterialInterface;
class UStaticMesh;
class UWorld;

namespace DsCleanLib
{

	FString Folder();

	void Ready(const TArray<FString>& Paths);

	UStaticMesh* Find(const FString& Path);
	  UStaticMesh* Borrow(const FString& Path);

	void Things(TMap<FString, FSoftObjectPath>& Where);

	UStaticMesh* Thing(const FString& Path);

	class UTexture* Picture(const FString& Path);

	class UTexture* Loose(const FString& Path);

	UMaterialInterface* Surface(const FString& Path);

	UMaterialInterface* Own(const FString& Path);

	const TArray<float>& Numbers(const FString& Material, const FString& Parameter);

	bool Light(const FString& Map);

	void Dress(class UStaticMeshComponent* C, const FString& Path);

	int32 Bodies(const TArray<UStaticMesh*>& Shapes, int32 Most = 0);
	  bool Given(const UStaticMesh* M);

	bool Here(const UStaticMesh* M, bool bWait);

	void Whole();

	void First(UWorld* W);

	void Touch(const UStaticMesh* M);

	void Stored(class UMeshComponent* C);

	void Fetch(const UStaticMesh* M);

	void Lean(UWorld* W, const FVector& Eye, int64 Over, bool bNews);

	void World(const FString& Part);
	void Leave(const FString& To);
	void Rough(bool b);
}
