#include "DsTour.h"
#include "Engine/DirectionalLight.h"
#include "Components/DirectionalLightComponent.h"
#include "DsHull.h"
#include "Components/LightComponent.h"
#include "Materials/MaterialParameterCollection.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Components/LocalLightComponent.h"
#include "DsRest.h"
#include "Kismet/GameplayStatics.h"
#include "DsScene.h"
#include "DsMagic.h"
#include "Engine/DecalActor.h"
#include "Components/DecalComponent.h"
#include "DsMenu.h"
#include "DsIntro.h"
#include "DsLook.h"
#include "DsFx.h"
#include "DsFogPage.h"
#include "DsBreak.h"
#include "DsField.h"
#include "DsData.h"
#include "DsEnemy.h"
#include "DsJiggle.h"
#include "DsEvents.h"
#include "DsParts.h"
#include "DsPillar.h"
#include "DsPlayer.h"
#include "DsWorld.h"
#include "DsBoom.h"
#include "DsFxRun.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkinnedMeshComponent.h"
#include "Materials/Material.h"
#include "MaterialShared.h"
#include "Engine/SkinnedAsset.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/UObjectIterator.h"
#include "EngineUtils.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Components/CapsuleComponent.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Misc/App.h"
#include "DynamicRHI.h"
#include "HAL/FileManager.h"
#include "RenderTimer.h"

#define TOURSAY(...) do { UE_LOG(LogTemp, Display, __VA_ARGS__); } while (0)

static TArray<FString> TourL; static int32 TourAt = 0; static FVector TourWall, TourOff = FVector::ZeroVector; static double TourDeep = -999; static FName TourBone; static float TourSpin = 0;
void ADsTour::Maybe(UWorld* W) { static FString F; static const bool b = FParse::Value(FCommandLine::Get(), TEXT("Tour="), F); if (!b) return; if (!TourL.Num()) FFileHelper::LoadFileToStringArray(TourL, *F); W->SpawnActor<ADsTour>(); }

static TArray<float> GFr[5]; static float GFrLeft = 0; static FString GFrName;
static void DsFrames()
{
	if (GFrLeft <= 0) return; const float Real = (float)FApp::GetDeltaTime(), V[5] = { Real * 1000, FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(GRHIThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()) };
	for (int32 i = 0; i < 5; ++i) GFr[i].Add(V[i]); if ((GFrLeft -= Real) > 0) return;
	static const TCHAR* const Nm[5] = { TEXT("frame"), TEXT("game"), TEXT("draw"), TEXT("rhi"), TEXT("gpu") }; const int32 Num = GFr[0].Num(); FString S = FString::Printf(TEXT("%s: %d frames"), *GFrName, Num);
	for (int32 i = 0; i < 5; ++i) { GFr[i].Sort(); S += FString::Printf(TEXT(" | %s %.2f (1 in 20 over %.2f)"), Nm[i], GFr[i][Num / 2], GFr[i][Num * 95 / 100]); GFr[i].Reset(); }
	if (GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport) { const FIntPoint Z = GEngine->GameViewport->Viewport->GetSizeXY(); S += FString::Printf(TEXT(" | picture %d x %d"), Z.X, Z.Y); }
	TOURSAY(TEXT("Ds: TOUR frames %s"), *S); FFileHelper::SaveStringToFile(S + LINE_TERMINATOR, *(FPaths::ProjectSavedDir() / TEXT("Tour/frames.txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
}

ADsTour::ADsTour() { PrimaryActorTick.bCanEverTick = PrimaryActorTick.bTickEvenWhenPaused = true;   Wait = 4; }

void ADsTour::Tick(float Dt)
{
	Super::Tick(Dt); DsFrames(); APlayerController* PC = GetWorld()->GetFirstPlayerController(); ADsPlayer* P = PC ? Cast<ADsPlayer>(PC->GetPawn()) : nullptr;
	if (!P)
	{
		if (!PC || Ds::MapName(GetWorld()) != TEXT("Intro")) return; if (HeldFor > 0 && (HeldFor -= Dt) <= 0) PC->InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, Held, IE_Released, 0.f, false, FPlatformTime::Cycles64()));
		if ((Wait -= Dt) > 0 || !TourL.IsValidIndex(TourAt)) return; TArray<FString> B; TourL[TourAt].ParseIntoArrayWS(B);
		if (B.Num() && !B[0].StartsWith(TEXT("#"))) { if (B[0] == TEXT("newgame")) { ++TourAt; TOURSAY(TEXT("Ds: TOUR > newgame")); if (ADsIntroHud* Hi = Cast<ADsIntroHud>(PC->GetHUD())) { if (B.IsValidIndex(1)) Ds::Save.Gender = FCString::Atoi(*B[1]); Hi->Go(EDsIntro::Body); Hi->Go(EDsIntro::Create); Hi->Name = TEXT("Tester"); if (B.IsValidIndex(2)) Hi->Gift = FCString::Atoi(*B[2]); Hi->Finish(); } Wait = 1; return; }
			if (B[0] != TEXT("key") && B[0] != TEXT("shot") && B[0] != TEXT("wait") && B[0] != TEXT("record") && B[0] != TEXT("end")) return; Wait = 0.05f; TOURSAY(TEXT("Ds: TOUR > %s"), *TourL[TourAt]); ++TourAt; if (B[0] == TEXT("shot")) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Tour") / B[1] + TEXT(".png"), true, false); Wait = 0.4f; } else One(B); } else ++TourAt; return;
	}
	if (TourSpin) { FRotator R = PC->GetControlRotation(); R.Yaw += TourSpin * Dt; PC->SetControlRotation(R); }
	if (HeldFor > 0 && (HeldFor -= Dt) <= 0) PC->InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, Held, IE_Released, 0.f, false, FPlatformTime::Cycles64()));
	if (!Swing.IsEmpty()) if (const ADsField* Fd = ADsField::Of(P)) if (FVector Bp; Fd->Cutting(Bp))
	{
		if (!Cam) { Cam = GetWorld()->SpawnActor<ACameraActor>(); Cam->GetCameraComponent()->bConstrainAspectRatio = false; } if (!SwingN && !SwingT) { FVector Ey = Bp + FVector(0, 0, 200); const FVector Md = Bp; double Far = 0; FCollisionQueryParams Q; Q.AddIgnoredActor(P); for (const auto& X : ADsFighter::All()) if (X.IsValid()) Q.AddIgnoredActor(X.Get());
			for (int32 i = 0; i < 16; ++i) { const FVector Dr = FRotator(12, i * 22.5, 0).Vector(); FHitResult H; const double Fr = GetWorld()->SweepSingleByChannel(H, Bp, Bp + Dr * 240, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(12), Q) ? H.Distance : 240; if (Fr > Far + 5) { Far = Fr; Ey = Bp + Dr * Fr; } }
			Cam->GetCameraComponent()->SetFieldOfView(70); Cam->SetActorLocationAndRotation(Ey, (Md - Ey).Rotation()); PC->SetViewTarget(Cam); }
		if ((SwingT += Dt) < 0.04f) return; SwingT = 0.001f; FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Tour") / FString::Printf(TEXT("%s%d.png"), *Swing, SwingN), false, false); if (++SwingN > 5) Swing.Empty();
	}
	if (Watch && (LogT += Dt) > 0.5f)
	{
		LogT = 0; const ADsEvents* E = ADsEvents::Of(GetWorld()); if (const ADsFighter* V = E ? E->Who(Watch) : nullptr) { const ADsEnemy* C = Cast<ADsEnemy>(V); TOURSAY(TEXT("Ds: TOUR %d life %.0f move %d %.2f team %d hidden %d logic %d alert %d goals %d at %s, you %.0f life move %d at %s"), Watch, V->Hp, V->Cur, V->Now(), V->Team, V->IsHidden(), C ? C->bLogic : 0, C ? C->bAlert : 0, C ? C->Goals.Num() : 0, *V->GetActorLocation().ToCompactString(), P->Hp, P->Cur, *P->GetActorLocation().ToCompactString()); }
		else TOURSAY(TEXT("Ds: TOUR %d is not here"), Watch);
	}
	if (!TourOff.IsZero()) for (const TCHAR* B : { TEXT("pelvis"), TEXT("spine2"), TEXT("spine4"), TEXT("head") }) { const double D = -((P->GetMesh()->GetBoneLocation(B) - TourWall) | TourOff); if (D > TourDeep) { if (D > 30 && TourDeep < 30) { TOURSAY(TEXT("Ds: TOUR DEEP %s %.0f at %s, body %s, move %d, off %s"), B, D, *P->GetMesh()->GetBoneLocation(B).ToString(), *P->GetActorLocation().ToString(), P->Cur, *TourOff.ToString()); } TourDeep = D; TourBone = B; } }
	{ static float Old = 0, Say = 0; if ((Say += Dt) > 0.1f && FMath::Abs(P->Stam - Old) > 0.5f) { TOURSAY(TEXT("Ds: TOUR stamina %.0f %s in move %d"), P->Stam, P->Stam > Old ? TEXT("rising") : TEXT("falling"), P->Cur); Old = P->Stam; Say = 0; } }
	if (GoFor > 0)
	{
		const FVector L = P->GetActorLocation(), Dir = (GoTo - L).GetSafeNormal2D(); const double D = FVector::Dist2D(L, GoTo); GoFor -= Dt; if (D >= 45 && GoFor > 0) { PC->SetControlRotation(FRotator(-12, Dir.Rotation().Yaw, 0)); return; }
		PC->InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, EKeys::W, IE_Released, 0.f, false, FPlatformTime::Cycles64())); GoFor = 0; Wait = 0.2f; if (D < 45) TOURSAY(TEXT("Ds: TOUR go reached %.0f %.0f %.0f"), L.X, L.Y, L.Z);
		else
		{
			FCollisionQueryParams Q(NAME_None, true); FCollisionResponseParams R; P->GetCapsuleComponent()->InitSweepCollisionParams(Q, R); Q.AddIgnoredActor(P); FHitResult H; const FVector Up(0, 0, 25);
			const bool b = GetWorld()->SweepSingleByChannel(H, L + Up, L + Up + Dir * 150, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(34, 65), Q, R); const UStaticMeshComponent* Sm = Cast<UStaticMeshComponent>(H.GetComponent());
			TOURSAY(TEXT("Ds: TOUR go STOPPED at %.0f %.0f %.0f, %.0f cm short; before you: %s %s at %s"), L.X, L.Y, L.Z, D, b ? *GetNameSafe(H.GetActor()) : TEXT("nothing"), Sm && Sm->GetStaticMesh() ? *Sm->GetStaticMesh()->GetPathName() : TEXT(""), *H.ImpactPoint.ToCompactString());
			TArray<FOverlapResult> Ov; for (const double F : { 0.0, 15.0, 30.0, 45.0 }) { Ov.Reset(); GetWorld()->OverlapMultiByChannel(Ov, L + Dir * F + FVector(0, 0, 3), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(34, 90), Q, R); for (const FOverlapResult& O : Ov) { const UPrimitiveComponent* C = O.GetComponent(); const UStaticMeshComponent* M = Cast<UStaticMeshComponent>(C); if (C) TOURSAY(TEXT("Ds: TOUR go touch at %.0f: %s %s of %s at %s, blocks %d, type %d"), F, *C->GetName(), M && M->GetStaticMesh() ? *M->GetStaticMesh()->GetPathName() : TEXT(""), *GetNameSafe(C->GetOwner()), *C->GetComponentLocation().ToCompactString(), (int32)O.bBlockingHit, (int32)C->GetCollisionObjectType()); } }
			for (int32 z = 2; z <= 180; z += 6) { FHitResult G; if (GetWorld()->LineTraceSingleByChannel(G, L + FVector(0, 0, z - 90), L + Dir * 90 + FVector(0, 0, z - 90), ECC_Pawn, Q, R)) TOURSAY(TEXT("Ds: TOUR go ray at height %d meets %s %s after %.0f cm"), z, *GetNameSafe(G.GetActor()), Cast<UStaticMeshComponent>(G.GetComponent()) && Cast<UStaticMeshComponent>(G.GetComponent())->GetStaticMesh() ? *Cast<UStaticMeshComponent>(G.GetComponent())->GetStaticMesh()->GetPathName() : *GetNameSafe(G.GetComponent()), G.Distance); }
			{ const UCharacterMovementComponent* M = P->GetCharacterMovement(); TOURSAY(TEXT("Ds: TOUR go floor %s, walkable %d, dist %.1f, busy %d, wish %s, speed %.0f of %.0f"), *GetNameSafe(M->CurrentFloor.HitResult.GetActor()), (int32)M->CurrentFloor.IsWalkableFloor(), M->CurrentFloor.FloorDist, P->Cur, *P->GetLastMovementInputVector().ToCompactString(), P->GetVelocity().Size(), M->MaxWalkSpeed); }
		}
	}
	if ((Wait -= Dt) > 0) return; if (TourAt >= TourL.Num()) { FPlatformMisc::RequestExit(false); return; }
	if (TourL[TourAt].TrimStartAndEnd() == TEXT("clear") && (DsFogPage::Left() > 0 || P->bComing)) return;
	TArray<FString> A; const FString S = TourL[TourAt++]; S.ParseIntoArrayWS(A); if (!A.Num() || A[0].StartsWith(TEXT("#"))) return; Wait = 0.05f; TOURSAY(TEXT("Ds: TOUR > %s"), *S); One(A);
}

void ADsTour::One(const TArray<FString>& A)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController(); ADsPlayer* P = Cast<ADsPlayer>(PC->GetPawn()); ADsEvents* E = ADsEvents::Of(GetWorld()); const FString& O = A[0]; auto N = [&A](int32 i, float D = 0) { return A.IsValidIndex(i) ? FCString::Atof(*A[i]) : D; };

	auto Whom = [&](int32 Id) -> ADsFighter* { if (E) return E->Who(Id); for (TActorIterator<ADsEnemy> I(GetWorld()); I; ++I) if (I->Ent == Id) return *I; return nullptr; };
	auto Go = [&](const FVector& At, float Yaw)
	{
		P->GetCharacterMovement()->StopMovementImmediately(); FVector Pt = At + FVector(0, 0, 96); FHitResult H; FCollisionQueryParams Q; Q.AddIgnoredActor(P); if (GetWorld()->LineTraceSingleByChannel(H, At + FVector(0, 0, 120), At - FVector(0, 0, 400), ECC_WorldStatic, Q)) Pt = H.Location + FVector(0, 0, 96);
		P->SetActorLocation(Pt, false, nullptr, ETeleportType::TeleportPhysics); P->SetActorRotation(FRotator(0, Yaw, 0)); PC->SetControlRotation(FRotator(-12, Yaw, 0)); Wait = 0.8f;
	};
	if (O == TEXT("wait")) Wait = N(1);
	else if (O == TEXT("wall"))
	{
		double Best = 1e9; FHitResult W; FCollisionQueryParams Q; Q.AddIgnoredActor(P); for (const auto& F : ADsFighter::All()) if (F.IsValid() && F.Get() != P) { Q.AddIgnoredActor(F.Get()); F->SetActorTickEnabled(false); F->SetActorHiddenInGame(true); F->SetActorEnableCollision(false); }
		for (int32 j = 0; j < 25 && Best > 1e8; ++j)
		{
			const FVector L = P->GetActorLocation() + FVector(((j + 2) % 5 - 2) * 900, ((j / 5 + 2) % 5 - 2) * 900, 0); auto T = [&](FHitResult& H, const FVector& A, const FVector& D) { return GetWorld()->LineTraceSingleByChannel(H, A, A + D * 3000, ECC_Pawn, Q); };
			for (int32 i = 0; i < 120; ++i)
			{
				const FVector D = FRotator(0, i * 3, 0).Vector(), Sd(D.Y, -D.X, 0); FHitResult H, X, G; if (!T(H, L, D) || H.bStartPenetrating || H.Distance < 80 || FMath::Abs(H.ImpactNormal.Z) > 0.1 || (D | H.ImpactNormal) > -0.97) continue; bool bFlat = true;
				for (const FVector& O2 : { FVector(0, 0, 100), FVector(0, 0, -40), Sd * 30, Sd * -30 }) bFlat = bFlat && T(X, L + O2, D) && FMath::Abs(((X.ImpactPoint - H.ImpactPoint) | H.ImpactNormal)) < 20;
				if (bFlat && H.Distance < Best && GetWorld()->LineTraceSingleByChannel(G, H.ImpactPoint + H.ImpactNormal * 60, H.ImpactPoint + H.ImpactNormal * 60 - FVector(0, 0, 130), ECC_Pawn, Q) && G.ImpactNormal.Z > 0.9) { Best = H.Distance; W = H; }
			}
		}
		if (Best > 1e8) TOURSAY(TEXT("Ds: TOUR no wall")); else { const FVector F = W.ImpactNormal.GetSafeNormal2D(), S(F.Y, -F.X, 0), At = W.ImpactPoint + F * N(1, 40) - FVector(0, 0, 96); Go(At, (-F).Rotation().Yaw); TourWall = W.ImpactPoint; TourOff = F; TourDeep = -999; const FVector T = W.ImpactPoint + F * 40, C = T + S * 260 + F * 150 + FVector(0, 0, 40); One({ TEXT("cam"), FString::SanitizeFloat(C.X), FString::SanitizeFloat(C.Y), FString::SanitizeFloat(C.Z), FString::SanitizeFloat(T.X), FString::SanitizeFloat(T.Y), FString::SanitizeFloat(T.Z) }); Wait = 1; TOURSAY(TEXT("Ds: TOUR wall %s at %s"), *W.GetActor()->GetName(), *W.ImpactPoint.ToString()); }
	}
	else if (O == TEXT("deep0")) TourDeep = -999;
	else if (O == TEXT("deep")) { TOURSAY(TEXT("Ds: TOUR %s came to %.0f cm behind the wall's face (below 0 = in front)"), *TourBone.ToString(), TourDeep); TourDeep = -999; }
	else if (O == TEXT("pos")) Go(FVector(N(1), N(2), N(3)), N(4));
	else if (O == TEXT("hall") && E) E->GoHall();
	else if (O == TEXT("call") && E) TOURSAY(TEXT("Ds: TOUR call %s: %d"), *A[1], E->CallFn(A[1]));
	else if (O == TEXT("hlayers"))
	{
		FString T; FCollisionQueryParams Q(NAME_None, true); if (P) Q.AddIgnoredActor(P); const float St = FMath::Max(10.f, (float)N(5, 50));
		for (float Y = N(2); Y < N(4); Y += St) for (float X = N(1); X < N(3); X += St)
		{
			T += FString::Printf(TEXT("%.0f %.0f"), X, Y); float Z = N(6, 4000);
			for (int32 k = 0; k < 6; ++k) { FHitResult H; if (!GetWorld()->LineTraceSingleByChannel(H, FVector(X, Y, Z), FVector(X, Y, N(7, -1500)), ECC_Pawn, Q)) break; T += FString::Printf(TEXT(" %.0f%s"), H.ImpactPoint.Z, H.ImpactNormal.Z > 0.64f ? TEXT("") : TEXT("w")); Z = H.ImpactPoint.Z - 8; }
			T += TEXT("\n");
		}
		FFileHelper::SaveStringToFile(T, *(FPaths::ProjectSavedDir() / TEXT("Tour/hl.txt"))); TOURSAY(TEXT("Ds: TOUR hlayers written"));
	}
	else if (O == TEXT("hmap"))
	{
		FString T; FCollisionQueryParams Q(NAME_None, true); if (P) Q.AddIgnoredActor(P); const float St = FMath::Max(2.f, (float)N(5, 10));
		for (float Y = N(2); Y < N(4); Y += St) for (float X = N(1); X < N(3); X += St)
		{
			FHitResult H; if (GetWorld()->LineTraceSingleByChannel(H, FVector(X, Y, N(6, 1500)), FVector(X, Y, N(7, -500)), ECC_Pawn, Q))
			{
				FHitResult U; const bool bU = GetWorld()->LineTraceSingleByChannel(U, H.ImpactPoint + FVector(0, 0, 3), H.ImpactPoint + FVector(0, 0, 400), ECC_Pawn, Q);
				T += FString::Printf(TEXT("%.0f %.0f %.1f %s %.0f %s\n"), X, Y, H.ImpactPoint.Z, H.GetComponent() ? *GetNameSafe(H.GetComponent()->GetOwner()) : TEXT("-"), bU ? U.ImpactPoint.Z - H.ImpactPoint.Z : 999.f, bU && U.GetComponent() ? *GetNameSafe(U.GetComponent()->GetOwner()) : TEXT("-"));
			}
			else T += FString::Printf(TEXT("%.0f %.0f nan -\n"), X, Y);
		}
		FFileHelper::SaveStringToFile(T, *(FPaths::ProjectSavedDir() / TEXT("Tour/hm.txt"))); TOURSAY(TEXT("Ds: TOUR hmap written"));
	}
	else if (O == TEXT("probe") && P)
	{
		const UCapsuleComponent* Cap = P->GetCapsuleComponent(); const FVector L = P->GetActorLocation(), F = P->GetActorForwardVector(); FCollisionQueryParams Q(NAME_None, true, P);
		for (const float Up : { 0.f, 45.f })
		{
			FHitResult H; const FCollisionShape S = FCollisionShape::MakeCapsule(Cap->GetScaledCapsuleRadius(), Cap->GetScaledCapsuleHalfHeight());
			if (GetWorld()->SweepSingleByChannel(H, L + FVector(0, 0, Up), L + FVector(0, 0, Up) + F * N(1, 40), FQuat::Identity, ECC_Pawn, S, Q))
			{
				const UStaticMeshComponent* M = Cast<UStaticMeshComponent>(H.GetComponent());
				TOURSAY(TEXT("Ds: TOUR probe up %.0f: %s (%s) at %s normal %s, %.0f cm above the feet, start in it %d"), Up, *GetNameSafe(H.GetActor()), M && M->GetStaticMesh() ? *M->GetStaticMesh()->GetName() : *GetNameSafe(H.GetComponent()), *H.ImpactPoint.ToCompactString(), *H.ImpactNormal.ToCompactString(), H.ImpactPoint.Z - (L.Z - Cap->GetScaledCapsuleHalfHeight()), H.bStartPenetrating);
			}
			else TOURSAY(TEXT("Ds: TOUR probe up %.0f: free"), Up);
		}
	}
	else if (O == TEXT("where")) { if (P) { const FVector L = P->GetActorLocation(); TOURSAY(TEXT("Ds: TOUR where %.0f %.0f %.0f yaw %.0f"), L.X, L.Y, L.Z, P->GetActorRotation().Yaw); } }
	else if (O == TEXT("at") && E) { const ADsObj* T = E->Thing((int32)N(1)); FTransform M; if (!T) TOURSAY(TEXT("Ds: TOUR no object %s"), *A[1]); else if (T->Mark((int32)N(2, 191), M)) Go(M.GetLocation(), M.Rotator().Yaw); else { const FVector D = FRotator(0, N(3), 0).Vector(); Go(T->GetActorLocation() - D * N(4, 110), N(3)); } }
	else if (O == TEXT("by") && E) { FVector At; if (E->Place((int32)N(1), At)) { const FVector D = FRotator(0, N(2), 0).Vector(); Go(At - D * N(3, 150), N(2)); } }
	else if (O == TEXT("who"))
	{
		const ADsFighter* V = E ? E->Who((int32)N(1)) : nullptr; if (!V) { TOURSAY(TEXT("Ds: TOUR %s is not here"), *A[1]); return; } const FVector Fw = V->GetActorForwardVector(), Hd = V->GetMesh()->GetBoneIndex(TEXT("head")) != INDEX_NONE ? V->GetMesh()->GetBoneLocation(TEXT("head")) : V->GetActorLocation() + FVector(0, 0, 70);
		TOURSAY(TEXT("Ds: TOUR %s stands at %s yaw %.0f move %d hidden %d"), *A[1], *V->GetActorLocation().ToCompactString(), V->GetActorRotation().Yaw, V->Cur, V->IsHidden()); Go(V->GetActorLocation() + Fw * (N(2, 200) + 120) - FVector(0, 0, 90), V->GetActorRotation().Yaw + 180);
		if (!Cam) { Cam = GetWorld()->SpawnActor<ACameraActor>(); Cam->GetCameraComponent()->bConstrainAspectRatio = false; } Cam->GetCameraComponent()->SetFieldOfView(50); const FVector At = Hd + Fw * N(2, 200) + FVector(0, 0, 10) + FVector(-Fw.Y, Fw.X, 0) * 40; Cam->SetActorLocationAndRotation(At, (Hd - FVector(0, 0, 25) - At).Rotation()); PC->SetViewTarget(Cam); Wait = 1.2f;
	}
	else if (O == TEXT("key")) { Held = FKey(*A[1]); HeldFor = N(2, 0.1f); PC->InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, Held, IE_Pressed, 1.f, false, FPlatformTime::Cycles64())); Wait = HeldFor + 0.1f; }
	else if (O == TEXT("hold")) { const FKey K(*A[1]); PC->InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, K, N(2, 1) != 0 ? IE_Pressed : IE_Released, N(2, 1), false, FPlatformTime::Cycles64())); }
	else if (O == TEXT("shot")) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Tour") / A[1] + TEXT(".png"), true, false); Wait = 0.3f * UGameplayStatics::GetGlobalTimeDilation(this);   TOURSAY(TEXT("Ds: TOUR you are at %s, offered '%s', life %.0f"), *P->GetActorLocation().ToCompactString(), *P->Action, P->Hp); }
	else if (O == TEXT("boom") && P)
	{
		const UDsBoom* Arm = Cast<UDsBoom>(P->Boom); if (Arm) TOURSAY(TEXT("Ds: TOUR boom %s"), *Arm->Say()); const FVector H = P->GetActorLocation() + FVector(0, 0, 50), D = PC->PlayerCameraManager->GetCameraLocation() - PC->GetControlRotation().Vector() * 200 - H; TArray<FHitResult> L; FCollisionQueryParams Q; Q.AddIgnoredActor(P);
		GetWorld()->SweepMultiByChannel(L, H, H + D, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(14), Q); FHitResult One; GetWorld()->SweepSingleByChannel(One, H, H + D, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(14), Q); L.Add(One);
		for (const FHitResult& X : L) if (X.GetComponent()) { const UStaticMeshComponent* M = Cast<UStaticMeshComponent>(X.GetComponent()); TOURSAY(TEXT("Ds: TOUR boom meets %s / %s (%s) at %.0f cm, block %d, start in it %d, tags %s"), *GetNameSafe(X.GetActor()), *GetNameSafe(X.GetComponent()), M ? *GetNameSafe(M->GetStaticMesh()) : TEXT("-"), X.Distance, X.bBlockingHit, X.bStartPenetrating, X.GetActor() && X.GetActor()->Tags.Num() ? *X.GetActor()->Tags[0].ToString() : TEXT("-")); }
	}
	else if (O == TEXT("rstick")) { for (int32 q = 0; q < 2; ++q) PC->InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, q ? EKeys::Gamepad_RightY : EKeys::Gamepad_RightX, (float)N(q + 1), 0.016f, 1, FPlatformTime::Cycles64())); }

	else if (O == TEXT("cam"))
	{
		if (A.Num() < 5) { PC->SetViewTargetWithBlend(P); return; } if (!Cam) { Cam = GetWorld()->SpawnActor<ACameraActor>(); Cam->GetCameraComponent()->bConstrainAspectRatio = false; Cam->GetCameraComponent()->SetFieldOfView(70); } const FVector At(N(1), N(2), N(3)), To(N(4), N(5), N(6)); Cam->GetCameraComponent()->SetFieldOfView(N(7, 70)); Cam->SetActorLocationAndRotation(At, (To - At).Rotation()); PC->SetViewTarget(Cam); Wait = 0.5f;
	}
	else if (O == TEXT("blur")) { DsOpt::Blur = (int32)N(1); UE_LOG(LogTemp, Display, TEXT("Ds: BLUR %d"), DsOpt::Blur); }
	else if (O == TEXT("spin")) TourSpin = N(1);
	else if (O == TEXT("bladebox") && P->RHand && P->RHand->GetStaticMesh()) { const FBox B = P->RHand->GetStaticMesh()->GetBoundingBox(); TOURSAY(TEXT("Ds: TOUR right hand %s box %s - %s scale %s"), *P->RHand->GetStaticMesh()->GetName(), *B.Min.ToCompactString(), *B.Max.ToCompactString(), *P->RHand->GetRelativeScale3D().ToCompactString()); }
	else if (O == TEXT("blade") && P->RHand) { const FVector W = P->RHand->Bounds.Origin, F = P->GetActorForwardVector(), R = P->GetActorRightVector(); const FVector C = W + F * N(1, 120) + R * N(2, 60) + FVector(0, 0, N(3, 20)); if (!Cam) { Cam = GetWorld()->SpawnActor<ACameraActor>(); Cam->GetCameraComponent()->bConstrainAspectRatio = false; } Cam->GetCameraComponent()->SetFieldOfView(40); Cam->SetActorLocationAndRotation(C, (W - C).Rotation()); PC->SetViewTarget(Cam); }
	else if (O == TEXT("go")) { GoTo = FVector(N(1), N(2), 0); GoFor = N(3, 6); PC->InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, EKeys::W, IE_Pressed, 1.f, false, FPlatformTime::Cycles64())); }
	else if (O == TEXT("yaw")) { PC->SetControlRotation(FRotator(N(2, -12), N(1), 0)); Wait = 0.3f; }
	else if (O == TEXT("flag")) { if (N(2, 1) != 0) Ds::Save.Flags.Add((int32)N(1)); else Ds::Save.Flags.Remove((int32)N(1)); }
	else if (O == TEXT("is")) TOURSAY(TEXT("Ds: TOUR flag %s is %d"), *A[1], E ? E->Flag((int32)N(1)) : Ds::Save.Flags.Contains((int32)N(1)));
	else if (O == TEXT("decal") && A.Num() > 4)
	{
		const FString M = A[1]; UMaterialInterface* Mi = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Ds/dcl/%s.%s"), *M, *M)); const float S = N(5, 1.5f);
		if (ADecalActor* D = Mi ? GetWorld()->SpawnActor<ADecalActor>(FVector(N(2), N(3), N(4)), FRotationMatrix::MakeFromXY(FVector(0, 0, 1), FVector(0, -1, 0)).Rotator()) : nullptr)
		{ UDecalComponent* C = D->GetDecal(); C->SetDecalMaterial(Mi); C->DecalSize = FVector(S * 50 * 4 / 3, S * 50, S * 50); C->SetDecalColor(FLinearColor(FMath::RoundToFloat(S * 100) * 128, FMath::RoundToFloat(S * 100) * 128, FMath::RoundToFloat(S * 100) * 128, 1)); C->MarkRenderStateDirty(); const FRotator Want = FRotationMatrix::MakeFromXY(FVector(0, 0, 1), FVector(0, -1, 0)).Rotator(); D->SetActorRotation(Want); UE_LOG(LogTemp, Display, TEXT("Ds: TOUR decal %s want %s rot %s fwd %s"), *M, *Want.ToString(), *D->GetActorRotation().ToString(), *C->GetForwardVector().ToString());  { FHitResult H; const FVector S0(N(2), N(3), N(4) + 300); FCollisionQueryParams Q; Q.AddIgnoredActor(P); if (GetWorld()->LineTraceSingleByChannel(H, S0, S0 - FVector(0, 0, 800), ECC_Visibility, Q)) { const UPrimitiveComponent* Pc = H.GetComponent(); const UStaticMeshComponent* Sm = Cast<UStaticMeshComponent>(Pc); UMaterialInterface* Mt = Sm ? Sm->GetMaterial(0) : nullptr; TOURSAY(TEXT("Ds: TOUR ground under decal Z=%.1f on %s / %s decals=%d mesh %s material %s base %s"), H.ImpactPoint.Z, *GetNameSafe(H.GetActor()), *GetNameSafe(Pc), Pc ? (int32)Pc->bReceivesDecals : -1, Sm ? *GetPathNameSafe(Sm->GetStaticMesh()) : TEXT("-"), *GetPathNameSafe(Mt), Mt ? *GetPathNameSafe(Mt->GetMaterial()) : TEXT("-")); } else TOURSAY(TEXT("Ds: TOUR no ground under decal")); } }
		else UE_LOG(LogTemp, Warning, TEXT("Ds: TOUR decal %s missing"), *M);
	}
	else if (O == TEXT("wear")) { const int32 Sl = (int32)N(1); if (Sl >= 0 && Sl < 4) { Ds::Save.Arm[Sl] = (int32)N(2); if (P) P->Dress(); } }
	else if (O == TEXT("effect")) DsMagic::Give(P, (int32)N(1), P);
	else if (O == TEXT("firezone")) ADsScene::FireAt(P, FVector(N(1), N(2), N(3)), FVector(N(1), N(2), N(3)), N(4, 300));
	else if (O == TEXT("body") && !(A.IsValidIndex(1) && A[1].IsNumeric())) P->Give(TEXT("@") + (A.IsValidIndex(1) ? A[1] : FString()));
	else if (O == TEXT("hand")) { Ds::Save.R[FMath::Clamp((int32)N(1), 0, 1)] = (int32)N(2); Ds::Save.Weps.AddUnique((int32)N(2)); if (P) P->Dress(); }
	else if (O == TEXT("give")) Ds::Give((int32)N(1), (int32)N(2), (int32)N(3, 1));
	else if (O == TEXT("fxlive")) DsFxRun::Live((A.IsValidIndex(1) ? A[1] : FString(TEXT("f2726"))) + (A.IsValidIndex(2) ? TEXT(" ") + A[2] : FString()));
		else if (O == TEXT("fxreplay")) DsFxRun::Replay(A.IsValidIndex(1) ? A[1] : FString(TEXT("f3580")), (int32)N(2, 1));
	else if (O == TEXT("cast")) {
		Ds::Save.L[Ds::Save.CL] = (int32)N(2, 1); P->Dress(); P->Mp = 9999; const bool bOk = DsMagic::Start(P, (int32)N(1), true); TOURSAY(TEXT("Ds: TOUR cast %d: %s"), (int32)N(1), bOk ? TEXT("started") : TEXT("refused")); }
	else if (O == TEXT("use")) { DsMenuUse::Want = (int32)N(1); TOURSAY(TEXT("Ds: TOUR use %d, have %d, life %.0f, effects %s"), (int32)N(1), Ds::Save.Goods.FindRef((int32)N(1)), P->Hp, *DsMagic::Says(P)); }
	else if (O == TEXT("souls")) Ds::Save.Souls = (int32)N(1);
	else if (O == TEXT("face") && P) { Ds::Save.bStarted = true; Ds::Save.Gender = (int32)N(1); Ds::Save.Face.Take(Ds::Save.Gender, (int32)N(2)); if (A.Num() > 5) { Ds::Save.Face.Side = (int32)N(3); Ds::Save.Face.Must = (int32)N(4); Ds::Save.Face.Chin = (int32)N(5); } P->Dress(); }
	else if (O == TEXT("style") && P) { Ds::Save.bStarted = true; Ds::Save.Walk = (int32)N(1); if (UDsFiles* Fi = UDsFiles::Get(this)) if (N(1) == 1) Fi->StyleB(true); }
	else if (O == TEXT("stick")) { for (int32 q = 0; q < 2; ++q) PC->InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, q ? EKeys::Gamepad_LeftY : EKeys::Gamepad_LeftX, (float)N(q + 1), 0.016f, 1, FPlatformTime::Cycles64())); }
	else if (O == TEXT("arms") && P) { Ds::Save.bStarted = true; Ds::Save.R[Ds::Save.CR] = (int32)N(1); Ds::Save.L[Ds::Save.CL] = (int32)N(2, -1); P->Dress(); }
	else if (O == TEXT("moving") && P) TOURSAY(TEXT("Ds: TOUR moves %d as %d, %.0f cm/s, carries %.1f of %.1f"), P->Cur, P->CurHeld, P->GetVelocity().Size2D(), Ds::Burden(), Ds::MaxBurden());
	else if (O == TEXT("mecam") && P && A.Num() > 4) { const FName Bn(*A[1]); const FVector At = P->GetMesh()->GetSocketLocation(Bn), From = At + P->GetActorRotation().RotateVector(FVector(N(2), N(3), N(4))); if (!Cam) { Cam = GetWorld()->SpawnActor<ACameraActor>(); Cam->GetCameraComponent()->bConstrainAspectRatio = false; } Cam->GetCameraComponent()->SetFieldOfView(N(5, 50)); Cam->SetActorLocationAndRotation(From, (At - From).Rotation()); PC->SetViewTarget(Cam); Wait = 0.2f; }
	else if (O == TEXT("body")) { Ds::Save.bStarted = true;   Ds::Save.bSoulForm = N(1) == 0; P->Dress(); P->Hp = P->HpMax; }
	else if (O == TEXT("god")) { ADsPlayer::bTourAsked = true; ADsPlayer::bTourGod = P->bNoDie = N(1) != 0; P->Soak = N(1) == 1 ? 0 : 1; }
	else if (O == TEXT("clear")) TOURSAY(TEXT("Ds: TOUR the fog has gone"));
	else if (O == TEXT("begin")) { Ds::Begin((int32)N(1, 1), false); Ds::Save.bSoulForm = N(2) != 0; P->Dress(); P->Hp = P->HpMax = Ds::MaxHp(); P->Mp = Ds::MaxMp(); TOURSAY(TEXT("Ds: TOUR a game of class %d begins, life %.0f, %s"), Ds::Save.Class, P->Hp, Ds::Save.bSoulForm ? TEXT("as a soul") : TEXT("in the body")); }
	else if (O == TEXT("tend")) { Ds::Save.Tend[0] = (int32)N(1); Ds::Save.Wait[0] = 0; }
	else if (O == TEXT("record")) { FApp::SetUnfocusedVolumeMultiplier(1); if (N(1) > 0) UAudioMixerBlueprintLibrary::StartRecordingOutput(this, 600); else UAudioMixerBlueprintLibrary::StopRecordingOutput(this, EAudioRecordingExportType::WavFile, A.IsValidIndex(2) ? A[2] : FString(TEXT("tour"))  , FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Tour"))); }
	else if (O == TEXT("mist")) { ADsField::Self = N(1); ADsField::bSelfSet = true; if (A.Num() > 2) ADsField::Lit = N(2); if (A.Num() > 3) ADsField::Cap = N(3); UE_LOG(LogTemp, Display, TEXT("Ds: sprites %d"), ADsField::Shown); }
	else if (O == TEXT("pick"))
	{

		APlayerController* Pk = GetWorld()->GetFirstPlayerController(); int32 Wx = 0, Wy = 0; Pk->GetViewportSize(Wx, Wy); FVector Fr, Di; Pk->DeprojectScreenPositionToWorld(N(1) * Wx, N(2) * Wy, Fr, Di); FCollisionQueryParams Qp(NAME_None, true, P); Qp.bReturnFaceIndex = true; FHitResult H;
		for (int32 k = 0; k < 4; ++k) { if (!GetWorld()->LineTraceSingleByChannel(H, Fr, Fr + Di * 100000, ECC_Visibility, Qp)) { UE_LOG(LogTemp, Display, TEXT("Ds: PICK nothing")); break; } int32 Se = 0; UStaticMeshComponent* Sm = Cast<UStaticMeshComponent>(H.GetComponent()); UMaterialInterface* Mt = H.GetComponent()->GetMaterialFromCollisionFaceIndex(H.FaceIndex, Se); UE_LOG(LogTemp, Display, TEXT("Ds: PICK %s | %s | %s at %s"), *GetNameSafe(H.GetActor()), Sm ? *GetNameSafe(Sm->GetStaticMesh()) : TEXT("-"), *GetNameSafe(Mt), *H.ImpactPoint.ToString()); Fr = H.ImpactPoint + Di * 3; }
	}

	else if (O == TEXT("way"))
	{
		const FVector Up(0, 0, 95), From(N(1), N(2), N(3)), To(N(4), N(5), N(6)); FHitResult H; const FCollisionQueryParams Cq(NAME_None, false, PC->GetPawn());
		const bool bHit = GetWorld()->SweepSingleByChannel(H, From + Up, To + Up, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(30, 80), Cq);
		TOURSAY(TEXT("Ds: TOUR way %s"), bHit ? *FString::Printf(TEXT("stopped after %.0f cm by %s at %s"), H.Distance, *GetNameSafe(H.GetActor()), *H.ImpactPoint.ToCompactString()) : TEXT("free"));
	}
	else if (O == TEXT("open") && E) { if (ADsObj* X = E->Thing((int32)N(1))) X->End((int32)N(2, 1)); }
	else if (O == TEXT("fx")) { const FVector F = P->GetActorForwardVector(), Rs = P->GetActorRightVector(); if (A[1] == TEXT("shot")) ADsShot::Loose(P, (int32)N(2), P->GetActorLocation() + F * N(3) + Rs * N(4) + FVector(0, 0, N(7, 40)), P->GetActorLocation() + F * N(5) + Rs * N(6) + FVector(0, 0, N(7, 40)), FVector::ZeroVector); else ADsField::Play(P, A[1], P->GetActorLocation() + F * N(2) + FVector(0, 0, N(3)), (-F).Rotation() + FRotator(0, -90, 0)); }
	else if (O == TEXT("fxcam")) { const FVector C = PC->PlayerCameraManager->GetCameraLocation(); const FRotator R = PC->PlayerCameraManager->GetCameraRotation(); const FVector Q = C + R.Vector() * N(2); TOURSAY(TEXT("Ds: TOUR effect %s nr %d"), *A[1], ADsField::Play(P, A[1], Q + FVector(0, 0, N(3)), FRotator(0, R.Yaw, 0))); }
	else if (O == TEXT("fxon")) ADsField::Play(P, A[1], P->GetMesh()->GetComponentLocation(), P->GetActorRotation(), P->GetMesh());
	else if (O == TEXT("loose")) ADsShot::Loose(P, (int32)N(1), P->Chest() + P->GetActorForwardVector() * 60, P->Chest() + P->GetActorForwardVector() * N(2) + FVector(0, 0, N(3)), FVector(10, 0, 0));
	else if (O == TEXT("around"))
	{
		const FVector Pt(N(1), N(2), N(3)); const float R = N(4, 200); int32 k = 0;
		for (TObjectIterator<ULocalLightComponent> I; I; ++I) if (I->GetWorld() == GetWorld() && I->IsRegistered() && FVector::Dist(Pt, I->GetComponentLocation()) < I->AttenuationRadius + R)
			UE_LOG(LogTemp, Display, TEXT("Ds: AROUND lamp %s at %.0f %.0f %.0f: %.3f units %d, reach %.0f, colour %s, visible %d %d, shadow %d, groups %d%d%d, mega %d, falloff %d %.2f, size %.1f %.1f, picture %s"), I->GetOwner() ? *I->GetOwner()->GetClass()->GetName() : TEXT("-"), I->GetComponentLocation().X, I->GetComponentLocation().Y, I->GetComponentLocation().Z, I->Intensity, (int32)I->IntensityUnits, I->AttenuationRadius, *I->GetLightColor().ToString(), I->IsVisible(), I->bAffectsWorld, I->CastShadows, I->LightingChannels.bChannel0, I->LightingChannels.bChannel1, I->LightingChannels.bChannel2, I->bAllowMegaLights, I->IsA<UPointLightComponent>() ? CastChecked<UPointLightComponent>(*I)->bUseInverseSquaredFalloff : -1, I->IsA<UPointLightComponent>() ? CastChecked<UPointLightComponent>(*I)->LightFalloffExponent : 0.f, I->IsA<UPointLightComponent>() ? CastChecked<UPointLightComponent>(*I)->SourceRadius : 0.f, I->IsA<UPointLightComponent>() ? CastChecked<UPointLightComponent>(*I)->SoftSourceRadius : 0.f, *GetNameSafe(I->LightFunctionMaterial));
		for (TObjectIterator<UStaticMeshComponent> I; I; ++I) if (I->GetWorld() == GetWorld() && I->IsRegistered() && I->GetStaticMesh() && I->Bounds.GetBox().ComputeSquaredDistanceToPoint(Pt) < R * R && ++k < 200)
		{
			FString M; for (int32 m = 0; m < I->GetNumMaterials(); ++m) if (UMaterialInterface* X = I->GetMaterial(m)) M += FString::Printf(TEXT(" %s<%s b%d s%d"), *X->GetName(), *GetNameSafe(X->GetBaseMaterial()), (int32)X->GetBlendMode(), (int32)X->IsTwoSided());
			UE_LOG(LogTemp, Display, TEXT("Ds: AROUND shape %s in %s size %s: seen %d hidden %d shadow %d hiddenshadow %d rays %d, groups %d%d%d,%s"), *(I->GetStaticMesh()->GetPathName().Contains(TEXT("clean.")) ? I->GetStaticMesh()->GetName() : I->GetStaticMesh()->GetName()), I->GetOwner() ? *I->GetOwner()->GetName() : TEXT("-"), *I->Bounds.BoxExtent.ToCompactString(), I->IsVisible(), I->bHiddenInGame, I->CastShadow, I->bCastHiddenShadow, I->bVisibleInRayTracing, I->LightingChannels.bChannel0, I->LightingChannels.bChannel1, I->LightingChannels.bChannel2, *M);
		}
	}
	else if (O == TEXT("unlit"))
	{
		const FVector Lp(N(1), N(2), N(3)); int32 Kl = 0; for (TObjectIterator<ULightComponent> I; I; ++I) if (I->GetWorld() == GetWorld() && I->IsRegistered() && FVector::Dist(I->GetComponentLocation(), Lp) < N(4)) { I->SetVisibility(false); I->SetIntensity(0); ++Kl; }
		UE_LOG(LogTemp, Display, TEXT("Ds: TOUR %d lamps are out"), Kl);
	}
	else if (O == TEXT("shared"))
	{
		if (UMaterialParameterCollection* C = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Ds/sky/C_look.C_look"))) UKismetMaterialLibrary::SetScalarParameterValue(GetWorld(), C, FName(*A[1]), (float)N(2));
	}
	else if (O == TEXT("cmd")) { FString Q; for (int32 q = 1; q < A.Num(); ++q) Q += A[q] + TEXT(" "); PC->ConsoleCommand(Q); }
	else if (O == TEXT("doors")) { for (TActorIterator<ADsFog> I(GetWorld()); I; ++I) I->Set(true, true); }
	else if (O == TEXT("try")) { if (ADsLook* Lo = ADsLook::Get(GetWorld())) Lo->Try.Add(A[1], (float)N(2)); }
	else if (O == TEXT("look")) { TArray<float> Lk; for (int32 q = 1; q < A.Num() && q < 17; ++q) Lk.Add((float)N(q)); ADsWorld::Light(GetWorld(), Lk); }
	else if (O == TEXT("lamp")) { if (Lamp) { Lamp->DestroyComponent(); Lamp = nullptr; } if (N(1) > 0) { Lamp = NewObject<UPointLightComponent>(this); Lamp->RegisterComponent(); Lamp->SetMobility(EComponentMobility::Movable); Lamp->SetIntensityUnits(ELightUnits::Candelas); Lamp->SetIntensity(N(1)); Lamp->SetAttenuationRadius(1500); Lamp->SetCastShadows(false); Lamp->SetWorldLocation(PC->PlayerCameraManager->GetCameraLocation()); } }
	else if (O == TEXT("see") && E) { FVector At; if (E->Place((int32)N(1), At)) { const ADsFighter* V = E->Who((int32)N(1)); if (V) At = V->GetActorLocation() - FVector(0, 0, 90); TOURSAY(TEXT("Ds: TOUR sees %s at %s, turned %.0f, hidden %d"), V ? *V->Chr : TEXT("a place"), *At.ToString(), V ? V->GetActorRotation().Yaw : 0., V ? int32(V->IsHidden()) : 0); const FVector D = FRotator(0, N(2) + (V ? V->GetActorRotation().Yaw : 0), 0).Vector(); if (!Cam) { Cam = GetWorld()->SpawnActor<ACameraActor>(); Cam->GetCameraComponent()->bConstrainAspectRatio = false; } Cam->GetCameraComponent()->SetFieldOfView(60); const FVector To = At + FVector(0, 0, N(4, 100)), From = To + D * N(3, 300); Cam->SetActorLocationAndRotation(From, (To - From).Rotation()); PC->SetViewTarget(Cam); Wait = 0.5f; } }
	else if (O == TEXT("watch")) Watch = (int32)N(1);
	else if (O == TEXT("fxaround") || O == TEXT("hulls")) { if (O == TEXT("hulls")) UDsHull::Check(GetWorld()); else if (const ADsField* Fi = ADsField::Of(P)) Fi->Around(P->GetActorLocation(), N(1, 300)); }
	else if (O == TEXT("list")) { for (TActorIterator<ADsEnemy> I(GetWorld()); I; ++I) if (!I->bDead && FVector::Dist(I->GetActorLocation(), P->GetActorLocation()) < N(1, 3000)) TOURSAY(TEXT("Ds: TOUR enemy %s ent %d at %s yaw %.0f move %d guard %d"), *I->Chr, I->Ent, *I->GetActorLocation().ToCompactString(), I->GetActorRotation().Yaw, I->Cur, I->bGuard); }
	else if (O == TEXT("hurt") && E) { if (ADsFighter* V = E->Who((int32)N(1))) { FDsBlow B; B.Phys = 1; B.Fire = N(3); if (N(4) > 0) P->SetActorLocation(V->GetActorLocation() - V->GetActorForwardVector() * N(4)); V->Hp = FMath::Max(1.f, V->Hp - V->HpMax * N(2) + 1); V->Take(B, P, V->Chest()); } }
	else if (O == TEXT("boss")) { ADsFighter* Near = nullptr; for (const auto& F : ADsFighter::All()) if (ADsFighter* V = F.Get()) if ((V->Chr == TEXT("c1030") || V->Chr == TEXT("c5001") || V->Chr == TEXT("c5010")) && (!Near || FVector::DistSquared(V->GetActorLocation(), P->GetActorLocation()) < FVector::DistSquared(Near->GetActorLocation(), P->GetActorLocation()))) Near = V;   if (ADsFighter* V = Near) { V->SetActorTickEnabled(true); if (ADsEnemy* Bo = Cast<ADsEnemy>(V)) if (!Bo->bDead) { Bo->bAlert = true; Bo->Target = P; } if (N(1)) { const FName Bn = V->Chr == TEXT("c5001") ? TEXT("core") : TEXT("head"); const FVector T = V->GetMesh()->GetSocketLocation(Bn) + FVector(0, 0, N(3)), C = T + V->GetActorForwardVector() * N(1) + FVector(0, 0, N(2)); One({ TEXT("cam"), FString::SanitizeFloat(C.X), FString::SanitizeFloat(C.Y), FString::SanitizeFloat(C.Z), FString::SanitizeFloat(T.X), FString::SanitizeFloat(T.Y), FString::SanitizeFloat(T.Z), FString::SanitizeFloat(N(4) > 0 ? N(4) : 60) }); } else { V->bNoDie = false; V->Hp = 0; V->Die(P); } TOURSAY(TEXT("Ds: TOUR boss at %s, ticks %d, move %d at %.2f of %.2f, layers %d, life %.0f"), *V->GetActorLocation().ToCompactString(), V->IsActorTickEnabled(), V->Cur, V->Now(), V->CurLen(), V->Layers.Num(), V->Hp); } }
	else if (O == TEXT("hitbone") && A.Num() > 3) { if (ADsFighter* V = Whom((int32)N(1))) { FDsBlow B; B.Phys = N(3); B.Lvl = 0; const FName Bn(*A[2]); const FVector At = V->GetMesh()->DoesSocketExist(Bn) ? V->GetMesh()->GetSocketLocation(Bn) : V->Chest(); const float Wy = FMath::DegreesToRadians(N(4)); const DsJiggle::FWay Way(A.Num() > 4 ? V->GetActorRightVector() * FMath::Sin(Wy) - V->GetActorForwardVector() * FMath::Cos(Wy) : FVector::ZeroVector); V->Take(B, P, At); TOURSAY(TEXT("Ds: TOUR hits %s on %s, %.0f left, move %d"), *V->Chr, *A[2], V->Hp, V->Cur); } }
	else if (O == TEXT("mind") && A.Num() > 2) { if (ADsEnemy* V = Cast<ADsEnemy>(Whom((int32)N(1)))) { V->bLogic = N(2) > 0; TOURSAY(TEXT("Ds: TOUR %s %s"), *V->Chr, V->bLogic ? TEXT("thinks") : TEXT("only stands there")); } }
	else if (O == TEXT("clip")) P->Do((int32)N(1), 0.1f);
	else if (O == TEXT("slow")) { UGameplayStatics::SetGlobalTimeDilation(this, N(1, 1)); TOURSAY(TEXT("Ds: TOUR time runs at %.2f"), N(1, 1)); }
	else if (O == TEXT("eclip") && A.Num() > 2) { if (ADsFighter* V = Whom((int32)N(1))) { V->Do((int32)N(2), 0.1f); TOURSAY(TEXT("Ds: TOUR %s plays %d"), *V->Chr, V->Cur); } }
	else if (O == TEXT("pcam") && A.Num() > 4) { if (ADsFighter* V = Whom((int32)N(1))) { const FVector Me = P->GetActorLocation(), Fw = ((V->GetActorLocation() - Me) * FVector(1, 1, 0)).GetSafeNormal(), Rt(-Fw.Y, Fw.X, 0); const FVector From = Me - Fw * N(2) + Rt * N(3) + FVector(0, 0, N(4)), To = Me + Fw * N(6, 300); if (!Cam) { Cam = GetWorld()->SpawnActor<ACameraActor>(); Cam->GetCameraComponent()->bConstrainAspectRatio = false; } Cam->GetCameraComponent()->SetFieldOfView(N(5, 60)); Cam->SetActorLocationAndRotation(From, (To - From).Rotation()); PC->SetViewTarget(Cam); Wait = 0.2f; } }
	else if (O == TEXT("bonecamp") && A.Num() > 5) { if (ADsFighter* V = Whom((int32)N(1))) { const FName Bn(*A[2]); const FVector At = V->GetMesh()->DoesSocketExist(Bn) ? V->GetMesh()->GetSocketLocation(Bn) : V->Chest(); const FVector To = ((P->GetActorLocation() - At) * FVector(1, 1, 0)).GetSafeNormal(), Rt(-To.Y, To.X, 0); const FVector From = At + To * N(3) + Rt * N(4) + FVector(0, 0, N(5)); if (!Cam) { Cam = GetWorld()->SpawnActor<ACameraActor>(); Cam->GetCameraComponent()->bConstrainAspectRatio = false; } Cam->GetCameraComponent()->SetFieldOfView(N(6, 50)); Cam->SetActorLocationAndRotation(From, (At - From).Rotation()); PC->SetViewTarget(Cam); Wait = 0.2f; TOURSAY(TEXT("Ds: TOUR camera at %s looks at %s"), *From.ToCompactString(), *At.ToCompactString()); } }
	  else if (O == TEXT("metal") && A.Num() > 2) { if (ADsFighter* V = Whom((int32)N(1))) { int32 K = 0; TInlineComponentArray<UMeshComponent*> Ms(V); for (UMeshComponent* X : Ms) for (int32 I = 0; I < X->GetNumMaterials(); ++I) if (UMaterialInstanceDynamic* D = X->CreateDynamicMaterialInstance(I)) { D->SetScalarParameterValue(TEXT("Metal"), (float)N(2)); ++K; } TOURSAY(TEXT("Ds: TOUR metal %d: %d surfaces"), (int32)N(1), K); } }
	else if (O == TEXT("bonecam") && A.Num() > 5) { if (ADsFighter* V = Whom((int32)N(1))) { const FName Bn(*A[2]); const FVector At = V->GetMesh()->DoesSocketExist(Bn) ? V->GetMesh()->GetSocketLocation(Bn) : V->Chest(); const FVector From = At + V->GetActorRotation().RotateVector(FVector(N(3), N(4), N(5))); if (!Cam) { Cam = GetWorld()->SpawnActor<ACameraActor>(); Cam->GetCameraComponent()->bConstrainAspectRatio = false; } Cam->GetCameraComponent()->SetFieldOfView(N(6, 50)); Cam->SetActorLocationAndRotation(From, (At - From).Rotation()); PC->SetViewTarget(Cam); Wait = 0.2f; } }

	else if (O == TEXT("floor")) { if (A.Num() == 3) {
		if (ADsFighter* V = Whom((int32)N(1))) { V->GetMesh()->SetCastShadow(N(2) != 0); TInlineComponentArray<UPrimitiveComponent*> Cs; V->GetComponents(Cs); for (UPrimitiveComponent* C : Cs) TOURSAY(TEXT("Ds: TOUR part %s shadow %d hidden %d visible %d"), *C->GetName(), C->CastShadow, C->bCastHiddenShadow, C->IsVisible());
			FVector L(-0.38, 0.71, -0.59); for (TActorIterator<ADirectionalLight> I(GetWorld()); I; ++I) { L = I->GetActorForwardVector(); TOURSAY(TEXT("Ds: TOUR sun goes %s strength %.3f shadows %d distance %.0f"), *L.ToString(), I->GetLightComponent()->Intensity, I->GetLightComponent()->CastShadows, Cast<UDirectionalLightComponent>(I->GetLightComponent())->DynamicShadowDistanceMovableLight); }
			const USkeletalMeshComponent* M = V->GetMesh(); for (int32 b = 0; b < M->GetNumBones(); b += 6) { FHitResult Hf; FCollisionQueryParams Qp; Qp.AddIgnoredActor(V); const FVector S = M->GetSocketLocation(M->GetBoneName(b)); const bool bHit = GetWorld()->LineTraceSingleByChannel(Hf, S - L * 50, S - L * 60000, ECC_Visibility, Qp); const UStaticMeshComponent* Mc = Cast<UStaticMeshComponent>(Hf.GetComponent()); TOURSAY(TEXT("Ds: TOUR to the sun from %s %s: %s at %.0f"), *M->GetBoneName(b).ToString(), *S.ToCompactString(), !bHit ? TEXT("free") : Mc && Mc->GetStaticMesh() ? *Mc->GetStaticMesh()->GetName() : TEXT("something"), Hf.Distance); } }
		return; } if (A.Num() > 5) {
		TMap<FString, int32> Who; const int32 Nn = (int32)N(4, 8); const float St = N(5, 80); for (int32 y = 0; y < Nn; ++y) { FString L; for (int32 x = 0; x < Nn; ++x) for (ECollisionChannel Ch : { ECC_Visibility, ECC_Pawn }) { FHitResult Hf; FCollisionQueryParams Qp; for (const auto& Fi : ADsFighter::All()) if (Fi.IsValid()) Qp.AddIgnoredActor(Fi.Get()); const FVector S(N(1) + (x - Nn / 2) * St, N(2) + (y - Nn / 2) * St, N(3)); const bool bHit = GetWorld()->LineTraceSingleByChannel(Hf, S + FVector(0, 0, 250), S - FVector(0, 0, 450), Ch, Qp); L += bHit ? FString::Printf(TEXT("%s%.0f"), Ch == ECC_Pawn ? TEXT("/") : TEXT(" "), Hf.ImpactPoint.Z - N(3)) : Ch == ECC_Pawn ? TEXT("/-") : TEXT(" -"); if (bHit && Hf.GetComponent()) { const UStaticMeshComponent* Mc = Cast<UStaticMeshComponent>(Hf.GetComponent()); ++Who.FindOrAdd((Ch == ECC_Pawn ? TEXT("pawn ") : TEXT("sight ")) + (Mc && Mc->GetStaticMesh() ? Mc->GetStaticMesh()->GetName() : Hf.GetComponent()->GetName())); } } TOURSAY(TEXT("Ds: TOUR under %s"), *L); }
		for (const auto& W : Who) TOURSAY(TEXT("Ds: TOUR under meets %s %d times"), *W.Key, W.Value);
			return; } FHitResult Hf; FCollisionQueryParams Qp; Qp.AddIgnoredActor(P); const FVector S(N(1), N(2), N(3) + 150), T(N(1), N(2), N(3) - 300); const bool bHit = GetWorld()->LineTraceSingleByChannel(Hf, S, T, ECC_Pawn, Qp); TOURSAY(TEXT("Ds: TOUR floor %s %s at %.0f %.0f %.0f: %s"), bHit ? TEXT("yes") : TEXT("NONE"), A.Num() > 4 ? *A[4] : TEXT(""), N(1), N(2), N(3), bHit && Hf.GetComponent() ? *Hf.GetComponent()->GetOwner()->GetName() : TEXT("-"));
		FHitResult Hg; Qp.bReturnFaceIndex = true; if (ADsField::Feet(GetWorld(), Hg, S, T, Qp)) { const UStaticMeshComponent* On = Cast<UStaticMeshComponent>(Hg.GetComponent()); TOURSAY(TEXT("Ds: TOUR feet feel %s, %.1f cm above the walkers' floor: %s"), On ? *GetNameSafe(On->GetStaticMesh()) : *GetNameSafe(Hg.GetComponent()), Hg.ImpactPoint.Z - Hf.ImpactPoint.Z, *ADsField::Ground(GetWorld(), Hg)); } }
	else if (O == TEXT("hop")) { ADsFighter* Bs = nullptr; double Bd = 1e12; for (const auto& F : ADsFighter::All()) if (ADsFighter* V = F.Get()) if (V->Chr == TEXT("c5000") && (!V->bDead || N(1)) && FVector::DistSquared(V->GetActorLocation(), P->GetActorLocation()) < Bd) { Bd = FVector::DistSquared(V->GetActorLocation(), P->GetActorLocation()); Bs = V; } if (Bs) { if (N(1)) { const FVector T = Bs->GetMesh()->GetComponentLocation() + FVector(0, 0, 40), C = T + (P->GetActorLocation() - T).GetSafeNormal2D() * N(1) + FVector(0, 0, N(2)); One({ TEXT("cam"), FString::SanitizeFloat(C.X), FString::SanitizeFloat(C.Y), FString::SanitizeFloat(C.Z), FString::SanitizeFloat(T.X), FString::SanitizeFloat(T.Y), FString::SanitizeFloat(T.Z) }); } else { Bs->Hp = 0; Bs->Die(P); } } }
	else if (O == TEXT("die")) { ADsPlayer::bTourAsked = true; ADsPlayer::bTourGod = P->bNoDie = false; P->Hp = 0; P->Die(nullptr); } else if (O == TEXT("burn")) { P->Burn(); if (E) for (const auto& F : ADsFighter::All()) if (F.IsValid() && F.Get() != P && !F->bDead && FVector::Dist(F->GetActorLocation(), P->GetActorLocation()) < N(1)) F->Burn(); } else if (O == TEXT("oil")) P->Grease(N(1, 60));

	else if (O == TEXT("lift")) { FHitResult Hu; FCollisionQueryParams Qu; Qu.AddIgnoredActor(P); const FVector L0 = P->GetActorLocation(); const float Up = N(1) * 100, Room = GetWorld()->LineTraceSingleByChannel(Hu, L0, L0 + FVector(0, 0, Up + 100), ECC_Pawn, Qu) ? Hu.Distance - 100 : Up; P->SetActorLocation(L0 + FVector(0, 0, FMath::Min(Up, Room)), false, nullptr, ETeleportType::TeleportPhysics); TOURSAY(TEXT("Ds: TOUR lifted %.0f cm of %.0f"), FMath::Min(Up, Room), Up); }

	else if (O == TEXT("blow")) { FDsBlow B; B.Lvl = (int32)N(1); B.Phys = N(3, 5000); if (N(4) > 0) { B.Fire = B.Phys; B.bShot = true; } P->Take(B, nullptr, P->Chest() + FRotator(0, P->GetActorRotation().Yaw + N(2), 0).Vector() * 200); TOURSAY(TEXT("Ds: TOUR a blow of level %d, plays %d, life %.0f"), B.Lvl, P->Cur, P->Hp); }
	else if (O == TEXT("behind"))
	{
		ADsEnemy* V = nullptr; double Bd = 1e12; for (TActorIterator<ADsEnemy> I(GetWorld()); I; ++I) if (!I->bDead && !I->bAway && I->Info && I->Info->Souls > 0 && I->Team != P->Team) { const double D = FVector::DistSquared(I->GetActorLocation(), P->GetActorLocation()); if (D < Bd) { Bd = D; V = *I; } }
		if (V) { const FVector D = V->GetActorForwardVector().GetSafeNormal2D(); Go(V->GetActorLocation() - D * N(1, 120) - FVector(0, 0, 90), D.Rotation().Yaw); TOURSAY(TEXT("Ds: TOUR behind %s"), *V->Chr); }
	}
	else if (O == TEXT("slay"))
	{
		ADsEnemy* V = nullptr; double Bd = 1e12; for (TActorIterator<ADsEnemy> I(GetWorld()); I; ++I) if (!I->bDead && !I->bAway && I->Info && I->Info->Souls > 0 && I->Team != P->Team) { const double D = FVector::DistSquared(I->GetActorLocation(), P->GetActorLocation()); if (D < Bd) { Bd = D; V = *I; } }
		if (V && N(1) > 0) { const FVector D = V->GetActorForwardVector(); Go(V->GetActorLocation() + D * N(1) - FVector(0, 0, 90), (-D).Rotation().Yaw); } else if (V) { V->Hp = 0; V->Die(P); }
	}
	else if (O == TEXT("mark") && Cam) { FHitResult H; FCollisionQueryParams Q; Q.AddIgnoredActor(P); const FVector C0 = Cam->GetActorLocation(), T0 = TourWall + TourOff * 20 + FVector(0, 0, N(2)); if (GetWorld()->LineTraceSingleByChannel(H, T0, T0 - TourOff * 80, ECC_Visibility, Q)) { ADsField::Play(P, A[1], H.ImpactPoint, FRotator(0, H.ImpactNormal.Rotation().Yaw - 90, 0)); TOURSAY(TEXT("Ds: TOUR mark on %s"), *GetNameSafe(H.GetActor())); } }
	else if (O == TEXT("burst")) { Swing = A[1]; SwingN = 0; SwingT = 0; }
	else if (O == TEXT("strike")) { ADsEnemy* V = nullptr; double Bd = 1e12; for (TActorIterator<ADsEnemy> I(GetWorld()); I; ++I) if (!I->bDead && !I->bAway && I->Team != P->Team) { const double D = FVector::DistSquared(I->GetActorLocation(), P->GetActorLocation()); if (D < Bd) { Bd = D; V = *I; } } if (V) { FDsBlow B; B.Phys = 5; const FVector D = (P->GetActorLocation() - V->GetActorLocation()).GetSafeNormal2D(); V->bGuard = N(1) > 0; V->Take(B, P, V->Chest() + D * 25); TOURSAY(TEXT("Ds: TOUR strikes %s of stuff %d"), *V->Chr, V->Made()); } }
	else if (O == TEXT("page")) DsFogPage::Force = N(1);
	else if (O == TEXT("kill") && !E) { for (TActorIterator<ADsEnemy> I(GetWorld()); I; ++I) if (I->Ent == (int32)N(1) && !I->bDead) { I->Hp = 0; I->Die(P); } }
	else if (O == TEXT("kill") && E) { if (ADsFighter* V = E->Who((int32)N(1))) if (!V->bDead) { V->Hp = 0; V->Die(P); } }
	else if (O == TEXT("obj") && E) { if (const ADsObj* T0 = E->Thing((int32)N(1))) if (USkeletalMeshComponent* C = T0->FindComponentByClass<USkeletalMeshComponent>()) { const FName Bl = C->GetBoneName(C->GetNumBones() - 1); TOURSAY(TEXT("Ds: TOUR its body: visible %d hidden %d actor hidden %d ticks %d, drawn %.2f s ago, box at %s size %s, bone %s at %s, %d bones worked out of %d, surface %s, streamed %d"), C->IsVisible(), C->bHiddenInGame, T0->IsHidden(), C->IsComponentTickEnabled(), GetWorld()->GetTimeSeconds() - C->GetLastRenderTimeOnScreen(), *C->Bounds.Origin.ToCompactString(), *C->Bounds.BoxExtent.ToCompactString(), *Bl.ToString(), *C->GetBoneLocation(Bl).ToCompactString(), C->GetComponentSpaceTransforms().Num(), C->GetNumBones(), *GetNameSafe(C->GetMaterial(0)), C->GetPredictedLODLevel()); } if (const ADsObj* T = E->Thing((int32)N(1))) TOURSAY(TEXT("Ds: TOUR object %d %s move %d %.2f of %.2f shown %d solid %d broken %d at %s box %s"), T->Id, *T->Model, T->Cur, T->T, T->L, T->bShown, T->bSolid, T->bBroken, *T->GetActorLocation().ToCompactString(), *T->Space().ToString()); else TOURSAY(TEXT("Ds: TOUR no object %s"), *A[1]); }
	else if (O == TEXT("smash")) { if (ADsBreak* B = ADsBreak::Of(GetWorld())) { const int32 i = B->At(P->GetActorLocation() - FVector(0, 0, 60), N(1, 300)); UE_LOG(LogTemp, Display, TEXT("Ds: TOUR breaks %d"), i); if (i >= 0) B->Smash(i, P->GetActorLocation(), P); } }
	else if (O == TEXT("item"))
	{
		TArray<ADsPickup*> L; for (TActorIterator<ADsPickup> I(GetWorld()); I; ++I) L.Add(*I); L.Sort([](const ADsPickup& X, const ADsPickup& Y) { return X.Tag != Y.Tag ? X.Tag < Y.Tag : X.GetActorLocation().X < Y.GetActorLocation().X; });
		if (A.Num() < 2) { for (int32 i = 0; i < L.Num(); ++i) TOURSAY(TEXT("Ds: TOUR item %d '%s' %s x%d at %s off %d use %s"), i, *L[i]->Tag, *Ds::NameOf(L[i]->Cat, L[i]->ItemId), L[i]->Num, *L[i]->GetActorLocation().ToCompactString(), L[i]->bOff, *L[i]->Use.ToCompactString()); }
		else if (const int32 Nr = A[1].IsNumeric() ? (int32)N(1) : L.IndexOfByPredicate([&A](const ADsPickup* X) { return X->Tag == A[1]; }); L.IsValidIndex(Nr))
		{
			const ADsPickup* K = L[Nr]; const FVector T = K->Use.IsZero() ? K->GetActorLocation() : K->Use; FCollisionQueryParams Q; Q.AddIgnoredActor(P); Q.AddIgnoredActor(K); bool bGot = false;
			for (const float R : { N(2, 100), N(2, 100) * 0.6f, N(2, 100) * 1.4f }) for (int32 k = 0; k < 16 && !bGot; ++k)
			{
				const FVector Off = FRotator(0, k * 22.5f, 0).Vector() * R; FHitResult H; if (!GetWorld()->LineTraceSingleByChannel(H, T + Off + FVector(0, 0, 90), T + Off - FVector(0, 0, 260), ECC_WorldStatic, Q) || H.ImpactNormal.Z < 0.7f) continue;
				const FVector C = H.Location + FVector(0, 0, 98); if (GetWorld()->OverlapBlockingTestByChannel(C, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(32, 90), Q) || GetWorld()->LineTraceTestByChannel(C, T + FVector(0, 0, 25), ECC_WorldStatic, Q)) continue;
				bGot = true; Go(H.Location, (-Off).Rotation().Yaw); PC->SetControlRotation(FRotator(-25, (-Off).Rotation().Yaw, 0));
			}
			TOURSAY(TEXT("Ds: TOUR item %d '%s' %s, room to stand %d"), Nr, *K->Tag, *Ds::NameOf(K->Cat, K->ItemId), bGot);
		}
		else TOURSAY(TEXT("Ds: TOUR no item %s"), *A[1]);
	}
	else if (O == TEXT("block"))
	{
		const FVector C = PC->PlayerCameraManager->GetCameraLocation(), T = P->GetActorLocation() + FVector(0, 0, 55); const FBox Seg = FBox(TArray<FVector>{ C, T }); TOURSAY(TEXT("Ds: TOUR camera at %s, you at %s"), *C.ToCompactString(), *T.ToCompactString());
		for (TObjectIterator<UPrimitiveComponent> I; I; ++I) if (I->GetWorld() == GetWorld() && I->IsVisible() && I->GetOwner() != P && I->Bounds.GetBox().Intersect(Seg)){
			FHitResult F; FCollisionQueryParams Y; Y.bTraceComplex = true; const bool bF = I->LineTraceComponent(F, C, T, Y); const float dF = F.Distance; const FVector nF = F.ImpactNormal; const bool bB = I->LineTraceComponent(F, T, C, Y); const UStaticMeshComponent* X = Cast<UStaticMeshComponent>(*I); if (I->Bounds.SphereRadius > 3000 && !bF && !bB && !X) continue;
			if (bF || bB || I->Bounds.SphereRadius > 3000) TOURSAY(TEXT("Ds: TOUR   %s: from camera %d at %.0f facing %s, from you %d at %.0f, size %.0f, collision %d, mesh %s"), *I->GetOwner()->GetName(), bF, dF, *nF.ToCompactString(), bB, F.Distance, I->Bounds.SphereRadius, (int32)I->GetCollisionEnabled(), X && X->GetStaticMesh() ? *X->GetStaticMesh()->GetName() : TEXT("-"));
			if (I->Bounds.SphereRadius > 3000) continue;
			const UStaticMeshComponent* M = Cast<UStaticMeshComponent>(*I); FHitResult H; FCollisionQueryParams Q; Q.bTraceComplex = true; const bool b1 = I->LineTraceComponent(H, C, T, Q); const float d1 = H.Distance; Q.bTraceComplex = false; const bool b2 = I->LineTraceComponent(H, C, T, Q);
			TOURSAY(TEXT("Ds: TOUR   %s of %s, mesh %s, collision %d camera %d, exact %d at %.0f, simple %d at %.0f"), *I->GetName(), *I->GetOwner()->GetName(), M && M->GetStaticMesh() ? *M->GetStaticMesh()->GetName() : TEXT("-"), (int32)I->GetCollisionEnabled(), (int32)I->GetCollisionResponseToChannel(ECC_Camera), b1, d1, b2, H.Distance);
		}
	}
	else if (O == TEXT("skins"))
	{
		struct FBad { int32 N = 0; FString At; }; TMap<FString, FBad> Bad; int32 Seen = 0; const UMaterial* Grey = UMaterial::GetDefaultMaterial(MD_Surface);
		for (TObjectIterator<UMeshComponent> I; I; ++I)
		{
			UMeshComponent* C = *I; if (C->GetWorld() != GetWorld() || !C->IsRegistered() || !C->IsVisible() || C->bHiddenInGame || !C->GetOwner() || C->GetOwner()->IsHidden()) continue;
			const USkinnedMeshComponent* K = Cast<USkinnedMeshComponent>(C); const UStaticMeshComponent* S = Cast<UStaticMeshComponent>(C); const UObject* Mesh = K ? (const UObject*)K->GetSkinnedAsset() : S ? (const UObject*)S->GetStaticMesh() : nullptr; if (!Mesh) continue;
			const bool bNanite = S && S->GetStaticMesh()->HasValidNaniteData(); const TArray<FName> Slots = C->GetMaterialSlotNames();
			for (int32 i = 0; i < C->GetNumMaterials(); ++i)
			{
				++Seen; const UMaterialInterface* M = C->GetMaterial(i); const UMaterial* B = M ? M->GetMaterial() : nullptr; const FString From = B ? B->GetPathName() : FString(); FString Why;
				if (!M || !B) Why = TEXT("NO SURFACE"); else if (B == Grey || From.StartsWith(TEXT("/InterchangeAssets/")) || (From.StartsWith(TEXT("/Engine/")) && !From.StartsWith(TEXT("/Engine/Transient")))) Why = TEXT("STAND-IN ") + B->GetName();
				else if (K && !M->CheckMaterialUsage_Concurrent(MATUSAGE_SkeletalMesh)) Why = TEXT("NOT FOR BODIES"); else if (bNanite && !IsTranslucentBlendMode(M->GetBlendMode()) && !M->CheckMaterialUsage_Concurrent(MATUSAGE_Nanite)) Why = TEXT("NOT FOR NANITE");
				else { const FMaterialResource* R = M->GetMaterialResource(GMaxRHIShaderPlatform); if (!R) Why = TEXT("NO RESOURCE"); else if (!R->GetGameThreadShaderMap()) Why = TEXT("NO SHADERS"); }
				if (Why.IsEmpty()) continue; FBad& Q = Bad.FindOrAdd(FString::Printf(TEXT("%s | %s | slot %s | %s <- %s"), *Why, *Mesh->GetName(), Slots.IsValidIndex(i) ? *Slots[i].ToString() : TEXT("?"), M ? *M->GetName() : TEXT("-"), B ? *B->GetName() : TEXT("-")));
				if (!Q.N++) Q.At = C->Bounds.Origin.ToCompactString() + TEXT(" ") + C->GetOwner()->GetName();
			}
		}
		TOURSAY(TEXT("Ds: TOUR skins of %s: %d looked at, %d kinds not right"), *Ds::MapName(GetWorld()), Seen, Bad.Num()); for (const TPair<FString, FBad>& Q : Bad) TOURSAY(TEXT("Ds: TOUR skin %s | %d x, first %s"), *Q.Key, Q.Value.N, *Q.Value.At);
	}
	else if (O == TEXT("rest")) { DsRest::bOn = N(1) > 0; }
	else if (O == TEXT("parts")) { if (UDsParts* Q = GetWorld()->GetSubsystem<UDsParts>()) Q->Test(A.Num() > 1 ? (A[1] == TEXT("all") ? 2 : A[1] == TEXT("rooms") ? 1 : A[1] == TEXT("old") ? 3 : 0) : 0); }
	else if (O == TEXT("ground"))
	{
		const FDsMapData* M = Ds::Maps.Find(Ds::MapName(GetWorld())); FString T; int32 Miss = 0, Off = 0; FCollisionQueryParams Q(NAME_None, false); for (const auto& F : ADsFighter::All()) if (ADsFighter* V = F.Get()) Q.AddIgnoredActor(V);
		const UCapsuleComponent* C = P->GetCapsuleComponent(); const FCollisionResponseParams R(C->GetCollisionResponseToChannels()); const FCollisionShape Ball = FCollisionShape::MakeSphere(12);
		if (M) for (int32 i = 0; i < M->Mid.Num(); ++i)
		{
			const FVector X = M->Mid[i]; FHitResult H; const bool b = GetWorld()->SweepSingleByChannel(H, X + FVector(0, 0, 130), X - FVector(0, 0, 300), FQuat::Identity, C->GetCollisionObjectType(), Ball, Q, R);
			if (b && !H.bStartPenetrating && FMath::Abs(H.ImpactPoint.Z - X.Z) < 70) continue; if (b && H.bStartPenetrating) continue;
			if (b) { ++Off; T += FString::Printf(TEXT("%d %.0f %.0f %.0f %.0f %s\n"), i, X.X, X.Y, X.Z, H.ImpactPoint.Z - X.Z, H.GetActor() ? *H.GetActor()->GetName() : TEXT("?")); continue; }
			++Miss; FHitResult D; const bool d = GetWorld()->SweepSingleByChannel(D, X - FVector(0, 0, 280), X - FVector(0, 0, 60000), FQuat::Identity, C->GetCollisionObjectType(), Ball, Q, R); T += FString::Printf(TEXT("%d %.0f %.0f %.0f - %s\n"), i, X.X, X.Y, X.Z, d ? *FString::Printf(TEXT("%.0f"), X.Z - D.ImpactPoint.Z) : TEXT("never"));
		}
		FFileHelper::SaveStringToFile(T, *(FPaths::ProjectSavedDir() / TEXT("Tour/ground.txt"))); TOURSAY(TEXT("Ds: TOUR ground of %s: %d places asked, %d without ground, %d with a floor more than 70 cm away"), *Ds::MapName(GetWorld()), M ? M->Mid.Num() : 0, Miss, Off);
	}
	else if (O == TEXT("sea")) { if (ADsField* F = ADsField::Of(P)) { TOURSAY(TEXT("Ds: TOUR %s"), *F->Sounding()); } }
	else if (O == TEXT("sight")) { for (TActorIterator<ADsEnemy> I(GetWorld()); I; ++I) if (!I->bDead && !I->bAway && FVector::Dist(I->GetActorLocation(), P->GetActorLocation()) < N(1, 3000)) TOURSAY(TEXT("Ds: TOUR sight %s ent %d at %s: %s"), *I->Chr, I->Ent, *I->GetActorLocation().ToCompactString(), *I->SightOf(P)); }
	else if (O == TEXT("near")) { if (const ADsBreak* B = ADsBreak::Of(GetWorld())) B->Tell(P->GetActorLocation(), N(1, 250)); }
	else if (O == TEXT("pillars")) { if (UDsPillars* X = GetWorld()->GetSubsystem<UDsPillars>()) { if (A.Num() > 1) X->Knock(FCString::Atoi(*A[1])); X->Tell(); } }
	else if (O == TEXT("broken")) { const ADsBreak* B = ADsBreak::Of(GetWorld()); TOURSAY(TEXT("Ds: TOUR %d things broken"), B ? B->Broken : -1); }
	else if (O == TEXT("map")) TOURSAY(TEXT("Ds: TOUR in %s, tendency %d waiting %d, %d souls"), *Ds::MapName(GetWorld()), Ds::Save.Tend[0], Ds::Save.Wait[0], Ds::Save.Souls);
	else if (O == TEXT("vars"))
	{
		TArray<FString> V; IConsoleManager::Get().ForEachConsoleObjectThatStartsWith(FConsoleObjectVisitor::CreateLambda([&V](const TCHAR* Nm, IConsoleObject* Ob)
			{ if (IConsoleVariable* C = Ob->AsVariable()) V.Add(FString::Printf(TEXT("%s\t%s\t%s\t%s%s"), Nm, *C->GetString(), GetConsoleVariableSetByName((EConsoleVariableFlags)((uint32)C->GetFlags() & (uint32)ECVF_SetByMask)), C->TestFlags(ECVF_Cheat) ? TEXT("cheat ") : TEXT(""), C->IsEnabled() ? TEXT("") : TEXT("off"))); }));
		V.Sort(); FFileHelper::SaveStringArrayToFile(V, *(FPaths::ProjectSavedDir() / TEXT("Tour") / (A.Num() > 1 ? A[1] : FString(TEXT("vars"))) + TEXT(".txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM); TOURSAY(TEXT("Ds: TOUR %d console variables written"), V.Num());
	}
	else if (O == TEXT("frames") && A.Num() > 1) { GFrName = A[1]; GFrLeft = N(2, 10); Wait = GFrLeft + 0.2f; }
	else if (O == TEXT("end")) FPlatformMisc::RequestExit(false);
	else TOURSAY(TEXT("Ds: TOUR does not know '%s'"), *O);
}
