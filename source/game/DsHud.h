#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "DsMenu.h"
#include "DsHud.generated.h"
class ADsArchstone; class ADsPlayer; class ADsEnemy; class UTexture2D; class UFont;

UCLASS()
class NEXUSUE_API ADsHud : public AHUD
{
	GENERATED_BODY()
public:
	virtual void DrawHUD() override;
private:

	enum class EStep : uint8 { Walk, Menu, Leave };
	EStep Step = EStep::Walk; float Fade = 0, Since = 0; bool bArmed = false; int32 Hum = 0;
	UPROPERTY() TObjectPtr<ADsArchstone> At;
	void DrawTravel(float Dt, float W, float H, float M, float N, float L, float T);

	void DrawGameHud(ADsPlayer* P, float Dt, float W, float H, float S);
	void DrawBossBar(ADsEnemy* Boss, float Dt, float W, float H, float S, int32 Slot);
	void DrawDeath(ADsPlayer* P, float Dt, float W, float H);
	void DrawFinds(ADsPlayer* P, float Dt, float W, float H, float S);
	void DrawBossVanquished(float Dt, float W, float H);
public:
	  void Vanquished();
private:
	void Pic(UTexture2D* Tex, float X, float Y, float PW, float PH, float A = 1);
	void PicUV(UTexture2D* Tex, float X, float Y, float PW, float PH, float U0, float V0, float U1, float V1, float A = 1);
	void Text(const FString& T, float X, float Y, float Size, const FLinearColor& C, bool bCentre = false);
	void Shots(ADsPlayer* P, float Dt); float ShotAt = 0; int32 ShotNo = -1;
	float DeathFade = 0; bool bFresh = true;
	float VanquishTimer = 0;

	UPROPERTY() TObjectPtr<UDsMenu> PauseMenu;
};
