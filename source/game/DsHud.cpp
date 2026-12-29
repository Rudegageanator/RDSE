#include "DsHud.h"
#include "DsBind.h"
#include "DsGuest.h"
#include "DsOnline.h"
#include "DsMagic.h"
#include "DsLook.h"
#include "DsAgain.h"
#include "DsFogPage.h"
#include "DsSound.h"
#include "DsEvents.h"
#include "DsPages.h"
#include "DsScope.h"
#include "DsStatue.h"
#include "Misc/PackageName.h"
#include "DsPeople.h"
#include "DsFilm.h"
#include "DsLock.h"
#include "DsData.h"
#include "DsPlayer.h"
#include "DsEnemy.h"
#include "DsFx.h"
#include "DsMaiden.h"
#include "DsMovie.h"
#include "DsSmith.h"
#include "DsThomas.h"
#include "DsTravel.h"
#include "DsWhere.h"
#include "DsWords.h"
#include "DsWorld.h"
#include "Engine/Canvas.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "InputCoreTypes.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"

static void Rect(UCanvas* C, float X, float Y, float W, float H, const FLinearColor& Col)
{
	FCanvasTileItem Tile(FVector2D(X, Y), FVector2D(W, H), Col);
	Tile.BlendMode = SE_BLEND_Translucent;
	C->DrawItem(Tile);
}

void ADsHud::Pic(UTexture2D* Tex, float X, float Y, float PW, float PH, float A)
{
	if (!Tex || !Canvas) return;
	FCanvasTileItem Tile(FVector2D(X, Y), Tex->GetResource(), FVector2D(PW, PH), FLinearColor(1, 1, 1, A));
	Tile.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Tile);
}

void ADsHud::PicUV(UTexture2D* Tex, float X, float Y, float PW, float PH, float U0, float V0, float U1, float V1, float A)
{
	if (!Tex || !Canvas) return;
	FCanvasTileItem Tile(FVector2D(X, Y), Tex->GetResource(), FVector2D(PW, PH), FVector2D(U0, V0), FVector2D(U1, V1), FLinearColor(1, 1, 1, A));
	Tile.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Tile);
}

void ADsHud::Text(const FString& T, float X, float Y, float Size, const FLinearColor& C, bool bCentre) { if (PauseMenu) PauseMenu->Plain(T, X, Y, Size, C, bCentre); }

void ADsHud::DrawGameHud(ADsPlayer* P, float Dt, float W, float H, float S)
{
	PauseMenu->Hud(Canvas, Dt, P);
	{ FVector2D Sc; FVector Pt, Foot; bool bB; if (DsLock::Target(P, Pt, Foot, bB) && !P->Lock->bDead && GetOwningPlayerController()->ProjectWorldLocationToScreen(Pt, Sc)) { Sc.X = DsStatue::Seen(Sc.X, W); PauseMenu->LockOn(Sc); } }
	P->ReadK = FMath::FInterpConstantTo(P->ReadK, P->Reading ? 1.f : 0.f, Dt, 5.f); static int32 Last = 0; if (P->Reading) Last = P->Reading; if (P->ReadK > 0) PauseMenu->Message(ADsMessage::Words(Last), P->ReadK);
	if (!P->Action.IsEmpty() && P->DeadFor <= 0 && !P->Reading) PauseMenu->Prompt(P->Action);
	if (P->NoteFor > 0) PauseMenu->Strip(P->Note, 1180, FMath::Min(1.f, P->NoteFor * 3));
	if (const UDsMagic* Mg = UDsMagic::Of(P)) if (const float Ag = float(GetWorld()->GetTimeSeconds() - Mg->ToldAt); Ag >= 0 && Ag < 3 && !Mg->Told.IsEmpty() && !P->bDead) { UDsFiles* Fl = UDsFiles::Get(this); PauseMenu->Strip(Mg->Told, P->NoteFor > 0 ? 1050 : 1180, FMath::Min(1.f, FMath::Min(Ag * 5, (3 - Ag) * 2)), Fl ? Fl->UiTex(*FString::Printf(TEXT("menu/Tex_StatusIcon_%d"), Mg->ToldIcon)) : nullptr); }
}

void ADsHud::DrawBossBar(ADsEnemy* Boss, float Dt, float W, float H, float S, int32 Slot)
{
	if (!Boss || Boss->Fallen(1.f) || !PauseMenu->Begin(Canvas, GetOwningPlayerController())) return;
	const ADsEvents* Ev = ADsEvents::Of(GetWorld()); const FString Own = Ev ? Ev->GaugeNames.FindRef(Boss->Ent) : FString();
	PauseMenu->Boss(!Own.IsEmpty() ? Own : Boss->Info ? Boss->Info->Name : Boss->Chr, Boss->Hp / FMath::Max(1.f, Boss->HpMax), Boss->ShownHp / FMath::Max(1.f, Boss->HpMax), Slot);
}

void ADsHud::DrawDeath(ADsPlayer* P, float Dt, float W, float H)
{
	if (P->DeadFor <= 0) { DeathFade = 0; ADsLook::Died = 0; return; }
	const bool bTut = Ds::MapName(GetWorld()) == TEXT("Tutorial"), bHall = P->GetActorLocation().X > -8000;

	const float Told = P->DeadFor - P->DeadMark, Go = 4.f; ADsLook::Died = FMath::Clamp(Told * 2, 0.f, 1.f);
	if (DsOpt::bHud) PauseMenu->Event(TEXT("youdied"), Told, 3.8f, bTut && bHall ? DSW(6B620603) : TEXT(""), bTut && bHall ? DSW(6C620796) : TEXT(""), FLinearColor::White, true);
	if (Told > Go) DsFogPage::Draw(Canvas, FMath::Clamp((Told - Go) / 0.55f, 0.f, 1.f));
	if (Told > Go + 0.6f && DsOnline::Away()) { P->DeadFor = -1e6f; DsOnline::HomeNow(); return; }
	if (Told > Go + 0.6f)
	{

		if (bTut && bHall) Ds::Save.Flags.Remove(14160);
		ADsEvents::Settle(GetWorld()); P->DeadFor = -1e6f; Ds::Save.Hp = -1; Ds::Save.Mp = -1; const FString Here = Ds::MapName(GetWorld()); const bool bAgain = !bTut && Here != TEXT("Nexus"); if (bTut && bHall) { Ds::Save.Map = TEXT("Nexus"); Ds::Save.Arrive.Reset(); } Ds::Store(); if (!bAgain) ADsMode::ArriveAt = NAME_None;
		DsAgain::Open(this, bAgain ? FName(*Here) : bTut && !bHall ? FName(TEXT("Tutorial")) : FName(TEXT("Nexus")));
	}
}

void ADsHud::Vanquished()
{
	for (TActorIterator<ADsEnemy> It(GetWorld()); It; ++It) if (It->bBoss && It->bDead) It->bOldDead = true;
	if (VanquishTimer <= 0) { VanquishTimer = 0.01f; DsSound::Ui(this, TEXT("sys_vanquish")); }
}

void ADsHud::DrawBossVanquished(float Dt, float W, float H)
{

	if (VanquishTimer <= 0) { const ADsEvents* Ev = ADsEvents::Of(GetWorld()); for (TActorIterator<ADsEnemy> It(GetWorld()); It; ++It) if (It->bBoss && It->Fallen(5.f) && !It->bOldDead && !It->PairLives() && Ev && Ev->GaugeNames.Contains(It->Ent)) { UE_LOG(LogTemp, Display, TEXT("Ds: banner for %s without an order of the script"), *It->Chr); Vanquished(); break; } return; }
	VanquishTimer += Dt; PauseMenu->Event(TEXT("demonvanquished"), VanquishTimer, 4.1f, DSW(6F7116D9), DSW(6C711220), FLinearColor::White, false);
	if (VanquishTimer > 4.1f) VanquishTimer = 0;
}

void ADsHud::DrawFinds(ADsPlayer* P, float Dt, float W, float H, float S)
{
	int32 Row = 0; UDsFiles* Files = UDsFiles::Get(P);
	if (DsOpt::bHudFinds)   for (const ADsPlayer::FFind& F : P->Finds) PauseMenu->Found(Ds::NameOf(F.Cat, F.Id), F.Num, Files->Pic(Ds::ImgOf(F.Cat, F.Id)), Row++, FMath::Clamp((5 - F.For) * 3, 0.f, 1.f), FMath::Clamp(F.For * 2, 0.f, 1.f));
	if (P->BigFor > 0 && VanquishTimer <= 0) { const FString& B = P->Big; const bool bBody = B == TEXT("bodyrestored"), bBare = B.EndsWith(TEXT("destroyed")); PauseMenu->Event(*B, 6 - P->BigFor, 3.6f, bBare ? TEXT("") : bBody ? DSW(036BEFA7) : DSW(076E348A), bBare ? TEXT("") : bBody ? DSW(046BF13A) : DSW(066E32F7), FColor(101, 195, 205).ReinterpretAsLinear(), false); if (P->BigFor >= 6) DsSound::Ui(this, bBody ? TEXT("sys_body_restored") : TEXT("sys_souls_retrived")); P->BigFor = P->BigFor - Dt < 6 - 3.6f ? 0 : P->BigFor - Dt; }
}

static int32 GoPlace = -1;
void ADsHud::DrawTravel(float Dt, float W, float H, float M, float N, float L, float T)
{
	APlayerController* PC = GetOwningPlayerController(); APawn* Pawn = PC ? PC->GetPawn() : nullptr; if (!Pawn) return;
	ADsPlayer* P = Cast<ADsPlayer>(Pawn);
	auto Hit = [PC](std::initializer_list<FKey> Keys) { for (const FKey& K : Keys) if (DsBind::Menu(PC, K)) return true; return false; };
	bool bYes = Step == EStep::Walk ? DsBind::Hit(PC, DsBind::EAct::Interact) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom) : Hit({ EKeys::E, EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom }); const bool bNo = Hit({ EKeys::Escape, EKeys::BackSpace, EKeys::Gamepad_FaceButton_Right });

	if (Step == EStep::Walk)
	{
		ADsArchstone* Near = nullptr; double Best = TNumericLimits<double>::Max();
		for (TActorIterator<ADsArchstone> It(GetWorld()); It; ++It)
		{
			if (!It->bShown) continue;

			const double D = It->Gap(Pawn->GetActorLocation(), Pawn->GetActorForwardVector());
			if (D < 100 && D < Best) { Best = D; Near = *It; }
		}
		if (!Near) bArmed = true;
		if (!bArmed) Near = nullptr;
		if (Near) At = Near;
		Fade = FMath::FInterpTo(Fade, Near ? 1.f : 0.f, Dt, 8.f);
		if (At && Fade > 0.01f && !ADsTalk::Engaged(GetWorld(), Pawn))
		{

			static const FString Prompts[] = { DSW(F749436B), DSW(F64941D8), DSW(F9494691), DSW(F84944FE), DSW(FB4949B7), DSW(FA494824), DSW(B640465F) };
			const int32 Idx = FMath::Clamp((int32)At->Stone, 0, 6);
			PauseMenu->Prompt(Prompts[Idx], Fade);
		}
		if (Near && bYes && ADsTalk::Engaged(GetWorld(), Pawn)) bYes = false;
		if (P && (P->bMenu || P->bDead)) bYes = false;
		if (Near && bYes)
		{

			const bool bSealed = (int32)Near->Stone >= 1 && (int32)Near->Stone <= 4 && !Ds::Save.Flags.Contains(8030) && !FParse::Param(FCommandLine::Get(), TEXT("AllWorlds"));

			if (!Near->Level.IsNone() && (int32)Near->Stone != 5 && !DsWhere::Has(Near->Level.ToString())) { if (P) P->Say(TEXT("Full version to come")); return; }
			if (bSealed || (int32)Near->Stone == 5 || Near->Level.IsNone() || !FPackageName::DoesPackageExist(TEXT("/Game/") + Near->Level.ToString() + TEXT("/") + Near->Level.ToString())) {   if (P) P->Say(DSW(B03DFE56)); return; }

			static const int32 OfStone[5] = { 0, 3, 2, 4, 1 }; Step = Near->bMenu && (int32)Near->Stone < 5 && DsPage::OpenTravel(PC, OfStone[(int32)Near->Stone], true) ? EStep::Menu : EStep::Leave; Fade = 0;
			if (P) { P->bMenu = true; if (Step == EStep::Leave && P->HasClip(6220)) P->Do(P->HasClip(8283) ? 8283 : 6220, 0.15f); else P->Play(0, 0.1f, true); }
			if (Step == EStep::Leave) Since = 0;
		}
		return;
	}

	Fade = FMath::FInterpTo(Fade, 1.f, Dt, Step == EStep::Menu ? 10.f : 2.5f);

	if (Step == EStep::Menu)
	{

		if (DsPage::IsOpen()) return;
		if (DsPage::Chosen() && !bNo) { GoPlace = DsPage::Place(); Step = EStep::Leave; Fade = 0.5f; Since = 0; if (P && P->HasClip(6220)) P->Do(P->HasClip(8283) ? 8283 : 6220, 0.15f); }
		else { Step = EStep::Walk; Fade = 0; if (P) P->bMenu = false; }
		return;
	}

	DsFogPage::Draw(Canvas, FMath::Clamp((Since - 2.65f) / 0.35f, 0.f, 1.f)); static bool bHum = false; if (Since <= Dt * 1.5f) bHum = false; if (!bHum && Since > 0) { bHum = true; DsSound::Ui(this, TEXT("sys_loading_fog_transition")); Hum = DsSound::Ui(this, TEXT("sys_loading_fog_transition_lp")); }
	if (Since > 3.1f && At)
	{
		Since = -1000;
		const FString CurMap = Ds::MapName(GetWorld());
		if (At->Level.ToString() == CurMap)
		{

			ADsMode::Land(P, At->Arrive); if (P) P->bMenu = false; Step = EStep::Walk; Fade = 0; bArmed = false; At = nullptr; return;
		}
		else
		{

			const FName To = GoPlace >= 0 ? ADsMode::PlaceLevel(GoPlace) : At->Level; ADsMode::ArriveAt = GoPlace >= 0 ? ADsMode::PlaceArrive(GoPlace) : At->Arrive; GoPlace = -1;
			DsAgain::Rested(this); UGameplayStatics::OpenLevel(this, To, true, TEXT("?Game=/Script/NexusUE.DsMode"));
		}
	}
}

void ADsHud::Shots(ADsPlayer* P, float Dt)
{
	const bool bTut = Ds::MapName(GetWorld()) == TEXT("Tutorial");
	static const TCHAR* TutN[] = { TEXT("t_name"), TEXT("t_start"), TEXT("t_prompt"), TEXT("t_read"), TEXT("t_read2"), TEXT("t_way"), TEXT("t_way2"), TEXT("t_hall"), TEXT("t_fog"), TEXT("t_bossfog"), TEXT("t_boss"), TEXT("t_boss2"), TEXT("t_vanquished"), TEXT("t_wayon"), TEXT("t_died") };
	static const TCHAR* HubN[] = { TEXT("h_hud"), TEXT("h_finds"), TEXT("h_hurt"), TEXT("h_two"), TEXT("h_body"), TEXT("h_died") };

	static const bool bFight = FParse::Param(FCommandLine::Get(), TEXT("Fight")); if (bFight)
	{
		static float T = 0, LogT = 0, PicT = 0; static int32 Who = -1, Pic = 0; static TArray<TWeakObjectPtr<ADsEnemy>> List; T += Dt; P->Hp = P->HpMax; P->Reading = 0; if (GetWorld()->GetTimeSeconds() < 5) return;
		if (Who < 0) { TSet<int32> Kinds; for (TActorIterator<ADsEnemy> It(GetWorld()); It; ++It) if (It->Info && !It->bDead && It->Team != P->Team && !Kinds.Contains(It->Info->Goal * 10 + (It->bBoss ? 1 : 0))) { Kinds.Add(It->Info->Goal * 10 + (It->bBoss ? 1 : 0)); if (It->bBoss) List.Insert(*It, 0); else List.Add(*It); } T = 999; }
		ADsEnemy* E = Who >= 0 && List.IsValidIndex(Who) ? List[Who].Get() : nullptr;
		if (T > (E && E->bBoss ? 50.f : 14.f))
		{
			T = 0; PicT = 0; ++Who; if (Who >= List.Num() || Who > 14) { FPlatformMisc::RequestExit(false); return; } E = List[Who].Get(); if (!E) return;
			if (E->bBoss) for (TActorIterator<ADsFog> It(GetWorld()); It; ++It) if (It->bStay) { It->bPassed = true; It->T = -1; }
			P->GetCharacterMovement()->StopMovementImmediately(); const float Off = E->bBoss ? 900 : 500; P->SetActorLocation(E->GetActorLocation() + E->GetActorForwardVector() * Off + FVector(0, 0, 60), false, nullptr, ETeleportType::TeleportPhysics);
			UE_LOG(LogTemp, Display, TEXT("Ds: FIGHT %s goal %d boss %d"), *E->Chr, E->Info->Goal, E->bBoss);
		}
		if (!E) return; const FVector D = E->GetActorLocation() - P->GetActorLocation(); PlayerOwner->SetControlRotation(FRotator(-8, D.Rotation().Yaw, 0));
		if ((LogT += Dt) > 0.5f) { LogT = 0; UE_LOG(LogTemp, Display, TEXT("Ds: fight %.1f dist %.1f move %d %.2f busy %d goals %d first %d alert %d yaw %.0f at %s"), T, D.Size() / 100, E->Cur, E->Now(), E->Busy(), E->Goals.Num(), E->Goals.Num() ? E->Goals[0].Id : -1, E->bAlert, E->GetActorRotation().Yaw, *E->GetActorLocation().ToCompactString()); }
		if ((PicT += Dt) > (E->bBoss ? 2.5f : 3.5f)) { PicT = 0; FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("MenuShots") / FString::Printf(TEXT("f_%02d.png"), Pic++), true, false); }
		return;
	}
	const int32 Num = bTut ? UE_ARRAY_COUNT(TutN) : UE_ARRAY_COUNT(HubN), Was = ShotNo / 2; if (Was < 12) { P->Hp = FMath::Max(P->Hp, P->HpMax * 0.6f); }
	const float Wait = ShotNo < 0 ? 5.f : ShotNo % 2 ? 0.3f : Was == 12 && bTut ? 5.f : Was == 13 && bTut ? 8.f : (Was == 14 && bTut) || (Was == 5 && !bTut) ? 4.f : 2.f; if ((ShotAt += Dt) < Wait) return; ShotAt = 0; ++ShotNo; const int32 I = ShotNo / 2;
	if (I >= Num) { FPlatformMisc::RequestExit(false); return; }
	if (bTut) for (TActorIterator<ADsEnemy> It(GetWorld()); It; ++It) if (It->bBoss) UE_LOG(LogTemp, Display, TEXT("Ds: boss at %s move %d %.2f goals %d first %d alert %d"), *It->GetActorLocation().ToString(), It->Cur, It->Now(), It->Goals.Num(), It->Goals.Num() ? It->Goals[0].Id : -1, It->bAlert);
	if (ShotNo % 2) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("MenuShots") / (bTut ? TutN[I] : HubN[I]) + TEXT(".png"), true, false); return; }
	auto To = [&](const FVector& At, float Yaw) { P->Reading = 0; P->GetCharacterMovement()->StopMovementImmediately(); FVector Pt = At; FHitResult Hr; FCollisionQueryParams Qp; Qp.AddIgnoredActor(P); if (GetWorld()->LineTraceSingleByChannel(Hr, At + FVector(0, 0, 180), At - FVector(0, 0, 600), ECC_WorldStatic, Qp)) Pt = Hr.Location + FVector(0, 0, 96); UE_LOG(LogTemp, Display, TEXT("Ds: tour to %s floor %s %s"), *At.ToString(), *Pt.ToString(), Hr.GetActor() ? *Hr.GetActor()->GetActorNameOrLabel() : TEXT("none")); P->SetActorLocation(Pt); P->SetActorRotation(FRotator(0, Yaw, 0)); PlayerOwner->SetControlRotation(FRotator(-12, Yaw, 0)); };
	auto Boss = [this]() -> ADsEnemy* { for (TActorIterator<ADsEnemy> It(GetWorld()); It; ++It) if (It->bBoss) return *It; return nullptr; }; auto Gate = [this](bool bStay) -> ADsFog* { for (TActorIterator<ADsFog> It(GetWorld()); It; ++It) if (It->bStay == bStay) return *It; return nullptr; };
	if (bTut) switch (I)
	{
	case 2: To(FVector(-18282 - 90, -8776 - 40, 0), 30); break; case 3: P->Reading = 9000; break; case 4: To(FVector(2335 - 60, 445, 100), 0); P->Reading = 9033; break;
	case 5: To(FVector(-16597, -7231, 30), 45); break; case 6: To(FVector(-13437, -4055, 60), 45); break; case 7: To(FVector(-2923, -1787, 100), 45); break;
	case 8: To(FVector(-315 - 330, -3449, 1225), 0); break; case 9: To(FVector(-1, -8133 + 420, 1815), -90); break;
	case 10: if (ADsFog* F = Gate(true)) { F->bPassed = true; F->T = -1; } To(FVector(-1, -8133 - 760, 1940), -90); break;
	case 12: if (ADsEnemy* B = Boss()) { B->Hp = 0; B->Die(P); } break; case 13: To(FVector(-10, -10093 + 420, 1990), -90); break; case 14: P->Hp = 0; P->Die(nullptr); break; default: break;
	}
	else switch (I)
	{
	case 1: P->Finds.Add({ DsWeapon, 20200, 1, 5 }); P->Finds.Add({ DsGoods, 1000, 3, 5 }); break; case 2: P->Hp = P->HpMax * 0.45f; P->Stam = P->StamMax * 0.3f; P->Mp = 10; Ds::Save.Souls += 5230; break;
	case 3: P->Say(DSW(B03DFE56)); break; case 4: P->Big = TEXT("bodyrestored"); P->BigFor = 6; break; case 5: P->Hp = 0; P->Die(nullptr); break; default: break;
	}
}

void ADsHud::DrawHUD()
{
	Super::DrawHUD(); DsOpt::MotionBlur(GetWorld());
	APlayerController* PC = GetOwningPlayerController(); if (!Canvas || !PC) return;
	DsOpt::Fps(Canvas);
	const float Dt = GetWorld()->GetDeltaSeconds(), W = Canvas->SizeX, H = Canvas->SizeY;
	const float M = FMath::Min((float)W, H * 16.f / 9.f), N = M * 9.f / 16.f;
	const float L = (W - M) / 2, T = (H - N) / 2;
	const float S = W / 1920.f;
	Since += Dt;

	if (!PauseMenu) { PauseMenu = NewObject<UDsMenu>(this); DsOpt::Load(); UDsMenu::Art = PauseMenu; }
	if (!PauseMenu->Begin(Canvas, PC)) return;
	if (DsMovie::Draw(PauseMenu, Canvas, PC)) return;
	ADsPlayer* P = Cast<ADsPlayer>(PC->GetPawn());

	static uint64 FilmAt = 0; if (const float Dk = ADsFilm::Dark(GetWorld()); Dk >= 0) { FilmAt = GFrameCounter; if (Dk > 0) Rect(Canvas, 0, 0, W, H, FLinearColor(0, 0, 0, Dk)); if (const float Fg = DsFogPage::Left(); Fg > 0) DsFogPage::Draw(Canvas, Fg); PauseMenu->Subtitle(ADsFilm::Said(GetWorld()).Replace(TEXT("|"), TEXT(" ")), false, 1); return; }

	DrawTravel(Dt, W, H, M, N, L, T);

	const float ST = P ? P->Here : 0;
	if (DsFogPage::Force > 0) DsFogPage::Draw(Canvas, DsFogPage::Force);
	if (const float Fg = DsFogPage::Left(); Fg > 0) { DsFogPage::Draw(Canvas, Fg); if (Fg < 1 && Hum) { DsSound::Stop(this, Hum, 1); Hum = 0; } }
	else if (const float Ri = DsFogPage::Up(); Ri > 0) { DsFogPage::Draw(Canvas, Ri); if (!Hum) { DsSound::Ui(this, TEXT("sys_loading_fog_transition")); Hum = DsSound::Ui(this, TEXT("sys_loading_fog_transition_lp")); } }
	if (P && P->bComing) P->bMenu = bFresh = true; else if (P && bFresh) { bFresh = false; P->bMenu = false; }

	if (!P) return; static const bool bShots = FParse::Param(FCommandLine::Get(), TEXT("HudShots")); if (bShots) Shots(P, Dt);

	if (!UDsMenu::Typing() && (DsBind::Hit(PC, DsBind::EAct::Menu) || PC->WasInputKeyJustPressed(EKeys::Gamepad_Special_Right)))
		if (Step == EStep::Walk && !(P && P->bComing) && !DsPage::IsOpen() && (PauseMenu->bOpen || !P->bMenu)   && GFrameCounter > FilmAt + 1  ) PauseMenu->Toggle(P);

	if (PauseMenu->bOpen && ADsTalk::Busy(GetWorld())) { if (DsPage::IsOpen()) { UDsMenu::DropPend(); PauseMenu->bOpen = false; } else PauseMenu->Toggle(P); P->bMenu = true; }
	PauseMenu->Draw(Canvas, W, H, Dt, P);

	DsScope::Draw(P, Canvas);

	if (Step == EStep::Walk && !P->bMenu && DsOpt::bHud) DrawGameHud(P, Dt, W, H, S);

	if (Step == EStep::Walk && P->DeadFor <= 0) ADsTalk::Draw(PauseMenu, Canvas, PC, Dt);

	if (!P->bMenu && DsOpt::bHud) DsOnline::Draw(PauseMenu, Canvas, P, Dt);

	if (DsOpt::bHudEnemy && !P->bMenu)
	{
		const ADsEvents* Ev = ADsEvents::Of(GetWorld()); if (Ev && Ev->Gauge > 10000) if (const ADsFighter* Fo = Ev->Who(Ev->Gauge); Fo && Fo != P && !Fo->Fallen(1.f)) PauseMenu->Boss(Ev->GaugeNames.FindRef(Ev->Gauge), Fo->Hp / FMath::Max(1.f, Fo->HpMax), Fo->ShownHp / FMath::Max(1.f, Fo->HpMax), 0);
		for (TActorIterator<ADsEnemy> It(GetWorld()); It; ++It) if (It->bBoss && !It->Fallen(1.f))
		{
			if (!Ev) { if (It->bAlert || It->Hp < It->HpMax) { DrawBossBar(*It, Dt, W, H, S, 0); break; } }
			else if (It->Ent && (Ev->Gauge == It->Ent || Ev->Gauge2 == It->Ent)) DrawBossBar(*It, Dt, W, H, S, Ev->Gauge == It->Ent ? 0 : 1);
		}
	}

	DrawFinds(P, Dt, W, H, S);

	{
		static FString Area, AreaShow; static float AreaT = -100, NextLook = 0; static int32 AreaOf = -1; const float Now = GetWorld()->GetTimeSeconds();
		if (AreaOf != DsAgain::Visit()) { AreaOf = DsAgain::Visit(); Area.Reset(); AreaT = -100; NextLook = 0; }
		if (!P->bMenu && Now >= NextLook)
		{
			NextLook = Now + 0.5f; FHitResult Hr; FCollisionQueryParams Q; Q.AddIgnoredActor(P); const FVector Foot = P->GetActorLocation();
			if (GetWorld()->LineTraceSingleByChannel(Hr, Foot, Foot - FVector(0, 0, 400), ECC_Visibility, Q)) if (const UStaticMeshComponent* Sm = Cast<UStaticMeshComponent>(Hr.GetComponent())) if (Sm->GetStaticMesh())
			{
				const FString Mn = Sm->GetStaticMesh()->GetName(); FString Part; if (Mn.Len() >= 6 && Mn[0] == 'm' && FChar::IsDigit(Mn[1]) && FChar::IsDigit(Mn[2]) && Mn[3] == '_' && FChar::IsDigit(Mn[4]) && FChar::IsDigit(Mn[5])) Part = Mn.Left(6);
				const FString Nm = Part == TEXT("m08_00") ? DSW(6EC8D8E8) : Part == TEXT("m08_01") ? DSW(74CB20F1) : Part == TEXT("m08_02") ? DSW(7ACD68FA) : Part == TEXT("m02_00") ? DSW(D610C279) : Part == TEXT("m01_00") ? DSW(75798B88) : TEXT("");
				if (!Nm.IsEmpty() && Nm != Area) { if (!Area.IsEmpty() && ST > 9.f) { AreaShow = Nm; AreaT = Now; UE_LOG(LogTemp, Display, TEXT("Ds: area %s (%s)"), *DsWords::Of(Nm), *Part); } Area = Nm; }
			}
		}
		const float Ta = Now - AreaT; if (!P->bMenu && Ta >= 0 && Ta < 6.f) PauseMenu->Place(TEXT(""), AreaShow, FMath::Min3(Ta / 1.2f, 1.f, (6 - Ta) / 1.5f));
	}

	if (!P->bMenu && ST > 3.f && ST < 9.f) { static FString World, Name; static int32 Of = -1; if (Of != DsAgain::Visit()) { Of = DsAgain::Visit(); ADsMode::Names(GetWorld(), World, Name); } if (!Name.IsEmpty()) PauseMenu->Place(World, Name, FMath::Min3((ST - 3) / 1.2f, 1.f, (9 - ST) / 1.5f)); }

	Canvas->Canvas->PushRelativeTransform(FScaleMatrix(FVector(M / 1920, M / 1920, 1)) * FTranslationMatrix(FVector(L, T, 0))); PauseMenu->Zoom = M / 1920;
	for (TActorIterator<ADsSmith> It(GetWorld()); It; ++It) It->DrawSmith(Canvas, 1920, 1080, Dt);
	for (TActorIterator<ADsMaiden> It(GetWorld()); It; ++It) It->DrawMaiden(Canvas, 1920, 1080, Dt);
	for (TActorIterator<ADsThomas> It(GetWorld()); It; ++It) It->DrawThomas(Canvas, 1920, 1080, Dt);
	Canvas->Canvas->PopTransform(); PauseMenu->Zoom = 1;

	if (P->DeadFor > 0) DsPage::Close(); else DsPage::Draw(Canvas, PC, Dt);
	DsStatue::Tick(PC, Dt);

	DrawDeath(P, Dt, W, H);

	DrawBossVanquished(Dt, W, H);
}
