#include "DsPages.h"
#include "DsPlayer.h"

class FDsPageSmith : public FDsPage
{
	int32 Old = 0, OldRow = 0, OldTop = 0, OldAt = -1; bool bStones = true; TArray<TPair<int32, int32>> Need;

	static bool Asks(int32 From, int32 To, TArray<TPair<int32, int32>>& O, int32& Souls) { O.Reset(); Souls = 0; const FDsPageData::FWep* W = FDsPageData::Get().Wep.Find(To); if (!W) return false; O = W->Mat; Souls = W->Price; return W->From == From || !W->From; }
	static int32 Plain(int32 Id) { const FDsPageData& D = FDsPageData::Get(); for (int32 K = 0; K < 40; ++K) { const FDsPageData::FWep* W = D.Wep.Find(Id); if (!W || !W->From) return Id; Id = W->From; } return Id; }
	bool Does(int32 Id) const { const FDsPageData::FWep* W = FDsPageData::Get().Wep.Find(Id); return W && Ds::Wep.Contains(Id) && (Mode != 1 || W->Kind == 0); }
	TArray<int32> Into(int32 Id) const
	{
		TArray<int32> O; const FDsPageData& D = FDsPageData::Get(); if (const TArray<int32>* L = D.Made.Find(Id)) for (int32 X : *L) if (Does(X)) O.Add(X); const int32 B = Plain(Id); if (B != Id) if (const FDsPageData::FWep* W = D.Wep.Find(B)) if (W->Mat.Num() && Does(B)) O.Add(B); return O;
	}
	  static int32 WearKey(int32 Cat, int32 Id) { return Cat == DsArmour ? Id + 10000000 : Id; }
	static int32 Have(int32 Id) { const int32* N = Ds::Save.Goods.Find(Id); return N ? *N : 0; }
	static bool Enough(const TArray<TPair<int32, int32>>& L) { for (const auto& X : L) if (Have(X.Key) < X.Value) return false; return true; }

	virtual FString Case() const override { return FDsPage::Case() + FString::Printf(TEXT("old=%d stones=%d "), Old, (int32)bStones); }
	virtual void Begin() override { Fill(); }
	void Fill()
	{
		Rows.Reset(); const FDsPageData& D = FDsPageData::Get(); const FDsSave& V = Ds::Save;
		if (Nr == 12)
		{
			TSet<int32> Seen; auto Put = [&](int32 Cat, int32 Id, int32 Dur, int32 Fix) { if (Dur <= 0 || Seen.Contains(Id)) return; Seen.Add(Id); const int32* W = V.Wear.Find(WearKey(Cat, Id)); const int32 Lost = W ? FMath::Clamp(*W, 0, Dur) : 0; FRow R; R.Cat = Cat; R.Id = Id; R.Price = Lost ? FMath::Max(1, FMath::CeilToInt((float)Fix * Lost / Dur)) : 0; R.bOff = !Lost; R.Row = Dur - Lost; R.SoulNum = Dur; Rows.Add(R); };
			for (int32 Id : V.Weps) if (const FDsPageData::FWep* W = D.Wep.Find(Id)) if (const FDsWep* X = Ds::Wep.Find(Id)) if (X->Cat != 13 && X->Cat != 14) Put(DsWeapon, Id, W->Dur, W->Fix);
			for (int32 Id : V.Arms) if (const TPair<int32, int32>* A = D.Arm.Find(Id)) Put(DsArmour, Id, A->Key, A->Value); Rows.StableSort([](const FRow& A, const FRow& B) { return A.bOff < B.bOff; });
		}
		else if (!Old) { for (int32 I = 0; I < V.Weps.Num(); ++I) if (Into(V.Weps[I]).Num()) { FRow R; R.Cat = DsWeapon; R.Id = V.Weps[I]; R.At = I; Rows.Add(R); } }
		else { for (int32 Id : Into(Old)) { FRow R; R.Cat = DsWeapon; R.Id = Id; TArray<TPair<int32, int32>> L; R.bBack = Id == Plain(Old) && Id != Old; Asks(Old, Id, L, R.Price); if (R.bBack) R.Price = 0; R.bOff = !Enough(L) || R.Price > V.Souls; Rows.Add(R); } }
		Sel = FMath::Clamp(Sel, 0, FMath::Max(0, Rows.Num() - 1)); Top = FMath::Clamp(Top, FMath::Max(0, Sel - 4), Sel);
	}
	virtual void Extra(const FRow& R, float Y) override
	{
		FDsPage::Extra(R, Y);
	}

	void Stones(int32 To)
	{
		static const TCHAR* const F[9] = { TEXT("Frame_Clean_UL"), TEXT("Frame_Clean_Top"), TEXT("Frame_Clean_UR"), TEXT("Frame_Clean_L"), TEXT("Frame_Clean_Fill"), TEXT("Frame_Clean_R"), TEXT("Frame_Clean_LL"), TEXT("Frame_Clean_Bottom"), TEXT("Frame_Clean_LR") }; const float X = 2500, Y = 600, B = 1880; int32 Pay = 0; Asks(Old, To, Need, Pay);

		M->Nine(F, X, Y, 1200, B - Y, 144); const float S = Y - 64; M->Img(TEXT("Frame_Clean_SubHeader_Fill"), X + 90, S, 1020, 88); M->Img(TEXT("Frame_Clean_SubHeader_L"), X, S, 90, 88); M->Img(TEXT("Frame_Clean_SubHeader_R"), X + 1110, S, 90, 88); M->Banner(Ds::NameOf(DsWeapon, To), 3100, 476, 300);
		M->Text(DSW(6184E1E8), X + 81, S + 46, 41, White); M->Text(DSW(530F1B95), X + 845, S + 46, 41, White, 2); M->Text(DSW(8D847E57), X + 1119, S + 46, 41, White, 2); M->Rect(X + 921, S + 10, 6, 72, Lin(0, 0, 0, 0.8f)); M->Rect(X + 915, S + 8, 6, 72, Rgb(238, 238, 236, 0.6f)); M->Rect(X + 916, 680, 6, 1060, Rgb(255, 255, 255, 0.16f));
		for (int32 I = 0; I < Need.Num(); ++I)
		{
			const float Ry = 720 + 182.f * I; const int32 H = Have(Need[I].Key); M->Wrapped(Ds::NameOf(DsGoods, Need[I].Key), X + 88, Ry + 34, 528, 48, 58, White);
			M->Text(FString::FromInt(H), X + 845, Ry + 34, 48, H < Need[I].Value ? Red : White, 2); M->Text(FString::FromInt(Need[I].Value), X + 1085, Ry + 34, 48, White, 2); M->Underline(X + 70, Ry + 146, 1060, Line);
		}
		M->Key(TEXT("F"), 3100, B - 8, 108); for (int32 I = 0; I < 2; ++I) M->ImgC(I == 1 ? TEXT("StatPageIndicator_Selected") : TEXT("StatPageIndicator"), 3085 + 30 * I, B - 86, I == 1 ? FLinearColor::White : Rgb(120, 120, 122));
	}

	void Become(int32 To)
	{
		FDsSave& V = Ds::Save; int32 Pay = 0; TArray<TPair<int32, int32>> L; if (!Asks(Old, To, L, Pay)) return; const bool bBack = To == Plain(Old); if (bBack) Pay = 0; if (!Enough(L) || Pay > V.Souls || !V.Weps.IsValidIndex(OldAt) || V.Weps[OldAt] != Old) return;
		V.Souls -= Pay; for (const auto& X : L) if (int32* N = V.Goods.Find(X.Key)) { *N -= X.Value; if (*N <= 0) V.Goods.Remove(X.Key); } V.Weps[OldAt] = To; int32 Left = 0; for (int32 X : V.Weps) Left += X == Old; int32* Hands[4] = { &V.R[0], &V.R[1], &V.L[0], &V.L[1] }; int32 InHand = 0; for (int32* H : Hands) InHand += *H == Old;
		for (int32* H : Hands) if (*H == Old && InHand > Left) { *H = To; break; } Sound(bBack ? TEXT("sys_confirm_weapon_reset_base") : TEXT("sys_confirm_upgrade")); Changed(); UE_LOG(LogTemp, Display, TEXT("Ds: weapon %d became %d for %d souls"), Old, To, Pay);
		Old = To; Sel = Top = 0; if (!Into(To).Num()) Leave(); else Fill();
	}
	void Leave() { Old = 0; Sel = OldRow; Top = OldTop; Sheet = 0; Fill(); }
	  virtual void Flip() override { if (Old) bStones = !bStones; else FDsPage::Flip(); }

	virtual void Show(float Dt) override
	{
		const bool bPick = !Asked.bOpen && Pick(true);
		if (bPick)
		{
			const FRow R = Rows[Sel];
			if (Nr == 12) { if (R.bOff) Sound(TEXT("sys_failed")); else if (R.Price > Ds::Save.Souls) Sound(TEXT("sys_failed")); else Ask(DsWords::Put(DSW(77871952), Num(R.Price))); }
			else if (!Old) { Old = R.Id; OldAt = R.At; OldRow = Sel; OldTop = Top; Sel = Top = Sheet = 0; bStones = true; Sound(TEXT("sys_decide")); Fill(); } else if (R.bOff) Sound(TEXT("sys_failed")); else Ask(R.bBack ? FString(DSW(E680C647)) : DsWords::Put(DSW(E480C321), Num(R.Price)));
		}
		else if (!Asked.bOpen && No()) { if (Sheet) { Sheet = 0; Sound(TEXT("sys_info")); } else if (Old) { Leave(); Sound(TEXT("sys_cancel")); } else bDone = true; }

		Header(Nr == 12 ? DSW(09B438F3) : DSW(A4380E44), Nr == 12 ? TEXT("Header_Icon_Repair") : TEXT("Header_Icon_Upgrade"), 160, 166, 30); const FRow* R = Rows.IsValidIndex(Sel) ? &Rows[Sel] : nullptr;
		if (Nr == 13 && Old)
		{
			M->Img(TEXT("InvCurrentEquip_BackingStrip"), 184, 348, 1422, 236, Lin(0.003f, 0.034f, 0.025f)); Add(TEXT("InvCurrentEquip_Highlight"), 116, 340, 1452, 252, Lin(0.176f, 0.33f, 0.289f)); UDsMenu::FSlot B{ DsWeapon, Old, 0, 224, 364, 180, 204, FString() }; M->SlotBox(B, false);
			M->Text(Ds::NameOf(DsWeapon, Old), 444, 418, 53, White);
		}
		else Info(Nr == 12 ? DSW(1D3EFFBC) : DSW(F84C4BEB));
		Rack(Nr == 12 ? DSW(7587162C) : DSWX(E180BE68, j)); Souls(348); if (R) { if (Old && bStones) Stones(R->Id); else Shelf(*R, true, Old ? 2 : 4); }
		M->Legend({ { TEXT("E"), DSW(19D2EA0A) }, { TEXT("space"), DSW(C5904AEE) } });
		if (Asked.bOpen && Answer() == 1 && Rows.IsValidIndex(Sel))
		{
			const FRow Now = Rows[Sel]; if (Nr == 13) Become(Now.Id); else if (Ds::Save.Souls >= Now.Price) { Ds::Save.Souls -= Now.Price; Ds::Save.Wear.Remove(WearKey(Now.Cat, Now.Id)); Sound(TEXT("sys_confirm_repair")); Changed(); Fill(); }
		}
	}
};
FDsPage* FDsPage::MakeSmith() { return new FDsPageSmith; }

class FDsPageBuy : public FDsPage
{
	  static int32 Kind(const FDsSale& S) { return S.Type; }
	static int32 Held(int32 Cat, int32 Id) { if (Cat == DsGoods) { const int32* N = Ds::Save.Goods.Find(Id); return N ? *N : 0; } const TArray<int32>& L = Cat == DsWeapon ? Ds::Save.Weps : Cat == DsArmour ? Ds::Save.Arms : Ds::Save.Rings; int32 N = 0; for (int32 X : L) N += X == Id; return N; }
	TArray<int32> Have; int32 Kind1 = -1;

	static int32 Wide(int32 Cat, int32 Id) { const int32 K = KindOf(Cat, Id); return K >= 3 && K <= 6 ? 3 : K >= 8 && K <= 11 ? 13 : K; }
	virtual FString Case() const override { return FDsPage::Case() + FString::Printf(TEXT("kind=%d kinds=%d "), Kind1, Have.Num()); }
	virtual void Begin() override { Fill(); }
	void Fill()
	{
		Rows.Reset(); Have.Reset(); static const int32 Order[7] = { 0, 1, 2, 3, 7, 13, 12 }; auto Mine = [this](const FDsSale& S) { return S.Row >= First && S.Row <= Last && !NameOf(S.Type, S.Id).IsEmpty(); };
		for (int32 K : Order) for (const FDsSale& S : Ds::Shop) if (Mine(S) && Wide(Kind(S), S.Id) == K) Have.AddUnique(K); if (!Have.Contains(Kind1)) Kind1 = Have.Num() ? Have[0] : 0;
		for (const FDsSale& S : Ds::Shop) if (Mine(S) && Wide(Kind(S), S.Id) == Kind1) { FRow R; R.Cat = Kind(S); R.Id = S.Id; R.Price = S.Price; R.Row = S.Row; R.At = S.Left < 0 ? -1 : FMath::Max(0, S.Left - Ds::Save.Sold.FindRef(S.Row)); if (R.At) Rows.Add(R); } Sel = FMath::Clamp(Sel, 0, FMath::Max(0, Rows.Num() - 1)); Top = FMath::Clamp(Top, FMath::Max(0, Sel - 4), Sel);
	}
	int32 Most(const FRow& R) const
	{
		int32 N = R.Price > 0 ? Ds::Save.Souls / R.Price : 99; if (R.Cat == DsGoods) { const TPair<int32, int32>* L = FDsPageData::Get().Good.Find(R.Id); N = FMath::Min(N, (L ? L->Key : 99) - Held(R.Cat, R.Id)); } else N = FMath::Min(N, KindOf(R.Cat, R.Id) == 7 ? 99 - Held(R.Cat, R.Id) : 1); const float W = Weight(R.Cat, R.Id); if (W > 0) N = FMath::Min(N, FMath::FloorToInt((Ds::MaxItemBurden() - Carried()) / W + 0.001f)); return R.At > 0 ? FMath::Min(N, R.At) : N;
	}
	virtual void Show(float Dt) override
	{
		if (!Asked.bOpen)
		{
			if (Pick(true)) { const FRow& R = Rows[Sel]; const int32 N = Most(R); if (R.Price > Ds::Save.Souls) Sound(TEXT("sys_failed")); else if (N < 1) Note(DSW(F19EA334)); else if (N > 1) Ask(DSW(C19A8DE9), N, R.Price, true); else Ask(DSW(8B01AAEB)); } else if (No()) { if (Sheet) { Sheet = 0; Sound(TEXT("sys_info")); } else bDone = true; }
		}
		Header(DSW(C986A338), TEXT("Header_Icon_Purchase"), 160, 166, 30); const int32 K = Kinds(Have, Kind1, 130, 383, !Asked.bOpen, false); if (K != Kind1) { Kind1 = K; Sel = Top = Sheet = 0; Fill(); } Rack(DSW(10DD2AD5)); Souls(280); M->Burden(TEXT("StatIcon_ItemBurden"), DSW(1E9A3890), Carried(), Ds::MaxItemBurden(), 3652);
		if (Rows.IsValidIndex(Sel)) Shelf(Rows[Sel]);
		M->Legend({ { TEXT("E"), DSW(19D2EA0A) }, { TEXT("space"), DSW(C5904AEE) } });
		if (Asked.bOpen && Answer() == 1)
		{
			const FRow R = Rows[Sel]; const int32 N = FMath::Min(Asked.Num, Most(R)); if (N < 1) return; Ds::Save.Souls -= R.Price * N; if (R.Cat == DsGoods) Ds::Give(R.Cat, R.Id, N); else for (int32 I = 0; I < N; ++I) Ds::Give(R.Cat, R.Id, 1); if (R.At > 0) Ds::Save.Sold.FindOrAdd(R.Row) += N; Ds::Store(); Fill(); Sound(TEXT("sys_confirm_purchase")); P->Found(R.Cat, R.Id, N); UE_LOG(LogTemp, Display, TEXT("Ds: bought %d x %d for %d"), N, R.Id, R.Price * N);
		}
	}
};
FDsPage* FDsPage::MakeBuy() { return new FDsPageBuy; }
