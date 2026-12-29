#pragma once
#include "CoreMinimal.h"

namespace DsTables
{

	const TArray<TArray<FString>>& Rows(const TCHAR* File);
	inline float F(const TArray<FString>& R, int32 I) { return R.IsValidIndex(I) ? FCString::Atof(*R[I]) : 0.f; }
	inline FVector V(const TArray<FString>& R, int32 I) { return FVector(F(R, I), F(R, I + 1), F(R, I + 2)); }
}
