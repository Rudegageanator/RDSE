#pragma once
#include "CoreMinimal.h"
#include "InputCoreTypes.h"
class APlayerController; class UDsMenu;

namespace DsBind
{
	enum class EAct : uint8 { Forward, Back, Left, Right, Walk, Roll, Light, Heavy, Guard, LeftUse, Two, Lock, Item, NextItem, NextSpell, NextRight, NextLeft, ZoomIn, ZoomOut, Interact, Menu, Message, MYes, MNo, MUp, MDown, MLeft, MRight, MPrev, MInfo, MTurn, MSort, MMore, Count };
	struct FKeys { FKey Mod, Key; bool Any() const { return Key.IsValid(); } bool operator==(const FKeys& B) const { return Mod == B.Mod && Key == B.Key; } };

	void Load();
	bool Hit(const APlayerController* PC, EAct A);
	bool Down(const APlayerController* PC, EAct A);
	bool Spare(const APlayerController* PC, const FKey& K);
	bool Menu(const APlayerController* PC, const FKey& K);
	bool MenuDown(const APlayerController* PC, const FKey& K);
	float MenuTime(const APlayerController* PC, const FKey& K);

	FString Shown(const FString& Name, bool bGame);
	FString Pic(EAct A);
	FString PicOf(const FKeys& K);
	FString Words(EAct A);

	const TCHAR* Name(EAct A);
	const TCHAR* Says(EAct A);
	FKeys Get(EAct A, int32 Slot);
	FString Set(EAct A, int32 Slot, const FKeys& K, bool& bDone);
	FString Clear(EAct A, int32 Slot, bool& bDone);
	void Reset();
	bool Changed();

	bool Busy();
}

namespace DsKeys
{
	bool IsOpen();
	void Open();
	void Close();
	bool Listens();
	void Draw(UDsMenu* M);
	void Short(UDsMenu* M, float Y0, bool bLit);
	void Xbox(UDsMenu* M, float X, float Y, float W, float H);
}
