#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DsData.h"
#include "DsEach.h"
#include "DsSmith.generated.h"

UCLASS()
class NEXUSUE_API ADsSmith : public AActor
{
	GENERATED_BODY()
public:
	ADsSmith();
	UPROPERTY(EditAnywhere) int32 NpcId = 7130;
	UPROPERTY(EditAnywhere) float Reach = 300.f;
	UPROPERTY(EditAnywhere) FString Greeting = TEXT("Ah, welcome back. What'll it be?");

	enum class EMenu { None, Greet, Buy, Upgrade, PickWeapon, PickPath, Confirm };
	EMenu Menu = EMenu::None;
	int32 Sel = 0;
	int32 PickedWep = -1;
	Ds::EUpgPath PickedPath = Ds::UpNormal;
	int32 PickedLevel = 0;
	float Fade = 0;
	bool bArmed = false;

	TArray<FDsSale> Stock;
	TArray<TPair<Ds::EUpgPath, int32>> Upgs;

	void DrawSmith(class UCanvas* Canvas, float W, float H, float Dt);
	void Tick(float Dt) override;
};
DS_EACH(ADsSmith);
