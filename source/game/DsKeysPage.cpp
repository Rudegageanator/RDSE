#include "DsBind.h"
#include "DsMenu.h"
#include "DsPad.h"
#include "DsSound.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "TextureResource.h"
#include "UObject/StrongObjectPtr.h"

namespace DsKeysImpl
{
	using namespace DsBind;
	enum class ERow : uint8 { Head, Act, Speed, Turned, Reset };
	struct FRow { ERow Kind; const TCHAR* Name; EAct A = EAct::Count; };
	static bool bOn = false, bListen = false, bBad = false, bSure = false; static int32 Row = 1, Col = 0, Top = 0; static uint64 Began = 0, Took = 0; static FKey Last; static FString Told;

	static FLinearColor Rgb(int32 R, int32 G, int32 B, float A = 1) { FLinearColor L(FColor(R, G, B)); L.A = A; return L; }
	static const TArray<FRow>& Rows()
	{
		static TArray<FRow> L; if (L.Num()) return L;
		auto Put = [](const TCHAR* H, EAct From, EAct To) { L.Add({ ERow::Head, H }); for (int32 I = (int32)From; I <= (int32)To; ++I) L.Add({ ERow::Act, Name((EAct)I), (EAct)I }); };
		Put(TEXT("Movement"), EAct::Forward, EAct::Roll); Put(TEXT("Fighting"), EAct::Light, EAct::Lock); Put(TEXT("Items, Spells and Weapons"), EAct::Item, EAct::NextLeft);
		L.Add({ ERow::Head, TEXT("Mouse and View") }); L.Add({ ERow::Speed, TEXT("Mouse Speed") }); L.Add({ ERow::Turned, TEXT("Look Up / Down") }); L.Add({ ERow::Act, Name(EAct::ZoomIn), EAct::ZoomIn }); L.Add({ ERow::Act, Name(EAct::ZoomOut), EAct::ZoomOut });
		Put(TEXT("World"), EAct::Interact, EAct::Message); Put(TEXT("Menus"), EAct::MYes, EAct::MMore); L.Add({ ERow::Head, TEXT("All Keys") }); L.Add({ ERow::Reset, TEXT("Reset to Default") }); return L;
	}
	static const TArray<FKey>& All()
	{
		static TArray<FKey> L; if (L.Num()) return L; TArray<FKey> K; EKeys::GetAllKeys(K); static const TSet<FKey> Not = { EKeys::AnyKey, EKeys::Escape, EKeys::F11, EKeys::LeftCommand, EKeys::RightCommand, EKeys::LeftShift, EKeys::RightShift, EKeys::LeftControl, EKeys::RightControl, EKeys::LeftAlt, EKeys::RightAlt };
		for (const FKey& Q : K) if (!Not.Contains(Q) && !Q.IsGamepadKey() && !Q.IsTouch() && !Q.IsGesture() && !Q.IsAnalog() && !Q.IsDeprecated() && !Q.IsVirtual()) { const FString N = Q.ToString(); if (!N.StartsWith(TEXT("Android_")) && !N.StartsWith(TEXT("Global_")) && !N.StartsWith(TEXT("Virtual_"))) L.Add(Q); } return L;
	}
	static void Leave(const TCHAR* Cue, UDsMenu* M) { bListen = false; Took = GFrameCounter; DsSound::Ui(M->PC, Cue); }
	static void Listen(UDsMenu* M)
	{
		if (GFrameCounter <= Began) return; const APlayerController* C = M->PC; const FRow& R = Rows()[Row];
		if (C->WasInputKeyJustPressed(EKeys::Escape) || C->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right)) { Told.Empty(); Leave(TEXT("sys_cancel"), M); return; }
		auto Take = [&](const FKeys& K) { bool bDone = false; Told = Set(R.A, Col, K, bDone); bBad = !bDone; if (bDone) Leave(TEXT("sys_decide"), M); else { Last = FKey(); Began = GFrameCounter; DsSound::Ui(M->PC, TEXT("sys_cancel")); } };
		static const FKey Mods[6] = { EKeys::LeftShift, EKeys::RightShift, EKeys::LeftControl, EKeys::RightControl, EKeys::LeftAlt, EKeys::RightAlt };
		for (const FKey& K : Mods) if (C->WasInputKeyJustPressed(K)) Last = K;
		for (const FKey& K : All()) if (C->WasInputKeyJustPressed(K))
		{
			FKeys N; N.Key = K; if (Last.IsValid() && C->IsInputKeyDown(Last)) N.Mod = Last == EKeys::RightShift ? EKeys::LeftShift : Last == EKeys::RightControl ? EKeys::LeftControl : Last == EKeys::RightAlt ? EKeys::LeftAlt : Last; Take(N); return;
		}
		if (Last.IsValid() && C->WasInputKeyJustReleased(Last)) { FKeys N; N.Key = Last; Take(N); }
	}
	static void Start(UDsMenu* M) { bListen = true; bBad = bSure = false; Told.Empty(); Last = FKey(); Began = GFrameCounter; DsSound::Ui(M->PC, TEXT("sys_decide")); }

	struct FInk
	{
		int32 W, H; float K; TArray<float> G, L;
		FInk(int32 InW, int32 InH) : W(InW), H(InH), K(InW / 1300.f) { G.SetNumZeroed(W * H); L.SetNumZeroed(W * H); }
		void Seg(FVector2f A, FVector2f B, bool bLit, float Wide)
		{
			A *= K; B *= K; const float R = FMath::Max(0.6f, Wide * K / 2); TArray<float>& T = bLit ? L : G; const FVector2f D = B - A; const float Dd = FMath::Max(1e-6f, D.SizeSquared());
			const int32 X0 = FMath::Max(0, FMath::FloorToInt(FMath::Min(A.X, B.X) - R - 1)), X1 = FMath::Min(W - 1, FMath::CeilToInt(FMath::Max(A.X, B.X) + R + 1)), Y0 = FMath::Max(0, FMath::FloorToInt(FMath::Min(A.Y, B.Y) - R - 1)), Y1 = FMath::Min(H - 1, FMath::CeilToInt(FMath::Max(A.Y, B.Y) + R + 1));
			for (int32 Y = Y0; Y <= Y1; ++Y) for (int32 X = X0; X <= X1; ++X) { const FVector2f P(X + 0.5f, Y + 0.5f); const float S = FMath::Clamp(((P - A) | D) / Dd, 0.f, 1.f), C = FMath::Clamp(R + 0.5f - (P - A - D * S).Size(), 0.f, 1.f); float& Q = T[Y * W + X]; Q = FMath::Max(Q, C); }
		}
		void Line(std::initializer_list<FVector2f> P, bool bLit = false, float Wide = 1.6f, FVector2f Off = FVector2f(0, 0)) { const FVector2f* Q = P.begin(); for (int32 I = 0; I + 1 < (int32)P.size(); ++I) Seg(Q[I] + Off, Q[I + 1] + Off, bLit, Wide); }
		void Both(std::initializer_list<FVector2f> P)
		{
			const FVector2f* Q = P.begin(); const int32 N = (int32)P.size(); FVector2f Was = Q[0];
			for (int32 I = 0; I + 1 < N; ++I)
			{
				const FVector2f A = Q[FMath::Max(0, I - 1)], B = Q[I], C = Q[I + 1], E = Q[FMath::Min(N - 1, I + 2)];
				for (int32 J = 1; J <= 16; ++J) { const float T = J / 16.f; const FVector2f V = (B * 2 + (C - A) * T + (A * 2 - B * 5 + C * 4 - E) * (T * T) + (B * 3 - A - C * 3 + E) * (T * T * T)) * 0.5f; Seg(Was, V, false, 1.6f); Seg(FVector2f(1300 - Was.X, Was.Y), FVector2f(1300 - V.X, V.Y), false, 1.6f); Was = V; }
			}
		}
		void Ring(float X, float Y, float R) { FVector2f Was(X + R, Y); for (int32 I = 1; I <= 72; ++I) { const float A = 2 * UE_PI * I / 72; const FVector2f V(X + R * FMath::Cos(A), Y + R * FMath::Sin(A)); Seg(Was, V, false, 1.6f); Was = V; } }
	};
	static UTexture2D* Picture(int32 W, int32 H)
	{
		static TStrongObjectPtr<UTexture2D> T; static FIntPoint Was(0, 0); if (T.IsValid() && Was == FIntPoint(W, H)) return T.Get(); Was = FIntPoint(W, H); FInk I(W, H);
		I.Both({ { 650, 232 }, { 560, 232 }, { 470, 236 }, { 392, 246 }, { 318, 262 }, { 272, 290 }, { 240, 345 }, { 212, 430 }, { 190, 520 }, { 178, 610 }, { 182, 690 }, { 206, 745 }, { 248, 762 }, { 292, 742 }, { 338, 692 }, { 384, 644 }, { 436, 616 }, { 500, 608 }, { 570, 607 }, { 650, 607 } });
		I.Both({ { 470, 236 }, { 486, 262 }, { 520, 280 }, { 580, 286 }, { 612, 290 } }); I.Both({ { 262, 302 }, { 264, 262 }, { 300, 232 }, { 362, 214 }, { 430, 212 }, { 462, 222 }, { 470, 236 } });
		I.Both({ { 300, 232 }, { 301, 196 }, { 322, 160 }, { 362, 147 }, { 402, 156 }, { 424, 182 }, { 430, 212 } }); I.Both({ { 301, 214 }, { 340, 203 }, { 390, 197 }, { 428, 200 } });
		for (const FVector2f& P : { FVector2f(360, 350), FVector2f(800, 530) }) for (float R : { 70.f, 60.f, 44.f, 36.f }) I.Ring(P.X, P.Y, R);
		I.Ring(500, 530, 72); const float A = 19, B = 54; I.Line({ { -A, -B }, { A, -B }, { A, -A }, { B, -A }, { B, A }, { A, A }, { A, B }, { -A, B }, { -A, A }, { -B, A }, { -B, -A }, { -A, -A }, { -A, -B } }, false, 1.6f, FVector2f(500, 530));
		const FVector2f Y(930, 314), Bb(996, 380), Aa(930, 446), X(864, 380); for (const FVector2f& P : { Y, Bb, Aa, X }) { I.Ring(P.X, P.Y, 33); I.Ring(P.X, P.Y, 28); }
		I.Line({ { -11, 14 }, { 0, -14 }, { 11, 14 } }, false, 3, Aa); I.Line({ { -7, 5 }, { 7, 5 } }, false, 3, Aa); I.Line({ { -10, -14 }, { 10, 14 } }, false, 3, X); I.Line({ { 10, -14 }, { -10, 14 } }, false, 3, X);
		I.Line({ { -10, -14 }, { 0, 0 }, { 10, -14 } }, false, 3, Y); I.Line({ { 0, 0 }, { 0, 14 } }, false, 3, Y); I.Line({ { -8, -14 }, { -8, 14 }, { 4, 14 }, { 10, 8 }, { 9, 1 }, { 3, -1 }, { -8, -1 } }, false, 3, Bb); I.Line({ { 3, -1 }, { 8, -5 }, { 7, -12 }, { 2, -14 }, { -8, -14 } }, false, 3, Bb);
		I.Ring(650, 300, 30); I.Ring(650, 300, 24); I.Ring(590, 380, 17); I.Ring(710, 380, 17); I.Ring(650, 420, 13); for (float Q : { -5.f, 0.f, 5.f }) I.Line({ { 703, 380 + Q }, { 717, 380 + Q } }, false, 2);
		I.Line({ { 583, 374 }, { 592, 374 }, { 592, 382 }, { 583, 382 }, { 583, 374 } }, false, 1.4f); I.Line({ { 588, 378 }, { 597, 378 }, { 597, 386 }, { 588, 386 }, { 588, 378 } }, false, 1.4f);
		I.Line({ { 8, 56 }, { 290, 56 }, { 350, 176 } }, true, 2); I.Line({ { 8, 186 }, { 262, 186 }, { 330, 236 } }, true, 2); I.Line({ { 8, 316 }, { 296, 316 }, { 352, 346 } }, true, 2); I.Line({ { 8, 447 }, { 440, 447 }, { 498, 492 } }, true, 2); I.Line({ { 8, 577 }, { 400, 577 }, { 458, 532 } }, true, 2); I.Line({ { 8, 708 }, { 420, 708 }, { 496, 572 } }, true, 2); I.Line({ { 8, 838 }, { 462, 838 }, { 540, 540 } }, true, 2);
		I.Line({ { 1290, 56 }, { 1010, 56 }, { 950, 176 } }, true, 2); I.Line({ { 1290, 186 }, { 1038, 186 }, { 970, 236 } }, true, 2); I.Line({ { 1290, 316 }, { 964, 316 } }, true, 2); I.Line({ { 1290, 447 }, { 1044, 447 }, { 1014, 409 } }, true, 2); I.Line({ { 1290, 577 }, { 990, 577 }, { 946, 476 } }, true, 2); I.Line({ { 1290, 708 }, { 962, 708 }, { 870, 414 } }, true, 2); I.Line({ { 1290, 838 }, { 906, 838 }, { 804, 540 } }, true, 2); I.Line({ { 783, 172 }, { 716, 362 } }, true, 2);
		UTexture2D* N = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8); if (!N) return nullptr; FTexture2DMipMap& Mip = N->GetPlatformData()->Mips[0]; FColor* D = (FColor*)Mip.BulkData.Lock(LOCK_READ_WRITE);
		for (int32 Q = 0; Q < W * H; ++Q) { const float Gr = I.G[Q], Wh = I.L[Q], Al = 1 - (1 - Gr) * (1 - Wh), V = Al > 0 ? (165 * Gr * (1 - Wh) + 255 * Wh) / Al : 165; const uint8 C = (uint8)FMath::RoundToInt(V); D[Q] = FColor(C, C, C, (uint8)FMath::RoundToInt(Al * 255)); }
		Mip.BulkData.Unlock(); N->Filter = TF_Bilinear; N->AddressX = N->AddressY = TA_Clamp; N->UpdateResource(); T.Reset(N); return N;
	}
}

bool DsBind::Busy() { using namespace DsKeysImpl; return bListen || Took == GFrameCounter; }
bool DsKeys::IsOpen() { using namespace DsKeysImpl; return bOn; }
bool DsKeys::Listens() { using namespace DsKeysImpl; return bListen; }
void DsKeys::Open() { using namespace DsKeysImpl; bOn = true; bListen = bBad = bSure = false; Row = 1; Col = Top = 0; Told.Empty(); }
void DsKeys::Close() { using namespace DsKeysImpl; bOn = bListen = false; Told.Empty(); }

void DsKeys::Xbox(UDsMenu* M, float X, float Y, float W, float H)
{
	const int32 Pw = FMath::Clamp(FMath::RoundToInt(W * M->U), 64, 4096), Ph = FMath::Clamp(FMath::RoundToInt(H * M->U), 64, 4096); UTexture2D* T = DsKeysImpl::Picture(Pw, Ph); if (!T || !T->GetResource() || !M->C) return;
	FCanvasTileItem I(FVector2D(FMath::RoundToFloat(M->Ox + X * M->U), FMath::RoundToFloat(M->Oy + Y * M->U)), T->GetResource(), FVector2D(Pw, Ph), FLinearColor(1, 1, 1, M->A)); I.BlendMode = SE_BLEND_Translucent; M->C->DrawItem(I);
}

void DsKeys::Short(UDsMenu* M, float Y0, bool bLit)
{
	using namespace DsKeysImpl; const FLinearColor K = bLit ? Rgb(176, 176, 173) : Rgb(120, 120, 118), Ln = Rgb(255, 255, 255, 0.1f);
	const TPair<const TCHAR*, FString> L[] = { { TEXT("Move"), Shown(TEXT("wasd"), true) }, { Name(EAct::Walk), Pic(EAct::Walk) }, { Name(EAct::Roll), Pic(EAct::Roll) }, { Name(EAct::Light), Pic(EAct::Light) }, { Name(EAct::Heavy), Pic(EAct::Heavy) }, { Name(EAct::Guard), Pic(EAct::Guard) }, { Name(EAct::LeftUse), Pic(EAct::LeftUse) }, { Name(EAct::Two), Pic(EAct::Two) }, { Name(EAct::Lock), Pic(EAct::Lock) }, { Name(EAct::Item), Pic(EAct::Item) },
		{ TEXT("Look"), TEXT("mouse") }, { Name(EAct::NextItem), Pic(EAct::NextItem) }, { Name(EAct::NextSpell), Pic(EAct::NextSpell) }, { Name(EAct::NextRight), Pic(EAct::NextRight) }, { Name(EAct::NextLeft), Pic(EAct::NextLeft) }, { TEXT("Zoom"), Shown(TEXT("wheel"), true) }, { Name(EAct::Interact), Pic(EAct::Interact) }, { Name(EAct::Menu), Pic(EAct::Menu) }, { Name(EAct::Message), Pic(EAct::Message) } };
	for (int32 I = 0; I < (int32)UE_ARRAY_COUNT(L); ++I) { const float X = I < 10 ? 1168 : 2222, Y = Y0 + (I % 10) * 84; M->Text(L[I].Key, X, Y, 42, K); M->Rect(X, Y + 40, 930, 2, Ln); M->KeyArt(L[I].Value, X + 900 - 31 * M->KeyArtW(L[I].Value), Y, 62); }
}

void DsKeys::Draw(UDsMenu* M)
{
	using namespace DsKeysImpl; if (!bOn || !M || !M->C || !M->PC) return; const TArray<FRow>& R = Rows(); const int32 See = 20; const float X0 = 250, Wd = 2330, Y0 = 440, St = 78, Cx[2] = { 1760, 2270 }, Cw = 480;
	auto Next = [&R](int32 From, int32 D) { for (int32 I = From + D; R.IsValidIndex(I); I += D) if (R[I].Kind != ERow::Head) return I; return From; };
	if (bListen) Listen(M);
	else
	{
		const int32 WasR = Row, WasC = Col, D = (int32)M->Hit({ EKeys::S, EKeys::Down, EKeys::Gamepad_DPad_Down, EKeys::MouseScrollDown }) - (int32)M->Hit({ EKeys::W, EKeys::Up, EKeys::Gamepad_DPad_Up, EKeys::MouseScrollUp }), S = (int32)M->Hit({ EKeys::D, EKeys::Right, EKeys::Gamepad_DPad_Right }) - (int32)M->Hit({ EKeys::A, EKeys::Left, EKeys::Gamepad_DPad_Left });
		if (D) Row = Next(Row, D); bool bGo = M->Hit({ EKeys::E, EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom }); int32 Step = S;
		for (int32 V = 0; V < See && R.IsValidIndex(Top + V); ++V)
		{
			const int32 I = Top + V; const float Y = Y0 + V * St; if (R[I].Kind == ERow::Head || !M->Over(X0, Y - St / 2, Wd, St) || !(M->bMoved || M->bClick)) continue; Row = I; const bool bAt1 = M->Mx > (Cx[0] + Cx[1]) / 2; if (R[I].Kind == ERow::Act) Col = bAt1;
			if (M->bClick) { if (R[I].Kind == ERow::Act) bGo = M->Mx > Cx[0] - Cw / 2; else if (R[I].Kind == ERow::Reset) bGo = true; else if (M->Mx > Cx[0] - Cw / 2) Step = M->Mx < (Cx[0] + Cx[1]) / 2 ? -1 : 1; }
		}
		if (R[Row].Kind == ERow::Act && Step) Col = FMath::Clamp(Col + Step, 0, 1);
		if (Row != WasR || Col != WasC) { Told.Empty(); bSure = bBad = false; if (!bGo) DsSound::Ui(M->PC, TEXT("sys_cursor")); }
		switch (R[Row].Kind)
		{
		case ERow::Act:
			if (bGo) Start(M); else if (M->PC->WasInputKeyJustPressed(EKeys::Delete) || M->Hit({ EKeys::Gamepad_FaceButton_Left })) { bool bDone = false; Told = Clear(R[Row].A, Col, bDone); bBad = !bDone && !Told.IsEmpty(); DsSound::Ui(M->PC, TEXT("sys_cancel")); } break;
		case ERow::Speed: if (bGo && !Step) Step = 1; if (Step) { DsOpt::Sens = FMath::Clamp(DsOpt::Sens + Step, 2, 30); DsOpt::Save(); DsSound::Ui(M->PC, TEXT("sys_cursor")); } break;
		case ERow::Turned: if (Step || bGo) { DsOpt::bInvert ^= 1; DsOpt::Save(); DsSound::Ui(M->PC, TEXT("sys_cursor")); } break;
		case ERow::Reset: if (bGo) { if (!Changed()) Told = TEXT("Every key is as it came."); else if (!bSure) { bSure = true; Told.Empty(); } else { DsBind::Reset(); bSure = false; Told = TEXT("Every key is as it came."); } DsSound::Ui(M->PC, TEXT("sys_decide")); } break;
		default: break;
		}
	}
	const int32 Up = R[FMath::Max(0, Row - 1)].Kind == ERow::Head ? Row - 1 : Row; if (Up < Top) Top = Up; if (Row >= Top + See) Top = Row - See + 1; Top = FMath::Clamp(Top, 0, FMath::Max(0, R.Num() - See));
	const FLinearColor Lit = Rgb(238, 238, 236), Dim = Rgb(170, 170, 167), Gold = Rgb(200, 184, 122), Faint = Rgb(255, 255, 255, 0.09f), Red = Rgb(214, 96, 78);
	M->Rect(X0 - 30, 292, Wd + 60, Y0 - St / 2 - 292 + See * St + 24, FLinearColor(0, 0, 0, 0.6f)); M->Rect(2690, 292, 900, Y0 - St / 2 - 292 + See * St + 24, FLinearColor(0, 0, 0, 0.6f));
	M->Text(TEXT("Keyboard and Mouse"), X0 + 10, 346, 50, Gold); M->Text(TEXT("Key"), Cx[0], 346, 40, Dim, 1); M->Text(TEXT("Second Key"), Cx[1], 346, 40, Dim, 1);
	for (int32 V = 0; V < See && R.IsValidIndex(Top + V); ++V)
	{
		const int32 I = Top + V; const FRow& Q = R[I]; const float Y = Y0 + V * St; const bool bS = I == Row;
		if (Q.Kind == ERow::Head) { M->Text(Q.Name, X0 + 10, Y + 8, 44, Gold); M->Rect(X0 + 10, Y + St / 2 - 3, Wd - 20, 2, Rgb(200, 184, 122, 0.35f)); continue; }
		if (bS) M->Water(X0, Y - St / 2 + 2, Wd, St - 4, Rgb(8, 60, 52), Rgb(5, 24, 21), Rgb(60, 150, 130, 0.16f), 2600); else M->Rect(X0 + 10, Y + St / 2 - 1, Wd - 20, 1, Faint);
		M->Text(Q.Name, X0 + 60, Y, 44, bS ? Lit : Dim);
		if (Q.Kind == ERow::Act) for (int32 C = 0; C < 2; ++C)
		{
			const bool bC = bS && C == Col; if (bC) { M->Rect(Cx[C] - Cw / 2, Y - St / 2 + 5, Cw, St - 10, bListen ? Rgb(96, 78, 24, 0.75f) : Rgb(70, 150, 130, 0.35f)); const FLinearColor Ed = bListen ? Rgb(220, 186, 96) : Rgb(140, 220, 200); M->Rect(Cx[C] - Cw / 2, Y - St / 2 + 5, Cw, 3, Ed); M->Rect(Cx[C] - Cw / 2, Y + St / 2 - 8, Cw, 3, Ed); }
			if (bC && bListen) { M->Text(TEXT("Press a key"), Cx[C], Y, 42, Rgb(236, 208, 128, 0.55f + 0.45f * FMath::Abs(FMath::Sin((float)FMath::Fmod(FPlatformTime::Seconds(), 1000.0) * 3))), 1); continue; }
			const FKeys K = Get(Q.A, C); if (K.Any()) M->KeyArt(PicOf(K), Cx[C], Y, 64); else if (!C && !Get(Q.A, 1).Any()) M->Text(TEXT("No key"), Cx[C], Y, 40, Red, 1); else M->Text(TEXT("-"), Cx[C], Y, 40, Rgb(96, 96, 94), 1);
		}
		else if (Q.Kind != ERow::Reset)
		{
			const float Mid = (Cx[0] + Cx[1]) / 2; M->Text(Q.Kind == ERow::Speed ? FString::FromInt(DsOpt::Sens) : FString(DsOpt::bInvert ? TEXT("Inverted") : TEXT("Normal")), Mid, Y, 44, bS ? Lit : Dim, 1); const FLinearColor Ar = bS ? Rgb(170, 142, 62) : Rgb(92, 80, 38);
			M->ImgC(TEXT("LevelUp_AttributeArrow_L"), Mid - 330, Y - 2, Ar, 0.55f); M->ImgC(TEXT("LevelUp_AttributeArrow_R"), Mid + 330, Y - 2, Ar, 0.55f);
		}
	}
	{ const float H0 = See * St - 16, Part = H0 * See / R.Num(); M->Rect(X0 + Wd + 12, Y0 - St / 2 + 4, 6, H0, Rgb(255, 255, 255, 0.08f)); M->Rect(X0 + Wd + 12, Y0 - St / 2 + 4 + (H0 - Part) * Top / FMath::Max(1, R.Num() - See), 6, Part, Rgb(200, 184, 122, 0.7f)); }
	const FRow& Q = R[Row]; const float Rx = 2740, Rw = 800; M->Text(Q.Name, Rx, 380, 54, Gold); M->Rect(Rx, 424, Rw, 2, Rgb(200, 184, 122, 0.4f));
	if (bListen)
	{
		M->Wrapped(TEXT("Press the key or mouse button you want."), Rx, 500, Rw, 46, 60, Lit); M->Wrapped(TEXT("For two together, hold Shift, Ctrl or Alt and press the other one."), Rx, 700, Rw, 42, 56, Dim); M->WrappedKeyed(TEXT("{esc} leaves it as it was."), Rx, 900, Rw, 42, 56, Dim);
	}
	else
	{
		M->Wrapped(Q.Kind == ERow::Act ? FString(Says(Q.A)) : Q.Kind == ERow::Speed ? FString(TEXT("How fast the view turns with the mouse.")) : Q.Kind == ERow::Turned ? FString(TEXT("Inverted: pushing the mouse forward looks down.")) : FString(bSure ? TEXT("Really? Press it again to put every key back.") : TEXT("Puts every key back to how it came.")), Rx, 500, Rw, 44, 58, bSure ? Rgb(236, 208, 128) : Lit);
		if (Q.Kind == ERow::Act) { M->WrappedKeyed(TEXT("{E} or a click changes the key."), Rx, 860, Rw, 42, 58, Dim); M->WrappedKeyed(DsPad::Dev() == DsPad::EDev::Keys ? TEXT("{Del} takes it away.") : TEXT("{pad:Square} takes it away."), Rx, 930, Rw, 42, 58, Dim); }
		if (Q.Kind == ERow::Act && Q.A >= EAct::MYes) M->Wrapped(TEXT("In menus the arrow keys, Enter, Esc and the mouse always work as well."), Rx, 1060, Rw, 42, 56, Dim);
	}
	if (!Told.IsEmpty()) M->Wrapped(Told, Rx, 1320, Rw, 44, 58, bBad ? Red : Rgb(140, 220, 200));
	if (bListen) M->Legend({ { TEXT("esc"), TEXT("Cancel") } }); else if (Q.Kind == ERow::Act) M->Legend({ { TEXT("Del"), TEXT("Remove") }, { TEXT("E"), TEXT("Change") }, { TEXT("space"), TEXT("Back") } }); else M->Legend({ { TEXT("E"), TEXT("Choose") }, { TEXT("space"), TEXT("Back") } });
}
