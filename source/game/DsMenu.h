#pragma once
#include "CoreMinimal.h"
#include "DsData.h"
#include "Engine/EngineTypes.h"
#include "SceneTypes.h"
#include "InputCoreTypes.h"
#include "DsPad.h"
#include "DsMenu.generated.h"
class UCanvas; class UTexture2D; class ADsPlayer; class APlayerController; class UDsFiles; struct FDsFilm;

enum class EDsTab : uint8 { Equipment, Inventory, Status, Tendency, Settings, Count };

namespace DsOpt
{
	extern int32 bHud, bHudStatus, bHudEquip, bHudSouls, bHudFinds, bHudEnemy, bHudAil, bBacking, bHelmet, bInvert, bAuto, Sens, Volume, Tex, Blur, LowEnd, Aniso, Render, Bright, Fov, ShowFps, VolFog, Aa;

	extern int32 Prompts, Rumble, Vram, Scale, Gen, Ray;
	bool CanRay(); bool Rays(); bool Traces(); bool HasFsr(); bool HasDlss(); int32 GenMost(); int32 AaNow(); void GenStart(); bool GenAsks(); void GenNote(const TCHAR* What); void GenAnswer(bool bKeep);
	int32 VramGb();

	extern int32 Shaders;

	void Fps(class UCanvas* C);

	extern void (*LowEndHook)(bool bOn);
	void Load(); void Save(); void Apply(); void MotionBlur(UWorld* W);
}

namespace DsMenuUse
{
	extern int32 Want, Count;

	bool Allowed(int32 Id);

	bool Belt(const FDsGood* G);
}

UCLASS()
class NEXUSUE_API UDsMenu : public UObject
{
	GENERATED_BODY()
public:
	bool bOpen = false;   static void DropPend();
	void Toggle(ADsPlayer* P);
	void Draw(UCanvas* Canvas, float W, float H, float Dt, ADsPlayer* P);

	bool Begin(UCanvas* Canvas, APlayerController* Con);
	void Hud(UCanvas* Canvas, float Dt, ADsPlayer* P, float Alpha = 1);
	void Boss(const FString& Name, float Now, float Was, int32 Bar = 0);

	void Place(const FString& World, const FString& Name, float K);
	void Prompt(const FString& T, float K = 1);
	void Found(const FString& T, int32 Num, UTexture2D* Icon, int32 Row, float In, float Out);

	void Popup(float X, float Y, float W, float H, bool bNpc = false);

	void Keyed(const FString& T, float Cx, float Cy, float Em, float Line, const FLinearColor* Col = nullptr);

	void WrappedKeyed(const FString& T, float X, float Cy, float W, float Em, float Line, const FLinearColor& Col);

	void Message(const FString& T, float K);
	void LockOn(const FVector2D& S);
	void Event(const TCHAR* Pic, float T, float Keep, const FString& L1, const FString& L2, const FLinearColor& Col, bool bLow);
	void Subtitle(const FString& T, bool bFade, float K = 1);

	void Strip(const FString& T, float Cy, float K, UTexture2D* Icon = nullptr, const FLinearColor& Col = FLinearColor::White);

	void Plain(const FString& T, float X, float Y, float Size, const FLinearColor& Col, bool bCentre);
	void Panel(float X, float Y, float W, float H, float K = 1);
	void Glow(float X, float Y, float W, float H, float K = 1);
	float Zoom = 1; static TWeakObjectPtr<UDsMenu> Art; static bool Typing();
	void Orb(const TCHAR* Pre, float Cx, float Cy, float Z, int32 Lean = 0);
	void Diamond(UTexture2D* T, float Cx, float Cy, float W, float H, float R, const FLinearColor& Col);
	void Turned(const TCHAR* N, float Cx, float Cy, float W, float H, float Deg, const FLinearColor& Col, float Part = 1);
	void Bar(const TCHAR* K, float Cap, float X, float Y, float W, float Now, float Was, const FLinearColor& Col);

	struct FGlyph { int32 X, Y, W, H; float Ox, Oy, Adv; };
	struct FSlot { int32 Cat, Id, Num; float X, Y, W, H; FString Name; };
	struct FOption { FString Name; int32* V; int32 Min, Max, Step; bool bSub, bGap; const TCHAR* const* Names = nullptr; };

	EDsTab Tab = EDsTab::Equipment;
	int32 Slot = 0, Pick = -1, PickSel = 0, Page = 0, Cat = 0, Sel = 0, Top = 0, TendPage = 0, SetCat = 0, SetSel = -1;
	  int32 InfoNo = 0, Side = 0; bool bInfo = false, bSorted = false;
	TArray<TPair<int32, int32>> List;

	int32 CmdId = 0, CmdSel = 0, AskSel = 0, Many = 0, GoodsSeen = -1; bool bAsk = false; uint64 CmdFrame = 0;
	void Commands(int32 Id, TArray<int32>& O) const; void DrawCommands(); void Counter(int32& Now, int32 Have, float Y, bool bNew); void Fit(const FString& T, float X, float Cy, float Em, float W, const FLinearColor& Col, int32 Align); void TradeButton(); void DrawTrade();

	UCanvas* C = nullptr; UDsFiles* Files = nullptr; APlayerController* PC = nullptr; ADsPlayer* Pl = nullptr;
	float Ox = 0, Oy = 0, U = 1, A = 0, Time = 0, Mx = -1, My = -1; bool bClick = false, bMoved = false;
	struct FLetters { FString Pre; TArray<int32> Ems; TArray<TMap<int32, FGlyph>> Glyphs; TMap<uint64, float> Pairs; }; TMap<FString, TSharedPtr<FLetters>> Sheets; FLetters* Plain0 = nullptr; FLetters* Forced = nullptr; mutable bool bRaw = false;

	void LoadFont(); FLetters* Sheet(const FString& Name); FLetters* Hand() const; const FGlyph* Glyph(const FLetters& F, int32 K, TCHAR Ch) const { return F.Glyphs.IsValidIndex(K) ? F.Glyphs[K].Find(Ch) : nullptr; }
	void Fold(const FString& T, float Em, float W, TArray<FString>& Out) const;
	bool Hit(std::initializer_list<FKey> Keys) const;
	bool Over(float X, float Y, float W, float H) const { return Mx >= X && Mx < X + W && My >= Y && My < Y + H; }

	void Rect(float X, float Y, float W, float H, const FLinearColor& Col);
	void Tile(UTexture2D* T, float X, float Y, float W, float H, const FLinearColor& Col, ESimpleElementBlendMode B = SE_BLEND_Translucent, FVector2D Uv0 = FVector2D(0, 0), FVector2D Uv1 = FVector2D(1, 1));
	void Img(const TCHAR* N, float X, float Y, float W, float H, const FLinearColor& Col = FLinearColor::White);
	void ImgC(const TCHAR* N, float Cx, float Cy, const FLinearColor& Col = FLinearColor::White, float Scale = 1);
	void Nine(const TCHAR* const* N, float X, float Y, float W, float H, float K, const FLinearColor& Col = FLinearColor::White);
	void Water(float X, float Y, float W, float H, const FLinearColor& TopCol, const FLinearColor& Bottom, const FLinearColor& Shine, float Zoom);
	  void Band(); void Head(const TCHAR* Word);
	float Width(const FString& T, float Em) const;

	void Text(const FString& T, float X, float Cy, float Em, const FLinearColor& Col, int32 Align = 0);
	void Wrapped(const FString& T, float X, float Cy, float W, float Em, float Line, const FLinearColor& Col);

	void Underline(float X, float Y, float W, const FLinearColor& Col);
	void Heading(const TCHAR* T, float X, float Cy, float LineY, float W);
	void Row(const TCHAR* Icon, const TCHAR* Label, const FString& Value, float X, float Right, float Cy, float In = 0);
	void Banner(const FString& T, float Cx, float Cy, float Fill);
	void Burden(const TCHAR* Icon, const TCHAR* Label, float Now, float Max, float Right);
	void SlotBox(const FSlot& S, bool bSel);
	void ItemRow(int32 K, int32 Id, float Y, bool bSel);

	static FString NameFor(int32 K, int32 Id); UTexture2D* PicFor(int32 K, int32 Id) const; void Dots(int32 N, int32 At, float Cx, float Cy); void Marks(int32 K, int32 Id, float X, float Y, float W, float H);
	  void RowStats(int32 K, int32 Id, float Y); void ListFrame(float Y0);
	  static int32 InfoAt(int32 No, int32 K, int32 Id); static int32 InfoNext(int32 No, int32 K, int32 Id); void InfoPage(int32 K, int32 Id, int32 No, float Y0);
	  void RightCard(FDsFilm& Film, int32 K, int32 Id, const FString& Name, int32 No, int32 Soul = 0, int32 SoulNum = 0, bool bPays = true, int32 Pages = 4); void SpellSide(FDsFilm& Film, int32 Id, int32 Soul, int32 SoulNum, bool bPays); void StatPage(int32 No);
	  static FDsFilm& Reel(); static void ReelIdle();

	void Key(const TCHAR* N, float Cx, float Cy, float Size);

	void Key(const TCHAR* N, DsPad::EBtn Pad, float Cx, float Cy, float Size);

	float KeyW(const FString& N) const;
	DsPad::EUse KeyUse = DsPad::EUse::Menu;
	void PadArt(DsPad::EBtn B, DsPad::EDev D, float Cx, float Cy, float Size);
	void KeyCap(const FString& Label, float Cx, float Cy, float Size);
	float CapW(const FString& Label) const; float KeyArtW(const FString& Keys) const; void KeyArt(const FString& Keys, float Cx, float Cy, float Size);
	void Disc(float Cx, float Cy, float R, const FLinearColor& Col);
	void Round(float X, float Y, float W, float H, float R, const FLinearColor& Col);
	void Legend(std::initializer_list<TPair<const TCHAR*, const TCHAR*>> L);

	void DrawTabs(); void DrawEquipment(); void DrawInventory(); void DrawStatus(); void DrawTendency(); void DrawSettings();
	void Attributes(float X, float Right, float Y);
	void Slots(TArray<FSlot>& O) const;
	void Equip(int32 S, int32 Id); void BuildList(); void Candidates(TArray<TPair<int32, int32>>& O, int32 S) const;
	void Go(EDsTab T);

	void Keys(float Dt);
	void Shots(float Dt); float ShotAt = 0; int32 ShotNo = -1;
};
