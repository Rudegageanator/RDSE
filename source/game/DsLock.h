#pragma once
#include "CoreMinimal.h"
class ADsPlayer;

namespace DsLock
{
	  void Step(ADsPlayer* P, float StickX, float StickY, float MouseX, float Dt);
	  bool Button(ADsPlayer* P);
	  void Walks(bool b, double Now);

 void Own(const ADsPlayer* P, double Gap, double Part, double& Height, double& Dist, double& Up, double& Shift);
	  uint32 Target(const ADsPlayer* P, FVector& At, FVector& Base, bool& bBoss);
}
