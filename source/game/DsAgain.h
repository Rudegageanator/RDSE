#pragma once
#include "CoreMinimal.h"
class AActor; class UWorld;

namespace DsAgain
{

	void Remember(UWorld* W);

	void Keep(const AActor* A);

	void Open(const UObject* In, FName Map);
	void Rested(const UObject* In);

	bool Going();

	float Age(const UWorld* W);

	bool First(const UWorld* W);

	int32 Visit();

	void Laid(UWorld* W, const FString& Told);
}
