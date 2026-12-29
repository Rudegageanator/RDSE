#include "DsPages.h"
#include "DsPlayer.h"

class FDsPageLevel : public FDsPage
{
	int32 Want[8] = {}, At = 0; TArray<float> Was, Will; bool bStale = true;

	static int32 Step(int32 Level) { const double N = Level + 81; return (int32)FMath::FloorToDouble((FMath::Max(0.0, (N - 92) * 0.02) + 0.1) * N * N + 1.5); }
	int32 More() const { int32 N = 0; for (int32 I = 0; I < 8; ++I) N += Want[I] - Ds::Save.Stat[I]; return N; }
	int32 Pay() const { int32 S = 0; const int32 L = Ds::Save.Level(); for (int32 I = 0; I < More(); ++I) S += Step(L + I); return S; }
	bool Can() const { return Pay() + Step(Ds::Save.Level() + More()) <= Ds::Save.Souls; }

	void Read(TArray<float>& O) const
	{
		const FDsSave& V = Ds::Save; auto Hit = [](int32 Id) { return (float)Ds::Hits(Id); };   FVector Mod(0), Rs = Ds::BaseResist(); const FVector D = P->Defence();
		for (int32 Id : V.Arm) if (const FDsArm* X = Ds::Arm.Find(Id)) { Mod += FVector(X->Blow, X->Slash, X->Thrust) * X->Phys / 100; Rs += FVector(X->Bleed, X->Poison, X->Plague); } auto Whole = [](double X) { return (float)FMath::FloorToDouble(X + 0.0001); };
		O = { Ds::MaxHp(), Ds::MaxMp(), Ds::MaxStam(), Ds::MaxBurden(), Ds::MaxItemBurden(), (float)Ds::Discovery(), Hit(V.R[0]), Hit(V.R[1]), Hit(V.L[0]), Hit(V.L[1]), 100.f * V.Stat[DsMag], 100.f * V.Stat[DsFai],
			Whole(D.X), Whole(D.X + Mod.X), Whole(D.X + Mod.Y), Whole(D.X + Mod.Z), Whole(D.Y), Whole(D.Z), Whole(Rs.X), Whole(Rs.Y), Whole(Rs.Z), (float)DsPage::Room(false), (float)DsPage::Room(true) };
	}
	void Try()
	{
		if (!bStale) return; bStale = false; Read(Was); int32 Old[8]; for (int32 I = 0; I < 8; ++I) { Old[I] = Ds::Save.Stat[I]; Ds::Save.Stat[I] = Want[I]; } Read(Will); for (int32 I = 0; I < 8; ++I) Ds::Save.Stat[I] = Old[I];
	}

	static FString Say(float V, bool bTenth) { return V < 0 ? FString(TEXT("-")) : bTenth ? FString::Printf(TEXT("%.1f"), V) : Num(V); }

	void Two(const TCHAR* Icon, const TCHAR* Label, const FString& A, const FString& B, float L, float R, float Cy, int32 Way, float In = 0)
	{
		if (Way) Add(TEXT("LevelUp_AffectedRow_Highlight"), (L + R) / 2 - 660, Cy - 56, 1240, 112, Lin(0.338f, 0.476f, 0.573f)); M->ImgC(Icon, L + In + 33, Cy - 4); M->Text(Label, L + In + 86, Cy, 44, White); M->Text(A, R - 260, Cy, 44, White, 2);
		M->ImgC(TEXT("LevelUp_StatChevron"), R - 222, Cy, FLinearColor(Sub.R, Sub.G, Sub.B, 0.471f), 0.8f); M->Text(B, R, Cy, 44, Way > 0 ? Better : Way < 0 ? Worse : White, 2); M->Underline(L - 10, Cy + 34, R - L + 24, Line);
	}

	virtual FString Case() const override { return FDsPage::Case() + FString::Printf(TEXT("at=%d more=%d pay=%d "), At, More(), Pay()); }
	virtual void Begin() override { for (int32 I = 0; I < 8; ++I) Want[I] = Ds::Save.Stat[I]; }
	virtual void Show(float Dt) override
	{
		static const TCHAR* Tips[9] = { DSW(DCF87EFE), DSW(C2643253), DSW(90866A1D), DSW(C7833115), DSW(D4E46F84),
			DSW(07F79B07), DSW(6C498560), DSW(69CADFFD), DSW(E2476A74) };
		static const TCHAR* const Frame[9] = { TEXT("Frame_Clean_UL"), TEXT("Frame_Clean_Top"), TEXT("Frame_Clean_UR"), TEXT("Frame_Clean_L"), TEXT("Frame_Clean_Fill"), TEXT("Frame_Clean_R"), TEXT("Frame_Clean_LL"), TEXT("Frame_Clean_Bottom"), TEXT("Frame_Clean_LR") };
		static const TCHAR* const Button[9] = { TEXT("Button_Corner_UL"), TEXT("Button_Top"), TEXT("Button_Corner_UR"), TEXT("Button_Left"), nullptr, TEXT("Button_Right"), TEXT("Button_Corner_LL"), TEXT("Button_Bottom"), TEXT("Button_Corner_LR") };
		const float L1 = 192, R1 = 1208, La = 212, Ra = 1108, L2 = 1404, R2 = 2420, L3 = 2564, R3 = 3580; const int32 Gain = More();

		if (!Asked.bOpen)
		{
			const int32 Old = At; At = FMath::Clamp(At + Down(), 0, Gain ? 8 : 7); int32 D = At < 8 ? Right() : 0; bool bGo = Yes();
			for (int32 I = 0; I < 8; ++I)
			{
				const float Cy = 1114 + 88.f * I; if (!M->Over(L1 - 40, Cy - 44, 1100, 88)) continue; if (M->bMoved || M->bClick) At = I; if (M->bClick) { if (M->Over(Ra - 140, Cy - 44, 72, 88)) D = -1; else if (M->Over(Ra + 8, Cy - 44, 80, 88)) D = 1; }
			}
			if (Gain && M->Over(470, 1822, 460, 124)) { if (M->bMoved) At = 8; if (M->bClick) { At = 8; bGo = true; } } if (Old != At) Sound(TEXT("sys_cursor"));
			if (D > 0 && At < 8) { if (Want[At] < 99 && Can()) { ++Want[At]; bStale = true; Sound(TEXT("sys_parameter")); } else Sound(TEXT("sys_failed")); } else if (D < 0 && At < 8 && Want[At] > Ds::Save.Stat[At]) { --Want[At]; bStale = true; Sound(TEXT("sys_parameter")); }
			if (bGo && Gain && At == 8) Ask(DsWords::Put(DSWX(77CDCDD7, b3), Num(Pay()))); else if (bGo && Gain) { At = 8; Sound(TEXT("sys_cursor")); }
			if (No()) { if (Gain) { Begin(); bStale = true; At = FMath::Min(At, 7); Sound(TEXT("sys_cancel")); } else bDone = true; }
		}
		Try(); const int32 Cost = Pay(), Lv = Ds::Save.Level(), New = More();

		Header(DSW(9A537C77), TEXT("LevelUp_Header_Icon"), 146, 170, 40); M->Nine(Frame, 101, 284, 1198, 1672, 144); M->Nine(Frame, 1313, 284, 2418, 1672, 144);
		Two(TEXT("StatIcon_SoulLevel"), DSW(A3505D82), Num(Lv), Num(Lv + New), L1, R1, 404, New > 0); Two(TEXT("StatIcon_Souls"), DSW(CCD7CB88), Num(Ds::Save.Souls), Num(Ds::Save.Souls - Cost), L1, R1, 572, Cost ? -1 : 0);
		const int32 Next = Step(Lv + New); M->ImgC(TEXT("StatIcon_SoulNextLevel"), L1 + 33, 646); M->Text(DSW(E884F7C2), L1 + 86, 650, 44, White); M->Text(Num(Next), R1, 650, 44, Next > Ds::Save.Souls - Cost ? Worse : White, 2); M->Underline(L1 - 10, 684, R1 - L1 + 24, Line);
		M->Heading(DSW(B438B5DE), La, 1014, 1047, 960);
		for (int32 I = 0; I < 8; ++I)
		{
			const float Cy = 1114 + 88.f * I; const bool bSel = At == I; if (bSel) Add(TEXT("Centered_Short_Highlight"), -40, Cy - 78, 1400, 160, Lin(0.352f, 0.352f, 0.352f));
			const FString Icon = FString(TEXT("StatIcon_")) + DsEight::Pic[I]; M->ImgC(*Icon, La + 33, Cy - 4); M->Text(DsEight::Word[I], La + 86, Cy, 44, White); M->Text(Num(Ds::Save.Stat[I]), Ra - 180, Cy, 44, White, 2); M->ImgC(TEXT("LevelUp_StatChevron"), Ra - 148, Cy, FLinearColor(Sub.R, Sub.G, Sub.B, 0.471f), 0.8f);
			M->Text(Num(Want[I]), Ra, Cy, 44, Want[I] > Ds::Save.Stat[I] ? Better : White, 2); M->Underline(La - 10, Cy + 34, 1000, Line); const bool bL = Want[I] > Ds::Save.Stat[I], bR = Want[I] < 99 && Can(); if (bSel && bL) M->Img(TEXT("LevelUp_AttributeArrow_L"), Ra - 128, Cy - 26, 52, 52); if (bSel && bR) M->Img(TEXT("LevelUp_AttributeArrow_R"), Ra + 20, Cy - 26, 52, 52);
		}
		M->Img(TEXT("InvFill_BG_Tile"), 480, 1832, 440, 104, Lin(0.045f, 0.045f, 0.045f, 0.353f)); if (At == 8) Add(TEXT("Centered_Short_Highlight"), 260, 1804, 880, 160, Lin(0.352f, 0.352f, 0.352f)); M->Nine(Button, 470, 1822, 460, 124, 48, At == 8 ? Rgb(120, 220, 195) : New ? FLinearColor::White : Rgb(110, 110, 110)); M->Text(DSW(468E2586), 700, 1886, 49.5f, New ? White : Rgb(110, 110, 108), 1);

		struct FL { const TCHAR* Icon; const TCHAR* Name; int32 K; float Cy; bool bB, bTenth; float In; };
		static const FL All[] = {
			{ TEXT("StatIcon_HP"), DSW(5A36B0F8), 0, 496, false, false, 0 }, { TEXT("StatIcon_MP"), DSW(18431505), 1, 574, false, false, 0 }, { TEXT("StatIcon_Stamina"), DSW(A9D707E5), 2, 652, false, false, 0 }, { TEXT("StatIcon_EquipBurden"), DSW(15BFC811), 3, 815, false, true, 0 }, { TEXT("StatIcon_ItemBurden"), DSW(1E9A3890), 4, 893, false, true, 0 }, { TEXT("StatIcon_ItemDiscovery"), DSW(F05502D2), 5, 971, false, false, 0 },
			{ TEXT("StatIcon_RWeapon_1"), DSW(A640CE4A), 6, 1216, false, false, 0 }, { TEXT("StatIcon_RWeapon_2"), DSW(A540CCB7), 7, 1294, false, false, 0 }, { TEXT("StatIcon_LWeapon_1"), DSW(22C03505), 8, 1372, false, false, 0 }, { TEXT("StatIcon_LWeapon_2"), DSW(1FC0304C), 9, 1450, false, false, 0 }, { TEXT("StatIcon_Power_Magic"), DSW(F42D4A0D), 10, 1606, false, false, 0 }, { TEXT("StatIcon_Power_Miracle"), DSW(1DEE6205), 11, 1684, false, false, 0 },
			{ TEXT("StatIcon_Defense_Physical"), DSW(90D0ADDC), 12, 496, true, false, 0 }, { TEXT("StatIcon_Defense_VS_Blunt"), DSW(DB9F5B4B), 13, 574, true, false, 35 }, { TEXT("StatIcon_Defense_VS_Slash"), DSW(6D1E8B09), 14, 652, true, false, 35 }, { TEXT("StatIcon_Defense_VS_Pierce"), DSW(E0B38A9C), 15, 730, true, false, 35 }, { TEXT("StatIcon_Defense_Magic"), DSW(0BFB88C8), 16, 808, true, false, 0 }, { TEXT("StatIcon_Defense_Fire"), DSW(4DBC6CFD), 17, 886, true, false, 0 },
			{ TEXT("StatIcon_Resist_Bleed"), DSW(C04D3475), 18, 1218, true, false, 0 }, { TEXT("StatIcon_Resist_Poison"), DSW(1BD17D9B), 19, 1296, true, false, 0 }, { TEXT("StatIcon_Resist_Plague"), DSW(EB53CDCD), 20, 1374, true, false, 0 }, { TEXT("StatIcon_Memory_Spell"), DSW(57547708), 21, 1619, true, false, 0 }, { TEXT("StatIcon_Memory_Miracle"), DSW(0175849F), 22, 1697, true, false, 0 } };
		M->Heading(DSW(424AB4E4), L2, 400, 433, 960); M->Heading(DSW(B7B97865), L2, 1120, 1153, 960); M->Heading(DSW(A191D819), L3, 400, 433, 960); M->Heading(DSW(FD1C1833), L3, 1122, 1155, 960); M->Heading(DSW(F158AC0C), L3, 1523, 1556, 960);
		for (const FL& X : All) { const FString A = Say(Was[X.K], X.bTenth), B = Say(Will[X.K], X.bTenth); Two(X.Icon, X.Name, A, B, X.bB ? L3 : L2, X.bB ? R3 : R2, X.Cy, A == B ? 0 : Will[X.K] > Was[X.K] ? 1 : -1, X.In); }

		M->Img(TEXT("SoulsCounter_BG_Fill"), 1220, 1970, 1400, 76, Lin(0, 0, 0, 0.8f)); M->Text(Tips[At], 1920, 2012, 48, White, 1); M->Legend({ { TEXT("E"), DSW(19D2EA0A) }, { TEXT("space"), DSW(C5904AEE) } });
		if (Asked.bOpen && Answer() == 1)
		{
			Ds::Save.Souls -= Cost; for (int32 I = 0; I < 8; ++I) Ds::Save.Stat[I] = Want[I]; Sound(TEXT("sys_mib_levelup")); Changed(); P->Hp = P->HpMax; P->Stam = P->StamMax; P->Mp = Ds::MaxMp(); At = 0; bStale = true; UE_LOG(LogTemp, Display, TEXT("Ds: soul level %d for %d souls"), Ds::Save.Level(), Cost);
		}
	}
};
FDsPage* FDsPage::MakeLevel() { return new FDsPageLevel; }
