#pragma once
#include "CoreMinimal.h"

namespace DsWatch
{
	void Clear(); void Forget(int32 Nr); void Saw(int32 Nr, double At, float Hp, float Most, uint8 F, int32 Key, const FVector& Pos); void Jumped(int32 Nr); void Forced(int32 Nr, float To); void Touched(int32 Nr, double At, float Est); void Tick(UWorld* W); FString State();
}
