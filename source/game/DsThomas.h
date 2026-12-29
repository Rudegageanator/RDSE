#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DsData.h"
#include "DsEach.h"
#include "DsThomas.generated.h"

UCLASS()
class NEXUSUE_API ADsThomas : public AActor
{
	GENERATED_BODY()
public:
	ADsThomas();
	UPROPERTY(EditAnywhere) float Reach = 300.f;

	enum class EMenu { None, Greet, Deposit, Withdraw };
	EMenu Menu = EMenu::None;
	int32 Sel = 0, SubSel = 0, Scroll = 0;
	int32 Filter = 0;
	float Fade = 0;
	bool bArmed = false;

	TArray<TPair<int32, int32>> List;
	void BuildList(bool bBox);

	void DrawThomas(class UCanvas* Canvas, float W, float H, float Dt);
	void Tick(float Dt) override;
};
DS_EACH(ADsThomas);
