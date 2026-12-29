#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DsParts.generated.h"

UCLASS()
class NEXUSUE_API UDsParts : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual bool DoesSupportWorldType(const EWorldType::Type T) const override { return T == EWorldType::Game || T == EWorldType::PIE; }
	virtual void Tick(float Dt) override;
	virtual TStatId GetStatId() const override;

	FString Here() const { return bParts && Names.IsValidIndex(Cur) ? Names[Cur] : FString(); }

	bool Shown(const FString& Part) const { const int32 k = Names.Find(Part); if (Cur < 0 || k == INDEX_NONE || k == Cur) return true; for (const FDoor& D : Doors) if (D.bOpen && (D.A == k || D.B == k)) return true; return false; }
	bool Knows() const { return Zone >= 0 && Pieces.Num() > 0 && !Every; }
	FString PartAt(const FVector& P) const { if (!bParts || !bGot || !Ends.Num()) return FString(); const int32 T = TriAt(P, false, true), k = T < 0 ? -1 : Of(T); return Names.IsValidIndex(k) ? Names[k] : FString(); }
	void Beside(const FVector& P, float R, TArray<int32>& Out) const { Out.Reset(); for (int32 i = 0; i < Pieces.Num(); ++i) { const FPiece& X = Pieces[i]; if (!X.bRough && X.R < 3000 && X.Rooms.Num() && FVector::DistSquared(X.At, P) < FMath::Square(double(R))) Out.Add(i); } }
	bool AnyDrawn(const TArray<int32>& L) const { for (const int32 i : L) if (Pieces.IsValidIndex(i) && Pieces[i].bWant) return true; return false; }

	FString ZoneName() const { return ZoneNames.IsValidIndex(Zone) ? ZoneNames[Zone] : FString(); } int32 ZoneTurn() const { return Turn; }
	  int32 RoomOfLamp(const FString& Lamp, const FVector& P); int32 RoomOfFog(const FString& Box, const FVector& P);   void RoomsOfFx(const FString& Kit, const FVector& P, TArray<int16, TInlineAllocator<2>>& Out);   static int32 Next(const TArray<int16, TInlineAllocator<2>>& R, const FString& Name, const FVector& P, TMap<FString, int32>& Asked); TMap<FString, int32> Asked;
	  int32 RoomNo(const FString& Name) { return Rooms() ? RoomNames.IndexOfByKey(Name) : -1; }   bool RoomOn(int32 Room) const { return Zone < 0 || Every || !On.IsValidIndex(Room) || On[Room]; }
	  void Force(const FString& Name);

	void Test(int32 Mode) { Every = Mode; bAgain = true; NextLook = 0; ++Turn; }
private:
	struct FPiece { TWeakObjectPtr<class UPrimitiveComponent> C; TWeakObjectPtr<class UDecalComponent> D; FVector At = FVector::ZeroVector; float R = 0; uint32 In = 0; bool bFar = false, bOff = false, bWant = true, bRough = false; TArray<int16, TInlineAllocator<2>> Rooms; };
	struct FZoneMap { FString Name, Group, When; float Prio = 0; FVector O, X, Y, Z, H; int32 Zone = -1, Pic = -1; }; struct FZonePic { int32 W = 0, H = 0; TArray<uint8> Px; }; struct FRow { FVector P; int16 Room = -1; };
	  bool Rooms(); int32 bRooms = -1; TArray<FString> RoomNames, RoomParts, ZoneNames; TArray<TArray<uint32>> Full, Rough; TArray<TPair<int32, int32>> Stands; TArray<FZoneMap> ZoneMaps; TArray<FZonePic> ZonePics;
	TMap<FName, TArray<FRow>> Placed, LampRows, DecalRows, FogRows, FxRows; TArray<bool> On; int32 Zone = -1, Forced = -1, Turn = 0; bool bRough = false, bParts = true; FString Group;
	int32 ZoneAt(const FVector& Eye) const; void Enter(int32 Z); static void Find(const TMap<FName, TArray<FRow>>& M, const FName& K, const FVector& P, double Near2, TArray<int16, TInlineAllocator<2>>& Out);
	struct FDoor { int32 A = 0, B = 0; FVector P = FVector::ZeroVector; bool bOpen = false;   TArray<float> Walk; };
	void Collect();

	int32 TriAt(const FVector& P, bool bEye, bool bAny) const;
	void Ways(FDoor& D) const;
	void Choose(const FVector& P, const FVector& Fw);
	void Put(int32 I, bool bOff);
	int32 Of(int32 Tri) const { for (int32 k = 0; k < Ends.Num(); ++k) if (Tri < Ends[k]) return k; return Ends.Num() - 1; }
	TArray<FString> Names; TArray<int32> Ends; TArray<FDoor> Doors; TArray<FPiece> Pieces; TArray<int32> Todo, Slow;   int32 SlowN = 0; double SlowFrom = 0;
	TMap<int32, TArray<TWeakObjectPtr<class UPrimitiveComponent>>> Kids; TMap<FIntPoint, TArray<int32>> Net;
	int32 Cur = -1, Maybe = -1, Times = 0, Stand = -1; int32 Every = 0; bool bAgain = false; double NextLook = 0, HideFrom = 0; FVector Last = FVector::ZeroVector, LastEye = FVector::ZeroVector; bool bGot = false, bNone = false;
};
