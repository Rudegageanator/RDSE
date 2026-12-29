#pragma once
#include "CoreMinimal.h"

class ADsFighter;
class USkeletalMeshComponent;

namespace DsRumble
{
	void Move(ADsFighter* F, int32 Key, double T0, double T1, double Len, bool bLoop);
	void Clip(USkeletalMeshComponent* Body, const FString& Chr, int32 Key, double T0, double T1);
	void Play(const AActor* From, const FString& Name, bool bMine);
	void Stop();
}
