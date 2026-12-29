#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "GameFramework/GameModeBase.h"
#include "DsData.h"
#include "DsIntro.generated.h"
class UBinkMediaPlayer; class UBinkMediaTexture; class UDsMenu; class ADsPlayer; class USoundWaveProcedural; class UAudioComponent; class UPointLightComponent;

enum class EDsIntro : uint8 { Sony, Studios, Bluepoint, Logo, Title, Menu, Settings, Body, Create, Film, Attract, Leave, Credits, Partner };
enum class EDsMake : uint8 { Main, Class, Gift, Foundation, BodyType, Walk, Voice, Looks, Part };

UCLASS()
class NEXUSUE_API ADsIntroHud : public AHUD
{
	GENERATED_BODY()
public:
	virtual void DrawHUD() override;
private:
	UPROPERTY() TObjectPtr<UDsMenu> Art; UPROPERTY() TObjectPtr<UBinkMediaPlayer> Film; UPROPERTY() TObjectPtr<UBinkMediaTexture> FilmTex; UPROPERTY() TObjectPtr<ADsPlayer> Doll;
	UPROPERTY() TObjectPtr<UAudioComponent> Sound; UPROPERTY() TObjectPtr<USoundWaveProcedural> Wave; UPROPERTY() TObjectPtr<AActor> Stage;   UPROPERTY() TObjectPtr<AActor> Behind; UPROPERTY() TObjectPtr<class USkyLightComponent> Sky; UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lamps;
	EDsIntro At = EDsIntro::Sony; EDsMake Page = EDsMake::Main; float T = 0, Idle = 0, Skip = 0;
	int32 Sel = 0, Cat = 0, Row = 0, Env = 0, Slot = 0, Pop = 0, PopSel = 0, Patch = 0, Gift = 8; bool bTyping = false, bFilm = false; FString Name;   bool bBoard = false; int32 KeyX = 0, KeyY = 1, Caps = 0; FString NameWas; TArray<FString> Saved;
	  FString CreditsFilm; bool bCleared = false;
	struct FLine { FString Film, Text; float From, Len; }; TArray<FLine> Lines;

	void Hear(const TCHAR* Cue, float Vol = 1, const TCHAR* Else = nullptr); void Hush(float Fade); void Listen(); FString Want, WantElse; float WantVol = 1; int32 HeardId = 0; bool bAsked = false;

	float StillIn = 0.6f, StillOut = 0.6f, StillGo = 2.9f, StillEnd = 3.5f, PressAt = 12, Attract = 60, Shown = 0; void ReadTimes(); TSet<FString> Missed;
	void Go(EDsIntro N); void Roll(const TCHAR* File, bool bLoop); void Stop(); void Noise(const TCHAR* File, bool bLoop, float Vol = 1); void Show(); bool Over() const; void Subtitles(const TCHAR* File);
	bool Yes() const; bool No() const; bool AnyKey() const; float Awake = 0; int32 Down() const; int32 Side() const;

	  bool bAgain = false; FString OldLook; void Back();
	int32 Peek = -1, PeekOf = -1, HeardVo = 100, HeardNr = 0; float PeekFor = 0; void PeekAt(int32 Next, float Dt, TFunctionRef<void()> Put); void PeekEnd(); void HearVo(int32 I);
	void Set(int32 Class); void Redress(); void Build(); void DrawStage(float Dt); void Room();

	struct FEye { FQuat Q = FQuat::Identity; FVector At = FVector::ZeroVector; float Dist = 325, Lens = 23, Zoom = 0, Max = 0.5f, Near = 0, Far = 0; };

	FEye Eye; int32 View = -1; EDsMake Seen = EDsMake::Main; float Turn = 0, Tip = 0, ZoomBy = 0, Wheel = 0, Glide = 0, GlideFor = 0, DragX = 0, DragY = 0; bool bDrag = false;
	  bool bTeeth = false, bGrin = false, bNearer = false, bDressed = false; FEye Goal() const; void Handle(float Dt); void PlaceEye(float Dt);
	void Title(); void Header(const TCHAR* Word); void DrawMenu(); void DrawBody(); void DrawCreate(float Dt); void DrawFoundation(); void DrawMain(); void DrawGift(); void DrawClass(); void DrawLooks(); void DrawPart(float Dt); void DrawPop();
	void Strip(const FString& S); void Bottom(const TCHAR* Word, float H, float X, float W); void Describe(const FString& Head, const FString& Body, float Y); void Press(const TCHAR* Word, float Cy, bool bOn); bool Type(); bool Board();

	int32 List(const TArray<FString>& L, float W, float H, const TCHAR* Word, int32 Now, float Pitch = 85, uint32 Dim = 0);
	void Glow(float Mid, float Cy, float W = 830) const; FString PackLook() const; void UnpackLook(const FString& S); void StoreSlots();
	void Finish(); friend class ADsTour; void Shots(float Dt); void CreatorShots(float Dt); float ShotAt = 0; int32 ShotNo = -1;
};

UCLASS()
class NEXUSUE_API ADsIntroMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	ADsIntroMode();
};
