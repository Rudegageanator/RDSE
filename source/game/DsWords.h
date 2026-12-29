#pragma once
#include "CoreMinimal.h"

#define DSW(No) TEXT("\u00a7") TEXT(#No) TEXT("\u00a7")
#define DSWX(No, How) TEXT("\u00a7") TEXT(#No) TEXT(":") TEXT(#How) TEXT("\u00a7")
namespace DsWords
{
	struct FTongue { FString Code, Name, Font, Voice; };
	const TArray<FTongue>& Tongues();
	int32 Tongue();
	void Speak(int32 I);
	bool Foreign();
	FString Font();
	const TArray<FTongue>& Speeches();
	int32 Speech();
	void Hear(int32 I);
	bool Made(const FString& Voice);
	FString VoiceFile(const TCHAR* Folder, const FString& File);
	float VoiceTime(const FString& File, float Was);
	inline constexpr TCHAR Join = 0x2060;
	inline bool Has(const FString& T) { int32 I; return T.FindChar(TCHAR(0x00a7), I) || (Foreign() && !T.FindChar(Join, I)); }
	FString Own(const FString& T);
	FString En(const FString& T);
	FString Note(int32 Id);
	FString Fill(const TCHAR* T, const TArray<FString>& A);
	FString Shape(const FString& T);
	FString Upper(const FString& T);
	bool Rtl();
	void Pieces(const FString& T, TArray<FString>& W, TArray<bool>& Gap);

	FString Of(const FString& T);

	FString Put(const FString& T, const FString& Value);
}

namespace DsEight
{
	inline const TCHAR* const Word[8] = { DSW(F0CBB132), DSW(E1780E3F), DSW(F87F18C9), DSW(C3E97441), DSW(A345A448), DSW(AD1BC153), DSW(BFFE457C), DSW(FBE27E11) };
	inline const TCHAR* const Pic[8] = { TEXT("Vitality"), TEXT("Intelligence"), TEXT("Endurance"), TEXT("Strength"), TEXT("Dexterity"), TEXT("Magic"), TEXT("Faith"), TEXT("Luck") };
}
