#pragma once
#include "CoreMinimal.h"
#include "DsData.h"
#include "DsWords.h"

namespace DsIn
{

	inline FLinearColor L(float R, float G, float B, float A = 1) { return FLinearColor(R, G, B, A); }
	inline FLinearColor P(float R, float G, float B, float A = 1) { auto F = [](float X) { return X <= 0.04045f ? X / 12.92f : FMath::Pow((X + 0.055f) / 1.055f, 2.4f); }; return FLinearColor(F(R), F(G), F(B), A); }
	inline FLinearColor Rgb(int32 R, int32 G, int32 B, float A = 1) { return P(R / 255.f, G / 255.f, B / 255.f, A); }
	inline const FLinearColor Main = L(0.7529f, 0.7529f, 0.7529f), Rest = L(0.2423f, 0.2423f, 0.2423f), Off = L(0.0319f, 0.0319f, 0.0319f), Gold = L(0.5348f, 0.43f, 0.1658f), Sub = L(0.193f, 0.1489f, 0.0449f), Bright(1, 1, 1, 1), Glow = P(0.173f, 0.37f, 0.345f);
	inline const TCHAR* const Told[10] = {
		DSW(1527D6BB), DSW(33D09A6F),
		DSW(69EA6E9F), DSW(53875A4F),
		DSW(208E98E6), DSW(37C373B0),
		DSW(2A9A9B49), DSW(204D197A),
		DSW(E3EEDEC3), DSW(3DA023E7) };

	struct FGift { const TCHAR* Name; const TCHAR* Say; const TCHAR* Num; const TCHAR* Wt; int32 Cat, Id; };
	inline const FGift Gifts[10] = {
		{ DSW(CB1F6ACE), TEXT(""), TEXT(""), TEXT(""), DsNone, 0 },
		{ DSW(CC1F6C61), DSW(91CCE9FA), DSW(F94604BD), DSW(C973F714), DsGoods, 1022 }, { DSW(C91F67A8), DSW(90CCE867), DSW(F6460004), DSW(CC73FBCD), DsGoods, 9924 }, { DSW(CA1F693B), DSW(8FCCE6D4), DSW(F7460197), DSW(CB73FA3A), DsGoods, 9926 },
		{ DSW(CF1F711A), DSW(8ECCE541), DSW(F445FCDE), DSW(C673F25B), DsGoods, 9925 }, { DSW(D01F72AD), DSW(8DCCE3AE), DSW(F545FE71), DSW(C573F0C8), DsRing, 9962 }, { DSW(CD1F6DF4), DSW(8CCCE21B), DSW(F245F9B8), DSW(C873F581), DsGoods, 1012 },
		{ DSW(CE1F6F87), DSW(8BCCE088), DSW(F345FB4B), DSW(C773F3EE), DsGoods, 1013 }, { DSW(C31F5E36), DSW(8ACCDEF5), DSW(F045F692), DSW(C273EC0F), DsGoods, 1014 }, { DSW(C41F5FC9), DSW(89CCDD62), DSW(F145F825), DSW(C173EA7C), DsWeapon, 160400 } };
	inline const TCHAR* const Cats[12] = { DSW(54E8F646), DSW(5EBA29FF), DSW(8C5B1893), DSW(657A034C), DSW(DADF93D8), DSW(A3DD7023), DSW(8E27AF51), DSW(812F33A5), DSW(38B0A33C), DSW(CF13C7B2), DSW(732659F7), DSW(4C11009C) };
	inline const TCHAR* const CatSay[12] = { DSW(24863A3C), DSW(9A3EA951), DSW(3C291759), DSW(3720FFA2), DSW(FFDA49DA), DSW(B33DB309), DSW(B8D4FA8B), DSW(63D8630B), DSW(F7803FA6), DSW(3008D644), DSW(27DD9A14), DSW(2A85739A) };
}
