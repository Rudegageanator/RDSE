#include "DsSmith.h"
#include "DsBind.h"
#include "DsPlayer.h"
#include "DsMenu.h"
#include "DsWords.h"
#include "Engine/Canvas.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"

static void Rect(UCanvas* C, float X, float Y, float W, float H, const FLinearColor& Col)
{
	FCanvasTileItem Tile(FVector2D(X, Y), FVector2D(W, H), Col);
	Tile.BlendMode = SE_BLEND_Translucent;
	C->DrawItem(Tile);
}

ADsSmith::ADsSmith() { PrimaryActorTick.bCanEverTick = true; }

static ADsPlayer* GetPlayer(const AActor* A)
{
	APlayerController* PC = A->GetWorld()->GetFirstPlayerController(); return PC ? Cast<ADsPlayer>(PC->GetPawn()) : nullptr;
}

void ADsSmith::Tick(float Dt)
{
	Super::Tick(Dt);
	ADsPlayer* P = GetPlayer(this); if (!P) return;
	const double D = FVector::Dist(GetActorLocation(), P->GetActorLocation());
	if (D > Reach + 100) { bArmed = true; if (Menu != EMenu::None) { Menu = EMenu::None; P->bMenu = false; } }
	if (!bArmed && Menu == EMenu::None) return;
	if (D > Reach) { Fade = FMath::Max(0.f, Fade - Dt * 4); return; }
	Fade = FMath::Min(1.f, Fade + Dt * 4);
}

void ADsSmith::DrawSmith(UCanvas* Canvas, float W, float H, float Dt)
{
	ADsPlayer* P = GetPlayer(this); if (!P) return;
	APlayerController* PC = P->GetWorld()->GetFirstPlayerController(); if (!PC) return;
	auto Hit = [PC](std::initializer_list<FKey> Keys) { for (const FKey& K : Keys) if (DsBind::Menu(PC, K)) return true; return false; };
	const bool bYes = Hit({ EKeys::E, EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom });
	const bool bNo = Hit({ EKeys::Escape, EKeys::BackSpace, EKeys::Gamepad_FaceButton_Right });
	const bool bUp = Hit({ EKeys::W, EKeys::Up, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up });
	const bool bDn = Hit({ EKeys::S, EKeys::Down, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down });

	const double D = FVector::Dist(GetActorLocation(), P->GetActorLocation());
	if (D > Reach || Fade < 0.01f) return;

	auto Text = [&](const FString& T, float X, float Y, float Size, const FLinearColor& C, bool bCentre = false)
	{
		if (UDsMenu* Mn = UDsMenu::Art.Get()) Mn->Plain(T, X, Y, Size, C, bCentre);
	};

	const FLinearColor Gold(0.95f, 0.9f, 0.7f, Fade), Dim(0.6f, 0.6f, 0.5f, Fade * 0.7f), Sel1(1, 0.9f, 0.5f, Fade);

	if (Menu == EMenu::None)
	{
		const float BW = W * 0.3f, BH = 36, BX = (W - BW) / 2, BY = H * 0.78f;
		Rect(Canvas, BX, BY, BW, BH, FLinearColor(0.03f, 0.03f, 0.05f, Fade * 0.75f));
		Text(TEXT("Talk to ") DSWX(B0B754E6, w2), W / 2, BY + 7, 18, Gold, true);
		Text(DsPad::Say(TEXT("[E]")), W / 2, BY + BH + 4, 14, Dim, true);
		if (bYes) { Menu = EMenu::Greet; Sel = 0; P->bMenu = true; }
		return;
	}

	const float MX = W * 0.25f, MY = H * 0.15f, MW = W * 0.5f, MH = H * 0.7f;
	if (UDsMenu* Mn = UDsMenu::Art.Get()) Mn->Panel(MX, MY, MW, MH, Fade);

	if (bNo && Menu != EMenu::Greet) { Menu = EMenu::Greet; Sel = 0; return; }
	if (bNo && Menu == EMenu::Greet) { Menu = EMenu::None; P->bMenu = false; return; }

	if (Menu == EMenu::Greet)
	{
		Text(Greeting, W / 2, MY + 30, 18, Gold, true);
		const TCHAR* Opts[] = { DSW(DE406DED), DSW(31FC199A), DSW(ADF90B37) };
		for (int32 i = 0; i < 3; ++i)
		{
			const bool bS = (Sel == i);
			Text(Opts[i], W / 2, MY + 90 + i * 36, 16, bS ? Sel1 : Gold, true);
			if (bS) Text(TEXT(">"), W / 2 - 90, MY + 90 + i * 36, 16, Sel1);
		}
		if (bUp) Sel = (Sel + 2) % 3; if (bDn) Sel = (Sel + 1) % 3;
		if (bYes)
		{
			if (Sel == 0) { Menu = EMenu::Buy; Sel = 0; Stock.Reset(); for (const FDsSale& S : Ds::Shop) if (S.Type == 0 || S.Type == 4) Stock.Add(S); }
			else if (Sel == 1) { Menu = EMenu::PickWeapon; Sel = 0; }
			else { Menu = EMenu::None; P->bMenu = false; }
		}
		return;
	}

	if (Menu == EMenu::Buy)
	{
		Text(DSWX(B0B754E6, w2) TEXT("'s Goods"), W / 2, MY + 20, 20, Gold, true);
		const int32 Vis = FMath::Min(Stock.Num(), 12);
		const int32 Start = FMath::Max(0, Sel - 11);
		for (int32 i = 0; i < Vis && Start + i < Stock.Num(); ++i)
		{
			const FDsSale& S = Stock[Start + i]; const bool bS = (Start + i == Sel);
			FString Name = Ds::NameOf(S.Type == 0 ? DsWeapon : DsGoods, S.Id);
			if (Name.IsEmpty()) Name = FString::Printf(TEXT("Item %d"), S.Id);
			const FString Line = FString::Printf(TEXT("%s — %d souls"), *Name, S.Price);
			Text(Line, MX + 40, MY + 70 + i * 30, 15, bS ? Sel1 : Gold);
			if (bS) Text(TEXT(">"), MX + 20, MY + 70 + i * 30, 15, Sel1);
		}
		Text(FString::Printf(DSW(CCD7CB88) TEXT(": %d"), Ds::Save.Souls), MX + 40, MY + MH - 50, 14, Dim);
		if (bUp && Sel > 0) --Sel; if (bDn && Sel + 1 < Stock.Num()) ++Sel;
		if (bYes && Stock.IsValidIndex(Sel))
		{
			const FDsSale& S = Stock[Sel];
			if (Ds::Save.Souls >= S.Price)
			{
				Ds::Save.Souls -= S.Price;
				Ds::Give(S.Type == 0 ? DsWeapon : (S.Type == 1 ? DsArmour : DsGoods), S.Id, 1);
				P->Note = FString::Printf(TEXT("Purchased %s"), *Ds::NameOf(S.Type == 0 ? DsWeapon : DsGoods, S.Id));
				P->NoteFor = 2.5f;
				Ds::Store();
			}
			else { P->Note = TEXT("Not enough souls"); P->NoteFor = 2; }
		}
		return;
	}

	if (Menu == EMenu::PickWeapon)
	{
		Text(TEXT("Choose weapon to upgrade"), W / 2, MY + 20, 20, Gold, true);
		const TArray<int32>& MyWeps = Ds::Save.Weps;
		if (MyWeps.Num() == 0) { Text(TEXT("No weapons in inventory"), W / 2, MY + 90, 16, Dim, true); return; }
		const int32 Vis = FMath::Min(MyWeps.Num(), 12);
		const int32 Start = FMath::Max(0, Sel - 11);
		for (int32 i = 0; i < Vis && Start + i < MyWeps.Num(); ++i)
		{
			const bool bS = (Start + i == Sel);
			const FDsWep* W2 = Ds::Wep.Find(MyWeps[Start + i]);
			FString Name = W2 ? W2->Name : FString::Printf(TEXT("Weapon %d"), MyWeps[Start + i]);
			Text(Name, MX + 40, MY + 70 + i * 30, 15, bS ? Sel1 : Gold);
			if (bS) Text(TEXT(">"), MX + 20, MY + 70 + i * 30, 15, Sel1);
		}
		if (bUp && Sel > 0) --Sel; if (bDn && Sel + 1 < MyWeps.Num()) ++Sel;
		if (bYes && MyWeps.IsValidIndex(Sel))
		{
			PickedWep = MyWeps[Sel];
			Upgs = Ds::AvailableUpgrades(PickedWep);
			if (Upgs.Num() == 0) { P->Note = TEXT("No upgrades available"); P->NoteFor = 2; }
			else { Menu = EMenu::PickPath; Sel = 0; }
		}
		return;
	}

	if (Menu == EMenu::PickPath)
	{
		const FDsWep* CW = Ds::Wep.Find(PickedWep);
		Text(FString::Printf(TEXT("Upgrade %s"), CW ? *CW->Name : TEXT("?")), W / 2, MY + 20, 20, Gold, true);
		for (int32 i = 0; i < Upgs.Num(); ++i)
		{
			const bool bS = (i == Sel);
			const int32 ResultId = Ds::UpgradeResult(PickedWep, Upgs[i].Key, Upgs[i].Value);
			const FDsWep* RW = Ds::Wep.Find(ResultId);
			const Ds::FUpgCost Cost = Ds::UpgradeCost(PickedWep, Upgs[i].Key, Upgs[i].Value);
			const FString StoneName = Ds::NameOf(DsGoods, Cost.Stone);
			const FString Line = FString::Printf(TEXT("%s +%d → %s (%d souls, %d %s)"), *Ds::PathName(Upgs[i].Key), Upgs[i].Value, RW ? *RW->Name : TEXT("?"), Cost.Souls, Cost.StoneNum, *StoneName);
			Text(Line, MX + 40, MY + 70 + i * 36, 14, bS ? Sel1 : Gold);
			if (bS) Text(TEXT(">"), MX + 20, MY + 70 + i * 36, 14, Sel1);

			if (bS && RW && CW)
			{
				const float DPhys = RW->Phys - CW->Phys, DMag = RW->Mag - CW->Mag, DFire = RW->Fire - CW->Fire;
				FString Comp;
				if (DPhys != 0) Comp += FString::Printf(TEXT("Phys %+.0f  "), DPhys);
				if (DMag != 0) Comp += FString::Printf(TEXT("Magic %+.0f  "), DMag);
				if (DFire != 0) Comp += FString::Printf(TEXT("Fire %+.0f"), DFire);
				if (!Comp.IsEmpty()) Text(Comp, MX + 60, MY + 70 + i * 36 + 18, 12, FLinearColor(0.6f, 0.85f, 0.6f, Fade));
			}
		}
		Text(FString::Printf(DSW(CCD7CB88) TEXT(": %d"), Ds::Save.Souls), MX + 40, MY + MH - 50, 14, Dim);
		if (bUp && Sel > 0) --Sel; if (bDn && Sel + 1 < Upgs.Num()) ++Sel;
		if (bYes && Upgs.IsValidIndex(Sel))
		{
			PickedPath = Upgs[Sel].Key; PickedLevel = Upgs[Sel].Value;
			Menu = EMenu::Confirm;
		}
		return;
	}

	if (Menu == EMenu::Confirm)
	{
		const int32 ResultId = Ds::UpgradeResult(PickedWep, PickedPath, PickedLevel);
		const FDsWep* RW = Ds::Wep.Find(ResultId);
		Text(FString::Printf(TEXT("Upgrade to %s?"), RW ? *RW->Name : TEXT("?")), W / 2, MY + H * 0.2f, 22, Gold, true);
		Text(DsPad::Say(TEXT("[E] Confirm    [Esc] Cancel")), W / 2, MY + H * 0.3f, 16, Dim, true);
		if (bYes)
		{
			if (Ds::DoUpgrade(PickedWep, PickedPath, PickedLevel))
			{
				P->Note = FString::Printf(TEXT("Weapon upgraded to %s!"), RW ? *RW->Name : TEXT("?"));
				P->NoteFor = 3; Menu = EMenu::Greet; Sel = 0;
			}
			else { P->Note = TEXT("Not enough materials!"); P->NoteFor = 2; Menu = EMenu::PickPath; Sel = 0; }
		}
		return;
	}
}
