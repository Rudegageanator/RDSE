#pragma once
#include "CoreMinimal.h"
class APlayerController; class FDsPage;

namespace DsStatue
{
	  bool Mirror();
	  inline float Side() { return Mirror() ? -1.f : 1.f; }
	  inline float Seen(float X, float Wide) { return Mirror() ? Wide - X : X; }
	  void Tick(APlayerController* PC, float Dt);
	void Show(const UWorld* W, FDsPage* N); void Tell(const UWorld* W, const FString& Say); void Question(const UWorld* W, const FString& Say, TFunction<void(int32)> Then); void Window(const UWorld* W, const FString& Name, const TArray<TPair<FString, int32>>& Choices, TFunction<void(int32)> Then);
	  void Stay(float Seconds);
}
