#pragma once
#include "CoreMinimal.h"

namespace DsTongues
{
	struct FSet { const char* Code; const char* const* T; };
	extern const int32 Num;
	extern const char* const English[];
	extern const FSet Sets[];
	extern const int32 SetNum;
}
