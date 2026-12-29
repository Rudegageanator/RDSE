#pragma once
#include "CoreMinimal.h"
class UCanvas; class UTexture2D; class APlayerController;

namespace DsFogPage
{

	void Hook();

	void Draw(UCanvas* C, float K);

	void Arrive();   void Hold();

	void Rise(float Secs = 0.35f);   float Up();

	bool Shaders(class APlayerController* PC);

	bool BuildFirst(class UWorld* W);   bool Building();
	bool Narrow();

	void Step();
	  extern float Force;

	float Left();
}
