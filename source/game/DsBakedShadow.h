#pragma once

#include "CoreMinimal.h"
class ULocalLightComponent;
namespace DsBakedShadow
{

	bool Apply(UObject* Outer, ULocalLightComponent* C, const FString& Name, const FVector& P, const FVector& Right, const FVector& Up);
}
