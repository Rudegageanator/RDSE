#include "DsBind.h"
#include "DsPad.h"
#include "DsWords.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

namespace DsBind
{
	enum : uint8 { InGame = 1, InMenus = 2, InScope = 4 };
	struct FAct { const TCHAR* Id; const TCHAR* Name; const TCHAR* Says; uint8 Where; bool bHeld, bNeeds; FKeys Def[2]; };
	static const int32 Num = (int32)EAct::Count;

	static const FAct* Acts()
	{
		static const FKey No; static const FAct L[Num] = {
			{ TEXT("Forward"), TEXT("Forward"), TEXT("Walk or run forward."), InGame, true, true, { { No, EKeys::W }, {} } },
			{ TEXT("Back"), TEXT("Backward"), TEXT("Walk or run back."), InGame, true, true, { { No, EKeys::S }, {} } },
			{ TEXT("Left"), TEXT("Left"), TEXT("Walk or run to the left."), InGame, true, true, { { No, EKeys::A }, {} } },
			{ TEXT("Right"), TEXT("Right"), TEXT("Walk or run to the right."), InGame, true, true, { { No, EKeys::D }, {} } },
			{ TEXT("Walk"), TEXT("Walk Slowly"), TEXT("Hold it to walk instead of run."), InGame, true, false, { { No, EKeys::LeftAlt }, {} } },
			{ TEXT("Roll"), TEXT("Roll / Sprint"), TEXT("Tap it to roll. Hold it while you move to sprint."), InGame, true, true, { { No, EKeys::SpaceBar }, {} } },
			{ TEXT("Light"), TEXT("Attack"), TEXT("The normal attack with the right hand. A staff or a talisman casts with it."), InGame, false, true, { { No, EKeys::LeftMouseButton }, {} } },
			{ TEXT("Heavy"), TEXT("Strong Attack"), TEXT("The slow, strong attack with the right hand."), InGame, false, false, { { EKeys::LeftShift, EKeys::LeftMouseButton }, {} } },
			{ TEXT("Guard"), TEXT("Block"), TEXT("Hold it to raise the shield. With a bow it aims."), InGame, true, false, { { No, EKeys::RightMouseButton }, {} } },
			{ TEXT("LeftUse"), TEXT("Left Hand / Parry"), TEXT("Uses what is in the left hand: a parry, an attack or a spell."), InGame, false, false, { { No, EKeys::F }, {} } },
			{ TEXT("Two"), TEXT("Two Hands"), TEXT("Takes the weapon in both hands, and back into one."), InGame, false, false, { { No, EKeys::T }, {} } },
			{ TEXT("Lock"), TEXT("Lock On"), TEXT("Keeps your eyes on an enemy. With nobody near it turns the view behind you."), InGame, false, false, { { No, EKeys::Q }, { No, EKeys::MiddleMouseButton } } },
			{ TEXT("Item"), TEXT("Use Item"), TEXT("Uses the item that is chosen on your belt."), InGame, false, false, { { No, EKeys::R }, {} } },
			{ TEXT("NextItem"), TEXT("Next Item"), TEXT("Chooses the next item on your belt."), InGame, false, false, { { No, EKeys::Three }, {} } },
			{ TEXT("NextSpell"), TEXT("Next Spell"), TEXT("Chooses the next spell."), InGame, false, false, { { No, EKeys::Four }, {} } },
			{ TEXT("NextRight"), TEXT("Next Right Weapon"), TEXT("Changes the weapon in the right hand."), InGame, false, false, { { No, EKeys::Two }, {} } },
			{ TEXT("NextLeft"), TEXT("Next Left Weapon"), TEXT("Changes the weapon or shield in the left hand."), InGame, false, false, { { No, EKeys::One }, {} } },
			{ TEXT("ZoomIn"), TEXT("Zoom In"), TEXT("Looks closer through a telescope."), InScope, false, false, { { No, EKeys::MouseScrollUp }, {} } },
			{ TEXT("ZoomOut"), TEXT("Zoom Out"), TEXT("Looks wider through a telescope."), InScope, false, false, { { No, EKeys::MouseScrollDown }, {} } },
			{ TEXT("Interact"), TEXT("Talk / Take / Open"), TEXT("Talks to people, takes things, opens doors and reads messages."), InGame, false, true, { { No, EKeys::E }, { No, EKeys::Enter } } },
			{ TEXT("Menu"), TEXT("Open the Menu"), TEXT("Opens and closes the menu with your equipment and the settings."), InGame | InMenus, false, true, { { No, EKeys::Tab }, {} } },
			{ TEXT("Message"), TEXT("Write a Message"), TEXT("Leaves a message on the ground for other players."), InGame, false, false, { { No, EKeys::M }, {} } },
			{ TEXT("MenuYes"), TEXT("Choose"), TEXT("Says yes and opens what is marked."), InMenus, false, false, { { No, EKeys::E }, {} } },
			{ TEXT("MenuNo"), TEXT("Back"), TEXT("Goes back or closes a page."), InMenus, false, false, { { No, EKeys::SpaceBar }, {} } },
			{ TEXT("MenuUp"), TEXT("Up"), TEXT("Goes up in menus."), InMenus, false, false, { { No, EKeys::W }, {} } },
			{ TEXT("MenuDown"), TEXT("Down"), TEXT("Goes down in menus."), InMenus, false, false, { { No, EKeys::S }, {} } },
			{ TEXT("MenuLeft"), TEXT("Left"), TEXT("Goes left in menus and lowers a value."), InMenus, false, false, { { No, EKeys::A }, {} } },
			{ TEXT("MenuRight"), TEXT("Right"), TEXT("Goes right in menus and raises a value."), InMenus, false, false, { { No, EKeys::D }, {} } },
			{ TEXT("MenuPrevious"), TEXT("Previous Page"), TEXT("Goes one header or one world to the left."), InMenus, false, false, { { No, EKeys::Q }, {} } },
			{ TEXT("MenuInfo"), TEXT("Information / Next Page"), TEXT("Shows what is written about a thing, takes equipment off, or goes one header or one world to the right."), InMenus, false, false, { { No, EKeys::R }, {} } },
			{ TEXT("MenuTurn"), TEXT("Turn the Card"), TEXT("Turns the card with the numbers. In a trade it confirms."), InMenus, false, false, { { No, EKeys::F }, {} } },
			{ TEXT("MenuSort"), TEXT("Sort"), TEXT("Sorts the list."), InMenus, false, false, { { No, EKeys::G }, {} } },
			{ TEXT("MenuMore"), TEXT("Trade / Details"), TEXT("Asks a player beside you for a trade, or shows details in the storage."), InMenus, false, false, { { No, EKeys::T }, {} } } };
		return L;
	}
	static const FAct& Of(EAct A) { return Acts()[(int32)A]; }
	static FKeys Now[Num][2]; static bool bRead = false;
	static void Need() { if (!bRead) Load(); }

	static bool Wheel(const FKey& K) { return K == EKeys::MouseScrollUp || K == EKeys::MouseScrollDown; }
	static bool Fixed(const FKey& K)
	{
		static const TSet<FKey> F = { EKeys::Enter, EKeys::BackSpace, EKeys::Up, EKeys::Down, EKeys::Left, EKeys::Right, EKeys::PageUp, EKeys::PageDown, EKeys::Delete, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::LeftMouseButton, EKeys::RightMouseButton, EKeys::ThumbMouseButton, EKeys::ThumbMouseButton2, EKeys::MouseScrollUp, EKeys::MouseScrollDown };
		return F.Contains(K);
	}
	static bool Held(const APlayerController* PC, const FKey& K)
	{
		if (!PC->IsInputKeyDown(K)) return false;
#if PLATFORM_WINDOWS
		if (K == EKeys::LeftAlt) return (::GetAsyncKeyState(VK_LMENU) & 0x8000) != 0; if (K == EKeys::RightAlt) return (::GetAsyncKeyState(VK_RMENU) & 0x8000) != 0;
#endif
		return true;
	}
	static bool ModDown(const APlayerController* PC, const FKey& M)
	{
		if (M == EKeys::LeftShift) return PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift); if (M == EKeys::LeftControl) return PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::RightControl); return Held(PC, EKeys::LeftAlt) || Held(PC, EKeys::RightAlt);
	}
	static bool Mine(const APlayerController* PC, EAct A, const FKeys& K)
	{
		if (K.Mod.IsValid()) return ModDown(PC, K.Mod);
		for (int32 I = 0; I < Num; ++I) if (Acts()[I].Where & Of(A).Where) for (const FKeys& Q : Now[I]) if (Q.Key == K.Key && Q.Mod.IsValid() && ModDown(PC, Q.Mod)) return false;
		return true;
	}
	bool Hit(const APlayerController* PC, EAct A) { Need(); if (Busy()) return false; for (const FKeys& K : Now[(int32)A]) if (K.Any() && PC->WasInputKeyJustPressed(K.Key) && Mine(PC, A, K)) return true; return false; }
	bool Down(const APlayerController* PC, EAct A) { Need(); if (Busy()) return false; for (const FKeys& K : Now[(int32)A]) if (K.Any() && Held(PC, K.Key) && Mine(PC, A, K)) return true; return false; }
	bool Spare(const APlayerController* PC, const FKey& K)
	{
		Need(); if (Busy() || !PC->WasInputKeyJustPressed(K)) return false;
		for (int32 I = 0; I < Num; ++I) if (Acts()[I].Where & InGame) for (int32 S = 0; S < 2; ++S) if (Now[I][S].Key == K && !(Now[I][S] == Acts()[I].Def[S])) return false;
		return true;
	}
	static int32 MenuAct(const FKey& K) { Need(); for (int32 I = (int32)EAct::MYes; I < Num; ++I) if (Acts()[I].Def[0].Key == K) return I; return -1; }
	bool Menu(const APlayerController* PC, const FKey& K) { if (Busy()) return false; const int32 I = MenuAct(K); return I >= 0 ? Hit(PC, (EAct)I) : PC->WasInputKeyJustPressed(K); }
	bool MenuDown(const APlayerController* PC, const FKey& K) { if (Busy()) return false; const int32 I = MenuAct(K); return I >= 0 ? Down(PC, (EAct)I) : PC->IsInputKeyDown(K); }
	float MenuTime(const APlayerController* PC, const FKey& K)
	{
		if (Busy()) return 0; const int32 I = MenuAct(K); if (I < 0) return PC->GetInputKeyTimeDown(K);
		float T = 0; for (const FKeys& Q : Now[I]) if (Q.Any() && Mine(PC, (EAct)I, Q)) T = FMath::Max(T, PC->GetInputKeyTimeDown(Q.Key)); return T;
	}

	static FString Art(const FKey& K)
	{
		static const TMap<FKey, FString> N = { { EKeys::LeftMouseButton, TEXT("mouse_l") }, { EKeys::RightMouseButton, TEXT("mouse_r") }, { EKeys::MiddleMouseButton, TEXT("Mouse 3") }, { EKeys::ThumbMouseButton, TEXT("Mouse 4") }, { EKeys::ThumbMouseButton2, TEXT("Mouse 5") }, { EKeys::MouseScrollUp, TEXT("Wheel Up") }, { EKeys::MouseScrollDown, TEXT("Wheel Down") },
			{ EKeys::SpaceBar, TEXT("space") }, { EKeys::LeftShift, TEXT("shift") }, { EKeys::RightShift, TEXT("R Shift") }, { EKeys::LeftControl, TEXT("Ctrl") }, { EKeys::RightControl, TEXT("R Ctrl") }, { EKeys::LeftAlt, TEXT("alt") }, { EKeys::RightAlt, TEXT("Alt Gr") }, { EKeys::CapsLock, TEXT("Caps") }, { EKeys::Tab, TEXT("tab") }, { EKeys::Enter, TEXT("Enter") }, { EKeys::BackSpace, TEXT("Back") }, { EKeys::Escape, TEXT("Esc") },
			{ EKeys::Insert, TEXT("Ins") }, { EKeys::Delete, TEXT("Del") }, { EKeys::Home, TEXT("Home") }, { EKeys::End, TEXT("End") }, { EKeys::PageUp, TEXT("Pg Up") }, { EKeys::PageDown, TEXT("Pg Dn") }, { EKeys::Left, TEXT("left") }, { EKeys::Right, TEXT("right") }, { EKeys::Up, TEXT("Up") }, { EKeys::Down, TEXT("Down") }, { EKeys::NumLock, TEXT("Num Lk") }, { EKeys::ScrollLock, TEXT("Scroll") }, { EKeys::Pause, TEXT("Pause") },
			{ EKeys::Zero, TEXT("0") }, { EKeys::One, TEXT("1") }, { EKeys::Two, TEXT("2") }, { EKeys::Three, TEXT("3") }, { EKeys::Four, TEXT("4") }, { EKeys::Five, TEXT("5") }, { EKeys::Six, TEXT("6") }, { EKeys::Seven, TEXT("7") }, { EKeys::Eight, TEXT("8") }, { EKeys::Nine, TEXT("9") },
			{ EKeys::NumPadZero, TEXT("Num 0") }, { EKeys::NumPadOne, TEXT("Num 1") }, { EKeys::NumPadTwo, TEXT("Num 2") }, { EKeys::NumPadThree, TEXT("Num 3") }, { EKeys::NumPadFour, TEXT("Num 4") }, { EKeys::NumPadFive, TEXT("Num 5") }, { EKeys::NumPadSix, TEXT("Num 6") }, { EKeys::NumPadSeven, TEXT("Num 7") }, { EKeys::NumPadEight, TEXT("Num 8") }, { EKeys::NumPadNine, TEXT("Num 9") },
			{ EKeys::Add, TEXT("Num Plus") }, { EKeys::Subtract, TEXT("Num Minus") }, { EKeys::Multiply, TEXT("Num Times") }, { EKeys::Divide, TEXT("Num Slash") }, { EKeys::Decimal, TEXT("Num Dot") },
			{ EKeys::Comma, TEXT(",") }, { EKeys::Period, TEXT(".") }, { EKeys::Slash, TEXT("/") }, { EKeys::Semicolon, TEXT(";") }, { EKeys::Apostrophe, TEXT("'") }, { EKeys::Hyphen, TEXT("-") }, { EKeys::Equals, TEXT("=") }, { EKeys::Tilde, TEXT("Tilde") }, { EKeys::LeftBracket, TEXT("L Brack") }, { EKeys::RightBracket, TEXT("R Brack") }, { EKeys::Backslash, TEXT("B Slash") } };
		if (const FString* S = N.Find(K)) return *S; return K.GetDisplayName(false).ToString().Replace(TEXT("+"), TEXT("Plus"));
	}
	FString PicOf(const FKeys& K) { return !K.Any() ? FString() : K.Mod.IsValid() ? Art(K.Mod) + TEXT("+") + Art(K.Key) : Art(K.Key); }
	FString Pic(EAct A) { Need(); const FKeys* K = Now[(int32)A]; return K[0].Any() ? PicOf(K[0]) : K[1].Any() ? PicOf(K[1]) : FString(TEXT("-")); }
	static bool Same(EAct A) { return Now[(int32)A][0] == Of(A).Def[0]; }
	FString Shown(const FString& N, bool bGame)
	{
		Need();
		if (bGame)
		{
			static const TPair<const TCHAR*, EAct> L[] = { { TEXT("mouse_l"), EAct::Light }, { TEXT("shift+mouse_l"), EAct::Heavy }, { TEXT("mouse_r"), EAct::Guard }, { TEXT("F"), EAct::LeftUse }, { TEXT("Q"), EAct::Lock }, { TEXT("R"), EAct::Item }, { TEXT("T"), EAct::Two }, { TEXT("space"), EAct::Roll }, { TEXT("1"), EAct::NextLeft }, { TEXT("2"), EAct::NextRight }, { TEXT("3"), EAct::NextItem }, { TEXT("4"), EAct::NextSpell }, { TEXT("E"), EAct::Interact }, { TEXT("tab"), EAct::Menu }, { TEXT("alt"), EAct::Walk }, { TEXT("M"), EAct::Message } };
			for (const auto& P : L) if (N == P.Key) return Pic(P.Value);
			if (N == TEXT("wasd")) return Same(EAct::Forward) && Same(EAct::Back) && Same(EAct::Left) && Same(EAct::Right) ? N : Pic(EAct::Forward) + TEXT("+") + Pic(EAct::Left) + TEXT("+") + Pic(EAct::Back) + TEXT("+") + Pic(EAct::Right);
			if (N == TEXT("wheel")) return Same(EAct::ZoomIn) && Same(EAct::ZoomOut) ? N : Pic(EAct::ZoomIn) + TEXT("+") + Pic(EAct::ZoomOut);
			return N;
		}
		static const TPair<const TCHAR*, EAct> L[] = { { TEXT("E"), EAct::MYes }, { TEXT("space"), EAct::MNo }, { TEXT("W"), EAct::MUp }, { TEXT("S"), EAct::MDown }, { TEXT("A"), EAct::MLeft }, { TEXT("D"), EAct::MRight }, { TEXT("Q"), EAct::MPrev }, { TEXT("R"), EAct::MInfo }, { TEXT("F"), EAct::MTurn }, { TEXT("G"), EAct::MSort }, { TEXT("T"), EAct::MMore } };
		for (const auto& P : L) if (N == P.Key) { const FString S = Pic(P.Value); return S != TEXT("-") ? S : P.Value == EAct::MYes ? FString(TEXT("Enter")) : P.Value == EAct::MNo ? FString(TEXT("Esc")) : P.Value == EAct::MUp ? FString(TEXT("Up")) : P.Value == EAct::MDown ? FString(TEXT("Down")) : P.Value == EAct::MLeft ? FString(TEXT("left")) : P.Value == EAct::MRight ? FString(TEXT("right")) : S; }
		return N;
	}
	FString Words(EAct A)
	{
		FString S = Pic(A); S.ReplaceInline(TEXT("mouse_l"), TEXT("Left Mouse")); S.ReplaceInline(TEXT("mouse_r"), TEXT("Right Mouse")); S.ReplaceInline(TEXT("+"), TEXT(" + "));
		TArray<FString> W; S.ParseIntoArray(W, TEXT(" ")); for (FString& X : W) X = X.Left(1).ToUpper() + X.Mid(1); return FString::Join(W, TEXT(" "));
	}

	const TCHAR* Name(EAct A) { return Of(A).Name; }
	const TCHAR* Says(EAct A) { return Of(A).Says; }
	FKeys Get(EAct A, int32 Slot) { Need(); return Now[(int32)A][Slot & 1]; }
	bool Changed() { Need(); for (int32 I = 0; I < Num; ++I) for (int32 S = 0; S < 2; ++S) if (!(Now[I][S] == Acts()[I].Def[S])) return true; return false; }

	static const TCHAR* const Part = TEXT("DsKeys");
	static bool Test() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("MenuKeys")) || (FCString::Strifind(FCommandLine::Get(), TEXT("-Tour=")) && !FParse::Param(FCommandLine::Get(), TEXT("KeysKeep"))); return b; }
	static FString Line(const FKeys& K) { return !K.Any() ? FString(TEXT("None")) : K.Mod.IsValid() ? K.Mod.ToString() + TEXT("+") + K.Key.ToString() : K.Key.ToString(); }
	static bool Read(const FString& T, FKeys& K)
	{
		K = FKeys(); if (T == TEXT("None")) return true; FString M, N = T; T.Split(TEXT("+"), &M, &N); if (!M.IsEmpty()) { K.Mod = FKey(*M); if (K.Mod != EKeys::LeftShift && K.Mod != EKeys::LeftControl && K.Mod != EKeys::LeftAlt) return false; }
		K.Key = FKey(*N); return K.Key.IsValid() && !K.Key.IsGamepadKey();
	}
	static void Save()
	{
		if (Test()) return; GConfig->EmptySection(Part, GGameUserSettingsIni);
		for (int32 I = 0; I < Num; ++I) if (!(Now[I][0] == Acts()[I].Def[0]) || !(Now[I][1] == Acts()[I].Def[1])) GConfig->SetString(Part, Acts()[I].Id, *(Line(Now[I][0]) + TEXT(" / ") + Line(Now[I][1])), GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	void Load()
	{
		bRead = true; for (int32 I = 0; I < Num; ++I) for (int32 S = 0; S < 2; ++S) Now[I][S] = Acts()[I].Def[S]; if (Test()) return; int32 Own = 0;
		for (int32 I = 0; I < Num; ++I)
		{
			FString T, A, B; FKeys X, Y; if (!GConfig->GetString(Part, Acts()[I].Id, T, GGameUserSettingsIni) || !T.Split(TEXT(" / "), &A, &B) || !Read(A, X) || !Read(B, Y)) continue;
			if ((Acts()[I].bNeeds && !X.Any() && !Y.Any()) || ((Acts()[I].Where & InMenus) && (Fixed(X.Key) || Fixed(Y.Key)))) continue; Now[I][0] = X; Now[I][1] = Y; ++Own;
		}
		if (Own) UE_LOG(LogTemp, Display, TEXT("Ds: %d keys as the player chose them"), Own);
	}
	void Reset() { for (int32 I = 0; I < Num; ++I) for (int32 S = 0; S < 2; ++S) Now[I][S] = Acts()[I].Def[S]; Save(); UE_LOG(LogTemp, Display, TEXT("Ds: all keys as they came")); }

	static FString Say(const FKeys& K) { FString S = PicOf(K); S.ReplaceInline(TEXT("mouse_l"), *DsWords::Of(TEXT("Left Mouse"))); S.ReplaceInline(TEXT("mouse_r"), *DsWords::Of(TEXT("Right Mouse"))); S.ReplaceInline(TEXT("+"), TEXT(" + ")); return S.Left(1).ToUpper() + S.Mid(1); }
	static bool Fits(const FAct& A, const FKeys& K, FString& Why)
	{
		if (!K.Any()) return true;
		if (A.bHeld && Wheel(K.Key)) { Why = TEXT("The wheel cannot be held down. Choose another key."); return false; }
		if ((A.Where & InMenus) && Fixed(K.Key)) { Why = Say(K) + DsWords::Of(TEXT(" always does the same thing in menus. Choose another key.")); return false; }
		if (K.Mod == EKeys::LeftAlt && (K.Key == EKeys::Enter || K.Key == EKeys::Tab || K.Key == EKeys::F4 || K.Key == EKeys::SpaceBar)) { Why = TEXT("Windows uses that one itself. Choose another key."); return false; }
		return true;
	}
	FString Set(EAct A, int32 Slot, const FKeys& K, bool& bDone)
	{
		Need(); bDone = false; FString Why; const FAct& Q = Of(A); if (!Fits(Q, K, Why)) return Why; FKeys (&Me)[2] = Now[(int32)A]; if (Me[Slot] == K) { bDone = true; return FString(); }
		if (Me[1 - Slot] == K) { Swap(Me[0], Me[1]); bDone = true; Save(); return FString(); }
		const FKeys Old = Me[Slot]; TArray<TPair<int32, int32>> Has; for (int32 I = 0; I < Num; ++I) if (I != (int32)A && (Acts()[I].Where & Q.Where)) for (int32 S = 0; S < 2; ++S) if (Now[I][S] == K) Has.Add({ I, S });
		auto Gets = [&](const TPair<int32, int32>& H) { FString W; if (!Old.Any() || !Fits(Acts()[H.Key], Old, W) || Now[H.Key][1 - H.Value] == Old) return FKeys(); for (int32 I = 0; I < Num; ++I) if (I != H.Key && I != (int32)A && (Acts()[I].Where & Acts()[H.Key].Where) && (Now[I][0] == Old || Now[I][1] == Old)) return FKeys(); return H == Has[0] ? Old : FKeys(); };
		for (const auto& H : Has) if (Acts()[H.Key].bNeeds && !Gets(H).Any() && !Now[H.Key][1 - H.Value].Any()) return DsWords::Fill(TEXT("%s is the only key for \"%s\". Give that another key first."), { Say(K), DsWords::Of(Acts()[H.Key].Name) });
		FString Told; for (const auto& H : Has) { const FKeys N = Gets(H); Now[H.Key][H.Value] = N; const bool bLeft = N.Any() || Now[H.Key][1 - H.Value].Any(); Told += (Told.IsEmpty() ? TEXT("") : TEXT(" ")) + (N.Any() ? DsWords::Fill(TEXT("\"%s\" had this key and now has %s."), { DsWords::Of(Acts()[H.Key].Name), Say(N) }) : bLeft ? DsWords::Fill(TEXT("\"%s\" does not use this key any more."), { DsWords::Of(Acts()[H.Key].Name) }) : DsWords::Fill(TEXT("\"%s\" has no key now."), { DsWords::Of(Acts()[H.Key].Name) })); }
		Me[Slot] = K; bDone = true; Save(); UE_LOG(LogTemp, Display, TEXT("Ds: key %s = %s / %s. %s"), Q.Id, *Line(Me[0]), *Line(Me[1]), *Told); return Told;
	}
	FString Clear(EAct A, int32 Slot, bool& bDone)
	{
		Need(); bDone = false; FKeys (&Me)[2] = Now[(int32)A]; if (!Me[Slot].Any()) return FString(); if (Of(A).bNeeds && !Me[1 - Slot].Any()) return DsWords::Fill(TEXT("\"%s\" needs at least one key."), { DsWords::Of(Of(A).Name) });
		Me[Slot] = FKeys(); bDone = true; Save(); UE_LOG(LogTemp, Display, TEXT("Ds: key %s = %s / %s"), Of(A).Id, *Line(Me[0]), *Line(Me[1])); return FString();
	}
}
