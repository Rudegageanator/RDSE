#pragma once
#include "CoreMinimal.h"
class ADsFighter;
namespace DsBlood
{
	void Splash(ADsFighter* F);
	void Tick(ADsFighter* F, float Dt, bool bLeave);
	void Scorch(ADsFighter* F);
	void Force(ADsFighter* F, float V);
}
