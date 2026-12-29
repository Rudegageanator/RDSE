#include "DsPages.h"
#include "DsData.h"
#include "DsPlayer.h"
#include "DsSound.h"
#include "DsTravel.h"

  int32 GDsPlace = -1;

class FDsPageTravel : public FDsPage
{
	int32 World = 0, At = 0; TArray<int32> L; static constexpr int32 Worlds = 5;

	int32 Air = 0; FString AirOf; float AirIn = 0; int32 Cur = -1;
	void Breeze(const FString& N, float Dt)
	{
		if (N != AirOf) { DsSound::Stop(PC.Get(), Air, 0.6f); Air = 0; AirOf = N; AirIn = 0.25f; } if (AirIn > 0 && (AirIn -= Dt) <= 0 && !AirOf.IsEmpty()) { Air = DsSound::Ui(PC.Get(), AirOf); UE_LOG(LogTemp, Display, TEXT("Ds: travel page: %s sounds as %d"), *AirOf, Air); }
	}
	virtual ~FDsPageTravel() { if (Air && PC.IsValid()) DsSound::Stop(PC.Get(), Air, 0.6f); }
	  static FString AirName(int32 Place) { static const TCHAR* const A[21] = { TEXT("arc_bol_1"), TEXT("arc_bol_2"), TEXT("arc_bol_3"), TEXT("arc_bol_4"), TEXT("arc_bol_5"), TEXT("arc_sto_1"), TEXT("arc_sto_2"), TEXT("arc_sto_3"), TEXT("arc_sto_4"), TEXT("arc_lat_1"), TEXT("arc_lat_2"), TEXT("arc_lat_3"), TEXT("arc_lat_4"), TEXT("arc_shr_1"), TEXT("arc_shr_2"), TEXT("arc_shr_3"), TEXT("arc_shr_4"), TEXT("arc_val_1"), TEXT("arc_val_2"), TEXT("arc_val_3"), TEXT("arc_val_4") }; return Place >= 0 && Place < 21 ? A[Place] : TEXT(""); }

	int32 Beside() const { int32 B = -1; double D = 1500; FVector S; float Y; if (Mode == 2 && P) for (int32 I : L) if (ADsMode::Spot(P->GetWorld(), *FString::Printf(TEXT("place_%d"), I), S, Y)) if (const double G = FVector::Dist(S, P->GetActorLocation()); G < D) { D = G; B = I; } return B; }
	void Fill() { L.Reset(); const TArray<FDsPageData::FPlace>& A = FDsPageData::Get().Places; for (int32 I = 0; I < A.Num(); ++I) if (A[I].World == World) L.Add(I); if (Mode == 2) L.RemoveAll([](int32 I) { return I != 0 && !Reached(I) && FDsPageData::Get().Places.IndexOfByPredicate([&](const FDsPageData::FPlace& B) { return B.World == FDsPageData::Get().Places[I].World; }) != I; }); At = 0; }
	virtual FString Case() const override { return FDsPage::Case() + FString::Printf(TEXT("world=%d at=%d places=%d nexus=%d "), World, At, L.Num(), (int32)(Here() && At == L.Num())); }
	virtual void Begin() override { GDsPlace = -1; World = FMath::Clamp(First, 0, Worlds - 1); Fill(); Cur = Beside(); }

	static bool Reached(int32 Place)
	{
		static const TMap<int32, int32> Need = { { 1, 4096 }, { 2, 4224 }, { 3, 4360 }, { 4, 4480 }, { 6, 6174 }, { 7, 6272 }, { 8, 6400 }, { 10, 5123 }, { 11, 5251 }, { 12, 5380 },
			{ 14, 4756 }, { 15, 4895 }, { 16, 4992 }, { 18, 5650 }, { 19, 5770 }, { 20, 5888 } };
		if (const int32* F = Need.Find(Place)) { static const bool bAll = FParse::Param(FCommandLine::Get(), TEXT("AllWorlds"));   return bAll || Ds::Save.Flags.Contains(*F); } return false;
	}
	bool Open(int32 I) const { if (!Mode || World != First || !L.IsValidIndex(I)) return false; const bool bFirst = FDsPageData::Get().Places.IndexOfByPredicate([this](const FDsPageData::FPlace& A) { return A.World == World; }) == L[I]; return bFirst || Reached(L[I]); }

	bool Here() const { return Mode == 2; }
	virtual void Show(float Dt) override
	{
		static const TCHAR* Names[Worlds] = { DSW(793D683D), DSW(753D61F1), DSW(773D6517), DSW(763D6384), DSW(743D605E) };
		static const TCHAR* Stones[Worlds] = { DSW(E45FD7E2), DSW(39429478), DSW(F55314EE), DSW(099EDB55), DSW(BB6F7F8E) };
		static const TCHAR* const F[9] = { TEXT("Frame_Clean_UL"), TEXT("Frame_Clean_Top"), TEXT("Frame_Clean_UR"), TEXT("Frame_Clean_L"), TEXT("Frame_Clean_Fill"), TEXT("Frame_Clean_R"), TEXT("Frame_Clean_LL"), TEXT("Frame_Clean_Bottom"), TEXT("Frame_Clean_LR") };
		const float Tx = 2700, Right0 = 3537; const int32 WasAt = At, WasWorld = World; bool bGo = Yes(); int32 D = Right(); if (M->Hit({ EKeys::Q, EKeys::Gamepad_LeftShoulder })) D = -1; if (M->Hit({ EKeys::R, EKeys::Gamepad_RightShoulder })) D = 1; if (D && !Here()) World = (World + D + Worlds) % Worlds;
		for (int32 I = 0; I < Worlds; ++I) if (!Here() && M->bClick && M->Over(Tx + 172.f * I, 0, 172, 300)) World = I; if (World != WasWorld) { Fill(); Sound(TEXT("sys_tab")); } else { const int32 Nrows = L.Num() + (Here() ? 1 : 0); At = FMath::Clamp(At + Down(), 0, FMath::Max(0, Nrows - 1)); if (Here() && M->Over(2637, 1709 - 46, 940, 92)) { if (M->bMoved || M->bClick) At = L.Num(); bGo |= M->bClick; } for (int32 I = 0; I < L.Num(); ++I) if (M->Over(2637, 630 + 92.f * I, 940, 92)) { if (M->bMoved || M->bClick) At = I; bGo |= M->bClick; } if (At != WasAt) Sound(TEXT("sys_cursor")); }
		if (No()) { bDone = true; return; } if (bGo && Here() && At == L.Num()) { Sound(TEXT("sys_decide")); GDsPlace = -2; bPicked = bDone = true; return; }
		if (bGo && L.IsValidIndex(At)) { if (Open(At)) { Sound(TEXT("sys_decide")); GDsPlace = L[At]; bPicked = bDone = true; return; } Sound(TEXT("sys_failed")); }

		Header(DSW(3F5D22A7), TEXT("Header_ArchTravel_Icon"), 150, 206, 40); M->Nine(F, 143, 270, 3554, 1620, 144);
		for (int32 I = 0; I < Worlds; ++I) M->Img(*FString::Printf(TEXT("ArchTab_W%d_%s"), I + 1, I == World ? TEXT("Selected") : TEXT("Unselected")), Tx + 172.f * I, -40, 172, 350); M->Key(TEXT("Q"), DsPad::EBtn::L1, Tx - 44, 140, 68); M->Key(TEXT("R"), DsPad::EBtn::R1, Tx + 172 * Worlds + 44, 140, 68);
		M->Text(Names[World], Right0, 426, 63, Gold, 2); M->Img(TEXT("StatHeading_Fill"), 3037, 470, 500, 12, Gold); M->Img(TEXT("StatHeading_Edge_Left"), 2637, 470, 400, 12, Gold); M->Text(Stones[World], Right0, 548, 43, Sub, 2);
		for (int32 I = 0; I < L.Num(); ++I)
		{
			const FDsPageData::FPlace& A = FDsPageData::Get().Places[L[I]]; const float Cy = 666 + 92.f * I; const bool bCan = Open(I); if (I == At) Add(TEXT("Archstone_Highlight"), 2217, Cy - 80, 1400, 148, Lin(0.223f, 0.223f, 0.223f)); M->Text(A.Name, Right0, Cy, 53, bCan ? White : I == At ? Rgb(140, 140, 138) : Rgb(92, 92, 90), 2); M->Underline(2677, Cy + 32, 860, Rgb(255, 255, 255, 0.12f));
			if (L[I] == Cur) M->Img(TEXT("CurrentLocation_Icon"), Right0 + 24, Cy - 46, 76, 76);
		}
		if (Here()) { const float Cy = 1709; if (At == L.Num()) Add(TEXT("Archstone_Highlight"), 2217, Cy - 80, 1400, 148, Lin(0.223f, 0.223f, 0.223f)); M->Text(FDsPageData::Get().Nexus.Name, Right0, Cy, 53, White, 2); M->Underline(2677, Cy + 32, 860, Rgb(255, 255, 255, 0.12f)); }

		const bool bNexus = Here() && At == L.Num(); if (!bNexus && !L.IsValidIndex(At)) return; const FDsPageData::FPlace& A = bNexus ? FDsPageData::Get().Nexus : FDsPageData::Get().Places[L[At]]; M->Rect(263, 378, 2072, 1088, Lin(0, 0, 0, 0.6f)); Film(A.Film, 271, 370, 2048, 1080); Breeze(bNexus ? FString(TEXT("arc_nexus")) : AirName(L[At]), Dt);

		static const TCHAR* const Ov[9] = { TEXT("Preview_Overlay_UL"), TEXT("Preview_Overlay_Top"), TEXT("Preview_Overlay_UR"), TEXT("Preview_Overlay_L"), nullptr, TEXT("Preview_Overlay_R"), TEXT("Preview_Overlay_LL"), TEXT("Preview_Overlay_Bottom"), TEXT("Preview_Overlay_LR") };
		const float Ox[4] = { 271, 371, 2219, 2319 }, Oy[4] = { 370, 470, 1350, 1450 }; for (int32 I = 0; I < 9; ++I) if (Ov[I]) Add(Ov[I], Ox[I % 3], Oy[I / 3], Ox[I % 3 + 1] - Ox[I % 3], Oy[I / 3 + 1] - Oy[I / 3], FLinearColor::White);
		M->Img(TEXT("Description_Panel"), 325, 1226, 1940, 824, Lin(0.464f, 0.432f, 0.432f)); M->Wrapped(A.Text, 495, 1500, 1600, 45, 56, White); M->Legend({ { TEXT("E"), DSW(19D2EA0A) }, { TEXT("space"), DSW(C5904AEE) } });
	}
};
FDsPage* FDsPage::MakeTravel() { return new FDsPageTravel; }
