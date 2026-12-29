#include "DsStatue.h"
#include "DsWords.h"
#include "Camera/PlayerCameraManager.h"
#include "CanvasItem.h"
#include "DsEvents.h"
#include "DsPages.h"
#include "DsPlayer.h"
#include "DsSound.h"
#include "DsTravel.h"
#include "Engine/Canvas.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"

namespace DsStatueOwn
{

	static constexpr int32 Turned = 991000;

	struct FMind { const TCHAR* Name; bool bFirst; };
	static const FMind Minds[] = { { TEXT("Misc_HasUnlockedNexusStatue"), false }, { TEXT("Misc_NeedsToPayToAccessNexusStatue"), true }, { TEXT("Misc_NeedsToPayToCharacterCreator"), true }, { TEXT("Misc_NeedsToPayToMirrorMode"), true }, { TEXT("Misc_NeedsToPayToForgiveness"), true } };
	static int32 MindOf(const FString& N) { for (int32 I = 0; I < UE_ARRAY_COUNT(Minds); ++I) if (N == Minds[I].Name) return I; return INDEX_NONE; }

	static constexpr int32 Ground = 5184, Prompt = -5184;

	struct FOwn { FString Name, Title; TArray<TPair<FString, int32>> Choices; TMap<FString, int32> Nums; bool bHeld = false; float Free = 0; TWeakObjectPtr<APostProcessVolume> Glass; TWeakObjectPtr<APlayerController> Ears; };
	static FOwn& Own() { static FOwn O; return O; }

	static FString Word(const TArray<FDsVal>& A, int32 I) { return A.IsValidIndex(I) ? A[I].S : FString(); }
	static int32 Int(const TArray<FDsVal>& A, int32 I, int32 D = 0) { return A.IsValidIndex(I) ? A[I].I() : D; }
	static bool On(const TArray<FDsVal>& A, int32 I) { return A.IsValidIndex(I) && A[I].N != 0; }
	static FDsVal Str(const TCHAR* T) { FDsVal V; V.T = FDsVal::Str; V.S = T; return V; }

	static FString Filled(FString T)
	{
		if (DsWords::Foreign()) T = DsWords::Of(T);
		int32 From; while ((From = T.Find(TEXT("<?"))) >= 0) { const int32 To = T.Find(TEXT("?>"), ESearchCase::CaseSensitive, ESearchDir::FromStart, From); if (To < 0) break; const int32* V = Own().Nums.Find(T.Mid(From + 2, To - From - 2)); T = T.Left(From) + (V ? FString::FormatAsNumber(*V) : FString()) + T.Mid(To + 2); }
		return T;
	}

	class FWindow : public FDsPage
	{
	public:
		FString Word; TArray<TPair<FString, int32>> Choice; TFunction<void(int32)> Then; int32 Mark = 0;
		FWindow() { bClear = true; Opens = TEXT("sys_smallmenu_open"); Shuts = TEXT("sys_smallmenu_close"); }
		virtual FString Case() const override { return FString::Printf(TEXT("choices=%d mark=%d "), Choice.Num(), Mark); }
		virtual void Show(float Dt) override
		{
			const int32 N = Choice.Num(); if (!N) { bDone = true; return; } const FLinearColor Frm(0.578f * 0.7529f, 0.578f * 0.7529f, 0.578f * 0.7529f, 1), Main(0.7529f, 0.7529f, 0.7529f, 1), Rest(0.2423f, 0.2423f, 0.2423f, 1);

			float Wide = 0; for (const auto& O : Choice) Wide = FMath::Max(Wide, M->Width(O.Key, 53)); const float W = FMath::Max3(1100.f, M->Width(Word, 66) + 600, Wide + 1000), H = 288 + 152.f * N - 8, X = 1920 - W / 2, Y = 1080 - H / 2;
			M->Popup(X, Y, W, H, true); M->Img(TEXT("Frame_PopUp_NPC_Ornament"), 1490, Y - 66, 860, 78, Frm); M->Img(TEXT("Frame_PopUp_NPC_Ornament_Bottom"), 1490, Y + H - 12, 860, 78, Frm);
			M->Text(Word, 1920, Y + 100, 66, Main, 1); M->ImgC(TEXT("Frame_Clean_SubHeader_Decor_Large"), 1920, Y + 200, FLinearColor(0.188f, 0.188f, 0.188f, 1));
			const int32 Was = Mark; if (Age > 0.2f) Mark = (Mark + Down() + N) % N; bool bGo = Yes();
			for (int32 I = 0; I < N; ++I) if (M->Over(1920 - Wide / 2 - 200, Y + 194 + 152.f * I, Wide + 400, 144)) { if (M->bMoved) Mark = I; if (M->bClick) { Mark = I; bGo = true; } }
			for (int32 I = 0; I < N; ++I)
			{
				const float Cy = Y + 266 + 152.f * I; if (I == Mark) Add(TEXT("Centered_Short_Highlight"), 1480, Cy - 80, 880, 160, Lin(0.3515f, 0.3515f, 0.3515f));
				M->Text(Choice[I].Key, 1920, Cy, 53, I == Mark ? Main : Rest, 1); const float Uw = 0.84f * (Wide + 400); M->Underline(1920 - Uw / 2, Cy + 68, Uw, FLinearColor(0.032f, 0.032f, 0.032f, 1));
			}

			const float A0 = M->Width(DSW(19D2EA0A), 40), A1 = M->Width(DSW(C5904AEE), 40); float Lx = 1920 - (84 + A0 + A1 + 200) / 2; for (int32 I = 0; I < 2; ++I) { M->Key(I ? TEXT("esc") : TEXT("E"), Lx + 21, 1730, 50); M->Text(I ? DSW(C5904AEE) : DSW(19D2EA0A), Lx + 63, 1730, 40, Main); Lx += 42 + A0 + 200; }
			if (Was != Mark) Sound(TEXT("sys_cursor")); if (No()) { bDone = true; return; } if (!bGo) return;
			Shuts = TEXT("sys_decide"); bDone = true; After = [Do = MoveTemp(Then), Nr1 = Choice[Mark].Value] { if (Do) Do(Nr1); };
		}
	};

	class FQuestion : public FDsPage
	{
	public:
		FString Say, Words[2]; bool bTell = false; TFunction<void(int32)> Then;
		FQuestion() { bClear = true; Opens = Shuts = nullptr; }
		virtual void Begin() override { if (bTell) Note(Say); else { Ask(Say); Asked.Word[0] = Words[0]; Asked.Word[1] = Words[1]; } }
		virtual void Show(float Dt) override
		{
			FCanvasTileItem Dark(FVector2D(0, 0), FVector2D(M->C->ClipX, M->C->ClipY), FLinearColor(0, 0, 0, 0.941f * M->A)); Dark.BlendMode = SE_BLEND_Translucent; M->C->DrawItem(Dark);
			const int32 R = Answer(); if (!R) return; bDone = true; After = [Do = MoveTemp(Then), R] { if (Do) Do(R); };
		}
	};

	static void Open(const UWorld* W, FDsPage* N)
	{
		APlayerController* C = W ? W->GetFirstPlayerController() : nullptr; ADsPlayer* P = C ? Cast<ADsPlayer>(C->GetPawn()) : nullptr; if (!P || !DsPage::Put(C, N)) { if (!P) delete N; return; }
		P->bMenu = true; P->Play(0, 0.1f, true); Own().bHeld = true; Own().Free = 0.25f;
	}
}

bool DsStatue::Mirror() { return Ds::Save.Flags.Contains(DsStatueOwn::Turned); }
void DsStatue::Stay(float Seconds) { DsStatueOwn::FOwn& O = DsStatueOwn::Own(); if (O.bHeld) O.Free = Seconds; }

void DsStatue::Show(const UWorld* W, FDsPage* N) { DsStatueOwn::Open(W, N); }
void DsStatue::Tell(const UWorld* W, const FString& Say) { const ADsEvents* E = ADsEvents::Of(W); DsStatueOwn::FQuestion* N = new DsStatueOwn::FQuestion(); N->Say = Say; N->bTell = true; N->Words[0] = E ? E->Text(15000905) : FString(); DsStatueOwn::Open(W, N); }
void DsStatue::Question(const UWorld* W, const FString& Say, TFunction<void(int32)> Then) { const ADsEvents* E = ADsEvents::Of(W); DsStatueOwn::FQuestion* N = new DsStatueOwn::FQuestion(); N->Say = Say; N->Words[0] = E ? E->Text(15000905) : FString(); N->Words[1] = E ? E->Text(15000906) : FString(); if (N->Words[0].IsEmpty()) { N->Words[0] = DSW(468E2586); N->Words[1] = DSW(3B7EDA7C); } N->Then = MoveTemp(Then); DsStatueOwn::Open(W, N); }
void DsStatue::Window(const UWorld* W, const FString& Name, const TArray<TPair<FString, int32>>& Choices, TFunction<void(int32)> Then) { DsStatueOwn::FWindow* N = new DsStatueOwn::FWindow(); N->Word = Name; N->Choice = Choices; N->Then = MoveTemp(Then); DsStatueOwn::Open(W, N); }

void DsStatue::Tick(APlayerController* PC, float Dt)
{
	using namespace DsStatueOwn; FOwn& O = Own(); UWorld* W = PC ? PC->GetWorld() : nullptr; if (!W) return;
	if (O.bHeld && !DsPage::IsOpen() && (O.Free -= Dt) <= 0) { O.bHeld = false; if (ADsPlayer* P = Cast<ADsPlayer>(PC->GetPawn())) if (!P->bComing) P->bMenu = false; }

	const bool b = Mirror(); static bool bNone = false; if (b && !bNone && !(O.Glass.IsValid() && O.Glass->GetWorld() == W))
	{
		UMaterialInterface* G = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ds/M_mirror.M_mirror")); bNone = !G; if (APostProcessVolume* V = G ? W->SpawnActor<APostProcessVolume>() : nullptr) { V->bUnbound = true; V->Priority = 100; V->Settings.AddBlendable(G, 1); O.Glass = V; UE_LOG(LogTemp, Display, TEXT("Ds: the Fractured World: left and right are changed over")); }
	}
	else if (!b && O.Glass.IsValid()) { O.Glass->Destroy(); O.Glass = nullptr; }

	if (b) { FVector At; FRotator R; PC->GetPlayerViewPoint(At, R); PC->SetAudioListenerOverride(nullptr, At, (R.Quaternion() * FQuat(FVector::ForwardVector, UE_DOUBLE_PI)).Rotator()); O.Ears = PC; }
	else if (O.Ears.IsValid()) { O.Ears->ClearAudioListenerOverride(); O.Ears = nullptr; }
}

#define VERBS(Name) Do.Add(TEXT(Name)) = [this](const TArray<FDsVal>& A) -> FDsVal

void ADsEvents::VerbsStatue()
{
	using namespace DsStatueOwn; Own().bHeld = false; Own().Choices.Reset();

	VERBS("BP_BoolGetGameStateCacheValue") { const int32 K = MindOf(Word(A, 0)); return FDsVal(K < 0 ? true : Ds::Save.Flags.Contains(Turned + 1 + K) != Minds[K].bFirst); };
	VERBS("BP_BoolSetGameStateCacheValue") { const int32 K = MindOf(Word(A, 0)); if (K >= 0) { if (On(A, 1) != Minds[K].bFirst) Ds::Save.Flags.Add(Turned + 1 + K); else Ds::Save.Flags.Remove(Turned + 1 + K); } return FDsVal(); };
	VERBS("BP_IntSetGameStateCacheValue") { Own().Nums.Add(Word(A, 0), Int(A, 1)); return FDsVal(); };
	VERBS("BP_CheckConVarBool") { return FDsVal(false); };
	VERBS("BP_UpdateGameStateCacheLocIdValue")
	{

		const FString N = Word(A, 0), T = Word(A, 1) == TEXT("HEADER_NEXUS_STATUE") ? FString(DSW(9820DDD1)) : FString(); if (N == TEXT("Conversation_NpcName")) Own().Name = T; else if (N == TEXT("Conversation_NpcTitle")) Own().Title = T; return FDsVal();
	};

	VERBS("SetAreaEventFlag") { const int32 F = Int(A, 1); if (Int(A, 0) >= 1 && Int(A, 0) <= 8 && F >= 0 && F < 3200) Ds::Save.Flags.Put(Int(A, 0), F, On(A, 2)); return FDsVal(); };
	VERBS("BP_ModifyLocalPlayerSoulCount") { const int32 N = Int(A, 0); if (Ds::Save.Souls + N < 0) return FDsVal(false); Ds::Save.Souls += N; UE_LOG(LogTemp, Display, TEXT("Ds: statue: souls %+d, %d left"), N, Ds::Save.Souls); return FDsVal(true); };

	VERBS("BP_SetTalkHelpId")
	{
		for (int32 K = Regs.Num() - 1; K >= 0; --K) if (Regs[K]->Id == Prompt && Regs[K]->K == EOn::ActIn) { Regs[K]->bGone = true; Regs.RemoveAt(K); }
		const int32 T = Int(A, 1); if (T > 0) Put(EOn::ActIn, { FDsVal((double)Prompt), FDsVal((double)Ground), Str(*Word(A, 2)) }, -1, 1, 2, -1, [T](FReg& R) { R.Help = T; }); return FDsVal();
	};

	auto Tell = [this](const FString& Fn, int32 Id) { return TFunction<void(int32)>([Me = TWeakObjectPtr<ADsEvents>(this), Fn, Id](int32 Nr) { if (ADsEvents* E = Me.Get()) { UE_LOG(LogTemp, Display, TEXT("Ds: statue: %d -> %s"), Nr, *Fn); FPar P; P.Ev = Id; P.P3 = Nr; E->Call(Fn, P); } }); };
	VERBS("BP_ClearDialogOptions") { Own().Choices.Reset(); return FDsVal(); };
	VERBS("BP_AddDialogOption") { FString T = Word(A, 0), Nr; T.Split(TEXT("_"), nullptr, &Nr, ESearchCase::CaseSensitive, ESearchDir::FromEnd); const FString W = Text(FCString::Atoi(*Nr)); Own().Choices.Add({ W.IsEmpty() ? T : W, Int(A, 1) }); return FDsVal(); };
	Do.Add(TEXT("BP_OnSelectDialog")) = [this, Tell](const TArray<FDsVal>& A) -> FDsVal { FWindow* N = new FWindow(); N->Word = Own().Name; N->Choice = Own().Choices; N->Then = Tell(Word(A, 1), Int(A, 0)); UE_LOG(LogTemp, Display, TEXT("Ds: statue: window '%s', %d choices"), *DsWords::Of(N->Word), N->Choice.Num()); Open(GetWorld(), N); return FDsVal(); };

	Do.Add(TEXT("OnYesNoDialog")) = [this, Tell](const TArray<FDsVal>& A) -> FDsVal { FQuestion* N = new FQuestion(); N->Say = Filled(Text(Int(A, 2))); N->bTell = Int(A, 3) == 1; N->Words[0] = Text(15000905); N->Words[1] = Text(15000906); N->Then = Tell(Word(A, 1), Int(A, 0)); UE_LOG(LogTemp, Display, TEXT("Ds: statue: asks '%s'"), *N->Say.Replace(TEXT("\n"), TEXT(" / "))); Open(GetWorld(), N); return FDsVal(); };

	VERBS("GameFadeOut_ToBlack") { DsStatue::Stay(3); if (const APlayerController* C = GetWorld()->GetFirstPlayerController()) if (C->PlayerCameraManager) C->PlayerCameraManager->StartCameraFade(0, 1, A.Num() ? (float)A[0].N : 0.2f, FLinearColor::Black, false, true); return FDsVal(); };

	VERBS("BP_PushScene")
	{
		if (Word(A, 0) != TEXT("FrontEndCharacterCreator")) { UE_LOG(LogTemp, Warning, TEXT("Ds: the script asks for the page %s, which the port does not have"), *Word(A, 0)); return FDsVal(); }
		DsStatue::Stay(30); Ds::Store(); UE_LOG(LogTemp, Display, TEXT("Ds: statue: to the character creator")); UGameplayStatics::OpenLevel(this, TEXT("Intro"), true, TEXT("Game=/Script/NexusUE.DsIntroMode?Look=1")); return FDsVal();
	};
	VERBS("BP_IsInMirrorMode") { return FDsVal(DsStatue::Mirror()); };
	VERBS("BP_SetMirrorMode") { if (On(A, 0)) Ds::Save.Flags.Add(Turned); else Ds::Save.Flags.Remove(Turned); UE_LOG(LogTemp, Display, TEXT("Ds: statue: Fractured World %d"), (int32)DsStatue::Mirror()); return FDsVal(); };

	if (MapName != TEXT("Nexus")) return;

	if (FDsMapData* D = Ds::Maps.Find(TEXT("Nexus"))) if (!D->Points.ContainsByPredicate([](const FDsPlace& P) { return P.Ent == Ground; })) { FDsPlace P; P.Name = TEXT("statue_of_reflection"); P.Ent = Ground; P.Shape = 5; P.Dim = FVector(1.467, 1.233, 2.462); P.Pos = FVector(4.47, -4310.2, -55.5); P.Yaw = 90; D->Points.Add(P); }
	const FDsVal Who1(10000.0), Where((double)Ground), Id0((double)Prompt); Put(EOn::JustIn, { Id0, Who1, Where, Str(TEXT("OnBPNexusOptionsStart")) }, 1, 2, 3, -1, [](FReg&) {}); Put(EOn::JustOut, { Id0, Who1, Where, Str(TEXT("OnBPNexusOptionsStop")) }, 1, 2, 3, -1, [](FReg&) {});
}
