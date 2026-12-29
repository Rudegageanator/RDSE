#pragma once
#include "CoreMinimal.h"
#include "DsEnemy.h"
#include "Dom/JsonObject.h"
#include "DsPeople.generated.h"
class ADsPlayer; class UDsMenu; class UAudioComponent; class UCanvas; class APlayerController;

UCLASS()
class NEXUSUE_API ADsPerson : public ADsEnemy
{
	GENERATED_BODY()
public:
	ADsPerson(const FObjectInitializer& I) : Super(I) {}
	void Become(int32 InEnt, const FVector& Home, float Yaw); virtual void Tick(float Dt) override;
	virtual FDsBlow BlowFor(int32 Judge) override;
	virtual void Points(int32 Judge, TArray<FSeg>& Out) const override {}
	virtual void Fire(int32 Judge) override {}
	virtual FVector GuardCut() const override; virtual float GuardStam() const override; virtual FVector Defence() const override;
	virtual void Take(const FDsBlow& B, ADsFighter* From, const FVector& Where) override; virtual int32 GuardWep() const override;
protected:
	virtual int32 ClipFor(int32 MoveId) const override; virtual int32 Strike(int32 Order) override;
private:
	virtual float Loud() const override; const struct FDsPerson* Me = nullptr; void Wear(); int32 Family() const;
	UPROPERTY() TArray<TObjectPtr<USkeletalMeshComponent>> Worn; bool bSeated = false, bLedge = false; int32 Sits = -1;   float FootUp[2] = { 0, 0 }; float FootAsk = 1;
};

UCLASS()
class NEXUSUE_API ADsTalk : public AActor
{
	GENERATED_BODY()
public:
	ADsTalk(); virtual void Tick(float Dt) override; virtual void EndPlay(const EEndPlayReason::Type R) override;
	bool Begin(int32 InId, ADsEnemy* InWho);
	  static bool Offer(const UWorld* W, ADsPlayer* P, bool bYes);
	  static void Draw(UDsMenu* Art, UCanvas* C, APlayerController* PC, float Dt);
	static bool Busy(const UWorld* W);   static int32 Close(const UWorld* W, const ADsPlayer* P);
	  static bool JustLetGo(const UWorld* W);   static bool Engaged(const UWorld* W, const AActor* P);
	TWeakObjectPtr<ADsEnemy> Who; int32 Id = 0;
private:
	struct FNext { int32 To = 0; TSharedPtr<FJsonValue> C; TArray<TSharedPtr<FJsonValue>> Do; };
	struct FState { TArray<TSharedPtr<FJsonValue>> Do, Leave; TArray<FNext> Next; };
	double Ask(const TSharedPtr<FJsonValue>& V) const; void Run(const TArray<TSharedPtr<FJsonValue>>& L); void Enter(int32 S); bool Say(int32 LineId); void Hush(bool bRest); void Show(UDsMenu* Art, UCanvas* C, APlayerController* PC, float Dt); void Hold(bool b);
	TMap<int32, FState> States; int32 Now = 0, Line = -1, Choice = 0, Sel = 0, First = 0, Last = 0; FString Words; float LineT = 0, LineL = 0; double RestAt = 0;   uint64 ListAt = 0; bool bPrompt = false, bPressed = false, bDone = false, bWasHit = false, bByPlayer = false, bMenu = false, bShop = false, bBought = false, bHeld = false;
	TArray<TPair<int32, FString>> Choices; FString Question; bool bAsk = false; int32 Answer = 0, PageNr = 0, PageWas = 0; TWeakObjectPtr<AActor> Page; void OpenPage(int32 Nr, int32 From = 0, int32 To = 0, int32 Mode = 0); UPROPERTY() TObjectPtr<UAudioComponent> Voice; FDelegateHandle OnHurt;
};
