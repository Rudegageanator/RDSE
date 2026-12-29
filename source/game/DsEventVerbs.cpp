#include "DsField.h"
#include "DsGuest.h"
#include "DsOnline.h"
#include "DsOrder.h"
#include "DsMagic.h"
#include "DsMovie.h"
#include "DsEvents.h"
#include "DsStatue.h"
#include "DsBoom.h"
#include "DsSound.h"
#include "DsFilm.h"
#include "DsBreak.h"
#include "DsEnemy.h"
#include "DsFx.h"
#include "DsPlayer.h"
#include "DsHud.h"
#include "DsWorld.h"
#include "DsGive.h"
#include "DsPages.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Misc/PackageName.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/CharacterMovementComponent.h"

typedef const TArray<FDsVal>& FA;
static double N(FA A, int32 I, double D = 0) { return A.IsValidIndex(I) ? A[I].N : D; }
static int32 I(FA A, int32 K, int32 D = 0) { return A.IsValidIndex(K) ? A[K].I() : D; }
static bool B(FA A, int32 K) { return A.IsValidIndex(K) && A[K].N != 0; }
static FString S(FA A, int32 K) { return A.IsValidIndex(K) ? A[K].S : FString(); }
static FString Bone(const FString& Rag) { FString X = Rag; X.RemoveFromStart(TEXT("Ragdoll_")); while (X.Len() && FChar::IsDigit(X[X.Len() - 1])) X.LeftChopInline(1); return X.ToLower(); }
#define VERB(Name) Do.Add(TEXT(Name)) = [this](FA A) -> FDsVal

void DsShowBody(UWorld* W, int32 Ent, bool bShow);
void ADsEvents::Verbs()
{
	auto Same = [this](const TCHAR* New, const TCHAR* Old) { const FDo F = Do.FindChecked(Old); Do.Add(New, F); };

	for (const TCHAR* X : { TEXT("AddFieldInsFilter"), TEXT("SetNoNetSync"), TEXT("SetAlwaysDrawForEvent"), TEXT("SetAlwayEnableBackread_forEvent"), TEXT("SetDisableBackread_forEvent"), TEXT("RequestForceUpdateNetwork"), TEXT("ForceUpdateNextFrame"), TEXT("ForceSetOmissionLevel"),
		TEXT("LockSession"), TEXT("UdsActivityStart"), TEXT("UdsActivityEnd"), TEXT("TelemetryBossStart"), TEXT("TelemetryBossEnd"), TEXT("OnSessionJustIn"), TEXT("OnSessionJustOut"), TEXT("CharacterAllAttachSys"), TEXT("BP_WriteRankingData"), TEXT("BP_SetPendingGlobalQwc"), TEXT("SetColiEnableArray"),
		TEXT("BP_BroadcastEvent"), TEXT("SetMenuBrake"), TEXT("CloseMenu"), TEXT("CloseGenDialog"), TEXT("BP_SetPlayerInBossBattle"), TEXT("SetVelocityParam"), TEXT("SetAngularDampingByPhalanx"), TEXT("SetDoesUpdateByPhalanx"), TEXT("SetPhalanxCollision"), TEXT("SetBaseDmyPolyMoveWait"), TEXT("TempJrChangeBossCollision"),
		TEXT("SetObjEventCollisionFill"), TEXT("OnCheckEzStateMessage"), TEXT("PlayPointSE"), TEXT("StopPointSE"), TEXT("BP_CancelInitialIdleAnim"), TEXT("ChrDisableUpDate"), TEXT("BeginAction"), TEXT("SetKeepCommandIndex"), TEXT("ShowItemErrorDialog"), TEXT("SetBossUnitJrHit") })
		Do.Add(X, [](FA) { return FDsVal(); });
	VERB("ValidSfx") { if (I(A, 0) == 2210 && Veil.IsValid()) Veil->Set(true, true); return FDsVal(); }; VERB("InvalidSfx") { if (I(A, 0) == 2210 && Veil.IsValid()) Veil->Set(false, false); return FDsVal(); };
	VERB("NotNetMessage_begin") { ++NoNet; return FDsVal(); }; VERB("NotNetMessage_end") { NoNet = FMath::Max(0, NoNet - 1); return FDsVal(); };
	VERB("IsClient") { return FDsVal(DsOnline::Guest()); }; VERB("IsSession") { return FDsVal(DsOnline::Session()); }; VERB("IsInParty") { return FDsVal(DsOnline::Session()); }; VERB("IsInParty_FriendMember") { return FDsVal(DsOnline::Blues() > 0); }; VERB("IsWhiteGhost") { return FDsVal(DsOnline::Side() == 1); }; VERB("GetHostPlayerNo") { return FDsVal(0.0); };
	VERB("IsWhiteGhost_NetPlayer") { const ADsGuest* G = Cast<ADsGuest>(DsOnline::Player(GetWorld(), I(A, 0))); return FDsVal(G && G->Side == 1); }; VERB("IsBlackGhost_NetPlayer") { const ADsGuest* G = Cast<ADsGuest>(DsOnline::Player(GetWorld(), I(A, 0))); return FDsVal(G && G->Side > 1); };
	VERB("X_Doping") { const int32 Nb = DsOnline::Guest() ? 0 : FMath::Min(2, DsOnline::Blues()); if (ADsFighter* V = Nb ? Who(I(A, 0)) : nullptr) { const float Mo = Nb == 1 ? 1.5f : 2.f; V->HpMax *= Mo; V->Hp *= Mo; UE_LOG(LogTemp, Display, TEXT("Ds: online: %d has %.1f times its life, %d blue phantoms"), I(A, 0), Mo, Nb); } return FDsVal(); };
	for (const TCHAR* X : { TEXT("IsDbgReLoad"), TEXT("IsBossCollisionByTempJr") }) Do.Add(X, [](FA) { return FDsVal(false); });
	for (const TCHAR* X : { TEXT("GetEventMode"), TEXT("BP_GetAreaId"), TEXT("GetRateItemAcquisitionStatus") }) Do.Add(X, [](FA) { return FDsVal(0.0); });
	VERB("IsSuccessQWC") { const bool b = Ds::Tendency(I(A, 0), MapName); UE_LOG(LogTemp, Display, TEXT("Ds: tendency test %d %s"), I(A, 0), b ? TEXT("yes") : TEXT("no")); return FDsVal(b); };
	VERB("IsLivePlayer") { return FDsVal(!DsOnline::Guest() && !Ds::Save.bSoulForm); };
	VERB("IsGreyGhost") { return FDsVal(!DsOnline::Guest() && Ds::Save.bSoulForm); };
	VERB("RepeatMessage_begin") { ++Repeat; return FDsVal(); };
	VERB("RepeatMessage_end") { Repeat = FMath::Max(0, Repeat - 1); return FDsVal(); };

	VERB("IsCompleteEvent") { const int32 F = I(A, 0); return FDsVal(F == 4048 ? FPlatformTime::Seconds() < Ignore : Flag(F)); };
	VERB("SetEventFlag") { const int32 F = I(A, 0); if (F == 4048) { if (!B(A, 1)) Ignore = 0; } else if (B(A, 1)) Ds::Save.Flags.Add(F); else Ds::Save.Flags.Remove(F); return FDsVal(); };
	VERB("SetSystemIgnore") { Ignore = FPlatformTime::Seconds() + N(A, 1); return FDsVal(); };
	VERB("GetEventCount") { const int32* V = Ds::Save.Counts.Find(I(A, 0)); return FDsVal((double)(V ? *V : 0)); };
	VERB("SetEventCount") { Ds::Save.Counts.Add(I(A, 0), I(A, 1)); return FDsVal(); };
	VERB("SaveRequest_Profile") { Ds::Store(); return FDsVal(); };

	VERB("GetRandom") { const int32 Lo = I(A, 0), Hi = I(A, 1); return FDsVal((double)(Hi > Lo ? Lo + FMath::RandHelper(Hi - Lo) : Lo)); };
	VERB("DeleteEvent") { const int32 Id = I(A, 0); for (int32 k = Regs.Num() - 1; k >= 0; --k) if (Regs[k]->Id == Id) { Regs[k]->bGone = true; Regs.RemoveAt(k); } return FDsVal(); };
	VERB("BP_IsLizardDisappeared") { return FDsVal(Ds::Save.Flags.Contains(900000 + I(A, 0))); };
	VERB("BP_SetLizardDisappeared") { Ds::Save.Flags.Add(900000 + I(A, 0)); return FDsVal(); };

	VERB("OnDistanceAction") { Put(EOn::Act, A, 1, 2, 3, 8, [&](FReg& R) { R.Dist = N(A, 4); R.Help = I(A, 5); }); return FDsVal(); };
	VERB("OnDistanceActionAttribute") { if (Attr(I(A, 8, 255))) Put(EOn::Act, A, 1, 2, 3, 9, [&](FReg& R) { R.Dist = N(A, 4); R.Help = I(A, 5); }); return FDsVal(); };

	VERB("CreateEventBody") { FBody& D = Bodies.FindOrAdd(I(A, 0)); D = FBody(); D.Chr = I(A, 1); D.Fn = S(A, 2); D.Hp = N(A, 3); D.Rate = N(A, 4, 1); D.bOnce = B(A, 5); return FDsVal(true); };
	VERB("AddEventParts") { if (FBody* D = Bodies.Find(I(A, 0))) D->Bones.AddUnique(Bone(S(A, 2))); return FDsVal(); };
	VERB("AddEventParts_Ignore") { if (FBody* D = Bodies.Find(I(A, 0))) D->Ignore.AddUnique(Bone(S(A, 2))); return FDsVal(); };
	VERB("SetEventBodyMaxHp") { if (FBody* D = Bodies.Find(I(A, 0))) D->Hp = N(A, 1); return FDsVal(); };
	VERB("CheckEventBody") { if (FBody* D = Bodies.Find(I(A, 0))) { D->bArmed = true; D->bUsed = false; } return FDsVal(); };
	VERB("SetEventBodyBulletCorrect") { if (FBody* D = Bodies.Find(I(A, 0))) D->Shot = N(A, 1, 1); return FDsVal(); };
	VERB("SetDispMask") { if (ADsEnemy* E = Cast<ADsEnemy>(Who(I(A, 0)))) E->DispMask(I(A, 1)); return FDsVal(); };

	VERB("CreateSfx_DummyPoly") { UE_LOG(LogTemp, Display, TEXT("Ds: effect %d on point %d of %d is not in the port"), I(A, 2), I(A, 1), I(A, 0)); return FDsVal(); };
	VERB("SetLockActPntInvalidateMask") { return FDsVal(); };
	VERB("OnDistanceActionPlusAttribute") { if (Attr(I(A, 11, 255))) Put(EOn::Act, A, 1, 2, 3, 12, [&](FReg& R) { R.Dist = N(A, 4); R.Help = I(A, 5); R.Off = FVector(N(A, 8), N(A, 10), N(A, 9)) * 100; }); return FDsVal(); };
	VERB("OnPlayerActionInRegion") { Put(EOn::ActIn, A, -1, 1, 2, 4, [&](FReg& R) { R.Help = I(A, 3); }); return FDsVal(); };
	VERB("OnPlayerActionInRegionAttribute") { if (Attr(I(A, 4, 255))) Put(EOn::ActIn, A, -1, 1, 2, 5, [&](FReg& R) { R.Help = I(A, 3); }); return FDsVal(); };
	VERB("OnActionEventRegion") { Put(EOn::ActIn, A, -1, 1, 2, 5, [&](FReg& R) { R.Help = I(A, 4); }); return FDsVal(); };
	VERB("OnCheckEzStateMessage") { Put(EOn::Msg, A, 1, -1, 2, -1, [&](FReg& R) { R.Par = I(A, 3); }); return FDsVal(); };
	VERB("OnKeyTime2") { Put(EOn::Time, A, -1, -1, 1, 5, [&](FReg& R) { R.Sec = R.Dist = N(A, 2); R.Par = I(A, 4); }); return FDsVal(); };
	VERB("OnRegionIn") { Put(EOn::In, A, 1, 2, 3, 4, [](FReg&) {}); return FDsVal(); };
	VERB("OnRegionJustIn") { Put(EOn::JustIn, A, 1, 2, 3, 4, [](FReg&) {}); return FDsVal(); };
	VERB("OnRegionJustOut") { Put(EOn::JustOut, A, 1, 2, 3, 4, [](FReg&) {}); return FDsVal(); };
	VERB("OnRegionInAttribute") { if (Attr(I(A, 4, 255))) Put(EOn::In, A, 1, 2, 3, 5, [](FReg&) {}); return FDsVal(); };
	VERB("OnRegionJustInAttribute") { if (Attr(I(A, 4, 255))) Put(EOn::JustIn, A, 1, 2, 3, 5, [](FReg&) {}); return FDsVal(); };
	VERB("OnRegionJustOutAttribute") { if (Attr(I(A, 4, 255))) Put(EOn::JustOut, A, 1, 2, 3, 5, [](FReg&) {}); return FDsVal(); };
	VERB("OnNetRegionAttr") { Ds::Save.Flags.Remove(I(A, 0)); Put(EOn::Net, A, -1, 1, -1, -1, [](FReg&) {}); return FDsVal(); };
	VERB("OnRegistFunc") { Put(EOn::Func, A, -1, -1, 2, 4, [&](FReg& R) { R.Check = S(A, 1); }); return FDsVal(); };
	VERB("OnPlayerDistanceInTarget") { Put(EOn::Near, A, 1, 2, 3, 5, [&](FReg& R) { R.Dist = N(A, 4); }); return FDsVal(); };
	VERB("OnPlayerDistanceInTargetAttribute") { if (Attr(I(A, 5, 255))) Put(EOn::Near, A, 1, 2, 3, 6, [&](FReg& R) { R.Dist = N(A, 4); }); return FDsVal(); };
	VERB("OnPlayerDistanceOut") { Put(EOn::Far, A, 1, 2, 3, 5, [&](FReg& R) { R.Dist = N(A, 4); }); return FDsVal(); };
	VERB("OnObjAnimEnd") { Put(EOn::ObjEnd, A, 1, -1, 3, 4, [&](FReg& R) { R.Par = I(A, 2); }); return FDsVal(); };
	VERB("OnChrAnimEnd") { Put(EOn::ChrEnd, A, 1, -1, 3, 4, [&](FReg& R) { R.Par = I(A, 2); }); return FDsVal(); };
	VERB("BP_OnCharacterAnimEndOrLoop") { Put(EOn::ChrEnd, A, 1, -1, 3, 4, [&](FReg& R) { R.Par = -1; }); return FDsVal(); };
	VERB("OnTurnCharactorEnd") { Put(EOn::Turned, A, 1, 2, 3, 4, [](FReg&) {}); return FDsVal(); };
	VERB("OnCharacterDead") { Put(EOn::Dead, A, 1, -1, 2, 3, [](FReg&) {}); return FDsVal(); };
	VERB("OnCharacterHP") { Put(EOn::Hp, A, 1, -1, 2, 4, [&](FReg& R) { R.Dist = N(A, 3); }); return FDsVal(); };
	VERB("OnCharacterTotalRateDamage") { Put(EOn::Hurt, A, 1, 2, 4, 5, [&](FReg& R) { R.Dist = N(A, 3); }); return FDsVal(); };
	VERB("OnSimpleDamage") { Put(EOn::Struck, A, 1, 2, 3, 4, [](FReg&) {}); return FDsVal(); };
	VERB("OnFireDamage") { Put(EOn::Fire, A, 1, 2, 3, 4, [](FReg&) {}); return FDsVal(); };
	VERB("OnObjectDestroy") { Put(EOn::Broke, A, 1, -1, 2, 3, [](FReg&) {}); return FDsVal(); };
	VERB("OnSelectMenu") { Put(EOn::Dialog, A, -1, 5, 1, 7, [&](FReg& R) { R.Help = I(A, 2); R.Par = I(A, 4); }); return FDsVal(); };
	VERB("LuaCall") { Put(EOn::Call, A, -1, -1, 2, 3, [&](FReg& R) { R.Par = I(A, 1); }); return FDsVal(); };
	VERB("CustomLuaCall") { Put(EOn::Custom, A, -1, -1, 1, 2, [](FReg&) {}); return FDsVal(); };
	VERB("LuaCallStart") { Starts.Add({ I(A, 0), I(A, 1), 0, false, Hears(I(A, 0), I(A, 1), false) }); return FDsVal(); };
	VERB("LuaCallStartPlus") { Starts.Add({ I(A, 0), I(A, 1), I(A, 2), false, Hears(I(A, 0), I(A, 1), false) }); return FDsVal(); };
	VERB("CustomLuaCallStart") { Starts.Add({ I(A, 0), I(A, 1), 0, true, Hears(I(A, 0), 0, true) }); return FDsVal(); };

	VERB("EndAnimation") { if (ADsObj* O = Thing(I(A, 0))) O->End(I(A, 1)); return FDsVal(); };
	VERB("ReconstructBreak") { if (ADsObj* O = Thing(I(A, 0))) { O->bBroken = true; if (O->Play(1)) O->End(1); else O->Show(false); O->Hit(false); if (ADsBreak* Br = ADsBreak::Of(GetWorld())) { const int32 b = Br->At(O->GetActorLocation(), 60); if (b >= 0 && Br->Models.IsValidIndex(Br->Things[b].Model) && Br->Models[Br->Things[b].Model].Name.StartsWith(O->Model)) Br->Gone(b); } } return FDsVal(); };
	VERB("SetDrawEnable") { const bool b = B(A, 1); if (ADsObj* O = Thing(I(A, 0))) O->Show(b); else if (ADsFighter* V = Who(I(A, 0))) if (!V->IsPlayerControlled()) V->SetActorHiddenInGame(!b); DsShowBody(GetWorld(), I(A, 0), b); return FDsVal(); };
	VERB("SetColiEnable") { const bool b = B(A, 1); if (ADsObj* O = Thing(I(A, 0))) O->Hit(b); else if (ADsFighter* V = Who(I(A, 0))) if (!V->IsPlayerControlled()) V->SetActorEnableCollision(b); return FDsVal(); };
	VERB("SetObjDeactivate") { if (ADsObj* O = Thing(I(A, 0))) { O->Show(!B(A, 1)); O->Hit(!B(A, 1)); } return FDsVal(); };
	VERB("BP_BroadcastEvent") { DsSound::Event(this, S(A, 1));   const ADsObj* O = Thing(I(A, 0)); if (O && S(A, 1) == TEXT("start_archstone_demonssoul_loot_99030")) { if (!Loot) Loot = ADsField::Play(this, TEXT("archstone_demonssoul_loot_99030"), O->GetActorLocation(), O->GetActorRotation()); } else if (O && S(A, 1) == TEXT("stop_archstone_demonssoul_loot_99030")) ADsField::End(this, Loot);
		if (O && S(A, 1) == TEXT("SpawnArchstoneVFX")) for (const TCHAR* K : { TEXT("archstone_reveal"), TEXT("archsword_reveal") }) ADsField::Play(this, K, O->GetActorLocation(), O->GetActorRotation());
		if (ADsFighter* V = O ? nullptr : Who(I(A, 0))) {
			static TSet<FString> Off; const FString M = S(A, 1); const FString Side = M.StartsWith(TEXT("Left")) ? TEXT("L") : TEXT("R"); const FString Key = V->GetPathName() + Side;
			bool bSay = true; if (M.Contains(TEXT("HeelDamageLevel"))) { if (M.EndsWith(TEXT("3")) || M.EndsWith(TEXT("4"))) Off.Add(Key); else if (M.EndsWith(TEXT("2")) && Off.Contains(Key)) bSay = false; }
			if (bSay) { DsGive::Say(V, FName(*M)); if (ADsEnemy* En = Cast<ADsEnemy>(V)) En->Leaks(M); } UE_LOG(LogTemp, Display, TEXT("Ds: message %s to %d%s"), *M, I(A, 0), bSay ? TEXT("") : TEXT(" (switch off: nothing)")); }
		return FDsVal(); };
	VERB("TreasureDispModeChange2") { if (ADsObj* O = Thing(I(A, 0))) O->Glow(B(A, 1)); return FDsVal(); };
	VERB("EnableObjTreasure") { const FString Tag = FString::Printf(TEXT("%s_%d"), *MapName, I(A, 0)); for (TActorIterator<ADsPickup> It(GetWorld()); It; ++It) if (It->Tag == Tag) { It->bOff = !B(A, 1); It->SetActorHiddenInGame(It->bOff); } return FDsVal(); };
	VERB("IsDistance") { FVector P, Q; return FDsVal(Place(I(A, 0), P) && Place(I(A, 1), Q) && FVector::Dist(P, Q) <= N(A, 2) * 100); };
	VERB("IsRegionIn") { const ADsFighter* V = Who(I(A, 0)); return FDsVal(V && Inside(I(A, 1), FeetOf(V))); };
	VERB("Warp") { if (const FDsPlace* R = Region(I(A, 1))) Warp(I(A, 0), R->Pos, R->Yaw); return FDsVal(); }; Same(TEXT("BP_WarpRetainMotion"), TEXT("Warp"));
	VERB("ChangeInitPosAng") { const FDsPlace* R = Region(I(A, 1)); ADsEnemy* E = Cast<ADsEnemy>(Who(I(A, 0))); if (R && E) { E->HomePos = R->Pos; E->HomeYaw = R->Yaw; } return FDsVal(); };
	VERB("BP_WarpDmyEx")
	{

		const ADsObj* O = Thing(I(A, 1)); ADsFighter* V = Who(I(A, 0)); if (!O || !V) return FDsVal(); FTransform Mk; const FVector Feet = FeetOf(V);
		if (O->Mark(I(A, 2), Mk)) { FVector P = Mk.GetLocation(); if (FMath::Abs(P.Z - Feet.Z) < 60) P.Z = Feet.Z; Warp(I(A, 0), P, Mk.Rotator().Yaw); }
		else if (O->Fog.IsValid()) { const FVector F = O->Fog->GetActorForwardVector(); V->SetActorRotation(FRotator(0, (F * (((O->GetActorLocation() - Feet) | F) > 0 ? 1.f : -1.f)).Rotation().Yaw, 0)); }
		return FDsVal();
	}; Same(TEXT("WarpDmy"), TEXT("BP_WarpDmyEx"));
	VERB("HoverMoveValDmy") { const ADsObj* O = Thing(I(A, 1)); ADsPlayer* P = Cast<ADsPlayer>(Who(I(A, 0))); FTransform Lo, Hi; if (O && P && O->Mark(191, Lo) && O->Mark(192, Hi)) P->Climb(Lo, Hi, I(A, 2) == 192); return FDsVal(); };
	VERB("CastPointSpell")
	{

		ADsObj* O = Thing(I(A, 1)); const FDsAtk* K = Ds::Atk.Find(I(A, 2)); if (!O || !K || O->bBroken) return FDsVal(); O->bBroken = true; O->Show(false); O->Hit(false); if (ADsBreak* Br = ADsBreak::Of(GetWorld())) { const int32 b = Br->At(O->GetActorLocation(), 70); if (b >= 0) Br->Smash(b, O->GetActorLocation(), Who(10000)); } Burst(O->GetActorLocation() + FVector(0, 0, 50), 300, *K, Who(I(A, 0))); return FDsVal();
	};
	VERB("RequestRemoPlus")
	{
		const int32 Id = I(A, 0); FilmId = Id; FilmEv = I(A, 2); FilmT = FilmL = 0; ADsPlayer* P = Cast<ADsPlayer>(Who(10000));
		if (Id == 20001)
		{
			for (int32 O : { 1000, 1001, 1140 }) if (ADsObj* X = Thing(O)) { X->Play(1); FilmL = FMath::Max(FilmL, X->L); } FTransform Mk; const ADsObj* Lever = Thing(1000);
			if (P) { P->bHeld = true; if (Lever && Lever->Mark(191, Mk)) Warp(10000, Mk.GetLocation(), Mk.Rotator().Yaw); P->Do(8000, 0.15f); }
		}
		Film_ = GetWorld()->SpawnActor<ADsFilm>(); if (const float L = Film_->Begin(Id)) { FilmL = L; if (P) { P->bHeld = true; P->Soak = 0; } } else { Film_->Destroy(); Film_ = nullptr; }
		Starts.Add({ FilmEv, 10, 0, false }); UE_LOG(LogTemp, Display, TEXT("Ds: film %d, %.1f s"), Id, FilmL); return FDsVal();
	}; Same(TEXT("RequestRemo"), TEXT("RequestRemoPlus"));
	VERB("WarpNextStage")
	{
		const int32 World = I(A, 0), Part = I(A, 1);
		if (World == 8 && Part == 1 && !HallFn.IsEmpty())
		{

			if (Hall >= 0) return FDsVal(); Hall = 1.6f; if (APlayerController* C = GetWorld()->GetFirstPlayerController()) if (C->PlayerCameraManager) C->PlayerCameraManager->StartCameraFade(0, 1, 1.4f, FLinearColor::Black, false, true); return FDsVal();
		}
		if (World == 8 && Part == 2)
		{
			if (FPackageName::DoesPackageExist(TEXT("/Game/TutorialDragon/TutorialDragon"))) { Leave(TEXT("TutorialDragon"), NAME_None); return FDsVal(); }

			Do.FindChecked(TEXT("ChangeGreyGhost"))({}); Do.FindChecked(TEXT("RequestFullRecover"))({});
		}
		DsStatue::Stay(3); Leave(TEXT("Nexus"), NAME_None); return FDsVal();
	};

	VERB("X_Warp")
	{
		APlayerController* C = GetWorld()->GetFirstPlayerController(); ADsPlayer* P = Cast<ADsPlayer>(Who(10000)); const FString Map = Ds::MapName(GetWorld());
		static const TMap<FString, int32> Tab = { { TEXT("Boletaria"), 0 }, { TEXT("Stonefang"), 1 }, { TEXT("Latria"), 2 }, { TEXT("Storms"), 3 }, { TEXT("Valley"), 4 } }; const int32* Wt = Tab.Find(Map);
		if (C && P && Wt && DsPage::OpenTravel(C, *Wt, true, true)) { bStonePage = true; P->bMenu = true; P->Play(0, 0.1f, true); return FDsVal(); }
		if (P) P->Do(P->HasClip(8283) ? 8283 : 6220, 0.15f); Leave(TEXT("Nexus"), NAME_None, 3.f); return FDsVal();
	};

	VERB("SetBossGauge")
	{
		static TMap<int32, FString> Names; if (Names.IsEmpty()) { Names.Add(0); TArray<FString> L; FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectContentDir() / TEXT("Ds/Data/bossnames.txt"))); for (const FString& S : L) { FString N, T; if (S.Split(TEXT("\t"), &N, &T)) Names.Add(FCString::Atoi(*N), T); } }
		const int32 E0 = I(A, 0); (I(A, 1) == 1 ? Gauge2 : Gauge) = E0; GaugeNames.Add(E0, Names.FindRef(I(A, 2))); if (ADsEnemy* E = Cast<ADsEnemy>(Who(E0))) { E->bBoss = true; E->bArena = true; }
		UE_LOG(LogTemp, Display, TEXT("Ds: boss bar %d: %d '%s'"), I(A, 1), E0, *GaugeNames[E0]); return FDsVal();
	};
	VERB("BP_StartMusic") { UE_LOG(LogTemp, Display, TEXT("Ds: music %s"), *S(A, 0)); DsSound::Music(this, S(A, 0)); return FDsVal(); };

	VERB("IsInventoryEquip") { const double T = N(A, 0); const int32 Id = I(A, 1); const FDsSave& V = Ds::Save; return FDsVal(T == 1073741824.0 ? V.Goods.FindRef(Id) > 0 : T == 0 ? V.Weps.Contains(Id) : T == 536870912.0 ? V.Rings.Contains(Id) : V.Arms.Contains(Id)); };
	VERB("GetRateItem") { if (DsOnline::Guest()) { UE_LOG(LogTemp, Display, TEXT("Ds: online: list %d is the host's"), I(A, 0)); return FDsVal(); } FDsLot L = Ds::Roll(I(A, 0)); if (const TPair<FDsLot, int32>* Fx = Ds::Fixed.Find(I(A, 0))) L = Fx->Key; if (L.Cat != DsNone && L.Id) { Ds::Give(L.Cat, L.Id, L.Num); if (ADsPlayer* P = Cast<ADsPlayer>(Who(10000))) P->Found(L.Cat, L.Id, L.Num); Ds::Store(); }
		UE_LOG(LogTemp, Display, TEXT("Ds: the script gives lot %d: %s x%d"), I(A, 0), L.Cat != DsNone && L.Id ? *Ds::NameOf(L.Cat, L.Id) : TEXT("nothing"), L.Num); return FDsVal(); };
	VERB("RequestFullRecover") { if (ADsPlayer* P = Cast<ADsPlayer>(Who(10000))) { P->Hp = P->HpMax; P->Mp = Ds::MaxMp(); } return FDsVal(); };
	VERB("AddCorpseEvent") { Corpses.Add(I(A, 0), I(A, 1)); return FDsVal(); };
	VERB("RevivePlayer") { if (ADsPlayer* P = Cast<ADsPlayer>(Who(10000))) if (Ds::Save.bSoulForm) { Ds::Save.bSoulForm = false; P->HpMax = Ds::MaxHp(); P->Hp = P->HpMax; P->Dress(); } return FDsVal(); };
	VERB("X_Text") { if (I(A, 0) == 1) if (const APlayerController* C = GetWorld()->GetFirstPlayerController()) if (ADsHud* H = Cast<ADsHud>(C->GetHUD())) H->Vanquished();   if (ADsPlayer* P = Cast<ADsPlayer>(Who(10000))) if (I(A, 0) == 3) { if (Ds::Save.bSoulForm && !bRevivesItself) { Ds::Save.bSoulForm = false; P->HpMax = Ds::MaxHp(); P->Hp = P->HpMax; P->Dress(); } P->Shout(TEXT("bodyrestored")); } return FDsVal(); };
}

void ADsEvents::VerbsPeople()
{
	auto Same = [this](const TCHAR* New, const TCHAR* Old) { const FDo F = Do.FindChecked(Old); Do.Add(New, F); };
	auto Anim = [this](int32 Id, int32 K, bool bLoop)
	{
		if (ADsObj* O = Thing(Id)) { O->Play(K, bLoop); return; } ADsFighter* V = Who(Id); if (!V || V->bDead) return; if (!V->HasClip(K)) { UE_LOG(LogTemp, Display, TEXT("Ds: %d %s has no move %d"), Id, *V->Chr, K); return; }
		if (ADsEnemy* E = Cast<ADsEnemy>(V)) E->EventLoop = bLoop ? K : -1; if (bLoop) V->Play(K, 0.2f, true); else V->Do(K, 0.15f);
	};
	for (const TCHAR* X : { TEXT("PlayAnimation"), TEXT("ForcePlayAnimation"), TEXT("ForcePlayAnimationStayCancel"), TEXT("BP_PlayAnimationEx") }) Do.Add(X, [Anim](FA A) { Anim(I(A, 0), I(A, 1), false); return FDsVal(); });
	for (const TCHAR* X : { TEXT("PlayLoopAnimation"), TEXT("ForcePlayLoopAnimation") }) Do.Add(X, [Anim](FA A) { Anim(I(A, 0), I(A, 1), true); return FDsVal(); });
	#define FOE ADsEnemy* E = Cast<ADsEnemy>(Who(I(A, 0)))
	VERB("StopLoopAnimation") { if (FOE) E->EventLoop = E->EventStay = -1; return FDsVal(); };
	VERB("SetSpStayAndDamageAnimId") { if (FOE) { E->EventStay = I(A, 1, -1); E->EventFlinch = I(A, 2, -1); } return FDsVal(); };

	for (const TCHAR* X : { TEXT("RecvGlobalQwc"), TEXT("BP_UpdateNexusMusicState"), TEXT("BP_StartOutroMusic"), TEXT("SetEnableInfoStateForEvent"), TEXT("DisableHpGauge"), TEXT("InvalidPointLight"), TEXT("SetDrawEnableArray"), TEXT("RecoveryHeroin"), TEXT("PlayTypeSE"), TEXT("ResetCamAngle"), TEXT("CamReset"), TEXT("SetEventResponsedNavimeshFlag_Disable") }) Do.Add(X, [](FA) { return FDsVal(); });
	for (const TCHAR* X : { TEXT("GetDbgRandomA"), TEXT("GetDbgRandomB") }) Do.Add(X, [](FA) { return FDsVal(-1.0); });

	VERB("RequestPlayMoviePlus") { DsMovie::Play(GetWorld(), I(A, 0)); return FDsVal(); };
	VERB("IsPlayMovie") { return FDsVal(DsMovie::Running(GetWorld())); };

	VERB("GetClearCount") { return FDsVal((double)Ds::Save.Clears); };
	VERB("GetClearState") { return FDsVal((double)Ds::Save.ClearState); };
	VERB("SetClearState") { Ds::Save.ClearState = I(A, 0); return FDsVal(); };

	VERB("AddClearCount") { FDsSave& V = Ds::Save; if (V.ClearState == 1) ++V.GoodEnds; else if (V.ClearState == 2) ++V.BadEnds; V.Clears = V.Clears < -1 ? 0 : FMath::Min(V.Clears, 4) + 1; return FDsVal(); };
	VERB("IsClearItem") { return FDsVal(Ds::Save.bClearItem); };
	VERB("SetClearItem") { Ds::Save.bClearItem = I(A, 0) != 0; return FDsVal(); };

	VERB("RequestEnding")
	{
		const FString Movie = Ds::Save.ClearState == 2 ? TEXT("credits_bad_ending") : TEXT("credits_good_ending");

		if (Ds::Save.ClearState == 1) Ds::Give(DsGoods, 30, 1); else if (Ds::Save.ClearState == 2) { if (Ds::Save.Goods.FindRef(9996) <= 0) Ds::Give(DsGoods, 9996, 1); Ds::Give(DsGoods, 45, 1); }
		Ds::Save.bClearItem = false; Ds::NewCycle(); Ds::Store();
		UE_LOG(LogTemp, Display, TEXT("Ds: ending (clear state %d, %d games finished): %s, then the title"), Ds::Save.ClearState, Ds::Save.Clears, *Movie);
		UGameplayStatics::OpenLevel(this, TEXT("Intro"), true, FString::Printf(TEXT("Game=/Script/NexusUE.DsIntroMode?Credits=%s"), *Movie));
		return FDsVal();
	};

	VERB("OnEndFlow") { if (ADsPlayer* P = Cast<ADsPlayer>(Who(10000))) P->bHeld = true; return FDsVal(); };

	VERB("SetAlive") { ADsFighter* V = Who(I(A, 0)); if (V && !V->bDead && V->Hp <= 0) V->Hp = V->HpMax; else if (V && V->bDead) UE_LOG(LogTemp, Display, TEXT("Ds: SetAlive %d: already dead, not revived (not in the port)"), I(A, 0)); return FDsVal(); };
	VERB("BP_ResetPhysics") { return FDsVal(); };
	VERB("BP_SetLastPlayerInitPosEventId") { LastInit = I(A, 0); return FDsVal(); };
	VERB("GetLastPlayerInitPosEventId") { return FDsVal((double)LastInit); };

	VERB("SetReviveWait") { return FDsVal(); };
	VERB("SetClearBonus") { ClearBonus = I(A, 0); return FDsVal(); };
	VERB("GetSoloClearBonus") { if (Owed) Pay(); else UE_LOG(LogTemp, Display, TEXT("Ds: GetSoloClearBonus (boss %d): GameAreaParam souls not in game.json yet (ASSUMED id 100 -> 15000), none given"), ClearBonus); return FDsVal(); };
	for (const TCHAR* X : { TEXT("IsUnlockTrophy") }) Do.Add(X, [](FA) { return FDsVal(true); });
	for (const TCHAR* X : { TEXT("RequestUnlockTrophy"), TEXT("CloseRankingDialog"), TEXT("HideRankingDataModel"), TEXT("ClearSosSign"), TEXT("SetClearSesiionCount") }) Do.Add(X, [](FA) { return FDsVal(); });
	VERB("GetBossCount") { for (int32 n = 20; n > 0; --n) if (Ds::Save.Flags.Contains(990000 + n)) return FDsVal((double)n); return FDsVal(0.0); };
	VERB("SetBossCount") { for (int32 n = 1; n <= 20; ++n) Ds::Save.Flags.Remove(990000 + n); if (I(A, 0) > 0) Ds::Save.Flags.Add(990000 + I(A, 0)); return FDsVal(); };
	VERB("IsShowMenu") { const ADsPlayer* P = Cast<ADsPlayer>(Who(10000)); return FDsVal(P && P->bMenu); };
	VERB("IsShowMenu_BriefingMsg") { const ADsPlayer* P = Cast<ADsPlayer>(Who(10000)); return FDsVal(P && P->NoteFor > 0); };
	VERB("RequestOpenBriefingMsgPlus") { if (ADsPlayer* P = Cast<ADsPlayer>(Who(10000))) { P->Note = Text(I(A, 0)).Replace(TEXT("\n"), TEXT(" ")); P->NoteFor = 6; } return FDsVal(); };
	Same(TEXT("RequestOpenBriefingMsg"), TEXT("RequestOpenBriefingMsgPlus"));
	VERB("CroseBriefingMsg") { if (ADsPlayer* P = Cast<ADsPlayer>(Who(10000))) P->NoteFor = 0; return FDsVal(); };
	VERB("RemoveInventoryEquip")
	{
		if (DsOnline::Guest()) return FDsVal(false); const double T = N(A, 0); if (T == 0)
		{
			FDsSave& V = Ds::Save; const int32 Id = I(A, 1); if (!V.Weps.RemoveSingle(Id)) return FDsVal(false); if (!V.Weps.Contains(Id)) for (int32 K = 0; K < 2; ++K) { if (V.R[K] == Id) V.R[K] = 0; if (V.L[K] == Id) V.L[K] = 0; }
			if (ADsPlayer* P = Cast<ADsPlayer>(Who(10000))) P->Dress(); Ds::Store(); return FDsVal(true);
		}
		int32* Have = T == 1073741824.0 ? Ds::Save.Goods.Find(I(A, 1)) : nullptr; if (!Have || *Have <= 0) return FDsVal(false); if (--*Have <= 0) Ds::Save.Goods.Remove(I(A, 1)); Ds::Store(); return FDsVal(true);
	};
	VERB("OnCharacterTotalDamage") { const ADsFighter* V = Who(I(A, 1)); const float Mx = V ? V->HpMax : 1000; Put(EOn::Hurt, A, 1, 2, 4, 5, [&](FReg& R) { R.Dist = N(A, 3) / Mx; }); return FDsVal(); };
	VERB("SetSpStayAndDamageAnimIdPlus") { if (FOE) { const int32 Up = I(A, 3, -1); if (E->EventStay != I(A, 1, -1) && Up > 0 && E->HasClip(Up)) E->Do(Up, 0.2f); E->EventStay = I(A, 1, -1); E->EventFlinch = I(A, 2, -1); } return FDsVal(); };
	VERB("IsEventAnim") { const ADsFighter* V = Who(I(A, 0)); return FDsVal(V && V->Cur % 10000 == I(A, 1)); };
	VERB("TurnCharactor") { FVector P; ADsFighter* V = Who(I(A, 0)); if (V && Place(I(A, 1), P)) V->FaceTo(P, 1, 720); return FDsVal(); }; Same(TEXT("NoAnimeTurnCharactor"), TEXT("TurnCharactor"));
	VERB("SetDisable") { if (FOE) E->Away(B(A, 1), false); return FDsVal(); };
	VERB("EnableLogic")
	{
		if (FOE) { E->bLogic = B(A, 1); if (E->bLogic) { E->EventLoop = -1; if (E->bBoss && !E->bDead) E->SetActorTickEnabled(true); }   } return FDsVal();
	};

	VERB("ChangeThink") { FOE; if (E && I(A, 1) == 210004) { E->Mind = 210000; E->Goals.Reset(); UE_LOG(LogTemp, Display, TEXT("Ds: %s (%d) thinks like row 210004 now"), *E->Chr, I(A, 0)); } return FDsVal(); };
	VERB("ResetThink") { if (FOE) { E->Goals.Reset(); E->Orders.Reset(); } return FDsVal(); };
	VERB("ClearTarget") { if (FOE) { E->Target = nullptr; E->bAlert = false; E->Goals.Reset(); } return FDsVal(); };
	VERB("SendEventRequest") { if (FOE) E->Asked.Add(I(A, 1), I(A, 2)); return FDsVal(); };
	VERB("SetEventCommand") { if (FOE) E->Command.Add(0, I(A, 1)); return FDsVal(); };
	VERB("SetEventTarget") { FVector P; if (FOE) { E->EventWho = Who(I(A, 1)); if (!E->EventWho.IsValid() && Place(I(A, 1), P)) E->EventAt = P; } return FDsVal(); };
	VERB("SetMovePoint") { const FDsPlace* R = Region(I(A, 1)); FOE; if (E && R) { E->EventAt = R->Pos; E->EventNear = FMath::Max(50.f, (float)N(A, 2) * 100); } return FDsVal(); };
	VERB("ForceChangeTarget") { ADsFighter* T = Who(I(A, 1)); FOE; if (E && T && !E->bDead) { E->Target = T; E->bAlert = true; E->Goals.Reset(); } return FDsVal(); };
	VERB("GetTargetChrID") { const FOE; const ADsFighter* V = E ? E->Target.Get() : nullptr; return FDsVal((double)(!V ? -1 : V->IsPlayerControlled() ? 10000 : V->Ent)); };
	VERB("SetTeamType")
	{

		if (ADsFighter* V = Who(I(A, 0))) { const int32 T = I(A, 1); V->Team = T == 13 ? 10 : T == 9 ? -1 : T == 10 ? 2 : 0; V->TeamType = T; if (ADsEnemy* E = Cast<ADsEnemy>(V)) { E->Target = nullptr; E->bAlert = false; E->Goals.Reset(); } } return FDsVal();
	};
	Same(TEXT("SetTeamTypePlus"), TEXT("SetTeamType"));
	VERB("SetTeamTypeDefault") { if (FOE) { E->Team = E->Team0; if (E->Info) E->TeamType = DsOrder::TeamOf(E->Info->Team); } return FDsVal(); };
	VERB("SetSuperArmor") { if (FOE) E->bFirm = B(A, 1); return FDsVal(); };
	VERB("SetDeadMode") { if (ADsFighter* V = Who(I(A, 0))) V->bNoDie = B(A, 1); return FDsVal(); };

	for (const TCHAR* X : { TEXT("StopPlayer"), TEXT("PauseTutorial"), TEXT("SetLoadWait"), TEXT("BP_ShowHudScene"), TEXT("Tutorial_end"), TEXT("ReturnMapSelect"), TEXT("OnWanderFade"), TEXT("BP_BoolSetGameStateCacheValue") }) Do.Add(X, [](FA) { return FDsVal(); });

	VERB("GetLocalPlayerId") { return FDsVal((double)DsOnline::Mine()); };
	for (const TCHAR* X : { TEXT("BP_CheckConVarEnum") }) Do.Add(X, [](FA) { return FDsVal(0.0); });
	VERB("IsShowMenu_InfoMenu") { return FDsVal(false); };

	VERB("SetCamModeParamTargetId") { DsBoomView::Row(false, I(A, 0), GetWorld()->GetTimeSeconds()); return FDsVal(); }; VERB("SetCamModeParamTargetIdForBossLock") { DsBoomView::Row(true, I(A, 0), GetWorld()->GetTimeSeconds()); return FDsVal(); };
	VERB("BP_SetFreeCameraParameters") { DsBoomView::Free(N(A, 0), N(A, 1), GetWorld()->GetTimeSeconds()); return FDsVal(); };

	VERB("BP_BoolGetGameStateCacheValue") { return FDsVal(true); };
	VERB("SaveRequest") { Ds::Store(); return FDsVal(); };

	VERB("ShowGenDialog") { const FString T = Text(I(A, 0)); if (!T.IsEmpty()) if (ADsPlayer* P = Cast<ADsPlayer>(Who(10000))) P->Say(T); return FDsVal(); };
	VERB("IsJobType") { return FDsVal(Ds::Save.Class == I(A, 0)); };
	VERB("InvalidHintMsgId") { for (TActorIterator<ADsMessage> It(GetWorld()); It; ++It) if (It->Id == I(A, 0)) It->Destroy(); return FDsVal(); };
	VERB("ChangeGreyGhost") { Ds::Save.bSoulForm = true; if (ADsPlayer* P = Cast<ADsPlayer>(Who(10000))) { P->HpMax = Ds::MaxHp(); P->Hp = FMath::Min(P->Hp, P->HpMax); } return FDsVal(); }; Same(TEXT("SetDeadMode2"), TEXT("SetDeadMode"));
	VERB("SetDisableGravity") { if (ADsFighter* V = Who(I(A, 0))) { const bool b = B(A, 1); V->GetCharacterMovement()->GravityScale = b ? 0 : 1; V->GetCharacterMovement()->SetMovementMode(b ? MOVE_Flying : MOVE_Falling); } return FDsVal(); };
	VERB("DisableMapHit") { if (ADsFighter* V = Who(I(A, 0))) V->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_WorldStatic, B(A, 1) ? ECR_Ignore : ECR_Block); return FDsVal(); };
	VERB("DisableMove") { if (ADsPlayer* P = Cast<ADsPlayer>(Who(I(A, 0)))) if (!P->Climbing()) P->bHeld = B(A, 1); return FDsVal(); };
	VERB("DisableInterupt") { if (FOE) E->bDeaf = B(A, 1); return FDsVal(); };
	VERB("IsAlive") { const ADsFighter* V = Who(I(A, 0)); return FDsVal(V && !V->bDead); };
	VERB("SetHp") { if (ADsFighter* V = Who(I(A, 0))) V->Hp = FMath::Max(1.f, V->HpMax * (float)N(A, 1)); return FDsVal(); };

	VERB("GetHpRate") { const ADsFighter* V = Who(I(A, 0)); return FDsVal(V && !V->bDead && V->HpMax > 0 ? (double)(V->Hp / V->HpMax) : 0.0); };
	VERB("ForceDead") { ADsFighter* V = Who(I(A, 0)); if (V && !V->bDead) { V->Hp = 0; V->Die(nullptr); } return FDsVal(); };

	VERB("OpeningDead") { FOE; if (E && !E->bDead) { E->Laid = B(A, 1) ? 1 : 2; E->Hp = 0; E->Die((A.Num() > 2 ? B(A, 2) : B(A, 1)) ? Cast<ADsFighter>(Who(10000)) : nullptr); } return FDsVal(); }; Same(TEXT("OpeningDeadPlus"), TEXT("OpeningDead"));

	VERB("SetEventSpecialEffect") { DsMagic::Put(Who(I(A, 0)), I(A, 1)); return FDsVal(); }; Same(TEXT("SetEventSpecialEffect_2"), TEXT("SetEventSpecialEffect"));
	VERB("EraseEventSpecialEffect") { DsMagic::Take(Who(I(A, 0)), I(A, 1)); return FDsVal(); }; Same(TEXT("EraseEventSpecialEffect_2"), TEXT("EraseEventSpecialEffect"));
	VERB("SetEventMovePointType") { if (FOE) { E->Route.Reset(); E->RouteAt = 0; E->RouteKind = I(A, 1); E->RouteDir = 1; E->bRouteSelf = true; } return FDsVal(); };
	VERB("AddCustomRoutePoint") { const FDsPlace* R = Region(I(A, 1)); FOE; if (E && R) E->Route.Add(R->Pos); return FDsVal(); };
}

void ADsEvents::VerbsPhalanx()
{
	static auto DsThin = [](ADsEvents* Ev, int32 First) { int32 Gone = 0; for (const int32 k : { 1, 3, 7, 10, 11, 13, 17, 20, 21, 27, 29, 32, 35, 37 }) if (ADsEnemy* E = Cast<ADsEnemy>(Ev->Who(First + k)); E && !E->bDead) { E->Away(true, false); Ev->Jrs.Remove(First + k); ++Gone; } return Gone; };
	VERB("CreatePhalanx") { const int32 First = I(A, 1); Jrs.Reset(); int32 Free = 0; bJrsRun = false; for (int32 k = 0; k < CorePts.Num(); ++k) { FJr J; if (k % 6) J.Dmy = k; else { J.State = 0; J.Wait = 1e18; ++Free; } Jrs.Add(First + k, J); } const int32 Gone = DsThin(this, First); UE_LOG(LogTemp, Display, TEXT("Ds: Phalanx with %d hoplites, %d of them free, %d left out"), Jrs.Num(), Free, Gone); return FDsVal(); };
	VERB("SetPhalanxCollision") { DsThin(this, 860); return FDsVal(); };
	VERB("SetDoesUpdateByPhalanx") { const bool bRun = B(A, 0); if (bRun != bJrsRun) { bJrsRun = bRun; for (auto& P : Jrs) if (P.Value.State == 0) P.Value.Wait = bRun ? GetWorld()->GetTimeSeconds() + 10 + FMath::RandHelper(10) : 1e18; } return FDsVal(); };
	VERB("SetMaxReturnCount") { ReturnMax = I(A, 0); return FDsVal(); };
	VERB("GetAttachCount") { int32 C = 0; for (const auto& P : Jrs) { const ADsFighter* V = Who(P.Key); if (P.Value.State >= 2 && P.Value.State <= 4 && V && !V->bDead) ++C; } return FDsVal((double)C); };
	VERB("FindJrByEventID") { TempJr = I(A, 0); return FDsVal(Jrs.Contains(TempJr) && Who(TempJr) != nullptr); };
	VERB("GetTempJrState") { const FJr* J = Jrs.Find(TempJr); return FDsVal((double)(J ? J->State : 7)); };
	VERB("SetTempJrState")
	{
		FJr* J = Jrs.Find(TempJr); if (!J) return FDsVal(); J->State = I(A, 0); ADsEnemy* E = Cast<ADsEnemy>(Who(TempJr)); if (E && (J->State == 0 || J->State == 6)) { E->bDeaf = false; if (!E->bAlert) { E->Target = Who(10000); E->bAlert = true; } } return FDsVal();
	};
	VERB("IsTempJrNoWait") { const FJr* J = Jrs.Find(TempJr); return FDsVal(!J || GetWorld()->GetTimeSeconds() >= J->Wait); };
	VERB("SetTempJrWait") { if (FJr* J = Jrs.Find(TempJr)) J->Wait = GetWorld()->GetTimeSeconds() + N(A, 0); return FDsVal(); };
	VERB("GetHpRate_ByTempJr") { const ADsFighter* V = Who(TempJr); return FDsVal(V ? (double)V->Hp / V->HpMax : 0.0); };
	VERB("IsReturn_PhalanxJr") { int32 C = 0; for (const auto& P : Jrs) if (P.Value.State == 1) ++C; return FDsVal(C < ReturnMax); };
	VERB("SetReserveDmyPolyIDByTempJr") { if (FJr* J = Jrs.Find(TempJr)) J->Reserve = -1; return FDsVal(); };
	VERB("SetNearDmyPoint_Core")
	{

		const int32 Me = I(A, 0); FJr* J = Jrs.Find(Me); ADsEnemy* E = Cast<ADsEnemy>(Who(Me)); const ADsFighter* C = Who(800); if (!J || !E || !C || C->bDead) return FDsVal(false); const FTransform X = C->GetMesh()->GetComponentTransform(); int32 Best = -1; double BD = 1e18;
		for (int32 k = 0; k < CorePts.Num(); ++k)
		{
			if (CorePts[k].Z > 1) continue; bool bFree = true; for (const auto& P : Jrs) if (P.Key != Me && ((P.Value.Dmy == k && P.Value.State >= 2 && P.Value.State <= 4) || P.Value.Reserve == k)) { bFree = false; break; } if (!bFree) continue;
			const double D = FVector::DistSquared(X.TransformPosition(CorePts[k]), E->GetActorLocation()); if (D < BD) { BD = D; Best = k; }
		}
		if (Best < 0) return FDsVal(false); J->Reserve = Best; E->EventAt = FeetOf(C); return FDsVal(true);
	};
	VERB("AddEventGoal") { FOE; if (!E || E->bDead) return FDsVal(false); E->EventGoal(I(A, 1), (float)N(A, 2), B(A, 7)); return FDsVal(true); };
	VERB("IsProcessEventGoal") { const FOE; return FDsVal(E && E->GoalState == 0); };
	VERB("GetEventGoalState") { const FOE; return FDsVal((double)(E ? E->GoalState : -1)); };
	VERB("Attach_PhalanxJr") { FJr* J = Jrs.Find(I(A, 0)); if (!J || J->Reserve < 0) return FDsVal(false); J->Dmy = J->Reserve; J->Reserve = -1; return FDsVal(true); };
	VERB("EventIdDetach_PhalanxJr") { if (FJr* J = Jrs.Find(I(A, 0))) J->Dmy = -1; return FDsVal(); };
	VERB("CheckEventChr_Proxy") { const FOE; return FDsVal(E && E->Cur % 10000 == I(A, 1) && E->Now() > E->CurLen() * 0.8f); };
	VERB("IsBalanceByTempJr") { const FJr* J = Jrs.Find(TempJr); return FDsVal(J && J->Fall > 0.8f); };
	VERB("ForceDead_ByJrId") { FOE; if (E && !E->bDead && !E->bAway) { E->Hp = 0; E->Die(nullptr); } if (FJr* J = Jrs.Find(I(A, 0))) J->State = 7; return FDsVal(); };

	VERB("SetEventCommand_PhalanxJr") { return FDsVal(); }; VERB("SetEventCommand_PhalanxCore") { return FDsVal(); };
}
