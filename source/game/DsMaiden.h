#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DsData.h"
#include "DsEach.h"
#include "DsMaiden.generated.h"

UCLASS()
class NEXUSUE_API ADsMaiden : public AActor
{
	GENERATED_BODY()
public:
	ADsMaiden();
	UPROPERTY(EditAnywhere) int32 NpcId = 7150;
	UPROPERTY(EditAnywhere) float Reach = 300.f;

	enum class EMenu { None, Greet, Level, Confirm };
	EMenu Menu = EMenu::None;
	int32 Sel = 0;
	float Fade = 0;
	bool bArmed = false;

	void DrawMaiden(class UCanvas* Canvas, float W, float H, float Dt);
	void Tick(float Dt) override;
};
DS_EACH(ADsMaiden);
