#include "DsPages.h"
#include "DsMagic.h"
#include "DsPlayer.h"

class FDsPageMagic : public FDsPage
{
	bool bLearn = true, bMir = false;

	virtual void Begin() override { bLearn = Nr == 24 || Nr == 46; bMir = Nr >= 45; Fill(); }
	void Fill()
	{
		Rows.Reset(); const FDsPageData& D = FDsPageData::Get(); const FDsSave& V = Ds::Save;
		if (bLearn)
		{
			for (const FDsSale& S : Ds::Shop)
			{
				if (S.Row < First || S.Row > Last || !DsMagic::Find(S.Id)) continue; FRow R; R.Cat = DsNone; R.Id = S.Id; R.Row = S.Row; R.Price = S.Price; if (const TArray<TPair<int32, int32>>* L = D.Sale.Find(S.Row)) if (L->Num()) { R.Soul = (*L)[0].Key; R.SoulNum = (*L)[0].Value; R.Price = -1; } R.bBack = V.Known.Contains(S.Id); R.bOff = R.bBack || !Able(R); Rows.Add(R);
			}
		}
		else for (int32 Id : V.Known) if (const DsMagic::FSpell* S = DsMagic::Find(Id)) if (S->bMiracle == bMir) { FRow R; R.Cat = DsNone; R.Id = Id; R.bOff = !V.Mem.Contains(Id) && !Fits(*S); Rows.Add(R); }
		Sel = FMath::Clamp(Sel, 0, FMath::Max(0, Rows.Num() - 1)); Top = FMath::Clamp(Top, FMath::Max(0, Sel - 4), Sel);
	}
	static int32 Faith(int32 Id) { const FDsPageData::FSpell* S = FDsPageData::Get().Spell.Find(Id); return S ? S->Faith : 0; }
	static bool Pays(const FRow& R) { if (!R.Soul) return Ds::Save.Souls >= R.Price; const int32* N = Ds::Save.Goods.Find(R.Soul); return N && *N >= R.SoulNum; }
	static bool Able(const FRow& R) { return Pays(R) && Ds::Save.Stat[DsFai] >= Faith(R.Id); }
	static bool Fits(const DsMagic::FSpell& S) { return DsPage::Used(S.bMiracle) + S.Slots <= DsPage::Room(S.bMiracle); }

	virtual void Extra(const FRow& R, float Y) override
	{
		M->RowStats(DsNone, R.Id, Y); if (!bLearn) return; if (!R.Soul) { Price(R.Price, Y, Pays(R)); return; }
		const FString W = R.SoulNum > 1 ? FString::Printf(DSW(3A909B3D) TEXT(" x%d"), R.SoulNum) : FString(DSW(3A909B3D)); const float Wd = M->Width(W, 41) + 90; const FLinearColor K = Lin(0.12f, 0.035f, 0.012f); M->Img(TEXT("PriceBacker_Side_L"), 2397 - Wd, Y + 24, 44, 78, K); M->Img(TEXT("PriceBacker_Fill"), 2441 - Wd, Y + 24, Wd - 44, 78, K); M->Text(W, 2351, Y + 64, 41, Pays(R) ? White : Worse, 2);
	}

	void Places()
	{
		const int32 N = DsPage::Room(bMir), Full = DsPage::Used(bMir); M->Text(bMir ? DSW(0B8FEDE2) : DSW(EADE6365), 1310, 326, 46, Gold, 1); const FLinearColor K = Lin(0.468f, 0.468f, 0.468f); const float W = 200.f * N + 20, X = 1310 - W / 2, Y = 360, Side = (2180 - W) / 2 - 10;
		if (Side > 130) { M->Img(TEXT("Magic_MemorySlot_DecorFill"), 220, Y, Side - 113, 188, K); M->Img(TEXT("Magic_MemorySlot_DecorLeft"), X - 123, Y, 113, 188, K); M->Img(TEXT("Magic_MemorySlot_DecorRight"), X + W + 10, Y, 113, 188, K); M->Img(TEXT("Magic_MemorySlot_DecorFill"), X + W + 123, Y, Side - 113, 188, K); }
		for (int32 I = 0; I < N; ++I) { M->Img(TEXT("Magic_MemorySlotEmpty"), X + 200.f * I, Y, 220, 188); if (I < Full) M->ImgC(bMir ? TEXT("Magic_MemorySlot_MiraclePip") : TEXT("Magic_MemorySlot_SpellPip"), X + 200.f * I + 109, Y + 93); }
	}

	virtual void Show(float Dt) override
	{
		FDsSave& V = Ds::Save; const bool bPick = !Asked.bOpen && Pick(true);
		if (bPick)
		{
			const FRow R = Rows[Sel]; const DsMagic::FSpell* S = DsMagic::Find(R.Id);
			if (bLearn) { if (R.bOff) Sound(TEXT("sys_failed")); else Ask(bMir ? DSW(5CCA460B) : DSW(BB6179D6)); }
			else if (V.Mem.Contains(R.Id)) { V.Mem.Remove(R.Id); if (V.Spell == R.Id) V.Spell = V.Mem.Num() ? V.Mem[0] : 0; Sound(TEXT("sys_confirm_magic_unattune")); Changed(); Fill(); }
			else if (S && Fits(*S)) { V.Mem.Add(R.Id); if (!V.Spell) V.Spell = R.Id; Sound(TEXT("sys_confirm_magic_attune")); Changed(); Fill(); } else Sound(TEXT("sys_failed"));
		}
		else if (!Asked.bOpen && !bLearn && M->Hit({ EKeys::G, EKeys::Gamepad_RightThumbstick })) {   V.Known.StableSort([](int32 A, int32 B) { return NameOf(DsNone, A) < NameOf(DsNone, B); }); Sound(TEXT("sys_sort")); Fill(); } else if (!Asked.bOpen && No()) { if (Sheet) { Sheet = 0; Sound(TEXT("sys_info")); } else bDone = true; }

		Header(bLearn ? bMir ? DSW(1B7ABD95) : DSW(891CD5A0) : bMir ? DSW(56434482) : DSW(50ED6211), bLearn ? TEXT("Header_Icon_LearnMagic") : TEXT("Header_Icon_AttuneMagic"), bLearn ? 150 : 146, bLearn ? 171 : 173, bLearn ? 35 : 40);
		if (bLearn) { Info(DSW(96FF391C)); Souls(348); } else Places(); Rack(bLearn ? bMir ? DSW(56C7FE02) : DSW(C163C1DF) : TEXT("")); const bool bRow = Rows.IsValidIndex(Sel); FRow None; None.Cat = DsNone; Shelf(bRow ? Rows[Sel] : None, !bRow || Pays(Rows[Sel]));
		if (bLearn) M->Legend({ { TEXT("E"), DSW(19D2EA0A) }, { TEXT("space"), DSW(C5904AEE) } }); else M->Legend({ { TEXT("G"), DSW(E3239132) }, { TEXT("E"), bRow && V.Mem.Contains(Rows[Sel].Id) ? DSW(6162959A) : DSW(072069B3) }, { TEXT("space"), DSW(C5904AEE) } });
		if (Asked.bOpen && Answer() == 1 && bRow)
		{
			const FRow R = Rows[Sel]; if (R.bOff || V.Known.Contains(R.Id) || !Able(R)) return; if (R.Soul) { if (int32* N = V.Goods.Find(R.Soul)) { *N -= R.SoulNum; if (*N <= 0) { V.Goods.Remove(R.Soul); V.Belt.Remove(R.Soul); V.At = 0; } } } else V.Souls -= R.Price;
			V.Known.Add(R.Id); Sound(TEXT("sys_confirm_learnmagic")); Changed(); Fill(); UE_LOG(LogTemp, Display, TEXT("Ds: learned %d"), R.Id);
		}
	}
};
FDsPage* FDsPage::MakeMagic() { return new FDsPageMagic; }
