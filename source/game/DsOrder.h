#pragma once

#include "CoreMinimal.h"

namespace DsOrder
{

	const TSet<int32>& Drops(const FString& Map);

	  int32 TeamOf(int32 NpcTeam);
	  bool Seeks(int32 A, int32 B);
	  bool Hurts(int32 A, int32 B);
}
