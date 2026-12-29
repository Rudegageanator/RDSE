#pragma once
#include "CoreMinimal.h"
class ADsPlayer; class UWorld;

namespace DsEcho
{
	extern int32 bUse; extern bool bWrites, bAccuse; void Warned(int32 N); FString Rules();
	void Tick(UWorld* W, ADsPlayer* P, float Dt, int32 Area, int32 People, bool bStands, bool bAlone); void Clear(); void Died(ADsPlayer* P, const FVector& Feet); bool Touch(ADsPlayer* P, bool bYes); FString Words(int32 Id); void Praised(int32 N); void Compose(ADsPlayer* P);
	FString State(); bool Is(const FString& What); bool Spot(const FString& What, FVector& At); void Test(ADsPlayer* P, const TArray<FString>& A);
}
