#pragma once

#include "CoreMinimal.h"
class UMaterialInterface;

namespace DsCleanJit
{

	UMaterialInterface* For(UMaterialInterface* Base, const FString& List);

	void Tell();

	void Codes(const FString& File);
}
