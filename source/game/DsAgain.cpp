#include "DsAgain.h"
#include "DsGuest.h"
#include "DsOnline.h"
#include "DsPrint.h"
#include "Animation/SkeletalMeshActor.h"
#include "AudioDevice.h"
#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/MeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "DsBreak.h"
#include "DsCleanLevel.h"
#include "DsData.h"
#include "DsEvents.h"
#include "DsField.h"
#include "DsFilm.h"
#include "DsFogPage.h"
#include "DsFx.h"
#include "DsFxQuads.h"
#include "DsLook.h"
#include "DsMagic.h"
#include "DsPages.h"
#include "DsPeople.h"
#include "DsPillar.h"
#include "DsPlayer.h"
#include "DsScene.h"
#include "DsSound.h"
#include "DsTravel.h"
#include "DsWorld.h"
#include "Engine/DecalActor.h"
#include "Engine/Engine.h"
#include "Engine/Light.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/Volume.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMemory.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "TimerManager.h"
#include "UnrealClient.h"

static bool DsLevels(const AActor* A) { return A->HasAnyFlags(RF_WasLoaded) || DsCleanLevel::Of(A); }

namespace DsAgain
{

	struct FWords { int32 Id = 0; FTransform At; };
	struct FSnap { TWeakObjectPtr<UWorld> W; int32 Levels = 0, Pieces = 0; FString No; TSet<TObjectKey<AActor>> Made; TMap<TObjectKey<AActor>, uint8> Odd; TArray<FWords> Words; }; static FSnap Snap;

	struct FWay { int32 Step = 0, Pics = 0; double Asked = 0, Turned = 0,   Took = 0; }; static FWay Way;
	static int32 Nr = 0;   static double From = -1;

	static uint8 StateOf(const AActor* A) { return (A->IsHidden() ? 1 : 0) | (A->GetActorEnableCollision() ? 0 : 2); }
	static FTSTicker::FDelegateHandle Beat; static bool Tick(float); static void Census(UWorld* W);

	static void Still(UWorld* W, bool b) { const APlayerController* C = W->GetFirstPlayerController(); if (AWorldSettings* S = W->GetWorldSettings()) S->SetPauserPlayerState(b && C ? C->PlayerState.Get() : nullptr); }
}

int32 DsAgain::Visit() { return Nr; }
bool DsAgain::Going() { return Way.Step > 0; }
bool DsAgain::First(const UWorld* W) { return From < 0 || Snap.W.Get() != W; }
float DsAgain::Age(const UWorld* W) { return !W ? 0.f : float(First(W) ? W->GetTimeSeconds() : W->GetTimeSeconds() - From + 0.51);   }

void DsAgain::Remember(UWorld* W)
{
	Snap = FSnap(); Way = FWay(); From = -1; ++Nr; if (!W) return; Snap.W = W; Snap.Levels = W->GetNumLevels(); const double T0 = FPlatformTime::Seconds(); TMap<FString, int32> Mod;
	for (ULevel* L : W->GetLevels()) if (L) for (AActor* A : L->Actors) if (IsValid(A))
	{
		if (DsLevels(A))
		{
			++Snap.Pieces; if (const uint8 S = StateOf(A)) Snap.Odd.Add(A, S);

			if (A->GetClass()->GetOutermost()->GetFName() == TEXT("/Script/NexusUE")) { ++Mod.FindOrAdd(A->GetClass()->GetName()); if (A->IsA<ADsFog>()) Snap.No = TEXT("the level holds a fog door of its own"); }
			continue;
		}
		if (const ADsMessage* M = Cast<ADsMessage>(A)) { if (M->Id < 100000000) Snap.Words.Add({ M->Id, M->GetActorTransform() }); continue; }
		if (A->IsA<APawn>() || A->IsA<AHUD>() || A->IsA<APlayerStart>()) continue; Snap.Made.Add(A);
	}
	FString T; for (const auto& P : Mod) T += FString::Printf(TEXT(", %d %s of its own"), P.Value, *P.Key);
	UE_LOG(LogTemp, Display, TEXT("Ds: the start of %s is remembered: %d pieces in %d levels (%d of them hidden or not solid), %d things made with it, %d writings%s, %.0f ms"), *Ds::MapName(W), Snap.Pieces, Snap.Levels, Snap.Odd.Num(), Snap.Made.Num(), Snap.Words.Num(), *T, (FPlatformTime::Seconds() - T0) * 1000);
}

void DsAgain::Keep(const AActor* A) { if (!A || !DsLevels(A) || Snap.W.Get() != A->GetWorld()) return; if (const uint8 S = StateOf(A)) Snap.Odd.Add(A, S); else Snap.Odd.Remove(A); }

static TAutoConsoleVariable<int32> DsAgainFull(TEXT("ds.FullRespawn"), 0, TEXT("1 = after a death, and for a journey inside the same world, the level is loaded anew (the way of before 22 Dec; also -FullRespawn)"));

static FString DsAgainNo(UWorld* W, FName Map)
{
	using namespace DsAgain; static const bool bFull = FParse::Param(FCommandLine::Get(), TEXT("FullRespawn")); if (Ds::MapName(W) != Map.ToString()) return TEXT("another world"); if (bFull || DsAgainFull.GetValueOnGameThread() != 0) return TEXT("-FullRespawn");
	if (Map == TEXT("Nexus")) return TEXT("the Nexus is always loaded");
	if (Snap.W.Get() != W) return TEXT("its start is not remembered"); if (!Snap.No.IsEmpty()) return Snap.No; if (W->GetNumLevels() != Snap.Levels) return FString::Printf(TEXT("%d levels now, %d at its start"), W->GetNumLevels(), Snap.Levels);
	if (DsFogPage::Building()) return TEXT("the shaders are being built"); if (!W->GetAuthGameMode<ADsMode>() || !W->GetFirstPlayerController()) return TEXT("no game mode or no player"); if (!TActorIterator<ADsWorld>(W)) return TEXT("nobody there to set it out");
	const FWorldContext* C = GEngine ? GEngine->GetWorldContextFromWorld(W) : nullptr; if (!C || !C->TravelURL.IsEmpty()) return TEXT("a journey is under way"); return FString();
}

static bool DsAgainOurs(const AActor* A)
{
	const UClass* C = A->GetClass(); if (A->IsA<AHUD>() || A->IsA<AGameModeBase>() || A->IsA<AController>() || A->IsA<ADsFxQuads>() || A->IsA<ADsWorld>()) return false;
	if (C->GetOutermost()->GetFName() == TEXT("/Script/NexusUE")) return true;
	return C == AActor::StaticClass() || C == AStaticMeshActor::StaticClass() || C == ASkeletalMeshActor::StaticClass() || C == ADecalActor::StaticClass() || C == ACameraActor::StaticClass() || C == APlayerStart::StaticClass() || A->IsA<ALight>();
}

void DsAgain::Rested(const UObject* In)
{
	const UWorld* W = In ? In->GetWorld() : nullptr; const APlayerController* C = W ? W->GetFirstPlayerController() : nullptr; if (ADsPlayer* P = C ? Cast<ADsPlayer>(C->GetPawn()) : nullptr; P && !P->bDead) { UE_LOG(LogTemp, Display, TEXT("Ds: a journey: life %.0f of %.0f, magic %.0f, all of it back"), P->Hp, P->HpMax, P->Mp); P->Hp = P->HpMax; P->Mp = Ds::MaxMp(); P->Stam = P->StamMax; DsMagic::Cure(P, true, true); }
	Ds::Save.Hp = -1; Ds::Save.Mp = -1;
}

void DsAgain::Open(const UObject* In, FName Map)
{
	if (!DsOnline::Away()) DsOnline::Leaving(In ? In->GetWorld() : nullptr); Rested(In);
	UWorld* W = In ? In->GetWorld() : nullptr; if (!W) return; if (Way.Step > 0 && Way.Step < 3 && Snap.W.Get() == W) return; const FString No = DsAgainNo(W, Map);
	if (!No.IsEmpty()) { UE_LOG(LogTemp, Display, TEXT("Ds: to %s by loading it (%s)"), *Map.ToString(), *No); UGameplayStatics::OpenLevel(In, Map, true, TEXT("?Game=/Script/NexusUE.DsMode")); return; }
	UE_LOG(LogTemp, Display, TEXT("Ds: to %s again at %s, without loading it"), *Map.ToString(), *ADsMode::ArriveAt.ToString());

	for (ULevel* L : W->GetLevels()) if (L) for (AActor* A : L->Actors) if (IsValid(A) && !DsLevels(A) && !Snap.Made.Contains(A) && DsAgainOurs(A)) A->SetActorTickEnabled(false);
	if (ADsPlayer* P = Cast<ADsPlayer>(W->GetFirstPlayerController()->GetPawn())) { P->bComing = true; P->Finds.Reset(); P->BigFor = 0; }
	DsFogPage::Arrive(); Way = FWay(); Way.Step = 1; Way.Asked = FPlatformTime::Seconds(); if (!Beat.IsValid()) Beat = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&DsAgain::Tick));
}

static void DsAgainTurn(UWorld* W)
{
	using namespace DsAgain; const double T0 = FPlatformTime::Seconds(); APlayerController* PC = W->GetFirstPlayerController(); ADsMode* Gm = W->GetAuthGameMode<ADsMode>(); if (!PC || !Gm) return;

	for (TActorIterator<ADsFilm> I(W); I; ++I) I->Destroy(); DsPage::Close();
	if (UDsMagic* M = UDsMagic::Of(PC)) { for (auto& B : M->Bodies) for (UDsMagic::FLast& L : B.Value.L) M->Hide(L); M->Bodies.Empty(); M->Volleys.Reset(); for (auto& X : M->Going.Fx) ADsField::End(PC, X.Key); M->Going = UDsMagic::FGoing(); }
	PC->UnPossess();
	TArray<AActor*> L; for (ULevel* Lv : W->GetLevels()) if (Lv) for (AActor* A : Lv->Actors) if (IsValid(A) && !DsLevels(A) && !Snap.Made.Contains(A)) L.Add(A);
	auto Rank = [](const AActor* A) { return A->IsA<ADsEvents>() ? 0 : A->IsA<ADsBreak>() ? 1 : A->IsA<ADsTalk>() ? 2 : 3; }; L.StableSort([&Rank](const AActor& A, const AActor& B) { return Rank(&A) < Rank(&B); });
	int32 Gone = 0; TMap<FString, int32> Left; for (AActor* A : L) if (IsValid(A)) { if (DsAgainOurs(A)) { A->Destroy(); ++Gone; } else if (!A->IsA<AController>() && !A->IsA<AHUD>() && !A->IsA<AVolume>()) ++Left.FindOrAdd(A->GetClass()->GetName()); }
	const double T1 = FPlatformTime::Seconds();

	for (TActorIterator<ADsScene> I(W); I; ++I) I->Anew(); for (TActorIterator<ADsField> I(W); I; ++I) I->Anew(); for (TActorIterator<ADsLook> I(W); I; ++I) I->Anew(); if (UDsEar* E = UDsEar::Of(PC)) E->Anew(); if (UDsPillars* Pl = W->GetSubsystem<UDsPillars>()) Pl->Anew();
	if (FAudioDevice* A = W->GetAudioDeviceRaw()) A->Flush(W);
	const double T2 = FPlatformTime::Seconds();
	int32 Back = 0; for (ULevel* Lv : W->GetLevels()) if (Lv) for (AActor* A : Lv->Actors) if (IsValid(A) && DsLevels(A))
	{
		const uint8* K = Snap.Odd.Find(A); const uint8 Want = K ? *K : 0, Is = StateOf(A); if (Want == Is) continue; ++Back;
		if ((Want ^ Is) & 1) A->SetActorHiddenInGame((Want & 1) != 0); if ((Want ^ Is) & 2) A->SetActorEnableCollision((Want & 2) == 0);
	}
	const double T3 = FPlatformTime::Seconds(); FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (const FWords& M : Snap.Words) if (ADsMessage* A = W->SpawnActor<ADsMessage>(M.At.GetLocation(), M.At.Rotator(), Sp)) { A->Init(M.Id); A->SetActorTransform(M.At);   }
	if (APlayerCameraManager* Cm = PC->PlayerCameraManager) { Cm->StopCameraFade(); Cm->StopAllCameraShakes(true); Cm->SetGameCameraCutThisFrame(); }
	PC->HiddenActors.Empty(); PC->FlushPressedKeys(); PC->bShowMouseCursor = false; PC->SetInputMode(FInputModeGameOnly());   PC->ClearAudioListenerOverride(); PC->StartSpot = nullptr;
	++Nr; From = W->GetTimeSeconds(); Ds::Arrived(); for (TActorIterator<ADsWorld> I(W); I; ++I) I->Anew();
	W->SpawnActor<ADsAmbience>(FVector::ZeroVector, FRotator::ZeroRotator, Sp); PC->ClientSetHUD(Gm->HUDClass); Gm->RestartPlayer(PC);
	FString T; for (const auto& P : Left) T += FString::Printf(TEXT(", %d %s left alone"), P.Value, *P.Key); const APawn* P = PC->GetPawn();
	int32 Miss = 0; for (const TObjectKey<AActor>& K : Snap.Made) Miss += !IsValid(K.ResolveObjectPtr()); if (Miss) T += FString::Printf(TEXT(", %d things made with the level are missing"), Miss);
	UE_LOG(LogTemp, Display, TEXT("Ds: again in %s: %d things of the last visit gone (%.0f ms), effects and sounds silent (%.0f ms), %d pieces of the level as they were (%.0f ms), player at %s (%.0f ms)%s"), *Ds::MapName(W), Gone, (T1 - T0) * 1000, (T2 - T1) * 1000, Back, (T3 - T2) * 1000, P ? *P->GetActorLocation().ToCompactString() : TEXT("nowhere"), (FPlatformTime::Seconds() - T3) * 1000, *T);
}

void DsAgain::Laid(UWorld* W, const FString& Told)
{
	UE_LOG(LogTemp, Display, TEXT("Ds: visit %d of %s (%s) set out:%s"), Nr, *Ds::MapName(W), First(W) ? TEXT("loaded") : TEXT("quick"), *Told);
	if (Way.Step == 2) { Still(W, false); DsFogPage::Hold(); GEngine->ForceGarbageCollection(true);   Way.Step = 3; }
	static const bool bTest = FParse::Param(FCommandLine::Get(), TEXT("Census")); if (!bTest) return; TWeakObjectPtr<UWorld> Ww = W; const int32 Of = Nr;
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Ww, Of](float) { UWorld* W2 = Ww.Get(); if (!W2 || W2->bIsTearingDown || Nr != Of) return false; if (Age(W2) < 6.f || W2->IsPaused()) return true;   Census(W2); return false; }));
}

static void DsAgainPic(int32 Nr, const TCHAR* Name)
{
	static const bool b = FParse::Param(FCommandLine::Get(), TEXT("AgainShots")); static TSet<FString> Had; if (!b) return; const FString F = FString::Printf(TEXT("way%d_%s"), Nr, Name); if (Had.Contains(F)) return;
	Had.Add(F); FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Tour") / F + TEXT(".png"), true, false);
}

bool DsAgain::Tick(float)
{
	UWorld* W = Snap.W.Get(); if (!Way.Step || !W || W->bIsTearingDown) { Way = FWay(); Beat.Reset(); return false; }
	if (Way.Step == 1 && Way.Pics == 1) DsAgainPic(Nr + 1, TEXT("1_fog")); if (Way.Step == 2 && Way.Pics == 5) DsAgainPic(Nr, TEXT("2_setting_out")); if (Way.Step == 3) { const float Q = DsFogPage::Left(); DsAgainPic(Nr, Q >= 1 ? TEXT("3_set_out") : Q > 0.6f ? TEXT("4_lifting") : Q > 0.2f ? TEXT("5_lifting") : TEXT("6_lifted")); }
	if (Way.Step == 1) { if (++Way.Pics < 3) return true;   Way.Turned = FPlatformTime::Seconds(); DsAgainTurn(W); Still(W, true); Way.Step = 2; DsAgainPic(Nr, TEXT("1_turned")); return true; }
	if (Way.Step == 2) { DsFogPage::Hold(); ++Way.Pics;   const double T0 = FPlatformTime::Seconds(), Slice = FMath::Clamp(FApp::GetDeltaTime() - Way.Took, 0.03, 0.15); for (TActorIterator<ADsWorld> I(W); I; ++I) { I->SetOut(Slice); Way.Took = FPlatformTime::Seconds() - T0; return true; } Still(W, false); Way.Step = 3; return true; }
	if (Way.Step == 3 && DsFogPage::Left() <= 0)
	{
		const double T = FPlatformTime::Seconds(); const FPlatformMemoryStats M = FPlatformMemory::GetStats();
		UE_LOG(LogTemp, Display, TEXT("Ds: back in play %.1f s after leaving (the turn after %.2f s, set out in %d pictures); %d objects, %.0f MB in memory"), T - Way.Asked, Way.Turned - Way.Asked, Way.Pics - 3, GUObjectArray.GetObjectArrayNumMinusAvailable(), M.UsedPhysical / 1048576.0); Way = FWay(); Beat.Reset(); return false;
	}
	return true;
}

void ADsField::Anew()
{
	for (auto& P : Lives) for (const auto& Q : P.Value.Lamps) if (UPointLightComponent* C = Q.Key.Get()) C->DestroyComponent(); Lives.Empty();
	int32 Own = 0; while (Own < Spots.Num() && Spots[Own].Door < 0 && (Spots[Own].Live == 0 || Spots[Own].Live <= -2)) { Spots[Own].Since = -1e9; Spots[Own++].Live = 0; }
	for (int32 i = Own; i < Spots.Num(); ++i) { if (UDsQuads* C = Spots[i].C.Get()) C->DestroyComponent(); if (UInstancedStaticMeshComponent* C = Spots[i].Im.Get()) C->DestroyComponent(); } Spots.SetNum(Own); Doors.Reset();
	for (const FMark& M : Marks) if (UDecalComponent* C = M.C.Get()) C->DestroyComponent(); Marks.Reset(); for (const FBlade& X : Blades) if (UProceduralMeshComponent* C = X.C.Get()) C->DestroyComponent(); Blades.Reset();
	DsPrint::Clear();
	for (TActorIterator<AActor> It(GetWorld()); It; ++It) if (It->ActorHasTag(TEXT("shed"))) It->Destroy();
	Due.Reset();   Todo.Reset(); Drawn.Reset(); Roofs.Reset();
}
FString ADsField::Count() const
{
	int32 Own = 0, Hushed = 0, Door = 0, Live = 0, Free = 0; for (const FSpot& S : Spots) if (S.Door >= 0) ++Door; else if (S.Live > 0) ++Live; else if (S.Live == -1) ++Free; else { ++Own; Hushed += S.Live == -2; }
	return FString::Printf(TEXT("%d layers of the level (%d hushed), %d of %d doors, %d of %d effects under way (%d places free), %d marks, %d trails"), Own, Hushed, Door, Doors.Num(), Live, Lives.Num(), Free, Marks.Num(), Blades.Num());
}

void ADsScene::Anew()
{
	Dark(); Mouth = FMove(); Ends.Reset(); Burns.Reset(); Watch.Reset(); for (FGround& G : Grounds) G.Nr = 0; for (FBanner& B : Banners) B.bBurnt = false; bHeldOut = false; for (FHeld& H : Held) H.bOn = false;   Looked = -9;
}

void ADsLook::Anew()
{
	MeterN = 0; ExpLin = 0; LastCam = FVector::ZeroVector; PartW.Reset(); for (FFogBox& B : FogBoxes) B.Share = -1;   GiStatic = 100; GiClock = 1;
	Lamps.RemoveAll([](const FLamp& L) { return !L.L.IsValid(); }); Marks.RemoveAll([](const FMark& M) { return !M.L.IsValid(); });
	for (FLamp& L : Lamps) if (!L.bRoomOff && L.Name.StartsWith(TEXT("Spot_portal"))) if (ULocalLightComponent* C = L.L.Get()) C->SetVisibility(true);
	RoomTurn = -1;
	for (auto I = GroupSeen.CreateIterator(); I; ++I) if (!I->ResolveObjectPtr()) I.RemoveCurrent(); for (auto I = GiSeen.CreateIterator(); I; ++I) if (!I->ResolveObjectPtr()) I.RemoveCurrent(); for (auto I = GiKnown.CreateIterator(); I; ++I) if (!I.Key().ResolveObjectPtr()) I.RemoveCurrent();
}

void UDsEar::Anew()
{
	++Visits;
	for (const TSharedPtr<FDsVoice>& V : Voices) Hush(*V, 0); Voices.Reset(); Mixes.Reset(); LastTake.Reset(); Song.Reset(); SongId = 0; Turning.Reset(); if (UWorld* W = GetWorld()) W->GetTimerManager().ClearAllTimersForObject(this);
}

struct FDsPrint { FTransform X; const void* M = nullptr; uint8 State = 0, Solid = 0, Hid = 0; };
static FDsPrint DsPrintOf(const AActor* A)
{
	FDsPrint P; P.X = A->GetActorTransform(); P.State = (A->IsHidden() ? 1 : 0) | (A->GetActorEnableCollision() ? 0 : 2);
	if (const UPrimitiveComponent* C = Cast<UPrimitiveComponent>(A->GetRootComponent())) { P.Solid = (uint8)C->GetCollisionEnabled(); P.Hid = C->bHiddenInGame; P.M = C->GetNumMaterials() ? C->GetMaterial(0) : nullptr; } return P;
}

void DsAgain::Census(UWorld* W)
{
	static TMap<TObjectKey<AActor>, FDsPrint> Was; static TWeakObjectPtr<UWorld> WasOf; const bool bBase = WasOf.Get() != W; if (bBase) { WasOf = W; Was.Empty(); }
	TMap<FString, int32> By; int32 Own = 0, Hid = 0, Soft = 0, Else = 0; TArray<FString> L; auto Add = [&L](const FString& S) { L.Add(S); }; auto V = [](const FVector& P) { return FString::Printf(TEXT("%.0f %.0f %.0f"), P.X, P.Y, P.Z); };
	for (ULevel* Lv : W->GetLevels()) if (Lv) for (AActor* A : Lv->Actors) if (IsValid(A))
	{
		if (DsLevels(A))
		{
			++Own; const FDsPrint P = DsPrintOf(A); Hid += P.State & 1; Soft += P.State >> 1; const FString Name = FPackageName::GetShortName(A->GetOutermost()->GetName()) + TEXT("/") + A->GetName(); if (P.State) Add(FString::Printf(TEXT("piece %s state %d"), *Name, P.State));
			if (bBase) Was.Add(A, P);
			else if (const FDsPrint* Q = Was.Find(A)) { FString D; if (!P.X.Equals(Q->X, 0.01)) D += TEXT(" moved"); if (P.State != Q->State) D += FString::Printf(TEXT(" state %d->%d"), Q->State, P.State); if (P.Solid != Q->Solid) D += FString::Printf(TEXT(" solid %d->%d"), Q->Solid, P.Solid); if (P.Hid != Q->Hid) D += FString::Printf(TEXT(" hidden %d->%d"), Q->Hid, P.Hid); if (P.M != Q->M) D += TEXT(" painted anew"); if (!D.IsEmpty()) { const AStaticMeshActor* Sm = Cast<AStaticMeshActor>(A); ++Else; Add(TEXT("changed ") + Name + D + TEXT(" (") + (Sm && Sm->GetStaticMeshComponent() ? GetNameSafe(Sm->GetStaticMeshComponent()->GetStaticMesh()) : A->GetClass()->GetName()) + TEXT(" at ") + V(P.X.GetLocation()) + TEXT(", first at ") + V(Q->X.GetLocation()) + TEXT(")")); } }
			else { ++Else; Add(TEXT("new ") + Name); }
			continue;
		}
		++By.FindOrAdd(A->GetClass()->GetName());
		if (const ADsEnemy* E = Cast<ADsEnemy>(A)) Add(FString::Printf(TEXT("creature %d %s home %s yaw %.0f life %.0f of %.0f team %d (%d) stay %d dead %d old %d alert %d hidden %d solid %d away %d logic %d boss %d at %s"), E->Ent, *E->Chr, *V(E->HomePos), E->HomeYaw, E->Hp, E->HpMax, E->Team, E->Team0, E->EventStay, E->bDead, E->bOldDead, E->bAlert, E->IsHidden(), E->GetActorEnableCollision(), E->bAway, E->bLogic, E->bBoss, *V(E->GetActorLocation())));
		else if (const ADsObj* O = Cast<ADsObj>(A)) Add(FString::Printf(TEXT("thing %d %s at %s move %d %.1f shown %d solid %d broken %d hidden %d"), O->Id, *O->Model, *V(O->GetActorLocation()), O->Cur, O->T, O->bShown, O->bSolid, O->bBroken, O->IsHidden()));
		else if (const ADsPickup* U = Cast<ADsPickup>(A)) Add(FString::Printf(TEXT("find %s at %s: %d %d x%d and %d more, off %d"), *U->Tag, *V(U->GetActorLocation()), (int32)U->Cat, U->ItemId, U->Num, U->More.Num(), U->bOff));
		else if (const ADsFog* F = Cast<ADsFog>(A)) Add(FString::Printf(TEXT("fog %s script %d stay %d gone %d hidden %d"), *V(F->GetActorLocation()), F->bScript, F->bStay, F->bGone, F->IsHidden()));
		else if (const ADsMessage* M = Cast<ADsMessage>(A)) Add(FString::Printf(TEXT("writing %d at %s"), M->Id, *V(M->GetActorLocation())));
		else if (const ADsPlayer* P = Cast<ADsPlayer>(A)) Add(FString::Printf(TEXT("player life %.0f of %.0f magic %.0f dead %d at %s"), P->Hp, P->HpMax, P->Mp, P->bDead, *V(P->GetActorLocation())));
	}
	for (auto I = Was.CreateIterator(); I; ++I) if (!IsValid(I.Key().ResolveObjectPtr())) { ++Else; Add(TEXT("gone piece")); I.RemoveCurrent(); }
	FString Fx; for (TActorIterator<ADsField> I(W); I; ++I) Fx += I->Count() + TEXT("; "); int32 Gone = 0, Things = 0; if (const ADsBreak* B = ADsBreak::Of(W)) { Things = B->Things.Num(); for (const auto& T : B->Things) Gone += T.bGone; }
	const FDsSave& S = Ds::Save; TArray<int32> Fl; for (int32 F : S.Flags) Fl.Add(F); Fl.Sort(); for (int32 F : Fl) Add(FString::Printf(TEXT("flag %d"), F)); Add(FString::Printf(TEXT("save souls %d stain %d at %s in %s tendency %d (%d) own %d (%d) soul form %d taken %d"), S.Souls, S.StainSouls, *V(S.StainPos), *S.StainMap, S.Tend[0], S.Wait[0], S.Own, S.OwnWait, S.bSoulForm, S.Taken.Num()));
	By.KeySort(TLess<FString>()); FString T; for (const auto& P : By) T += FString::Printf(TEXT(" %s %d"), *P.Key, P.Value); L.Sort(); FFileHelper::SaveStringArrayToFile(L, *(FPaths::ProjectSavedDir() / TEXT("Tour") / FString::Printf(TEXT("state_%d.txt"), Nr)));
	const FPlatformMemoryStats M = FPlatformMemory::GetStats(); UE_LOG(LogTemp, Display, TEXT("Ds: COUNT visit %d (%s):%s"), Nr, First(W) ? TEXT("loaded") : TEXT("quick"), *T);
	UE_LOG(LogTemp, Display, TEXT("Ds: COUNT visit %d: %d pieces of the level, %d hidden, %d not solid, %d not as in the first count; %d of %d breakable things gone; %sflags %d, %d objects, %.0f MB"), Nr, Own, Hid, Soft, Else, Gone, Things, *Fx, S.Flags.Num(), GUObjectArray.GetObjectArrayNumMinusAvailable(), M.UsedPhysical / 1048576.0);
}
