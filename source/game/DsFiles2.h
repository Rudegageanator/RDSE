#pragma once
#include "CoreMinimal.h"
class UAudioComponent; class USoundBase; class USceneComponent;

namespace DsSnd
{

	UAudioComponent* Play(const UObject* O, const FString& File, const FVector& At, float Vol = 1, float Far = 3000, USceneComponent* On = nullptr);

	UAudioComponent* Speak(const UObject* O, const FString& File, const FVector& At, USceneComponent* On);

	void Asset(const UObject* O, const FString& Path, const FVector& At, float Vol, float Far = 3000);
}
