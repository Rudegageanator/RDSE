#include "DsWhere.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#if !WITH_EDITOR
#include <cstdlib>
#include "Windows/WindowsHWrapper.h"

static FDelayedAutoRegisterHelper GDsEnd(EDelayedRegisterRunPhase::EndOfEngineInit, [] { FCoreDelegates::OnExit.AddLambda([] { std::atexit([] { ::TerminateProcess(::GetCurrentProcess(), 0); }); }); });
#endif

FString DsWhere::Film(const FString& Name)
{
	const FString File = Name + TEXT(".bk2");

	for (const FString& D : { FPaths::ProjectDir() / TEXT("Movies"), FPaths::ProjectContentDir() / TEXT("Movies") }) { const FString P = FPaths::ConvertRelativePathToFull(D / File); if (FPaths::FileExists(P)) return P; }

	static const FString Dump = [] { FString S; FFileHelper::LoadFileToString(S, *(FPaths::ProjectContentDir() / TEXT("Ds/moviedir.txt"))); return S.TrimStartAndEnd(); }();
	if (!Dump.IsEmpty()) { const FString P = Dump / File; if (FPaths::FileExists(P)) return P; }
	return FString(TEXT("E:/DemonsSouls/data/videos/movies/")) + File;
}

static FString DsPackLine(const TCHAR* Key) { FString S; if (GConfig) GConfig->GetString(TEXT("DsPack"), Key, S, GGameIni); return S; }

bool DsWhere::Has(const FString& World)
{
	static const TArray<FString> L = [] { TArray<FString> A; DsPackLine(TEXT("Worlds")).ParseIntoArray(A, TEXT("+")); return A; }();
	return !L.Num() || L.Contains(World);
}

const FString& DsWhere::Build() { static const FString B = DsPackLine(TEXT("Build")); return B; }
