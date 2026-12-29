#include "DsThomas.h"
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

ADsThomas::ADsThomas() { PrimaryActorTick.bCanEverTick = true; }

static ADsPlayer* GetPlayer(const AActor* A)
{
	APlayerController* PC = A->GetWorld()->GetFirstPlayerController();
	return PC ? Cast<ADsPlayer>(PC->GetPawn()) : nullptr;
}

void ADsThomas::Tick(float Dt)
{
	Super::Tick(Dt);
	ADsPlayer* P = GetPlayer(this); if (!P) return;
	const float Dist = FVector::Dist(P->GetActorLocation(), GetActorLocation());
	if (Dist < Reach && Menu == EMenu::None && !bArmed) bArmed = true;
	if (Dist > Reach + 100 && bArmed) { bArmed = false; Menu = EMenu::None; Fade = 0; if (P->bMenu) P->bMenu = false; }
}

void ADsThomas::BuildList(bool bBox)
{
	List.Reset();
	FDsSave& S = Ds::Save;
	if (bBox)
	{
		if (Filter == 0) for (int32 W : S.BoxWeps) List.Add({ DsWeapon, W });
		else if (Filter == 1) for (int32 A : S.BoxArms) List.Add({ DsArmour, A });
		else if (Filter == 2) for (const auto& P : S.BoxGoods) List.Add({ DsGoods, P.Key });
		else if (Filter == 3) for (int32 R : S.BoxRings) List.Add({ DsRing, R });
	}
	else
	{
		if (Filter == 0) for (int32 W : S.Weps) List.Add({ DsWeapon, W });
		else if (Filter == 1) for (int32 A : S.Arms) List.Add({ DsArmour, A });
		else if (Filter == 2) for (const auto& P : S.Goods) List.Add({ DsGoods, P.Key });
		else if (Filter == 3) for (int32 R : S.Rings) List.Add({ DsRing, R });
	}
}

void ADsThomas::DrawThomas(UCanvas* Canvas, float W, float H, float Dt)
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
	const bool bLeft = Hit(EKeys::Q) || Hit(EKeys::Gamepad_FaceButton_Left) || Hit(EKeys::Gamepad_LeftShoulder);
	const bool bRight = Hit(EKeys::Tab) || Hit(EKeys::Gamepad_RightShoulder);

	if (Menu == EMenu::None)
	{
		if (Dist < Reach)
		{
			Txt(Canvas, DSW(3EBA7307), W / 2, H * 0.80f, 16 * S, Gold, true);
			Txt(Canvas, DSW(4EDEEB86), W / 2, H * 0.84f, 12 * S, FLinearColor(0.75f, 0.72f, 0.65f), true);
			Txt(Canvas, DsPad::Say(TEXT("[E] Talk")), W / 2, H * 0.88f, 13 * S, Dim, true);
			if (bYes) { Menu = EMenu::Greet; Sel = 0; Fade = 0; P->bMenu = true; }
		}
		return;
	}

	Fade = FMath::Min(1.f, Fade + Dt * 5);
	Rect(Canvas, 0, 0, W, H, FLinearColor(0, 0, 0, Fade * 0.6f));

	const float MX = W * 0.15f, MY = H * 0.12f, MW = W * 0.7f, MH = H * 0.76f;
	UDsMenu* Art = UDsMenu::Art.Get(); if (!Art) return; Art->Panel(MX, MY, MW, MH, Fade);

	if (Menu == EMenu::Greet)
	{
		Txt(Canvas, TEXT("Oh, you've come back! Is there something I can help you with?"), MX + 30 * S, MY + 25 * S, 14 * S, FLinearColor(0.75f, 0.72f, 0.65f));
		const TCHAR* Opts[] = { TEXT("Store items"), TEXT("Retrieve items"), DSW(ADF90B37) };
		for (int32 i = 0; i < 3; ++i)
		{
			const float Row = MY + 75 * S + i * 32 * S;
			if (Sel == i) Art->Glow(MX + 20 * S, Row - 3, MW - 40 * S, 28 * S);
			Txt(Canvas, Opts[i], MX + 40 * S, Row, 15 * S, Sel == i ? Sel1 : Gold);
		}
		if (bUp && Sel > 0) --Sel; if (bDn && Sel < 2) ++Sel;
		if (bYes)
		{
			if (Sel == 0) { Menu = EMenu::Deposit; Sel = 0; Filter = 0; BuildList(false); }
			else if (Sel == 1) { Menu = EMenu::Withdraw; Sel = 0; Filter = 0; BuildList(true); }
			else { Menu = EMenu::None; P->bMenu = false; }
		}
		if (bNo) { Menu = EMenu::None; P->bMenu = false; }
	}
	else if (Menu == EMenu::Deposit)
	{
		Txt(Canvas, TEXT("STORE ITEMS"), W / 2, MY + 15 * S, 20 * S, Gold, true);

		static const TCHAR* Filters[] = { DSW(2FC94E8D), DSW(2BC709AA), TEXT("Goods"), DSW(95CC2DB6) };
		const float FW = MW / 4;
		for (int32 i = 0; i < 4; ++i)
		{
			const bool bS = (Filter == i);
			Rect(Canvas, MX + FW * i, MY + 45 * S, FW - 4 * S, 24 * S, bS ? FLinearColor(0.12f, 0.11f, 0.1f, 0.8f) : FLinearColor(0.05f, 0.05f, 0.07f, 0.6f));
			Txt(Canvas, Filters[i], MX + FW * i + FW / 2 - 30 * S, MY + 48 * S, 12 * S, bS ? Sel1 : Dim);
		}
		if (bLeft) { Filter = (Filter + 3) % 4; Sel = 0; BuildList(false); }
		if (bRight) { Filter = (Filter + 1) % 4; Sel = 0; BuildList(false); }

		if (List.Num() == 0) { Txt(Canvas, TEXT("Nothing to store"), W / 2, MY + 100 * S, 14 * S, Dim, true); }
		else
		{
			const int32 Vis = FMath::Min(List.Num(), 16);
			const int32 Start = FMath::Clamp(Sel - 7, 0, FMath::Max(0, List.Num() - Vis));
			for (int32 i = 0; i < Vis && Start + i < List.Num(); ++i)
			{
				const int32 Idx = Start + i; const bool bS2 = (Sel == Idx);
				const float Row = MY + 78 * S + i * 26 * S;
				if (bS2) Art->Glow(MX + 10 * S, Row - 2, MW - 20 * S, 24 * S);
				FString Name = Ds::NameOf(List[Idx].Key, List[Idx].Value);
				if (List[Idx].Key == DsGoods) { const int32* N = Ds::Save.Goods.Find(List[Idx].Value); if (N && *N > 1) Name += FString::Printf(TEXT(" x%d"), *N); }
				Txt(Canvas, Name, MX + 30 * S, Row, 13 * S, bS2 ? Sel1 : Gold);
			}
			if (bUp && Sel > 0) --Sel; if (bDn && Sel + 1 < List.Num()) ++Sel;

			if (bYes && List.IsValidIndex(Sel))
			{
				const auto& Item = List[Sel]; FDsSave& Sv = Ds::Save;
				if (Item.Key == DsWeapon) { Sv.Weps.RemoveSingle(Item.Value); Sv.BoxWeps.Add(Item.Value); }
				else if (Item.Key == DsArmour) { Sv.Arms.Remove(Item.Value); Sv.BoxArms.Add(Item.Value); }
				else if (Item.Key == DsRing) { Sv.Rings.Remove(Item.Value); Sv.BoxRings.Add(Item.Value); }
				else if (Item.Key == DsGoods)
				{
					int32& Inv = Sv.Goods.FindOrAdd(Item.Value); int32& Box = Sv.BoxGoods.FindOrAdd(Item.Value);
					Box += 1; Inv -= 1; if (Inv <= 0) Sv.Goods.Remove(Item.Value);
				}
				Ds::Store(); P->Say(FString::Printf(TEXT("Stored %s"), *Ds::NameOf(Item.Key, Item.Value)));
				BuildList(false); Sel = FMath::Min(Sel, FMath::Max(0, List.Num() - 1));
			}
		}
		Txt(Canvas, DsPad::Say(TEXT("[E] Store    [Q/Tab|L1/R1] Filter    [Esc] Back")), W / 2, MY + MH - 25 * S, 12 * S, Dim, true);
		if (bNo) { Menu = EMenu::Greet; Sel = 0; }
	}
	else if (Menu == EMenu::Withdraw)
	{
		Txt(Canvas, TEXT("RETRIEVE ITEMS"), W / 2, MY + 15 * S, 20 * S, Gold, true);

		static const TCHAR* Filters[] = { DSW(2FC94E8D), DSW(2BC709AA), TEXT("Goods"), DSW(95CC2DB6) };
		const float FW = MW / 4;
		for (int32 i = 0; i < 4; ++i)
		{
			const bool bS = (Filter == i);
			Rect(Canvas, MX + FW * i, MY + 45 * S, FW - 4 * S, 24 * S, bS ? FLinearColor(0.12f, 0.11f, 0.1f, 0.8f) : FLinearColor(0.05f, 0.05f, 0.07f, 0.6f));
			Txt(Canvas, Filters[i], MX + FW * i + FW / 2 - 30 * S, MY + 48 * S, 12 * S, bS ? Sel1 : Dim);
		}
		if (bLeft) { Filter = (Filter + 3) % 4; Sel = 0; BuildList(true); }
		if (bRight) { Filter = (Filter + 1) % 4; Sel = 0; BuildList(true); }

		if (List.Num() == 0) { Txt(Canvas, TEXT("Nothing stored"), W / 2, MY + 100 * S, 14 * S, Dim, true); }
		else
		{
			const int32 Vis = FMath::Min(List.Num(), 16);
			const int32 Start = FMath::Clamp(Sel - 7, 0, FMath::Max(0, List.Num() - Vis));
			for (int32 i = 0; i < Vis && Start + i < List.Num(); ++i)
			{
				const int32 Idx = Start + i; const bool bS2 = (Sel == Idx);
				const float Row = MY + 78 * S + i * 26 * S;
				if (bS2) Art->Glow(MX + 10 * S, Row - 2, MW - 20 * S, 24 * S);
				FString Name = Ds::NameOf(List[Idx].Key, List[Idx].Value);
				if (List[Idx].Key == DsGoods) { const int32* N = Ds::Save.BoxGoods.Find(List[Idx].Value); if (N && *N > 1) Name += FString::Printf(TEXT(" x%d"), *N); }
				Txt(Canvas, Name, MX + 30 * S, Row, 13 * S, bS2 ? Sel1 : Gold);
			}
			if (bUp && Sel > 0) --Sel; if (bDn && Sel + 1 < List.Num()) ++Sel;

			if (bYes && List.IsValidIndex(Sel))
			{
				const auto& Item = List[Sel]; FDsSave& Sv = Ds::Save;
				if (Item.Key == DsWeapon) { Sv.BoxWeps.RemoveSingle(Item.Value); Sv.Weps.Add(Item.Value); }
				else if (Item.Key == DsArmour) { Sv.BoxArms.Remove(Item.Value); Sv.Arms.Add(Item.Value); }
				else if (Item.Key == DsRing) { Sv.BoxRings.Remove(Item.Value); Sv.Rings.Add(Item.Value); }
				else if (Item.Key == DsGoods)
				{
					int32& Box = Sv.BoxGoods.FindOrAdd(Item.Value); int32& Inv = Sv.Goods.FindOrAdd(Item.Value);
					Inv += 1; Box -= 1; if (Box <= 0) Sv.BoxGoods.Remove(Item.Value);
				}
				Ds::Store(); P->Say(FString::Printf(TEXT("Retrieved %s"), *Ds::NameOf(Item.Key, Item.Value)));
				BuildList(true); Sel = FMath::Min(Sel, FMath::Max(0, List.Num() - 1));
			}
		}
		Txt(Canvas, DsPad::Say(TEXT("[E] Retrieve    [Q/Tab|L1/R1] Filter    [Esc] Back")), W / 2, MY + MH - 25 * S, 12 * S, Dim, true);
		if (bNo) { Menu = EMenu::Greet; Sel = 0; }
	}
}
