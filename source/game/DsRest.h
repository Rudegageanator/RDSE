#pragma once
#include "CoreMinimal.h"
class UWorld;

namespace DsRest
{

	extern bool bOn;
	void Still(class UPrimitiveComponent* C, bool bStill);

	void Step(UWorld* W);
}
