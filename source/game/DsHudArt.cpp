#include "DsMenu.h"
#include "Algo/Reverse.h"
#include "DsPlayer.h"
#include "DsEnemy.h"
#include "DsMagic.h"
#include "DsStatue.h"
#include "DsWords.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

static FLinearColor Rgb(int32 R, int32 G, int32 B, float A = 1) { FLinearColor L(FColor(R, G, B)); L.A = A; return L; }

static FLinearColor Lin(float R, float G, float B, float A = 1) { return FLinearColor(R, G, B, A); }
static const FLinearColor Main = Lin(0.7529f, 0.7529f, 0.7529f), Red = Lin(0.2462f, 0.0382f, 0.0273f), Blue = Lin(0.0437f, 0.0908f, 0.2705f), Green = Lin(0.0395f, 0.162f, 0.0561f), Drain = Lin(0.15f, 0.0999f, 0.0044f), Worn = Lin(0.2122f, 0.0103f, 0.0091f);

bool UDsMenu::Begin(UCanvas* Canvas, APlayerController* Con)
{
	C = Canvas; PC = Con; Files = UDsFiles::Get(Con); if (!C || !PC || !Files) return false; LoadFont();
	const float W = C->SizeX, H = C->SizeY, Uw = FMath::Min(W, H * 16 / 9); Ox = (W - Uw) / 2; Oy = (H - Uw * 9 / 16) / 2; U = Uw / 3840; return Plain0 != nullptr;
}

void UDsMenu::Diamond(UTexture2D* T, float Cx, float Cy, float W, float H, float R, const FLinearColor& Col)
{
	if (!T || !T->GetResource()) return; TArray<FVector2D> P = { { Cx - W / 2, Cy - H / 2 }, { Cx + W / 2, Cy - H / 2 }, { Cx + W / 2, Cy + H / 2 }, { Cx - W / 2, Cy + H / 2 } };
	for (int32 S = 0; S < 4; ++S)
	{
		const FVector2D N(S & 1 ? 1 : -1, S & 2 ? 1 : -1); auto D = [&](const FVector2D& V) { return R - ((V.X - Cx) * N.X + (V.Y - Cy) * N.Y); }; TArray<FVector2D> Q;
		for (int32 I = 0; I < P.Num(); ++I) { const FVector2D& A0 = P[I]; const FVector2D& B0 = P[(I + 1) % P.Num()]; const float a = D(A0), b = D(B0); if (a >= 0) Q.Add(A0); if ((a >= 0) != (b >= 0)) Q.Add(A0 + (B0 - A0) * (a / (a - b))); }
		P = Q; if (P.Num() < 3) return;
	}
	TArray<FCanvasUVTri> L; auto Uv = [&](const FVector2D& V) { return FVector2D((V.X - Cx) / W + 0.5f, (V.Y - Cy) / H + 0.5f); }; auto Px = [&](const FVector2D& V) { return FVector2D(Ox + V.X * U, Oy + V.Y * U); }; FLinearColor K = Col; K.A *= A;
	for (int32 I = 1; I + 1 < P.Num(); ++I) { FCanvasUVTri T3; T3.V0_Pos = Px(P[0]); T3.V1_Pos = Px(P[I]); T3.V2_Pos = Px(P[I + 1]); T3.V0_UV = Uv(P[0]); T3.V1_UV = Uv(P[I]); T3.V2_UV = Uv(P[I + 1]); T3.V0_Color = T3.V1_Color = T3.V2_Color = K; L.Add(T3); }
	FCanvasTriangleItem It(L, T->GetResource()); It.BlendMode = SE_BLEND_Translucent; C->DrawItem(It);
}
void UDsMenu::Turned(const TCHAR* N, float Cx, float Cy, float W, float H, float Deg, const FLinearColor& Col, float Part)
{
	UTexture2D* T = Files->UiTex(FString(TEXT("menu/Tex_")) + N); if (!T || !T->GetResource()) return; FLinearColor K = Col; K.A *= A;
	const float Rd = FMath::DegreesToRadians(Deg); const float Off = -W * (1 - FMath::Abs(Part)) / 2 * (Part < 0 ? -1 : 1); Cx += FMath::Cos(Rd) * Off; Cy += FMath::Sin(Rd) * Off; const float W1 = W * FMath::Abs(Part);
	FCanvasTileItem I(FVector2D(Ox + (Cx - W1 / 2) * U, Oy + (Cy - H / 2) * U), T->GetResource(), FVector2D(W1 * U, H * U), FVector2D(Part < 0 ? 1 + Part : 0, 0), FVector2D(Part < 0 ? 1 : Part, 1), K); I.BlendMode = SE_BLEND_Translucent; I.PivotPoint = FVector2D(0.5f, 0.5f); I.Rotation = FRotator(0, Deg, 0); C->DrawItem(I);
}

void UDsMenu::Bar(const TCHAR* K, float Cap, float X, float Y, float W, float Now, float Was, const FLinearColor& Col)
{
	const FString N(K);
	auto Strip = [&](const FString& CapN, const TCHAR* Mid, float F, const FLinearColor& Q)
	{
		const float L = (W - 3) * FMath::Clamp(F, 0.f, 1.f); if (L <= 1) return; UTexture2D* T = Files->UiTex(TEXT("menu/Tex_StatBar_") + CapN); const float Cw = FMath::Min(L, 54.f);
		if (T) Tile(T, X, Y + 8, Cw, 20, Q, SE_BLEND_Translucent, FVector2D(0, 0), FVector2D(Cw / 54, 1)); if (L > 54) Tile(Files->UiTex(FString(TEXT("menu/Tex_StatBar_")) + Mid), X + 54, Y + 8, L - 54, 20, Q);
	};
	Strip(TEXT("BG_") + N + TEXT("_Endcap_L"), TEXT("BG"), 1, FLinearColor(1, 1, 1, 0.72f));
	if (Was > Now + 0.002f) Strip(TEXT("FillDrain_") + N + TEXT("_Endcap_L"), TEXT("Boss_Fill"), Was, Drain);
	Strip(TEXT("Fill_") + N + TEXT("_Endcap"), TEXT("Boss_Fill"), Now, Col);
	if (Now < 0.995f && Now > 0.01f) { const float L = (W - 3) * Now, E = FMath::Min(46.f, L - 10); if (E > 4) Tile(Files->UiTex(TEXT("menu/Tex_StatBar_FillEdge")), X + L - E, Y + 8, E, 20, FLinearColor(0.55f, 0.5f, 0.5f, 1), SE_BLEND_Additive); }
	Img(*(TEXT("StatBar_FrameCap_") + N + TEXT("_Left")), X, Y, Cap, 36); Img(TEXT("StatBar_Frame"), X + Cap, Y, W - Cap - 12, 36); Img(TEXT("StatBar_FrameCap_Right"), X + W - 12, Y, 12, 36);
}

void UDsMenu::Orb(const TCHAR* Pre, float Cx, float Cy, float Z, int32 Lean)
{

	const float Wh = FMath::Clamp(Lean / 180.f, 0.f, 1.f), Bl = FMath::Clamp(-Lean / 180.f, 0.f, 1.f), Dim = 1 - 0.75f * Bl;
	auto L = [this, Pre, Cx, Cy, Z](const TCHAR* N, float Turn, float K)
	{
		if (K <= 0.01f) return;
		UTexture2D* T = Files->UiTex(FString(TEXT("menu/Tex_TendencyIcon_")) + Pre + N); if (!T || !T->GetResource()) return; const float W = T->GetSizeX() * Z, H = T->GetSizeY() * Z;
		FCanvasTileItem I(FVector2D(Ox + (Cx - W / 2) * U, Oy + (Cy - H / 2) * U), T->GetResource(), FVector2D(W * U, H * U), FLinearColor(1, 1, 1, K * A)); I.BlendMode = SE_BLEND_Translucent; I.PivotPoint = FVector2D(0.5f, 0.5f); I.Rotation = FRotator(0, Turn, 0); C->DrawItem(I);
	};
	if (Bl > 0) L(TEXT("BG"), 0, *Pre ? 0 : Bl); L(TEXT("Layer_7"), 0, 0.55f * Dim + 0.4f * Wh); L(TEXT("Layer_6"), Time * 4, Dim); L(TEXT("Layer_5"), Time * 14, 0.9f * Dim); L(TEXT("Layer_5"), 180 + Time * 9, 0.7f * Dim); if (Wh > 0) { L(TEXT("Layer_4_Glow"), Time * 6, Wh); L(TEXT("Layer_4"), 0, Wh); L(TEXT("Layer_0_starburst"), 0, FMath::Square(Wh)); } if (Bl > 0) L(TEXT("Layer_4_pb"), 0, Bl); L(TEXT("Layer_3"), 0, 1 - Wh); L(TEXT("Layer_2"), 0, 1); L(TEXT("Layer_1"), 0, 1);
}

void UDsMenu::Place(const FString& World, const FString& Name, float K)
{
	const float Was = A; A = K; if (!World.IsEmpty()) Text(World, 1920, 500, 36, Main, 1); Text(Name, 1920, 570, 99, Main, 1);
	if (World.IsEmpty()) ImgC(TEXT("Tendency_AreaFrame_B"), 1920, 667, Main); else { ImgC(TEXT("Tendency_AreaFrame"), 1920, 667, Main); Orb(TEXT(""), 1920, 667, 0.64f, Ds::Save.Tend[FMath::Max(0, Ds::WorldOf(Ds::MapName(GetWorld())))]); ImgC(TEXT("Tendency_Area_OrbRing"), 1920, 667, Main); }
	A = Was;
}

void UDsMenu::Strip(const FString& T, float Cy, float K, UTexture2D* Icon, const FLinearColor& Col)
{
	const float Was = A; A = K; const float W = Width(T, 50) + (Icon ? 130 : 0); const float B = FMath::Max(1224.f, W + 420); Img(TEXT("PromptBG_Status"), 1920 - B / 2, Cy - 54, B, 108, FLinearColor(1, 1, 1, 0.863f));
	Img(TEXT("StatusMessage_Underline_A"), 1520, Cy - 58, 800, 8); Img(TEXT("StatusMessage_Underline_B"), 1520, Cy + 54, 800, 8);
	if (Icon) { const float Z = 72.f / FMath::Max(Icon->GetSizeX(), Icon->GetSizeY()); Tile(Icon, 1920 - W / 2, Cy - Icon->GetSizeY() * Z / 2, Icon->GetSizeX() * Z, Icon->GetSizeY() * Z, FLinearColor::White); }
	Text(T, 1920 + (Icon ? 65 : 0), Cy, 50, Col, 1); A = Was;
}

void UDsMenu::Prompt(const FString& T, float K)
{
	TGuardValue<DsPad::EUse> G(KeyUse, DsPad::EUse::Game); const float Kx = 54 * (KeyW(TEXT("E")) - 1), Was = A, W = Width(T, 50) + 70, B = FMath::Max(208.f, W + 120 + 2 * Kx), X = 1920 - B / 2; const FLinearColor Q(0, 0, 0, 0.941f); A = K;
	Img(TEXT("SoulsCounter_BG_Endcap_L"), X, 2032, 104, 76, Q); if (B > 208) Img(TEXT("SoulsCounter_BG_Fill"), X + 104, 2032, B - 208, 76, Q); Img(TEXT("SoulsCounter_BG_Endcap_R"), X + B - 104, 2032, 104, 76, Q);
	Key(TEXT("E"), 1920 - W / 2 + 25 - Kx / 2, 2070, 54); Text(T, 1920 - W / 2 + 70, 2070, 50, Main); A = Was;
}

void UDsMenu::Popup(float X, float Y, float W, float H, bool bNpc)
{
	const FLinearColor Q(0, 0, 0, 0.98f), F(0.578f * 0.7529f, 0.578f * 0.7529f, 0.578f * 0.7529f, 1); const float Cw = bNpc ? 84 : 80, Ch = bNpc ? 78 : 112, T0 = bNpc ? Y - 66 : Y - 12, B0 = bNpc ? Y + H - 12 : Y + H - 100;
	Img(TEXT("PopUp_Fill_Edge_L"), X + 4, Y, 42, H, Q); Img(TEXT("InvFill_BG_Tile"), X + 46, Y, W - 92, H, Q); Img(TEXT("PopUp_Fill_Edge_R"), X + W - 46, Y, 42, H, Q);
	const FString N = FString(TEXT("Frame_PopUp_")) + (bNpc ? TEXT("NPC_") : TEXT("CC_")); auto P = [&](const TCHAR* S, float Px, float Py, float Pw) { Img(*(N + S), Px, Py, Pw, Ch, F); };
	P(TEXT("Corner_UL"), X, T0, Cw); P(TEXT("Top"), X + Cw, T0, W - Cw * 2); P(TEXT("Corner_UR"), X + W - Cw, T0, Cw); P(TEXT("Corner_LL"), X, B0, Cw); P(TEXT("Bot"), X + Cw, B0, W - Cw * 2); P(TEXT("Corner_LR"), X + W - Cw, B0, Cw);
}

void UDsMenu::Keyed(const FString& T, float Cx, float Cy, float Em, float Line, const FLinearColor* Col)
{
	TArray<FString> L; DsWords::Of(T).ParseIntoArrayLines(L, false); Cy -= (L.Num() - 1) * Line / 2;
	for (const FString& One : L)
	{

		TArray<TPair<bool, FString>> Bits; FString R = One; int32 A0, B0; while (R.FindChar('{', A0) && R.FindChar('}', B0) && B0 > A0) { if (A0 > 0) Bits.Add({ false, R.Left(A0) }); Bits.Add({ true, R.Mid(A0 + 1, B0 - A0 - 1) }); R = R.Mid(B0 + 1); } if (!R.IsEmpty()) Bits.Add({ false, R });

		for (int32 I = 0; I + 1 < Bits.Num(); ++I) if (Bits[I].Key && Bits[I + 1].Key && Bits[I].Value == TEXT("shift")) { Bits[I + 1].Value = TEXT("shift+") + Bits[I + 1].Value; Bits.RemoveAt(I); }
		if (DsWords::Rtl()) Algo::Reverse(Bits); TGuardValue<bool> Gr(bRaw, true); float W = 0; const float Kw = Em * 1.35f; for (auto& B : Bits) W += B.Key ? Kw * KeyW(B.Value) : Width(B.Value, Em); float X = Cx - W / 2;
		for (auto& B : Bits) if (B.Key) { const float Kn = Kw * KeyW(B.Value); Key(*B.Value, X + Kn / 2, Cy, Em * 1.25f); X += Kn; } else { Text(B.Value, X, Cy, Em, Col ? *Col : Main); X += Width(B.Value, Em); }
		Cy += Line;
	}
}

void UDsMenu::Message(const FString& T, float K)
{

	const float Was = A; A = K; Popup(1020, 324, 1800, 312, true); TGuardValue<DsPad::EUse> G(KeyUse, DsPad::EUse::Game); Keyed(T, 1920, 480, 51, 92);
	Text(DSW(8D221A43), 2740, 712, 38, Main, 2); Key(TEXT("E"), 2740 - Width(DSW(8D221A43), 38) - 17 - 23 * KeyW(TEXT("E")), 712, 46); A = Was;
}

void UDsMenu::Found(const FString& T, int32 Num, UTexture2D* Icon, int32 Row, float In, float Out)
{
	const float Was = A, Y = 440 + Row * 140, X = 2556 + (1 - In) * 420; A = FMath::Min(In, Out); Img(TEXT("ContextualBG"), X, Y, 1284, 160, FLinearColor(1, 1, 1, 0.941f));
	Img(TEXT("Heading_LeftCap"), X, Y + 156, 100, 14, Main); Img(TEXT("Heading_Fill"), X + 100, Y + 156, 1184, 14, Main);
	if (Icon) { const float Z = 136.f / FMath::Max(Icon->GetSizeX(), Icon->GetSizeY()), W = Icon->GetSizeX() * Z, H = Icon->GetSizeY() * Z; Tile(Icon, X + 1048 - W / 2, Y + 80 - H / 2, W, H, FLinearColor::White); }
	Text(T, X + 950, Y + 82, 50, Main, 2); Text(FString::Printf(TEXT("x%d"), Num), X + 1146, Y + 82, 50, Main); A = Was;
}

void UDsMenu::LockOn(const FVector2D& S)
{
	const float X = (S.X - Ox) / U, Y = (S.Y - Oy) / U; Turned(TEXT("Cursor"), X, Y, 48, 48, Time * -50, FLinearColor::White);
	UTexture2D* T = Files->UiTex(TEXT("menu/Tex_Cursor_Additive")); if (!T || !T->GetResource()) return;
	FCanvasTileItem I(FVector2D(Ox + (X - 32) * U, Oy + (Y - 32) * U), T->GetResource(), FVector2D(64 * U, 64 * U), FLinearColor::White); I.BlendMode = SE_BLEND_Additive; I.PivotPoint = FVector2D(0.5f, 0.5f); I.Rotation = FRotator(0, Time * 80, 0); C->DrawItem(I);
}

void UDsMenu::Event(const TCHAR* Pic, float T, float Keep, const FString& L1, const FString& L2, const FLinearColor& Col, bool bLow)
{
	const FString N = FString(TEXT("eventmessage_")) + Pic; const float Fade = N.EndsWith(TEXT("demonvanquished")) ? 1.f : 0.5f; Keep = FMath::Min(Keep, 3.1f + Fade); if (T <= 0 || T >= Keep) return;
	const float Was = A, K = FMath::Clamp(T / Fade, 0.f, 1.f) * FMath::Clamp((Keep - T) / Fade, 0.f, 1.f), Z = bLow ? 1 + 1.5f * FMath::Pow(FMath::Max(0.f, 1 - T / 1.7f), 1.5f) : 1.f;
	const FLinearColor Q = bLow ? Lin(0.784f, 0.007f, 0.007f) : Col, Grey(0.25f, 0.25f, 0.25f); const FLinearColor Ink = bLow ? FMath::Lerp(Grey, FLinearColor(1.02f, 0.009f, 0.009f), FMath::SmoothStep(1.2f, 2.05f, T)) : Col;
	A = bLow ? K * FMath::Clamp(T, 0.f, 1.f) : K; if (UTexture2D* X = Files->Pic(N)) Tile(X, 1920 - 2048 * Z, 880 - 160 * Z, 4096 * Z, 320 * Z, Ink); if (UTexture2D* X = Files->Pic(N + TEXT("_underlines"))) Tile(X, 1920 - 2048 * Z, 720, 4096 * Z, 320, bLow ? Ink : FLinearColor::White);
	if (UTexture2D* X = Files->Pic(N + TEXT("_blurred"))) { A = K * (T < 1.f ? 1.f : FMath::Max(0.5f, 1 - (T - 1) * 1.6f)); Tile(X, -128, 720, 4096, 320, Col, SE_BLEND_Additive); }
	const float Y = bLow ? 1190 : 1050;   A = FMath::Clamp((Keep - T) / Fade, 0.f, 1.f) * FMath::Pow(FMath::Clamp(T / Fade, 0.f, 1.f), 0.4545f); if (!L1.IsEmpty()) Text(L1, 1920, Y, 59, Q, 1); if (!L2.IsEmpty()) Text(L2, 1920, Y + 100, 59, Q, 1); A = Was;
}

void UDsMenu::Subtitle(const FString& T, bool bFade, float K)
{
	if (T.IsEmpty()) return; const float Was = A; A = K; if (bFade) Img(TEXT("StartMenu_BotFade"), 0, 1060, 3840, 1100, FLinearColor(1, 1, 1, 0.996f)); TArray<FString> L; Fold(T, 59, 2688, L); TGuardValue<bool> Gr(bRaw, true);
	for (int32 I = 0; I < L.Num(); ++I) { const float Y = 1904 + (I - (L.Num() - 1) * 0.5f) * 72; Text(L[I], 1923, Y + 3, 59, FLinearColor(0, 0, 0, 0.8f), 1); Text(L[I], 1920, Y, 59, Main, 1); } A = Was;
}

void UDsMenu::Hud(UCanvas* Canvas, float Dt, ADsPlayer* P, float Alpha)
{
	if (!P || !Begin(Canvas, Cast<APlayerController>(P->GetController()))) return; Pl = P; if (!bOpen) Time += Dt; const float WasA = A; A = Alpha; const FDsSave& V = Ds::Save;

	if (DsOpt::bHudStatus)
	{

		const float Full = FMath::Max(1.f, Ds::FullHp()), Hw = 7 + 0.83f * Full, Mw = 7 + 2.35f * Ds::MaxMp(), Sw = 181 + 2.1f * P->StamMax, Cut = FMath::Clamp(P->HpMax / Full, 0.f, 1.f);
		Bar(TEXT("HP"), 54, 173, 40, Hw, P->Hp / Full, P->ShownHp / Full, Red); Bar(TEXT("MP"), 54, 186, 70, Mw, P->Mp / FMath::Max(1.f, Ds::MaxMp()), 0, Blue);
		static float StWas = 1; const float St = FMath::Clamp(P->Stam / FMath::Max(1.f, P->StamMax), 0.f, 1.f); StWas = St >= StWas ? St : FMath::Max(St, StWas - Dt * 0.45f); Bar(TEXT("ST"), 44, 172, 100, Sw, St, StWas, Green);
		const float E = 173 + Hw * Cut; Img(TEXT("StatBar_HP_Overline_Endcap_L"), 169, 36, 54, 8); Img(TEXT("StatBar_HP_Overline_Fill"), 223, 36, E - 21 - 223, 8); Img(TEXT("StatBar_HP_Overline_Endcap_R"), E - 21, 36, 12, 8); Img(TEXT("StatBar_BaseMarker"), E - 31, 36, 31, 36);
		{ const int32 Wd = Ds::WorldOf(Ds::MapName(P->GetWorld())); Orb(TEXT(""), 124, 90, 1.f, Wd >= 0 ? V.Tend[Wd] : 0); }
		{

			float Ix = 172; int32 Shown = 0; for (const int32 Ic : DsMagic::Icons(P)) if (Ic > 0) { if (++Shown > 12) break; Img(*FString::Printf(TEXT("StatusIcon_%d"), Ic), Ix, 125, 40, 40); Ix += 34; }
			if (DsOpt::bHudAil)
			{
				static float Kept[3] = { 0, 0, 0 }, Seen[3] = { 0, 0, 0 }; const FVector Fv = DsMagic::Filled(P); const int32 Pics[3] = { 3000, 3001, 3002 }; static const FLinearColor Cols[3] = { FLinearColor(0.10f, 0.25f, 0.045f), FLinearColor(0.23f, 0.045f, 0.25f), FLinearColor(0.32f, 0.012f, 0.012f) }; float By = Shown ? 172 : 132;
				for (int32 k = 0; k < 3; ++k)
				{
					const float Ill = DsMagic::LeftOf(P, k == 0 ? 2 : k == 1 ? 5 : 6), F = Ill > 0 ? Ill : float(Fv[k]); Kept[k] = F >= Kept[k] ? F : FMath::Max(F, Kept[k] - Dt * 0.35f); Seen[k] = F > 0.004f ? 1.2f : Seen[k] - Dt; if (Seen[k] <= 0) continue; const float Wk = A; A *= FMath::Clamp(Seen[k] * 2, 0.f, 1.f);
					Img(*FString::Printf(TEXT("StatusIcon_%d"), Pics[k]), 172, By, 40, 40); Bar(TEXT("ST"), 44, 214, By + 2, 340, F, Kept[k], Ill > 0 ? Cols[k] * (1.25f + 0.25f * FMath::Sin(Time * 5)) : Cols[k]); A = Wk; By += 42;
				}
			}
		}
	}
	if (DsOpt::bHudSouls)
	{
		const FLinearColor K(0, 0, 0, 0.72f); if (DsOpt::bBacking) { Img(TEXT("SoulsCounter_BG_Endcap_L"), 3480, 40, 104, 76, K); Img(TEXT("SoulsCounter_BG_Fill"), 3584, 40, 112, 76, K); Img(TEXT("SoulsCounter_BG_Endcap_R"), 3696, 40, 104, 76, K); }

		static double Shown = -1; static float AddFor = 0; static int32 Last = -1, Add = 0; if (Last >= 0 && V.Souls > Last) { Add = (AddFor > 0 ? Add : 0) + V.Souls - Last; AddFor = 3.6f; } Last = V.Souls; AddFor = FMath::Max(0.f, AddFor - Dt); if (Shown < 0 || V.Souls < Shown) Shown = V.Souls;

		else for (float Left = Dt * 60; Left > 0 && Shown < V.Souls;) { const double D = V.Souls - Shown; float Sp = 1, Low = 0; if (D >= 10) { Sp = 2; Low = 10; } if (D >= 100) { Sp = 12; Low = 100; for (float P10 = 1000; D >= P10; P10 *= 10) { Sp *= 10; Low = P10; } } const float Q = FMath::Min(Left, FMath::Max(0.01f, float((D - Low) / Sp))); Shown = FMath::Min((double)V.Souls, Shown + double(Sp) * Q); Left -= Q; }
		const FString Sn = FText::AsNumber((int32)(Shown + 0.5f)).ToString(); ImgC(TEXT("SoulsCounter_Icon"), FMath::Min(3565.f, 3739 - Width(Sn, 46.5f) - 60), 78); Text(Sn, 3739, 78, 46.5f, Main, 2);
			if (AddFor > 0) { const float Wa = A; A *= FMath::Min(1.f, AddFor * 2) * FMath::Min(1.f, (3.6f - AddFor) * 2);   Text(TEXT("+") + FText::AsNumber(Add).ToString(), 3739, 144, 46.5f, Main, 2); A = Wa; }
	}
	if (DsOpt::bHudEquip)
	{
		const float Mx0 = 354, My0 = 1619, Lx = 215, Rx = 494, Ly = 1758, Iy = 1898; const FDsWep* Rw = P->Right(); const FDsWep* Lw = P->Left(); const int32 Id = P->ItemId(); const FDsGood* G = Ds::Good.Find(Id); const int32* N = V.Goods.Find(Id);
		auto Slot1 = [&](float X, float Y, const FString& Pic, float K) { ImgC(TEXT("HUD_Diamond_Slot"), X, Y); if (UTexture2D* T = Pic.IsEmpty() ? nullptr : Files->Pic(Pic)) { const float Z = FMath::Min(162.f / T->GetSizeX(), 186.f / T->GetSizeY()); Diamond(T, X, Y, T->GetSizeX() * Z, T->GetSizeY() * Z, 136, FLinearColor(1, 1, 1, K)); } };
		auto Small = [&](float X, float Y, const FString& Pic) { ImgC(TEXT("HUD_Diamond_Next"), X, Y); if (UTexture2D* T = Pic.IsEmpty() ? nullptr : Files->Pic(Pic)) { const float Z = FMath::Min(88.f / T->GetSizeX(), 100.f / T->GetSizeY()); Diamond(T, X, Y, T->GetSizeX() * Z, T->GetSizeY() * Z, 68, FLinearColor::White); } };
		Slot1(Mx0, My0, FString(), 1); Slot1(Lx, Ly, Lw ? Lw->Img : FString(), P->bTwo ? 0.4f : 1); Slot1(Rx, Ly, Rw ? Rw->Img : FString(), 1); Slot1(Mx0, Iy, G ? G->Img : FString(), 1);
		const FLinearColor Wear = Worn;
		if (Lw) { Turned(TEXT("HUD_Diag_Durability_BG_L"), 139.6f, 1833.5f, 200, 16, 45, FLinearColor::White); Turned(TEXT("HUD_Diag_Durability_Fill_L"), 139.6f, 1833.5f, 200, 16, 45, Wear); Turned(TEXT("HUD_Diag_Durability_Frame"), 139.6f, 1833.5f, 200, 16, 45, FLinearColor::White); }
		if (Rw) { Turned(TEXT("HUD_Diag_Durability_BG_L"), 569, 1833.5f, 200, 16, -45, FLinearColor::White); Turned(TEXT("HUD_Diag_Durability_Fill_L"), 569, 1833.5f, 200, 16, -45, Wear); Turned(TEXT("HUD_Diag_Durability_Frame"), 569, 1833.5f, 200, 16, -45, FLinearColor::White); }
		if (N && *N > 0) Text(FString::FromInt(*N), 357, 1977, 44, *N >= (G ? G->Max : 99) ? Lin(0.7094f, 0.5798f, 0.0426f) : Main, 1);
		if (V.Belt.Num() > 1) { const FDsGood* Nx = Ds::Good.Find(V.Belt[(V.At + 1) % V.Belt.Num()]); Small(210, 1981, Nx ? Nx->Img : FString()); Img(TEXT("HUD_Diamond_Next_Indicator_Down"), 160, 2013, 100, 56); }
		if (Rw && (Rw->Mot == 44 || Rw->Mot == 46)) { int32 Ar = 0, An = 0; for (int32 W : V.Weps) if (const FDsWep* X = Ds::Wep.Find(W)) if (X->Cat == (Rw->Mot == 46 ? 14 : 13)) { if (!Ar) Ar = W; An += W == Ar; } Small(553, 1975, Ar ? Ds::ImgOf(DsWeapon, Ar) : FString()); Text(FString::FromInt(An), 600, 2022, 44, Main); }
	}

	if (DsOpt::bHudEnemy) for (TActorIterator<ADsEnemy> It(P->GetWorld()); It; ++It)
	{
		ADsEnemy* E = *It; if (E->bDead || E->bBoss || (P->Lock.Get() != E && P->GetWorld()->GetTimeSeconds() - E->LastHurt > 4)) continue;
		FVector2D S; float Hh = 110; if (E->GetMesh()) Hh = E->GetMesh()->Bounds.Origin.Z + E->GetMesh()->Bounds.BoxExtent.Z - E->GetActorLocation().Z; if (!PC->ProjectWorldLocationToScreen(E->GetActorLocation() + FVector(0, 0, FMath::Clamp(Hh, 60.f, 500.f) + 22), S)) continue; S.X = DsStatue::Seen(S.X, C->ClipX);
		const float X = (S.X - Ox) / U - 142, Y = (S.Y - Oy) / U, F = FMath::Clamp(E->Hp / FMath::Max(1.f, E->HpMax), 0.f, 1.f), D = FMath::Clamp(E->ShownHp / FMath::Max(1.f, E->HpMax), 0.f, 1.f); Img(TEXT("Enemy_BG"), X, Y, 284, 16, FLinearColor(1, 1, 1, 0.8f));
		if (D > F) Tile(Files->UiTex(TEXT("menu/Tex_Enemy_Fill_Drain")), X + 5, Y, 274 * D, 16, Drain, SE_BLEND_Translucent, FVector2D(0, 0), FVector2D(D, 1)); Tile(Files->UiTex(TEXT("menu/Tex_Enemy_Fill")), X + 5, Y, 274 * F, 16, Red, SE_BLEND_Translucent, FVector2D(0, 0), FVector2D(F, 1)); Img(TEXT("Enemy_Frame"), X, Y - 6, 284, 28);
	}
	A = WasA;
}

void UDsMenu::Boss(const FString& Name, float Now, float Was, int32 Bar)
{

	const float X = 1020, Y = Bar ? 1864 : 1734, W = 1800, Wa = A; A = 1; auto Fill = [&](const TCHAR* L, const TCHAR* R, float F, const FLinearColor& Q)
	{
		const float Fw = (W - 6) * FMath::Clamp(F, 0.f, 1.f); if (Fw < 4) return; const float E = FMath::Min(32.f, Fw / 2); Tile(Files->UiTex(FString(TEXT("menu/Tex_")) + L), X + 3, Y + 8, E, 20, Q); Tile(Files->UiTex(TEXT("menu/Tex_StatBar_Boss_Fill")), X + 3 + E, Y + 8, Fw - 2 * E, 20, Q); Tile(Files->UiTex(FString(TEXT("menu/Tex_")) + R), X + 3 + Fw - E, Y + 8, E, 20, Q);
	};
	Fill(TEXT("StatBar_Boss_BG_Endcap_L"), TEXT("StatBar_Boss_BG_Endcap_R"), 1, FLinearColor(0, 0, 0, 0.72f)); if (Was > Now) Fill(TEXT("StatBar_Boss_Fill_Drain_Endcap_L"), TEXT("StatBar_Boss_Fill_Drain_Endcap_R"), Was, Drain); Fill(TEXT("StatBar_Boss_Fill_Endcap_L"), TEXT("StatBar_Boss_Fill_Endcap_R"), Now, Red);
	Img(TEXT("StatBar_Boss_FrameCap_Left"), X, Y, 32, 36); Img(TEXT("StatBar_Boss_Frame"), X + 32, Y, W - 64, 36); Img(TEXT("StatBar_Boss_FrameCap_Right"), X + W - 32, Y, 32, 36); Text(Name, 1920, Y - 31, 50, Main, 1); A = Wa;
}

TWeakObjectPtr<UDsMenu> UDsMenu::Art;
struct FUnits { UDsMenu* M; float& Ox; float& Oy; float& U; float& A; float X, Y, V, K; FUnits(UDsMenu* In, float& X0, float& Y0, float& U0, float& A0, float Fade) : M(In), Ox(X0), Oy(Y0), U(U0), A(A0), X(X0), Y(Y0), V(U0), K(A0) { Ox = Oy = 0; U = 0.5f; A = Fade; } ~FUnits() { Ox = X; Oy = Y; U = V; A = K; } };
void UDsMenu::Plain(const FString& T, float X, float Y, float Size, const FLinearColor& Col, bool bCentre) { FUnits Z(this, Ox, Oy, U, A, 1); Text(T, X * 2, (Y + Size * 0.62f) * 2, Size * 2.5f, Col, bCentre ? 1 : 0); }
void UDsMenu::Panel(float X, float Y, float W, float H, float K)
{
	FUnits Z(this, Ox, Oy, U, A, K); static const TCHAR* F[9] = { TEXT("Frame_Clean_UL"), TEXT("Frame_Clean_Top"), TEXT("Frame_Clean_UR"), TEXT("Frame_Clean_L"), TEXT("Frame_Clean_Fill"), TEXT("Frame_Clean_R"), TEXT("Frame_Clean_LL"), TEXT("Frame_Clean_Bottom"), TEXT("Frame_Clean_LR") };
	Rect(X * 2 + 12, Y * 2 + 12, W * 2 - 24, H * 2 - 24, FLinearColor(0, 0, 0, 0.8f)); Nine(F, X * 2, Y * 2, W * 2, H * 2, 144);
}
void UDsMenu::Glow(float X, float Y, float W, float H, float K) { FUnits Z(this, Ox, Oy, U, A, K); Img(TEXT("SideAligned_Short_Highlight"), X * 2, Y * 2, W * 2, H * 2, Rgb(70, 165, 150)); }
