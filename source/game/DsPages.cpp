#include "DsPages.h"
#include "DsMagic.h"
#include "DsPlayer.h"
#include "DsSound.h"
#include "DsWhere.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "CanvasItem.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

const FLinearColor FDsPage::White = FDsPage::Rgb(238, 238, 236), FDsPage::Gold = FDsPage::Rgb(200, 184, 122), FDsPage::Sub = FDsPage::Rgb(160, 142, 84), FDsPage::Desc = FDsPage::Rgb(196, 182, 112), FDsPage::Line = FDsPage::Rgb(255, 255, 255, 0.26f), FDsPage::Teal = FDsPage::Rgb(62, 140, 126);
const FLinearColor FDsPage::Red = FDsPage::Rgb(196, 62, 48), FDsPage::Better = FDsPage::Rgb(112, 206, 176), FDsPage::Worse = FDsPage::Rgb(214, 92, 70);

const FDsPageData& FDsPageData::Get()
{
	static FDsPageData D; static bool bRead = false; if (bRead) return D; bRead = true; FString T; TSharedPtr<FJsonObject> O;
	if (!FFileHelper::LoadFileToString(T, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/pages.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(T), O) || !O) { UE_LOG(LogTemp, Error, TEXT("Ds: pages.json is missing, run tools/pages_export.py")); return D; }
	using FList = TArray<TSharedPtr<FJsonValue>>; auto I = [](const FList& L, int32 K) { return (int32)L[K]->AsNumber(); };
	auto Each = [&O](const TCHAR* K, TFunctionRef<void(int32, const FList&)> F) { for (const auto& V : O->GetObjectField(FStringView(K))->Values) F(FCString::Atoi(*FString(*V.Key)), V.Value->AsArray()); };
	auto Pairs = [&I](const FList& L) { TArray<TPair<int32, int32>> R; for (int32 K = 0; K + 1 < L.Num(); K += 2) R.Add({ I(L, K), I(L, K + 1) }); return R; };
	Each(TEXT("w"), [&](int32 Id, const FList& L) { FWep& W = D.Wep.Add(Id); W.From = I(L, 0); W.Price = I(L, 1); W.Fix = I(L, 2); W.Dur = I(L, 3); W.Kind = I(L, 4); W.Mat = Pairs(L[5]->AsArray()); if (W.From) D.Made.FindOrAdd(W.From).Add(Id); });
	Each(TEXT("a"), [&](int32 Id, const FList& L) { D.Arm.Add(Id, { I(L, 0), I(L, 1) }); }); Each(TEXT("g"), [&](int32 Id, const FList& L) { D.Good.Add(Id, { I(L, 0), I(L, 1) }); }); Each(TEXT("m"), [&](int32 Id, const FList& L) { D.Sale.Add(Id, Pairs(L)); });
	Each(TEXT("s"), [&](int32 Id, const FList& L) { D.Spell.Add(Id, { L[0]->AsString(), L[1]->AsString(), L[2]->AsString(), I(L, 3) }); });
	for (const TSharedPtr<FJsonValue>& V : O->GetArrayField(TEXT("t"))) { const FList& L = V->AsArray(); D.Places.Add({ I(L, 0), L[1]->AsString(), L[2]->AsString(), L[3]->AsString() }); }
	const TArray<TSharedPtr<FJsonValue>>* N = nullptr; if (O->TryGetArrayField(TEXT("n"), N) && N->Num() == 3) { D.Nexus.Name = (*N)[0]->AsString(); D.Nexus.Text = (*N)[1]->AsString(); D.Nexus.Film = (*N)[2]->AsString(); } else UE_LOG(LogTemp, Error, TEXT("Ds: pages.json knows no Nexus, run tools/pages_info.py"));
	const TArray<TSharedPtr<FJsonValue>>* W = nullptr; if (O->TryGetArrayField(TEXT("k"), W) && O->HasTypedField<EJson::Object>(TEXT("i"))) Each(TEXT("i"), [&](int32 Id, const FList& L) { FDsPageData::FInfo& X = D.Say.Add(Id); X.Types = I(L, 0); X.Crit = I(L, 1); X.Poison = I(L, 2); X.Plague = I(L, 3); X.Bleed = I(L, 4); X.Far = I(L, 5); X.Curve = I(L, 6); if (W->IsValidIndex(I(L, 7))) X.Kind = (*W)[I(L, 7)]->AsString(); });
	for (auto& V : D.Made) V.Value.Sort(); return D;
}

  static FDsPage* GPage = nullptr; static bool bGChosen = false;

FString DsPage::Case() { return IsOpen() ? GPage->Case() : FString(); }
bool DsPage::IsOpen() { if (GPage && !GPage->PC.IsValid()) { delete GPage; GPage = nullptr; } return GPage != nullptr; }
void DsPage::Close()
{
	if (!GPage) return; if (APlayerController* C = GPage->PC.Get()) { C->bShowMouseCursor = false; C->SetInputMode(FInputModeGameOnly()); } bGChosen = GPage->bPicked; delete GPage; GPage = nullptr;
}
static bool PutPage(APlayerController* PC, FDsPage* N, int32 Nr, int32 First, int32 Last, int32 Mode)
{
	DsPage::Close(); bGChosen = false; if (!N) return false; GPage = N; N->PC = PC; N->Nr = Nr; N->First = First; N->Last = Last; N->Mode = Mode; N->P = Cast<ADsPlayer>(PC->GetPawn());
	PC->bShowMouseCursor = true; FInputModeGameAndUI In; In.SetHideCursorDuringCapture(false); PC->SetInputMode(In); if (N->Opens) DsSound::Ui(PC, N->Opens); return true;
}
bool DsPage::Put(APlayerController* PC, FDsPage* N) { if (!PC) { delete N; return false; } return PutPage(PC, N, 0, 0, 0, 0); }
bool DsPage::Open(APlayerController* PC, int32 MenuNr, int32 First, int32 Last, int32 Mode)
{
	if (!PC) return false; FDsPage* N = nullptr;
	switch (MenuNr) { case 23: N = FDsPage::MakeLevel(); break; case 12: case 13: N = FDsPage::MakeSmith(); break; case 11: N = FDsPage::MakeBuy(); break; case 26: case 49: N = FDsPage::MakeBox(); break; case 24: case 25: case 45: case 46: N = FDsPage::MakeMagic(); break; default: return false; }
	return PutPage(PC, N, MenuNr, First, Last, Mode);
}

static FAutoConsoleCommandWithWorldAndArgs GDsPageCmd(TEXT("ds.page"), TEXT("ds.page <menu number> [first sale row] [last sale row] [mode]: opens a page of the original"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { auto N = [&A](int32 I) { return A.IsValidIndex(I) ? FCString::Atoi(*A[I]) : 0; }; if (W) DsPage::Open(W->GetFirstPlayerController(), N(0), N(1), N(2), N(3)); }));

static FAutoConsoleCommandWithWorldAndArgs GDsTravelCmd(TEXT("ds.travel"), TEXT("ds.travel <world 0-4> [first archstone can be left for] [inside a level]: opens the travel page"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { auto N = [&A](int32 I) { return A.IsValidIndex(I) ? FCString::Atoi(*A[I]) : 0; }; if (W) DsPage::OpenTravel(W->GetFirstPlayerController(), N(0), N(1) != 0, N(2) != 0); }));
bool DsPage::OpenTravel(APlayerController* PC, int32 World, bool bFirst, bool bInLevel) { return PC && PutPage(PC, FDsPage::MakeTravel(), 0, World, 0, bInLevel ? 2 : bFirst); }
extern int32 GDsPlace; int32 DsPage::Place() { return GDsPlace; }
bool DsPage::Chosen() { const bool b = bGChosen; bGChosen = false; return b; }
void DsPage::Draw(UCanvas* C, APlayerController* PC, float Dt) { if (IsOpen() && C && GPage->PC == PC) { GPage->Frame(C, Dt); if (GPage->bDone) { if (!GPage->bPicked && GPage->Shuts) DsSound::Ui(PC, GPage->Shuts); const TFunction<void()> Next = MoveTemp(GPage->After); Close(); if (Next) Next(); } } }
int32 DsPage::State()
{
	const FDsSave& V = Ds::Save; uint32 H = GetTypeHash(V.Souls); auto Mix = [&H](int32 X) { H = HashCombine(H, GetTypeHash(X)); };
	for (int32 X : V.Stat) Mix(X); for (const TArray<int32>* L : { &V.Weps, &V.Arms, &V.Rings, &V.Known, &V.Mem, &V.BoxWeps, &V.BoxArms, &V.BoxRings }) { Mix(L->Num()); for (int32 X : *L) Mix(X); } for (const auto& X : V.Goods) Mix(X.Key * 1000 + X.Value); return (int32)H;
}

int32 DsPage::Room(bool bMiracle)
{
	static const int32 Int[6] = { 10, 14, 18, 24, 30, 40 }, Fai[4] = { 10, 16, 24, 36 }; int32 N = 0; if (bMiracle) { for (int32 X : Fai) N += Ds::Save.Stat[DsFai] >= X; } else for (int32 X : Int) N += Ds::Save.Stat[DsWil] >= X; return N;
}
int32 DsPage::Used(bool bMiracle) { int32 N = 0; for (int32 Id : Ds::Save.Mem) if (const DsMagic::FSpell* S = DsMagic::Find(Id)) if (S->bMiracle == bMiracle) N += S->Slots; return N; }

FDsPage::~FDsPage() { NoFilm(); }
void FDsPage::Frame(UCanvas* C, float Dt)
{
	M = UDsMenu::Art.Get(); APlayerController* Con = PC.Get(); if (!P && Con) P = Cast<ADsPlayer>(Con->GetPawn()); if (!M || !P || !M->Begin(C, Con)) return; if (Age <= 0) Begin();

	float Px = 0, Py = 0; M->bMoved = false; if (Con->GetMousePosition(Px, Py)) { Px = (Px - M->Ox) / M->U; Py = (Py - M->Oy) / M->U; M->bMoved = FMath::Abs(Px - M->Mx) + FMath::Abs(Py - M->My) > 1; M->Mx = Px; M->My = Py; } M->bClick = Age > 0.2f && Con->WasInputKeyJustPressed(EKeys::LeftMouseButton); M->Time += Dt;
	Age += Dt; const float WasA = M->A; M->A = FMath::Min(1.f, Age * 6); FCanvasTileItem Dark(FVector2D(0, 0), FVector2D(C->ClipX, C->ClipY), FLinearColor(0.0015f, 0.002f, 0.002f, 0.96f * M->A)); Dark.BlendMode = SE_BLEND_Translucent; if (!bClear) C->DrawItem(Dark); Show(Dt); M->A = WasA; M->bClick = M->bMoved = false;
}
void FDsPage::Sound(const TCHAR* Cue) const { DsSound::Ui(PC.Get(), Cue); }
void FDsPage::Add(const TCHAR* N, float X, float Y, float W, float H, const FLinearColor& Col) const { M->Tile(M->Files->UiTex(FString(TEXT("menu/Tex_")) + N), X, Y, W, H, Col, SE_BLEND_Additive); }
bool FDsPage::Yes() const { return Age > 0.2f && M->Hit({ EKeys::E, EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom }); }
bool FDsPage::No() const { return Age > 0.2f && M->Hit({ EKeys::Escape, EKeys::SpaceBar, EKeys::BackSpace, EKeys::Gamepad_FaceButton_Right }); }
int32 FDsPage::Down() const { return (int32)M->Hit({ EKeys::S, EKeys::Down, EKeys::Gamepad_DPad_Down, EKeys::MouseScrollDown }) - (int32)M->Hit({ EKeys::W, EKeys::Up, EKeys::Gamepad_DPad_Up, EKeys::MouseScrollUp }); }
int32 FDsPage::Right() const { return (int32)M->Hit({ EKeys::D, EKeys::Right, EKeys::Gamepad_DPad_Right }) - (int32)M->Hit({ EKeys::A, EKeys::Left, EKeys::Gamepad_DPad_Left }); }
void FDsPage::Header(const TCHAR* Word, const TCHAR* Icon, float Size, float X, float Y)
{
	M->Band();
	M->Img(TEXT("Header_AnchorDesign"), 50, -80, 394, 394, Lin(0, 0, 0, 0.3f)); Add(TEXT("Header_Icon_Glow"), 146, 12, 200, 200, Rgb(79, 79, 79));   M->Img(Icon, X, Y, Size * (Nr ? 1 : 0.533f), Size, Rgb(181, 181, 181)); Add(TEXT("Header_Icon_Glow"), 146, 12, 200, 200, Rgb(56, 56, 56));
	M->Img(TEXT("Header_LineDivider"), 0, 210, 2460, 8, Lin(0.75f, 0.7f, 0.55f, 0.9f)); M->Head(Word);
}

static FString Lines(const FString& T) { const UDsMenu* A = UDsMenu::Art.Get(); if (!DsWords::Foreign() || !A) return DsWords::Of(T); TArray<FString> L; A->Fold(T, 53, 1150, L); for (FString& X : L) X = FString::Chr(DsWords::Join) + X; return FString::Join(L, TEXT("\n")); }
void FDsPage::Ask(const FString& T, int32 Max, int32 Each, bool bMany) { Asked = FAsk(); Asked.bOpen = true; Asked.Since = Age; Asked.Title = Lines(T); Asked.Max = FMath::Max(1, Max); Asked.Each = Each; Asked.bMany = bMany; Sound(TEXT("sys_small_window_open")); }
void FDsPage::Note(const FString& T) { Asked = FAsk(); Asked.bOpen = Asked.bNote = true; Asked.Since = Age; Asked.Title = Lines(T); Sound(TEXT("sys_failed")); }
int32 FDsPage::Answer()
{
	if (!bClear) M->Rect(0, 0, 3840, 2160, Lin(0, 0, 0, 0.75f)); TArray<FString> L; Asked.Title.ParseIntoArrayLines(L, false); const int32 N = Asked.bNote ? 1 : 2; const float H = 250.f + 70 * L.Num() + (Asked.bMany ? 150 : 0) + 96 * N, Y = 1080 - H / 2, X = 1280; int32 Out = 0; const bool bNew = Age <= Asked.Since;
	M->Popup(X, Y, 1280, H); for (int32 I = 0; I < L.Num(); ++I) M->Text(L[I], 1920, Y + 110 + 70 * I, 53, White, 1); float At = Y + 150 + 70 * L.Num(); M->Underline(1500, At - 60, 840, Line);
	if (Asked.bMany)
	{
		int32 D = bNew ? 0 : Right(); if (M->bClick && M->Over(1640, At, 90, 110)) D = -1; if (M->bClick && M->Over(2110, At, 90, 110)) D = 1; const int32 Was = Asked.Num; if (D) Asked.Num = Asked.Num + D < 1 ? Asked.Max : Asked.Num + D > Asked.Max ? 1 : Asked.Num + D; if (Was != Asked.Num) Sound(TEXT("sys_parameter"));
		M->Img(TEXT("LevelUp_AttributeArrow_L"), 1660, At + 28, 52, 52); M->Img(TEXT("LevelUp_AttributeArrow_R"), 2128, At + 28, 52, 52); M->Text(FString::Printf(TEXT("%d / %d"), Asked.Num, Asked.Max), 1920, At + 54, 53, White, 1); if (Asked.Each) { M->ImgC(TEXT("StatIcon_Souls"), 1830, At + 120, White, 0.8f); M->Text(Num(Asked.Each * Asked.Num), 1870, At + 122, 46, Gold); } At += 150;
	}
	At += 20; const int32 Was = Asked.Sel; if (!Asked.bNote && !bNew) Asked.Sel = FMath::Clamp(Asked.Sel + Down(), 0, 1); bool bGo = Yes();
	for (int32 I = 0; I < N; ++I)
	{
		const float Cy = At + 48 + 96 * I; if (M->Over(1480, Cy - 46, 880, 92)) { if (M->bMoved) Asked.Sel = I; if (M->bClick) { Asked.Sel = I; bGo = true; } }
		if (Asked.Sel == I) Add(TEXT("Centered_Short_Highlight"), 1480, Cy - 80, 880, 160, Lin(0.352f, 0.352f, 0.352f)); M->Text(Asked.Word[I], 1920, Cy, 53, Asked.Sel == I ? White : Rgb(150, 150, 148), 1);
	}
	if (Was != Asked.Sel) Sound(TEXT("sys_cursor")); if (bNew) return 0; if (No()) Out = 2; else if (bGo) Out = Asked.Sel || Asked.bNote ? 2 : 1; if (Out) { Asked.bOpen = false; M->bClick = false; if (Out == 2) Sound(TEXT("sys_cancel")); } return Out;
}

bool FDsPage::Pick(bool bKeys)
{
	const int32 Vis = 5, N = Rows.Num(), Was = Sel; bool bGo = false; if (!bKeys) return false; Sel = FMath::Clamp(Sel + Down(), 0, FMath::Max(0, N - 1)); Top = FMath::Clamp(Top, FMath::Max(0, Sel - Vis + 1), Sel); bGo = Yes(); const int32 T0 = Top;
	for (int32 I = T0; I < FMath::Min(N, T0 + Vis); ++I) if (M->Over(222, 601 + 228.f * (I - T0), Sheet ? 196 : 2176, 228)) { if (M->bMoved || M->bClick) Sel = I; bGo |= M->bClick; }
	if (Was != Sel) Sound(TEXT("sys_cursor")); if (!N) return false;
	if (M->Hit({ EKeys::R, EKeys::Gamepad_FaceButton_Left }) || (M->bClick && M->Over(1359, 1903, 100, 100))) { Sheet = UDsMenu::InfoNext(Sheet, Rows[Sel].Cat, Rows[Sel].Id); Sound(TEXT("sys_info")); }
	if (M->Hit({ EKeys::F, EKeys::Gamepad_FaceButton_Top }) || (M->bClick && M->Over(3050, 1820, 110, 180))) { Flip(); Sound(TEXT("sys_info")); } return bGo;
}

void FDsPage::Rack(const FString& Empty)
{
	M->Rect(222, 598, 2177, 1373, Lin(0, 0, 0, 0.6f)); M->ListFrame(590); const int32 Vis = 5, N = Rows.Num(); if (!N) M->Text(Empty, 1310, 717, 49, Rgb(120, 120, 118), 1);
	for (int32 I = Top; I < FMath::Min(N, Top + Vis); ++I)
	{
		const FRow& W = Rows[I]; const float Ry = 601 + 228.f * (I - Top); const bool bSel = I == Sel; const float WasA = M->A;
		if (bSel) { M->Img(TEXT("InvSelected_Glow"), 220, Ry + 5, 2180, 222, Teal); M->Img(TEXT("InvSelected_Outline"), 209, Ry - 4, 2202, 240, Teal); } else M->Rect(222, Ry + 229, 2176, 3, Rgb(255, 255, 255, 0.07f));
		if (W.bOff) M->A *= 0.45f; M->Img(TEXT("SlotBG_Med"), 227, Ry + 14, 180, 204); if (UTexture2D* T = Picture(W.Cat, W.Id)) { const float K = FMath::Min(172.f / T->GetSizeX(), 196.f / T->GetSizeY()), Tw = T->GetSizeX() * K, Th = T->GetSizeY() * K; M->Tile(T, 317 - Tw / 2, Ry + 116 - Th / 2, Tw, Th, FLinearColor::White); }
		if (!W.bBack) M->Marks(W.Cat, W.Id, 227, Ry + 14, 180, 204); if (W.Num > 0) M->Text(FString::FromInt(W.Num), 389, Ry + 188, 49.5f, White, 2); if (W.bBack && W.Cat == DsWeapon) M->Img(TEXT("Downgrade_Icon"), 236, Ry + 22, 40, 48); else if (Worn(W.Cat, W.Id)) M->Img(TEXT("InvEquipped_Icon"), 232, Ry + 18, 58, 58);
		M->Text(NameOf(W.Cat, W.Id), 453, Ry + 61, 53, White); M->Underline(443, Ry + 104, 1440, Line); Extra(W, Ry); M->A = WasA;
	}
	if (Rows.IsValidIndex(Sel)) M->InfoPage(Rows[Sel].Cat, Rows[Sel].Id, Sheet, 590); if (N) M->Key(TEXT("R"), 1409, 1952, 108);
	if (N > Vis) { const float H = 1110, Q = H * Vis / N; M->Rect(2420, 618, 8, H, Rgb(60, 60, 58)); M->Rect(2418, 618 + (H - Q) * Top / (N - Vis), 12, Q, Gold); }
}
void FDsPage::Shelf(const FRow& R, bool bPays, int32 Pages) { M->RightCard(Reel, R.Cat, R.Id, NameOf(R.Cat, R.Id), Pages == 4 ? Leaf : 0, R.Soul, R.SoulNum, bPays, Pages); }
void FDsPage::Extra(const FRow& R, float Y)
{
	M->RowStats(R.Cat, R.Id, Y); if (R.Cat != DsNone) { M->ImgC(TEXT("StatIcon_Weight"), 2136, Y + 160); M->Text(FString::Printf(TEXT("%.1f"), Weight(R.Cat, R.Id)), 2351, Y + 163, 44, White, 2); } if (R.Price >= 0) Price(R.Price, Y, Ds::Save.Souls >= R.Price);
}

void FDsPage::Price(int32 V, float Y, bool bCan)
{
	const FLinearColor K = Lin(0.057f, 0.039f, 0.004f); M->Img(TEXT("PriceBacker_Side_L"), 2072, Y + 24, 44, 78, K); M->Img(TEXT("PriceBacker_Fill"), 2116, Y + 24, 281, 78, K); M->ImgC(TEXT("PriceBacker_SoulIcon"), 2143, Y + 62); M->Text(Num(V), 2351, Y + 64, 44, bCan ? White : Red, 2);
}
static const TCHAR* const KindWord[16] = { DSW(132E20BC), DSW(6591FB36), DSW(EB690EEC), DSW(F80BBC0D), DSW(6F409596), DSW(5574A3BD), DSW(28AF412B), DSW(AD36AD56), DSW(FA6DD6CA), DSW(E1E178DD), DSW(133E226E), DSW(4362BE05), DSW(170369D3), DSW(980E7A0F), DSW(36ACACBB), DSW(F35C9B50) };
static const TCHAR* const KindPic[16] = { TEXT("Items"), TEXT("Upgrades"), TEXT("KeyItems"), TEXT("Weapons"), TEXT("Shields"), TEXT("Casters"), TEXT("Ranged"), TEXT("Ammo"), TEXT("Armor"), TEXT("Chest"), TEXT("Hands"), TEXT("Legs"), TEXT("Rings"), TEXT("Armor"), TEXT("Magic"), TEXT("Magic") };
int32 FDsPage::Kinds(const TArray<int32>& Show, int32 Now, float X, float NameY, bool bKeys, bool bShoulder)
{
	const int32 N = Show.Num(); if (!N) return Now; int32 I = FMath::Max(0, Show.Find(Now)); const int32 Was = I; const float Y = NameY + 126, End = X + 92 + 156.2f * N + 12;
	if (bKeys)
	{
		const bool bL = bShoulder ? M->Hit({ EKeys::Q, EKeys::PageUp, EKeys::Gamepad_LeftShoulder }) : Right() < 0, bR = bShoulder ? M->Hit({ EKeys::R, EKeys::PageDown, EKeys::Gamepad_RightShoulder }) : Right() > 0; if (bL || (M->bClick && M->Over(X, Y - 36, 72, 72))) I = (I + N - 1) % N; if (bR || (M->bClick && M->Over(End, Y - 36, 72, 72))) I = (I + 1) % N;
		for (int32 K = 0; K < N; ++K) if (M->bClick && M->Over(X + 96 + 156.2f * K, Y - 71, 142, 142)) I = K; if (I != Was) Sound(TEXT("sys_tab"));
	}
	const FString Name = KindWord[Show[I]]; M->Text(Name, X + 110, NameY, 53, White); M->Underline(X + 75, NameY + 33, M->Width(Name, 53) + 70, White);
	for (int32 K = 0; K < N; ++K) { const float Cx = X + 166 + 156.2f * K; M->ImgC(*(FString(TEXT("InvTab_")) + KindPic[Show[K]] + (K == I ? TEXT("_Selected") : TEXT("_Unselected"))), Cx, Y); if (K == I) M->Water(Cx - 69, Y - 69, 138, 138, Rgb(255, 205, 40, 0.1f), Rgb(90, 50, 5, 0.25f), Rgb(255, 205, 60, 0.07f), 1400); }
	M->Key(bShoulder ? TEXT("Q") : TEXT("left"), bShoulder ? DsPad::EBtn::L1 : DsPad::EBtn::Left, X + 36, Y + 2, 68); M->Key(bShoulder ? TEXT("R") : TEXT("right"), bShoulder ? DsPad::EBtn::R1 : DsPad::EBtn::Right, End + 36, Y + 2, 68); return Show[I];
}
int32 FDsPage::KindOf(int32 Cat, int32 Id)
{
	if (Cat == DsRing) return 12; if (Cat == DsArmour) { const FDsArm* A = Ds::Arm.Find(Id); return 8 + (A ? FMath::Clamp(A->Slot, 0, 3) : 0); } if (Cat == DsGoods) { const FDsGood* G = Ds::Good.Find(Id); return G && G->Type == 2 ? 1 : G && G->Type == 1 ? 2 : 0; }
	const FDsWep* W = Ds::Wep.Find(Id); if (!W) return 3; if (W->Cat == 13 || W->Cat == 14) return 7; if (W->bMagic || W->bMiracle) return 5; return W->Cat == 10 ? 4 : W->Cat == 11 || W->Cat == 12 ? 6 : 3;
}

void FDsPage::Info(const TCHAR* T)
{
	const FLinearColor K = Lin(0.149f, 0.149f, 0.149f, 0.169f); M->Img(TEXT("Upgrade_infobox_Left"), 394, 364, 126, 180, K); M->Img(TEXT("Upgrade_infobox_Fill"), 520, 364, 1588, 180, K); M->Img(TEXT("Upgrade_infobox_Right"), 2108, 364, 126, 180, K);
	TArray<FString> L; DsWords::Of(T).ParseIntoArrayLines(L); for (int32 I = 0; I < L.Num(); ++I) M->Text(L[I], 1314, 454 + 60 * (I - (L.Num() - 1) / 2.f), 46, White, 1);
}
void FDsPage::Souls(float Cy) { M->ImgC(TEXT("StatIcon_Souls"), 2633, Cy - 4); M->Text(DSW(CCD7CB88), 2686, Cy, 44, White); M->Text(Num(Ds::Save.Souls), 3600, Cy, 44, White, 2); M->Underline(2590, Cy + 34, 1024, Line); }
void FDsPage::Transparent(float X, float Y, float W, float B)
{
	M->Img(TEXT("Frame_Clean_Transparent_UL"), X, Y, 346, 346); M->Img(TEXT("Frame_Clean_Transparent_UR"), X + W - 346, Y, 346, 346); M->Img(TEXT("Frame_Clean_Transparent_LL"), X, B - 346, 346, 346); M->Img(TEXT("Frame_Clean_Transparent_Bottom"), X + 346, B - 346, W - 692, 346); M->Img(TEXT("Frame_Clean_Transparent_LR"), X + W - 346, B - 346, 346, 346);
}

void FDsPage::Card(int32 Cat, int32 Id, const FString& Name, float Bottom, const TCHAR* Key)
{
	Transparent(2500, 536, 1200, Bottom); M->Banner(Name, 3100, 476, 300); if (!Id) return;
	if (bInfo) { const FString Lo = Ds::Lore(Cat, Id), T = Lo.IsEmpty() ? Words(Cat, Id) : Cat == DsWeapon || Cat == DsArmour ? Words(Cat, Id) + TEXT("\n\n") + Lo : Lo; TGuardValue<DsPad::EUse> Gd(M->KeyUse, DsPad::EUse::Game);   M->WrappedKeyed(T.IsEmpty() ? FString(TEXT("No description.")) : T, 2600, 680, 1010, 46, 62, White); const int32* H = Cat == DsGoods ? Ds::Save.Goods.Find(Id) : nullptr; const int32* S = Cat == DsGoods ? Ds::Save.BoxGoods.Find(Id) : nullptr; const TPair<int32, int32>* L = Cat == DsGoods ? FDsPageData::Get().Good.Find(Id) : nullptr; if (L) { M->Text(DSW(0EC928FB), 2600, Bottom - 270, 44, White); M->Text(FString::Printf(TEXT("%d / %d"), H ? *H : 0, L->Key), 3600, Bottom - 270, 44, White, 2); M->Underline(2590, Bottom - 236, 1024, Line); M->Text(DSW(637B53F3), 2600, Bottom - 188, 44, White); M->Text(FString::Printf(TEXT("%d / %d"), S ? *S : 0, L->Value), 3600, Bottom - 188, 44, White, 2); M->Underline(2590, Bottom - 154, 1024, Line); } }
	else if (UTexture2D* T = Picture(Cat, Id)) { const float Z = FMath::Min(860.f / T->GetSizeX(), 1000.f / T->GetSizeY()); M->Tile(T, 3100 - T->GetSizeX() * Z / 2, 1170 - T->GetSizeY() * Z / 2, T->GetSizeX() * Z, T->GetSizeY() * Z, FLinearColor::White); }
	M->Key(Key, 3100, Bottom - 8, 108); for (int32 I = 0; I < 2; ++I) M->ImgC(I == (int32)bInfo ? TEXT("StatPageIndicator_Selected") : TEXT("StatPageIndicator"), 3085 + 30 * I, Bottom - 86, I == (int32)bInfo ? FLinearColor::White : Rgb(120, 120, 122));
}

UTexture2D* FDsPage::Picture(int32 Cat, int32 Id) const
{
	return M->PicFor(Cat, Id);
}
FString FDsPage::NameOf(int32 Cat, int32 Id) { return UDsMenu::NameFor(Cat, Id); }
FString FDsPage::Words(int32 Cat, int32 Id)
{
	if (Cat == DsNone) { const FDsPageData::FSpell* S = FDsPageData::Get().Spell.Find(Id); return S ? S->Long : FString(); } if (Cat == DsGoods) { const FDsGood* G = Ds::Good.Find(Id); return G ? G->Info : FString(); } if (Cat == DsRing) { const FDsRing* R = Ds::Ring.Find(Id); return R ? R->Info : FString(); }
	if (Cat == DsArmour) { const FDsArm* A = Ds::Arm.Find(Id); return A ? FString::Printf(DSW(90D0ADDC) TEXT(" %.0f   ") DSW(0BFB88C8) TEXT(" %.0f   ") DSW(4DBC6CFD) TEXT(" %.0f"), A->Phys, A->Mag, A->Fire) : FString(); } const FDsWep* W = Ds::Wep.Find(Id); if (!W) return FString(); const FVector A = Ds::Rating(*W); return FString::Printf(DSW(90D0ADDC) TEXT(" %.0f   ") DSW(0BFB88C8) TEXT(" %.0f   ") DSW(4DBC6CFD) TEXT(" %.0f"), A.X, A.Y, A.Z);
}
float FDsPage::Weight(int32 Cat, int32 Id) { if (Cat == DsWeapon) { const FDsWep* W = Ds::Wep.Find(Id); return W ? W->Wt : 0; } if (Cat == DsArmour) { const FDsArm* A = Ds::Arm.Find(Id); return A ? A->Wt : 0; } const FDsGood* G = Cat == DsGoods ? Ds::Good.Find(Id) : nullptr; return G ? G->Wt : 0; }
float FDsPage::Carried() { float S = 0; for (int32 I : Ds::Save.Weps) S += Weight(DsWeapon, I); for (int32 I : Ds::Save.Arms) S += Weight(DsArmour, I); for (const auto& G : Ds::Save.Goods) S += Weight(DsGoods, G.Key) * G.Value; return S; }
bool FDsPage::Worn(int32 Cat, int32 Id)
{
	const FDsSave& V = Ds::Save; if (Cat == DsWeapon) return V.R[0] == Id || V.R[1] == Id || V.L[0] == Id || V.L[1] == Id; if (Cat == DsRing) return V.Ring[0] == Id || V.Ring[1] == Id; if (Cat == DsGoods) return V.Belt.Contains(Id); if (Cat == DsNone) return V.Mem.Contains(Id); for (int32 X : V.Arm) if (X == Id) return true; return false;
}
void FDsPage::Changed() const { if (P) P->Dress(); Ds::Store(); }
