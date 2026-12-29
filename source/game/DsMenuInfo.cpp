#include "DsMenu.h"
#include "DsMagic.h"
#include "DsPages.h"
#include "DsPlayer.h"
#include "DsWhere.h"
#include "DsWords.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "HAL/IConsoleManager.h"

namespace DsInfo
{
	static FLinearColor Rgb(int32 R, int32 G, int32 B, float A = 1) { FLinearColor L(FColor(R, G, B)); L.A = A; return L; }
	static FLinearColor Lin(float R, float G, float B, float A = 1) { return FLinearColor(R, G, B, A); }

	static const FLinearColor Main = Rgb(238, 238, 236), Warm = Rgb(200, 184, 122), Under = Rgb(122, 108, 60), Low = Rgb(210, 62, 62), Words = Rgb(196, 182, 112), Thin = Rgb(255, 255, 255, 0.26f), Edge = Rgb(120, 122, 120), Demon = Lin(0.026f, 0.018f, 0.048f);

	static const TCHAR* const Kind[4] = { TEXT("StatIcon_Damage_Normal"), TEXT("StatIcon_Damage_Blunt"), TEXT("StatIcon_Damage_Slash"), TEXT("StatIcon_Damage_Pierce") };
	static const TCHAR* const KindName[4] = { DSW(64190C35), DSW(0E343465), DSW(E7EEC8EB), DSW(8CF20A4A) };
	static const TCHAR* const Strike[3] = { TEXT("StatIcon_Attack_Physical"), TEXT("StatIcon_Attack_Magic"), TEXT("StatIcon_Attack_Fire") };
	static const TCHAR* const Four[4] = { TEXT("StatIcon_Strength"), TEXT("StatIcon_Dexterity"), TEXT("StatIcon_Magic"), TEXT("StatIcon_Faith") };

	static const FDsPageData::FInfo& Say(int32 Id) { static const FDsPageData::FInfo None; const FDsPageData::FInfo* I = FDsPageData::Get().Say.Find(Id); return I ? *I : None; }
	static bool Ammo(const FDsWep& W) { return W.Cat == 13 || W.Cat == 14; }
	static int32 Stat(int32 I) { return Ds::Save.Stat[I == 0 ? DsStr : I == 1 ? DsDex : I == 2 ? DsMag : DsFai]; }

	static bool Whole(int32 K, int32 Id, int32& Now, int32& Max)
	{
		const FDsPageData& D = FDsPageData::Get(); Max = 0; if (K == DsWeapon) { const FDsPageData::FWep* W = D.Wep.Find(Id); Max = W ? W->Dur : 0; } else if (K == DsArmour) { const TPair<int32, int32>* A = D.Arm.Find(Id); Max = A ? A->Key : 0; }
		const int32* L = Ds::Save.Wear.Find(K == DsArmour ? Id + 10000000 : Id); Now = Max - (L ? FMath::Clamp(*L, 0, Max) : 0); return Max > 0;
	}

	static FVector Dealt(const FDsWep& W)
	{
		FVector O = Ds::Rating(W); if (W.Cat != 10 && W.Cat != 11) return O; TArray<int32> L; for (int32 X : Ds::Save.Weps) if (const FDsWep* A = Ds::Wep.Find(X)) if (A->Cat == W.Cat + 3 && L.Num() < 2) L.AddUnique(X);
		double Best = -1; for (int32 X : L) { FDsWep Q = W; const FDsWep& A = Ds::Wep[X]; Q.Phys += A.Phys; Q.Mag += A.Mag; Q.Fire += A.Fire; const FVector R = Ds::Rating(Q); if (R.X + R.Y + R.Z > Best) { Best = R.X + R.Y + R.Z; O = R; } } return O;
	}

	static FString Signed(double V) { const int32 N = V < 0 ? -FMath::FloorToInt32(0.5 - V) : FMath::FloorToInt32(V + 0.5); return FString::Printf(TEXT("%s%d"), N < 0 ? TEXT("-") : TEXT("+"), FMath::Abs(N)); }

	static FString Letter(float C) { return C > 140 ? TEXT("S") : C > 100 ? TEXT("A") : C > 80 ? TEXT("B") : C > 50 ? TEXT("C") : C > 20 ? TEXT("D") : C > 0 ? TEXT("E") : TEXT("-"); }

	static TPair<int32, int32> SoulOf(int32 Spell) { for (const FDsSale& S : Ds::Shop) if (S.Id == Spell) if (const TArray<TPair<int32, int32>>* L = FDsPageData::Get().Sale.Find(S.Row)) if (L->Num()) return (*L)[0]; return { 0, 0 }; }

	static FDsFilm& Reel() { static FDsFilm* R = new FDsFilm; return *R; }
}

void FDsFilm::Off() { if (Player.IsValid()) Player->CloseUrl(); Player.Reset(); Screen.Reset(); Running.Empty(); }
void FDsFilm::Draw(UDsMenu* M, const FString& File, float X, float Y, float W, float H)
{
	Seen = GFrameCounter;
	if (File != Running)
	{
		Off(); Running = File;
		if (!File.IsEmpty()) { Player.Reset(NewObject<UBinkMediaPlayer>()); Screen.Reset(NewObject<UBinkMediaTexture>()); const bool bOk = Player->OpenUrl(DsWhere::Film(File)); Screen->SetMediaPlayer(Player.Get()); Screen->UpdateResource(); Player->SetLooping(true); Player->Play(); if (!bOk) { UE_LOG(LogTemp, Warning, TEXT("Ds: film %s does not open"), *File); } }
	}
	M->Rect(X, Y, W, H, FLinearColor(0, 0, 0, 1)); if (Screen.IsValid() && Screen->GetResource()) { FCanvasTileItem I(FVector2D(M->Ox + X * M->U, M->Oy + Y * M->U), Screen->GetResource(), FVector2D(W, H) * M->U, FLinearColor(1, 1, 1, M->A)); I.BlendMode = SE_BLEND_Opaque; M->C->DrawItem(I); }
}
FDsFilm& UDsMenu::Reel() { return DsInfo::Reel(); }
void UDsMenu::ReelIdle() { FDsFilm& R = DsInfo::Reel(); if (!R.Running.IsEmpty() && GFrameCounter > R.Seen + 1) R.Off(); }

FString UDsMenu::NameFor(int32 K, int32 Id) { if (K != DsNone) return Ds::NameOf(K, Id); const DsMagic::FSpell* S = DsMagic::Find(Id); return !S ? FString() : DsWords::Foreign() ? DsWords::Of(S->Name) : S->Name; }
UTexture2D* UDsMenu::PicFor(int32 K, int32 Id) const
{
	if (Id <= 0) return nullptr; if (K != DsNone) return Files->Pic(Ds::ImgOf(K, Id)); const FDsPageData::FSpell* S = FDsPageData::Get().Spell.Find(Id); return S ? Files->Pic(S->Film.RightChop(6)) : nullptr;
}

void UDsMenu::Dots(int32 N, int32 At, float Cx, float Cy) { for (int32 I = 0; I < N; ++I) ImgC(I == At ? TEXT("StatPageIndicator_Selected") : TEXT("StatPageIndicator"), Cx + 30 * (I - (N - 1) / 2.f), Cy, I == At ? FLinearColor::White : DsInfo::Rgb(120, 120, 122)); }

void UDsMenu::Marks(int32 K, int32 Id, float X, float Y, float W, float H)
{
	int32 Now = 0, Max = 0; const FString Pre = W > 200 ? TEXT("Slot_EqSlot_") : TEXT("Slot_EqSlot_Small_"); if (DsInfo::Whole(K, Id, Now, Max) && Now * 10 <= Max * 3) Img(*(Pre + (Now > 0 ? TEXT("Damaged") : TEXT("Broken"))), X + W - 72, Y + H - 72, 68, 68);
	const FDsWep* P = K == DsWeapon ? Ds::Wep.Find(Id) : nullptr; if (!P) return; for (int32 I = 0; I < 4; ++I) if (DsInfo::Stat(I) < P->R[I]) { Img(*(Pre + TEXT("StatLimited")), X + W - 72, Y + 4, 68, 68); return; }
}

void UDsMenu::RowStats(int32 K, int32 Id, float Y)
{
	using namespace DsInfo; const float Cy = Y + 160; float X = 694; auto Pair = [this, &X, Cy](const TCHAR* Icon, float V, const FLinearColor& Col) { ImgC(Icon, X + 33, Cy); Text(FString::FromInt(FMath::RoundToInt(V)), X + 75, Cy + 3, 44, Col); X += 195; };
	auto Wear = [this, &X, &Pair, Cy, K, Id] { int32 Now = 0, Max = 0; if (!Whole(K, Id, Now, Max)) return; const float At = X; Pair(TEXT("StatIcon_Durability"), Now, Now * 10 <= Max * 3 ? Low : Main); Text(TEXT("/"), At + 166, Cy + 3, 44, Main, 1); Text(FString::FromInt(Max), At + 190, Cy + 3, 44, Main); };
	if (K == DsWeapon)
	{
		const FDsWep* W = Ds::Wep.Find(Id); if (!W) return; const int32 T = Say(Id).Types; float L = 458; for (int32 I = 0; I < 4; ++I) if (T & (1 << I)) { ImgC(Kind[I], L + 33, Cy); L += 65; }
		Pair(Strike[0], W->Phys, Main); Pair(Strike[1], W->Mag, Main); Pair(Strike[2], W->Fire, Main); if (!Ammo(*W)) { Pair(TEXT("StatIcon_Reduction_Physical"), W->GP, Main); Wear(); } return;
	}
	if (K == DsArmour)
	{
		const FDsArm* Ar = Ds::Arm.Find(Id); if (!Ar) return; ImgC(Ar->Sex == 1 ? TEXT("StatIcon_Gender_Male") : Ar->Sex == 2 ? TEXT("StatIcon_Gender_Female") : TEXT("StatIcon_Gender_Unisex"), 491, Cy);
		Pair(TEXT("StatIcon_Defense_Physical"), Ar->Phys, Main); Pair(TEXT("StatIcon_Defense_Magic"), Ar->Mag, Main); Pair(TEXT("StatIcon_Defense_Fire"), Ar->Fire, Main); Wear(); return;
	}
	FString T; const FDsPageData::FSpell* S = nullptr; if (K == DsNone) { S = FDsPageData::Get().Spell.Find(Id); T = S ? S->Info : FString(); } else if (K == DsGoods) { const FDsGood* G = Ds::Good.Find(Id); T = G ? G->Info : FString(); } else { const FDsRing* R = Ds::Ring.Find(Id); T = R ? R->Info : FString(); }
	const float Room = K == DsNone ? 1430 : 1600; while (T.Len() > 6 && Width(T, 49.5f) > Room) T = T.LeftChop(5) + TEXT(".."); Text(T, 458, Y + 158, 49.5f, Words); const DsMagic::FSpell* Q = K == DsNone ? DsMagic::Find(Id) : nullptr; if (!Q) return;
	ImgC(TEXT("StatIcon_MP_Cost"), 1946, Cy); Text(FString::FromInt(FMath::RoundToInt(DsMagic::Cost(Id))), 2087, Cy + 3, 44, Main, 2); ImgC(Q->bMiracle ? TEXT("StatIcon_Memory_Miracle") : TEXT("StatIcon_Memory_Spell"), 2210, Cy); Text(FString::FromInt(Q->Slots), 2351, Cy + 3, 44, Main, 2);
}

int32 UDsMenu::InfoAt(int32 No, int32 K, int32 Id) { return No <= 0 || Id <= 0 ? 0 : No == 1 && ((K == DsWeapon && Ds::Wep.Contains(Id)) || (K == DsArmour && Ds::Arm.Contains(Id))) ? 1 : 2; }
int32 UDsMenu::InfoNext(int32 No, int32 K, int32 Id) { const int32 Now = InfoAt(No, K, Id); return Now == 0 ? InfoAt(1, K, Id) : Now == 1 ? 2 : 0; }

void UDsMenu::ListFrame(float Y0)
{
	const float X = 214, R = 2407, B = Y0 + 1393; const FLinearColor& Fr = DsInfo::Edge; Img(TEXT("InvFrame_UL"), X, Y0, 42, 42, Fr); Img(TEXT("InvFrame_Top"), X + 42, Y0, R - X - 84, 42, Fr); Img(TEXT("InvFrame_UR"), R - 42, Y0, 42, 42, Fr); Img(TEXT("InvFrame_L"), X, Y0 + 42, 42, B - Y0 - 140, Fr); Img(TEXT("InvFrame_R"), R - 42, Y0 + 42, 42, B - Y0 - 140, Fr);
	Img(TEXT("InvFrame_Footer_LL"), X - 11, B - 98, 98, 98, Fr); Img(TEXT("InvFrame_Footer_Bottom"), X + 87, B - 98, R - X - 174, 98, Fr); Img(TEXT("InvFrame_Footer_LR"), R - 87, B - 98, 98, 98, Fr);
}
void UDsMenu::InfoPage(int32 K, int32 Id, int32 No, float Y0)
{
	using namespace DsInfo; No = InfoAt(No, K, Id); if (!No) return; const float D = Y0 - 582, X = 418, R = 2407, B = Y0 + 1389; const FDsWep* W = K == DsWeapon ? Ds::Wep.Find(Id) : nullptr; const FDsArm* Ar = K == DsArmour ? Ds::Arm.Find(Id) : nullptr;

	Rect(X + 4, Y0 + 8, R - X - 12, B - Y0 - 16, FLinearColor(0, 0, 0, 1)); Tile(Files->UiTex(TEXT("menu/Tex_InvFill_BG_Tile")), X + 4, Y0 + 8, R - X - 12, B - Y0 - 16, Lin(0.042f, 0.042f, 0.042f), SE_BLEND_Additive, FVector2D((X - 214) / 2193, 0), FVector2D(1, 1));
	const FLinearColor S = Lin(0.013f, 0.013f, 0.013f); Img(TEXT("InvFill_Overlay_UL"), X + 8, Y0 + 8, 72, 72, S); Img(TEXT("InvFill_Overlay_L"), X + 8, Y0 + 80, 72, B - Y0 - 160, S); Img(TEXT("InvFill_Overlay_LL"), X + 8, B - 80, 72, 72, S);
	Img(TEXT("InvFrame_UL"), X, Y0, 42, 42, Edge); Img(TEXT("InvFrame_Top"), X + 42, Y0, R - X - 84, 42, Edge); Img(TEXT("InvFrame_L"), X, Y0 + 42, 42, B - Y0 - 84, Edge); Img(TEXT("InvFrame_LL"), X, B - 42, 42, 42, Edge); Img(TEXT("InvFrame_Bottom"), X + 42, B - 42, R - X - 84, 42, Edge); ListFrame(Y0);

	Text(NameFor(K, Id), 458, 651 + D, 53, Main); Underline(448, 692 + D, 1896, Lin(0.143f, 0.131f, 0.131f));
	if (No == 1 && W && !Say(Id).Kind.IsEmpty()) Text(Say(Id).Kind, 2354, 657 + D, 37, Lin(0.127f, 0.127f, 0.127f), 2);
	const float L0 = 464, L1 = 1372, R0 = 1452, R1 = 2360; auto Wear = [this, K, Id, R0, R1, D](float Cy) { int32 Now = 0, Max = 0; if (!Whole(K, Id, Now, Max)) return false; Row(TEXT("StatIcon_Durability"), DSW(84B67D1E), FString::FromInt(Max), R0, R1, Cy + D); Text(TEXT("/"), R1 - 199, Cy + D, 44, Main, 1); Text(FString::FromInt(Now), R1 - 239, Cy + D, 44, Now * 10 <= Max * 3 ? Low : Main, 2); return true; };
	auto Small = [this, D](const TCHAR* T, float Right, float Cy) { Text(T, Right, Cy + 5 + D, 35, Under, 2); };

	auto Fours = [this, D](const TCHAR* T, float Cy, const TCHAR* const* Icons, const FString* V, const FLinearColor* Cols, int32 N) { Heading(T, 470, Cy + D, Cy + 33 + D, 1600); for (int32 I = 0; I < N; ++I) { ImgC(Icons[I], 503 + 375.f * I, Cy + 86 + D); Text(V[I], 555 + 375.f * I, Cy + 89 + D, 44, Cols ? Cols[I] : Main); } };
	if (No == 1 && W)
	{
		const FDsPageData::FInfo& I = Say(Id); float Cy = 738; for (int32 T = 0; T < 4; ++T) if (I.Types & (1 << T)) { Row(Kind[T], KindName[T], FString(), L0, L1, Cy + D); Cy += 86; }
		const FString Wt = FString::Printf(TEXT("%.1f"), W->Wt); const bool bAmmo = Ammo(*W); if (bAmmo || !Wear(738)) Row(TEXT("StatIcon_Weight"), DSW(4BCC2871), Wt, R0, R1, 738 + D); else Row(TEXT("StatIcon_Weight"), DSW(4BCC2871), Wt, R0, R1, 824 + D);
		Heading(DSW(1E854838), L0 + 6, 896 + D, 929 + D, 825); const float Base[3] = { W->Phys, W->Mag, W->Fire }; const FVector T = Dealt(*W); const double Full[3] = { T.X, T.Y, T.Z }; static const TCHAR* const N[3] = { DSW(3C95EA03), DSW(132C4558), DSW(3B2DBF52) }; Cy = 987;
		auto Two = [this, L0, L1, D](const TCHAR* Icon, const TCHAR* Name, const FString& P, const FString& Q, float At) { Row(Icon, Name, FString(), L0, L1, At + D); Text(P, L1 - 180, At + D, 49.5f, Main, 2); Text(Q, L1, At + D, 49.5f, Main, 2); };
		if (bAmmo) { for (int32 J = 0; J < 3; ++J) Row(Strike[J], N[J], FString::FromInt(FMath::RoundToInt(Base[J])), L0, L1, Cy + 86 * J + D); }
		else
		{
			Small(DSW(20CFFFB9), L1, 896); const TCHAR* const None = TEXT("--");
			if (W->Cat == 10 || W->Cat == 11) { Two(TEXT("StatIcon_Range"), DSW(3A38F5CA), FString::FromInt((50 * (100 + I.Far)) / 100), None, Cy); Cy += 86; }
			else if (W->bMiracle) { Two(TEXT("StatIcon_Spell_Miracle_Assist"), DSW(6AB43E6A), FString::FromInt((int32)(100 * Ds::Grip(*W, 3))), None, Cy); Cy += 86; } else if (W->bMagic) { Two(TEXT("StatIcon_Spell_Miracle_Assist"), DSW(EBFEEB85), FString::FromInt((int32)(100 * Ds::Grip(*W, 2))), None, Cy); Cy += 86; }
			for (int32 J = 0; J < 3; ++J) Two(Strike[J], N[J], FString::FromInt(FMath::RoundToInt(Base[J])), Signed(Full[J] - Base[J]), Cy + 86 * J);
			Heading(DSW(DCC69F2B), R0 + 6, 896 + D, 929 + D, 825); Small(TEXT("%"), R1, 896); static const TCHAR* const Cut[4] = { TEXT("StatIcon_Reduction_Physical"), TEXT("StatIcon_Reduction_Magic"), TEXT("StatIcon_Reduction_Fire"), TEXT("StatIcon_Reduction_GuardBreak") }; static const TCHAR* const CutName[4] = { DSW(6F6A2DDE), DSW(B59B76F9), DSW(DFC287CD), DSW(E28E6B9C) };
			const float Stops[4] = { W->GP, W->GM, W->GF, W->GS }; for (int32 J = 0; J < 4; ++J) Row(Cut[J], CutName[J], FString::FromInt(FMath::RoundToInt(Stops[J])), R0, R1, 987 + 86 * J + D);
		}
		static const TCHAR* const Fx[4] = { TEXT("StatIcon_SpecEffect_Bleed"), TEXT("StatIcon_SpecEffect_Poison"), TEXT("StatIcon_SpecEffect_Plague"), TEXT("StatIcon_SpecEffect_CritStrike") }; const FString Fv[4] = { FString::FromInt(I.Bleed), FString::FromInt(I.Poison), FString::FromInt(I.Plague), FString::FromInt(I.Crit) }; Fours(DSW(BF0A8032), 1336, Fx, Fv, nullptr, 4);
		if (!bAmmo)
		{
			FString Lt[4], Rq[4]; FLinearColor Rc[4]; for (int32 J = 0; J < 4; ++J) { Lt[J] = Letter(W->C[J]); Rq[J] = FString::FromInt(FMath::RoundToInt(W->R[J])); Rc[J] = Stat(J) < W->R[J] ? Low : Main; }
			Fours(DSW(1F000C88), 1488, Four, Lt, nullptr, 4); Fours(DSW(69CC0F4C), 1640, Four, Rq, Rc, 4);
		}
	}
	else if (No == 1 && Ar)
	{
		Row(Ar->Sex == 1 ? TEXT("StatIcon_Gender_Male") : Ar->Sex == 2 ? TEXT("StatIcon_Gender_Female") : TEXT("StatIcon_Gender_Unisex"), Ar->Sex == 1 ? DSW(F45D98A3) : Ar->Sex == 2 ? DSW(B7EE369A) : DSW(597D1FF6), FString(), L0, L1, 738 + D);
		const float Cy = Wear(738) ? 824 : 738; Row(TEXT("StatIcon_Weight"), DSW(4BCC2871), FString::Printf(TEXT("%.1f"), Ar->Wt), R0, R1, Cy + D); auto Vs = [Ar](float P) { return FString::FromInt(FMath::FloorToInt(Ar->Phys * (100 + P) / 100 + 0.001f)); }; auto Num = [](float V) { return FString::FromInt(FMath::RoundToInt(V)); };
		Heading(DSW(33C642C2), L0 + 6, 896 + D, 929 + D, 825); Row(TEXT("StatIcon_Defense_Physical"), DSW(90D0ADDC), Num(Ar->Phys), L0, L1, 987 + D); Row(TEXT("StatIcon_Defense_VS_Blunt"), DSW(DB9F5B4B), Vs(Ar->Blow), L0, L1, 1073 + D, 35); Row(TEXT("StatIcon_Defense_VS_Slash"), DSW(6D1E8B09), Vs(Ar->Slash), L0, L1, 1159 + D, 35); Row(TEXT("StatIcon_Defense_VS_Pierce"), DSW(E0B38A9C), Vs(Ar->Thrust), L0, L1, 1245 + D, 35);
		Row(TEXT("StatIcon_Defense_Magic"), DSW(0BFB88C8), Num(Ar->Mag), L0, L1, 1331 + D); Row(TEXT("StatIcon_Defense_Fire"), DSW(4DBC6CFD), Num(Ar->Fire), L0, L1, 1417 + D);
		Heading(DSW(6D8EB57C), R0 + 6, 896 + D, 929 + D, 825); Row(TEXT("StatIcon_Resist_Bleed"), DSW(C04D3475), Num(Ar->Bleed), R0, R1, 987 + D); Row(TEXT("StatIcon_Resist_Poison"), DSW(1BD17D9B), Num(Ar->Poison), R0, R1, 1073 + D); Row(TEXT("StatIcon_Resist_Plague"), DSW(EB53CDCD), Num(Ar->Plague), R0, R1, 1159 + D);
	}
	else
	{
		const FDsPageData::FSpell* Sp = K == DsNone ? FDsPageData::Get().Spell.Find(Id) : nullptr; const DsMagic::FSpell* Q = K == DsNone ? DsMagic::Find(Id) : nullptr; FString T = Sp ? Sp->Long : Ds::Lore(K, Id); float At = 775;
		if (Q) { Row(TEXT("StatIcon_MP_Cost"), DSW(2DD04378), FString::FromInt(FMath::RoundToInt(DsMagic::Cost(Id))), 1267, 2267, 718 + D); Row(Q->bMiracle ? TEXT("StatIcon_Memory_Miracle") : TEXT("StatIcon_Memory_Spell"), Q->bMiracle ? DSW(0175849F) : DSW(57547708), FString::FromInt(Q->Slots), 1267, 2267, 800 + D); At = 900;   }
		{ TGuardValue<DsPad::EUse> Gd(KeyUse, DsPad::EUse::Game);   WrappedKeyed(T, 506, At + D, 1763, 53, 64, Main); }
		if (Q) { const TPair<int32, int32> So = SoulOf(Id); if (So.Key) { Text(DSW(4E79C726), 1353, 1721 + D, 40, Warm); Img(TEXT("PriceBacker_Side_L"), 1237, 1702 + D, 58, 104, Demon); Img(TEXT("PriceBacker_Fill"), 1295, 1702 + D, 934, 104, Demon); Img(TEXT("PriceBacker_Side_R"), 2229, 1702 + D, 58, 104, Demon); ImgC(TEXT("PriceBacker_SoulIcon"), 1306, 1754 + D); Text(Ds::NameOf(DsGoods, So.Key) + (So.Value > 1 ? FString::Printf(TEXT(" x%d"), So.Value) : FString()), 1353, 1758 + D, 43, Main); } }
		else
		{

			const TPair<int32, int32>* L = K == DsGoods ? FDsPageData::Get().Good.Find(Id) : nullptr; const bool bAmmo = W && Ammo(*W); int32 Held = 0, Kept = 0; if (K == DsGoods) { Held = Ds::Save.Goods.FindRef(Id); Kept = Ds::Save.BoxGoods.FindRef(Id); } else if (bAmmo) { for (int32 X1 : Ds::Save.Weps) Held += X1 == Id; for (int32 X1 : Ds::Save.BoxWeps) Kept += X1 == Id; }
			auto Count = [this, D](const TCHAR* Name, int32 Now, int32 Max, float Cy) { Text(Name, 1277, Cy + D, 44, Main); Text(FString::FromInt(Max), 2267, Cy + D, 44, Main, 2); Text(TEXT("/"), 2142, Cy + D, 44, Main, 1); Text(FString::FromInt(Now), 2117, Cy + D, 44, Main, 2); Underline(1257, Cy + 34 + D, 1024, Thin); };
			if (L || bAmmo) { Count(DSW(0EC928FB), Held, L ? L->Key : 99, 1686); if (L ? L->Value > 0 : true) Count(DSW(637B53F3), Kept, L ? L->Value : 99, 1754); }
			float Wt = -1; if (W) Wt = W->Wt; else if (Ar) Wt = Ar->Wt; else if (K == DsGoods) { const FDsGood* G = Ds::Good.Find(Id); Wt = G ? G->Wt : -1; } if (Wt >= 0) { ImgC(TEXT("StatIcon_Weight"), 1026, 1682 + D); Text(FString::Printf(TEXT("%.1f"), Wt), 1237, 1686 + D, 44, Main, 2); }
		}
	}
	if (W || Ar) Dots(2, No - 1, 1409, 1904 + D);
}

void UDsMenu::RightCard(FDsFilm& Film, int32 K, int32 Id, const FString& Name, int32 No, int32 Soul, int32 SoulNum, bool bPays, int32 Pages)
{
	using namespace DsInfo; const float Fx = 2505, Fy = 536, Fw = 1197, Fb = 1981;
	if (No > 0) { Film.Off(); StatPage(No - 1); }
	else if (K == DsNone) SpellSide(Film, Id, Soul, SoulNum, bPays);
	else
	{
		Film.Off(); Img(TEXT("Frame_Clean_Transparent_UL"), Fx, Fy, 346, 346); Img(TEXT("Frame_Clean_Transparent_UR"), Fx + Fw - 346, Fy, 346, 346); Img(TEXT("Frame_Clean_Transparent_LL"), Fx, Fb - 346, 346, 346); Img(TEXT("Frame_Clean_Transparent_Bottom"), Fx + 346, Fb - 346, Fw - 692, 346); Img(TEXT("Frame_Clean_Transparent_LR"), Fx + Fw - 346, Fb - 346, 346, 346);
		Banner(Name.IsEmpty() ? FString(TEXT("---")) : Name, 3102, 476, 300); if (UTexture2D* T = PicFor(K, Id)) { const float Z = FMath::Min(860.f / T->GetSizeX(), 1000.f / T->GetSizeY()); Tile(T, 3102 - T->GetSizeX() * Z / 2, 1200 - T->GetSizeY() * Z / 2, T->GetSizeX() * Z, T->GetSizeY() * Z, FLinearColor::White); }
	}
	Key(TEXT("F"), 3102, 1943, 108); Dots(Pages, No, 3102, 1902);
}

void UDsMenu::SpellSide(FDsFilm& Film, int32 Id, int32 Soul, int32 SoulNum, bool bPays)
{
	using namespace DsInfo; const float X = 2501, W = 1202, Y = 532, B = 1981, Cx = 3102; Img(TEXT("Frame_Clean_L"), X, Y, 144, B - Y - 144); Img(TEXT("Frame_Clean_Fill"), X + 144, Y, W - 288, B - Y - 144); Img(TEXT("Frame_Clean_R"), X + W - 144, Y, 144, B - Y - 144); Img(TEXT("Frame_Clean_LL"), X, B - 144, 144, 144); Img(TEXT("Frame_Clean_Bottom"), X + 144, B - 144, W - 288, 144); Img(TEXT("Frame_Clean_LR"), X + W - 144, B - 144, 144, 144);
	const DsMagic::FSpell* S = DsMagic::Find(Id); const FDsPageData::FSpell* T = FDsPageData::Get().Spell.Find(Id); Banner(S ? S->Name : FString(TEXT("---")), Cx, 476, 300); const bool bKnown = Ds::Save.Known.Contains(Id), bMem = Ds::Save.Mem.Contains(Id), bSoul = S && Soul > 0 && !bKnown;
	const FLinearColor Bk = bSoul ? Demon : Lin(0.017f, 0.017f, 0.017f); Img(TEXT("MagicExtraInfo_Side_L"), Cx - 500, 1237, 100, 310, Bk); Img(TEXT("MagicExtraInfo_Fill"), Cx - 400, 1237, 800, 310, Bk); Img(TEXT("MagicExtraInfo_Side_R"), Cx + 400, 1237, 100, 310, Bk);
	if (!S || !T) { Film.Off(); const FLinearColor Dim = Lin(0.145f, 0.145f, 0.145f); Text(DSWX(FB71EF4D, b4n1), Cx, 1360, 49.5f, Dim, 1); Text(DSWX(FB71EF4D, b4n2), Cx, 1424, 49.5f, Dim, 1); return; }
	Film.Draw(this, TEXT("magic/") + T->Film, Cx - 468, 642, 936, 526); { const float Mx0 = Cx - 483, My0 = 627, Mw = 966, Mh = 556, C0 = 44; const FLinearColor Tn = Rgb(120, 120, 118); Img(TEXT("MagMovie_Corner_UL"), Mx0, My0, C0, C0, Tn); Img(TEXT("MagMovie_Top"), Mx0 + C0, My0, Mw - 2 * C0, C0, Tn); Img(TEXT("MagMovie_Corner_UR"), Mx0 + Mw - C0, My0, C0, C0, Tn); Img(TEXT("MagMovie_Left"), Mx0, My0 + C0, C0, Mh - 2 * C0, Tn); Img(TEXT("MagMovie_Right"), Mx0 + Mw - C0, My0 + C0, C0, Mh - 2 * C0, Tn); Img(TEXT("MagMovie_Corner_LL"), Mx0, My0 + Mh - C0, C0, C0, Tn); Img(TEXT("MagMovie_Bottom"), Mx0 + C0, My0 + Mh - C0, Mw - 2 * C0, C0, Tn); Img(TEXT("MagMovie_Corner_LR"), Mx0 + Mw - C0, My0 + Mh - C0, C0, C0, Tn); }
	const FString Own = bKnown ? DSW(547CAAA8) : DSW(D9979181);
	if (bSoul) { Text(DSW(4E79C726), Cx, 1301, 35, Warm, 1); ImgC(TEXT("PriceBacker_SoulIcon"), Cx - 367, 1354); Text(Ds::NameOf(DsGoods, Soul) + (SoulNum > 1 ? FString::Printf(TEXT(" x%d"), SoulNum) : FString()), Cx, 1357, 49.5f, bPays ? Main : Low, 1); Text(Own, Cx, 1472, 49.5f, Main, 1); }
	else { Text(S->bMiracle ? DSW(8951B1A6) : DSW(F9BF569E), Cx, 1303, 49.5f, Main, 1); Text(Own, Cx, 1397, 49.5f, Main, 1); Text(bMem ? DSW(4853640A) : DSW(261B22ED), Cx, 1491, 49.5f, Main, 1); }
	Text(DSW(DEC9EABC), Cx, 1603, 35, Warm, 1); for (int32 I = 0; I < S->Slots; ++I) Img(S->bMiracle ? TEXT("MagicPreview_Miracle_Pip") : TEXT("MagicPreview_Spell_Pip"), Cx - 50 + 120 * (I - (S->Slots - 1) / 2.f), 1713, 100, 100);
}
