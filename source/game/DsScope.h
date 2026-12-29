#pragma once
#include "CoreMinimal.h"
struct FMinimalViewInfo; class ADsPlayer; class UCanvas;

namespace DsScope
{
	  void Hold(bool bOn);
	bool Up();
	  bool View(ADsPlayer* P, FMinimalViewInfo& V, float Dt);
	  void Draw(ADsPlayer* P, UCanvas* C);
}
