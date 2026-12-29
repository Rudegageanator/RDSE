#pragma once
#include "CoreMinimal.h"

namespace DsPad
{

	enum class EDev : uint8 { Keys, PlayStation, Xbox };

	enum class EBtn : uint8 { None, Cross, Circle, Square, Triangle, L1, R1, L2, R2, L3, R3, Options, Create, Touchpad, Up, Down, Left, Right, UpDown, LeftRight, LStick, RStick, Count };

	enum class EUse : uint8 { Menu, Game };

	void Start();
	void Stop();

	EDev Dev();
	EDev Used();
	FString Kind();

	EBtn FromKey(const FString& Key, EUse Use);

	FString ToKey(EBtn B, EUse Use);

	EBtn Parse(const FString& S);

	FString Name(EBtn B, EDev D);

	FString Say(const FString& T, EUse Use = EUse::Menu);

	const TCHAR* PsArt(EBtn B);

	bool HasKeyArt(const FString& Key);

	bool SonyConnected();

	void Peek(bool& bHeld, bool& bSony, bool& bXbox);
	void PeekEnd();
}
