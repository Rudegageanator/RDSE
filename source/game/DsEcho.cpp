#include "DsEcho.h"
#include "DsWords.h"
#include "DsBind.h"
#include "DsData.h"
#include "DsAgain.h"
#include "DsField.h"
#include "DsFx.h"
#include "DsGuest.h"
#include "DsMenu.h"
#include "DsNet.h"
#include "DsOnline.h"
#include "DsPad.h"
#include "DsPages.h"
#include "DsPlayer.h"
#include "DsSound.h"
#include "DsStatue.h"
#include "CanvasItem.h"
#include "Components/CapsuleComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/Base64.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace DsEcho
{
	int32 bUse = 1; bool bWrites = false, bAccuse = false;
	typedef TSharedPtr<FJsonObject> FIn; typedef const TArray<TSharedPtr<FJsonValue>>* FList;
	static constexpr int32 First = 100000000; static constexpr double Beat = 0.1, Long = 20, Last = 10, After = 3.5;

	struct FStep { double At = 0; FVector Pos = FVector::ZeroVector; float Yaw = 0, T = 0, Rate = 1; int32 Key = 0, Held = 0; uint8 Nr = 0, F = 0; };
	struct FShow { TWeakObjectPtr<ADsGuest> Body; TArray<FStep> L; double From = 0; int32 At = 0; int64 Of = 0; };
	struct FStain { int64 Id = 0; FVector At = FVector::ZeroVector; int32 Fx = 0; bool bBusy = false; };
	struct FNote { int64 Id = 0; int32 Nr = 0, Form = 0, Word = 0, Up = 0, Down = 0, Vote = 0; bool bMine = false; FVector At = FVector::ZeroVector; float Yaw = 0; TWeakObjectPtr<ADsMessage> Body; FString Say; };

	struct FAll
	{
		TArray<FStep> Ring; int32 LastKey = -2; float LastT = 0; uint8 Nr = 0; double NextStep = 0, NextWalk = 0, NextWalks = 0, NextStains = 0, NextNotes = 0, NextNear = 0, SendAt = 0, CalmTill = 0; FVector DiedAt = FVector::ZeroVector, WalkFrom = FVector::ZeroVector; int32 DiedIn = 0, Area = 0, Visit = -1; bool bStainsGo = false, bNotesGo = false;
		TArray<FShow> Shows; TArray<FStain> Stains; TArray<FNote> Notes; int32 Count = 0; TWeakObjectPtr<UWorld> W; int32 Seen = 0, Played = 0, Warn = 0;
	};
	static FAll& S() { static FAll X; return X; }
	static double Clock() { return FPlatformTime::Seconds(); }
	static ADsPlayer* Me() { UWorld* W = S().W.Get(); const APlayerController* C = W ? W->GetFirstPlayerController() : nullptr; return C ? Cast<ADsPlayer>(C->GetPawn()) : nullptr; }
	static void Say(const FString& T, float For = 5) { if (ADsPlayer* P = Me()) { P->Note = T; P->NoteFor = For; } }
	static FVector FeetOf(const ADsPlayer* P) { return P->GetActorLocation() - FVector(0, 0, P->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()); }
	static bool Point(const FIn& E, FVector& At) { FList L; if (!E->TryGetArrayField(TEXT("at"), L) || L->Num() != 3) return false; At = FVector((*L)[0]->AsNumber(), (*L)[1]->AsNumber(), (*L)[2]->AsNumber()); return !At.ContainsNaN() && At.GetAbsMax() < 4e6; }
	static TArray<TSharedPtr<FJsonValue>> List(const FVector& V) { TArray<TSharedPtr<FJsonValue>> L; for (const double X : { V.X, V.Y, V.Z }) L.Add(MakeShared<FJsonValueNumber>(FMath::RoundToDouble(X * 10) / 10)); return L; }

	struct FBook { TMap<int32, FString> W; TMap<int32, int32> Set; TArray<TPair<int32, TArray<int32>>> Cats; TMap<int32, TArray<int32>> Of; };
	static const FBook& Book()
	{
		static FBook B; static bool bRead = false; if (bRead) return B; bRead = true; TArray<FString> L; FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/notes.txt")));
		static const TMap<FString, int32> Sets = { { TEXT("em2"), 30000 }, { TEXT("npl"), 31000 }, { TEXT("job"), 33000 }, { TEXT("etc"), 34000 }, { TEXT("trp"), 40000 }, { TEXT("dir"), 40100 }, { TEXT("som"), 40200 }, { TEXT("cls"), 40300 }, { TEXT("rat"), 40500 }, { TEXT("got"), 40600 }, { TEXT("fel"), 40700 }, { TEXT("hlp"), 40800 } };
		for (const FString& X : L)
		{
			FString A, T; if (!X.Split(TEXT("="), &A, &T)) continue; const int32 K = FCString::Atoi(*A); if (K >= 10000 && K < 15000 && K % 1000 == 0) { B.Cats.Emplace(K, TArray<int32>()); B.W.Add(K, T); continue; }
			if (K > 10000 && K < 15000) { const int32 I = T.Find(TEXT("<?"), ESearchCase::CaseSensitive, ESearchDir::FromEnd); if (T.EndsWith(TEXT("?>")) && I >= 0) { const FString Tag = T.Mid(I + 2, T.Len() - I - 4); if (const int32* Q = Sets.Find(Tag)) { B.Set.Add(K, *Q); T = T.Left(I).TrimEnd(); } } B.W.Add(K, T); if (B.Cats.Num()) B.Cats.Last().Value.Add(K); continue; }
			B.W.Add(K, T); if (K >= 30000 && K % 100) B.Of.FindOrAdd(K >= 40000 ? K / 100 * 100 : K / 1000 * 1000).Add(K);
		}
		if (!B.Cats.Num()) UE_LOG(LogTemp, Warning, TEXT("Ds: online: notes.txt is missing, no messages can be written")); return B;
	}
	static FString Word_(int32 K) { FString T = DsWords::Note(K); if (T.IsEmpty()) return Book().W.FindRef(K); if (Book().Set.Contains(K)) { const int32 I = T.Find(TEXT("<?"), ESearchCase::CaseSensitive, ESearchDir::FromEnd); if (I > 0 && T.EndsWith(TEXT("?>")) && T.Mid(I) != TEXT("<?bmsg?>")) T = T.Left(I).TrimEnd(); } return T; }
	static FString Text(int32 Form, int32 Word) { FString T = Word_(Form); const FString X = Word ? Word_(Word) : FString(TEXT("****")); if (T.StartsWith(TEXT("<?bmsg?>")) && X.Len()) T = DsWords::Upper(X.Left(1)) + X.Mid(1) + T.Mid(8); T.ReplaceInline(TEXT("<?bmsg?>"), *X); return DsWords::Foreign() ? FString::Chr(DsWords::Join) + T : T; }

	static FString Text(const FNote& G) { return G.Say.IsEmpty() ? Text(G.Form, G.Word) : G.Say; }
	static constexpr int32 Letters = 80;
	static FString Plain(const FString& T) { FString R; for (const TCHAR C : T) if (((C >= 'a' && C <= 'z') || (C >= 'A' && C <= 'Z') || (C >= '0' && C <= '9') || FCString::Strchr(TEXT(" .,!?'-:"), C)) && R.Len() < Letters) R += C; return R.TrimStartAndEnd(); }
	static FString Fold(const FString& T, float Em, float Wide)
	{
		const UDsMenu* M = UDsMenu::Art.Get(); if (!M) return T; if (DsWords::Foreign()) { TArray<FString> L; M->Fold(T, Em, Wide, L); return FString::Chr(DsWords::Join) + FString::Join(L, TEXT("\n")); } FString Out; TArray<FString> Ls; DsWords::Of(T).ParseIntoArrayLines(Ls, false);
		for (const FString& L : Ls) { TArray<FString> W; L.ParseIntoArray(W, TEXT(" ")); FString Now; for (const FString& X : W) { FString Y = X; while (M->Width(Y, Em) > Wide && Y.Len() > 8) { int32 N = Y.Len() - 1; while (N > 8 && M->Width(Y.Left(N), Em) > Wide) --N; if (Now.Len()) { Out += Now + TEXT("\n"); Now.Empty(); } Out += Y.Left(N) + TEXT("\n"); Y = Y.Mid(N); } const FString Try = Now.IsEmpty() ? Y : Now + TEXT(" ") + Y; if (Now.Len() && M->Width(Try, Em) > Wide) { Out += Now + TEXT("\n"); Now = Y; } else Now = Try; } Out += Now + TEXT("\n"); }
		return Out.TrimEnd();
	}
	static void Tell(const FString& T) { if (ADsPlayer* P = Me()) DsStatue::Tell(P->GetWorld(), Fold(T, 53, 1120)); }
	static void Ask(const FString& T, TFunction<void(int32)> Then) { if (ADsPlayer* P = Me()) DsStatue::Question(P->GetWorld(), Fold(T, 53, 1120), MoveTemp(Then)); }
	FString Rules() { return DsWords::Of(TEXT("Racism, antisemitism, hate, threats and insults are not allowed.")); }
	static FString Ban(int32 N) { return DsWords::Of(TEXT("Multiple offences may result in a ban.")) + (N > 0 ? DsWords::Fill(TEXT("\nOffences on your account: %d"), { FString::FromInt(N) }) : FString()); }

	class FPen : public FDsPage
	{
	public:
		FString T; int32 X = 0, Y = 1, Caps = 0; bool bPad = false; TFunction<void(FString)> Then;
		FPen() { bClear = true; Opens = TEXT("sys_smallmenu_open"); Shuts = TEXT("sys_smallmenu_close"); bWrites = true; } virtual ~FPen() { bWrites = false; }
		virtual FString Case() const override { return FString::Printf(TEXT("letters=%d x=%d y=%d "), T.Len(), X, Y); }
		static int32 Part(int32 X) { return X < 2 ? 0 : X < 7 ? 1 : X < 9 ? 2 : 3; }
		void Put(TCHAR C) { if (T.Len() < Letters && !(C == ' ' && (T.IsEmpty() || T.EndsWith(TEXT(" "))))) T.AppendChar(C); }
		void End(bool bDo) { bDone = true; const FString Out = bDo ? Plain(T) : FString(); if (bDo) Shuts = TEXT("sys_decide"); After = [Do = MoveTemp(Then), Out] { if (Do) Do(Out); }; }
		virtual void Show(float Dt) override
		{
			static const TCHAR* const Signs[4] = { TEXT("1234567890:"), TEXT("qwertyuiop-"), TEXT("asdfghjkl'!"), TEXT("zxcvbnm,.?") }; static const int32 From[4] = { 0, 2, 7, 9 }; static const FLinearColor Main(0.7529f, 0.7529f, 0.7529f, 1), Dim(0.42f, 0.42f, 0.42f, 1), Frm(0.435f, 0.435f, 0.435f, 1); APlayerController* C = PC.Get(); if (!C) return;
			auto Hits = [C](const FKey& K) { return C->WasInputKeyJustPressed(K); }; auto Again = [C, Dt](std::initializer_list<FKey> Ks) { const float D = FMath::Max(0.001f, Dt); for (const FKey& K : Ks) { if (C->WasInputKeyJustPressed(K)) return true; const float H = C->GetInputKeyTimeDown(K) - 0.4f; if (H > 0 && FMath::FloorToInt(H / 0.07f) != FMath::FloorToInt((H - D) / 0.07f)) return true; } return false; };
			const int32 Was = T.Len(), Xw = X, Yw = Y, Cw = Caps; int32 Do = -1; const bool bLive = Age > 0.25f, bShift = C->IsInputKeyDown(EKeys::LeftShift) || C->IsInputKeyDown(EKeys::RightShift); if (DsPad::Dev() != DsPad::EDev::Keys) bPad = true; else if (Hits(EKeys::LeftMouseButton)) bPad = false;
			if (bLive)
			{
				static const FKey Let[26] = { EKeys::A, EKeys::B, EKeys::C, EKeys::D, EKeys::E, EKeys::F, EKeys::G, EKeys::H, EKeys::I, EKeys::J, EKeys::K, EKeys::L, EKeys::M, EKeys::N, EKeys::O, EKeys::P, EKeys::Q, EKeys::R, EKeys::S, EKeys::T, EKeys::U, EKeys::V, EKeys::W, EKeys::X, EKeys::Y, EKeys::Z }; static const FKey Dig[10] = { EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine }, Num[10] = { EKeys::NumPadZero, EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour, EKeys::NumPadFive, EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine };
				for (int32 I = 0; I < 26; ++I) if (Hits(Let[I])) Put(TCHAR((bShift || T.IsEmpty() ? 'A' : 'a') + I)); for (int32 I = 0; I < 10; ++I) { if (Hits(Dig[I])) { if (I == 1 && bShift) Put('!'); else if (!bShift) Put(TCHAR('0' + I)); } if (Hits(Num[I])) Put(TCHAR('0' + I)); }
				if (Again({ EKeys::SpaceBar })) Put(' '); if (Hits(EKeys::Hyphen)) Put('-'); if (Hits(EKeys::Apostrophe)) Put('\''); if (Hits(EKeys::Period)) Put(bShift ? ':' : '.'); if (Hits(EKeys::Comma)) Put(','); if (Hits(EKeys::Semicolon) && bShift) Put(':'); if (Hits(EKeys::Slash) && bShift) Put('?'); if (Again({ EKeys::BackSpace })) T.LeftChopInline(1);
				const int32 Dx = (int32)Again({ EKeys::Right, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_LeftStick_Right }) - (int32)Again({ EKeys::Left, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_LeftStick_Left }), Dy = (int32)Again({ EKeys::Down, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down }) - (int32)Again({ EKeys::Up, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up });
				Y = (Y + Dy + 5) % 5; if (Dx) { const int32 N = Y == 3 ? 10 : 11; X = Y < 4 ? (X + Dx + N) % N : From[(Part(X) + Dx + 4) % 4]; } if (Y == 3 && X > 9) X = 9;
				if (Hits(EKeys::Gamepad_FaceButton_Bottom)) Do = Y < 4 ? Y * 11 + X : 50 + Part(X); if (Again({ EKeys::Gamepad_FaceButton_Left })) Do = 52; if (Hits(EKeys::Gamepad_FaceButton_Top)) Do = 51; if (Hits(EKeys::Gamepad_LeftTrigger)) Do = 50; if (Hits(EKeys::Gamepad_RightTrigger) || Hits(EKeys::Gamepad_Special_Right) || Hits(EKeys::Enter)) Do = 53;
				if (Hits(EKeys::Escape) || Hits(EKeys::Gamepad_FaceButton_Right)) { End(false); return; }
			}
			const float Pw = 2320, Px = 1920 - Pw / 2, Py = 300, Ph = 1500; M->Popup(Px, Py, Pw, Ph, true); M->Img(TEXT("Frame_PopUp_NPC_Ornament"), 1490, Py - 66, 860, 78, Frm); M->Img(TEXT("Frame_PopUp_NPC_Ornament_Bottom"), 1490, Py + Ph - 12, 860, 78, Frm);
			M->Text(TEXT("Write your own message"), 1920, Py + 96, 62, Main, 1); M->ImgC(TEXT("Frame_Clean_SubHeader_Decor_Large"), 1920, Py + 176, FLinearColor(0.188f, 0.188f, 0.188f, 1)); TArray<FString> L; Fold(T.IsEmpty() ? FString(TEXT(" ")) : T, 60, 1900).ParseIntoArrayLines(L, false); if (T.EndsWith(TEXT(" ")) && L.Num()) L.Last() += TEXT(" ");
			for (int32 I = 0; I < FMath::Min(L.Num(), 3); ++I) M->Text(L[I], 1920, Py + 262 + 74 * I, 60, White, 1); if (FMath::Fmod(M->Time, 1.f) < 0.5f && L.Num()) M->Rect(1926 + M->Width(L.Last(), 60) / 2, Py + 232 + 74 * (FMath::Min(L.Num(), 3) - 1), 4, 60, Main); M->Underline(1000, Py + 474, 1840, FLinearColor(0.3f, 0.3f, 0.3f, 1)); M->Text(FString::Printf(TEXT("%d / %d"), T.Len(), Letters), 2880, Py + 520, 38, Dim, 2);
			M->Text(Rules(), 1920, Py + 576, 42, Main, 1); M->Text(Ban(0), 1920, Py + 636, 42, FLinearColor(0.62f, 0.12f, 0.06f, 1), 1); const bool bBig = Caps == 2 || (Caps == 1) != T.IsEmpty() || bShift;
			auto Cap = [&](int32 Id, int32 Kx, int32 Ky, int32 N, const FString& Word, float Em, bool bLit)
			{
				const float W = N * 190.f - 14, H = 112, Lx = 1920 - 11 * 95.f + Kx * 190.f, Up = Py + 700 + Ky * 126.f; if (M->Over(Lx, Up, W, H)) { if (M->bMoved) { X = Kx; Y = Ky; } if (M->bClick && bLive) { X = Kx; Y = Ky; Do = Id; } }
				const bool bOn = Y == Ky && (Ky < 4 ? X == Kx : From[Part(X)] == Kx); M->Rect(Lx, Up, W, H, bOn ? FLinearColor(0.02f, 0.1f, 0.085f, 1) : FLinearColor(0.004f, 0.005f, 0.005f, 1)); const FLinearColor E = bOn ? FLinearColor(0.2f, 0.45f, 0.4f, 1) : FLinearColor(0.09f, 0.09f, 0.09f, 1); M->Rect(Lx, Up, W, 3, E); M->Rect(Lx, Up + H - 3, W, 3, E); M->Rect(Lx, Up, 3, H, E); M->Rect(Lx + W - 3, Up, 3, H, E); M->Text(Word, Lx + W / 2, Up + H / 2, Em, bOn || bLit ? White : Dim, 1);
			};
			for (int32 Ky = 0; Ky < 4; ++Ky) for (int32 Kx = 0; Signs[Ky][Kx]; ++Kx) { const TCHAR Ch = Signs[Ky][Kx]; Cap(Ky * 11 + Kx, Kx, Ky, 1, FString::Chr(bBig ? FChar::ToUpper(Ch) : Ch), 56, false); }
			Cap(50, 0, 4, 2, Caps == 2 ? TEXT("CAPS") : TEXT("Shift"), 44, Caps > 0); Cap(51, 2, 4, 5, TEXT("Space"), 44, false); Cap(52, 7, 4, 2, TEXT("Delete"), 44, false); Cap(53, 9, 4, 2, TEXT("Done"), 44, false);
			if (Do >= 0 && Do < 44) { const TCHAR Ch = Signs[Do / 11][Do % 11]; Put(bBig ? FChar::ToUpper(Ch) : Ch); if (Caps == 1) Caps = 0; } else if (Do == 50) Caps = (Caps + 1) % 3; else if (Do == 51) Put(' '); else if (Do == 52) T.LeftChopInline(1); else if (Do == 53) { if (Plain(T).IsEmpty()) Sound(TEXT("sys_failed")); else { End(true); return; } }
			struct FTip { const TCHAR* K; const TCHAR* P; const TCHAR* W; }; static const FTip Tips[6] = { { nullptr, TEXT("pad:Cross"), TEXT("Enter") }, { nullptr, TEXT("pad:Square"), TEXT("Delete") }, { nullptr, TEXT("pad:Triangle"), TEXT("Space") }, { nullptr, TEXT("pad:L2"), TEXT("Shift") }, { TEXT("enter"), TEXT("pad:R2"), TEXT("Done") }, { TEXT("esc"), TEXT("pad:Circle"), TEXT("Cancel") } };
			float W = -70; for (const FTip& Q : Tips) if (bPad || Q.K) W += 130 + M->Width(Q.W, 40); float Kx = 1920 - W / 2; for (const FTip& Q : Tips) if (bPad || Q.K) { M->Key(bPad ? Q.P : Q.K, Kx + 26, Py + Ph + 110, 52); M->Text(Q.W, Kx + 64, Py + Ph + 110, 40, Main); Kx += 130 + M->Width(Q.W, 40); }
			if (Was != T.Len() || Xw != X || Yw != Y || Cw != Caps) Sound(TEXT("sys_cursor"));
		}
	};

	class FRows : public FDsPage
	{
	public:
		FString Head, Under; TArray<TPair<FString, int32>> L; TFunction<void(int32)> Then; int32 Mark = 0, From = 0; static constexpr int32 Most = 9;
		FRows() { bClear = true; Opens = TEXT("sys_smallmenu_open"); Shuts = TEXT("sys_smallmenu_close"); }
		virtual FString Case() const override { return FString::Printf(TEXT("rows=%d mark=%d "), L.Num(), Mark); }
		virtual void Show(float Dt) override
		{
			const int32 N = L.Num(); if (!N) { bDone = true; return; } const FLinearColor Frm(0.435f, 0.435f, 0.435f, 1), Main(0.7529f, 0.7529f, 0.7529f, 1), Rest(0.2423f, 0.2423f, 0.2423f, 1); const int32 Vis = FMath::Min(N, Most); const float Step = 128;
			float Wide = 0; for (const auto& O : L) Wide = FMath::Max(Wide, M->Width(O.Key, 50)); const float Wd = FMath::Min(3300.f, FMath::Max3(1500.f, FMath::Max(M->Width(Head, 62), M->Width(Under, 44)) + 500, Wide + 900)), Hd = Under.IsEmpty() ? 190 : 270, H = Hd + Step * Vis + 84, X = 1920 - Wd / 2, Y = 1050 - H / 2;
			M->Popup(X, Y, Wd, H, true); M->Img(TEXT("Frame_PopUp_NPC_Ornament"), 1490, Y - 66, 860, 78, Frm); M->Img(TEXT("Frame_PopUp_NPC_Ornament_Bottom"), 1490, Y + H - 12, 860, 78, Frm); M->Text(Head, 1920, Y + 96, 62, Main, 1); if (!Under.IsEmpty()) M->Text(Under, 1920, Y + 178, 44, FLinearColor(0.42f, 0.36f, 0.16f, 1), 1); M->ImgC(TEXT("Frame_Clean_SubHeader_Decor_Large"), 1920, Y + Hd - 6, FLinearColor(0.188f, 0.188f, 0.188f, 1));
			const int32 Was = Mark; if (Age > 0.2f) { Mark = (Mark + Down() + N) % N; if (const int32 Pg = Right()) Mark = FMath::Clamp(Mark + Pg * Most, 0, N - 1); } bool bGo = Yes(); if (Mark < From) From = Mark; if (Mark >= From + Vis) From = Mark - Vis + 1;
			for (int32 I = From; I < From + Vis; ++I) if (M->Over(X + 120, Y + Hd + 8 + Step * (I - From), Wd - 240, Step - 8)) { if (M->bMoved) Mark = I; if (M->bClick) { Mark = I; bGo = true; } }
			for (int32 I = From; I < From + Vis; ++I) { const float Cy = Y + Hd + 68 + Step * (I - From); if (I == Mark) Add(TEXT("Centered_Short_Highlight"), 1480, Cy - 70, 880, 140, Lin(0.3515f, 0.3515f, 0.3515f)); M->Text(L[I].Key, 1920, Cy, 50, I == Mark ? Main : Rest, 1); }
			if (N > Vis) { const float Tr = Step * Vis - 40, Bh = Tr * Vis / N; M->Rect(X + Wd - 74, Y + Hd + 20, 4, Tr, FLinearColor(0.05f, 0.05f, 0.05f, 1)); M->Rect(X + Wd - 77, Y + Hd + 20 + (Tr - Bh) * From / FMath::Max(1, N - Vis), 10, Bh, Frm); }
			const float A0 = M->Width(DSW(19D2EA0A), 40), A1 = M->Width(DSW(C5904AEE), 40); float Lx = 1920 - (84 + A0 + A1 + 200) / 2; const float Ly = FMath::Min(Y + H + 110, 2080.f); for (int32 I = 0; I < 2; ++I) { M->Key(I ? TEXT("esc") : TEXT("E"), Lx + 21, Ly, 50); M->Text(I ? DSW(C5904AEE) : DSW(19D2EA0A), Lx + 63, Ly, 40, Main); Lx += 42 + A0 + 200; }
			if (Was != Mark) Sound(TEXT("sys_cursor")); if (No()) { bDone = true; After = [Do = Then] { if (Do) Do(-1); }; return; } if (!bGo) return; Shuts = TEXT("sys_decide"); bDone = true; After = [Do = Then, V = L[Mark].Value] { if (Do) Do(V); };
		}
	};
	static void Rows(const FString& Head, const FString& Under, const TArray<TPair<FString, int32>>& L, TFunction<void(int32)> Then) { ADsPlayer* P = Me(); if (!P) return; FRows* N = new FRows(); N->Head = DsWords::Of(Head); N->Under = DsWords::Of(Under); N->L = L; for (auto& X : N->L) X.Key = DsWords::Of(X.Key); N->Then = MoveTemp(Then); DsStatue::Show(P->GetWorld(), N); }

	static void Pen(const FString& Had = FString());
	static void Leave(int32 Form, int32 Word, const FString& Said = FString())
	{
		ADsPlayer* P = Me(); if (!P) return; const FVector At = FeetOf(P) + P->GetActorForwardVector() * 70; const TSharedRef<FJsonObject> O = MakeShared<FJsonObject>(); if (Said.IsEmpty()) { O->SetNumberField(TEXT("form"), Form); O->SetNumberField(TEXT("word"), Word); } else O->SetStringField(TEXT("say"), Said); O->SetArrayField(TEXT("at"), List(At)); O->SetNumberField(TEXT("yaw"), P->GetActorRotation().Yaw);
		DsOnline::Ask(TEXT("/write"), O, [Said](FIn J, int32)
		{
			S().NextNotes = 0; if (J && J->HasField(TEXT("id"))) { if (ADsPlayer* Q = Me()) DsSound::Ui(Q, TEXT("sys_decide")); UE_LOG(LogTemp, Display, TEXT("Ds: online: a message is left")); return; }
			FString Er; int32 N = 0; if (J) { J->TryGetStringField(TEXT("error"), Er); J->TryGetNumberField(TEXT("n"), N); } UE_LOG(LogTemp, Display, TEXT("Ds: online: the message was refused: %s %d"), *Er, N);
			if (Er == TEXT("words")) Tell(DsWords::Of(TEXT("Your message was not left.\nIt has words that are not allowed here.\n \n")) + Rules() + TEXT("\n \n") + Ban(N)); else if (Er == TEXT("topic")) Tell(TEXT("Your message was not left.\n \nMessages are about the game. Religion, politics, race and sexuality have no place in them.")); else if (Er == TEXT("contact")) Tell(TEXT("Your message was not left.\n \nAddresses, links, phone numbers and names of other services are not allowed, to keep everybody safe.")); else if (Er == TEXT("slow down")) Say(TEXT("Please wait a moment before you write again.")); else if (Er == TEXT("signs")) Say(TEXT("Only letters, numbers and simple signs can be used.")); else Say(TEXT("The message could not be left here."));
		});
	}
	static void Pen(const FString& Had) { ADsPlayer* P = Me(); if (!P) return; FPen* N = new FPen(); N->T = Had; N->Then = [](FString T) { if (T.IsEmpty()) return; Ask(DsWords::Of(DSW(F22DB5B6)) + TEXT("\n \n") + T, [T](int32 R) { if (R == 1) Leave(0, 0, T); else Pen(T); }); }; DsStatue::Show(P->GetWorld(), N); }
	static void PickForm(int32 Cat);
	static void PickWord(int32 Cat, int32 Form)
	{
		auto Sure = [Cat, Form](int32 Word) { ADsPlayer* P = Me(); if (!P) return; Ask(DsWords::Of(DSW(F22DB5B6)) + TEXT("\n \n") + Text(Form, Word), [Cat, Form, Word](int32 R) { if (R == 1) Leave(Form, Word); else PickForm(Cat); }); };
		const int32* Set = Book().Set.Find(Form); if (!Set) { Sure(0); return; } TArray<TPair<FString, int32>> L; if (const TArray<int32>* W = Book().Of.Find(*Set)) for (const int32 K : *W) L.Add({ Word_(K), K }); Rows(DSW(DBE6FB4C), Text(Form, 0), L, [Cat, Sure](int32 Word) { if (Word < 0) PickForm(Cat); else Sure(Word); });
	}
	static void PickCat() { TArray<TPair<FString, int32>> L; L.Add({ TEXT("Write your own"), 1 }); for (const auto& C : Book().Cats) L.Add({ Word_(C.Key), C.Key }); Rows(DSW(24F3CA7F), DSW(46AD10B8), L, [](int32 Cat) { if (Cat == 1) Pen(); else if (Cat >= 0) PickForm(Cat); }); }
	static void PickForm(int32 Cat) { TArray<TPair<FString, int32>> L; for (const auto& C : Book().Cats) if (C.Key == Cat) for (const int32 K : C.Value) L.Add({ Text(K, 0), K }); Rows(DSW(D9014CCE), Word_(Cat), L, [Cat](int32 Form) { if (Form < 0) PickCat(); else PickWord(Cat, Form); }); }

	void Compose(ADsPlayer* P)
	{
		FAll& A = S(); if (!P || !bUse || P->bDead || P->bMenu || P->bComing || DsPage::IsOpen() || P->Busy()) return; if (!DsOnline::Ready()) { Say(DsOnline::Told()); return; } if (!A.Area || !Book().Cats.Num()) { Say(TEXT("No message can be left here.")); return; } PickCat();
	}

	static TArray<uint8> Pack(const TArray<FStep>& L)
	{
		FDsPack K; if (L.Num() < 2) return K.B; TArray<int32> Keys; const FVector O = L[0].Pos; for (const FStep& X : L) { if (Keys.Num() < 250) Keys.AddUnique(X.Key); if (Keys.Num() < 250) Keys.AddUnique(X.Held); }
		K.U8(1); K.V3(O); K.U8(Keys.Num()); for (const int32 X : Keys) K.U32(uint32(X)); K.U16(L.Num()); double T = L[0].At; auto Sh = [](double V) { return uint32(uint16(int16(FMath::Clamp(FMath::RoundToInt32(V * 2), -32000, 32000)))); };
		for (const FStep& X : L) { const int32 D = FMath::Clamp(FMath::RoundToInt32((X.At - T) * 100), 0, 250); T += D / 100.0; K.U8(D); K.U16(Sh(X.Pos.X - O.X)); K.U16(Sh(X.Pos.Y - O.Y)); K.U16(Sh(X.Pos.Z - O.Z)); K.Ang(X.Yaw); K.U8(FMath::Max(0, Keys.Find(X.Key))); K.U8(FMath::Max(0, Keys.Find(X.Held))); K.U8(X.Nr); K.U16(FMath::Clamp(FMath::RoundToInt32(X.T * 100), 0, 65535)); K.U8(FMath::Clamp(FMath::RoundToInt32(X.Rate * 64), 0, 255)); K.U8(X.F); }
		return K.B;
	}
	static bool Unpack(const FString& T, TArray<FStep>& L)
	{
		FDsPack K; if (T.Len() > 12000 || !FBase64::Decode(T, K.B) || K.GU8() != 1) return false; const FVector O = K.GV3(); TArray<int32> Keys; for (uint32 n = K.GU8(); n && !K.bBad; --n) Keys.Add(int32(K.GU32())); const int32 N = K.GU16(); if (K.bBad || !Keys.Num() || N < 2 || N > 600) return false; double At = 0; auto Sh = [&K] { return int16(uint16(K.GU16())) * 0.5; };
		for (int32 i = 0; i < N; ++i) { FStep X; At += K.GU8() / 100.0; X.At = At; X.Pos.X = O.X + Sh(); X.Pos.Y = O.Y + Sh(); X.Pos.Z = O.Z + Sh(); X.Yaw = K.GAng(); const int32 A = K.GU8(), B = K.GU8(); X.Nr = K.GU8(); X.T = K.GU16() / 100.f; X.Rate = K.GU8() / 64.f; X.F = K.GU8(); if (K.bBad || !Keys.IsValidIndex(A) || !Keys.IsValidIndex(B)) return false; X.Key = Keys[A]; X.Held = Keys[B]; L.Add(X); } return true;
	}

	static void Note(ADsPlayer* P)
	{
		FAll& A = S(); const double Now = Clock(); if (Now < A.NextStep) return; A.NextStep = Now + Beat; if (P->bComing) { A.Ring.Reset(); return; } const float T = P->Now(); if (P->Cur != A.LastKey || (!P->bLoopCur && T + 0.02f < A.LastT)) ++A.Nr; A.LastKey = P->Cur; A.LastT = T;
		FStep X; X.At = Now; X.Pos = P->GetActorLocation(); X.Yaw = P->GetActorRotation().Yaw; X.Key = P->Cur; X.Held = P->CurHeld; X.Nr = A.Nr; X.T = T; X.Rate = P->Layers.Num() ? P->Layers.Last().Rate : 1; X.F = ADsGuest::Marks(P); if (A.Ring.Num() && FVector::DistSquared(A.Ring.Last().Pos, X.Pos) > 1500 * 1500) A.Ring.Reset(); A.Ring.Add(X); while (A.Ring.Num() && Now - A.Ring[0].At > Long + After) A.Ring.RemoveAt(0);
	}

	static bool Begin(const FString& Look, const FString& Tape, int32 Form, int64 Of)
	{
		FAll& A = S(); const double T0 = Clock(); UWorld* W = A.W.Get(); FShow X; if (!W || Look.Len() > 6000 || !Unpack(Tape, X.L)) return false; if (Form == 4) if (const ADsPlayer* P = Me()) if (FVector::DistSquared(X.L[0].Pos, P->GetActorLocation()) < 40 * 40) return false;
		FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; ADsGuest* B = W->SpawnActor<ADsGuest>(X.L[0].Pos, FRotator(0, X.L[0].Yaw, 0), Sp); if (!B) return false; B->FormAs = Form; B->Behind = 0.17f; B->Look(Look); if (!B->bReady) { B->Destroy(); return false; } B->Fade(0); X.Body = B; X.From = Clock(); X.Of = Of; A.Shows.Add(MoveTemp(X)); ++A.Played; UE_LOG(LogTemp, Display, TEXT("Ds: online: %s, %d steps, %.1f s, dressed in %.1f ms"), Form == 5 ? TEXT("somebody's last moments") : TEXT("a wandering ghost"), A.Shows.Last().L.Num(), A.Shows.Last().L.Last().At, (Clock() - T0) * 1000); return true;
	}

	static void Play()
	{
		FAll& A = S(); const double Now = Clock();
		for (int32 i = A.Shows.Num() - 1; i >= 0; --i)
		{
			FShow& X = A.Shows[i]; ADsGuest* B = X.Body.Get(); const double T = Now - X.From, End = X.L.Last().At; if (!B || T > End + 0.3) { if (B) B->Destroy(); for (FStain& G : A.Stains) if (G.Id == X.Of) G.bBusy = false; A.Shows.RemoveAt(i); continue; }
			while (X.At < X.L.Num() && X.L[X.At].At <= T) { const FStep& Y = X.L[X.At++]; FDsPack K; K.V3(Y.Pos); K.Ang(Y.Yaw); K.U32(uint32(Y.Key)); K.U32(uint32(Y.Held)); K.U16(Y.Nr); K.F(Y.T); K.F(Y.Rate); K.U8(Y.F); K.F(100); K.F(100); K.F(100); FDsSnap Sn; Sn.At = X.From + Y.At; if (Sn.Read(K)) B->State(Sn); }
			B->Fade(float(FMath::Clamp(FMath::Min(T / 0.8, (End - T) / 1.2), 0.0, 1.0)));
		}
	}

	void Died(ADsPlayer* P, const FVector& Feet) { FAll& A = S(); if (!bUse || !DsOnline::Ready() || !A.Area) return; A.SendAt = Clock() + After; A.DiedAt = Feet; A.DiedIn = A.Area; }

	static void SendStain()
	{
		FAll& A = S(); const double Now = Clock(); A.SendAt = 0; ADsPlayer* P = Me(); TArray<FStep> L; for (const FStep& X : A.Ring) if (X.At > Now - Last - After) L.Add(X); const TArray<uint8> B = Pack(L); if (!P || B.Num() < 40 || A.DiedIn != A.Area) return;
		const TSharedRef<FJsonObject> O = MakeShared<FJsonObject>(); O->SetArrayField(TEXT("at"), List(A.DiedAt)); O->SetStringField(TEXT("look"), ADsGuest::Looks(P)); O->SetStringField(TEXT("tape"), FBase64::Encode(B)); DsOnline::Ask(TEXT("/stain"), O, [N = B.Num()](FIn J, int32) { UE_LOG(LogTemp, Display, TEXT("Ds: online: the bloodstain of %d bytes %s"), N, J && J->HasField(TEXT("ok")) ? TEXT("lies there for others") : TEXT("was not taken")); });
	}

	static void Walks(ADsPlayer* P)
	{
		FAll& A = S(); const double Now = Clock();
		if (Now > A.NextWalk) { A.NextWalk = Now + Long; TArray<FStep> L; for (const FStep& X : A.Ring) if (X.At > Now - Long) L.Add(X); if (L.Num() > 60 && FVector::DistSquared(A.WalkFrom, P->GetActorLocation()) > 200 * 200) { A.WalkFrom = P->GetActorLocation(); const TArray<uint8> B = Pack(L); const TSharedRef<FJsonObject> O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("tape"), FBase64::Encode(B)); DsOnline::Ask(TEXT("/walk"), O, [](FIn, int32) {}); } }
		if (Now > A.NextWalks) { A.NextWalks = Now + Long; DsOnline::Ask(TEXT("/walks"), MakeShared<FJsonObject>(), [](FIn J, int32) { FList L; if (!J || !J->TryGetArrayField(TEXT("walks"), L)) return; int32 N = 0; for (const FShow& X : S().Shows) N += X.Of == 0; for (const auto& V : *L) { const FIn E = V->AsObject(); FString Lk, Tp; if (N < 3 && E && E->TryGetStringField(TEXT("look"), Lk) && E->TryGetStringField(TEXT("tape"), Tp) && Begin(Lk, Tp, 4, 0)) ++N; } }); }
	}

	static void Fetch()
	{
		FAll& A = S(); const double Now = Clock();
		if (Now > A.NextStains && !A.bStainsGo) { A.NextStains = Now + 60; A.bStainsGo = true; DsOnline::Ask(TEXT("/stains"), MakeShared<FJsonObject>(), [Ar = A.Area](FIn J, int32) { FAll& X = S(); X.bStainsGo = false; FList L; if (!J || X.Area != Ar || !J->TryGetArrayField(TEXT("stains"), L)) return; TArray<FStain> N; for (const auto& V : *L) { const FIn E = V->AsObject(); FStain G; double Id = 0; if (!E || !E->TryGetNumberField(TEXT("id"), Id) || !Point(E, G.At) || N.Num() >= 100) continue; G.Id = int64(Id); if (FStain* O = X.Stains.FindByPredicate([&G](const FStain& Q) { return Q.Id == G.Id; })) { G = *O; O->Fx = 0; } N.Add(G); } for (FStain& O : X.Stains) if (O.Fx && X.W.IsValid()) ADsField::End(X.W.Get(), O.Fx); X.Stains = MoveTemp(N); X.NextNear = 0; }); }
		if (Now > A.NextNotes && !A.bNotesGo) { A.NextNotes = Now + 60; A.bNotesGo = true; DsOnline::Ask(TEXT("/notes"), MakeShared<FJsonObject>(), [Ar = A.Area](FIn J, int32)
		{
			FAll& X = S(); X.bNotesGo = false; FList L; if (!J || X.Area != Ar || !J->TryGetArrayField(TEXT("notes"), L)) return; TArray<FNote> N;
			for (const auto& V : *L) { const FIn E = V->AsObject(); FNote G; double Id = 0, Yaw = 0; if (!E || !E->TryGetNumberField(TEXT("id"), Id) || !Point(E, G.At) || N.Num() >= 100) continue; G.Id = int64(Id); E->TryGetNumberField(TEXT("yaw"), Yaw); G.Yaw = Yaw; FString Own; E->TryGetStringField(TEXT("say"), Own); G.Say = Plain(Own); E->TryGetNumberField(TEXT("form"), G.Form); E->TryGetNumberField(TEXT("word"), G.Word); E->TryGetNumberField(TEXT("up"), G.Up); E->TryGetNumberField(TEXT("down"), G.Down); E->TryGetNumberField(TEXT("vote"), G.Vote); E->TryGetBoolField(TEXT("mine"), G.bMine); if (G.Say.IsEmpty() && (!Book().W.Contains(G.Form) || (G.Word && !Book().W.Contains(G.Word)))) continue; if (FNote* O = X.Notes.FindByPredicate([&G](const FNote& Q) { return Q.Id == G.Id; })) { G.Nr = O->Nr; G.Body = O->Body; O->Body = nullptr; } else G.Nr = First + ++X.Count; N.Add(G); }
			for (FNote& O : X.Notes) if (ADsMessage* B = O.Body.Get()) B->Destroy(); X.Notes = MoveTemp(N); X.NextNear = 0;
		}); }
	}

	static void Near(ADsPlayer* P)
	{
		FAll& A = S(); const double Now = Clock(); if (Now < A.NextNear) return; A.NextNear = Now + 0.5; const FVector Eye = P->GetActorLocation(); UWorld* W = P->GetWorld();
		TArray<TPair<double, int32>> Q; for (int32 i = 0; i < A.Stains.Num(); ++i) Q.Add({ FVector::Dist(A.Stains[i].At, Eye), i }); Q.Sort([](const TPair<double, int32>& X, const TPair<double, int32>& Y) { return X.Key < Y.Key; });
		for (int32 k = 0; k < Q.Num(); ++k) { FStain& G = A.Stains[Q[k].Value]; const double D = k < 10 ? Q[k].Key : k < 14 ? FMath::Clamp(Q[k].Key, 6001., 7001.) : 9000.; if (!G.Fx && D < 6000) G.Fx = ADsField::Play(W->GetFirstPlayerController(), TEXT("player_bloodstain_self_experience_place_reclaim_000102"), G.At + FVector(0, 0, 4)); else if (G.Fx && D > 7000) ADsField::End(W, G.Fx); }
		TArray<TPair<double, int32>> L; for (int32 i = 0; i < A.Notes.Num(); ++i) L.Add({ FVector::Dist(A.Notes[i].At, Eye), i }); L.Sort([](const TPair<double, int32>& X, const TPair<double, int32>& Y) { return X.Key < Y.Key; });
		for (int32 k = 0; k < L.Num(); ++k)
		{
			FNote& G = A.Notes[L[k].Value]; ADsMessage* B = G.Body.Get(); const bool bWant = k < 14 && L[k].Key < (B ? 5500 : 4500); if (B && !bWant) { B->Destroy(); G.Body = nullptr; } if (B || !bWant) continue;
			FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; if (ADsMessage* M = W->SpawnActor<ADsMessage>(G.At, FRotator(0, G.Yaw, 0), Sp)) { M->Init(G.Nr); G.Body = M; }
		}
	}

	static FNote* ByNr(int32 Nr) { return S().Notes.FindByPredicate([Nr](const FNote& G) { return G.Nr == Nr; }); }
	FString Words(int32 Id) { const FNote* G = ByNr(Id); return G ? Text(*G) : FString(); }

	static void Rate(int32 Nr, int32 Mark)
	{
		FNote* G = ByNr(Nr); if (!G) return; const TSharedRef<FJsonObject> O = MakeShared<FJsonObject>(); O->SetNumberField(TEXT("id"), double(G->Id)); O->SetNumberField(TEXT("mark"), Mark);
		DsOnline::Ask(TEXT("/rate"), O, [Nr, Mark](FIn J, int32) { FNote* Q = ByNr(Nr); if (!J || !Q || !J->HasField(TEXT("up"))) return; J->TryGetNumberField(TEXT("up"), Q->Up); J->TryGetNumberField(TEXT("down"), Q->Down); Q->Vote = Mark; UE_LOG(LogTemp, Display, TEXT("Ds: online: rated, %d fine, %d foul"), Q->Up, Q->Down); });
	}
	static void Thanks(FIn J) { FString Er; if (J) J->TryGetStringField(TEXT("error"), Er); if (J && J->HasField(TEXT("ok"))) { Say(TEXT("Thank you. The report has been sent and will be looked at.")); UE_LOG(LogTemp, Display, TEXT("Ds: online: reported")); } else Say(Er == TEXT("enough") ? TEXT("You have sent many reports today. Please try again tomorrow.") : TEXT("The report could not be sent.")); }
	static void Accuse()
	{
		DsOnline::Ask(TEXT("/met"), MakeShared<FJsonObject>(), [](FIn J, int32)
		{
			FList M; if (!J || !J->TryGetArrayField(TEXT("met"), M)) { Say(TEXT("The online server does not answer.")); return; } TArray<TPair<FString, int32>> L; TArray<FString> Ids;
			for (const auto& V : *M) { const FIn E = V->AsObject(); FString Who, Nm, Kind; int32 Lv = 1; if (!E || !E->TryGetStringField(TEXT("who"), Who)) continue; E->TryGetStringField(TEXT("name"), Nm); E->TryGetStringField(TEXT("kind"), Kind); E->TryGetNumberField(TEXT("level"), Lv); const TCHAR* K = Kind == TEXT("host") ? TEXT("host") : Kind == TEXT("blue") ? TEXT("blue phantom") : Kind == TEXT("orange") ? TEXT("orange phantom") : Kind == TEXT("red") ? TEXT("duel") : Kind == TEXT("monk") ? TEXT("Old Monk's champion") : TEXT("invader"); L.Add({ DsWords::Fill(TEXT("%s, level %d (%s)"), { Plain(Nm), FString::FromInt(Lv), DsWords::Of(K) }), Ids.Add(Who) }); }
			if (!L.Num()) { Tell(TEXT("You have not met anybody online in the last 24 hours.")); return; }
			Rows(TEXT("Report a player"), TEXT("Whom did you meet?"), L, [Ids](int32 I)
			{
				if (!Ids.IsValidIndex(I)) return; Rows(TEXT("Report a player"), TEXT("What happened?"), { { TEXT("Offensive name"), 0 }, { TEXT("Cheating"), 1 }, { TEXT("Harassment"), 2 }, { TEXT("Something else"), 3 } }, [Who = Ids[I]](int32 R) { static const TCHAR* const Y[4] = { TEXT("name"), TEXT("cheat"), TEXT("abuse"), TEXT("other") }; if (R < 0 || R > 3) return; const TSharedRef<FJsonObject> O = MakeShared<FJsonObject>(); O->SetStringField(TEXT("who"), Who); O->SetStringField(TEXT("why"), Y[R]); DsOnline::Ask(TEXT("/charge"), O, [](FIn J2, int32) { Thanks(J2); }); });
			});
		});
	}
	static void Read(int32 Nr)
	{
		const FNote* G = ByNr(Nr); if (!G) return; const FString Un = FString::Printf(TEXT("%s  %s %d   %s %d"), *DsWords::Of(DSW(F24836FB)), *DsWords::Of(DSW(E8AEE6C4)), G->Up, *DsWords::Of(DSW(CE00B542)), G->Down); TArray<TPair<FString, int32>> L; L.Add({ DSW(8C924785), 0 });
		if (G->bMine) L.Add({ DSW(B454AE9C), 3 }); else { if (G->Vote != 1) L.Add({ DSW(E99A0547), 1 }); if (G->Vote != -1) L.Add({ DSW(B6F200C1), 2 }); if (G->Say.Len()) L.Add({ TEXT("Report this message"), 4 }); }
		Rows(Text(*G), Un, L, [Nr](int32 R)
		{
			if (R == 4) { Ask(TEXT("Report this message?\n \nIt disappears for you at once, and we look at it."), [Nr](int32 Y2) { FNote* Q = ByNr(Nr); if (Y2 != 1 || !Q) return; const int64 Id = Q->Id; const TSharedRef<FJsonObject> O = MakeShared<FJsonObject>(); O->SetNumberField(TEXT("id"), double(Id)); DsOnline::Ask(TEXT("/flag"), O, [Id](FIn J, int32) { Thanks(J); if (!J || !J->HasField(TEXT("ok"))) return; for (FNote& G2 : S().Notes) if (G2.Id == Id) if (ADsMessage* B = G2.Body.Get()) B->Destroy(); S().Notes.RemoveAll([Id](const FNote& G2) { return G2.Id == Id; }); }); }); return; }
			if (R == 1 || R == 2) Rate(Nr, R == 1 ? 1 : -1); ADsPlayer* P = Me(); if (R != 3 || !P) return;
			Ask(DSW(E749A35F), [Nr](int32 Y) { FNote* Q = ByNr(Nr); if (Y != 1 || !Q) return; const TSharedRef<FJsonObject> O = MakeShared<FJsonObject>(); O->SetNumberField(TEXT("id"), double(Q->Id)); DsOnline::Ask(TEXT("/erase"), O, [](FIn, int32) { S().NextNotes = 0; }); if (ADsMessage* B = Q->Body.Get()) B->Destroy(); const int64 Id = Q->Id; S().Notes.RemoveAll([Id](const FNote& G) { return G.Id == Id; }); });
		});
	}

	bool Touch(ADsPlayer* P, bool bYes)
	{
		FAll& A = S(); if (!bUse || !A.Area) return false; const FVector Feet = FeetOf(P); FStain* B = nullptr; double Best = 130 * 130; for (FStain& G : A.Stains) if (const double D = FVector::DistSquared(G.At, Feet); D < Best) { Best = D; B = &G; } FNote* N = nullptr; for (FNote& G : A.Notes) if (const ADsMessage* M = G.Body.Get()) if (const double D = FVector::DistSquared(M->GetActorLocation(), Feet); D < Best) { Best = D; N = &G; B = nullptr; }
		if (N) { P->Action = N->bMine ? DSW(216445FC) : DSW(BCCACA28); if (bYes && !P->Busy()) Read(N->Nr); return true; } if (!B) return false; if (B->bBusy) { P->Action = DSW(66C9DF23); return true; } P->Action = DSW(65C9DD90); if (!bYes || P->Busy()) return true;
		B->bBusy = true; const int64 Id = B->Id; const TSharedRef<FJsonObject> O = MakeShared<FJsonObject>(); O->SetNumberField(TEXT("id"), double(Id)); DsOnline::Ask(TEXT("/tape"), O, [Id](FIn J, int32) { FString Lk, Tp; if (J && J->TryGetStringField(TEXT("look"), Lk) && J->TryGetStringField(TEXT("tape"), Tp) && Begin(Lk, Tp, 5, Id)) return; for (FStain& G : S().Stains) if (G.Id == Id) G.bBusy = false; }); return true;
	}

	void Praised(int32 N) { ADsPlayer* P = Me(); if (!P || P->bDead) return; Say(DSW(95C1F625)); P->Hp = P->HpMax; DsSound::Ui(P, TEXT("sys_decide")); UE_LOG(LogTemp, Display, TEXT("Ds: online: own message rated %d times"), N); }

	void Warned(int32 N) { S().Warn = FMath::Max(1, N); }

	void Clear()
	{
		FAll& A = S(); UWorld* W = A.W.Get(); for (FStain& G : A.Stains) if (G.Fx && W) ADsField::End(W, G.Fx); for (FNote& G : A.Notes) if (ADsMessage* B = G.Body.Get()) B->Destroy(); for (FShow& X : A.Shows) if (ADsGuest* B = X.Body.Get()) B->Destroy();
		A.Stains.Reset(); A.Notes.Reset(); A.Shows.Reset(); A.NextStains = A.NextNotes = 0;
	}

	void Tick(UWorld* W, ADsPlayer* P, float Dt, int32 Area, int32 People, bool bStands, bool bAlone)
	{
		FAll& A = S(); const double Now = Clock(); if (A.W.Get() != W) { A.W = W; A.Stains.Reset(); A.Notes.Reset(); A.Shows.Reset(); A.Ring.Reset(); A.SendAt = 0; }
		if (DsAgain::Visit() != A.Visit) { A.Visit = DsAgain::Visit(); Clear(); A.Ring.Reset(); A.CalmTill = Now + 5; A.SendAt = 0; } if (!bUse || !DsOnline::Ready()) { if (A.Stains.Num() + A.Notes.Num() + A.Shows.Num()) Clear(); A.Area = 0; return; }
		if (Area != A.Area) { const bool bHad = A.Area != 0; A.Area = Area; if (bHad) { for (FStain& G : A.Stains) if (G.Fx) ADsField::End(W, G.Fx); A.Stains.Reset(); for (FNote& G : A.Notes) if (ADsMessage* B = G.Body.Get()) B->Destroy(); A.Notes.Reset(); } A.NextStains = A.NextNotes = Now + 1.2; }
		if ((A.Warn || bAccuse) && bStands && !P->bMenu && !P->bDead && !P->Busy() && !DsPage::IsOpen()) { if (A.Warn) { const int32 N = A.Warn; A.Warn = 0; Tell(DsWords::Of(TEXT("A message of yours was reported and removed.\n \n")) + Rules() + TEXT("\n \n") + Ban(N)); } else { bAccuse = false; Accuse(); } }
		Note(P); if (A.SendAt > 0 && Now > A.SendAt) SendStain(); Play(); if (!bStands || !Area) return; Fetch(); Near(P); if (Now > A.CalmTill && People > 1 && bAlone) Walks(P);
		const APlayerController* C = W->GetFirstPlayerController(); if (C && !UDsMenu::Typing() && (DsBind::Hit(C, DsBind::EAct::Message) || C->WasInputKeyJustPressed(EKeys::Gamepad_Special_Left))) Compose(P);
	}

	FString State() { const FAll& A = S(); int32 Sh = 0, Up = 0; for (const FStain& G : A.Stains) Sh += G.Fx != 0; for (const FNote& G : A.Notes) Up += G.Body.IsValid(); return FString::Printf(TEXT("stains %d (%d shown) notes %d (%d shown) ghosts %d (%d in all) ring %d"), A.Stains.Num(), Sh, A.Notes.Num(), Up, A.Shows.Num(), A.Played, A.Ring.Num()); }
	bool Is(const FString& What) { const FAll& A = S(); if (What == TEXT("stain")) return A.Stains.Num() > 0; if (What == TEXT("note")) return A.Notes.Num() > 0; if (What == TEXT("ghost")) return A.Shows.Num() > 0; return false; }
	bool Spot(const FString& What, FVector& At) { const FAll& A = S(); if (What == TEXT("stain") && A.Stains.Num()) { At = A.Stains[0].At; return true; } if (What == TEXT("note") && A.Notes.Num()) { At = A.Notes[0].At; return true; } if (What == TEXT("ghost") && A.Shows.Num() && A.Shows[0].Body.IsValid()) { At = A.Shows[0].Body->GetActorLocation(); return true; } return false; }
	void Test(ADsPlayer* P, const TArray<FString>& X) { if (X.Num() > 2 && X[2] == TEXT("fetch")) { S().NextNotes = S().NextStains = S().NextWalks = 0; } else if (X.Num() > 3 && X[2] == TEXT("write")) Leave(FCString::Atoi(*X[3]), X.Num() > 4 ? FCString::Atoi(*X[4]) : 0); else if (X.Num() > 2 && X[2] == TEXT("compose")) Compose(P); else if (X.Num() > 2 && X[2] == TEXT("pen")) Pen(); else if (X.Num() > 3 && X[2] == TEXT("own")) { FString T; for (int32 i = 3; i < X.Num(); ++i) T += (i > 3 ? TEXT(" ") : TEXT("")) + X[i]; Leave(0, 0, T); } else if (X.Num() > 2 && X[2] == TEXT("accuse")) bAccuse = true; else if (X.Num() > 3 && X[2] == TEXT("rate") && S().Notes.Num()) Rate(S().Notes[0].Nr, FCString::Atoi(*X[3])); else if (X.Num() > 2 && X[2] == TEXT("touch")) Touch(P, true); }
}
