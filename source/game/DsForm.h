#pragma once
#include "CoreMinimal.h"
class UMaterialInterface; class UMaterialInstanceDynamic; class UMeshComponent;

namespace DsForm
{

	enum class EWho : uint8 { Player, People, Creature };

	UMaterialInterface* Rim(EWho Who, int32 Form);
	  bool Known(EWho Who, int32 Form);
	  bool Dark(const UMeshComponent* C);
	  void Shine(float F); float Shining(); UMaterialInstanceDynamic* Ghost(int32 Form, FLinearColor& Col);
}
