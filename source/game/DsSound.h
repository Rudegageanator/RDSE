#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Sound/SoundWaveProcedural.h"
#include "Subsystems/WorldSubsystem.h"
#include "DsSound.generated.h"
class ADsFighter; class ADsFog; class ADsObj; class UAudioComponent; class USkeletalMeshComponent; class USceneComponent; class USoundAttenuation; class UAnimSequence;
struct FDsFeed; struct FDsPcm; struct FDsVoice;

struct FDsHear { FName Floor, Size; float Foot = 0, Armour = 1, Item = 1000; FString Voice; };

enum class EDsHeard : uint8 { Fx, Place, Music, Ui };

struct FDsAsk { int32 Cue = -1; FVector At = FVector::ZeroVector; TWeakObjectPtr<USceneComponent> On; FName Bone; float Vol = 1, Far = 0, In = 0,   Loops = 1; int32 High = 0; FDsHear Hear; EDsHeard Kind = EDsHeard::Fx; bool bRepeat = false, bForce = false,   bAnyhow = false; TWeakObjectPtr<ADsFighter> Who; int32 Key = -1;   bool bWalk = false; };

UCLASS(Transient)
class NEXUSUE_API UDsWave : public USoundWaveProcedural
{
	GENERATED_BODY()
public:
	virtual int32 OnGeneratePCMAudio(TArray<uint8>& Out, int32 Num) override;

	PRAGMA_DISABLE_DEPRECATION_WARNINGS
	virtual TUniquePtr<Audio::IProxyData> CreateNewProxyData(const Audio::FProxyDataInitParams& P) override { return nullptr; }
	PRAGMA_ENABLE_DEPRECATION_WARNINGS
	TSharedPtr<FDsFeed, ESPMode::ThreadSafe> Feed;
};

UCLASS()
class NEXUSUE_API UDsEar : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	static UDsEar* Of(const UObject* O);   void Anew();   int32 Visits = 0;
	virtual void Tick(float Dt) override;
	virtual void Deinitialize() override;
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual TStatId GetStatId() const override;

	int32 Ask(const FDsAsk& A);
	void Stop(int32 Id, float Fade);
	bool Alive(int32 Id) const;
	  FVector Head() const;
	FString Song; int32 SongId = 0;

	void Mute(const FString& Mix, bool bOn); void Mute(const FString& Mix, UAudioComponent* While);
	  TSet<int32> Turning;
protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type T) const override { return T == EWorldType::Game || T == EWorldType::PIE; }
private:
	bool Add(int32 Cue, const FDsAsk& A, float Vol, int32 Id, int32 Depth);
	void Begin(FDsVoice& V);   bool Run(FDsVoice& V, float Dt); bool Sound(FDsVoice& V); void Hush(FDsVoice& V, float Fade);
	TSharedPtr<FDsPcm, ESPMode::ThreadSafe> Get(int32 File); void Forget();
	USoundAttenuation* Fall(float Near, float Far); void Mixer(float Dt);
	struct FMix { float W = 0; bool bOn = false; TArray<TWeakObjectPtr<UAudioComponent>> While; }; TMap<FString, FMix> Mixes;
	TArray<TSharedPtr<FDsVoice>> Voices; TMap<int32, TSharedPtr<FDsPcm, ESPMode::ThreadSafe>> Waves; TMap<int32, int32> LastTake; int32 NextId = 0; float Clean = 0;
	UPROPERTY() TMap<int64, TObjectPtr<USoundAttenuation>> Falls;
};

namespace DsSound
{

	NEXUSUE_API int32 Cue(const UObject* O, const FString& Name, const FVector& At = FVector::ZeroVector, USceneComponent* On = nullptr, float Vol = 1, FName Bone = NAME_None, const FDsHear* Hear = nullptr, bool bAnyhow = false);
	NEXUSUE_API void Stop(const UObject* O, int32 Id, float Fade = 0.2f);

	NEXUSUE_API void Step(ADsFighter* F, double T0, double T1, int32 Key,   int32 Held = -1);

	NEXUSUE_API void Clip(USkeletalMeshComponent* Body, const FString& Chr, int32 Key, double T0, double T1);

	NEXUSUE_API USoundAttenuation* Falling(int32 Slot, float Near, float Far);

	NEXUSUE_API void Music(const UObject* O, const FString& Name);

	NEXUSUE_API void StopMusic(const UObject* O, float Fade = 2, bool bOutro = false);

	NEXUSUE_API void Event(const UObject* O, const FString& Name);

	NEXUSUE_API int32 Ui(const UObject* O, const FString& Name, float Vol = 1, float Loops = 1);

	NEXUSUE_API bool Ready();
	NEXUSUE_API bool Has(const FString& Name); NEXUSUE_API bool Alive(const UObject* O, int32 Id);

	inline constexpr float MenuAir = 2.5f;

	FDsHear Of(const ADsFighter* F);
}

UCLASS()
class NEXUSUE_API ADsAmbience : public AActor
{
	GENERATED_BODY()
public:
	ADsAmbience();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type R) override;
private:
	struct FOn { int32 Id = 0, High = 0; };
	struct FSeen { bool bDead = false; float Parry = 0, Hurt = -1; const UAnimSequence* Up = nullptr; double UpT = 0; };
	struct FObjSeen { int32 Cur = -1; float T = 0; TArray<int32> Loops; };
	struct FFogSeen { float T = -1; bool bGone = false; };
	struct FMenuSeen { bool bKnown = false, bOpen = false, bInfo = false; int32 Tab = 0, Page = 0, Pick = -1, Spot = 0; uint32 Worn = 0; };
	  struct FWalk { bool bIn = false; float Shut = 0; TArray<int32> Ids; TArray<TPair<int32, float>> Due; }; TMap<int32, FWalk> Walks; int32 Visit = 0; void Walk(UDsEar* E, float Dt);
	void Places(UDsEar* E); void Menu(); void People(UDsEar* E); void Things(); void Struck(ADsFighter* V, ADsFighter* By, float N, bool bFire);
	FString Map; float Near = 0, Look = 0, Age = 0; bool bNamed = false, bBoss = false; FDelegateHandle OnHurt;
	TMap<int32, FOn> Rooms, Spots; TMap<TWeakObjectPtr<ADsFighter>, FSeen> Fighters; TMap<TWeakObjectPtr<ADsObj>, FObjSeen> Objs; TMap<TWeakObjectPtr<ADsFog>, FFogSeen> Fogs;
	  int32 MenuId = 0; int32 WasMove = -1;
	FMenuSeen Was; float FindFor = 0, BigFor = 0, DeadFor = 0;
};
