#include "DsTrade.h"
#include "DsData.h"
#include "DsGuest.h"
#include "DsMenu.h"
#include "DsNet.h"
#include "DsOnline.h"
#include "DsPad.h"
#include "DsPages.h"
#include "DsPlayer.h"
#include "DsSound.h"
#include "DsWords.h"
#include "Dom/JsonObject.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"

namespace DsTrade
{
	enum class EStep : uint8 { None, Asks, Called, Open };
	enum ESub : uint8 { SAsk = 1, SYes, SOffer, SReady, SClose };
	enum { Most = 5 };

	struct FAll
	{
		EStep Step = EStep::None; int32 Nr = -1, MyRev = 1, HisRev = 1, Pick = -1, Num = 1; bool bFirst = false, bHis = false, bUndo = true, bRuns = false, bNew = false; FString Id, Name, Word;
		double Since = 0, WordTill = 0, Held = 0, NextAsk = 0; uint64 Seen = 0, Opened = 0; TArray<FDsLot> Mine, His; TMap<int32, double> Asked;
	};
	static FAll& S() { static FAll X; return X; }
	static double Clock() { return FPlatformTime::Seconds(); }
	static void Tell(const FString& T, float For = 6) { S().Word = T; S().WordTill = Clock() + For; }
	static bool Confirmed() { return !Ds::Save.Deal.IsEmpty(); }

	static bool May(int32 C, int32 Id)
	{
		if (C == DsWeapon) return Ds::Wep.Contains(Id) && Id != 21800; if (C == DsRing) return Ds::Ring.Contains(Id);
		if (C == DsArmour) { static const TSet<int32> Not = { 199905, 199907, 299903, 299905, 299907, 399903, 399905, 399907, 499903, 499905, 499907 }; return Ds::Arm.Contains(Id) && !Not.Contains(Id); }
		const FDsGood* G = C == DsGoods ? Ds::Good.Find(Id) : nullptr; return G && G->F(TEXT("goods.isDrop")) != 0;
	}
	static bool Ammo(int32 C, int32 Id) { const FDsWep* W = C == DsWeapon ? Ds::Wep.Find(Id) : nullptr; return W && (W->Cat == 13 || W->Cat == 14); }
	static int32 Has(int32 C, int32 Id)
	{
		const FDsSave& V = Ds::Save; if (C == DsGoods) return V.Goods.FindRef(Id); int32 N = 0; for (const int32 X : C == DsWeapon ? V.Weps : C == DsArmour ? V.Arms : V.Rings) N += X == Id; return N;
	}
	static int32 Worn(int32 C, int32 Id)
	{
		const FDsSave& V = Ds::Save; int32 N = 0; if (C == DsWeapon && !Ammo(C, Id)) for (const int32 X : { V.R[0], V.R[1], V.L[0], V.L[1] }) N += X == Id; if (C == DsArmour) for (const int32 X : V.Arm) N += X == Id; if (C == DsRing) for (const int32 X : V.Ring) N += X == Id; return N;
	}
	static int32 Free(int32 C, int32 Id) { return FMath::Clamp(Has(C, Id) - Worn(C, Id), 0, 999); }
	static int32 Room(int32 C, int32 Id) { if (C == DsGoods) { const FDsGood* G = Ds::Good.Find(Id); return FMath::Max(0, (G ? FMath::Max(1, G->Max) : 99) - Has(C, Id)); } return Ammo(C, Id) ? FMath::Max(0, 99 - Has(C, Id)) : 99; }

	static void Drop(const FDsLot& L)
	{
		FDsSave& V = Ds::Save; if (L.Cat == DsGoods) { int32* N = V.Goods.Find(L.Id); if (N && (*N -= L.Num) <= 0) { V.Goods.Remove(L.Id); if (V.Belt.Remove(L.Id)) V.At = 0; } return; }
		TArray<int32>& B = L.Cat == DsWeapon ? V.Weps : L.Cat == DsArmour ? V.Arms : V.Rings; for (int32 i = 0; i < L.Num; ++i) B.RemoveSingle(L.Id); if (B.Contains(L.Id)) return;
		if (L.Cat == DsWeapon) { for (int32* X : { &V.R[0], &V.R[1], &V.L[0], &V.L[1], &V.CR, &V.CL }) if (*X == L.Id) *X = 0; V.Wear.Remove(L.Id); } else if (L.Cat == DsArmour) { for (int32& X : V.Arm) if (X == L.Id) X = 0; V.Wear.Remove(L.Id + 10000000); } else for (int32& X : V.Ring) if (X == L.Id) X = 0;
	}
	static void Add(const FDsLot& L) { if (L.Cat == DsArmour || L.Cat == DsRing) for (int32 i = 0; i < L.Num; ++i) Ds::Give(L.Cat, L.Id, 1); else if (L.Cat == DsWeapon && !Ammo(L.Cat, L.Id)) for (int32 i = 0; i < L.Num; ++i) Ds::Save.Weps.Add(L.Id); else Ds::Give(L.Cat, L.Id, L.Num); }

	static void Store(const FDsLot& L) { FDsSave& V = Ds::Save; if (L.Cat == DsGoods) { V.BoxGoods.FindOrAdd(L.Id) += L.Num; return; } TArray<int32>& B = L.Cat == DsWeapon ? V.BoxWeps : L.Cat == DsArmour ? V.BoxArms : V.BoxRings; for (int32 i = 0; i < L.Num; ++i) B.Add(L.Id); }
	static TArray<int32> Places(const TArray<FDsLot>& Give, const TArray<FDsLot>& Get, float* After = nullptr)
	{
		float B = Ds::Carried(); TArray<int32> R; for (const FDsLot& X : Give) B -= Ds::WeightOf(X.Cat, X.Id) * X.Num;
		for (const FDsLot& X : Get)
		{
			const float W = Ds::WeightOf(X.Cat, X.Id) * X.Num; int32 Fits = Room(X.Cat, X.Id); for (const FDsLot& Y : Give) if (Y.Cat == X.Cat && Y.Id == X.Id) Fits += Y.Num;
			if (X.Num <= Fits && (W <= 0 || B + W <= Ds::MaxItemBurden() + 0.01f)) { B += W; R.Add(0); continue; }
			const TPair<int32, int32>* L = X.Cat == DsGoods ? FDsPageData::Get().Good.Find(X.Id) : nullptr; R.Add(X.Cat == DsGoods && Ds::Save.BoxGoods.FindRef(X.Id) + X.Num > (L ? L->Value : 99) ? 2 : 1);
		}
		if (After) *After = B; return R;
	}

	static TArray<int32> Flat(const TArray<FDsLot>& L) { TArray<int32> R; for (const FDsLot& X : L) { R.Add(X.Cat); R.Add(X.Id); R.Add(X.Num); } return R; }
	static TArray<FDsLot> Lots(const TArray<int32>& R) { TArray<FDsLot> L; for (int32 i = 0; i + 2 < R.Num(); i += 3) { FDsLot X; X.Cat = R[i]; X.Id = R[i + 1]; X.Num = R[i + 2]; L.Add(X); } return L; }
	static TArray<TSharedPtr<FJsonValue>> Json(const TArray<FDsLot>& L) { TArray<TSharedPtr<FJsonValue>> R; for (const FDsLot& X : L) { TArray<TSharedPtr<FJsonValue>> T; for (const int32 V : { X.Cat, X.Id, X.Num }) T.Add(MakeShared<FJsonValueNumber>(V)); R.Add(MakeShared<FJsonValueArray>(T)); } return R; }

	static void Send(uint8 Sub, TFunctionRef<void(FDsPack&)> F, int32 To = -1) { FDsPack K; K.U8(Sub); F(K); DsOnline::Pass(To < 0 ? S().Nr : To, K); }
	static void Send(uint8 Sub, int32 To = -1) { Send(Sub, [](FDsPack&) {}, To); }
	static void SendOffer() { Send(SOffer, [](FDsPack& K) { K.U16(S().MyRev); K.U8(S().Mine.Num()); for (const FDsLot& X : S().Mine) { K.U8(X.Cat); K.U32(uint32(X.Id)); K.U16(X.Num); } }); }
	static void SendReady() { Send(SReady, [](FDsPack& K) { K.U16(S().MyRev); K.U16(S().HisRev); K.U8(Confirmed() && !S().bUndo); }); }

	static ADsGuest* Partner(UWorld* W) { return S().Nr < 0 ? nullptr : ::Cast<ADsGuest>(DsOnline::Player(W, S().Nr)); }
	static bool Close(const ADsPlayer* P, const ADsFighter* Q, float Cm) { const FVector D = P->GetActorLocation() - Q->GetActorLocation(); return D.Size2D() <= Cm && FMath::Abs(D.Z) <= 100; }
	static ADsGuest* Near(const ADsPlayer* P)
	{
		ADsGuest* B = nullptr; double D = 1e18; if (!DsOnline::Session()) return nullptr;
		if (S().Step == EStep::Called) if (ADsGuest* G = Partner(P->GetWorld()); G && !G->bDead && G->Side < 2 && Close(P, G, 200)) return G;
		for (int32 i = 0; i < 6; ++i) if (i != DsOnline::Mine()) if (ADsGuest* G = ::Cast<ADsGuest>(DsOnline::Player(P->GetWorld(), i))) if (!G->bDead && G->Side < 2 && Close(P, G, 100)) if (const double X = FVector::DistSquared(P->GetActorLocation(), G->GetActorLocation()); X < D) { D = X; B = G; }
		return B;
	}

	static void Undo() { FAll& A = S(); if (!Confirmed() || A.bUndo) return; A.bUndo = true; A.NextAsk = 0; }
	static void End(bool bTell) { FAll& A = S(); if (A.Step == EStep::None) return; if (bTell && A.Step != EStep::Called) Send(SClose); Undo(); A.Step = EStep::None; A.Nr = -1; A.Mine.Reset(); A.His.Reset(); A.bHis = false; A.Pick = -1; A.Id.Empty(); }
	static void Start(bool bFirst) { FAll& A = S(); A.Step = EStep::Open; A.bFirst = bFirst; A.MyRev = A.HisRev = 1; A.Mine.Reset(); A.His.Reset(); A.bHis = false; A.Pick = -1; A.Word.Empty(); A.Opened = GFrameCounter; UE_LOG(LogTemp, Display, TEXT("Ds: online: a trade is open")); }
	static void Changed() { FAll& A = S(); A.bHis = false; ++A.MyRev; SendOffer(); }

	static void Settle(bool bDone)
	{
		FAll& A = S(); if (!Confirmed()) return; const TArray<FDsLot> L = Lots(bDone ? Ds::Save.DealGet : Ds::Save.DealGive); const FString Was = Ds::Save.Deal;
		TArray<int32> To = bDone ? Places({}, L) : TArray<int32>(); To.SetNumZeroed(L.Num()); int32 Boxed = 0; for (const int32 X : To) Boxed += X != 0;
		DsOnline::Both([&L, &To] { for (int32 i = 0; i < L.Num(); ++i) if (To[i]) Store(L[i]); else Add(L[i]); FDsSave& V = Ds::Save; V.Deal.Empty(); V.DealGive.Reset(); V.DealGet.Reset(); });
		UE_LOG(LogTemp, Display, TEXT("Ds: online: trade %s, %d kinds of things %s, %d of them into the storage"), bDone ? TEXT("done") : TEXT("undone"), L.Num(), bDone ? TEXT("got") : TEXT("back"), Boxed); ADsPlayer* P = DsOnline::Self();
		if (!bDone) { if (A.Step == EStep::Open) SendReady(); return; }
		const FString Said = Boxed ? TEXT("The trade is done. What you cannot carry is in your storage.") : TEXT("The trade is done."); if (P) { for (int32 i = 0; i < L.Num(); ++i) if (!To[i]) P->Finds.Add({ L[i].Cat, L[i].Id, L[i].Num, 5.f }); P->Note = Said; P->NoteFor = Boxed ? 8 : 5; DsSound::Ui(P, TEXT("sys_itemget")); } Tell(Said, 8);
		if (A.Step == EStep::Open && Was.StartsWith(A.Id)) { A.Step = EStep::None; A.Nr = -1; A.Mine.Reset(); A.His.Reset(); A.Pick = -1; A.Id.Empty(); }
	}

	static void Heard(const FString& Id, const FString& R) { if (Id != Ds::Save.Deal) return; if (R == TEXT("done")) Settle(true); else if (R == TEXT("void")) { if (S().Step == EStep::Open && !S().bUndo) Tell(TEXT("The trade was not confirmed in time.")); Settle(false); } }
	static void Ask(const TCHAR* Path, const TSharedRef<FJsonObject>& O, bool bFirst)
	{
		const FString Id = Ds::Save.Deal; O->SetStringField(TEXT("id"), Id); S().bRuns = true; S().NextAsk = Clock() + 2.5;
		DsOnline::Ask(Path, O, [Id, bFirst](TSharedPtr<FJsonObject> J, int32 Code)
		{
			FAll& A = S(); A.bRuns = false; if (Id != Ds::Save.Deal) return; FString R; if (!J) { A.NextAsk = Clock() + 4; if (bFirst) A.bUndo = true; return; }
			if (J->TryGetStringField(TEXT("state"), R)) { Heard(Id, R); return; } FString E; J->TryGetStringField(TEXT("error"), E); UE_LOG(LogTemp, Display, TEXT("Ds: online: the server refuses the trade: %s"), *E); if (E == TEXT("invaded")) Tell(TEXT("You cannot trade while being invaded.")); if (bFirst) Settle(false); else A.NextAsk = Clock() + 30;
		});
	}

	static void Confirm(ADsPlayer* P)
	{
		FAll& A = S(); auto No = [P](const FString& T) { Tell(T); DsSound::Ui(P, TEXT("sys_failed")); }; if (A.Step != EStep::Open) return; if (Confirmed()) { if (!A.bUndo) { Undo(); SendReady(); DsSound::Ui(P, TEXT("sys_cancel")); } return; }
		if (!A.Mine.Num() && !A.His.Num()) { No(TEXT("Nothing has been put in yet.")); return; } if (Clock() < A.Held) { No(DsWords::Fill(TEXT("%s has just changed the offer. Look at it first."), { A.Name })); return; }
		for (const FDsLot& X : A.Mine) if (Free(X.Cat, X.Id) < X.Num) { No(TEXT("You no longer have what you offered.")); return; }
		const TArray<int32> To = Places(A.Mine, A.His); for (int32 i = 0; i < To.Num(); ++i) if (To[i] == 2) { No(DsWords::Fill(TEXT("No room for it, neither with you nor in your storage: %s"), { DsWords::Of(Ds::NameOf(A.His[i].Cat, A.His[i].Id)) })); return; }
		const FString Id = FString::Printf(TEXT("%s-%d-%d"), *A.Id, A.bFirst ? A.MyRev : A.HisRev, A.bFirst ? A.HisRev : A.MyRev); const TArray<FDsLot> Give = A.Mine, Get = A.His; A.bUndo = false; A.Word.Empty();
		DsOnline::Both([&Give, &Get, &Id] { for (const FDsLot& X : Give) Drop(X); FDsSave& V = Ds::Save; V.Deal = Id; V.DealGive = Flat(Give); V.DealGet = Flat(Get); }); SendReady(); DsSound::Ui(P, TEXT("sys_decide"));
		const TSharedRef<FJsonObject> O = MakeShared<FJsonObject>(); O->SetArrayField(TEXT("give"), Json(Give)); O->SetArrayField(TEXT("get"), Json(Get)); Ask(TEXT("/trade"), O, true); UE_LOG(LogTemp, Display, TEXT("Ds: online: trade confirmed, %d for %d"), Give.Num(), Get.Num());
	}

	bool Open() { return S().Step == EStep::Open; }
	void Leave() { End(true); }
	bool Back() { FAll& A = S(); if (A.Step == EStep::Open && A.Pick >= 0) { A.Pick = -1; return true; } if (A.Step != EStep::Open && A.Step != EStep::Asks) return false; End(true); return true; }
	void Told(const FString& Id, const FString& R) { Heard(Id, R); }

	void Press(ADsPlayer* P)
	{
		FAll& A = S(); if (A.Step == EStep::Asks) { End(true); DsSound::Ui(P, TEXT("sys_cancel")); return; } ADsGuest* G = Near(P); if (!G || A.Step == EStep::Open || DsOnline::Side() > 1) return;
		if (DsOnline::Invaded()) { Tell(TEXT("You cannot trade while being invaded.")); DsSound::Ui(P, TEXT("sys_failed")); return; } if (Confirmed()) { Tell(TEXT("The last trade is still being settled.")); DsSound::Ui(P, TEXT("sys_failed")); return; }
		const int32 Nr = DsOnline::NrOf(G); A.Name = G->Called; A.Since = Clock(); DsSound::Ui(P, TEXT("sys_decide")); if (A.Step == EStep::Called && A.Nr == Nr) { Send(SYes, [&A](FDsPack& K) { K.Str(A.Id); }); Start(false); return; }
		A.Step = EStep::Asks; A.Nr = Nr; A.Id = FGuid::NewGuid().ToString(EGuidFormats::Digits); A.Word.Empty(); Send(SAsk, [&A](FDsPack& K) { K.Str(A.Id); });
	}

	void Got(int32 From, FDsPack& K)
	{
		FAll& A = S(); ADsPlayer* P = DsOnline::Self(); const uint8 Sub = K.GU8(); if (!P || K.bBad) return; ADsGuest* G = ::Cast<ADsGuest>(DsOnline::Player(P->GetWorld(), From)); if (!G) return; const bool bHim = From == A.Nr && A.Step != EStep::None;
		if (Sub == SAsk)
		{
			const FString Id = K.GStr(40); if (K.bBad || Id.Len() != 32 || DsOnline::Invaded() || G->Side > 1 || Confirmed()) return; for (const TCHAR C : Id) if (!FChar::IsHexDigit(C)) return; double& T = A.Asked.FindOrAdd(From, -99); const bool bSoon = Clock() - T < 5; T = Clock();
			if (A.Step == EStep::Asks && bHim) { const bool bMine = DsOnline::Mine() < From; if (!bMine) A.Id = Id; Start(bMine); return; } if (A.Step == EStep::Asks || A.Step == EStep::Open || !Close(P, G, 200)) return;
			A.Step = EStep::Called; A.Nr = From; A.Name = G->Called; A.Id = Id; A.Since = Clock(); if (bSoon) return; P->Note = DsWords::Fill(TEXT("%s wants to trade with you. Open your inventory and choose Trade."), { A.Name }); P->NoteFor = 8; DsSound::Ui(P, TEXT("sys_info")); return;
		}
		if (!bHim) return;
		if (Sub == SYes) { if (A.Step == EStep::Asks && K.GStr(40) == A.Id) Start(true); }
		else if (Sub == SClose) { const bool bWas = A.Step == EStep::Open || A.Step == EStep::Asks; End(false); if (bWas) { Tell(DsWords::Fill(TEXT("%s has ended the trade."), { A.Name })); DsSound::Ui(P, TEXT("sys_cancel")); } }
		else if (Sub == SReady) { const int32 R = K.GU16(), M = K.GU16(); const bool b = K.GU8() != 0; if (A.Step == EStep::Open && !K.bBad) { A.bHis = b && R == A.HisRev && M == A.MyRev; if (A.bHis) DsSound::Ui(P, TEXT("sys_parameter")); } }
		else if (Sub == SOffer)
		{
			const int32 R = K.GU16(), N = K.GU8(); TArray<FDsLot> L; for (int32 i = 0; i < N && !K.bBad; ++i) { FDsLot X; X.Cat = K.GU8(); X.Id = int32(K.GU32()); X.Num = K.GU16(); if (X.Num < 1 || X.Num > 999 || !May(X.Cat, X.Id) || L.ContainsByPredicate([&X](const FDsLot& Y) { return Y.Cat == X.Cat && Y.Id == X.Id; })) { K.bBad = true; break; } L.Add(X); }
			if (A.Step != EStep::Open || R <= A.HisRev) return; if (K.bBad || N > Most) { End(true); Tell(TEXT("The trade cannot go on.")); return; } A.HisRev = R; A.His = MoveTemp(L); A.bHis = false; A.Held = Clock() + 1.5; if (Confirmed() && !A.bUndo) { Undo(); Tell(DsWords::Fill(TEXT("%s has changed the offer. Your confirmation is taken back."), { A.Name })); } DsSound::Ui(P, TEXT("sys_equip"));
		}
	}

	void Tick(UWorld* W, ADsPlayer* P, bool bServer)
	{
		FAll& A = S(); const double Now = Clock(); if (!P) return;
		if (A.Step != EStep::None)
		{
			const ADsGuest* G = Partner(W); const bool bSelf = A.Step != EStep::Called; FString Why; if (!DsOnline::Session() || !G || G->bDead) Why = DsWords::Fill(TEXT("%s is gone."), { A.Name }); else if (P->bDead) Why = TEXT("The trade is over."); else if (DsOnline::Invaded()) Why = TEXT("You are being invaded. The trade is over."); else if (!Close(P, G, 200)) Why = TEXT("You are too far apart.");
			else if (A.Step != EStep::Open && Now - A.Since > 45) Why = TEXT("No answer."); else if (bSelf && GFrameCounter > A.Seen + 5 && GFrameCounter > A.Opened + 5 && Now - A.Since > 0.5) Why = TEXT(" "); if (!Why.IsEmpty()) { UE_LOG(LogTemp, Display, TEXT("Ds: online: the trade ends: %s"), *Why); End(true); if (bSelf) Tell(Why); }
		}
		if (Confirmed() && bServer && !A.bRuns && Now > A.NextAsk) Ask(A.Step == EStep::Open && !A.bUndo ? TEXT("/traded") : TEXT("/untrade"), MakeShared<FJsonObject>(), false);
	}

	bool Is(const FString& W) { const FAll& A = S(); return W == TEXT("trade") ? A.Step == EStep::Open : W == TEXT("asked") ? A.Step == EStep::Called : W == TEXT("offer") ? A.HisRev > 1 : W == TEXT("yes") ? A.bHis : W == TEXT("settled") ? !Confirmed() : W == TEXT("apart") && A.Step == EStep::None; }
	FString State()
	{
		const FAll& A = S(); auto L = [](const TArray<FDsLot>& X) { FString T; for (const FDsLot& Y : X) T += FString::Printf(TEXT("%d:%d x%d "), Y.Cat, Y.Id, Y.Num); return T; }; const FDsSave& V = Ds::Save; int32 N = 0; for (const auto& X : V.Goods) N += X.Value;
		return FString::Printf(TEXT(" trade step %d with %d rev %d/%d mine [%s] his [%s] his yes %d deal '%s' undo %d word '%s' have %d goods %d weapons %d arms %d rings, burden %.1f of %.1f, box %d %d %d %d"), (int32)A.Step, A.Nr, A.MyRev, A.HisRev, *L(A.Mine), *L(A.His), A.bHis, *V.Deal.Right(8), A.bUndo, *A.Word, N, V.Weps.Num(), V.Arms.Num(), V.Rings.Num(), Ds::Carried(), Ds::MaxItemBurden(), V.BoxGoods.Num(), V.BoxWeps.Num(), V.BoxArms.Num(), V.BoxRings.Num());
	}
}

namespace DsTradeArt
{
	static FLinearColor Rgb(int32 R, int32 G, int32 B, float A = 1) { FLinearColor L(FColor(R, G, B)); L.A = A; return L; }
	static const FLinearColor Main = Rgb(238, 238, 236), Warm = Rgb(200, 184, 122), Dim = Rgb(176, 176, 172), Dark = Rgb(90, 90, 88), Thin = Rgb(255, 255, 255, 0.26f), Teal = Rgb(62, 140, 126);
}

void UDsMenu::Fit(const FString& T, float X, float Cy, float Em, float W, const FLinearColor& Col, int32 Align) { const float Wd = Width(T, Em); Text(T, X, Cy, Wd > W ? Em * W / Wd : Em, Col, Align); }

void UDsMenu::TradeButton()
{
	using namespace DsTradeArt; using namespace DsTrade; auto& D = DsTrade::S(); if (!Pl) return; if (bOpen) D.Seen = GFrameCounter; const bool bWord = Clock() < D.WordTill && !D.Word.IsEmpty(); const ADsGuest* G = DsOnline::Side() > 1 ? nullptr : Near(Pl); if (bWord && (!G || D.Step == EStep::None)) { Fit(D.Word, 2010, 560, 40, 780, Warm, 1); }
	if (!G && D.Step != EStep::Asks) return; const bool bFoes = DsOnline::Invaded(); const FString T = D.Step == EStep::Asks ? DsWords::Fill(TEXT("Waiting for %s"), { D.Name }) : D.Step == EStep::Called ? DsWords::Fill(TEXT("%s wants to trade"), { D.Name }) : bFoes ? FString(TEXT("No trading while being invaded")) : DsWords::Fill(TEXT("Trade with %s"), { G->Called });
	const float X = 1620, Y = 445, W = 780, H = 84; const bool bOn = !CmdId && Over(X, Y, W, H); Rect(X, Y, W, H, Rgb(6, 34, 29, bOn ? 0.95f : 0.7f)); const FLinearColor Ed = bFoes ? Dark : D.Step == EStep::Called ? Warm : Teal; Rect(X, Y, W, 3, Ed); Rect(X, Y + H - 3, W, 3, Ed); Rect(X, Y, 3, H, Ed); Rect(X + W - 3, Y, 3, H, Ed);
	Key(TEXT("T"), DsPad::EBtn::L3, X + 50, Y + H / 2, 56); Fit(T, X + 100, Y + H / 2, 44, W - 125, bFoes ? Dim : Main, 0); if (bOpen && !CmdId && (Hit({ EKeys::T, EKeys::Gamepad_LeftThumbstick }) || (bClick && bOn))) { Press(Pl); bClick = false; }
}

void UDsMenu::DrawTrade()
{
	using namespace DsTradeArt; using namespace DsTrade; auto& D = DsTrade::S(); FDsSave& V = Ds::Save; if (bOpen) D.Seen = GFrameCounter; const bool bNew = GFrameCounter <= D.Opened + 1, bSure = Confirmed() && !D.bUndo, bGoes = Confirmed() && D.bUndo; if (Cat > 6) Cat = 0; const int32 Vis = 9;
	static const TCHAR* Ic[7] = { TEXT("Items"), TEXT("Upgrades"), TEXT("KeyItems"), TEXT("Weapons"), TEXT("Ammo"), TEXT("Armor"), TEXT("Rings") };
	BuildList(); TArray<TPair<int32, int32>> L; for (const auto& X : List) L.AddUnique(X); const bool bKeys = bOpen && !bNew && D.Pick < 0; bool bUse = false; int32 Off = -1; const int32 Was = Sel, WasCat = Cat;
	if (bKeys)
	{
		if (Hit({ EKeys::Left, EKeys::A, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_LeftShoulder })) Cat = (Cat + 6) % 7; if (Hit({ EKeys::Right, EKeys::D, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_RightShoulder })) Cat = (Cat + 1) % 7; for (int32 I = 0; I < 7; ++I) if (bClick && Over(180 + 176.f * I, 330, 160, 150)) Cat = I;
		if (Cat != WasCat) { Sel = Top = 0; BuildList(); L.Reset(); for (const auto& X : List) L.AddUnique(X); }
		Sel += (int32)Hit({ EKeys::S, EKeys::Down, EKeys::Gamepad_DPad_Down, EKeys::MouseScrollDown }) - (int32)Hit({ EKeys::W, EKeys::Up, EKeys::Gamepad_DPad_Up, EKeys::MouseScrollUp }); bUse = Hit({ EKeys::E, EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom });
	}
	Sel = FMath::Clamp(Sel, 0, FMath::Max(0, L.Num() - 1)); Top = FMath::Clamp(Top, FMath::Max(0, Sel - Vis + 1), Sel); if (bKeys) for (int32 I = Top; I < FMath::Min(L.Num(), Top + Vis); ++I) if (Over(150, 510 + 150.f * (I - Top), 1300, 150)) { if (bMoved || bClick) Sel = I; bUse |= bClick; }

	Band(); Head(TEXT("Trade")); Rect(150, 500, 1300, 1366, FLinearColor(0, 0, 0, 0.6f)); for (int32 I = 0; I < 7; ++I) ImgC(*(FString(TEXT("InvTab_")) + Ic[I] + (I == Cat ? TEXT("_Selected") : TEXT("_Unselected"))), 260 + 176.f * I, 405);
	auto Offered = [&D](int32 K, int32 Id) { return D.Mine.IndexOfByPredicate([K, Id](const FDsLot& X) { return X.Cat == K && X.Id == Id; }); };
	for (int32 I = Top; I < FMath::Min(L.Num(), Top + Vis); ++I)
	{
		const int32 K = L[I].Key, Id = L[I].Value, N = Free(K, Id), In = Offered(K, Id); const float Y = 510 + 150.f * (I - Top); const bool bCan = May(K, Id); if (I == Sel) { Rect(155, Y + 3, 1290, 144, Rgb(6, 54, 46, 0.75f)); Rect(155, Y + 3, 1290, 3, Teal); Rect(155, Y + 144, 1290, 3, Teal); }
		SlotBox({ K, Id, 0, 170, Y + 10, 114, 130, FString() }, false); Fit(DsWords::Of(NameFor(K, Id)), 320, Y + 50, 46, 1100, bCan && N ? Main : Dark, 0);
		Text(In >= 0 ? DsWords::Fill(TEXT("Offered: %d of %d"), { FString::FromInt(D.Mine[In].Num), FString::FromInt(Confirmed() ? N + D.Mine[In].Num : N) }) : !bCan ? FString(TEXT("Cannot be traded")) : !N && Has(K, Id) ? FString(TEXT("Take it off first")) : DsWords::Fill(TEXT("You have %d"), { FString::FromInt(N) }), 320, Y + 106, 42, In >= 0 ? Warm : Dim); if (I != Sel) Rect(160, Y + 148, 1280, 2, Rgb(255, 255, 255, 0.07f));
	}
	if (!L.Num()) Text(TEXT("Nothing here"), 800, 600, 46, Dim, 1); if (L.Num() > Vis) { const float H = 1340.f, Q = H * Vis / L.Num(); Rect(1462, 510, 8, H, Rgb(60, 60, 58)); Rect(1460, 510 + (H - Q) * Top / (L.Num() - Vis), 12, Q, Warm); }

	float After = 0; const TArray<int32> To = Places(Confirmed() ? TArray<FDsLot>() : D.Mine, D.His, &After); const bool bBox = To.ContainsByPredicate([](int32 X) { return X != 0; });
	for (int32 Sd = 0; Sd < 2; ++Sd)
	{
		const float X = Sd ? 2660 : 1560, W = 1030; const TArray<FDsLot>& B = Sd ? D.His : D.Mine; Fit(Sd ? DsWords::Fill(TEXT("%s gives"), { D.Name }) : FString(TEXT("You give")), X, 380, 53, W, Warm, 0); Underline(X - 20, 424, W, Thin); Rect(X - 20, 450, W + 20, 960, FLinearColor(0, 0, 0, 0.6f));
		for (int32 I = 0; I < Most; ++I)
		{
			const float Y = 460 + 190.f * I; const bool bHas = B.IsValidIndex(I); const bool bOn = !Sd && bHas && Over(X - 20, Y, W + 20, 190); if (bOn) Rect(X - 15, Y + 3, W + 10, 184, Rgb(6, 54, 46, 0.5f)); if (bOn && bKeys && bClick) Off = I;
			SlotBox({ bHas ? B[I].Cat : (int32)DsNone, bHas ? B[I].Id : 0, 0, X, Y + 12, 146, 166, FString() }, false); if (!bHas) continue; Fit(DsWords::Of(NameFor(B[I].Cat, B[I].Id)), X + 180, Y + 66, 46, W - 200, Main, 0); Text(FString::Printf(TEXT("x %d"), B[I].Num), X + 180, Y + 126, 42, Warm); if (Sd && To[I]) Fit(To[I] == 1 ? TEXT("goes to your storage") : TEXT("no room for it"), X + 320, Y + 126, 42, W - 340, Main, 0);
		}
		const bool bYes = Sd ? D.bHis : bSure; Text(bYes ? TEXT("Confirmed") : TEXT("Not confirmed yet"), X + W / 2, 1470, 46, bYes ? Rgb(120, 200, 130) : Dim, 1);
	}
	const float Bx = 2210, By = 1550, Bw = 820, Bh = 110; const bool bAny = D.Mine.Num() || D.His.Num(), bOver = Over(Bx, By, Bw, Bh); Rect(Bx, By, Bw, Bh, Rgb(6, 34, 29, bOver ? 0.95f : 0.7f)); const FLinearColor Ed = bAny ? Teal : Dark; Rect(Bx, By, Bw, 3, Ed); Rect(Bx, By + Bh - 3, Bw, 3, Ed); Rect(Bx, By, 3, Bh, Ed); Rect(Bx + Bw - 3, By, 3, Bh, Ed);
	Key(TEXT("F"), DsPad::EBtn::Triangle, Bx + 70, By + Bh / 2, 64); Text(bGoes ? TEXT("One moment") : bSure ? TEXT("Take it back") : TEXT("Confirm the trade"), Bx + Bw / 2 + 30, By + Bh / 2, 50, bAny ? Main : Dark, 1);
	if (Clock() < D.WordTill) Fit(D.Word, 2620, 1735, 44, 2000, Warm, 1); else if (bSure) Fit(DsWords::Fill(TEXT("Waiting for %s to confirm"), { D.Name }), 2620, 1735, 44, 2000, Main, 1); Text(TEXT("Both of you have to confirm. Any change takes both confirmations back."), 2620, 1825, 44, Dim, 1); Fit(DsWords::Fill(TEXT("Item Burden after the trade: %.1f / %.1f%s"), { FString::Printf(TEXT("%.1f"), After), FString::Printf(TEXT("%.1f"), Ds::MaxItemBurden()), bBox ? DsWords::Of(TEXT(". What you cannot carry goes to your storage.")) : FString() }), 2620, 1905, 44, 2000, bBox ? Warm : Dim, 1);
	Legend({ { TEXT("E"), TEXT("Offer / Take back") }, { TEXT("F"), TEXT("Confirm") }, { TEXT("space"), TEXT("End the trade") } });

	if (D.Pick >= 0 && L.IsValidIndex(D.Pick))
	{
		const int32 K = L[D.Pick].Key, Id = L[D.Pick].Value, N = Free(K, Id); Rect(0, 0, 3840, 2160, FLinearColor(0, 0, 0, 0.75f)); Popup(1280, 790, 1280, 560); Fit(DsWords::Of(NameFor(K, Id)), 1920, 900, 53, 1100, Main, 1); Underline(1500, 950, 840, Thin); Counter(D.Num, N, 1040, D.bNew); Key(TEXT("E"), 1700, 1220, 60); Text(TEXT("Offer"), 1750, 1220, 50, Main); Key(TEXT("space"), 2010, 1220, 60); Text(TEXT("Cancel"), 2060, 1220, 50, Main);
		const bool bGo = bOpen && !D.bNew && (Hit({ EKeys::E, EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom }) || (bClick && Over(1650, 1170, 330, 100))), bNo = bOpen && !D.bNew && bClick && Over(1970, 1170, 330, 100); D.bNew = false; if (bNo) { D.Pick = -1; DsSound::Ui(PC, TEXT("sys_cancel")); } if (!bGo) return;
		D.Pick = -1; if (N < 1 || Confirmed() || D.Mine.Num() >= Most) return; FDsLot X; X.Cat = K; X.Id = Id; X.Num = FMath::Clamp(D.Num, 1, N); D.Mine.Add(X); Changed(); DsSound::Ui(PC, TEXT("sys_equip")); return;
	}
	if (!bKeys) return; if (Was != Sel || Cat != WasCat) DsSound::Ui(PC, TEXT("sys_cursor")); if (Hit({ EKeys::F, EKeys::Gamepad_FaceButton_Top }) || (bClick && bOver)) { Confirm(Pl); return; }
	if (bUse && L.IsValidIndex(Sel)) { Off = Offered(L[Sel].Key, L[Sel].Value); if (Off < 0) { const int32 K = L[Sel].Key, Id = L[Sel].Value, N = Free(K, Id); if (Confirmed()) { Tell(TEXT("Take your confirmation back first.")); DsSound::Ui(PC, TEXT("sys_failed")); } else if (!May(K, Id) || !N) DsSound::Ui(PC, TEXT("sys_failed")); else if (D.Mine.Num() >= Most) { Tell(TEXT("Five different things at most.")); DsSound::Ui(PC, TEXT("sys_failed")); } else if (N > 1) { D.Pick = Sel; D.Num = 1; D.bNew = true; DsSound::Ui(PC, TEXT("sys_small_window_open")); } else { FDsLot X; X.Cat = K; X.Id = Id; X.Num = 1; D.Mine.Add(X); Changed(); DsSound::Ui(PC, TEXT("sys_equip")); } return; } }
	if (Off >= 0) { if (Confirmed()) { Tell(TEXT("Take your confirmation back first.")); DsSound::Ui(PC, TEXT("sys_failed")); return; } D.Mine.RemoveAt(Off); Changed(); DsSound::Ui(PC, TEXT("sys_cancel")); }
}
