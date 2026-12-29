#include "DsHelp.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "DsMenu.h"
#include "DsWhere.h"
#include "DsData.h"
#include "BinkMediaPlayer.h"
#include "BinkMediaTexture.h"
#include "CanvasItem.h"
#include "Dom/JsonObject.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/StrongObjectPtr.h"

namespace DsHelpImpl
{

	static FString Buttons(const FString& Text, const FString& Raw)
	{
		static const TMap<FString, const TCHAR*> Id = { { TEXT("1076502262"), TEXT("R1") }, { TEXT("3609525373"), TEXT("L2") }, { TEXT("3913394030"), TEXT("Down") }, { TEXT("3661729745"), TEXT("Up") },
			{ TEXT("3302679916"), TEXT("Square") }, { TEXT("1423384415"), TEXT("Triangle") }, { TEXT("3678507364"), TEXT("Right") }, { TEXT("3779173078"), TEXT("Left") }, { TEXT("1042947024"), TEXT("R3") },
			{ TEXT("3727262896"), TEXT("RStick") }, { TEXT("4129631562"), TEXT("LStick") }, { TEXT("3064376907"), TEXT("Circle") }, { TEXT("1059724643"), TEXT("L1") }, { TEXT("3457746927"), TEXT("Touchpad") }, { TEXT("3751945857"), TEXT("Touchpad") } };
		TArray<FString> Ids; int32 At = 0;
		while ((At = Raw.Find(TEXT("##e"), ESearchCase::CaseSensitive, ESearchDir::FromStart, At)) >= 0) { At += 3; int32 E = At; while (E < Raw.Len() && FChar::IsDigit(Raw[E])) ++E; Ids.Add(Raw.Mid(At, E - At)); At = E; }
		FString O = Text; int32 From = 0;
		for (const FString& One : Ids)
		{
			const int32 P = O.Find(TEXT("[button]"), ESearchCase::CaseSensitive, ESearchDir::FromStart, From); if (P < 0) break;
			const TCHAR* const* B = Id.Find(One); if (!B) { From = P + 8; continue; }
			const FString Tok = FString::Printf(TEXT("{pad:%s}"), *B); O = O.Left(P) + Tok + O.Mid(P + 8); From = P + Tok.Len();
		}
		return O;
	}
	struct FHelpRow { FString Label, Heading, Text, Film; bool bTitle = false; };
	struct FHelpBook { TArray<FHelpRow> Rows; TArray<TPair<FString, FString>> Pics; bool bOk = false; };
	const FHelpBook& HpBook()
	{
		static FHelpBook B; static bool bRead = false; if (bRead) return B; bRead = true;
		FString T; TSharedPtr<FJsonObject> J;
		if (!FFileHelper::LoadFileToString(T, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/help.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(T), J) || !J) { UE_LOG(LogTemp, Warning, TEXT("Ds: help.json is missing, run tools/help_build.py")); return B; }
		for (const TSharedPtr<FJsonValue>& S : J->GetArrayField(TEXT("sections")))
		{
			const TSharedPtr<FJsonObject> O = S->AsObject(); FHelpRow H; H.bTitle = true; H.Label = O->GetStringField(TEXT("title")); B.Rows.Add(H);
			for (const TSharedPtr<FJsonValue>& E : O->GetArrayField(TEXT("entries")))
			{
				const TSharedPtr<FJsonObject> Q = E->AsObject(); FHelpRow R; R.Label = Q->GetStringField(TEXT("label")); R.Heading = Q->GetStringField(TEXT("heading")); R.Text = Q->GetStringField(TEXT("text")); Q->TryGetStringField(TEXT("film"), R.Film); { FString Raw; if (Q->TryGetStringField(TEXT("raw"), Raw)) R.Text = Buttons(R.Text, Raw); } B.Rows.Add(R);
			}
		}
		for (const TSharedPtr<FJsonValue>& G : J->GetArrayField(TEXT("gallery"))) { const TSharedPtr<FJsonObject> O = G->AsObject(); B.Pics.Add({ O->GetStringField(TEXT("picture")), O->GetStringField(TEXT("thumb")) }); }
		B.bOk = B.Rows.Num() > 0; return B;
	}

	bool bHpOpen = false; int32 HpSel = -1, HpTop = 0; FString HpRunning;
	TStrongObjectPtr<UBinkMediaPlayer> HpPlayer; TStrongObjectPtr<UBinkMediaTexture> HpScreen;

	void HpNoFilm() { if (HpPlayer.IsValid()) HpPlayer->CloseUrl(); HpPlayer.Reset(); HpScreen.Reset(); HpRunning.Empty(); }

	FString HpFilmPath(const FString& File) { return DsWhere::Film(File); }
	void HpFilm(const FString& File)
	{
		if (File == HpRunning) return;
		HpNoFilm(); HpRunning = File; if (File.IsEmpty()) return;
		HpPlayer.Reset(NewObject<UBinkMediaPlayer>()); HpScreen.Reset(NewObject<UBinkMediaTexture>());
		const FString Path = HpFilmPath(File); const bool bOk = HpPlayer->OpenUrl(Path);
		HpScreen->SetMediaPlayer(HpPlayer.Get()); HpScreen->UpdateResource(); HpPlayer->SetLooping(true); HpPlayer->Play();
		if (!bOk) UE_LOG(LogTemp, Warning, TEXT("Ds: help film %s does not open (%s)"), *File, *Path);
	}
	int32 HpNext(const FHelpBook& B, int32 From, int32 D) { for (int32 I = From + D; B.Rows.IsValidIndex(I); I += D) if (!B.Rows[I].bTitle) return I; return From; }
}

bool DsHelp::IsOpen() { using namespace DsHelpImpl; return bHpOpen; }
void DsHelp::Open() { using namespace DsHelpImpl; const FHelpBook& B = HpBook(); if (!B.bOk) return; bHpOpen = true; HpTop = 0; HpSel = HpNext(B, -1, 1); }
void DsHelp::Close() { using namespace DsHelpImpl; bHpOpen = false; HpNoFilm(); }

void DsHelp::Draw(UDsMenu* M, float Dt)
{
	using namespace DsHelpImpl;
	const FHelpBook& B = HpBook(); if (!bHpOpen || !B.bOk || !M || !M->C) return;
	const FLinearColor White(1, 1, 1, M->A), Dim(0.62f, 0.6f, 0.55f, M->A), Gold(0.83f, 0.74f, 0.55f, M->A), Shade(0, 0, 0, 0.55f * M->A);
	if (M->PC)
	{
		const int32 D = (int32)M->Hit({ EKeys::S, EKeys::Down, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down }) - (int32)M->Hit({ EKeys::W, EKeys::Up, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up });
		if (D) HpSel = HpNext(B, HpSel, D);
	}
	const int32 Rows = 22; const float X0 = 300, Y0 = 380, Step = 72;
	if (HpSel < HpTop + 1) HpTop = FMath::Max(0, HpSel - 1); if (HpSel >= HpTop + Rows) HpTop = HpSel - Rows + 1;
	M->Rect(240, 300, 1500, Step * Rows + 120, Shade);
	for (int32 I = HpTop; I < FMath::Min(B.Rows.Num(), HpTop + Rows); ++I)
	{
		const FHelpRow& R = B.Rows[I]; const float Cy = Y0 + (I - HpTop) * Step + Step / 2;
		if (!R.bTitle && M->Over(X0, Cy - Step / 2, 1400, Step) && (M->bMoved || M->bClick)) HpSel = I;
		if (I == HpSel) M->Rect(X0 - 20, Cy - Step / 2 + 4, 1420, Step - 8, FLinearColor(0.35f, 0.3f, 0.22f, 0.5f * M->A));
		if (R.bTitle) M->Text(R.Label, X0, Cy, 46, Gold); else M->Text(R.Label, X0 + 60, Cy, 42, I == HpSel ? White : Dim);
	}
	if (!B.Rows.IsValidIndex(HpSel)) return;
	const FHelpRow& R = B.Rows[HpSel];
	M->Text(R.Heading, 2700, 380, 56, Gold, 1);
	const float Fx = 1900, Fy = 470, Fw = 1600, Fh = 900;
	HpFilm(R.Film);
	M->Rect(Fx, Fy, Fw, Fh, FLinearColor(0, 0, 0, M->A));
	if (HpScreen.IsValid() && HpScreen->GetResource())
	{
		FCanvasTileItem T(FVector2D(M->Ox + Fx * M->U, M->Oy + Fy * M->U), HpScreen->GetResource(), FVector2D(Fw, Fh) * M->U, FLinearColor(1, 1, 1, M->A)); T.BlendMode = SE_BLEND_Opaque; M->C->DrawItem(T);
	}
	{ TGuardValue<DsPad::EUse> G(M->KeyUse, DsPad::EUse::Game); M->WrappedKeyed(R.Text, Fx, Fy + Fh + 90, Fw, 40, 58, White); }
}

int32 DsHelp::PictureNum() { using namespace DsHelpImpl; return HpBook().Pics.Num(); }
FString DsHelp::PictureName(int32 I) { using namespace DsHelpImpl; const FHelpBook& B = HpBook(); return B.Pics.IsValidIndex(I) ? B.Pics[I].Key : FString(); }
UTexture2D* DsHelp::Picture(UDsMenu* M, int32 I, bool bThumb)
{
	using namespace DsHelpImpl;
	const FHelpBook& B = HpBook(); if (!M || !M->Files || !B.Pics.IsValidIndex(I)) return nullptr;
	return M->Files->UiTex(bThumb ? B.Pics[I].Value : B.Pics[I].Key);
}
