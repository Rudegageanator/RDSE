#pragma once
#include "CoreMinimal.h"
struct FDsPack; class ADsPlayer; class UWorld;

namespace DsTrade
{
	bool Open(); bool Back(); void Leave(); void Press(ADsPlayer* P); void Tick(UWorld* W, ADsPlayer* P, bool bServer);
	void Got(int32 From, FDsPack& K); void Told(const FString& Id, const FString& Result); FString State(); bool Is(const FString& What);
}
