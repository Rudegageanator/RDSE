#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "DsEach.h"
#include "DsTravel.generated.h"
class UTexture2D; class ADsPlayer;

UENUM()
enum class EDsStone : uint8 { SmallKing, Shadowmen, TowerQueen, Chieftain, BurrowKing, Broken, Sealed };

UCLASS()
class NEXUSUE_API ADsArchstone : public AActor
{
	GENERATED_BODY()
public:
	ADsArchstone();
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Travel) FName Level;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Travel) FName Arrive;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Travel) bool bMenu = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Travel) float Reach = 260.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Travel) EDsStone Stone = EDsStone::SmallKing;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Travel) TObjectPtr<UTexture2D> Screen;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Travel) TObjectPtr<UTexture2D> Loading;
	  void Build(bool bShow); void Show(bool b); bool bShown = true;
	  bool bPoint = false;
	UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> Parts;

	double Gap(const FVector& P, const FVector& Look = FVector::ZeroVector) const;
};
DS_EACH(ADsArchstone);

UCLASS()
class NEXUSUE_API ADsMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	ADsMode();
	virtual void InitGame(const FString& MapName, const FString& Options, FString& Error) override; virtual void BeginPlay() override; virtual void StartPlay() override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	static FName ArriveAt;   static int32 Back; static FVector BackAt; static float BackYaw;   static void GoBack(ADsPlayer* P, bool bLift);
	  static bool Spot(const UWorld* W, FName Name, FVector& At, float& Yaw);
	  static void Land(ADsPlayer* P, FName Name);
	  static void Names(const UWorld* W, FString& World, FString& Part);
	  static FName PlaceLevel(int32 Place);
	  static FName PlaceArrive(int32 Place) { return Place >= 0 ? FName(*FString::Printf(TEXT("place_%d"), Place)) : NAME_None; }
};
