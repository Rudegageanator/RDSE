#include "DsWords.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeLock.h"
#include "DsTongues.h"
#include "Hash/CityHash.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"

namespace DsWordsImpl
{

	static const TMap<uint32, FString>& Book()
	{
		static const TMap<uint32, FString> All = []
		{
			TMap<uint32, FString> B; TArray<FString> R; if (!FFileHelper::LoadFileToStringArray(R, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/words.txt")))) UE_LOG(LogTemp, Error, TEXT("Ds: Data/words.txt is missing: the menus have no words (clean/ds_words.py makes it)"));
			for (const FString& L : R) { FString No, W; if (L.Split(TEXT("\t"), &No, &W)) B.Add(FParse::HexNumber(*No), W.Replace(TEXT("\\n"), TEXT("\n"))); }
			UE_LOG(LogTemp, Display, TEXT("Ds: %d texts of the player's game"), B.Num()); return B;
		}();
		return All;
	}
	static void Lost(const FString& Mark)
	{
		static FCriticalSection Gate; static TSet<FString> Told; FScopeLock L(&Gate); bool bWas = false; Told.Add(Mark, &bWas); if (!bWas) UE_LOG(LogTemp, Warning, TEXT("Ds: no words for text %s"), *Mark);
	}
	static TCHAR Big(TCHAR C, bool bTurk)
	{
		if (C == 'i' && bTurk) return 0x130; if (C < 0x80) return FChar::ToUpper(C); if ((C >= 0xE0 && C <= 0xFE && C != 0xF7) || (C >= 0x430 && C <= 0x44F)) return C - 0x20; if (C == 0xFF) return 0x178; if (C == 0x131) return 'I'; if (C >= 0x450 && C <= 0x45F) return C - 0x50;
		if ((C >= 0x100 && C <= 0x137) || (C >= 0x14A && C <= 0x177)) return C & 1 ? C - 1 : C; if ((C >= 0x139 && C <= 0x148) || (C >= 0x179 && C <= 0x17E)) return C & 1 ? C : C - 1; return C;
	}
	static TCHAR Little(TCHAR C, bool bTurk)
	{
		if (C == 'I' && bTurk) return 0x131; if (C == 0x130) return 'i'; if (C < 0x80) return FChar::ToLower(C); if ((C >= 0xC0 && C <= 0xDE && C != 0xD7) || (C >= 0x410 && C <= 0x42F)) return C + 0x20; if (C >= 0x400 && C <= 0x40F) return C + 0x50; if (C == 0x178) return 0xFF;
		if ((C >= 0x100 && C <= 0x137) || (C >= 0x14A && C <= 0x177)) return C & 1 ? C : C + 1; if ((C >= 0x139 && C <= 0x148) || (C >= 0x179 && C <= 0x17E)) return C & 1 ? C + 1 : C; return C;
	}
	static bool Turk();
	static FString Uppers(FString W) { const bool b = Turk(); for (TCHAR& C : W) C = Big(C, b); return W; }
	static FString Two(const FString& W)
	{
		TArray<FString> P; TArray<bool> G; DsWords::Pieces(W, P, G); int32 All = 0; for (const FString& X : P) All += X.Len() + 1; if (P.Num() < 2 || All < (W[0] >= 0x2E80 ? 9 : 14)) return W;
		int32 At = 1, Best = MAX_int32, Now = 0; for (int32 I = 0; I + 1 < P.Num(); ++I) { Now += P[I].Len() + 1; const int32 D = FMath::Abs(2 * Now - All); if (D < Best) { Best = D; At = I + 1; } } FString O; for (int32 I = 0; I < P.Num(); ++I) O += (I == At ? TEXT("\n") : I && G[I] ? TEXT(" ") : TEXT("")) + P[I]; return O;
	}
	static FString Change(FString W, const FString& How, bool bFo = false)
	{
		for (int32 I = 0; I < How.Len();)
		{
			const TCHAR K = How[I++]; int32 N = 0; while (I < How.Len() && FChar::IsDigit(How[I])) N = N * 10 + (How[I++] - '0');
			if (K == 'u') W = Uppers(W); else if (K == 'l') { const bool b = Turk(); for (TCHAR& C : W) C = Little(C, b); } else if (K == 'f') { if (W.Len()) W[0] = Big(W[0], Turk()); }
			else if (bFo && K == 'b') W = Two(W); else if (bFo && K == 'w') { TArray<FString> L; W.ParseIntoArray(L, TEXT(" ")); if (L.Num() > 1 && L.Last().Len() < 3) L.Pop(); W = FString::Join(L, TEXT(" ")); int32 X; if (W.FindLastChar('+', X) || W.FindLastChar(TCHAR(0xFF0B), X)) W = W.Left(X).TrimEnd(); }
			else if (K == 't') { bool bNew = true; for (int32 J = 0; J < W.Len(); ++J) { int32 E = J; while (E < W.Len() && W[E] != ' ') ++E; if (bNew && E - J > 2) W[J] = FChar::ToUpper(W[J]); bNew = W[J] == ' '; } }
			else if (K == 'j') W.ReplaceInline(TEXT("\n"), TEXT(" ")); else if (K == 'c') W.LeftChopInline(1); else if (K == 'k') W.ReplaceInline(TEXT(","), TEXT(""));
			else if (K == 'n') { TArray<FString> L; W.ParseIntoArray(L, TEXT("\n"), false); if (bFo && L.Num() == 1) { if (N > 1) W.Empty(); continue; } W = L.IsValidIndex(N - 1) ? L[N - 1] : FString(); }
			else if (K == 'w' || K == 'b' || K == 's')
			{
				TArray<FString> L; W.ParseIntoArray(L, TEXT(" "), false); if (K == 'w') { W = L.IsValidIndex(N - 1) ? L[N - 1] : FString(); continue; }
				W.Reset(); for (int32 J = K == 's' ? N - 1 : 0; J < L.Num(); ++J) { if (!W.IsEmpty()) W += K == 'b' && J == N ? TEXT("\n") : TEXT(" "); W += L[J]; }
			}
		}
		return W;
	}
}

namespace DsWordsImpl
{
	using namespace DsWords;
	struct FTale { TMap<uint32, FString> Nr; TMap<uint64, FString> Line, Keyed; TMap<int32, FString> Note; TMap<uint64, FString> Own, Seen; };
	static uint64 Raw(const FString& T) { return CityHash64((const char*)*T, T.Len() * sizeof(TCHAR)); }
	static FCriticalSection Shut; static TSharedPtr<FTale, ESPMode::ThreadSafe> Tale; static TAtomic<int32> At(-1); static int32 Ear = -1; static TMap<FString, float> Long;

	static FString Utf(const char* S) { return FString(UTF8_TO_TCHAR(S)); }
	static uint64 Print(const FString& T, int32& N)
	{
		uint64 H = 0xcbf29ce484222325ull; N = 0;
		for (int32 I = 0; I < T.Len(); ++I)
		{
			TCHAR C = T[I]; if (C == '{') { int32 E = I; while (E < T.Len() && T[E] != '}') ++E; if (E < T.Len()) { I = E; continue; } } if (C == '<' && I + 1 < T.Len() && T[I + 1] == '?') { const int32 E = T.Find(TEXT("?>"), ESearchCase::CaseSensitive, ESearchDir::FromStart, I); if (E > 0) { I = E + 1; continue; } }
			if (C == '[' && T.Mid(I, 8) == TEXT("[button]")) { I += 7; continue; } if (C >= 'A' && C <= 'Z') C += 32; if ((C >= 'a' && C <= 'z') || (C >= '0' && C <= '9')) { H = (H ^ uint64(C)) * 0x100000001b3ull; N += C >= 'a'; }
		}
		return H;
	}
	static TSharedPtr<FTale, ESPMode::ThreadSafe> Read(const FString& Code)
	{
		TArray<FString> R; if (!FFileHelper::LoadFileToStringArray(R, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/lang") / Code + TEXT(".txt")))) return nullptr; TSharedPtr<FTale, ESPMode::ThreadSafe> B = MakeShared<FTale, ESPMode::ThreadSafe>();
		for (const FString& L : R)
		{
			FString K, W; if (L.IsEmpty() || L[0] == '@' || !L.Split(TEXT("\t"), &K, &W)) continue; W.ReplaceInline(TEXT("\\n"), TEXT("\n")); const TCHAR C = K[0]; K.RightChopInline(1);
			if (C == '#') B->Nr.Add(FParse::HexNumber(*K), W); else if (C == '=') B->Line.Add(FParse::HexNumber64(*K), W); else if (C == '+') B->Keyed.Add(FParse::HexNumber64(*K), W); else if (C == 'N') B->Note.Add(FCString::Atoi(*K), W);
		}
		for (int32 I = 0; I < DsTongues::SetNum; ++I) if (Code == Utf(DsTongues::Sets[I].Code)) for (int32 N = 0; N < DsTongues::Num; ++N) B->Own.Add(Raw(Utf(DsTongues::English[N]).Replace(TEXT("\\n"), TEXT("\n"))), Utf(DsTongues::Sets[I].T[N]).Replace(TEXT("\\n"), TEXT("\n")));
		UE_LOG(LogTemp, Display, TEXT("Ds: language %s: %d texts, %d sentences, %d of our own"), *Code, B->Nr.Num(), B->Line.Num(), B->Own.Num()); return B;
	}
	static void Take(int32 I) { const TArray<FTongue>& L = Tongues(); I = L.IsValidIndex(I) ? I : 0; TSharedPtr<FTale, ESPMode::ThreadSafe> B = I ? Read(L[I].Code) : nullptr; FScopeLock Lk(&Shut); Tale = B; At = B ? I : 0; }
	static TSharedPtr<FTale, ESPMode::ThreadSafe> Now() { if (Tongue() <= 0) return nullptr; FScopeLock Lk(&Shut); return Tale; }
	static bool Turk() { return Tongue() > 0 && Tongues()[Tongue()].Code == TEXT("tr"); }
	static FString Key(const TCHAR* K) { FString V; GConfig->GetString(TEXT("DsMenu"), K, V, GGameUserSettingsIni); return V; }
	static void Keep(const TCHAR* K, const FString& V) { GConfig->SetString(TEXT("DsMenu"), K, *V, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni); }
	static FString Joined(FString W) { W.ReplaceInline(TEXT("\n"), *(FString(TEXT("\n")) + Join)); return FString::Chr(Join) + W; }
	static bool Loud(const FString& T) { int32 Up = 0; for (const TCHAR C : T) { if (C >= 'a' && C <= 'z') return false; Up += C >= 'A' && C <= 'Z'; } return Up > 2; }
	static FString Look(FTale& B, const FString& T)
	{
		const uint64 Id = Raw(T); { FScopeLock Lk(&Shut); if (const FString* S = B.Seen.Find(Id)) return *S; }
		FString O = T; int32 N = 0; const uint64 H = Print(T, N);
		if (N > 1)
		{
			const FString* W = B.Own.Find(Id); const bool bOwn = W != nullptr; int32 Br; const bool bKeys = T.FindChar('{', Br); if (!W && bKeys) W = B.Keyed.Find(H); if (!W) W = B.Line.Find(H); if (!W && !bKeys) W = B.Keyed.Find(H);
			if (W && !W->IsEmpty())
			{
				FString R = *W; const FString Bare = T.TrimStartAndEnd();
				if (!bOwn) { int32 X; if (!T.FindChar('\n', X)) R.ReplaceInline(TEXT("\n"), T.FindChar('|', X) ? TEXT("|") : TEXT(" ")); if (Loud(T)) R = Uppers(R); if (Bare.EndsWith(TEXT(":")) && !R.EndsWith(TEXT(":")) && !R.EndsWith(TEXT("\uff1a"))) R += TEXT(":"); if (T.StartsWith(TEXT(" "))) R = TEXT(" ") + R; if (T.EndsWith(TEXT(" "))) R += TEXT(" "); }
				O = Joined(R);
			}
		}
		FScopeLock Lk(&Shut); if (B.Seen.Num() > 6000) B.Seen.Empty(); B.Seen.Add(Id, O); return O;
	}
	static FString Marks(const FString& T, FTale* B)
	{
		int32 A = INDEX_NONE; if (!T.FindChar(TCHAR(0x00a7), A)) return T;
		FString O = T.Left(A); const TCHAR* const Sign = TEXT("\u00a7");
		auto Next = [&T, Sign](int32 From) { return From < T.Len() ? T.Find(Sign, ESearchCase::CaseSensitive, ESearchDir::FromStart, From) : INDEX_NONE; };
		while (A != INDEX_NONE)
		{
			const int32 E = Next(A + 1); if (E == INDEX_NONE) { O += T.Mid(A); break; }
			const FString M = T.Mid(A + 1, E - A - 1); FString No = M, How; M.Split(TEXT(":"), &No, &How); const uint32 K = FParse::HexNumber(*No);
			const FString* W = B ? B->Nr.Find(K) : nullptr; const bool bFo = W != nullptr; if (!W) W = Book().Find(K); if (W) O += How.IsEmpty() ? *W : Change(*W, How, bFo); else { Lost(No); O += TEXT("..."); }
			A = Next(E + 1); O += A == INDEX_NONE ? T.Mid(E + 1) : T.Mid(E + 1, A - E - 1);
		}
		return O;
	}
	struct FJoin { TCHAR Base; uint16 First; uint8 Forms; };
	static const FJoin* Arab(TCHAR C)
	{
		static const FJoin L[] = { { 0x621, 0xFE80, 1 }, { 0x622, 0xFE81, 2 }, { 0x623, 0xFE83, 2 }, { 0x624, 0xFE85, 2 }, { 0x625, 0xFE87, 2 }, { 0x626, 0xFE89, 4 }, { 0x627, 0xFE8D, 2 }, { 0x628, 0xFE8F, 4 }, { 0x629, 0xFE93, 2 }, { 0x62A, 0xFE95, 4 }, { 0x62B, 0xFE99, 4 }, { 0x62C, 0xFE9D, 4 }, { 0x62D, 0xFEA1, 4 }, { 0x62E, 0xFEA5, 4 }, { 0x62F, 0xFEA9, 2 }, { 0x630, 0xFEAB, 2 }, { 0x631, 0xFEAD, 2 }, { 0x632, 0xFEAF, 2 }, { 0x633, 0xFEB1, 4 }, { 0x634, 0xFEB5, 4 }, { 0x635, 0xFEB9, 4 }, { 0x636, 0xFEBD, 4 }, { 0x637, 0xFEC1, 4 }, { 0x638, 0xFEC5, 4 }, { 0x639, 0xFEC9, 4 }, { 0x63A, 0xFECD, 4 }, { 0x641, 0xFED1, 4 }, { 0x642, 0xFED5, 4 }, { 0x643, 0xFED9, 4 }, { 0x644, 0xFEDD, 4 }, { 0x645, 0xFEE1, 4 }, { 0x646, 0xFEE5, 4 }, { 0x647, 0xFEE9, 4 }, { 0x648, 0xFEED, 2 }, { 0x649, 0xFEEF, 2 }, { 0x64A, 0xFEF1, 4 } };
		if (C < 0x621 || C > 0x64A) return nullptr; for (const FJoin& J : L) if (J.Base == C) return &J; return nullptr;
	}
	static bool Mark(TCHAR C) { return (C >= 0x64B && C <= 0x65F) || C == 0x670; }
	static bool Wide(TCHAR C) { return (C >= 0x2E80 && C < 0xAC00) || (C >= 0xF900 && C < 0xFB00) || (C >= 0xFE30 && C < 0xFE50) || (C >= 0xFF00 && C < 0xFFEF); }
}

const TArray<DsWords::FTongue>& DsWords::Tongues()
{
	static const TArray<FTongue> L = [] { TArray<FTongue> O; O.Add({ TEXT("en"), TEXT("English"), TEXT(""), TEXT("en") }); TArray<FString> R; FFileHelper::LoadFileToStringArray(R, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/lang/list.txt"))); for (const FString& S : R) { TArray<FString> P; S.ParseIntoArray(P, TEXT("\t"), false); if (P.Num() > 3) O.Add({ P[0], P[1], P[2], P[3] }); } return O; }(); return L;
}
int32 DsWords::Tongue()
{
	using namespace DsWordsImpl; const int32 I = At; if (I >= 0) return I; static FCriticalSection Once; FScopeLock Lk(&Once); if (At >= 0) return At; if (!GConfig) return 0;
	FString Want; if (!FParse::Value(FCommandLine::Get(), TEXT("-Lang="), Want)) { Want = Key(TEXT("Language")); if (Want.IsEmpty()) { const FString W = FPlatformMisc::GetDefaultLanguage().ToLower(); const TArray<FTongue>& L = Tongues(); Want = TEXT("en"); if (W.StartsWith(TEXT("zh"))) Want = W.Contains(TEXT("tw")) || W.Contains(TEXT("hk")) || W.Contains(TEXT("mo")) || W.Contains(TEXT("hant")) ? TEXT("zh") : TEXT("zh-mo"); else if (W.StartsWith(TEXT("pt-br"))) Want = TEXT("pt-br"); else if (W.StartsWith(TEXT("es")) && !W.StartsWith(TEXT("es-es")) && W.Len() > 2) Want = TEXT("es-419"); else if (W.StartsWith(TEXT("nb")) || W.StartsWith(TEXT("nn"))) Want = TEXT("no"); else for (const FTongue& T : L) if (W.Left(2) == T.Code) Want = T.Code; Keep(TEXT("Language"), Want); } }
	Take(Tongues().IndexOfByPredicate([&Want](const FTongue& T) { return T.Code == Want; })); return At;
}
void DsWords::Speak(int32 I) { using namespace DsWordsImpl; Take(I); Keep(TEXT("Language"), Tongues()[Tongue()].Code); }
bool DsWords::Foreign() { return Tongue() > 0; }
FString DsWords::Font() { return Tongues()[Tongue()].Font; }
bool DsWords::Rtl() { return Foreign() && Tongues()[Tongue()].Code == TEXT("ar"); }

const TArray<DsWords::FTongue>& DsWords::Speeches() { static const TArray<FTongue> L = [] { TArray<FTongue> O; for (const FTongue& T : Tongues()) if (!T.Voice.IsEmpty()) O.Add(T); return O; }(); return L; }
bool DsWords::Made(const FString& V) { return V == TEXT("en") || FPaths::FileExists(FPaths::ProjectContentDir() / TEXT("Ds/voice") / V / TEXT("made.txt")); }
int32 DsWords::Speech()
{
	using namespace DsWordsImpl; if (Ear >= 0) return Ear; FString Want; if (!FParse::Value(FCommandLine::Get(), TEXT("-Voice="), Want)) Want = Key(TEXT("VoiceLanguage")); Ear = FMath::Max(0, Speeches().IndexOfByPredicate([&Want](const FTongue& T) { return T.Voice == Want; })); return Ear;
}
void DsWords::Hear(int32 I)
{
	using namespace DsWordsImpl; Ear = Speeches().IsValidIndex(I) ? I : 0; const FString V = Speeches()[Ear].Voice; Keep(TEXT("VoiceLanguage"), V); Long.Empty(); const FString F = FPaths::ProjectSavedDir() / TEXT("voices_wanted.txt");
	if (Made(V)) IFileManager::Get().Delete(*F, false, true, true); else FFileHelper::SaveStringToFile(V, *F, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}
FString DsWords::VoiceFile(const TCHAR* Folder, const FString& File)
{
	const FString Root = FPaths::ProjectContentDir() / Folder, V = Speeches()[Speech()].Voice; if (V != TEXT("en")) { const FString F = Root / V / File; if (FPaths::FileExists(F)) return F; } return Root / File;
}
float DsWords::VoiceTime(const FString& File, float Was)
{
	using namespace DsWordsImpl; const FString V = Speeches()[Speech()].Voice; if (V == TEXT("en")) return Was;
	if (!Long.Num()) { Long.Add(TEXT("-"), 0); TArray<FString> R; FFileHelper::LoadFileToStringArray(R, *(FPaths::ProjectContentDir() / TEXT("Ds/voice") / V / TEXT("made.txt"))); for (const FString& S : R) { FString A, B; if (S.Split(TEXT("\t"), &A, &B)) Long.Add(A, FCString::Atof(*B)); } }
	const float* T = Long.Find(FPaths::GetBaseFilename(File)); return T ? *T : Was;
}

FString DsWords::Of(const FString& T)
{
	using namespace DsWordsImpl; const TSharedPtr<FTale, ESPMode::ThreadSafe> B = Now(); int32 I; const bool bMark = T.FindChar(TCHAR(0x00a7), I);
	if (!B) return bMark ? Marks(T, nullptr) : T; if (T.IsEmpty()) return T; if (bMark) { const FString O = Marks(T, B.Get()); return O.FindChar(Join, I) ? O : Joined(O); } return T.FindChar(Join, I) ? T : Look(*B, T);
}
FString DsWords::En(const FString& T) { return DsWordsImpl::Marks(T, nullptr).Replace(*FString::Chr(Join), TEXT("")); }
FString DsWords::Own(const FString& T) { using namespace DsWordsImpl; const TSharedPtr<FTale, ESPMode::ThreadSafe> B = Now(); const FString* W = B ? B->Own.Find(Raw(T)) : nullptr; return W ? Joined(*W) : T; }
FString DsWords::Note(int32 Id) { using namespace DsWordsImpl; const TSharedPtr<FTale, ESPMode::ThreadSafe> B = Now(); const FString* W = B ? B->Note.Find(Id) : nullptr; return W ? *W : FString(); }
FString DsWords::Fill(const TCHAR* Fmt, const TArray<FString>& A)
{
	const FString T = Of(Fmt); FString O; int32 N = 0;
	for (int32 I = 0; I < T.Len(); ++I)
	{
		if (T[I] != '%') { O += T[I]; continue; } if (I + 1 < T.Len() && T[I + 1] == '%') { O += TEXT("%"); ++I; continue; }
		int32 E = I + 1; while (E < T.Len() && !FChar::IsAlpha(T[E])) ++E; if (A.IsValidIndex(N)) O += A[N]; ++N; I = E;
	}
	return O;
}
FString DsWords::Upper(const FString& T) { return DsWordsImpl::Uppers(T); }
FString DsWords::Shape(const FString& T)
{
	using namespace DsWordsImpl; bool bAny = false; for (const TCHAR C : T) if (C >= 0x600 && C < 0x700) { bAny = true; break; } if (!bAny) return T;
	TArray<TCHAR> S; for (const TCHAR C : T) if (!Mark(C) && C != Join) S.Add(C); TArray<TCHAR> O;
	auto Ties = [&S](int32 I) { if (!S.IsValidIndex(I)) return false; const FJoin* J = Arab(S[I]); return (J && J->Forms == 4) || S[I] == 0x640; }; auto Takes = [&S](int32 I) { if (!S.IsValidIndex(I)) return false; const FJoin* J = Arab(S[I]); return (J && J->Forms > 1) || S[I] == 0x640; };
	for (int32 I = 0; I < S.Num(); ++I)
	{
		const FJoin* J = Arab(S[I]); if (!J) { O.Add(S[I]); continue; } const bool bBack = Ties(I - 1);
		if (S[I] == 0x644 && I + 1 < S.Num()) { const TCHAR X = S[I + 1]; const int32 Lig = X == 0x622 ? 0xFEF5 : X == 0x623 ? 0xFEF7 : X == 0x625 ? 0xFEF9 : X == 0x627 ? 0xFEFB : 0; if (Lig) { O.Add(TCHAR(Lig + bBack)); S[I + 1] = 0x627; ++I; continue; } }
		const bool bOn = J->Forms == 4 && Takes(I + 1); O.Add(TCHAR(J->First + (J->Forms == 1 ? 0 : bBack && bOn ? 3 : bOn ? 2 : bBack ? 1 : 0)));
	}
	auto Kind = [](TCHAR C) { return (C >= 0x590 && C < 0x900) || (C >= 0xFB1D && C < 0xFF00) ? 2 : FChar::IsAlnum(C) || C == '%' || C == '+' ? 1 : 0; }; TArray<int32> K; for (const TCHAR C : O) K.Add(Kind(C));
	for (int32 I = 0; I < K.Num(); ++I) if (!K[I]) { int32 E = I; while (E < K.Num() && !K[E]) ++E; const int32 V = I && E < K.Num() && K[I - 1] == 1 && K[E] == 1 ? 1 : 2; for (int32 Q = I; Q < E; ++Q) K[Q] = V; I = E - 1; }
	FString R; for (int32 E = O.Num(); E > 0;) { int32 F = E - 1; while (F > 0 && K[F - 1] == K[E - 1]) --F; if (K[F] == 1) for (int32 Q = F; Q < E; ++Q) R += O[Q]; else for (int32 Q = E - 1; Q >= F; --Q) { const TCHAR C = O[Q]; R.AppendChar(TCHAR(C == '(' ? ')' : C == ')' ? '(' : C == '[' ? ']' : C == ']' ? '[' : C == 0xAB ? 0xBB : C == 0xBB ? 0xAB : int32(C))); } E = F; }
	return R;
}
void DsWords::Pieces(const FString& T, TArray<FString>& W, TArray<bool>& Gap)
{
	using namespace DsWordsImpl; W.Reset(); Gap.Reset(); FString Now; bool bGap = false, bKey = false; auto Put = [&] { if (!Now.IsEmpty()) { W.Add(Now); Gap.Add(bGap); Now.Reset(); bGap = false; } };
	static const FString Never = TEXT("\u3001\u3002\uff0c\uff0e\u300d\u300f\uff09\u3009\u300b\u3011\uff01\uff1f\u30fc\u3063\u3083\u3085\u3087\u30c3\u30e3\u30e5\u30e7\u3041\u3043\u3045\u3047\u3049\u30a1\u30a3\u30a5\u30a7\u30a9\u2026\uff1a\uff1b\u30fb,.!?:;)"), After = TEXT("\u300c\u300e\uff08\u3008\u300a\u3010(");
	auto In = [](const FString& L, TCHAR C) { int32 X; return L.FindChar(C, X); };
	for (const TCHAR C : T)
	{
		if (C == '{') bKey = true; if (C == ' ' && !bKey) { Put(); bGap = true; continue; }
		const TCHAR B = Now.IsEmpty() ? 0 : Now[Now.Len() - 1]; const bool bThai = C >= 0xE40 && C <= 0xE44 && B >= 0xE01 && B < 0xE80 && !(B >= 0xE40 && B <= 0xE44);
		if (B && !bKey && B != Join && ((Wide(C) || (Wide(B) && !In(TEXT("}"), B))) ? !In(Never, C) && !In(After, B) : bThai)) Put();
		Now += C; if (C == '}') bKey = false;
	}
	Put();
}

FString DsWords::Put(const FString& T, const FString& Value)
{
	const FString W = Of(T); const int32 A = W.Find(TEXT("<?"), ESearchCase::CaseSensitive), B = A < 0 ? -1 : W.Find(TEXT("?>"), ESearchCase::CaseSensitive, ESearchDir::FromStart, A); return B < 0 ? W : W.Left(A) + Value + W.Mid(B + 2);
}
