#pragma once
#include "CoreMinimal.h"
class UWorld; struct FLoadingScreenAttributes;

namespace DsBuildPage
{

	int32 Num();
	const TCHAR* Map(int32 Stage);

	void Open(UWorld* W, const TArray<bool>& Done);

	void Close();
	bool IsOpen();

	void Stage(int32 I);

	void Views(float Share);

	void Built();

	void Leaving();

	void Loading(FLoadingScreenAttributes& A);

	void Tick(UWorld* W);

	double Shown();

	bool Skipped();

	bool Out();
}
