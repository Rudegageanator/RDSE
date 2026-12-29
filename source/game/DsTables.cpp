#include "DsTables.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

const TArray<TArray<FString>>& DsTables::Rows(const TCHAR* File)
{
	static TMap<FString, TUniquePtr<TArray<TArray<FString>>>> All; if (const TUniquePtr<TArray<TArray<FString>>>* X = All.Find(File)) return **X;
	TUniquePtr<TArray<TArray<FString>>>& O = All.Add(File, MakeUnique<TArray<TArray<FString>>>()); TArray<FString> L;
	if (!FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data") / File))) UE_LOG(LogTemp, Error, TEXT("Ds: Data/%s is missing (clean/ds_code.py makes it)"), File);
	for (const FString& X : L) { TArray<FString> P; X.ParseIntoArrayWS(P); if (P.Num()) O->Add(MoveTemp(P)); }
	return *O;
}
