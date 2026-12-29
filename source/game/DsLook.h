#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UObject/ObjectKey.h"
#include "DsEach.h"
#include "DsLook.generated.h"

struct FDsDust; class UPostProcessComponent; class UMaterialInstanceDynamic; class ULocalLightComponent; class UStaticMeshComponent;

UCLASS()
class ADsLook : public AActor
{
	GENERATED_BODY()
public: float Trial(const TCHAR* K) const { return T(K); }
	  static float Died;
	ADsLook();
	virtual void Tick(float Dt) override;
	bool Init(const FString& Map);
	static ADsLook* Get(UWorld* W);   void Anew();
	FVector SkyAt(const FVector& P) const;

	TMap<FString, float> Try;

	  void Cut() { MeterN = 0; CutFor = 0.3f; } float CutFor = 0; float MeterRing[4] = {}; int32 MeterN = 0, MeterSeen = 0; float ExpLin = 0, EvNow = 0, MeterLog = 0; FVector LastCam = FVector::ZeroVector;
	static constexpr float Scale = 1.f / 1024;

	static constexpr float Rich = 10.f, FilmRich = 2.3077f;

	struct FSet { float Shut = 0, Sun = 1, Gobo = 1, Sky = 1, Cam = 0, Min = 0, Max = 32, Bias = 0, Sat = 1, Con = 1, Gam = 1, FK = 0.01f, FH = 0, FA = 0, FDen = 0.01f, FAbs = 0.1f, FDir = 0.4f, BT = 1, BS = 1, VS = 0.2f, VE = 0.6f, VK = 0.7f, VI = 1;   FVector Filter = FVector(1), Sh = FVector(0), Mid = FVector(0.5), Hi = FVector(1), FCol = FVector(1), FAmb = FVector(0), Off = FVector(0); };

	FSet At(const FVector& P, int32 In = 0) const;
	  ULocalLightComponent* Add(const FString& Line);
	  void Switch(const FString& Name, bool bOn);   int32 Switch(const FString& Name, const FVector& At, int32 Room, bool bOn);

	struct FPart { float R = 1, E = 1, W = 1, F = 0; };   static const TArray<FPart>& Parts(float Reach);   float PartFog(const FVector& P) const;
	  static void Everybody(ULightComponent* C);
	  void DustMake(const FBox& B, const FVector& From, FDsDust& O) const; void DustNow(FDsDust& O) const;
	  void Also(ULocalLightComponent* C, float Whole, float Reach, float Fog, float Peak, const TCHAR* Name);
	  bool SunAt(const FVector& P, FVector& Dir, FVector& E) const;

private:

	struct FVol { int32 Prio = 0, Part = 0; FVector C, S, X, Y, Z, Fade; TArray<TPair<FString, FVector>> Set; };
	struct FSun { FString Pic; float Mean = 1, Drift = 0, Size = 8000, Lux = 0; FVector Col, Dir, C, S; };
	struct FLamp {   static inline uint32 Count = 0; uint32 Id = ++Count;   float Fg = 1;   bool bOwn = false; TWeakObjectPtr<ULocalLightComponent> L;   float Ev = 1; float I = 0, Low = 0, Seed = 0, Ref = 0, EMin = 0, EMax = 0, Fog = 0,   Par = 1, R = 0; bool bSpot = false,   bRoomOff = false;   FVector Own = FVector(1e9); int32 Room = -1;   int32 Gobo = -1;   float Mean = 1; bool bFar = false;   float Whole = 0; FVector P; FString Name; }; static int32 GoboNo(const FString& Name); static float GoboMean(int32 No); void PicturesNow(const FVector& Cam, float Dt); float PicClock = 0; int32 RoomTurn = -1; void RoomsNow();

	struct FFogBox { FLinearColor V[6]; FVector C = FVector::ZeroVector; float R = 0, Near = 0, Fade = 0, Share = -1; bool bAdd = false, bFar = false, bVoid = false; int32 Room = -1; FString Part; double At(const FVector& P) const; }; TArray<FFogBox> FogBoxes;
	  struct FBins { TArray<int32> Of; FVector Cam = FVector(1e12), Fw = FVector::ZeroVector, Up = FVector::ZeroVector; double Tx = 1; bool bAll = false; } Bins;
	void FogBins(const TArray<int32, TInlineAllocator<320>>& L, const FVector& Cam, const FRotator& Turn, double Tx, double Ty, TFunctionRef<void(int32, const FLinearColor&)> Put);
	TArray<FLinearColor> Sent; int32 MostBoxes = 0; void BoxesNow(const FSet& S, const FVector& Cam, const APlayerController* PC, float Dt); bool bOwnFog = false;
	UPROPERTY() TObjectPtr<class UMaterialParameterCollection> FogSet; virtual void EndPlay(const EEndPlayReason::Type Why) override;
	TArray<FVol> Vols; TArray<FSun> Suns; TArray<FLamp> Lamps; float Clock = 0; int32 SunNow = -1, SkyNow = -1;
	struct FSky { FString Pic; float Nits = 0, Yaw = 0; FVector Mean; }; TArray<FSky> Sky; FVector Room1, Room2; TArray<float> FogWas;
	UPROPERTY() UPostProcessComponent* PP = nullptr;
	UPROPERTY() UMaterialInstanceDynamic* Grade = nullptr;
	UPROPERTY() TArray<UMaterialInstanceDynamic*> Domes;
	UPROPERTY() TArray<UMaterialInstanceDynamic*> Vistas;
	UPROPERTY() TArray<UStaticMeshComponent*> Round;
	UPROPERTY() TArray<UMaterialInstanceDynamic*> Fills;
	  void Bounce(bool bOn, float SkyK); int32 BounceNow = -1, RaysWas = -1; bool bStoredOnly = false;
	UPROPERTY() TArray<class UStaticMeshComponent*> FillBox;
	float GiOn = 0;

	struct FGi { FIntVector N = FIntVector::ZeroValue; FVector O, S; const uint16* A = nullptr; const uint8* D = nullptr; TSharedPtr<class IMappedFileHandle> Handle; TSharedPtr<class IMappedFileRegion> Region; TSharedPtr<TArray64<uint8>> Whole; }; TArray<FGi> Gi;
	  TArray<FVector4> WetLamps;   TArray<float> WetAt;
	float GiClock = 0, GiStatic = 100;   TSet<FName> GiMasters;
	bool GiAt(const FVector& P, FVector& Amb, FVector& Dir) const;
	void GiActors(bool bStatic);

	int32 GiRight(class UMeshComponent* C);
	int32 GiBoxOf(const class UMeshComponent* C) const;
	  UPROPERTY() TArray<class UTexture*> GiPics;
	  UPROPERTY() TArray<UMaterialInstanceDynamic*> GiKeep;
	TMap<TPair<TObjectKey<class UMaterialInterface>, int32>, TWeakObjectPtr<UMaterialInstanceDynamic>> GiMids;   TMap<TObjectKey<class UMaterialInterface>, class UTexture*> GiKnown; TSet<TObjectKey<class UMeshComponent>> GiSeen; bool bGiAll = false;
	TArray<FVector> FillCol;
	UPROPERTY() UMaterialInstanceDynamic* Clouds = nullptr;
	UPROPERTY() class UMaterialParameterCollection* Shared = nullptr;
	void Box(const TArray<FString>& A);
	void Fog(const FSet& S, const FSun& U, const FVector& Cam);
	  TMap<int32, float> PartW; void PartsNow(float Dt); int32 Row = 0;
	  UPROPERTY() TObjectPtr<UStaticMeshComponent> Air; UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> AirM; bool bAirTried = false;
	  TArray<TPair<FString, FVector>> SkySlots; int32 FogGi = -1; FVector SkySlot = FVector(-1); FLinearColor FogSky = FLinearColor(-1, -1, -1, -1);
	void Lamp(const TArray<FString>& A); void Ripple(const TArray<FString>& A);

	struct FRipple { TWeakObjectPtr<class USpotLightComponent> L; FVector O = FVector::ZeroVector; float Rad = 0, I = 0; bool bOn = true; }; TArray<FRipple> Ripples; void RipplesSeen(const APlayerController* PC, const FVector& Cam);
	  struct FShade { TWeakObjectPtr<UStaticMeshComponent> C; int32 Room = -1; FString Part; bool bOn = true; }; TArray<FShade> Shade; void Shades(const FString& Map); void ShadesNow(); float ShadeClock = 0;
	  struct FLan { TWeakObjectPtr<class UPointLightComponent> C; float I = 0, Lo = 5, Hi = 12, Fog = 0; bool bBelt = false; }; TArray<FLan> Lan; TWeakObjectPtr<class ADsPlayer> LanOf; float LanOn = 0, LanClock = 0, GlowWas = 0; int32 LanAt = INDEX_NONE; bool bOwnGroup = false, bAdding = false; void Lantern(float Dt);

	struct FMark { TWeakObjectPtr<ULocalLightComponent> L; FVector P = FVector::ZeroVector, D = FVector::ZeroVector; float R = 0, I = 0, Cos = -1; uint8 Shines = 0, Group = 0; }; TArray<FMark> Marks; TMap<FString, TPair<uint8, uint8>> MarkOf;
	  struct FKind { bool bOnly = false; float Fog = 1, Par = 1; }; TMap<FString, FKind> KindOf; int32 OnlyStored = 0;   TMap<FString, uint8> FallOf;   TMap<FString, FVector> KeptAway;   TArray<FVector4> Kept; const FPart* PartNow = nullptr; int32 PartNo = 0, InParts = 0;
	  uint8 GroupsAt(uint8 Kind, const FVector& P) const; void Groups(bool bAll); bool bGroupsAll = false; TSet<TObjectKey<class UMeshComponent>> GroupSeen;
	  UPROPERTY() TObjectPtr<UStaticMeshComponent> Speck;
	void Skies();
	float T(const TCHAR* K) const { const float* V = Try.Find(K); return V ? *V : 1.f; }
};
DS_EACH(ADsLook);
