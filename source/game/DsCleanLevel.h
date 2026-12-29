#pragma once
#include "CoreMinimal.h"

namespace DsCleanLevel
{

	void Cut(const UWorld* W, TMap<FString, TArray<FString>>& Rows);

	bool Of(const AActor* A);
}
