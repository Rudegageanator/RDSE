#include "DsPages.h"
#include "DsPlayer.h"

class FDsPageBox : public FDsPage
{
	struct FCell { int32 Cat = DsGoods, Id = 0, Num = 0, At = -1; }; struct FGrid { TArray<FCell> L; int32 Sel = 0, Top = 0; } G[2]; int32 Side = 0, Kind = 0; FString Told; float ToldFor = 0;
	static constexpr int32 Cols = 5, Vis = 5;

	virtual FString Case() const override { return FDsPage::Case() + FString::Printf(TEXT("side=%d kind=%d info=%d here=%d there=%d "), Side, Kind, (int32)bInfo, G[Side].L.Num(), G[1 - Side].L.Num()); }
	virtual void Begin() override { Side = Nr == 26; Fill(); if (!G[Side].L.Num()) for (int32 K = 0; K < 13; ++K) { Kind = K; Fill(); if (G[Side].L.Num()) return; } if (!G[Side].L.Num()) { Kind = 0; Fill(); } }
	void Fill()
	{
		const FDsSave& V = Ds::Save;
		for (int32 S = 0; S < 2; ++S)
		{
			TArray<FCell>& L = G[S].L; L.Reset(); auto Put = [&](int32 Cat, const TArray<int32>& A) { for (int32 I = 0; I < A.Num(); ++I) { if (KindOf(Cat, A[I]) != Kind) continue; FCell C{ Cat, A[I], 0, I }; if (Kind == 7) { if (FCell* O = L.FindByPredicate([&](const FCell& X) { return X.Id == C.Id; })) { ++O->Num; continue; } C.Num = 1; } L.Add(C); } };
			for (const auto& X : S ? V.BoxGoods : V.Goods) if (X.Value > 0 && KindOf(DsGoods, X.Key) == Kind) L.Add({ DsGoods, X.Key, X.Value, -1 }); Put(DsWeapon, S ? V.BoxWeps : V.Weps); Put(DsArmour, S ? V.BoxArms : V.Arms); Put(DsRing, S ? V.BoxRings : V.Rings); G[S].Sel = FMath::Clamp(G[S].Sel, 0, FMath::Max(0, L.Num() - 1)); G[S].Top = FMath::Clamp(G[S].Top, 0, FMath::Max(0, (L.Num() + Cols - 1) / Cols - Vis));
		}
	}
	const FCell* Now() const { return G[Side].L.IsValidIndex(G[Side].Sel) ? &G[Side].L[G[Side].Sel] : nullptr; }
	void Tell(const TCHAR* T) { Told = T; ToldFor = 3; Sound(TEXT("sys_message_storage_cannotmove")); }
	static TArray<int32>& Bag(int32 Cat, bool bBox) { FDsSave& V = Ds::Save; return Cat == DsWeapon ? bBox ? V.BoxWeps : V.Weps : Cat == DsArmour ? bBox ? V.BoxArms : V.Arms : bBox ? V.BoxRings : V.Rings; }

	static bool InUse(const FCell& C)
	{
		if (C.Cat == DsGoods) return false; const FDsSave& V = Ds::Save; int32 On = 0; if (C.Cat == DsWeapon) for (int32 X : { V.R[0], V.R[1], V.L[0], V.L[1] }) On += X == C.Id; else if (C.Cat == DsArmour) for (int32 X : V.Arm) On += X == C.Id; else On = (V.Ring[0] == C.Id) + (V.Ring[1] == C.Id);
		int32 Own = 0; for (int32 X : Bag(C.Cat, false)) Own += X == C.Id; return Own <= On;
	}

	int32 Most(const FCell& C)
	{
		const int32 N = FMath::Max(1, C.Num);
		if (!Side) { if (InUse(C)) { Tell(DSW(1AEE1A74)); return 0; } if (C.Cat != DsGoods) return N; const TPair<int32, int32>* L = FDsPageData::Get().Good.Find(C.Id); const int32 Max = L ? L->Value : 99; if (Max <= 0 || Kind == 2) { Tell(DSW(294D78D0)); return 0; } const int32* B = Ds::Save.BoxGoods.Find(C.Id); const int32 Room = Max - (B ? *B : 0); if (Room < 1) { Tell(DSW(CF3AEE32)); return 0; } return FMath::Min(N, Room); }
		int32 Room = N; if (C.Cat == DsGoods) { const TPair<int32, int32>* L = FDsPageData::Get().Good.Find(C.Id); const int32* H = Ds::Save.Goods.Find(C.Id); Room = FMath::Min(N, (L ? L->Key : 99) - (H ? *H : 0)); if (Room < 1) { Tell(DSW(52C50138)); return 0; } }
		const float W = Weight(C.Cat, C.Id); if (W > 0) { Room = FMath::Min(Room, FMath::FloorToInt((Ds::MaxItemBurden() - Carried()) / W + 0.001f)); if (Room < 1) { Tell(DSW(555313F3)); return 0; } } return Room;
	}
	void Move(const FCell& C, int32 N)
	{
		FDsSave& V = Ds::Save; if (C.Cat == DsGoods) { TMap<int32, int32>& A = Side ? V.BoxGoods : V.Goods; TMap<int32, int32>& B = Side ? V.Goods : V.BoxGoods; int32* H = A.Find(C.Id); if (!H) return; N = FMath::Min(N, *H); *H -= N; if (*H <= 0) { A.Remove(C.Id); if (!Side) { V.Belt.Remove(C.Id); V.At = V.Belt.Num() ? FMath::Clamp(V.At, 0, V.Belt.Num() - 1) : 0; } } B.FindOrAdd(C.Id) += N; }
		else { TArray<int32>& A = Bag(C.Cat, Side == 1); TArray<int32>& B = Bag(C.Cat, Side == 0); for (int32 I = 0; I < N; ++I) if (A.RemoveSingle(C.Id)) B.Add(C.Id); } Sound(TEXT("sys_confirm_storage")); Changed(); Fill();
	}

	void Grid(int32 S, float X, float Y)
	{
		const FGrid& Q = G[S];
		for (int32 R = 0; R < Vis; ++R) for (int32 K = 0; K < Cols; ++K)
		{
			const int32 I = (Q.Top + R) * Cols + K; const float Cx = X + 198.f * K, Cy = Y + 222.f * R; M->Img(TEXT("InvItem_Box"), Cx, Cy, 180, 204, S ? Lin(0.35f, 0.3f, 0.25f, 0.745f) : FLinearColor::White); if (!Q.L.IsValidIndex(I)) continue; const FCell& C = Q.L[I]; const float WasA = M->A; if (!S && (InUse(C) || Kind == 2)) M->A *= 0.45f;
			if (UTexture2D* T = Picture(C.Cat, C.Id)) { const float Z = FMath::Min(172.f / T->GetSizeX(), 196.f / T->GetSizeY()), W = T->GetSizeX() * Z, H = T->GetSizeY() * Z; M->Tile(T, Cx + 90 - W / 2, Cy + 102 - H / 2, W, H, FLinearColor::White); } M->A = WasA; if (!S && Worn(C.Cat, C.Id)) M->Img(TEXT("InvEquipped_Icon"), Cx + 5, Cy + 4, 58, 58);
			if (C.Num > 0) { const TPair<int32, int32>* L = C.Cat == DsGoods ? FDsPageData::Get().Good.Find(C.Id) : nullptr; const bool bMax = L && C.Num >= (S ? L->Value : L->Key); M->Text(FString::FromInt(C.Num), Cx + 166, Cy + 174, 49.5f, bMax ? Gold : White, 2); if (bMax) M->Img(TEXT("Quantity_Max_Indicator"), Cx + 138, Cy + 8, 36, 24, Gold); }
			if (Side == S && I == Q.Sel) Add(TEXT("SlotSelected"), Cx - 20, Cy - 20, 220, 244, Lin(0.625f, 0.625f, 0.625f));
		}
		const int32 Lines = (Q.L.Num() + Cols - 1) / Cols; const float Bx = X + 1004, H = 1092; M->Img(TEXT("Scrollbar_Track_Tile"), Bx, Y, 40, H, Rgb(120, 122, 120)); if (Lines > Vis) { const float N = H * Vis / Lines; M->Img(TEXT("Scrollbar_Nub_Tile"), Bx, Y + (H - N) * Q.Top / (Lines - Vis), 40, N, Lin(0.262f, 0.156f, 0.032f)); }
	}
	void Title(int32 S, const TCHAR* T, float Cx, float Y)
	{
		M->Text(T, Cx, Y + 32, 44.5f, Gold, 1); const FGrid& Q = G[S]; if (Side != S) return; Add(TEXT("Storage_FocusGlow"), Cx - 500, Y + 34, 1000, 120, Lin(0.252f, 0.487f, 0.448f)); const FString N = Q.L.IsValidIndex(Q.Sel) ? NameOf(Q.L[Q.Sel].Cat, Q.L[Q.Sel].Id) : FString(TEXT("-")); M->Text(N, Cx, Y + 122, 46, White, 1); M->Underline(Cx - 500, Y + 148, 1000, White);
	}

	void Foot(int32 S, float Cx, float Y)
	{
		const bool bOn = Side == S; const FString T = bOn ? S ? DSW(D21F550E) : DSW(97C1C411) : S ? DSW(84376E9F) : DSW(69D4064E); const float W = M->Width(T, 58) + 90;
		if (bOn) { Add(TEXT("Storage_FocusGlow"), Cx - 490, Y - 60, 980, 124, Lin(0.252f, 0.487f, 0.448f)); Add(TEXT("Storage_FocusLine"), Cx - 490, Y + 58, 980, 6, FLinearColor::White); } else M->Img(TEXT("Storage_FocusShadow"), Cx - 420, Y - 64, 840, 128); M->Key(bOn ? TEXT("E") : TEXT("F"), Cx - W / 2 + 32, Y, 64); M->Text(T, Cx - W / 2 + 90, Y, 58, White);
	}

	virtual void Show(float Dt) override
	{
		const float Gx[2] = { 214, 1342 }, Gy = 830; FGrid& Q = G[Side]; ToldFor -= Dt;
		if (!Asked.bOpen)
		{
			const int32 N = Q.L.Num(), Old = Q.Sel; const int32 X = Right(), Y = Down(); bool bGo = Yes(); if (X) { if (X > 0 && !Side && (Q.Sel % Cols == Cols - 1 || Q.Sel == N - 1 || !N)) Turn(1); else if (X < 0 && Side && Q.Sel % Cols == 0) Turn(0); else Q.Sel = FMath::Clamp(Q.Sel + X, 0, FMath::Max(0, N - 1)); } if (Y && N) { const int32 To = Q.Sel + Y * Cols; if (To >= 0 && To / Cols <= (N - 1) / Cols) Q.Sel = FMath::Min(To, N - 1); }
			if (M->Hit({ EKeys::F, EKeys::Gamepad_FaceButton_Left })) Turn(1 - Side);
			for (int32 S = 0; S < 2; ++S) for (int32 I = G[S].Top * Cols; I < FMath::Min(G[S].L.Num(), (G[S].Top + Vis) * Cols); ++I) if ((M->bMoved || M->bClick) && M->Over(Gx[S] + 198.f * (I % Cols), Gy + 222.f * (I / Cols - G[S].Top), 180, 204)) { if (Side != S) Turn(S); G[S].Sel = I; bGo |= M->bClick; }
			for (FGrid& K : G) K.Top = FMath::Clamp(K.Top, FMath::Max(0, K.Sel / Cols - Vis + 1), K.Sel / Cols); if (Old != Q.Sel) Sound(TEXT("sys_item_cursor"));
			if (bGo) if (const FCell* C = Now()) { const int32 Max = Most(*C); if (Max > 1) Ask(Side ? DSW(6A839B7D) : DSW(1882164A), Max, 0, true); else if (Max == 1) Move(*C, 1); } if (M->Hit({ EKeys::T, EKeys::Gamepad_FaceButton_Top })) { bInfo = !bInfo; Sound(TEXT("sys_info")); } if (No()) bDone = true;
		}
		Header(DSW(2C666D3A), TEXT("Storage_Header_Icon"), 160, 166, 30); static const TArray<int32> All = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 }; const int32 K = Kinds(All, Kind, 110, 375, !Asked.bOpen, true); if (K != Kind) { Kind = K; G[0].Sel = G[0].Top = G[1].Sel = G[1].Top = 0; Fill(); }

		M->Img(TEXT("Shelf_Top"), 1216, 610, 1220, 187); for (int32 I = 0; I < 5; ++I) M->Img(TEXT("Shelf_RowFill"), 1216, 797 + 222.4f * I, 1220, 222.4f); M->Img(TEXT("Shelf_Bottom"), 1216, 1909, 1220, 93);
		Title(0, DSW(25724E24), 696, 630); Title(1, DSW(BFFC9E67), 1824, 630); Grid(0, Gx[0], Gy); Grid(1, Gx[1], Gy); Foot(0, 696, 1986); Foot(1, 1824, 1986);
		if (ToldFor > 0) { M->Img(TEXT("SoulsCounter_BG_Fill"), 1220, 1032, 1400, 96, Lin(0, 0, 0, 0.9f * FMath::Min(1.f, ToldFor))); M->Text(Told, 1920, 1080, 46, FLinearColor(White.R, White.G, White.B, FMath::Min(1.f, ToldFor)), 1); }
		M->Burden(TEXT("StatIcon_ItemBurden"), DSW(1E9A3890), Carried(), Ds::MaxItemBurden(), 3652); const FCell* C = Now(); Card(C ? C->Cat : DsGoods, C ? C->Id : 0, C ? NameOf(C->Cat, C->Id) : FString(TEXT("-")), 1992, TEXT("T")); M->Legend({ { TEXT("T"), DSW(921F44F0) }, { TEXT("E"), DSW(19D2EA0A) }, { TEXT("space"), DSW(C5904AEE) } });
		if (Asked.bOpen && Answer() == 1) if (const FCell* D = Now()) { const FCell One = *D; Move(One, Asked.Num); }
	}
	void Turn(int32 S) { if (S == Side) return; Side = S; bInfo = false; Sound(TEXT("sys_storage_page")); }
};
FDsPage* FDsPage::MakeBox() { return new FDsPageBox; }
