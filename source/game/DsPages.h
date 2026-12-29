#pragma once
#include "CoreMinimal.h"
#include "DsMenu.h"
#include "DsWords.h"
#include "BinkMediaPlayer.h"
#include "BinkMediaTexture.h"
#include "UObject/StrongObjectPtr.h"
class APlayerController; class FDsPage;

namespace DsPage
{

	bool Open(APlayerController* PC, int32 MenuNr, int32 First = 0, int32 Last = 0, int32 Mode = 0);

	bool OpenTravel(APlayerController* PC, int32 World, bool bFirst, bool bInLevel = false);
	  int32 Place();
	bool IsOpen(); void Close();   bool Put(APlayerController* PC, FDsPage* N);
	  void Draw(UCanvas* C, APlayerController* PC, float Dt);
	  bool Chosen();
	  FString Case();
	  int32 State();
	  int32 Room(bool bMiracle); int32 Used(bool bMiracle);
}

struct FDsPageData
{
	struct FWep { int32 From = 0, Price = 0, Fix = 0, Dur = 0, Kind = 0; TArray<TPair<int32, int32>> Mat; };
	struct FSpell { FString Info, Long, Film; int32 Faith = 0; }; struct FPlace { int32 World = 0; FString Name, Text, Film; };

	struct FInfo { int32 Types = 0, Crit = 0, Poison = 0, Plague = 0, Bleed = 0, Far = 0, Curve = 0; FString Kind; }; TMap<int32, FInfo> Say;   FPlace Nexus;
	TMap<int32, FWep> Wep; TMap<int32, TArray<int32>> Made; TMap<int32, TPair<int32, int32>> Arm, Good; TMap<int32, FSpell> Spell; TMap<int32, TArray<TPair<int32, int32>>> Sale; TArray<FPlace> Places;
	static const FDsPageData& Get();
};

struct FDsFilm { FString Running; uint64 Seen = 0; TStrongObjectPtr<UBinkMediaPlayer> Player; TStrongObjectPtr<UBinkMediaTexture> Screen; void Draw(UDsMenu* M, const FString& File, float X, float Y, float W, float H); void Off(); };

class FDsPage
{
public:
	virtual ~FDsPage(); virtual void Begin() {} virtual void Show(float Dt) = 0;
	  bool bClear = false; const TCHAR* Opens = TEXT("sys_open"); const TCHAR* Shuts = TEXT("sys_close"); TFunction<void()> After;
	int32 Nr = 0, First = 0, Last = 0, Mode = 0; UDsMenu* M = nullptr; ADsPlayer* P = nullptr; TWeakObjectPtr<APlayerController> PC; float Age = 0; bool bDone = false, bPicked = false; TArray<FString> Log;
	static FDsPage* MakeLevel(); static FDsPage* MakeSmith(); static FDsPage* MakeBuy(); static FDsPage* MakeBox(); static FDsPage* MakeMagic(); static FDsPage* MakeTravel();
	void Frame(UCanvas* C, float Dt);   virtual FString Case() const { return FString::Printf(TEXT("nr=%d rows=%d sel=%d sheet=%d leaf=%d ask=%d "), Nr, Rows.Num(), Sel, Sheet, Leaf, (int32)Asked.bOpen); }

protected:
	static FLinearColor Rgb(int32 R, int32 G, int32 B, float A = 1) { FLinearColor L(FColor(R, G, B)); L.A = A; return L; }
	static FLinearColor Lin(float R, float G, float B, float A = 1) { return FLinearColor(R, G, B, A); }
	static FString Num(float V) { return FString::FormatAsNumber(FMath::RoundToInt(V)); }
	static const FLinearColor White, Gold, Sub, Desc, Line, Teal, Red, Better, Worse;
	void Sound(const TCHAR* Cue) const; void Add(const TCHAR* N, float X, float Y, float W, float H, const FLinearColor& Col) const;
	bool Yes() const, No() const; int32 Down() const, Right() const;
	void Header(const TCHAR* Word, const TCHAR* Icon, float Size, float X, float Y);

	struct FAsk { bool bOpen = false, bMany = false, bNote = false; FString Title, Word[2] = { DSW(468E2586), DSW(3B7EDA7C) }; int32 Num = 1, Max = 1, Each = 0, Sel = 0; float Since = 0; } Asked;
	void Ask(const FString& T, int32 Max = 1, int32 Each = 0, bool bMany = false); void Note(const FString& T);
	  int32 Answer();

	struct FRow { int32 Cat = DsGoods, Id = 0, Num = 0, Price = -1, Soul = 0, SoulNum = 0, Row = 0, At = -1; bool bOff = false, bBack = false; };
	TArray<FRow> Rows; int32 Sel = 0, Top = 0; bool bInfo = false;   int32 Sheet = 0, Leaf = 0;
	  bool Pick(bool bKeys);   virtual void Flip() { Leaf = (Leaf + 1) % 4; }
	  void Shelf(const FRow& R, bool bPays = true, int32 Pages = 4);
	void Rack(const FString& Empty); void Info(const TCHAR* T); void Souls(float Cy); void Price(int32 V, float Y, bool bCan);
	void Card(int32 Cat, int32 Id, const FString& Name, float Bottom, const TCHAR* Key = TEXT("F")); void Transparent(float X, float Y, float W, float B);
	virtual void Extra(const FRow& R, float Y);
	  int32 Kinds(const TArray<int32>& Show, int32 Now, float X, float NameY, bool bKeys, bool bShoulder);
	  static int32 KindOf(int32 Cat, int32 Id);
	UTexture2D* Picture(int32 Cat, int32 Id) const; static FString NameOf(int32 Cat, int32 Id); static FString Words(int32 Cat, int32 Id); static float Weight(int32 Cat, int32 Id); static float Carried(); static bool Worn(int32 Cat, int32 Id);
	void Changed() const;

	void Film(const FString& File, float X, float Y, float W, float H) { Reel.Draw(M, File, X, Y, W, H); } void NoFilm() { Reel.Off(); } FDsFilm Reel;
};
