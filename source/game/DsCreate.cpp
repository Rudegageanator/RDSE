#include "DsIntro.h"
#include "DsWords.h"
#include "DsBind.h"
#include "Components/SpotLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/TextureCube.h"
#include "DsFx.h"
#include "DsIntroArt.h"
#include "DsFace.h"
#include "DsMenu.h"
#include "DsPlayer.h"
#include "DsSound.h"
#include "DsTables.h"
#include "Engine/Canvas.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/Texture2D.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Misc/ConfigCacheIni.h"
#include "UnrealClient.h"
#include "HAL/IConsoleManager.h"
#include "Framework/Application/SlateApplication.h"
#include "Engine/SkeletalMesh.h"

FString ADsIntroHud::PackLook() const { const FDsSave& V = Ds::Save; return FString::Printf(TEXT("%d;%d;%d;%s"), V.Gender, V.Voice, V.Walk, *V.Face.Text()); }
void ADsIntroHud::UnpackLook(const FString& S) { TArray<FString> P; S.ParseIntoArray(P, TEXT(";")); FDsFace F; if (P.Num() != 4 || !F.Read(P[3])) return; FDsSave& V = Ds::Save; V.Gender = FCString::Atoi(*P[0]); V.Voice = FCString::Atoi(*P[1]); V.Walk = FCString::Atoi(*P[2]); V.Face = F; }
void ADsIntroHud::StoreSlots() { for (int32 I = 0; I < 5; ++I) GConfig->SetString(TEXT("DsCreations"), *FString::Printf(TEXT("Slot%d"), I), *Saved[I], GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni); }
void ADsIntroHud::Set(int32 C) { const FString L = PackLook(); Ds::Begin(FMath::Clamp(C, 0, Ds::Classes.Num() - 1), false); UnpackLook(L); Redress(); }
void ADsIntroHud::Redress() { if (Doll) Doll->Dress(); }
void ADsIntroHud::PeekAt(int32 Next, float Dt, TFunctionRef<void()> Put)
{
	if (Next != PeekOf) { PeekOf = Next; PeekFor = 0; } else PeekFor += Dt;
	if (Peek == PeekOf || PeekFor < 0.05f) return;
	Peek = PeekOf; if (Peek < 0) { Redress(); return; }
	FDsSave& V = Ds::Save; const int32 Gender = V.Gender, Voice = V.Voice, Walk = V.Walk; const FDsFace Face = V.Face;
	Put(); const double T0 = FPlatformTime::Seconds(); Redress(); UE_LOG(LogTemp, Verbose, TEXT("Ds: creator shows %d, %.1f ms"), Peek, (FPlatformTime::Seconds() - T0) * 1000);
	V.Gender = Gender; V.Voice = Voice; V.Walk = Walk; V.Face = Face;
}
void ADsIntroHud::PeekEnd() { if (Peek >= 0) Redress(); Peek = PeekOf = -1; }
void ADsIntroHud::HearVo(int32 I)
{
	static const TCHAR* const Cue[6] = { TEXT("vo_preview_avtA_01"), TEXT("vo_preview_avtB_04"), TEXT("vo_preview_avtC_09"), TEXT("vo_preview_avtD_12"), TEXT("vo_preview_avtE_18"), TEXT("vo_preview_avtF_19") };
	static const float Loud[6] = { 2.5f, 2.6f, 2.6f, 4.f, 2.3f, 2.9f };
	DsSound::Stop(this, HeardNr, 0.03f); HeardVo = I; HeardNr = DsSound::Ui(this, Cue[FMath::Clamp(I, 0, 5)], Loud[FMath::Clamp(I, 0, 5)]);
}

void ADsIntroHud::Build()
{
	const FString Looks = PackLook(); if (!bAgain) Ds::Begin(0, false);   UnpackLook(Looks); if (Doll) { Redress(); return; } UWorld* W = GetWorld(); const FVector O(0, 0, 50000);
	FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; Doll = W->SpawnActor<ADsPlayer>(O, FRotator::ZeroRotator, P); if (!Doll) return;
	Doll->GetCharacterMovement()->GravityScale = 0; Doll->GetCharacterMovement()->DisableMovement(); Doll->Stand = 0; if (UDsFiles* F = UDsFiles::Get(this)) F->StyleB(false); Doll->Play(0, 0, true); Doll->bShow = true; Doll->Show = 1; Doll->bTalkHead = true; Doll->bOwnEye = true; Doll->Dress(); DsFaceAnim::Warm(); View = -1;
	Stage = W->SpawnActor<AActor>(O, FRotator::ZeroRotator); USceneComponent* Root = NewObject<USceneComponent>(Stage); Stage->SetRootComponent(Root); Root->RegisterComponent(); Root->SetWorldLocation(O);

	const FVector Feet = Doll->GetMesh()->GetComponentLocation() - O; UMaterialInterface* Clouds = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ds/gobo/MI_simplecloudsnoise_01_2dgobo.MI_simplecloudsnoise_01_2dgobo"));
	auto Spot = [&](const FVector& Where, const FVector& Aim, const FVector& Side, float Cd, float Reach, const FLinearColor& C, float Outer, float Inner, bool bShadow)
	{
		USpotLightComponent* X = NewObject<USpotLightComponent>(Stage); X->SetupAttachment(Root); X->SetIntensityUnits(ELightUnits::Candelas); X->SetIntensity(Cd); X->SetAttenuationRadius(Reach); X->SetSourceRadius(2); X->SetLightColor(C); X->SetCastShadows(bShadow);
		X->SetOuterConeAngle(Outer); X->SetInnerConeAngle(Inner); X->SetLightingChannels(true, true, false); X->SetVolumetricScatteringIntensity(0); X->SetRelativeLocationAndRotation(Feet + Where, FRotationMatrix::MakeFromXY(Aim, Side).Rotator());
		if (Clouds) { X->SetLightFunctionMaterial(Clouds); X->SetLightFunctionFadeDistance(1e7f); X->SetLightFunctionDisabledBrightness(1); } X->RegisterComponent(); Lamps.Add(X);
	};
	for (const TArray<FString>& R : DsTables::Rows(TEXT("stage.txt"))) if (R[0] == TEXT("spot")) { using namespace DsTables; Spot(V(R, 1), V(R, 4), V(R, 7), F(R, 10) / UE_PI * 2 / (1.2f * 32768), F(R, 11), FLinearColor(F(R, 12), F(R, 13), F(R, 14)), F(R, 15), F(R, 16), F(R, 17) > 0); }

	UMaterialInterface* Cage = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ds/gobo/MI_player_light_test_gobo_01_cubegobo.MI_player_light_test_gobo_01_cubegobo"));
	auto Near = [&](const FVector& Where, float Cd, float Reach, float Fall, const FLinearColor& C, bool bGobo)
	{
		UPointLightComponent* X = NewObject<UPointLightComponent>(Stage); X->SetupAttachment(Root); X->bUseInverseSquaredFalloff = false; X->LightFalloffExponent = Fall; X->SetIntensity(Cd); X->SetAttenuationRadius(Reach); X->SetSourceRadius(0); X->SetLightColor(C); X->SetCastShadows(false);
		X->SetLightingChannels(true, true, false); X->SetVolumetricScatteringIntensity(0); X->SetRelativeLocationAndRotation(Feet + Where, FRotationMatrix::MakeFromXY(FVector(-1, 0, 0), FVector(0, -1, 0)).Rotator());
		if (bGobo && Cage) { X->SetLightFunctionMaterial(Cage); X->SetLightFunctionFadeDistance(1e7f); X->SetLightFunctionDisabledBrightness(1); } X->RegisterComponent(); Lamps.Add(X);
	};
	{
		static const FVector3f Fit[3] = { { 0.9f, 1.0427f, 0.6f }, { 0.975f, 1.038f, 2.5f }, { 0.875f, 1.0535f, 0.6f } }; int32 K = -1;
		for (const TArray<FString>& R : DsTables::Rows(TEXT("stage.txt"))) if (R[0] == TEXT("own")) { using namespace DsTables; if (K >= 0 && K < 3) { const FVector P0 = V(R, 1); Near(FVector(-P0.Y, P0.X, P0.Z), F(R, 4) / (4 * UE_PI) * 2 / (1.2f * 128) * Fit[K].X, F(R, 5) * Fit[K].Y, Fit[K].Z, FLinearColor(F(R, 10), F(R, 11), F(R, 12)), F(R, 8) > 0); } ++K; }
	}

	if (APostProcessVolume* V = W->SpawnActor<APostProcessVolume>())
	{
		V->bUnbound = true; V->Priority = 10; FPostProcessSettings& S = V->Settings; S.bOverride_AutoExposureMinBrightness = S.bOverride_AutoExposureMaxBrightness = S.bOverride_AutoExposureBias = S.bOverride_BloomIntensity = true; S.AutoExposureMinBrightness = S.AutoExposureMaxBrightness = 1; S.AutoExposureBias = 0; S.BloomIntensity = 0.1f;
		if (UMaterialInterface* G = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ds/M_grade.M_grade"))) { UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(G, V); D->SetVectorParameterValue(TEXT("Misc"), FLinearColor(0.8409f, 1, 1, 1)); D->SetVectorParameterValue(TEXT("Vig"), FLinearColor(0.2f, 0.6f, 0.7f, 1)); S.AddBlendable(D, 1); }
	}
	Behind = W->SpawnActor<AActor>(O, FRotator::ZeroRotator); USceneComponent* Far = NewObject<USceneComponent>(Behind); Behind->SetRootComponent(Far); Far->SetMobility(EComponentMobility::Movable); Far->RegisterComponent(); Far->SetWorldLocation(O);

	UDsQuad::Make(Behind, TEXT("gradient"), 1, 1, 0, 0, FLinearColor(0.0219f, 0.0217f, 0.021f, 1), 3010, 1663, FVector(-500, 132, 164), FRotator::ZeroRotator, true, true); UDsQuad::Make(Behind, TEXT("gradient"), 1, 1, 0, 0, FLinearColor(0.0236f, 0.0156f, 0, 1), 1670, 335, FVector(-500, -196, -90), FRotator::ZeroRotator, true, true);
	Sky = NewObject<USkyLightComponent>(Stage); Sky->SetMobility(EComponentMobility::Movable); Sky->SourceType = SLS_SpecifiedCubemap; Sky->SetupAttachment(Root); Sky->bLowerHemisphereIsBlack = false; Sky->RegisterComponent(); Room();
	if (PlayerOwner) PlayerOwner->SetViewTarget(Doll);
}

void ADsIntroHud::Room()
{
	static const TCHAR* const N[3] = { TEXT("default"), TEXT("shrine"), TEXT("stonefang") };

	static const float Ks[3] = { 0.037f, 0.589f, 0.589f }; float K = Ks[Env]; FParse::Value(FCommandLine::Get(), TEXT("CreatorSky="), K);   if (!Sky) return;
	if (UTextureCube* C = LoadObject<UTextureCube>(nullptr, *FString::Printf(TEXT("/Game/Ds/T/cc_env_%s.cc_env_%s"), N[Env], N[Env]))) { Sky->SetCubemap(C); Sky->SetIntensity(K); Sky->RecaptureSky(); }
}

struct FDsView { float Lens; FVector3f Eye, At; float Zoom, Near, Far; };
enum { DsViewMain, DsViewHead, DsViewBody, DsViewWalk };
static const FDsView& DsViewOf(int32 I)
{
	static const TArray<FDsView> A = []
	{
		TArray<FDsView> L; for (const TArray<FString>& R : DsTables::Rows(TEXT("stage.txt"))) if (R[0] == TEXT("view")) { using namespace DsTables; L.Add({ F(R, 1), FVector3f(V(R, 2)), FVector3f(V(R, 5)), F(R, 8), F(R, 9), F(R, 10) }); }
		while (L.Num() < 4) L.Add({ 30, { 0, 1.2f, 3 }, { 0, 1.2f, 0 }, 0.2f, 0, 0 });   return L;
	}();
	return A[FMath::Clamp(I, 0, 3)];
}

static constexpr float DsTip = 30, DsSpin = 100, DsBend = 1.5f, DsZoom = 1, DsEase = 0.5f;

ADsIntroHud::FEye ADsIntroHud::Goal() const
{
	const FDsView& V = DsViewOf(View); auto Put = [](const FVector3f& P) { return FVector(P.Z, -P.X, P.Y) * 100; }; const FVector A = Put(V.At), D = A - Put(V.Eye); const FRotator R = D.Rotation();
	FEye E; E.Q = FRotator(R.Pitch + Tip, R.Yaw + Turn, 0).Quaternion(); E.At = A; E.Dist = D.Size(); E.Lens = V.Lens; E.Zoom = ZoomBy; E.Max = V.Zoom; E.Near = V.Near * 100; E.Far = V.Far * 100; return E;
}

void ADsIntroHud::Handle(float Dt)
{
	const APlayerController* P = PlayerOwner; auto Bent = [](float V) { return FMath::Sign(V) * FMath::Pow(FMath::Abs(V), DsBend); }; auto Stick = [P, &Bent](const FKey& K) { const float V = P->GetInputAnalogKeyState(K); return FMath::Abs(V) > 0.2f ? Bent(V) : 0.f; };
	Turn += Stick(EKeys::Gamepad_RightX) * DsSpin * Dt; Tip += Stick(EKeys::Gamepad_RightY) * (DsOpt::bInvert ? 1 : -1) * DsSpin * Dt;

	if (Art->bClick) bDrag = (Art->Mx > 1200 && Art->Mx < 2780) || Art->Mx < 0 || Art->Mx > 3840; if (!P->IsInputKeyDown(EKeys::LeftMouseButton)) bDrag = false;
	if (bDrag) { Turn += (Art->Mx - DragX) * 0.12f; Tip -= (Art->My - DragY) * 0.12f; } DragX = Art->Mx; DragY = Art->My; Tip = FMath::Clamp(Tip, -DsTip, DsTip);

	const float Max = DsViewOf(View).Zoom; float V = DsZoom * (Bent(P->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis)) - Bent(P->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis)));
	if (V != 0) { const float Left = ((V > 0 ? Max : -Max) - ZoomBy) / V; if (Left > 0 && Left < DsEase) V *= Left / DsEase; ZoomBy = FMath::Clamp(ZoomBy + V * Dt, -Max, Max); Wheel = 0; bNearer = false; }

	const int32 N = (int32)P->WasInputKeyJustPressed(EKeys::MouseScrollDown) - (int32)P->WasInputKeyJustPressed(EKeys::MouseScrollUp); if (N) { Wheel = FMath::Clamp(ZoomBy + Wheel + N * Max / 5, -Max, Max) - ZoomBy; bNearer = false; }
}

void ADsIntroHud::PlaceEye(float Dt)
{
	const FEye To = Goal(); auto Way = [](float X) { const float S = 0.5f + 0.5f * X, F = S * S / (S * S + (1 - S) * (1 - S)); return 2 * F - 1; };
	if (Glide < GlideFor)
	{
		const float A = Way(Glide / GlideFor); Glide += Dt; const float K = (Way(FMath::Min(1.f, Glide / GlideFor)) - A) / FMath::Max(1e-4f, 1 - A); auto L = [K](float& X, float Y) { X += (Y - X) * K; };
		Eye.Q = FQuat::Slerp(Eye.Q, To.Q, K).GetNormalized(); Eye.At += (To.At - Eye.At) * K; L(Eye.Dist, To.Dist); L(Eye.Lens, To.Lens); L(Eye.Zoom, To.Zoom); L(Eye.Max, To.Max); L(Eye.Near, To.Near); L(Eye.Far, To.Far);
	}
	if (Glide >= GlideFor) Eye = To;
	const float Z = FMath::Clamp(Eye.Zoom / FMath::Max(0.01f, Eye.Max), -1.f, 1.f), H = 0.3f * (Eye.Far - Eye.Near) / 2; auto Bez = [](float X, float A, float B, float C, float D) { const float U = 1 - X; return U * U * U * A + 3 * U * U * X * B + 3 * U * X * X * C + X * X * X * D; };
	const float Up = Z > 0 ? Bez(Z, 0, H, 0.7f * Eye.Far, Eye.Far) : Bez(Z + 1, Eye.Near, 0.7f * Eye.Near, -H, 0); const FVector Me = Doll->GetActorLocation(), At0 = Doll->GetMesh()->GetComponentLocation() + Eye.At + FVector(0, 0, Up);

	const float Half = FMath::Tan(FMath::DegreesToRadians(Eye.Lens) / 2) * (1 + Eye.Zoom) * Canvas->SizeY / (2160 * Art->U);
	Doll->bOwnEye = true; Doll->EyeAt = At0 - Eye.Q.GetForwardVector() * Eye.Dist; Doll->EyeLook = Eye.Q.Rotator(); Doll->EyeLens = FMath::RadiansToDegrees(2 * FMath::Atan(Half));
	if (Behind) { const FQuat R = Eye.Q * FRotator(0, 180, 0).Quaternion().Inverse(); Behind->SetActorLocationAndRotation(At0 + R.RotateVector(Me - At0), R); }
}

void ADsIntroHud::DrawStage(float Dt)
{
	if (!Doll) return; if (PlayerOwner->GetViewTarget() != Doll) PlayerOwner->SetViewTarget(Doll); Doll->SetActorHiddenInGame(At == EDsIntro::Body);
	const bool bMake = At == EDsIntro::Create, bHead = bMake && (Page == EDsMake::Looks || Page == EDsMake::Part);

	if (!bMake) View = -1;
	else if (View < 0 || Page != Seen)
	{
		const int32 V = bHead ? DsViewHead : Page == EDsMake::BodyType ? DsViewBody : Page == EDsMake::Walk ? DsViewWalk : DsViewMain; const bool bOver = Page == EDsMake::Class || Page == EDsMake::Gift || Page == EDsMake::Part;
		if (V != View || !bOver) { Glide = 0; GlideFor = View < 0 ? 0.f : bHead ? 0.5f : 0.35f; View = V; Turn = Tip = ZoomBy = Wheel = 0; bNearer = false; } Seen = Page;
	}

	float By = bDressed ? FMath::Min(Dt, 0.017f) : Dt; bDressed = false;
	if (Doll->bBareHead != bHead) { Doll->bBareHead = bHead; Redress(); bDressed = true; By = 0; }

	const bool bWalk = bMake && Page == EDsMake::Walk; const FDsWep* W = Ds::Wep.Find(Ds::Save.R[0]); const int32 Kind = W ? W->Mot : 0, Style = bWalk ? Sel : Ds::Save.Walk;
	Doll->Stand = (Ds::Save.Class >= 0 && Ds::Save.Class < 9 && (0x10b >> Ds::Save.Class & 1) ? 1 : 0) | (Kind == 25 || Kind == 26 || Kind == 32 || Kind == 35 ? 2 : 0) | (Style == 1 ? 4 : 0);
	Doll->Play(bHead && Doll->HasClip(9991) ? 9991 : bWalk ? (Doll->Stand & 1 ? 300 : 200) : 0, 0.3f, true);

	if (!bMake || Page != EDsMake::Part) bTeeth = false;
	if (bTeeth != bGrin)
	{
		bGrin = bTeeth; if (!DsFaceAnim::Chain(Doll, bGrin ? TEXT("c0000/emotes/bp00_teethinto_01_face") : TEXT("c0000/emotes/bp00_teethoutof_01_face"), bGrin ? TEXT("c0000/emotes/bp00_teeth_01_face") : TEXT(""))) UE_LOG(LogTemp, Warning, TEXT("Ds: creator: the clips of the teeth are missing"));
		if (bGrin && FMath::Abs(ZoomBy + Wheel) < 0.01f) { Wheel = -DsViewOf(View).Zoom - ZoomBy; bNearer = true; } else if (!bGrin && bNearer) { Wheel = -ZoomBy; bNearer = false; }

		if (bGrin && FMath::Abs(FRotator::NormalizeAxis(Turn)) > 60) { Turn = Tip = 0; Glide = 0; GlideFor = 0.5f; }
	}
	if (bMake && !bTyping && !Pop)
	{
		Handle(Dt); if (Art->Hit({ EKeys::Q, EKeys::Gamepad_FaceButton_Left })) { Env = (Env + 1) % 3; Room();   }
	}
	{ const float S = Wheel * (1 - FMath::Exp(-10 * Dt)); ZoomBy += S; Wheel -= S; } PlaceEye(By);
}

void ADsIntroHud::Glow(float Mid, float Cy, float W) const { Art->Img(TEXT("Centered_Short_Highlight"), Mid - W / 2, Cy - 69, W, 137, DsIn::Glow); }
void ADsIntroHud::Strip(const FString& S)
{
	const float W = Art->Width(S, 50), X0 = 1920 - W / 2 - 60, X1 = 1920 + W / 2 + 60, Y = 1856, H = 88; const FLinearColor K(0, 0, 0, 0.95f);
	Art->Img(TEXT("Menu_ClassDescription_BG_Side_L"), X0 - 240, Y, 240, H, K); Art->Rect(X0, Y, X1 - X0, H, K); Art->Img(TEXT("Menu_ClassDescription_BG_Side_R"), X1, Y, 240, H, K); Art->Text(S, 1920, 1900, 50, DsIn::Main, 1);
}
void ADsIntroHud::Describe(const FString& Head, const FString& Body, float Y)
{
	const FLinearColor K(0, 0, 0, 0.9f); const float H = 340; Art->Img(TEXT("Menu_ClassDescription_BG_Side_L"), 860, Y, 400, H, K); Art->Rect(1260, Y, 1320, H, K); Art->Img(TEXT("Menu_ClassDescription_BG_Side_R"), 2580, Y, 400, H, K);
	Art->Text(Head, 1920, Y + 56, 54, DsIn::Main, 1); Art->Img(TEXT("Frame_Clean_SubHeader_Decor_Large"), 1920 - 350, Y + 92, 700, 48, DsIn::Gold);
	TArray<FString> R; Art->Fold(Body, 46, 1400, R);
	for (int32 I = 0; I < R.Num(); ++I) Art->Text(R[I], R.Num() > 1 ? 1220.f : 1920.f, Y + 184 + I * 62, 46, DsIn::Main, R.Num() > 1 ? 0 : 1);
}
void ADsIntroHud::Bottom(const TCHAR* Word, float H, float X, float W)
{
	Art->Img(TEXT("PopUp_HeaderFill"), X + 20, 300 + H - 112, W - 40, 100, DsIn::P(1, 1, 1, 0.5f)); Art->Img(TEXT("Frame_Clean_SubHeader_Decor_Large"), X + W * 0.06f, 300 + H - 136, W * 0.88f, 48, DsIn::Gold); Art->Text(Word, X + W / 2, 300 + H - 56, 45, DsIn::Main, 1);
}
int32 ADsIntroHud::List(const TArray<FString>& L, float W, float H, const TCHAR* Word, int32 Now, float Pitch, uint32 Dim)
{
	Art->Popup(260, 300, W, H); Bottom(Word, H, 260, W); const int32 D = Down(); if (D) for (int32 K = 0, I = Sel; K < L.Num(); ++K) { I = (I + D + L.Num()) % L.Num(); if (!(Dim >> I & 1)) { Sel = I; break; } }
	int32 Did = Yes() && T > 0.1f ? Sel : -1; const float Top = 300 + (H - 136 - Pitch * L.Num()) / 2 + Pitch / 2 + 6;
	for (int32 I = 0; I < L.Num(); ++I)
	{
		const float Y = Top + Pitch * I; const bool bDim = Dim >> I & 1; if (!bDim && Art->Over(270, Y - Pitch / 2, W - 20, Pitch)) { if (Art->bMoved) Sel = I; if (Art->bClick && T > 0.1f) { Sel = I; Did = I; } } const bool bOn = Sel == I;
		if (bOn) Glow(260 + W / 2, Y, W * 1.17f); Art->ImgC(Now == I ? TEXT("BulletPoint_Equipped") : bOn ? TEXT("BulletPoint_Selected") : TEXT("BulletPoint"), 334, Y, DsIn::P(1, 1, 1, bDim ? 0.35f : 1.f));
		Art->Text(L[I], 382, Y, 51, bDim ? DsIn::Off : bOn ? DsIn::Bright : DsIn::Rest); Art->Underline(400, Y + 30, W - 200, DsIn::P(1, 1, 1, bDim ? 0.12f : 0.35f));
	}
	return Did;
}
void ADsIntroHud::Press(const TCHAR* Word, float Cy, bool bOn)
{
	static const TCHAR* const F[9] = { TEXT("Button_Corner_UL"), TEXT("Button_Top"), TEXT("Button_Corner_UR"), TEXT("Button_Left"), nullptr, TEXT("Button_Right"), TEXT("Button_Corner_LL"), TEXT("Button_Bottom"), TEXT("Button_Corner_LR") };
	if (bOn) Art->Water(404, Cy - 48, 432, 96, DsIn::Rgb(2, 44, 34), DsIn::Rgb(0, 4, 3), DsIn::Rgb(40, 110, 90, 0.2f), 2600); else Art->Rect(404, Cy - 48, 432, 96, DsIn::P(0, 0, 0, 1));
	Art->Nine(F, 390, Cy - 62, 460, 124, 48, bOn ? DsIn::P(0.5f, 0.78f, 0.7f) : DsIn::P(0.4f, 0.4f, 0.4f)); Art->Text(Word, 620, Cy, 50, bOn ? DsIn::Bright : DsIn::P(0.62f, 0.62f, 0.62f), 1);
}

void ADsIntroHud::DrawBody()
{
	Art->Popup(1220, 760, 1400, 640); Art->Text(DSW(B7513D2E), 1920, 862, 53, DsIn::Main, 1); Art->Img(TEXT("StatusMessage_Underline_A"), 1380, 934, 1080, 10, DsIn::P(0.8f, 0.8f, 0.8f));
	if (Down()) Sel ^= 1; bool bDo = Yes() && T > 0.3f; static const TCHAR* N[2] = { DSW(45FCE591), DSW(CF76EBA4) }; static const TCHAR* S[2] = { TEXT("StatIcon_Gender_Male"), TEXT("StatIcon_Gender_FeMale") };
	for (int32 I = 0; I < 2; ++I)
	{
		const float Y = 1098 + 116 * I; if (Art->Over(1350, Y - 56, 700, 112)) { if (Art->bMoved) Sel = I; if (Art->bClick && T > 0.3f) { Sel = I; bDo = true; } } const bool bOn = Sel == I;
		if (bOn) Art->Img(TEXT("Centered_Short_Highlight"), 1328, Y - 78, 836, 149, DsIn::P(0.208f, 0.427f, 0.404f)); Art->Img(S[I], 1360, Y - 34, 66, 66, bOn ? FLinearColor::White : DsIn::P(0.5f, 0.5f, 0.5f)); Art->Text(N[I], 1448, Y, 53, bOn ? DsIn::Bright : DsIn::Rest); Art->Underline(1400, Y + 34, 590, DsIn::P(1, 1, 1, 0.4f));
	}
	Art->Img(Sel ? TEXT("Menu_BodyChoice_female_Icon") : TEXT("Menu_BodyChoice_male_Icon"), 2152, 968, 328, 384); Art->Key(TEXT("E"), 2464, 1452, 48); Art->Text(DSW(A6873FE9), 2505, 1452, 37, DsIn::Main);
	if (No() && T > 0.3f) { Ds::Save = FDsSave(); Go(EDsIntro::Menu); return; }
	if (bDo) { Ds::Save.Gender = Sel; Ds::Save.Face.Take(Sel, 0, &Ds::Save.Voice, &Ds::Save.Walk); Redress(); Go(EDsIntro::Create); }
}

  static const TCHAR* const DsVoice[6] = { DSW(B364FAB1), DSW(B064F5F8), DSW(B164F78B), DSW(B664FF6A), DSW(B76500FD), DSW(B464FC44) };

void ADsIntroHud::DrawFoundation()
{
	Art->Popup(260, 300, 700, 550); Bottom(DSW(B3B6E104), 550, 260, 700); static const TCHAR* Say[3] = { DSW(5892CB81), DSW(59D0B169), DSW(D71D569D) }; static const TCHAR* Hd[3] = { DSW(139F26A0), DSW(46125965), DSW(D66B7942) };
	FString V[3] = { Ds::Save.Gender ? DSW(0C7D4E71) : DSW(19DD1AE8), Ds::Save.Walk ? DSW(92288595) : DSW(8F2880DC), DsVoice[FMath::Clamp(Ds::Save.Voice, 0, 5)] }; Sel = (Sel + Down() + 3) % 3; bool bDo = Yes() && T > 0.1f;
	for (int32 I = 0; I < 3; ++I)
	{
		const float Y = 372 + 126 * I; if (Art->Over(270, Y - 50, 680, 120)) { if (Art->bMoved) Sel = I; if (Art->bClick && T > 0.1f) { Sel = I; bDo = true; } } const bool bOn = Sel == I;
		if (bOn) Glow(610, Y, 800); Art->ImgC(bOn ? TEXT("BulletPoint_Selected") : TEXT("BulletPoint"), 334, Y); Art->Text(V[I], 382, Y, 51, bOn ? DsIn::Bright : DsIn::Rest); Art->Underline(412, Y + 31, 468, DsIn::P(1, 1, 1, 0.35f)); Art->Text(Hd[I], 880, Y + 60, 40, DsIn::Sub, 2);
	}
	Strip(Say[Sel]); if (bDo) { Page = Sel == 0 ? EDsMake::BodyType : Sel == 1 ? EDsMake::Walk : EDsMake::Voice; Sel = Page == EDsMake::BodyType ? Ds::Save.Gender : Page == EDsMake::Walk ? Ds::Save.Walk : Ds::Save.Voice; HeardVo = 100 + Sel; } else if (No()) { Page = EDsMake::Main; Sel = 4; }
}

void ADsIntroHud::DrawCreate(float Dt)
{
	const EDsMake Was = Page; const float T0 = T;
	if (bTyping) { DrawMain(); if (Type()) bTyping = false; } else if (Pop) { DrawMain(); DrawPop(); if (At != EDsIntro::Create) return; }
	else switch (Page)
	{
	case EDsMake::Main: DrawMain(); if (At != EDsIntro::Create) return; break; case EDsMake::Class: DrawClass(); break; case EDsMake::Gift: DrawGift(); break; case EDsMake::Foundation: DrawFoundation(); break;
	case EDsMake::BodyType: { const int32 H = List({ DSW(19DD1AE8), DSW(0C7D4E71) }, 700, 370, DSW(139F26A0), Ds::Save.Gender); Strip(DSW(5892CB81)); if (H >= 0) { if (Ds::Save.Gender != H) Ds::Save.Face.Take(H, FMath::Max(0, Ds::Save.Face.Preset)); Ds::Save.Gender = H; Redress(); Peek = PeekOf = -1; } if (H >= 0 || No()) { PeekEnd(); Page = EDsMake::Foundation; Sel = 0; } else { const int32 Is = Sel; PeekAt(Is == Ds::Save.Gender ? -1 : Is, Dt, [Is] { Ds::Save.Face.Take(Is, FMath::Max(0, Ds::Save.Face.Preset)); Ds::Save.Gender = Is; }); } break; }
	case EDsMake::Walk: { const int32 H = List({ DSW(8F2880DC), DSW(92288595) }, 700, 370, DSW(46125965), Ds::Save.Walk); Strip(DSW(59D0B169)); if (H >= 0) Ds::Save.Walk = H; if (H >= 0 || No()) { Page = EDsMake::Foundation; Sel = 1; } break; }
	case EDsMake::Voice: { TArray<FString> L; for (int32 I = 0; I < 6; ++I) L.Add(DsVoice[I]); const int32 H = List(L, 700, 710, DSW(D66B7942), Ds::Save.Voice); Strip(DSW(D71D569D)); if (H >= 0) Ds::Save.Voice = H; if (H >= 0 ? HeardVo != H : HeardVo % 100 != Sel) HearVo(Sel); if (H >= 0 || No()) { Page = EDsMake::Foundation; Sel = 2; } break; }
	case EDsMake::Looks: DrawLooks(); break; case EDsMake::Part: DrawLooks(); DrawPart(Dt); break;
	}
	if (Page != Was) { PeekEnd(); if (T == T0) T = 0; }
	if (bTyping && bBoard) return;

	Art->Key(TEXT("Q"), DsPad::EBtn::Square, 232, 2048, 54); Art->Text(DSW(4A05F8B7), 280, 2048, 40, DsIn::Main);
	if (DsPad::Dev() == DsPad::EDev::Keys) Art->Key(TEXT("wheel"), 1711, 2056, 54); else { Art->Key(TEXT("pad:L2"), 1620, 2056, 54); Art->Text(TEXT("/"), 1665, 2056, 40, DsIn::Main, 1); Art->Key(TEXT("pad:R2"), 1711, 2056, 54); } Art->Fit(DSW(4F002F06), 1759, 2056, 40, 250, DsIn::Main, 0);
	Art->Key(TEXT("mouse_l"), DsPad::EBtn::RStick, 2052, 2056, 54); Art->Text(DSW(6D50C176), 2103, 2056, 40, DsIn::Main);
	if (Page != EDsMake::Main) { const float Bx = FMath::Min(3508.f, 3760 - Art->Width(DSW(27164D5E), 40)), Sx = FMath::Min(3222.f, Bx - 96 - Art->Width(DSW(A6873FE9), 40)); Art->Key(TEXT("E"), Sx - 42, 2056, 50); Art->Text(DSW(A6873FE9), Sx, 2056, 40, DsIn::Main); Art->Key(TEXT("mouse_r"), Bx - 42, 2056, 50); Art->Text(DSW(27164D5E), Bx, 2056, 40, DsIn::Main); }
}

void ADsIntroHud::DrawMain()
{
	Art->Popup(260, 300, 720, 1440); const bool bLive = !bTyping && !Pop; static const TCHAR* Hd[3] = { DSW(58E35246), DSW(42750C3F), DSW(77F86918) };
	static const TCHAR* Say[7] = { DSW(50AE524B), DSW(C9F09560), DSW(59616202), DSW(CE13D644), DSW(6DF17169), DSW(EF9E3E6A), DSW(01878E02) };
	const FString V[3] = { Name.IsEmpty() ? FString(DSW(10C49A49)) : Name, Ds::Classes[Ds::Save.Class].Name, DsIn::Gifts[Gift].Name }; bool bDo = false;
	  const int32 Lo = bAgain ? 3 : 0;
	if (bLive) { Sel = Lo + (FMath::Max(Sel, Lo) - Lo + Down() + 7 - Lo) % (7 - Lo); if (Sel == 3) Slot = (Slot + Side() + 5) % 5; bDo = Yes() && T > 0.1f; }
	for (int32 I = 0; I < 3; ++I)
	{
		const float Y = 406 + 130 * I; if (bLive && !bAgain && Art->Over(270, Y - 50, 700, 124)) { if (Art->bMoved) Sel = I; if (Art->bClick && T > 0.1f) { Sel = I; bDo = true; } } const bool bOn = Sel == I;
		if (bOn) Glow(613, Y); Art->ImgC(bOn ? TEXT("BulletPoint_Selected") : TEXT("BulletPoint"), 332, Y); Art->Text(V[I], 382, Y, 51, bAgain ? DsIn::Off : bOn ? DsIn::Bright : DsIn::Rest); Art->Underline(380, Y + 37, 540, DsIn::P(1, 1, 1, 0.4f)); Art->Text(Hd[I], 898, Y + 64, 36, bAgain ? DsIn::Off : DsIn::Sub, 2);
	}
	Art->Img(TEXT("Frame_Clean_SubHeader_Decor"), 355, 838, 530, 32, DsIn::Sub); Art->Text(DSW(CFCF88EF), 620, 944, 36, DsIn::Sub, 1);
	static const float Sx[5] = { 450, 568, 652, 736, 820 };
	for (int32 I = 0; I < 5; ++I)
	{
		if (bLive && Art->Over(Sx[I] - 42, 978, 84, 84)) { if (Art->bMoved) { Sel = 3; Slot = I; } if (Art->bClick && T > 0.1f) { Sel = 3; Slot = I; bDo = true; } }
		Art->Img(Saved[I].IsEmpty() ? TEXT("Menu_CC_SaveSlot_Empty") : TEXT("Menu_CC_SaveSlot_Filled"), Sx[I] - 40, 980, 80, 80); if (!Saved[I].IsEmpty() && Saved[I] == PackLook()) Art->Img(TEXT("Menu_CC_SaveSlot_Active"), Sx[I] - 40, 980, 80, 80); if (Sel == 3 && Slot == I) Art->Img(TEXT("Menu_CC_SaveSlot_Cursor"), Sx[I] - 80, 940, 160, 160, DsIn::P(0.5f, 0.85f, 0.78f));
	}
	static const float By[3] = { 1170, 1330, 1582 }; static const TCHAR* Bn[3] = { DSW(1A2525C8), DSW(A1A551A9), DSW(CEB94390) };
	for (int32 I = 0; I < 3; ++I) { if (bLive && Art->Over(390, By[I] - 62, 460, 124)) { if (Art->bMoved) Sel = 4 + I; if (Art->bClick && T > 0.1f) { Sel = 4 + I; bDo = true; } } Press(Bn[I], By[I], Sel == 4 + I); }
	Art->Img(TEXT("Frame_Clean_SubHeader_Decor"), 355, 1440, 530, 32, DsIn::Sub); if (bLive) { Strip(Say[Sel]); PeekAt(Sel == 3 && !Saved[Slot].IsEmpty() && Saved[Slot] != PackLook() ? 50 + Slot : -1, GetWorld()->GetDeltaSeconds(), [this] { UnpackLook(Saved[Slot]); }); }
	if (bLive && No() && T > 0.1f) { Pop = 4; PopSel = 0; T = 0; return; } if (!bDo) return;
	switch (Sel)
	{
	case 0: bTyping = true; T = 0; bBoard = Art->Hit({ EKeys::Gamepad_FaceButton_Bottom }) || DsPad::Dev() != DsPad::EDev::Keys; KeyX = 0; KeyY = 1; Caps = 0; NameWas = Name; break; case 1: Page = EDsMake::Class; Sel = Ds::Save.Class; break; case 2: Page = EDsMake::Gift; Sel = Gift; break; case 3: Pop = Saved[Slot].IsEmpty() ? 1 : 2; PopSel = 0; T = 0; break;
	case 4: Page = EDsMake::Foundation; Sel = 0; break; case 5: Page = EDsMake::Looks; Sel = 0; break; default: if (Name.TrimStartAndEnd().IsEmpty()) { Pop = 3; T = 0; } else Finish();
	}
}

bool ADsIntroHud::Board()
{
	static const TCHAR* const Rows[4] = { TEXT("1234567890"), TEXT("qwertyuiop"), TEXT("asdfghjkl'"), TEXT("zxcvbnm-.!") }; static const int32 From[5] = { 0, 2, 6, 8, 10 }; const float Dt = FMath::Max(0.001f, GetWorld()->GetDeltaSeconds());

	auto Go = [this, Dt](std::initializer_list<FKey> Ks) { for (const FKey& K : Ks) { if (PlayerOwner->WasInputKeyJustPressed(K)) return true; const float H = PlayerOwner->GetInputKeyTimeDown(K) - 0.4f; if (H > 0 && FMath::FloorToInt(H / 0.09f) != FMath::FloorToInt((H - Dt) / 0.09f)) return true; } return false; };
	auto Part = [](int32 X) { return X < 2 ? 0 : X < 6 ? 1 : X < 8 ? 2 : 3; }; const bool bLive = T > 0.15f; int32 Do = -1;
	if (bLive)
	{
		const int32 Dx = (int32)Go({ EKeys::Right, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_LeftStick_Right }) - (int32)Go({ EKeys::Left, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_LeftStick_Left }), Dy = (int32)Go({ EKeys::Down, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down }) - (int32)Go({ EKeys::Up, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up });
		KeyY = (KeyY + Dy + 5) % 5; if (Dx) KeyX = KeyY < 4 ? (KeyX + Dx + 10) % 10 : From[(Part(KeyX) + Dx + 4) % 4];
		if (PlayerOwner->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom)) Do = KeyY < 4 ? KeyY * 10 + KeyX : 40 + Part(KeyX);
		if (Go({ EKeys::Gamepad_FaceButton_Left })) Do = 42; if (Art->Hit({ EKeys::Gamepad_FaceButton_Top })) Do = 41; if (Art->Hit({ EKeys::Gamepad_LeftTrigger })) Do = 40; if (Art->Hit({ EKeys::Gamepad_RightTrigger, EKeys::Gamepad_Special_Right })) Do = 43;
		if (Art->Hit({ EKeys::Gamepad_FaceButton_Right })) { Name = NameWas; T = 0; return true; }
	}
	const bool bBig = (Caps == 2) || (Caps == 1) != (Name.IsEmpty() || Name.EndsWith(TEXT(" ")));
	static const TCHAR* const F[9] = { TEXT("Button_Corner_UL"), TEXT("Button_Top"), TEXT("Button_Corner_UR"), TEXT("Button_Left"), nullptr, TEXT("Button_Right"), TEXT("Button_Corner_LL"), TEXT("Button_Bottom"), TEXT("Button_Corner_LR") };
	auto Cap = [&](int32 Id, int32 X, int32 Y, int32 N, const FString& Word, float Em, bool bLit)
	{
		const float W = N * 200.f - 16, H = 116, L = 928 + X * 200.f, Up = 816 + Y * 132.f; if (Art->Over(L, Up, W, H)) { if (Art->bMoved) { KeyX = X; KeyY = Y; } if (Art->bClick && bLive) { KeyX = X; KeyY = Y; Do = Id; } }
		const bool bOn = KeyY == Y && (Y < 4 ? KeyX == X : From[Part(KeyX)] == X); if (bOn) Art->Water(L + 10, Up + 10, W - 20, H - 20, DsIn::Rgb(2, 44, 34), DsIn::Rgb(0, 4, 3), DsIn::Rgb(40, 110, 90, 0.2f), 2600); else Art->Rect(L + 10, Up + 10, W - 20, H - 20, DsIn::P(0, 0, 0, 1));
		Art->Nine(F, L, Up, W, H, 40, bOn ? DsIn::P(0.5f, 0.78f, 0.7f) : DsIn::P(0.4f, 0.4f, 0.4f)); Art->Text(Word, L + W / 2, Up + H / 2, Em, bOn || bLit ? DsIn::Bright : DsIn::P(0.62f, 0.62f, 0.62f), 1);
	};
	for (int32 Y = 0; Y < 4; ++Y) for (int32 X = 0; X < 10; ++X) { const TCHAR C = Rows[Y][X]; Cap(Y * 10 + X, X, Y, 1, FString::Chr(bBig ? FChar::ToUpper(C) : C), 56, false); }
	Cap(40, 0, 4, 2, Caps == 2 ? TEXT("CAPS") : TEXT("Shift"), 46, Caps > 0); Cap(41, 2, 4, 4, TEXT("Space"), 46, false); Cap(42, 6, 4, 2, TEXT("Delete"), 46, false); Cap(43, 8, 4, 2, TEXT("Done"), 46, false);
	if (Do >= 0 && Do < 40 && Name.Len() < 16) { const TCHAR C = Rows[Do / 10][Do % 10]; Name.AppendChar(bBig ? FChar::ToUpper(C) : C); if (Caps == 1) Caps = 0; }
	else if (Do == 40) Caps = (Caps + 1) % 3; else if (Do == 41 && !Name.IsEmpty() && Name.Len() < 16) Name.AppendChar(' '); else if (Do == 42) Name.LeftChopInline(1); else if (Do == 43) { T = 0; return true; }

	struct FTip { const TCHAR* K; const TCHAR* W; }; static const FTip Tips[6] = { { TEXT("pad:Cross"), TEXT("Enter") }, { TEXT("pad:Square"), TEXT("Delete") }, { TEXT("pad:Triangle"), TEXT("Space") }, { TEXT("pad:L2"), TEXT("Shift") }, { TEXT("pad:R2"), TEXT("Done") }, { TEXT("pad:Circle"), TEXT("Cancel") } };
	if (DsPad::Dev() != DsPad::EDev::Keys) { float W = 0; for (const FTip& Q : Tips) W += 60 + Art->Width(Q.W, 40) + 60; float X = 1920 - (W - 60) / 2; for (const FTip& Q : Tips) { Art->Key(Q.K, X + 26, 1532, 52); Art->Text(Q.W, X + 60, 1532, 40, DsIn::Main); X += 60 + Art->Width(Q.W, 40) + 60; } }
	return false;
}

bool ADsIntroHud::Type()
{
	  if (T > 0.15f && !bBoard && (DsPad::Dev() != DsPad::EDev::Keys || Art->Hit({ EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_LeftStick_Down, EKeys::Gamepad_LeftStick_Up }))) { bBoard = true; T = 0; }
	const float Dy = bBoard ? -460 : 0; Art->Rect(0, 0, 3840, 2160, DsIn::P(0, 0, 0, 0.6f)); if (bBoard) Art->Popup(820, 400, 2200, 1200); else Art->Popup(1220, 860, 1400, 440); Art->Text(DSW(62A23C81), 1920, 970 + Dy, 53, DsIn::Main, 1); const bool bShift = PlayerOwner->IsInputKeyDown(EKeys::LeftShift) || PlayerOwner->IsInputKeyDown(EKeys::RightShift);
	if (T > 0.15f)
	{
		static const FKey Let[26] = { EKeys::A, EKeys::B, EKeys::C, EKeys::D, EKeys::E, EKeys::F, EKeys::G, EKeys::H, EKeys::I, EKeys::J, EKeys::K, EKeys::L, EKeys::M, EKeys::N, EKeys::O, EKeys::P, EKeys::Q, EKeys::R, EKeys::S, EKeys::T, EKeys::U, EKeys::V, EKeys::W, EKeys::X, EKeys::Y, EKeys::Z };
		static const FKey Dig[10] = { EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine }; auto Hits = [this](const FKey& K) { return PlayerOwner->WasInputKeyJustPressed(K); }; auto Add = [this](TCHAR C) { if (Name.Len() < 16) Name.AppendChar(C); };
		for (int32 I = 0; I < 26; ++I) if (Hits(Let[I])) Add(TCHAR((bShift || Name.IsEmpty() || Name.EndsWith(TEXT(" ")) ? 'A' : 'a') + I)); for (int32 I = 0; I < 10; ++I) if (Hits(Dig[I])) Add(TCHAR('0' + I));
		if (Hits(EKeys::SpaceBar) && !Name.IsEmpty()) Add(' '); if (Hits(EKeys::Hyphen)) Add('-'); if (Hits(EKeys::Apostrophe)) Add('\''); if (Hits(EKeys::Period)) Add('.'); if (Hits(EKeys::BackSpace)) Name.LeftChopInline(1);
		if (Art->Hit({ EKeys::Enter, EKeys::Escape })) { T = 0; return true; }
	}
	if (bBoard && Board()) return true;
	Art->Text(Name, 1920, 1112 + Dy, 58, DsIn::Bright, 1); if (FMath::Fmod(Art->Time, 1.f) < 0.5f) Art->Rect(1924 + Art->Width(Name, 58) / 2, 1082 + Dy, 4, 58, DsIn::Main); Art->Underline(1500, 1152 + Dy, 840, DsIn::P(1, 1, 1, 0.5f)); if (bBoard) Art->Text(FString::Printf(TEXT("%d / 16"), Name.Len()), 2900, 1112 + Dy, 38, DsIn::Sub, 2); return false;
}

void ADsIntroHud::DrawPop()
{
	Art->Rect(0, 0, 3840, 2160, DsIn::P(0, 0, 0, 0.88f)); TArray<FString> B; FString S;
	switch (Pop)
	{
	case 1: S = DSW(32079386); B = { DSW(E52FB365), DSW(7126CC0C) }; break; case 2: S = DSW(38031F44); B = { DSW(A3914A96), DSW(F1E1A5A3), DSW(2E05F64C) }; break;
	case 3: S = DSWX(070479D6, b9); break; default: S = DSW(70608BEE); B = { DSW(7126CC0C), DSW(E52FB365) };
	}
	const float H = B.Num() ? 280 + B.Num() * 100.f : 336, Y0 = 1080 - H / 2, Pw = B.Num() ? 1400 : 1240; Art->Popup(1920 - Pw / 2, Y0, Pw, H); Art->Keyed(S, 1920, Y0 + 130, 51, 70); if (B.Num()) { Art->Img(TEXT("StatusMessage_Underline_A"), 1380, Y0 + 222, 1080, 10, DsIn::P(0.8f, 0.8f, 0.8f)); PopSel = (PopSel + Down() + B.Num()) % B.Num(); } int32 Do = B.Num() && Yes() && T > 0.2f ? PopSel : -1;
	for (int32 I = 0; I < B.Num(); ++I) { const float Y = Y0 + 300 + I * 96; if (Art->Over(1500, Y - 48, 840, 96)) { if (Art->bMoved) PopSel = I; if (Art->bClick && T > 0.2f) Do = PopSel = I; } if (PopSel == I) Glow(1920, Y, 1000); Art->Text(B[I], 1920, Y, 51, PopSel == I ? DsIn::Bright : DsIn::Rest, 1); }
	Art->Key(TEXT("mouse_r"), 2478, Y0 + H + 54, 48); Art->Text(DSW(27164D5E), 2518, Y0 + H + 54, 37, DsIn::Main); if (T > 0.2f && (No() || (!B.Num() && (Yes() || Art->bClick)))) { Pop = 0; T = 0; return; } if (Do < 0) return;
	if (Pop == 1 && Do == 0) { Saved[Slot] = PackLook(); StoreSlots(); } else if (Pop == 2) { if (Do == 0) { UnpackLook(Saved[Slot]); Redress(); Peek = PeekOf = -1; } else { Saved[Slot] = Do == 1 ? PackLook() : FString(); StoreSlots(); } }
	else if (Pop == 4 && Do == 1 && bAgain) { Pop = 0; UnpackLook(OldLook); Ds::Store(); Back(); return; }
	else if (Pop == 4 && Do == 1) { Pop = 0; Name.Empty(); Ds::Save = FDsSave(); Go(EDsIntro::Menu); return; } Pop = 0; T = 0;
}

void ADsIntroHud::DrawClass()
{
	TArray<FString> L; for (const FDsClass& C : Ds::Classes) L.Add(C.Name); static int32 Was = -1; if (Was < 0) Was = Ds::Save.Class; const int32 H = List(L, 700, 1040, DSW(42750C3F), Was); if (Sel != Ds::Save.Class) Set(Sel);
	Describe(L[Sel], DsIn::Told[FMath::Min(Sel, 9)], 1640);

	const float X = 2820, R = X + 900; Art->Popup(X, 300, 900, 1288); Bottom(DSW(B438B5DE), 1288, X, 900);
	float Y = 390; auto One = [&](const FString& I, const FString& W, int32 V) { Art->ImgC(*(TEXT("StatIcon_") + I + TEXT("_Small")), X + 96, Y - 2); Art->Text(W, X + 150, Y, 43, DsIn::Main); Art->Text(FString::FromInt(V), R - 90, Y, 43, DsIn::Main, 2); Art->Underline(X + 90, Y + 36, 720, DsIn::P(1, 1, 1, 0.3f)); };
	One(TEXT("SoulLevel"), DSW(A3505D82), Ds::Save.Level()); Y += 148; for (int32 I = 0; I < 8; ++I) { One(DsEight::Pic[I], DsEight::Word[I], Ds::Save.Stat[I]); Y += 92; }
	if (H < 0 && No()) Set(Was); else if (H < 0) return; Was = -1; Page = EDsMake::Main; Sel = 1;
}

void ADsIntroHud::DrawGift()
{
	TArray<FString> L; for (const DsIn::FGift& G : DsIn::Gifts) L.Add(G.Name); const int32 H = List(L, 920, 1040, DSW(77F86918), Gift); const DsIn::FGift& G = DsIn::Gifts[Sel];
	if (G.Id)
	{
		Art->Img(TEXT("SlotBG_Lg"), 1794, 1335, 252, 290); Art->Img(*(TEXT("InvIcon_") + Ds::ImgOf(G.Cat, G.Id)), 1804, 1364, 232, 232); Describe(G.Name, G.Say, 1660);
		const float X = 2820, R = X + 900; Art->Popup(X, 300, 900, 320); Bottom(DSW(2CD5B14E), 320, X, 900); const TCHAR* N[2] = { TEXT("Quantity"), TEXT("Weight") }; const TCHAR* Nw[2] = { DSW(DBB3D260), DSW(4BCC2871) }; const FString V[2] = { G.Num, G.Wt };
		for (int32 I = 0; I < 2; ++I) { const float Y = 358 + 78 * I; Art->ImgC(*(FString(TEXT("StatIcon_")) + N[I] + TEXT("_Small")), X + 96, Y - 2); Art->Text(Nw[I], X + 150, Y, 43, DsIn::Main); Art->Text(V[I], R - 90, Y, 43, DsIn::Main, 2); Art->Underline(X + 90, Y + 33, 720, DsIn::P(1, 1, 1, 0.3f)); }
	}
	if (H >= 0) Gift = H; if (H >= 0 || No()) { Page = EDsMake::Main; Sel = 2; }
}

void ADsIntroHud::DrawLooks()
{
	TArray<FString> L; for (const TCHAR* N : DsIn::Cats) L.Add(N); if (Page == EDsMake::Looks) { const int32 H = List(L, 640, 1190, DSW(C0A94988), -1, 83); Strip(DsIn::CatSay[Sel]); if (H >= 0) { Cat = H; Page = EDsMake::Part; Row = 0; } else if (No()) { Page = EDsMake::Main; Sel = 5; } return; }

	Art->Popup(260, 300, 640, 1190); Bottom(DSW(C0A94988), 1190, 260, 640); const float Top = 300 + (1190 - 136 - 83 * 12) / 2.f + 83 / 2.f + 6; for (int32 I = 0; I < 12; ++I) { const float Y = Top + 83 * I; if (I == Cat) Glow(580, Y, 740); Art->ImgC(TEXT("BulletPoint"), 334, Y, DsIn::P(1, 1, 1, 0.5f)); Art->Text(L[I], 382, Y, 51, I == Cat ? DsIn::Main : DsIn::L(0.0908f, 0.0908f, 0.0908f)); Art->Underline(400, Y + 30, 440, DsIn::P(1, 1, 1, 0.15f)); }
}

void ADsIntroHud::DrawPart(float Dt)
{

	struct FRow { const TCHAR* Head = nullptr; TArray<int32> Pics; int32 Per = 0, Lines = 0; float Size = 0; int32 Now = 0; TFunction<void(int32)> Put; const TCHAR* Say = nullptr; float* F = nullptr; float Min = 0, Max = 1, ShowMin = 0, ShowMax = 100, Step = 1; FVector3f* C = nullptr; int32 Comp = 0; bool bPeek = true; };
	FDsFace& V = Ds::Save.Face; TArray<FRow> R; auto Pics = [](const auto& L) { TArray<int32> O; for (const auto& P : L) O.Add(P.Pic); return O; }; const FString Word = DsWords::Upper(DsWords::Of(DsIn::Cats[Cat]));
	auto Grid = [&R](const TCHAR* H, const TArray<int32>& P, int32 Per, int32 Lines, float Z, int32& To) { FRow X; X.Head = H; X.Pics = P; X.Per = Per; X.Lines = Lines; X.Size = Z; X.Now = To; X.Put = [&To](int32 I) { To = I; }; R.Add(X); };
	auto Parts = [&](const TCHAR* H, int32 K, int32 Lines) { Grid(H, Pics(DsFace::Book().Part[K]), 4, Lines, 164, V.Part[K]); };
	auto Bar = [&R](const TCHAR* Say, float& F, float A, float B, float Sa, float Sb, float St) { FRow X; X.Say = Say; X.F = &F; X.Min = A; X.Max = B; X.ShowMin = Sa; X.ShowMax = Sb; X.Step = St; R.Add(X); };
	auto Bars = [&]() { for (int32 I = 0; I < FDsFace::Slides; ++I) { const DsFace::FSlide& S = DsFace::Book().Slide[I]; if (S.Cat == Cat && S.bMenu) Bar(S.Label, V.Slide[I], S.Min, S.Max, S.ShowMin, S.ShowMax, S.Step); } };
	auto Colour = [&](const TCHAR* H, int32 C) { const DsFace::FRange& Q = DsFace::Book().Range[C]; static const TCHAR* const N[3] = { DSW(A9699CB0), DSW(76CD956E), DSW(DE0EDE95) }; const float A[3] = { 0, Q.S0, Q.V0 }, B[3] = { 359, Q.S1, Q.V1 }; for (int32 I = 0; I < 3; ++I) { FRow X; X.Head = I ? nullptr : H; X.Say = N[I]; X.C = &V.Col[C]; X.Comp = I; X.F = &V.Col[C][I]; X.Min = A[I]; X.Max = B[I]; X.ShowMax = I ? 100 : 359; R.Add(X); } };
	switch (Cat)
	{
	case 0: { TArray<int32> P; for (int32 I = 0; I < 24; ++I) P.Add(DsFace::Book().Look[(Ds::Save.Gender ? 24 : 0) + I].Pic); Grid(nullptr, P, 4, 6, 164, V.Preset); R[0].Put = [&V](int32 I) { V.Take(Ds::Save.Gender, I, &Ds::Save.Voice, &Ds::Save.Walk); }; break; }
	case 1: { TArray<int32> P = Pics(DsFace::Book().Tone); P.Remove(-1); Grid(DSW(0F05CD42), P, 7, 2, 96, V.Tone); Bars(); Colour(DSW(537735BD), FDsFace::SkinC); break; }
	case 3: Parts(DSW(F5F23BA5), 0, 2); Grid(DSW(3FF21E7D), Pics(DsFace::Book().Brow), 4, 2, 164, V.Brow); Bars(); Colour(DSW(9FEE5944), FDsFace::BrowC); break;
	case 4: Parts(nullptr, 1, 1); Bars(); Grid(nullptr, Pics(DsFace::Book().Iris), 5, 1, 116, V.Iris); Colour(DSW(066E4267), FDsFace::IrisA); Colour(DSW(076E43FA), FDsFace::IrisB); Bar(DSW(E46FDA64), V.Glow, 0, 1, 0, 100, 1); break;
	case 5: Parts(nullptr, 2, 4); Bars(); break; case 6: Parts(nullptr, 3, 4); Bars(); break;
	case 7: Parts(nullptr, 4, 4); Bars(); Grid(DSW(60403B91), Pics(DsFace::Book().Teeth), 4, 1, 164, V.Teeth); break; case 8: Parts(nullptr, 5, 4); Bars(); break;
	case 9: Grid(nullptr, Pics(DsFace::Book().Hair), 4, 6, 164, V.Hair); Colour(DSW(D56D6C82), FDsFace::HairC); break;
	case 10: Grid(DsWords::Foreign() ? DSWX(22EC86BB, w1) : DSWX(27DD9A14, w1cu), Pics(DsFace::Book().Side), 4, 2, 164, V.Side); Grid(DSWX(1AD67573, w1), Pics(DsFace::Book().Must), 4, 2, 164, V.Must); Grid(DSWX(2CFFBFDD, w1), Pics(DsFace::Book().Chin), 4, 2, 164, V.Chin); Colour(DSW(C36FCB7A), FDsFace::ChinC); break;
	case 11:
	{
		TArray<int32> Sl; for (int32 D : V.Decal) Sl.Add(DsFace::Book().Decal[D].Pic); Grid(DSW(6212E9D5), Sl, 4, 1, 164, Patch); static const TCHAR* const SN[4] = { DSW(920E6771), DSW(8F0E62B8), DSW(900E644B), DSW(950E6C2A) }; R[0].Head = SN[Patch]; R[0].bPeek = false;
		for (int32 G = 0; G < 2; ++G) { TArray<int32> P, Ids; for (int32 I = 0; I < DsFace::Book().Decal.Num(); ++I) { const int32 Q = DsFace::Book().Decal[I].Group; if (Q < 0 || (Q == 2) == (G == 1)) { P.Add(DsFace::Book().Decal[I].Pic); Ids.Add(I); } } int32 Now = Ids.Find(V.Decal[Patch]); int32& To = V.Decal[Patch]; Grid(G ? DSW(A366DE01) : DSW(F04424A4), P, 4, G ? 2 : 2, 150, Now); R.Last().Put = [&V, &To, Ids, this](int32 I) { if (To != Ids[I]) { To = Ids[I]; V.At[Patch] = FVector3f(0, DsFace::Book().Decal[To].Ty, DsFace::Book().Decal[To].Size); V.Turn[Patch] = 0; } }; }
		Bar(DSW(EC38856C), V.At[Patch].X, -0.5f, 0.5f, -50, 50, 1); Bar(DSW(ED3886FF), V.At[Patch].Y, -0.25f, 0.75f, -50, 50, 1); Bar(DSW(92D0B25E), V.Turn[Patch], -180, 180, -180, 180, 1); Bar(DSW(E555E987), V.At[Patch].Z, 0.1f, 1, 10, 100, 1); break;
	}
	default: Bars(); break;
	}
	float Fix = 200, Var = 0; for (const FRow& W : R) { Fix += W.Head ? 58 : 0; if (W.F) Var += 92; else Fix += W.Lines * (W.Size + 12) + (W.Pics.Num() > W.Per * W.Lines ? 44 : 16); }
	const float Pitch = 92 * FMath::Clamp((1560 - Fix) / FMath::Max(1.f, Var), 0.6f, 1.f), H = Fix + Var * Pitch / 92, X = 2880, Wd = 840, Mid = X + Wd / 2; Art->Popup(X, 300, Wd, H); Bottom(*Word, H, X, Wd);
	static TArray<int32> Cur; static int32 CurCat = -1; if (CurCat != Cat || Cur.Num() != R.Num()) { CurCat = Cat; Cur.Init(0, R.Num()); for (int32 I = 0; I < R.Num(); ++I) if (!R[I].F) Cur[I] = FMath::Max(0, R[I].Now); Row = 0; }
	const int32 D = Down(), S = Side(); bool bDo = Yes() && T > 0.1f, bNew = false, bTint = false, bTook = false;
	if (D) { const FRow& W = R[Row]; const int32 To = W.F ? -1 : Cur[Row] + D * W.Per; if (To >= 0 && To < W.Pics.Num()) Cur[Row] = To; else Row = FMath::Clamp(Row + D, 0, R.Num() - 1); } if (S && !R[Row].F) Cur[Row] = FMath::Clamp(Cur[Row] + S, 0, R[Row].Pics.Num() - 1);
	float Y = 350;
	for (int32 I = 0; I < R.Num(); ++I)
	{
		FRow& W = R[I]; if (W.Head) { Art->Text(W.Head, Mid, Y + 20, 40, DsIn::Sub, 1); Y += 58; }
		if (!W.F)
		{
			const int32 Num = W.Per * W.Lines, Pg = Cur[I] / Num, Pgs = (W.Pics.Num() + Num - 1) / Num; const float Z = W.Size, X0 = Mid - (W.Per * (Z + 12) - 12) / 2;
			for (int32 K = 0; K < Num && Pg * Num + K < W.Pics.Num(); ++K)
			{
				const int32 J = Pg * Num + K; const float Tx = X0 + K % W.Per * (Z + 12), Ty = Y + K / W.Per * (Z + 12); if (Art->Over(Tx, Ty, Z, Z)) { if (Art->bMoved) { Row = I; Cur[I] = J; } if (Art->bClick && T > 0.1f) { Row = I; Cur[I] = J; bDo = true; } }
				Art->Img(*FString::Printf(TEXT("cc_%d"), W.Pics[J]), Tx, Ty, Z, Z); if (W.Pics[J] == DsFace::Book().Decal[0].Pic) Art->Text(DSW(E79B271A), Tx + Z / 2, Ty + Z / 2, 34, DsIn::Rest, 1); if (J == W.Now) Art->ImgC(TEXT("InvEquipped_Icon"), Tx + 24, Ty + 24);
				if (Row == I && Cur[I] == J) { const float E = Z * 0.075f; Art->Img(TEXT("SlotSelected_Ring"), Tx - E, Ty - E, Z + 2 * E, Z + 2 * E, DsIn::P(0.118f, 0.36f, 0.31f)); const FLinearColor Ed(0.588f, 0.769f, 0.651f); Art->Rect(Tx, Ty, Z, 4, Ed); Art->Rect(Tx, Ty + Z - 4, Z, 4, Ed); Art->Rect(Tx, Ty, 4, Z, Ed); Art->Rect(Tx + Z - 4, Ty, 4, Z, Ed); }
			}
			Y += W.Lines * (Z + 12);
			if (Pgs > 1) { for (int32 K = 0; K < Pgs; ++K) { const float Px = Mid + (K - (Pgs - 1) / 2.f) * 40; Art->ImgC(K == Pg ? TEXT("StatPageIndicator_Selected") : TEXT("StatPageIndicator"), Px, Y + 12); if (Art->bClick && Art->Over(Px - 20, Y - 8, 40, 44)) { Row = I; Cur[I] = K * Num; } } Y += 44; } else Y += 16;
			if (bDo && Row == I && W.Now != Cur[I]) { bNew = Peek < 0 || Peek != Cat * 100000 + Patch * 10000 + I * 1000 + Cur[I]; W.Put(Cur[I]); bTook = true; if (Cat == 11 && I == 0) { const int32 Keep = Patch; CurCat = -1; Patch = Keep; } bDo = false; }
			continue;
		}
		const float Sx = X + 84, Sw = Wd - 168, Ty = Y + Pitch * 0.27f, Cy = Y + Pitch * 0.68f, N = FMath::Max(1.f, FMath::Abs((W.ShowMax - W.ShowMin) / FMath::Max(0.001f, W.Step))); float K = FMath::Clamp((*W.F - W.Min) / (W.Max - W.Min), 0.f, 1.f); const float K0 = K; const bool bOn = Row == I;
		if (Art->Over(Sx - 20, Y, Sw + 40, Pitch)) { if (Art->bMoved) Row = I; if (PlayerOwner->IsInputKeyDown(EKeys::LeftMouseButton) && T > 0.1f) { Row = I; K = FMath::RoundToFloat(FMath::Clamp((Art->Mx - Sx) / Sw, 0.f, 1.f) * N) / N; } }
		if (bOn)
		{
			static float Held = 0; auto Dn = [this](const FKey& Q) { return DsBind::MenuDown(PlayerOwner, Q); }; const float Lx = PlayerOwner->GetInputAnalogKeyState(EKeys::Gamepad_LeftX); const int32 G = (int32)(Dn(EKeys::D) || Dn(EKeys::Right) || Dn(EKeys::Gamepad_DPad_Right) || Lx > 0.5f) - (int32)(Dn(EKeys::A) || Dn(EKeys::Left) || Dn(EKeys::Gamepad_DPad_Left) || Lx < -0.5f); Held = G ? Held + Dt * 30 : 0; int32 M = S; if (!M && Held > 8) { M = (int32)(Held - 8) * G; Held -= (int32)(Held - 8); }
			if (M) K = FMath::Clamp((FMath::RoundToFloat(K * N) + M) / N, 0.f, 1.f);
		}
		Art->Text(W.Say, Sx, Ty, 34, bOn ? DsIn::Main : DsIn::Rest); Art->Text(W.Step < 1 ? FString::Printf(TEXT("%.1f"), FMath::Lerp(W.ShowMin, W.ShowMax, K)) : FString::FromInt(FMath::RoundToInt(FMath::Lerp(W.ShowMin, W.ShowMax, K))), Sx + Sw, Ty, 34, bOn ? DsIn::Main : DsIn::Rest, 2);
		if (W.C)
		{
			const FVector3f C = *W.C; const float Sh = FMath::Min(30.f, Pitch * 0.34f); if (W.Comp == 0) Art->Img(TEXT("Color_HueStrip"), Sx, Cy - Sh / 2, Sw, Sh);
			else for (int32 J = 0; J < 48; ++J) { const float F = FMath::Lerp(W.Min, W.Max, J / 47.f); FLinearColor Q = FLinearColor(FMath::Min(359.f, C.X), W.Comp == 1 ? FMath::Min(1.f, F) : C.Y, W.Comp == 1 ? 1.f : F / W.Max).HSVToLinearRGB(); Q.A = 1; Art->Rect(Sx + Sw * J / 48, Cy - Sh / 2, Sw / 48 + 1, Sh, Q); }
		}
		else { Art->Img(TEXT("Slider_L"), Sx - 16, Cy - 16, 16, 32); Art->Img(TEXT("Slider"), Sx, Cy - 16, Sw, 32); Art->Img(TEXT("Slider_R"), Sx + Sw, Cy - 16, 16, 32); }
		Art->ImgC(TEXT("Slider_Indicator"), Sx + Sw * K, Cy, bOn ? DsIn::P(0.6f, 1, 0.9f) : FLinearColor::White);
		if (K != K0) { *W.F = FMath::Lerp(W.Min, W.Max, K); bTint = true; if (Cat == 10) V.Col[FDsFace::SideC] = V.Col[FDsFace::MustC] = V.Col[FDsFace::ChinC]; } Y += Pitch;
	}
	bTeeth = Cat == 7 && Row == R.Num() - 1; Strip(DsIn::CatSay[Cat]); if (bTook) Peek = PeekOf = -1; if (bNew) Redress(); else if (bTint && Doll) { PeekEnd(); Doll->Reface(); }
	if (!bTook && CurCat == Cat) { const FRow& W = R[Row]; const int32 To = W.F ? -1 : Cur[Row]; PeekAt(To < 0 || !W.bPeek || To == W.Now ? -1 : Cat * 100000 + Patch * 10000 + Row * 1000 + To, Dt, [&W, To] { W.Put(To); }); }
	if (No() && T > 0.1f) { PeekEnd(); CurCat = -1; Page = EDsMake::Looks; Sel = Cat; }
}

void ADsIntroHud::CreatorShots(float Dt)
{
	struct FShot { const TCHAR* N; float Wait; TFunction<void()> Do; }; static int32 Notch = 0, WantRow = -1, Pull = 0; static bool bHeld = false, bBegun = false; FDsSave& V = Ds::Save;
	auto Axis = [this](const FKey& K, float X) { PlayerOwner->InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, K, X, 0.016f, 1, FPlatformTime::Cycles64())); };
	auto Send = [this](const FKey& K, bool bDown) { PlayerOwner->InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, K, bDown ? IE_Pressed : IE_Released, bDown ? 1.f : 0.f, false, FPlatformTime::Cycles64())); };
	auto Who = [this, &V](int32 Sex, int32 Look, const TCHAR* Class) { V.Gender = Sex; V.Face.Take(Sex, Look); Set(FMath::Max(0, Ds::Classes.IndexOfByPredicate([Class](const FDsClass& C) { return C.Name == DsWords::En(Class); }))); };
	auto Pad = [](int32 Kind) { DsOpt::Prompts = Kind; FSlateApplication::Get().ProcessKeyDownEvent(FKeyEvent(EKeys::Gamepad_LeftThumbstick, FModifierKeysState(), 0, false, 0, 0)); };
	auto Rides = [](int32 On) { if (IConsoleVariable* X = IConsoleManager::Get().FindConsoleVariable(TEXT("ds.FaceRide"))) X->Set(On); };
	auto Open = [this](EDsMake P, int32 S, int32 C = 0, int32 R = -1) { Page = P; Sel = S; Cat = C; T = 0; WantRow = R; };
	  static const bool bStands = FParse::Param(FCommandLine::Get(), TEXT("CreatorStands"));
	  static const bool bParts = FParse::Param(FCommandLine::Get(), TEXT("CreatorLamps"));
	auto Lit = [this](int32 From, int32 To, bool bSky) { for (int32 I = 0; I < Lamps.Num(); ++I) if (Lamps[I]) Lamps[I]->SetVisibility(I >= From && I <= To); if (Sky) Sky->SetVisibility(bSky); };

	static const bool bAll = FParse::Param(FCommandLine::Get(), TEXT("CreatorAll")); static TArray<FString> Nm; static TArray<FShot> Al;
	if (bAll && !Al.Num())
	{
		Nm.Reserve(96); auto One = [&](const FString& N, float W, TFunction<void()> F) { FShot& X = Al.AddDefaulted_GetRef(); X.N = *Nm.Add_GetRef(N); X.Wait = W; X.Do = MoveTemp(F); };
		One(TEXT("a_begin"), 7, [Who, this] { Who(0, 0, DSW(84B94215)); Go(EDsIntro::Create); }); One(TEXT("a_near"), 2, [Open] { Open(EDsMake::Looks, 0); Notch = 5; });
		for (int32 G = 0; G < 2; ++G) for (int32 I = 0; I < 24; ++I) One(FString::Printf(TEXT("a_%s%02d"), G ? TEXT("f") : TEXT("m"), I), I ? 1.1f : 3.f, [Who, this, G, I]
		{
			const DsFace::FBook& B = DsFace::Book(); FDsFace& X = Ds::Save.Face; const int32 K = G * 24 + I; if (!I) Who(G, 0, DSW(84B94215)); X.Take(G, I); X.Hair = I % B.Hair.Num(); X.Iris = K % B.Iris.Num(); X.Brow = K % B.Brow.Num(); X.Tone = K % B.Tone.Num(); X.Side = G ? 0 : I % B.Side.Num(); X.Must = G ? 0 : (I / 2) % B.Must.Num(); X.Chin = G ? 0 : (I / 3) % B.Chin.Num(); X.Teeth = I % B.Teeth.Num();
			for (int32 P = 0; P < 6; ++P) X.Part[P] = (K + P) % 16; for (int32 D = 0; D < 4; ++D) X.Decal[D] = D == I % 4 || D == (I + 1) % 4 ? 1 + (K * 2 + D) % (B.Decal.Num() - 1) : 0; Redress();
		});
		for (int32 K : { 29, 44, 0, 32, 6, 25, 9, 27 }) One(FString::Printf(TEXT("a_look%02d"), K), 1.4f, [this, Who, K] { Who(K / 24, K % 24, DSW(84B94215)); Redress(); });
		One(TEXT("a_eyes"), 2, [Open] { Open(EDsMake::Part, 0, 4); }); One(TEXT("a_gift_ring"), 1.5f, [Open] { Open(EDsMake::Gift, 5); });
	}
	static const bool bPeeks = FParse::Param(FCommandLine::Get(), TEXT("CreatorPeek"));
	auto Point = [this](float X, float Y, bool bPress = false) { Art->Mx = X; Art->My = Y; Art->bMoved = true; Art->bClick = bPress; }; auto Cell = [&Point](int32 I, bool bPress = false) { Point(2954 + I % 4 * 176 + 80, 350 + I / 4 * 176 + 80, bPress); };
	auto Tap = [&Send](const FKey& K) { Send(K, true); Send(K, false); };
	static const bool bClasses = FParse::Param(FCommandLine::Get(), TEXT("CreatorClasses"));
	if (bClasses && !Al.Num())
	{
		Nm.Reserve(96); auto One = [&](const FString& N, float W, TFunction<void()> F) { FShot& X = Al.AddDefaulted_GetRef(); X.N = *Nm.Add_GetRef(N); X.Wait = W; X.Do = MoveTemp(F); };
		One(TEXT("c_begin"), 7, [Who, this] { Who(0, 0, DSW(84B94215)); Go(EDsIntro::Create); }); One(TEXT("c_near"), 1, [Open] { Open(EDsMake::Class, 0); Notch = 4; });
		for (int32 G = 0; G < 2; ++G) for (int32 I = 0; I < Ds::Classes.Num(); ++I) One(FString::Printf(TEXT("c_%s%d"), G ? TEXT("f") : TEXT("m"), I), 0.9f, [this, &V, G, I] { V.Gender = G; V.Face.Take(G, G ? 5 : 2); V.Face.Hair = G ? 15 : 11; V.Face.Side = G ? 0 : 1; V.Face.Must = G ? 0 : 3; V.Face.Chin = G ? 0 : 3; Sel = I; Set(I); });
	}
	const TArray<FShot> L = bClasses ? Al : bPeeks ? TArray<FShot>{ { TEXT("p_begin"), 7, [&] { Who(0, 2, DSW(84B94215)); Go(EDsIntro::Create); } }, { TEXT("p_hair_open"), 2, [&] { Open(EDsMake::Part, 0, 9); } }, { TEXT("p_hair_over6"), 1, [&] { Cell(6); } }, { TEXT("p_hair_over9"), 1, [&] { Cell(9); } }, { TEXT("p_hair_back"), 1, [&] { Tap(EKeys::Escape); } },
		{ TEXT("p_hair_again"), 1, [&] { Open(EDsMake::Part, 0, 9); } }, { TEXT("p_hair_click9"), 1, [&] { Cell(9, true); } }, { TEXT("p_hair_over12"), 1, [&] { Cell(12); } }, { TEXT("p_hair_kept9"), 1, [&] { Tap(EKeys::Escape); } }, { TEXT("p_face_open"), 1, [&] { Open(EDsMake::Part, 0, 0); } }, { TEXT("p_face_over14"), 1, [&] { Cell(14); } }, { TEXT("p_face_back"), 1, [&] { Tap(EKeys::Escape); } },
		{ TEXT("p_beard_open"), 1, [&] { Open(EDsMake::Part, 0, 10); } }, { TEXT("p_beard_pad"), 1, [&] { Tap(EKeys::Gamepad_DPad_Right); } }, { TEXT("p_beard_pad2"), 1, [&] { Tap(EKeys::Gamepad_DPad_Right); } }, { TEXT("p_beard_back"), 1, [&] { Tap(EKeys::Gamepad_FaceButton_Right); } },
		{ TEXT("p_body_open"), 1, [&] { Open(EDsMake::BodyType, 0); } }, { TEXT("p_body_over"), 1.5f, [&] { Tap(EKeys::Down); } }, { TEXT("p_body_back"), 1, [&] { Tap(EKeys::Escape); } }, { TEXT("p_vo_open"), 1, [&] { Open(EDsMake::Foundation, 2); } }, { TEXT("p_vo_in"), 1, [&] { Tap(EKeys::Enter); } }, { TEXT("p_vo_b"), 1.5f, [&] { Tap(EKeys::Down); } }, { TEXT("p_vo_c"), 1.5f, [&] { Tap(EKeys::Down); } }, { TEXT("p_vo_d"), 1.5f, [&] { Tap(EKeys::Down); } }, { TEXT("p_vo_e"), 1.5f, [&] { Tap(EKeys::Down); } }, { TEXT("p_vo_f"), 1.5f, [&] { Tap(EKeys::Down); } }, { TEXT("p_vo_back"), 1, [&] { Tap(EKeys::Escape); } },
		{ TEXT("p_vo_in2"), 1, [&] { Tap(EKeys::Enter); } }, { TEXT("p_vo_b2"), 1.5f, [&] { Tap(EKeys::Down); } }, { TEXT("p_vo_take"), 1, [&] { Tap(EKeys::Enter); } } } : bAll ? Al : bParts ? TArray<FShot>{ { TEXT("k_lt_all"), 7, [&] { Who(1, 0, DSW(84B94215)); V.Walk = 1; Go(EDsIntro::Create); } }, { TEXT("k_lt_sky"), 1.5f, [&] { Lit(1, 0, true); } }, { TEXT("k_lt_rim"), 1.5f, [&] { Lit(0, 0, false); } }, { TEXT("k_lt_key"), 1.5f, [&] { Lit(1, 9, false); } },
		{ TEXT("k_lt_top"), 1.5f, [&] { Lit(10, 10, false); } }, { TEXT("k_lt_front"), 1.5f, [&] { Lit(11, 11, false); } }, { TEXT("k_lt_near"), 1.5f, [&] { Lit(12, 14, false); } }, { TEXT("k_lt_none"), 1.5f, [&] { Lit(1, 0, false); } }, { TEXT("k_env_shrine"), 2, [&] { Lit(0, 99, true); Env = 1; Room(); } }, { TEXT("k_env_stonefang"), 2, [&] { Env = 2; Room(); } }, { TEXT("k_env_default"), 2, [&] { Env = 0; Room(); } } } : bStands ? TArray<FShot>{
		{ TEXT("k_st_soldier_f"), 7, [&] { Who(1, 0, DSW(84B94215)); V.Walk = 1; Go(EDsIntro::Create); } }, { TEXT("k_st_soldier_m"), 3, [&] { Who(0, 2, DSW(84B94215)); V.Walk = 0; } }, { TEXT("k_st_temple_m"), 3, [&] { Who(0, 2, DSW(D48B74D1)); V.Walk = 0; } },
		{ TEXT("k_st_thief_f"), 3, [&] { Who(1, 0, DSW(774ED3E3)); V.Walk = 1; } }, { TEXT("k_st_thief_m"), 3, [&] { Who(0, 2, DSW(774ED3E3)); V.Walk = 0; } }, { TEXT("k_wk_a1"), 2.03f, [&] { Open(EDsMake::Walk, 0); } }, { TEXT("k_wk_a2"), 0.3f, [&] {} }, { TEXT("k_wk_b1"), 2, [&] { Sel = 1; } }, { TEXT("k_wk_b2"), 0.3f, [&] {} },
		{ TEXT("k_wk_heavy_b1"), 2, [&] { Who(1, 0, DSW(B6552ABC)); Open(EDsMake::Walk, 1); } }, { TEXT("k_wk_heavy_b2"), 0.3f, [&] {} } } : TArray<FShot>{
		{ TEXT("k_main_f"), 7, [&] { Who(1, 0, DSW(84B94215)); Go(EDsIntro::Create); } }, { TEXT("k_main_m"), 3, [&] { Who(0, 2, DSW(B6552ABC)); } },
		{ TEXT("k_main_near"), 2.5f, [&] { Axis(EKeys::Gamepad_RightTriggerAxis, 1); } }, { TEXT("k_main_far"), 3, [&] { Axis(EKeys::Gamepad_RightTriggerAxis, 0); Axis(EKeys::Gamepad_LeftTriggerAxis, 1); } },
		{ TEXT("k_class"), 2, [&] { Axis(EKeys::Gamepad_LeftTriggerAxis, 0); Open(EDsMake::Class, V.Class); } }, { TEXT("k_main_again"), 1.5f, [&] { Open(EDsMake::Main, 6); } },
		{ TEXT("k_body"), 1.5f, [&] { Open(EDsMake::BodyType, 0); } }, { TEXT("k_walk"), 1.5f, [&] { Open(EDsMake::Walk, 0); } }, { TEXT("k_looks_m"), 2, [&] { Open(EDsMake::Looks, 0); } },
		{ TEXT("k_looks_near"), 1.5f, [&] { Notch = 5; } }, { TEXT("k_looks_far"), 2, [&] { Notch = -10; } }, { TEXT("k_turn"), 0.9f, [&] { Notch = 5; Axis(EKeys::Gamepad_RightX, 1); } }, { TEXT("k_tip"), 0.6f, [&] { Axis(EKeys::Gamepad_RightX, 0); Axis(EKeys::Gamepad_RightY, -1); } },
		{ TEXT("k_mouth"), 1.5f, [&] { Axis(EKeys::Gamepad_RightY, 0); Open(EDsMake::Part, 0, 7); } }, { TEXT("k_teeth_in"), 0.5f, [&] { WantRow = 4; } }, { TEXT("k_teeth"), 2, [&] {} }, { TEXT("k_teeth_still"), 0.6f, [&] { Rides(0); Redress(); } },
		{ TEXT("k_teeth_0"), 1.2f, [&] { Rides(1); V.Face.Teeth = 0; Redress(); } }, { TEXT("k_teeth_1"), 1.2f, [&] { V.Face.Teeth = 1; Redress(); } }, { TEXT("k_teeth_2"), 1.2f, [&] { V.Face.Teeth = 2; Redress(); } }, { TEXT("k_teeth_3"), 1.2f, [&] { V.Face.Teeth = 3; Redress(); } }, { TEXT("k_teeth_4"), 1.2f, [&] { V.Face.Teeth = 4; Redress(); } }, { TEXT("k_teeth_5"), 1.2f, [&] { V.Face.Teeth = 5; Redress(); } }, { TEXT("k_teeth_6"), 1.2f, [&] { V.Face.Teeth = 6; Redress(); } }, { TEXT("k_teeth_7"), 1.2f, [&] { V.Face.Teeth = 7; Redress(); } },
		{ TEXT("k_teeth_side"), 0.6f, [&] { V.Face.Teeth = 0; Redress(); Axis(EKeys::Gamepad_RightX, 1); } },
		{ TEXT("k_teeth_other"), 1.5f, [&] { Axis(EKeys::Gamepad_RightX, 0); V.Face.Teeth = 2; Redress(); } }, { TEXT("k_teeth_shut"), 1.5f, [&] { WantRow = 0; } }, { TEXT("k_drag"), 1.5f, [&] { Open(EDsMake::Looks, 0); Pull = 30; } },
		{ TEXT("k_looks_f"), 2, [&] { Who(1, 5, DSW(B6552ABC)); } }, { TEXT("k_teeth_f"), 2.5f, [&] { Open(EDsMake::Part, 0, 7, 4); } }, { TEXT("k_hair_f"), 1.5f, [&] { Open(EDsMake::Part, 0, 9); } }, { TEXT("k_beard"), 2.5f, [&] { Who(0, 14, DSW(84B94215)); V.Face.Side = 1; V.Face.Must = 2; V.Face.Chin = 2; Redress(); Open(EDsMake::Part, 0, 10); } },
		{ TEXT("k_beard_teeth"), 2.5f, [&] { Open(EDsMake::Part, 0, 7, 4); } }, { TEXT("k_beard_still"), 0.6f, [&] { Rides(0); Redress(); } }, { TEXT("k_beard_still_shut"), 1.5f, [&] { WantRow = 0; } }, { TEXT("k_beard_shut"), 0.6f, [&] { Rides(1); Redress(); } }, { TEXT("k_done"), 2, [&] { Open(EDsMake::Main, 6); } }, { TEXT("k_pad_x"), 0.5f, [&] { Pad(2); } }, { TEXT("k_pad_ps"), 0.5f, [&] { Pad(1); } }, { TEXT("k_pad_face"), 2, [&] { Open(EDsMake::Looks, 0); } } };
	if (!bBegun) { if ((ShotAt += Dt) < 1) return; bBegun = true; Go(EDsIntro::Body); ShotAt = -1; return; }
	if (Notch) { bHeld = !bHeld; Send(Notch > 0 ? EKeys::MouseScrollUp : EKeys::MouseScrollDown, bHeld); if (!bHeld) Notch -= FMath::Sign(Notch); }
	if (Pull) { if (Pull == 30) { Art->Mx = 1900; Art->My = 1000; Send(EKeys::LeftMouseButton, true); } else if (Pull < 28) Art->Mx += 10; if (--Pull == 0) Send(EKeys::LeftMouseButton, false); }
	if (WantRow >= 0 && T > 0.2f) { Row = WantRow; WantRow = -1; }
	if (Glide < GlideFor) UE_LOG(LogTemp, Display, TEXT("Ds: creator on the way, %.2f of %.2f s: %.1f cm away, lens %.2f, yaw %.1f"), Glide, GlideFor, Eye.Dist, Eye.Lens, Eye.Q.Rotator().Yaw);
	if ((ShotAt += Dt) < (ShotNo < 0 ? 0.f : ShotNo % 2 ? 0.4f : L[ShotNo / 2].Wait)) return; ShotAt = 0; ++ShotNo; const int32 I = ShotNo / 2; if (I >= L.Num()) { FPlatformMisc::RequestExit(false); return; }
	if (ShotNo % 2 == 0) { L[I].Do(); return; }
	if (bPeeks) UE_LOG(LogTemp, Display, TEXT("Ds: PEEK %s: shown %d, kept: hair %d, face %d, body %d, voice %d, look %08x"), L[I].N, Peek, V.Face.Hair, V.Face.Preset, V.Gender, V.Voice, GetTypeHash(PackLook()));
	auto Seen2 = [this](const TCHAR* B) { const FVector P = Canvas->Project(Doll->GetMesh()->GetBoneLocation(B)); return FVector2D((P.X - Art->Ox) / Art->U, (P.Y - Art->Oy) / Art->U); }; const FVector2D Hd = Seen2(TEXT("head")), Ft = Seen2(TEXT("l_foot"));

	auto Way = [this](const TCHAR* B) { TInlineComponentArray<USkeletalMeshComponent*> Ps(Doll); for (const USkeletalMeshComponent* X : Ps) { const int32 k = X->GetBoneIndex(B); if (k < 0) continue; const FReferenceSkeleton& R = X->GetSkeletalMeshAsset()->GetRefSkeleton(); return 10 * FVector::Dist(X->GetBoneTransform(FName(B)).GetRelativeTransform(X->GetBoneTransform(R.GetBoneName(R.GetParentIndex(k)))).GetLocation(), R.GetRefBonePose()[k].GetLocation()); } return -1.0; };
	UE_LOG(LogTemp, Display, TEXT("Ds: creator %s: lower teeth %.1f mm, upper %.1f mm, tongue %.1f mm, beard %.1f mm from rest"), L[I].N, Way(TEXT("lower_pallete")), Way(TEXT("upper_pallete")), Way(TEXT("tongue01")), Way(TEXT("c_beard01_jnt")));
	UE_LOG(LogTemp, Display, TEXT("Ds: creator %s: view %d, %.1f cm away, lens %.2f, zoom %.3f, turn %.1f, tip %.1f, helmet %s, teeth %d, move %d (clip %d); head at %.0f %.0f, left foot at %.0f %.0f of 3840 x 2160"), L[I].N, View, Eye.Dist, Doll->EyeLens, Eye.Zoom, Turn, Tip, Doll->bBareHead ? TEXT("off") : TEXT("on"), (int32)bGrin, Doll->Cur, Doll->CurHeld, Hd.X, Hd.Y, Ft.X, Ft.Y);
	FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("MenuShots") / L[I].N + TEXT(".png"), true, false);
}
