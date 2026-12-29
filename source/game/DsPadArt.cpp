#include "DsMenu.h"
#include "DsBind.h"
#include "DsData.h"
#include "DsWords.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "GlobalRenderResources.h"

static FLinearColor DsPadArtRgb(int32 R, int32 G, int32 B, float A = 1) { FLinearColor L(FColor(R, G, B)); L.A = A; return L; }

void UDsMenu::Disc(float Cx, float Cy, float R, const FLinearColor& Col)
{
	if (!C || R <= 0) return;
	FLinearColor K = Col; K.A *= A; const FVector2D Mid(Ox + Cx * U, Oy + Cy * U); const float Rr = R * U; const int32 N = 40;
	TArray<FCanvasUVTri> Tris; Tris.Reserve(N);
	for (int32 I = 0; I < N; ++I)
	{
		const float A0 = 2 * UE_PI * I / N, A1 = 2 * UE_PI * (I + 1) / N; FCanvasUVTri T;
		T.V0_Pos = Mid; T.V1_Pos = Mid + FVector2D(FMath::Cos(A0), FMath::Sin(A0)) * Rr; T.V2_Pos = Mid + FVector2D(FMath::Cos(A1), FMath::Sin(A1)) * Rr;
		T.V0_UV = T.V1_UV = T.V2_UV = FVector2D(0.5f, 0.5f); T.V0_Color = T.V1_Color = T.V2_Color = K; Tris.Add(T);
	}
	FCanvasTriangleItem I(Tris, GWhiteTexture); I.BlendMode = SE_BLEND_Translucent; C->DrawItem(I);
}

void UDsMenu::Round(float X, float Y, float W, float H, float R, const FLinearColor& Col)
{
	if (!C) return;
	R = FMath::Clamp(R, 0.f, FMath::Min(W, H) / 2);

	Rect(X + R, Y, W - 2 * R, H, Col); Rect(X, Y + R, R, H - 2 * R, Col); Rect(X + W - R, Y + R, R, H - 2 * R, Col);
	if (R <= 0) return;
	FLinearColor K = Col; K.A *= A; TArray<FCanvasUVTri> Tris; const int32 N = 10;
	const FVector2D Cs[4] = { FVector2D(X + R, Y + R), FVector2D(X + W - R, Y + R), FVector2D(X + W - R, Y + H - R), FVector2D(X + R, Y + H - R) }; const float From[4] = { UE_PI, 1.5f * UE_PI, 0, 0.5f * UE_PI };
	for (int32 Q = 0; Q < 4; ++Q) for (int32 I = 0; I < N; ++I)
	{
		const float A0 = From[Q] + 0.5f * UE_PI * I / N, A1 = From[Q] + 0.5f * UE_PI * (I + 1) / N; const FVector2D M(Ox + Cs[Q].X * U, Oy + Cs[Q].Y * U); FCanvasUVTri T;
		T.V0_Pos = M; T.V1_Pos = M + FVector2D(FMath::Cos(A0), FMath::Sin(A0)) * R * U; T.V2_Pos = M + FVector2D(FMath::Cos(A1), FMath::Sin(A1)) * R * U;
		T.V0_UV = T.V1_UV = T.V2_UV = FVector2D(0.5f, 0.5f); T.V0_Color = T.V1_Color = T.V2_Color = K; Tris.Add(T);
	}
	FCanvasTriangleItem I(Tris, GWhiteTexture); I.BlendMode = SE_BLEND_Translucent; C->DrawItem(I);
}

void UDsMenu::KeyCap(const FString& Label, float Cx, float Cy, float Size)
{
	const float W = Size * CapW(Label), H = Size * 0.92f; FString L = DsWords::Own(Label); TGuardValue<bool> Gr(bRaw, true); if (L.Len() > 1 && L[0] != DsWords::Join) L = L.Left(1).ToUpper() + L.Mid(1); else L = L.ToUpper();
	Round(Cx - W / 2, Cy - H / 2, W, H, Size * 0.14f, DsPadArtRgb(150, 150, 152)); Round(Cx - W / 2 + Size * 0.05f, Cy - H / 2 + Size * 0.04f, W - Size * 0.1f, H - Size * 0.14f, Size * 0.1f, DsPadArtRgb(240, 240, 240));
	float Em = Size * 0.4f; const float Tw = Width(L, Em); if (Tw > W * 0.78f && Tw > 0) Em *= W * 0.78f / Tw;
	Text(L, Cx, Cy - Size * 0.04f, Em, DsPadArtRgb(24, 24, 24), 1);
}

void UDsMenu::PadArt(DsPad::EBtn B, DsPad::EDev D, float Cx, float Cy, float Size)
{
	using namespace DsPad;
	if (D == EDev::PlayStation)
	{
		if (const TCHAR* P = PsArt(B)) if (UTexture2D* T = Files ? Files->UiTex(P) : nullptr) { Tile(T, Cx - Size / 2, Cy - Size / 2, Size, Size, FLinearColor::White); return; }
		KeyCap(Name(B, D), Cx, Cy, Size); return;
	}
	const FLinearColor Dark = DsPadArtRgb(26, 26, 28), Edge = DsPadArtRgb(196, 196, 198), Ink = DsPadArtRgb(240, 240, 240); const float R = Size * 0.46f;
	auto Ring = [&](const FLinearColor& Rim) { Disc(Cx, Cy, R, Rim); Disc(Cx, Cy, R * 0.84f, Dark); };
	switch (B)
	{
	case EBtn::Cross: case EBtn::Circle: case EBtn::Square: case EBtn::Triangle:
	{
		static const TCHAR* L[4] = { TEXT("A"), TEXT("B"), TEXT("X"), TEXT("Y") }; const int32 I = (int32)B - (int32)EBtn::Cross;
		const FLinearColor K[4] = { DsPadArtRgb(112, 194, 72), DsPadArtRgb(232, 74, 60), DsPadArtRgb(56, 132, 238), DsPadArtRgb(244, 192, 32) };
		Ring(K[I]); Text(L[I], Cx, Cy, Size * 0.56f, K[I], 1); return;
	}
	case EBtn::L1: case EBtn::R1:
		Round(Cx - Size * 0.6f, Cy - Size * 0.27f, Size * 1.2f, Size * 0.54f, Size * 0.22f, Edge); Round(Cx - Size * 0.55f, Cy - Size * 0.22f, Size * 1.1f, Size * 0.44f, Size * 0.18f, Dark);
		Text(B == EBtn::L1 ? TEXT("LB") : TEXT("RB"), Cx, Cy, Size * 0.36f, Ink, 1); return;
	case EBtn::L2: case EBtn::R2:
		Round(Cx - Size * 0.38f, Cy - Size * 0.46f, Size * 0.76f, Size * 0.92f, Size * 0.26f, Edge); Round(Cx - Size * 0.33f, Cy - Size * 0.41f, Size * 0.66f, Size * 0.82f, Size * 0.22f, Dark);
		Text(B == EBtn::L2 ? TEXT("LT") : TEXT("RT"), Cx, Cy + Size * 0.04f, Size * 0.34f, Ink, 1); return;
	case EBtn::L3: case EBtn::R3: case EBtn::LStick: case EBtn::RStick:
	{
		const bool bL = B == EBtn::L3 || B == EBtn::LStick, bPress = B == EBtn::L3 || B == EBtn::R3; Ring(Edge);
		if (!bPress) Disc(Cx, Cy, R * 0.6f, DsPadArtRgb(60, 60, 62));
		Text(bPress ? (bL ? TEXT("LS") : TEXT("RS")) : (bL ? TEXT("L") : TEXT("R")), Cx, Cy, Size * (bPress ? 0.34f : 0.44f), Ink, 1); return;
	}
	case EBtn::Options:
	{
		Ring(Edge); const float W = Size * 0.4f, T = Size * 0.06f; for (int32 I = -1; I <= 1; ++I) Rect(Cx - W / 2, Cy + I * Size * 0.12f - T / 2, W, T, Ink); return;
	}
	case EBtn::Create: case EBtn::Touchpad:
	{

		Ring(Edge); const float S = Size * 0.26f, T = Size * 0.05f;
		auto Box = [&](float X, float Y) { Rect(X, Y, S, T, Ink); Rect(X, Y + S - T, S, T, Ink); Rect(X, Y, T, S, Ink); Rect(X + S - T, Y, T, S, Ink); };
		Rect(Cx - S * 0.75f + T, Cy - S * 0.75f + T, S - 2 * T, S - 2 * T, Dark); Box(Cx - S * 0.75f, Cy - S * 0.75f); Rect(Cx - S * 0.25f + T, Cy - S * 0.25f + T, S - 2 * T, S - 2 * T, Dark); Box(Cx - S * 0.25f, Cy - S * 0.25f); return;
	}
	case EBtn::Up: case EBtn::Down: case EBtn::Left: case EBtn::Right: case EBtn::UpDown: case EBtn::LeftRight:
	{
		const float L = Size * 0.46f, W = Size * 0.3f, Bd = Size * 0.04f; const FLinearColor Off = DsPadArtRgb(70, 70, 72);
		Rect(Cx - L - Bd, Cy - W / 2 - Bd, 2 * (L + Bd), W + 2 * Bd, Dark); Rect(Cx - W / 2 - Bd, Cy - L - Bd, W + 2 * Bd, L - W / 2, Dark); Rect(Cx - W / 2 - Bd, Cy + W / 2 + Bd, W + 2 * Bd, L - W / 2, Dark);
		const bool bU = B == EBtn::Up || B == EBtn::UpDown, bD = B == EBtn::Down || B == EBtn::UpDown, bLf = B == EBtn::Left || B == EBtn::LeftRight, bR = B == EBtn::Right || B == EBtn::LeftRight;
		const float Arm = L - W / 2;
		Rect(Cx - W / 2, Cy - L, W, Arm, bU ? Ink : Off); Rect(Cx - W / 2, Cy + W / 2, W, Arm, bD ? Ink : Off); Rect(Cx - L, Cy - W / 2, Arm, W, bLf ? Ink : Off); Rect(Cx + W / 2, Cy - W / 2, Arm, W, bR ? Ink : Off); Rect(Cx - W / 2, Cy - W / 2, W, W, Off);
		return;
	}
	default: KeyCap(Name(B, D), Cx, Cy, Size); return;
	}
}

float UDsMenu::KeyW(const FString& N) const
{
	using namespace DsPad; const EDev D = Dev();
	const bool bGame = KeyUse == EUse::Game; if (N.StartsWith(TEXT("pad:"))) return D != EDev::Keys ? 1.f : KeyArtW(DsBind::Shown(ToKey(Parse(N.Mid(4)), KeyUse), bGame));
	if (D != EDev::Keys && FromKey(N, KeyUse) != EBtn::None) return 1.f;
	return KeyArtW(DsBind::Shown(N, bGame));
}
float UDsMenu::CapW(const FString& L) const { if (L.Len() < 2) return 0.92f; const FString S = DsWords::Own(L); TGuardValue<bool> Gr(bRaw, true); return FMath::Clamp((Width(S, 40) + 34) / 100, 0.92f, 1.9f); }
float UDsMenu::KeyArtW(const FString& S) const { TArray<FString> P; S.ParseIntoArray(P, TEXT("+")); float W = 0; for (const FString& K : P) W += DsPad::HasKeyArt(K) ? 1.f : FMath::Max(1.f, CapW(K) + 0.08f); return FMath::Max(1.f, W); }
void UDsMenu::KeyArt(const FString& S, float Cx, float Cy, float Size)
{
	TArray<FString> P; S.ParseIntoArray(P, TEXT("+")); const float Gap = P.Num() > 1 ? 1.1f : 1.f; float X = Cx - Size * Gap * KeyArtW(S) / 2;
	for (const FString& K : P) { const bool bArt = DsPad::HasKeyArt(K); const float W = Size * Gap * (bArt ? 1.f : FMath::Max(1.f, CapW(K) + 0.08f)); if (bArt) Tile(Files->UiTex(FString(TEXT("menu/key_")) + K), X + W / 2 - Size / 2, Cy - Size / 2, Size, Size, FLinearColor::White); else KeyCap(K, X + W / 2, Cy, Size); X += W; }
}

void UDsMenu::Key(const TCHAR* N, float Cx, float Cy, float Size) { Key(N, DsPad::EBtn::None, Cx, Cy, Size); }
void UDsMenu::Key(const TCHAR* N, DsPad::EBtn Pad, float Cx, float Cy, float Size)
{
	using namespace DsPad; if (!Files) return; FString S(N); const EDev D = Dev();
	if (S.StartsWith(TEXT("pad:"))) { const EBtn B = Parse(S.Mid(4)); if (D != EDev::Keys) { PadArt(B, D, Cx, Cy, Size); return; } S = ToKey(B, KeyUse); if (S.IsEmpty()) return; }
	else if (D != EDev::Keys) { const EBtn B = Pad != EBtn::None ? Pad : FromKey(S, KeyUse); if (B != EBtn::None) { PadArt(B, D, Cx, Cy, Size); return; } }
	KeyArt(DsBind::Shown(S, KeyUse == EUse::Game), Cx, Cy, Size);
}

void UDsMenu::WrappedKeyed(const FString& T0, float X, float Cy, float W, float Em, float Line, const FLinearColor& Col)
{
	const FString T = DsWords::Of(T0);
	if (!T.Contains(TEXT("{"))) { Wrapped(T, X, Cy, W, Em, Line, Col); return; }
	const float Kw = Em * 1.35f, Sp = Width(TEXT(" "), Em); const bool bRtl = DsWords::Rtl(); TGuardValue<bool> Gr(bRaw, true); struct FBit { bool bKey; FString S; float W; }; struct FWord { TArray<FBit> B; float W = 0; bool bGap = false; };
	auto Bits = [this, Em, Kw](const FString& S) { FWord O; auto Put = [&](bool bKey, const FString& Q) { if (Q.IsEmpty()) return; const float Bw = bKey ? Kw * KeyW(Q) : Width(Q, Em); O.B.Add({ bKey, Q, Bw }); O.W += Bw; }; FString R = S; int32 A0, B0; while (R.FindChar('{', A0) && R.FindChar('}', B0) && B0 > A0) { Put(false, R.Left(A0)); Put(true, R.Mid(A0 + 1, B0 - A0 - 1)); R = R.Mid(B0 + 1); } Put(false, R); return O; };
	TArray<FString> Paras, Ws; TArray<bool> Gap; T.ParseIntoArrayLines(Paras, false);
	for (const FString& Pa : Paras)
	{
		DsWords::Pieces(Pa, Ws, Gap); TArray<FWord> L; float Lw = 0;
		auto Lay = [&] { float Px = X; for (int32 I = 0; I < L.Num(); ++I) { const FWord& O = L[bRtl ? L.Num() - 1 - I : I]; if (I && (bRtl ? L[L.Num() - I].bGap : O.bGap)) Px += Sp; for (int32 N = 0; N < O.B.Num(); ++N) { const FBit& B = O.B[bRtl ? O.B.Num() - 1 - N : N]; if (B.bKey) Key(*B.S, Px + B.W / 2, Cy, Em * 1.25f); else Text(B.S, Px, Cy, Em, Col); Px += B.W; } } L.Reset(); Lw = 0; };
		for (int32 I = 0; I < Ws.Num(); ++I) { FWord O = Bits(Ws[I]); O.bGap = Gap[I]; const float G = L.Num() && O.bGap ? Sp : 0; if (L.Num() && Lw + G + O.W > W) { Lay(); Cy += Line; Lw = O.W; } else Lw += G + O.W; L.Add(MoveTemp(O)); }
		Lay(); Cy += Line;
	}
}
