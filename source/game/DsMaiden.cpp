#include "DsMaiden.h"
#include "DsBind.h"
#include "DsPlayer.h"
#include "DsMenu.h"
#include "DsWords.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"

static void Rect(UCanvas* C, float X, float Y, float W, float H, const FLinearColor& Col)
{
	FCanvasTileItem Tile(FVector2D(X, Y), FVector2D(W, H), Col); Tile.BlendMode = SE_BLEND_Translucent; C->DrawItem(Tile);
}

static void Txt(UCanvas* C, const FString& T, float X, float Y, float Size, const FLinearColor& Col, bool bCentre = false)
{
	if (UDsMenu* M = UDsMenu::Art.Get()) M->Plain(T, X, Y, Size, Col, bCentre);
}

static const FLinearColor Gold(0.95f, 0.9f, 0.7f);
static const FLinearColor Dim(0.6f, 0.58f, 0.5f);
static const FLinearColor Sel1(1.f, 0.92f, 0.55f);
static const FLinearColor BG(0.02f, 0.02f, 0.04f, 0.92f);
static const FLinearColor Frame(0.4f, 0.36f, 0.3f, 0.7f);

ADsMaiden::ADsMaiden() { PrimaryActorTick.bCanEverTick = true; }

static ADsPlayer* GetPlayer(const AActor* A)
{
	APlayerController* PC = A->GetWorld()->GetFirstPlayerController();
	return PC ? Cast<ADsPlayer>(PC->GetPawn()) : nullptr;
}

void ADsMaiden::Tick(float Dt)
{
	Super::Tick(Dt);
	ADsPlayer* P = GetPlayer(this); if (!P) return;
	const float Dist = FVector::Dist(P->GetActorLocation(), GetActorLocation());
	if (Dist < Reach && Menu == EMenu::None && !bArmed) bArmed = true;
	if (Dist > Reach + 100 && bArmed) { bArmed = false; Menu = EMenu::None; Fade = 0; if (P->bMenu) P->bMenu = false; }
}

void ADsMaiden::DrawMaiden(UCanvas* Canvas, float W, float H, float Dt)
{
	ADsPlayer* P = GetPlayer(this); if (!P) return;
	const float Dist = FVector::Dist(P->GetActorLocation(), GetActorLocation());
	const float S = W / 1920.f;
	APlayerController* PC = P->GetWorld()->GetFirstPlayerController(); if (!PC) return;
	auto Hit = [PC](const FKey& K) { return DsBind::Menu(PC, K); };
	const bool bYes = Hit(EKeys::E) || Hit(EKeys::Enter) || Hit(EKeys::Gamepad_FaceButton_Bottom);
	const bool bNo = Hit(EKeys::Escape) || Hit(EKeys::BackSpace) || Hit(EKeys::Gamepad_FaceButton_Right);
	const bool bUp = Hit(EKeys::W) || Hit(EKeys::Up) || Hit(EKeys::Gamepad_DPad_Up) || Hit(EKeys::Gamepad_LeftStick_Up);
	const bool bDn = Hit(EKeys::S) || Hit(EKeys::Down) || Hit(EKeys::Gamepad_DPad_Down) || Hit(EKeys::Gamepad_LeftStick_Down);

	if (Menu == EMenu::None)
	{
		if (Dist < Reach)
		{
			Txt(Canvas, DSWX(CB63BE35, s3cf), W / 2, H * 0.82f, 16 * S, Gold, true);
			Txt(Canvas, DsPad::Say(TEXT("[E] Talk")), W / 2, H * 0.86f, 13 * S, Dim, true);
			if (bYes) { Menu = EMenu::Greet; Sel = 0; Fade = 0; P->bMenu = true; }
		}
		return;
	}

	Fade = FMath::Min(1.f, Fade + Dt * 5);
	Rect(Canvas, 0, 0, W, H, FLinearColor(0, 0, 0, Fade * 0.6f));

	const float MX = W * 0.2f, MY = H * 0.15f, MW = W * 0.6f, MH = H * 0.7f;
	UDsMenu* Art = UDsMenu::Art.Get(); if (!Art) return; Art->Panel(MX, MY, MW, MH, Fade);

	if (Menu == EMenu::Greet)
	{
		Txt(Canvas, DSWX(DED9FDA4, c) TEXT("."), MX + 30 * S, MY + 20 * S, 15 * S, FLinearColor(0.75f, 0.7f, 0.9f));
		Txt(Canvas, DSWX(31123229, k), MX + 30 * S, MY + 45 * S, 15 * S, FLinearColor(0.75f, 0.7f, 0.9f));
		Txt(Canvas, DSW(BD1014A6), MX + 30 * S, MY + 70 * S, 15 * S, FLinearColor(0.75f, 0.7f, 0.9f));

		const TCHAR* Opts[] = { DSW(31FE5831), DSW(ADF90B37) };
		for (int32 i = 0; i < 2; ++i)
		{
			const float Row = MY + 120 * S + i * 32 * S;
			if (Sel == i) Art->Glow(MX + 20 * S, Row - 3, MW - 40 * S, 28 * S);
			Txt(Canvas, Opts[i], MX + 40 * S, Row, 15 * S, Sel == i ? Sel1 : Gold);
		}
		if (bUp && Sel > 0) --Sel; if (bDn && Sel < 1) ++Sel;
		if (bYes)
		{
			if (Sel == 0) { Menu = EMenu::Level; Sel = 0; }
			else { Menu = EMenu::None; P->bMenu = false; }
		}
		if (bNo) { Menu = EMenu::None; P->bMenu = false; }
	}
	else if (Menu == EMenu::Level)
	{
		const int32 Cost = Ds::LevelCost();
		Txt(Canvas, DSW(9A537C77), W / 2, MY + 15 * S, 20 * S, Gold, true);
		Txt(Canvas, FString::Printf(DSW(A3505D82) TEXT(": %d"), Ds::Save.Level()), MX + 30 * S, MY + 55 * S, 16 * S, Gold);
		Txt(Canvas, FString::Printf(DSW(CCD7CB88) TEXT(": %d"), Ds::Save.Souls), MX + 30 * S + 350 * S, MY + 55 * S, 16 * S, FLinearColor(0.9f, 0.85f, 0.7f));
		Txt(Canvas, FString::Printf(TEXT("Cost to next level: %d"), Cost), MX + 30 * S, MY + 85 * S, 14 * S, Ds::Save.Souls >= Cost ? FLinearColor(0.5f, 0.8f, 0.5f) : FLinearColor(0.8f, 0.4f, 0.35f));

		for (int32 i = 0; i < 8; ++i)
		{
			const float Row = MY + 125 * S + i * 34 * S;
			const bool bS = (Sel == i);
			if (bS) Art->Glow(MX + 20 * S, Row - 3, MW - 40 * S, 30 * S);
			Txt(Canvas, DsEight::Word[i], MX + 40 * S, Row, 15 * S, bS ? Sel1 : Gold);
			Txt(Canvas, FString::FromInt(Ds::Save.Stat[i]), MX + 250 * S, Row, 15 * S, bS ? FLinearColor::White : FLinearColor(0.85f, 0.85f, 0.85f));
			if (bS) Txt(Canvas, FString::Printf(TEXT("-> %d"), Ds::Save.Stat[i] + 1), MX + 310 * S, Row, 15 * S, FLinearColor(0.5f, 0.85f, 0.5f));
		}

		const float RX = MX + MW * 0.55f;
		Txt(Canvas, FString::Printf(DSW(5A36B0F8) TEXT(": %.0f"), Ds::MaxHp()), RX, MY + 125 * S, 13 * S, FLinearColor(0.9f, 0.4f, 0.35f));
		Txt(Canvas, FString::Printf(DSW(18431505) TEXT(": %.0f"), Ds::MaxMp()), RX, MY + 150 * S, 13 * S, FLinearColor(0.4f, 0.5f, 0.85f));
		Txt(Canvas, FString::Printf(DSW(A9D707E5) TEXT(": %.0f"), Ds::MaxStam()), RX, MY + 175 * S, 13 * S, FLinearColor(0.4f, 0.7f, 0.45f));
		Txt(Canvas, FString::Printf(TEXT("Equip Load: %.1f"), Ds::MaxBurden()), RX, MY + 200 * S, 13 * S, Dim);

		if (bUp && Sel > 0) --Sel; if (bDn && Sel < 7) ++Sel;

		if (bYes && Ds::Save.Souls >= Cost)
		{
			Ds::Save.Souls -= Cost;
			Ds::Save.Stat[Sel]++;
			P->HpMax = Ds::MaxHp(); P->StamMax = Ds::MaxStam(); P->Hp = P->HpMax; P->Stam = P->StamMax; P->Mp = Ds::MaxMp();
			Ds::Store();
			P->Say(FString::Printf(DSW(A3505D82) TEXT(" increased to %d"), Ds::Save.Level()));
		}
		else if (bYes && Ds::Save.Souls < Cost)
		{
			P->Say(DSW(28AA7473) TEXT("."));
		}

		Txt(Canvas, DsPad::Say(TEXT("[E] Level Up    [W/S] Select    [Esc] Back")), W / 2, MY + MH - 30 * S, 12 * S, Dim, true);
		if (bNo) { Menu = EMenu::Greet; Sel = 0; }
	}
}
