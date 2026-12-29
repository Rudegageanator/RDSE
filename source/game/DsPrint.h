#pragma once
#include "CoreMinimal.h"

class ADsFighter; struct FHitResult;

namespace DsPrint
{
	bool Step(ADsFighter* F, FName Bone, const FHitResult& H, const FString& Ground);
	void Tick(UWorld* W);
	void Clear();
}
