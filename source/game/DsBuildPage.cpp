#include "DsBuildPage.h"
#include "DsData.h"
#include "DsMenu.h"
#include "DsPad.h"
#include "DsWhere.h"
#include "DsWords.h"
#include "Async/Async.h"
#include "BinkMediaPlayer.h"
#include "BinkMediaTexture.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "ImageUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/ScopeLock.h"
#include "MoviePlayer.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/SlateBrush.h"
#include "TextureResource.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SLeafWidget.h"
#include <atomic>
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

namespace DsBuildPageImpl
{

	struct FStage { const TCHAR* Map; const TCHAR* Name; float Load, Views; TArray<FString> Films; };
	static const TArray<FStage>& Stages()
	{
		static const TArray<FStage> S = [] { TArray<FStage> A = {
			{ TEXT("Tutorial"), DSW(6EC8D8E8), 42, 5, {} },
			{ TEXT("TutorialDragon"), DSW(7ACD68FA), 16, 1, { TEXT("2-4_dragon_god_archstone") } },
			{ TEXT("Nexus"), DSW(75798B88), 33, 8, { TEXT("nexus") } },
			{ TEXT("Boletaria"), DSW(7EEE194A), 107, 76, { TEXT("1-1_boletarian_palace"), TEXT("1-2_phalanx_archstone"), TEXT("1-3_tower_knight_archstone"), TEXT("1-4_penetrator_archstone"), TEXT("1-5_flase_king_archstone") } },
			{ TEXT("Stonefang"), DSW(7AEE12FE), 88, 30, { TEXT("2-1_stonefang_tunnel"), TEXT("2-2_armor_spider"), TEXT("2-3_flamelurker"), TEXT("2-4_dragon_god_archstone") } },
			{ TEXT("Latria"), DSW(7CEE1624), 61, 45, { TEXT("3-1_tower_of_latria"), TEXT("3-2_fools_idol"), TEXT("3-3_maneater"), TEXT("3-4_old_monk") } },
			{ TEXT("Storms"), DSW(7DEE17B7), 46, 23, { TEXT("4-1_shrine_of_storms"), TEXT("4-2_adjudicator_archstone"), TEXT("4-3_old_hero"), TEXT("4-4_storm_king_archstone") } },
			{ TEXT("Valley"), DSW(7BEE1491), 48, 37, { TEXT("5-1_valley_of_defilement"), TEXT("5-2_leechmonger_archstone"), TEXT("5-3_dirty_colossus_archstone"), TEXT("5-4_maiden_astraea") } } };
			A.RemoveAll([](const FStage& X) { return !DsWhere::Has(X.Map); }); return A; }();
		return S;
	}

	static FCriticalSection Gate;
	static bool bOpen = false;

	static double Clock = 0, Real = 0, First = 0, OutAt = 0;

	enum class EPart : uint8 { Before, Load, Views };
	static int32 At = -1; static EPart Part = EPart::Before; static double PartAt = 0, Spent = 0, Planned = 0, NameAt = 0; static float ViewShare = 0, Best = 0; static TArray<bool> Done; static int32 Minutes = 0;

	static int32 Drawn = 0; static double Stood = 0;
	static float Pace() { return FMath::Clamp(float((Spent + 150) / (Planned + 150)), 0.3f, 5.f); }
	static void EndPart()
	{
		if (At >= 0 && Part != EPart::Before)
		{
			const double T = FPlatformTime::Seconds() - PartAt; Spent += T; Planned += Part == EPart::Load ? Stages()[At].Load : Stages()[At].Views;
			UE_LOG(LogTemp, Display, TEXT("Ds: build page, %s of %s: %.1f s, %d pictures of the page (%.0f a second), longest stand %.2f s"), Part == EPart::Load ? TEXT("load") : TEXT("views"), Stages()[At].Map, T, Drawn, Drawn / FMath::Max(0.001, T), Stood);
		}
		PartAt = FPlatformTime::Seconds(); Drawn = 0; Stood = 0;
	}
	static float Share()
	{
		float Sum = 0, Got = 0; const TArray<FStage>& S = Stages(); for (int32 I = 0; I < S.Num(); ++I) { Sum += S[I].Load + S[I].Views; if (Done[I]) Got += S[I].Load + S[I].Views; }
		if (At >= 0 && !Done[At])
		{

			if (Part == EPart::Load) { const float E = FMath::Max(1.f, S[At].Load * Pace()), T = float(FPlatformTime::Seconds() - PartAt); Got += S[At].Load * (T < 0.8f * E ? T / E : 1 - 0.2f * FMath::Exp(-(T - 0.8f * E) / (0.4f * E))); }
			else if (Part == EPart::Views) Got += S[At].Load + S[At].Views * ViewShare;
		}
		Best = FMath::Max(Best, Got / FMath::Max(1.f, Sum)); return FMath::Clamp(Best, 0.f, 1.f);
	}
	static float Left()
	{
		const TArray<FStage>& S = Stages(); const float P = Pace(); float R = 0; for (int32 I = 0; I < S.Num(); ++I) if (!Done[I] && I != At) R += (S[I].Load + S[I].Views) * P;
		if (At >= 0 && !Done[At]) { const float T = float(FPlatformTime::Seconds() - PartAt), E = S[At].Load * P; R += Part == EPart::Views ? S[At].Views * P * (1 - ViewShare) : FMath::Max(E - T, 0.1f * E) + S[At].Views * P; } return R;
	}
	static FString TimeLeft()
	{
		const float R = Left(); if (R < 40) { Minutes = 0; return DsWords::Of(TEXT("Less than a minute left")); } const int32 M = FMath::CeilToInt(R / 60); if (Minutes <= 0 || M < Minutes || M > Minutes + 1) Minutes = M; return Minutes <= 1 ? FString(DsWords::Of(TEXT("About a minute left"))) : DsWords::Fill(TEXT("About %d minutes left"), { FString::FromInt(Minutes) });
	}

	static std::atomic<bool> bStop{ false }, bSkip{ false }, bSony{ false }, bXbox{ false }; static std::atomic<float> Hold{ 0 }; static TFuture<void> Watcher;
	static void Watch(float TestAt)
	{
		const double T0 = FPlatformTime::Seconds(); double Was = T0; bool bFree = false;
		while (!bStop)
		{
			const double Now = FPlatformTime::Seconds(); const float Dt = FMath::Min(0.1f, float(Now - Was)); Was = Now; bool b = false, bS = false, bX = false;
			DsPad::Peek(b, bS, bX); bSony = bS; bXbox = bX;
#if PLATFORM_WINDOWS

			for (const int32 K : { VK_SPACE, VK_RETURN, (int32)'E' }) b |= (GetAsyncKeyState(K) & 0x8000) != 0;
			DWORD Pid = 0; if (HWND H = GetForegroundWindow()) GetWindowThreadProcessId(H, &Pid); if (Pid != GetCurrentProcessId()) b = false;
#endif
			if (!b) bFree = true; else if (!bFree) b = false;
			if (TestAt > 0 && Now - T0 > TestAt) b = true;
			const float H = FMath::Clamp(Hold.load() + (b ? Dt : -Dt * 2), 0.f, 1.f); Hold = bSkip ? 1.f : H; if (H >= 1 && !bSkip) { bSkip = true; UE_LOG(LogTemp, Display, TEXT("Ds: the shader build is skipped")); }
			FPlatformProcess::Sleep(0.015f);
		}
		DsPad::PeekEnd();
	}

	static FString File(const FString& Film) { return DsWhere::Film(TEXT("archstonetravel/fullscreen/") + Film); }
	struct FSlot { TStrongObjectPtr<UBinkMediaPlayer> P; TStrongObjectPtr<UBinkMediaTexture> T; FSlateBrush B; std::atomic<int32> Frame{ -1 }; };
	static FSlot Slots[2]; static bool bFilms = false, bWasLoading = false;
	static TStrongObjectPtr<UTexture2D> Art, Fog; static FSlateBrush ArtB, FogB, RingB, SpaceB, CrossB;

	static void Film(TFunction<void()> F) { if (IsInGameThread()) { F(); return; } ENQUEUE_RENDER_COMMAND(DsBuildFilm)([F = MoveTemp(F)](FRHICommandListImmediate&) { F(); }); }
	static void Ask(int32 I, const FString& Name) { FSlot* S = &Slots[I]; UBinkMediaPlayer* P = S->P.Get(); const FString F = File(Name); S->Frame = -1; Film([S, P, F] { if (P->GetUrl() != F) P->OpenUrl(F); P->SetLooping(true); P->Play(); S->Frame = -1; }); }
	static void Rest(int32 I) { UBinkMediaPlayer* P = Slots[I].P.Get(); Film([P] { P->Pause(); }); }

	static void Drive(int32 I)
	{
		FSlot* S = &Slots[I]; UBinkMediaPlayer* P = S->P.Get(); UBinkMediaTexture* T = S->T.Get(); if (!P || !T) return; if (IsInGameThread()) { S->Frame = P->IsPlaying() ? int32(P->GetTime().GetTotalSeconds() * 30) : -1; return; }
		ENQUEUE_RENDER_COMMAND(DsBuildDrive)([S, P, T](FRHICommandListImmediate& Cmd)
		{
			FTextureResource* R = T->GetResource(); FRHITexture* X = R ? R->TextureRHI.GetReference() : nullptr; if (!X || !P->bnk) return;
			P->UpdateTexture(nullptr, Cmd, X, X->GetNativeResource(), X->GetSizeX(), X->GetSizeY(), false, T->Tonemap, int32(T->OutputNits), T->Alpha, T->DecodeSRGB, X->GetFormat() != PF_B8G8R8A8); S->Frame = P->IsPlaying() ? int32(P->GetTime().GetTotalSeconds() * 30) : -1;
		});
	}

	struct FShot { int32 Src = -1, Move = 0; double Born = 0; float Len = 20; };
	static FShot Old, Cur, Next; static bool bNext = false, bTurn = false; static int32 FilmAt = 0, ArtAt = 0, Taken = 0; static double Asked = 0; static constexpr double Melt = 1.6;

	static void TakeArt() { Next = FShot(); Next.Src = 2; Next.Move = 4 + ArtAt++ % 3; Next.Len = Next.Move == 4 ? 34 : 24; }
	static void Direct()
	{
		if (Old.Src >= 0 && Clock - Cur.Born > Melt + 0.1) { if (Old.Src < 2) Rest(Old.Src); Old.Src = -1; }
		const double Age = Clock - Cur.Born;
		if (!bNext && Old.Src < 0 && (Cur.Src < 0 || bTurn || Age > Cur.Len - 2.5))
		{
			const TArray<FString>* F = At >= 0 && bFilms ? &Stages()[At].Films : nullptr; bNext = true; Asked = Clock;
			if (F && F->Num()) { Next = FShot(); Next.Src = Cur.Src == 0 ? 1 : 0; Next.Move = Taken % 4; Ask(Next.Src, (*F)[FilmAt++ % F->Num()]); } else TakeArt();
		}
		for (int32 I = 0; I < 2 && bFilms; ++I) if (Old.Src == I || Cur.Src == I || (bNext && Next.Src == I)) Drive(I);
		if (!bNext) return; const bool bDue = Cur.Src < 0 || (bTurn ? Age > 4 : Age >= Cur.Len), bReady = Next.Src == 2 || Slots[Next.Src].Frame > 2;
		if (bDue && !bReady && Clock - Asked > 8) { UE_LOG(LogTemp, Warning, TEXT("Ds: a painting of the build page did not come, the key art stands in")); TakeArt(); return; }
		if (bDue && bReady) { Old = Cur; Cur = Next; Cur.Born = Clock; bNext = bTurn = false; ++Taken; }
	}

	static void Way(int32 Move, float Wide, float K, float& Z, FVector2f& P)
	{
		auto L = [K](float A, float B) { return A + (B - A) * K; }; float Zn = 1.1f, Zw = 1; FVector2f Pn(0.5f, 0.5f), Pw(0.5f, 0.5f);
		switch (Move)
		{
		case 0: Pn = { L(0.05f, 0.95f), L(0.2f, 0.7f) }; Pw.Y = L(0.12f, 0.78f); break;
		case 1: Zn = L(1.f, 1.12f); Pw.Y = L(0.88f, 0.22f); break;
		case 2: Pn = { L(0.95f, 0.05f), L(0.7f, 0.25f) }; Pw.Y = L(0.2f, 0.85f); break;
		case 3: Zn = L(1.12f, 1.f); Pw.Y = L(0.8f, 0.15f); break;

		case 4: Zn = 1.14f; Pn = { 0.5f, L(0, 1) }; Pw.Y = L(0, 0.92f); break;
		case 5: Zn = 1.45f; Pn = { L(0.35f, 0.65f), L(0.06f, 0.24f) }; Zw = 1.2f; Pw = { L(0.3f, 0.7f), L(0.03f, 0.3f) }; break;
		default: Zn = 1.45f; Pn = { L(0.62f, 0.4f), L(0.95f, 0.7f) }; Zw = 1.2f; Pw = { L(0.65f, 0.4f), L(0.97f, 0.6f) }; break;
		}
		Z = FMath::Lerp(Zn, Zw, Wide); P = FMath::Lerp(Pn, Pw, Wide);
	}

	struct FGlyph { float X, Y, W, H, Ox, Oy, Adv; };
	struct FFace { int32 Em = 0; float Tw = 1, Th = 1; bool bOn = false; FSlateBrush B; TMap<int32, FGlyph> G; };
	static TArray<FFace> Faces;
	static void ReadFont()
	{
		TArray<FString> L; if (Faces.Num() || !FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / (DsWords::Font().IsEmpty() ? FString(TEXT("Ds/ui/menu/font.txt")) : TEXT("Ds/ui/menu/font_") + DsWords::Font() + TEXT(".txt")))) || !L.Num()) return;
		const int32 N = FCString::Atoi(*L[0]); Faces.SetNum(N); for (int32 I = 0; I < N; ++I) Faces[I].Em = FCString::Atoi(*L[I + 1]);
		for (int32 I = N + 1; I < L.Num(); ++I) { TArray<FString> P; L[I].ParseIntoArray(P, TEXT(" ")); if (P.Num() < 9) continue; auto F = [&P](int32 K) { return (float)FCString::Atof(*P[K]); }; if (Faces.IsValidIndex((int32)F(0))) Faces[(int32)F(0)].G.Add((int32)F(1), { F(2), F(3), F(4), F(5), F(6), F(7), F(8) }); }
	}
	static void Put(FSlateBrush& B, UTexture* T) { B.SetResourceObject(T); B.DrawAs = ESlateBrushDrawType::Image; if (T) B.ImageSize = FVector2D(T->GetSurfaceWidth(), T->GetSurfaceHeight()); }

	static void Sharpen(UDsFiles* F)
	{
		FVector2D S(1920, 1080); if (!F || !GEngine || !GEngine->GameViewport) return; GEngine->GameViewport->GetViewportSize(S); const float Px = float(FMath::Min(S.X / 3840, S.Y / 2160)); static float Was = -1; if (Px <= 0 || FMath::Abs(Px - Was) < 0.001f) return; Was = Px;
		for (const float Em : { 120.f, 44.f, 40.f, 36.f }) { int32 K = 0; while (K + 1 < Faces.Num() && Faces[K].Em < Em * Px * 0.98f) ++K; if (!Faces.IsValidIndex(K) || Faces[K].bOn) continue; if (UTexture2D* T = F->UiTex(TEXT("menu/font_") + (DsWords::Font().IsEmpty() ? FString() : DsWords::Font() + TEXT("_")) + FString::FromInt(Faces[K].Em))) { Put(Faces[K].B, T); Faces[K].Tw = T->GetSizeX(); Faces[K].Th = T->GetSizeY(); Faces[K].bOn = true; } }
	}

	static FColor Ink(int32 R, int32 G, int32 B, float A = 1) { return FColor((uint8)R, (uint8)G, (uint8)B, (uint8)FMath::Clamp(FMath::RoundToInt(A * 255), 0, 255)); }
	struct FPen
	{
		FSlateWindowElementList& Out; int32 L; float W, H, Px, U, Ox, Oy; FSlateRenderTransform X; TArray<FSlateVertex> V; TArray<SlateIndex> I;
		FPen(const FGeometry& G, FSlateWindowElementList& O, int32 InL) : Out(O), L(InL), X(G.GetAccumulatedRenderTransform())
		{
			const FVector2f S(G.GetLocalSize()); W = FMath::Max(1.f, S.X); H = FMath::Max(1.f, S.Y); Px = G.Scale; U = FMath::Min(W / 3840, H / 2160); Ox = (W - 3840 * U) / 2; Oy = (H - 2160 * U) / 2;
		}
		void Dot(float Qx, float Qy, float Tu, float Tv, const FColor& C) { V.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(X, FVector2f(Qx, Qy), FVector2f(Tu, Tv), C)); }

		void Quad(float X0, float Y0, float X1, float Y1, float U0, float V0, float U1, float V1, const FColor& A, const FColor& B)
		{
			const SlateIndex N = (SlateIndex)V.Num(); Dot(X0, Y0, U0, V0, A); Dot(X1, Y0, U1, V0, A); Dot(X0, Y1, U0, V1, B); Dot(X1, Y1, U1, V1, B); for (const int32 K : { 0, 1, 2, 2, 1, 3 }) I.Add(N + (SlateIndex)K);
		}
		void Done(const FSlateBrush* B)
		{
			if (!I.Num()) return; const FSlateResourceHandle R = B && B->GetResourceObject() ? FSlateApplication::Get().GetRenderer()->GetResourceHandle(*B) : FSlateResourceHandle(); FSlateDrawElement::MakeCustomVerts(Out, L++, R, V, I, nullptr, 0, 0); V.Reset(); I.Reset();
		}
		void Fill(const FColor& C) { Quad(0, 0, W, H, 0, 0, 1, 1, C, C); Done(nullptr); }

		void Pic(const FSlateBrush& B, float Cx, float Cy, float Z, const FColor& C) { if (!B.GetResourceObject()) return; const float X0 = Ox + (Cx - Z / 2) * U, Y0 = Oy + (Cy - Z / 2) * U; Quad(X0, Y0, X0 + Z * U, Y0 + Z * U, 0, 0, 1, 1, C, C); Done(&B); }

		void Pie(const FSlateBrush* B, float Cx, float Cy, float R, float Turn, const FColor& C)
		{
			const int32 N = FMath::Max(1, FMath::CeilToInt(64 * FMath::Clamp(Turn, 0.f, 1.f))); if (Turn <= 0) return; const float Mx = Ox + Cx * U, My = Oy + Cy * U; const SlateIndex M = (SlateIndex)V.Num(); Dot(Mx, My, 0.5f, 0.5f, C);
			for (int32 K = 0; K <= N; ++K) { const float A = 2 * UE_PI * Turn * K / N, S = FMath::Sin(A), Q = -FMath::Cos(A); Dot(Mx + S * R * U, My + Q * R * U, 0.5f + 0.5f * S, 0.5f + 0.5f * Q, C); if (K) { I.Add(M); I.Add(M + (SlateIndex)K); I.Add(M + (SlateIndex)K + 1); } } Done(B);
		}
		static float Width(const FString& T0, float Em) { const FString T = DsWords::Shape(DsWords::Of(T0)); float S = 0; if (Faces.Num()) for (const TCHAR Ch : T) if (const FGlyph* G = Faces[0].G.Find(Ch)) S += G->Adv; return S * Em / 33; }

		void Text(const FString& T0, float Tx, float Cy, float Em, const FColor& C, int32 Align = 0)
		{
			const FString T = DsWords::Shape(DsWords::Of(T0)); if (const float Wd = Width(T0, Em); Wd > 3300) Em *= 3300 / Wd;
			int32 K = -1; for (int32 N = 0; N < Faces.Num(); ++N) if (Faces[N].bOn) { K = N; if (Faces[N].Em >= Em * U * Px * 0.98f) break; } if (K < 0 || !C.A) return;
			if (Align) Tx -= Width(T0, Em) * (Align == 1 ? 0.5f : 1.f); const FFace& F = Faces[K]; const float Z = Em / 33, Y = Cy - 13 * Z, S = Em / F.Em;
			for (int32 Pass = 0; Pass < 2; ++Pass)
			{
				const FColor Q = Pass ? C : FColor(0, 0, 0, uint8(C.A * 0.8f)); const float D = Pass ? 0 : Em * 0.06f; float P = Tx;
				for (const TCHAR Ch : T) { const FGlyph* G = F.G.Find(Ch); if (!G) continue; if (G->W > 0) { const float X0 = Ox + (P + G->Ox * Z + D) * U, Y0 = Oy + (Y + G->Oy * Z + D) * U; Quad(X0, Y0, X0 + G->W * S * U, Y0 + G->H * S * U, G->X / F.Tw, G->Y / F.Th, (G->X + G->W) / F.Tw, (G->Y + G->H) / F.Th, Q, Q); } P += G->Adv * Z; }
			}
			Done(&F.B);
		}
	};
	static float Soft(float K) { return FMath::SmoothStep(0.f, 1.f, K); }
	static void Painting(FPen& P, const FShot& S, float A)
	{
		if (S.Src < 0 || A <= 0) return; const float Ratio = P.W / P.H / (16.f / 9); float Z = 1; FVector2f C; Way(S.Move, FMath::Clamp((Ratio - 1) * 3, 0.f, 1.f), FMath::Clamp(float((Clock - S.Born) / (S.Len + Melt)), 0.f, 1.f), Z, C);
		const float K = FMath::Max(P.W / 3840, P.H / 2160) * Z, Pw = 3840 * K, Ph = 2160 * K, X0 = (Pw - P.W) * C.X, Y0 = (Ph - P.H) * C.Y; const FColor Q = Ink(255, 255, 255, A);
		P.Quad(0, 0, P.W, P.H, X0 / Pw, Y0 / Ph, (X0 + P.W) / Pw, (Y0 + P.H) / Ph, Q, Q); P.Done(S.Src == 2 ? &ArtB : &Slots[S.Src].B);
	}

	static void Mist(FPen& P, float A)
	{
		if (!Fog) return; const int32 N = FMath::Max(1, FMath::RoundToInt(P.W / (P.H * 16 / 9))); const float Tw = P.W / N, From = 0.28f, V0 = FMath::Max(0.f, 1 - (1 - From) * P.H / (Tw * 9 / 16)); const double F = FMath::Fmod(Clock * 20, 120.0); const int32 I0 = int32(F) % 120;

		const float Kf = float(F - int32(F)); auto Cover = [Kf](int32 Upper, float S) { return Upper ? S * Kf : S * (1 - Kf) / (1 - S * Kf); };
		for (int32 Two = 0; Two < 2; ++Two)
		{
			const int32 I = (I0 + Two) % 120; const float Cw = 1.f / 8, Ch = 1.f / 15, Eu = 0.5f / (8 * 960), Ev = 0.5f / (15 * 540), Cx = (I % 8) * Cw + Eu, Cy = (I / 8) * Ch + Ev, Sx = Cw - 2 * Eu, Sy = Ch - 2 * Ev;
			for (int32 T = 0; T < N; ++T) for (int32 R = 0; R < 12; ++R)
			{
				const float K0 = R / 12.f, K1 = (R + 1) / 12.f, Vy0 = Cy + Sy * FMath::Lerp(V0, 1.f, K0), Vy1 = Cy + Sy * FMath::Lerp(V0, 1.f, K1), Ua = Cx + (T & 1 ? Sx : 0), Ub = Cx + (T & 1 ? 0 : Sx);
				P.Quad(T * Tw, P.H * FMath::Lerp(From, 1.f, K0), (T + 1) * Tw, P.H * FMath::Lerp(From, 1.f, K1), Ua, Vy0, Ub, Vy1, Ink(255, 255, 255, Cover(Two, A * Soft(K0))), Ink(255, 255, 255, Cover(Two, A * Soft(K1))));
			}
			P.Done(&FogB);
		}
	}
	static void Shade(FPen& P)
	{
		for (int32 R = 0; R < 12; ++R) { const float K0 = R / 12.f, K1 = (R + 1) / 12.f; P.Quad(0, P.H * FMath::Lerp(0.4f, 1.f, K0), P.W, P.H * FMath::Lerp(0.4f, 1.f, K1), 0, 0, 1, 1, Ink(0, 0, 0, 0.86f * Soft(K0)), Ink(0, 0, 0, 0.86f * Soft(K1))); } P.Done(nullptr);
	}
	static void Words(FPen& P)
	{
		const float In = Soft(float((Clock - NameAt) / 0.9)), S = Share(); const bool bGone = bSkip; const FColor Dim = Ink(172, 167, 152), Lit = Ink(233, 229, 219);
		const FString Name = At >= 0 ? Stages()[At].Name : TEXT("BUILDING SHADERS"); if (At >= 0) P.Text(TEXT("BUILDING SHADERS"), 1920, 1662, 40, Dim, 1); P.Text(Name, 1920, 1762, 120, Ink(233, 229, 219, In), 1);

		const float X0 = P.Ox + 1020 * P.U, Bw = 1800 * P.U, Y0 = P.Oy + 1868 * P.U, Bh = FMath::Max(1.f / P.Px, 5 * P.U), Xh = X0 + Bw * S, G = 90 * P.U; P.Quad(X0, Y0, X0 + Bw, Y0 + Bh, 0, 0, 1, 1, Ink(255, 255, 255, 0.2f), Ink(255, 255, 255, 0.2f)); P.Quad(X0, Y0, Xh, Y0 + Bh, 0, 0, 1, 1, Ink(224, 206, 158), Ink(224, 206, 158)); P.Done(nullptr);
		if (S > 0.002f) { const float Gy = Y0 + Bh / 2, Pulse = 0.4f + 0.12f * FMath::Sin(float(Clock) * 2.2f); const SlateIndex M = (SlateIndex)P.V.Num(); P.Dot(Xh, Gy, 0, 0, Ink(255, 236, 190, Pulse)); for (int32 K = 0; K <= 32; ++K) { const float A = 2 * UE_PI * K / 32; P.Dot(Xh + FMath::Cos(A) * G, Gy + FMath::Sin(A) * G * 0.22f, 0, 0, Ink(255, 226, 170, 0)); if (K) { P.I.Add(M); P.I.Add(M + (SlateIndex)K); P.I.Add(M + (SlateIndex)K + 1); } } P.Done(nullptr); }
		int32 Todo = 0; for (const bool b : Done) Todo += !b; const FString Dot = FString(TEXT("   ")) + TCHAR(0x00B7) + TEXT("   ");
		const FString Line = bGone ? (At >= 0 && Part == EPart::Load ? DsWords::Of(TEXT("Skipping. This world has to finish loading first.")) : DsWords::Of(TEXT("Skipping"))) : At < 0 ? DsWords::Fill(TEXT("%d worlds"), { FString::FromInt(Todo) }) + Dot + TimeLeft().Replace(*DsWords::Of(TEXT(" left")).Replace(*FString::Chr(DsWords::Join), TEXT("")), TEXT("")) : !Todo ? FString(TEXT("100%")) + Dot + DsWords::Of(TEXT("Ready")) : FString::Printf(TEXT("%d%%"), FMath::FloorToInt(S * 100)) + Dot + DsWords::Fill(TEXT("World %d of %d"), { FString::FromInt(At + 1), FString::FromInt(Stages().Num()) }) + Dot + TimeLeft();
		P.Text(Line, 1920, 1940, 44, Lit, 1);
		P.Text(bGone ? TEXT("What is done is kept. The rest is built at the next start.") : TEXT("Done once, and again after an update or a new graphics driver. Settings > Graphics turns it off."), 120, 2040, 36, Dim);

		const float K = Hold; float X = 3720; auto Sign = [&](TFunctionRef<void(float)> F) { F(X); P.Pic(RingB, X, 2040, 96, Ink(255, 255, 255, 0.28f)); P.Pie(&RingB, X, 2040, 48, K, Ink(255, 255, 255)); X -= 124; };
		const int32 Kind = DsOpt::Prompts; const bool bPad = bSony || bXbox, bCross = Kind == 1 || (Kind != 2 && bSony);
		if (bPad && Kind != 3 && bCross) Sign([&](float Cx) { P.Pic(CrossB, Cx, 2040, 62, Ink(255, 255, 255)); });
		else if (bPad && Kind != 3) Sign([&](float Cx) { P.Pie(nullptr, Cx, 2040, 28.5f, 1, Ink(112, 194, 72)); P.Pie(nullptr, Cx, 2040, 24, 1, Ink(26, 26, 28)); P.Text(TEXT("A"), Cx, 2040, 35, Ink(112, 194, 72), 1); });
		Sign([&](float Cx) { P.Pic(SpaceB, Cx, 2040, 62, Ink(255, 255, 255)); }); P.Text(TEXT("Hold to skip"), X + 40, 2040, 40, Lit, 2);
	}
	static int32 Paint(const FGeometry& G, FSlateWindowElementList& Out, int32 L)
	{
		FScopeLock Lock(&Gate); FPen P(G, Out, L); P.Fill(FColor::Black); if (!bOpen) return P.L;

		if (!IsInGameThread()) bWasLoading = true; else if (bWasLoading) { bWasLoading = false; FlushRenderingCommands(); }
		const double Now = FPlatformTime::Seconds(); if (First <= 0) First = Real = Now; ++Drawn; Stood = FMath::Max(Stood, Now - Real); Clock += FMath::Clamp(Now - Real, 0.0, 0.05); Real = Now; const float Dark = OutAt > 0 ? Soft(float((Now - OutAt) / 0.7)) : 0.f;
		if (Dark < 1) { Direct(); const float A = Soft(float((Clock - Cur.Born) / (Old.Src < 0 && Taken < 2 ? 1.2 : Melt))); Painting(P, Old, 1); Painting(P, Cur, A); Shade(P); Mist(P, 0.24f); Words(P); }
		if (Dark > 0) P.Fill(Ink(0, 0, 0, Dark)); return P.L;
	}
	class SPage : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SPage) {} SLATE_END_ARGS()
		void Construct(const FArguments&) { SetVisibility(EVisibility::HitTestInvisible); }
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1920, 1080); }
		virtual bool ComputeVolatility() const override { return true; }
		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 L, const FWidgetStyle&, bool) const override { return DsBuildPageImpl::Paint(G, Out, L); }
	};
	static TSharedPtr<SPage> Over;

	static double ShotEvery = 0, ShotNext = 0; static int32 ShotNo = 0;
	static void Snap(FRDGBuilder& B, SWindow&, FRDGTexture* T)
	{
		const double Now = FPlatformTime::Seconds(); if (!T || Now < ShotNext) return; ShotNext = Now + ShotEvery; const FString F = FPaths::ProjectSavedDir() / TEXT("PageShots") / FString::Printf(TEXT("p%03d_%s.jpg"), ShotNo++, IsInSlateThread() ? TEXT("x") : *FString::Printf(TEXT("%.1f"), First > 0 ? Now - First : 0.0));
		AddReadbackTexturePass(B, RDG_EVENT_NAME("DsPageShot"), T, [T, F](FRHICommandListImmediate& Cmd)
		{
			TArray<FColor> Px; const FIntPoint S = T->Desc.Extent; Cmd.ReadSurfaceData(T->GetRHI(), FIntRect(0, 0, S.X, S.Y), Px, FReadSurfaceDataFlags()); if (Px.Num() < S.X * S.Y) return; for (FColor& C : Px) C.A = 255;
			AsyncTask(ENamedThreads::AnyBackgroundThreadNormalTask, [Px = MoveTemp(Px), S, F] { FImageUtils::SaveImageByExtension(*F, FImageView(Px.GetData(), S.X, S.Y), 92); });
		});
	}
}

int32 DsBuildPage::Num() { return DsBuildPageImpl::Stages().Num(); }
const TCHAR* DsBuildPage::Map(int32 I) { return DsBuildPageImpl::Stages()[I].Map; }
bool DsBuildPage::IsOpen() { return DsBuildPageImpl::bOpen; }
bool DsBuildPage::Skipped() { return DsBuildPageImpl::bSkip; }
double DsBuildPage::Shown() { using namespace DsBuildPageImpl; return First > 0 ? FPlatformTime::Seconds() - First : 0; }

void DsBuildPage::Open(UWorld* W, const TArray<bool>& InDone)
{
	using namespace DsBuildPageImpl; if (bOpen || !W) return; UDsFiles* F = UDsFiles::Get(W); FScopeLock Lock(&Gate);
	Clock = Real = First = OutAt = 0; At = -1; Part = EPart::Before; PartAt = Spent = Planned = NameAt = 0; ViewShare = Best = 0; Done = InDone; Done.SetNumZeroed(Num()); Minutes = 0; Old = Cur = Next = FShot(); bNext = bTurn = bWasLoading = false; FilmAt = ArtAt = Taken = 0;
	Art.Reset(LoadObject<UTexture2D>(nullptr, TEXT("/Game/Ds/ui/T_build_start.T_build_start"), nullptr, LOAD_NoWarn | LOAD_Quiet)); if (!Art && F) Art.Reset(F->UiTex(TEXT("pics/build_start"))); Put(ArtB, Art.Get()); Fog.Reset(LoadObject<UTexture2D>(nullptr, TEXT("/Game/Ds/fxp/T_loading_fog_loop.T_loading_fog_loop"))); Put(FogB, Fog.Get()); if (Fog) { Fog->SetForceMipLevelsToBeResident(1e9f); Fog->WaitForStreaming(); }
	ReadFont(); Sharpen(F); if (F) { Put(RingB, F->UiTex(TEXT("menu/Tex_ButtonSkip_RadialRing"))); Put(SpaceB, F->UiTex(TEXT("menu/key_space"))); Put(CrossB, F->UiTex(DsPad::PsArt(DsPad::EBtn::Cross))); }

	TArray<FString> Any; for (const FStage& X : Stages()) Any.Append(X.Films); if (!Any.Num()) Any.Add(TEXT("nexus"));
	bFilms = true; for (int32 I = 0; I < 2; ++I)
	{
		FSlot& S = Slots[I]; const FString N = File(Any[I % Any.Num()]); S.P.Reset(NewObject<UBinkMediaPlayer>(GetTransientPackage())); S.T.Reset(NewObject<UBinkMediaTexture>(GetTransientPackage())); S.T->Filter = TF_Bilinear; S.T->AddressX = S.T->AddressY = TA_Clamp;
		const bool bOk = FPaths::FileExists(N) && S.P->OpenUrl(N); S.T->SetMediaPlayer(S.P.Get()); S.T->UpdateResource(); S.P->SetLooping(true); S.P->Pause(); Put(S.B, S.T.Get()); S.Frame = -1; bFilms &= bOk;
	}
	if (!bFilms) UE_LOG(LogTemp, Warning, TEXT("Ds: the paintings of the build page are not there, the key art stands alone"));
	Over = SNew(SPage); if (GEngine && GEngine->GameViewport) GEngine->GameViewport->AddViewportWidgetContent(Over.ToSharedRef(), 1000);
	float TestAt = 0; FParse::Value(FCommandLine::Get(), TEXT("BuildSkipAt="), TestAt); bStop = false; bSkip = false; Hold = 0; Watcher = Async(EAsyncExecution::Thread, [TestAt] { Watch(TestAt); });
	float Ev = 0; if (FParse::Value(FCommandLine::Get(), TEXT("PageShots="), Ev) && Ev > 0) { ShotEvery = Ev; ShotNext = 0; FSlateApplication::Get().GetRenderer()->OnAddBackBufferReadyToPresentPass().AddStatic(&Snap); }
	bOpen = true;
}
void DsBuildPage::Close()
{
	using namespace DsBuildPageImpl; if (!bOpen) return; bStop = true; if (Watcher.IsValid()) Watcher.Wait(); Watcher = TFuture<void>();
	if (Over && GEngine && GEngine->GameViewport) GEngine->GameViewport->RemoveViewportWidgetContent(Over.ToSharedRef()); Over.Reset();
	FlushRenderingCommands(); FScopeLock Lock(&Gate); bOpen = false;
	for (FSlot& S : Slots) { S.B = FSlateBrush(); if (S.P) S.P->CloseUrl(); if (S.T) S.T->SetMediaPlayer(nullptr); S.P.Reset(); S.T.Reset(); } ArtB = FSlateBrush(); Art.Reset();
}
void DsBuildPage::Stage(int32 I) { using namespace DsBuildPageImpl; FScopeLock Lock(&Gate); if (!Stages().IsValidIndex(I)) return; EndPart(); At = I; Part = EPart::Load; ViewShare = 0; NameAt = Clock; FilmAt = 0; if (bNext && Next.Src < 2) Rest(Next.Src); bNext = false; bTurn = Stages()[I].Films.Num() > 0 || Cur.Src < 2; }
void DsBuildPage::Views(float S) { using namespace DsBuildPageImpl; FScopeLock Lock(&Gate); if (At < 0) return; if (Part == EPart::Load) { EndPart(); Part = EPart::Views; } ViewShare = FMath::Clamp(S, 0.f, 1.f); }
void DsBuildPage::Built() { using namespace DsBuildPageImpl; FScopeLock Lock(&Gate); if (At < 0) return; EndPart(); Done[At] = true; Part = EPart::Before; }
void DsBuildPage::Leaving() { using namespace DsBuildPageImpl; FScopeLock Lock(&Gate); EndPart(); Part = EPart::Before; }
bool DsBuildPage::Out() { using namespace DsBuildPageImpl; FScopeLock Lock(&Gate); const double Now = FPlatformTime::Seconds(); if (OutAt <= 0) OutAt = Now; return Now - OutAt > 0.75; }
void DsBuildPage::Tick(UWorld* W)
{
	using namespace DsBuildPageImpl; if (!bOpen || !W) return; FScopeLock Lock(&Gate); Sharpen(UDsFiles::Get(W));
	if (Over && !Over->GetParentWidget().IsValid() && GEngine && GEngine->GameViewport) GEngine->GameViewport->AddViewportWidgetContent(Over.ToSharedRef(), 1000);
}
void DsBuildPage::Loading(FLoadingScreenAttributes& A)
{
	using namespace DsBuildPageImpl; A.WidgetLoadingScreen = SNew(SPage); if (!bOpen || !bFilms) return;

	FString F = DsWhere::Film(TEXT("magic/magic_machinegun")); if (!FPaths::FileExists(F)) return;
	F = FPaths::ConvertRelativePathToFull(F.LeftChop(4)); const FString Base = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Movies")) + TEXT("/"); if (FPaths::MakePathRelativeTo(F, *Base)) { A.MoviePaths.Add(F); A.PlaybackType = EMoviePlaybackType::MT_Looped; }
}
