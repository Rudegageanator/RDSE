#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DsData.h"
#include "DsFighter.h"
#include "DsEach.h"
#include "DsWorld.generated.h"
class ADsEnemy; class ADsSmith; class UStaticMeshComponent; class UPointLightComponent;

UCLASS()
class NEXUSUE_API ADsShot : public AActor
{
	GENERATED_BODY()
public:
	ADsShot(); virtual void Tick(float Dt) override;
	static void Loose(ADsFighter* Owner, int32 BulletId, const FVector& From, const FVector& To, const FVector& AtkVec, const TArray<int32>* Se = nullptr, const FVector& Rate = FVector(1));
	TWeakObjectPtr<ADsFighter> Source; int32 Team = -1; float Life = 5, Rad = 10; FVector Vel = FVector::ZeroVector; FDsBlow Blow; FVector Power = FVector(1); int32 BulletId = -1;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Mesh; FVector From = FVector::ZeroVector; int32 Fx = 0; bool bStuck = false; TSet<TWeakObjectPtr<ADsFighter>> Met; int32 Hum = 0; static int32 Mark(const FString& Chr, int32 Clip, int32 Judge); FString Airs; float AirIn = 0; bool bAired = false; void Air(float Dt); virtual void EndPlay(const EEndPlayReason::Type Why) override; void Land(const FVector& At, const FVector& Normal, const FHitResult* Wall);
};

enum class EDsBit : uint8 { Glow, Core, Detail, Fire, Ember };
class UDsQuad;

UCLASS()
class NEXUSUE_API ADsPickup : public AActor
{
	GENERATED_BODY()
public:
	ADsPickup(); virtual void Tick(float Dt) override; void Look(); void Take(class ADsPlayer* P); void Give(class ADsPlayer* P);
	struct FBit { EDsBit Kind; UDsQuad* Q = nullptr; FLinearColor C; FVector P, V = FVector::ZeroVector; float W, H, T = 0, Max = 0, A = 1; int32 Cols = 1, Rows = 1; }; TArray<FBit> Bits;
	struct FSoul { UDsQuad* Orb = nullptr; UDsQuad* Out = nullptr; TArray<UDsQuad*> Tail; FVector X, Y; float R = 45, W = 0.2f, T = 0; }; TArray<FSoul> Souls; UPROPERTY() TArray<TObjectPtr<UDsQuad>> Keep;
	FBit& Bit(EDsBit K, const TCHAR* Tex, int32 Cols, int32 Rows, const FLinearColor& C, float W, float H, const FVector& At, float Max);
	float Taking = 0; int32 Core = 0; TWeakObjectPtr<class ADsPlayer> Taker;
	  bool bOff = false;   int32 Event = 0;
	int32 Cat = DsNone, ItemId = 0, Num = 1, Rar = 0; FString Tag; float Bob = 0;   FVector Use = FVector::ZeroVector; TArray<FDsLot> More;
	UPROPERTY() TObjectPtr<UPointLightComponent> Glow;
};
DS_EACH(ADsPickup);

UCLASS()
class NEXUSUE_API ADsWorld : public AActor
{
	GENERATED_BODY()
public:
	ADsWorld(); virtual void BeginPlay() override; virtual void Tick(float Dt) override;
	static void Drop(UWorld* W, int32 Cat, int32 Id, int32 Num, const FVector& Pos, int32 Rar = 0); static int32 Rarity(int32 Lot);
private:
public:
	static void Light(UWorld* W, const TArray<float>& L);
	  void Anew();
	  bool SetOut(double Slice);

	static void Preload(UWorld* W);
private:
	void SetupLevel(); void Plants(const FString& Map); UPROPERTY() TArray<TObjectPtr<class UInstancedStaticMeshComponent>> Beds; TWeakObjectPtr<class ADsArchstone> FirstStone; float StoneIn = 2;
	bool SpawnEnemies(); bool SpawnBodies(); bool SpawnTreasure(); void SpawnBloodstain(); void SpawnNPCs();
	  int32 OutStep = 0, OutAt = 0; double OutEnd = 0, OutT = 0; FString OutTold; TWeakObjectPtr<class ADsEvents> OutEv; bool OutFull() const { return OutEnd > 0 && FPlatformTime::Seconds() > OutEnd; }
	UPROPERTY() TArray<TObjectPtr<ADsEnemy>> Enemies;
	void Interact(class ADsPlayer* P, const APlayerController* PC); TWeakObjectPtr<class ADsFog> BossDoor; bool bWayOn = false;
	bool bSpawned = false, bStones = false; float Dusted = 0;
};
DS_EACH(ADsWorld);
