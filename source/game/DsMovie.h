#pragma once
#include "CoreMinimal.h"
class UCanvas; class UDsMenu; class APlayerController;

namespace DsMovie
{
	  bool Play(UWorld* W, int32 Number);
	bool Running(const UWorld* W);
	  bool Draw(UDsMenu* M, UCanvas* C, APlayerController* PC);
}
