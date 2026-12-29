#include "DsPad.h"
#include "DsBind.h"
#include "Engine/EngineTypes.h"
#include "SceneTypes.h"
#include "DsMenu.h"
#include "IInputDeviceModule.h"
#include "IInputDevice.h"
#include "GenericPlatform/GenericApplicationMessageHandler.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "Features/IModularFeatures.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/IInputProcessor.h"
#include "InputCoreTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Async/Async.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformProcess.h"
#include "CoreGlobals.h"
#include "GenericPlatform/ICursor.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#include "Windows/AllowWindowsPlatformTypes.h"
THIRD_PARTY_INCLUDES_START
#include <SetupAPI.h>
THIRD_PARTY_INCLUDES_END
#endif

namespace DsPadImpl
{
	using namespace DsPad;
	static const FName SonyName(TEXT("DsPadSony"));
	static EDev GLast = EDev::Keys, GLastPad = EDev::Xbox;
	static bool GSony = false; static int32 GKind = 0;

	static void SeenPad()
	{
		const FInputDeviceScope* S = FInputDeviceScope::GetCurrent(); EDev K = EDev::Xbox;
		if (S && (S->InputDeviceName == SonyName || S->HardwareDeviceIdentifier.Contains(TEXT("DualSense")) || S->HardwareDeviceIdentifier.Contains(TEXT("DualShock")) || S->HardwareDeviceIdentifier.Contains(TEXT("PS4")) || S->HardwareDeviceIdentifier.Contains(TEXT("PS5")))) K = EDev::PlayStation;
		GLast = GLastPad = K;
	}
	class FWatch : public IInputProcessor
	{
	public:
		virtual void Tick(const float, FSlateApplication&, TSharedRef<ICursor>) override {}
		virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& E) override { if (E.GetKey().IsGamepadKey()) SeenPad(); else GLast = EDev::Keys; return false; }
		virtual bool HandleAnalogInputEvent(FSlateApplication&, const FAnalogInputEvent& E) override { if (E.GetKey().IsGamepadKey() && FMath::Abs(E.GetAnalogValue()) > 0.35f) SeenPad(); return false; }

		virtual bool HandleMouseMoveEvent(FSlateApplication&, const FPointerEvent& E) override { if (E.GetCursorDelta().SizeSquared() > 16) GLast = EDev::Keys; return false; }
		virtual bool HandleMouseButtonDownEvent(FSlateApplication&, const FPointerEvent&) override { GLast = EDev::Keys; return false; }
		virtual bool HandleMouseWheelOrGestureEvent(FSlateApplication&, const FPointerEvent&, const FPointerEvent*) override { GLast = EDev::Keys; return false; }
		virtual const TCHAR* GetDebugName() const override { return TEXT("DsPadWatch"); }
	};
	static int32 Shown() { static const int32 V = [] { int32 N = 0; FParse::Value(FCommandLine::Get(), TEXT("PadShown="), N); return N; }(); return V; }
	static TSharedPtr<FWatch> GWatch;
	static void Hook()
	{
		if (GWatch.IsValid() || !FSlateApplication::IsInitialized()) return;
		GWatch = MakeShared<FWatch>(); FSlateApplication::Get().RegisterInputPreProcessor(GWatch);
	}

#if PLATFORM_WINDOWS

	struct FHidAttr { ULONG Size; USHORT VendorID; USHORT ProductID; USHORT VersionNumber; };
	struct FHidCaps { USHORT Usage, UsagePage, InLen, OutLen, FeatLen, Reserved[17], Rest[10]; };
	typedef BOOLEAN(__stdcall* FGetAttr)(HANDLE, FHidAttr*);
	typedef void(__stdcall* FGetGuid)(GUID*);
	typedef BOOLEAN(__stdcall* FGetPre)(HANDLE, void**);
	typedef BOOLEAN(__stdcall* FFreePre)(void*);
	typedef LONG(__stdcall* FGetCaps)(void*, FHidCaps*);
	typedef HDEVINFO(WINAPI* FClassDevs)(const GUID*, PCWSTR, HWND, DWORD);
	typedef BOOL(WINAPI* FEnumIf)(HDEVINFO, PSP_DEVINFO_DATA, const GUID*, DWORD, PSP_DEVICE_INTERFACE_DATA);
	typedef BOOL(WINAPI* FIfDetail)(HDEVINFO, PSP_DEVICE_INTERFACE_DATA, PSP_DEVICE_INTERFACE_DETAIL_DATA_W, DWORD, PDWORD, PSP_DEVINFO_DATA);
	typedef BOOL(WINAPI* FDestroy)(HDEVINFO);
	struct FApi
	{
		FGetAttr GetAttr = nullptr; FGetGuid GetGuid = nullptr; FGetPre GetPre = nullptr; FFreePre FreePre = nullptr; FGetCaps GetCaps = nullptr;
		FClassDevs ClassDevs = nullptr; FEnumIf EnumIf = nullptr; FIfDetail IfDetail = nullptr; FDestroy Destroy = nullptr; bool bOk = false;
		FApi()
		{
			HMODULE H = LoadLibraryW(L"hid.dll"), S = LoadLibraryW(L"setupapi.dll"); if (!H || !S) return;
			GetAttr = (FGetAttr)(void*)GetProcAddress(H, "HidD_GetAttributes"); GetGuid = (FGetGuid)(void*)GetProcAddress(H, "HidD_GetHidGuid"); GetPre = (FGetPre)(void*)GetProcAddress(H, "HidD_GetPreparsedData");
			FreePre = (FFreePre)(void*)GetProcAddress(H, "HidD_FreePreparsedData"); GetCaps = (FGetCaps)(void*)GetProcAddress(H, "HidP_GetCaps");
			ClassDevs = (FClassDevs)(void*)GetProcAddress(S, "SetupDiGetClassDevsW"); EnumIf = (FEnumIf)(void*)GetProcAddress(S, "SetupDiEnumDeviceInterfaces"); IfDetail = (FIfDetail)(void*)GetProcAddress(S, "SetupDiGetDeviceInterfaceDetailW"); Destroy = (FDestroy)(void*)GetProcAddress(S, "SetupDiDestroyDeviceInfoList");
			bOk = GetAttr && GetGuid && GetPre && FreePre && GetCaps && ClassDevs && EnumIf && IfDetail && Destroy;
		}
	};
	static const FApi& Api() { static FApi A; return A; }

	enum class EKind : uint8 { None, DS4, DualSense };
	static EKind KindOf(USHORT Vid, USHORT Pid)
	{
		if (Vid != 0x054C) return EKind::None;
		if (Pid == 0x05C4 || Pid == 0x09CC || Pid == 0x0BA0) return EKind::DS4;
		if (Pid == 0x0CE6 || Pid == 0x0DF2) return EKind::DualSense;
		return EKind::None;
	}
	struct FFound { FString Path; EKind Kind; };

	static TArray<FFound> Scan()
	{
		TArray<FFound> Out; const FApi& A = Api(); if (!A.bOk) return Out;
		GUID G; A.GetGuid(&G); HDEVINFO Set = A.ClassDevs(&G, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE); if (Set == INVALID_HANDLE_VALUE) return Out;
		SP_DEVICE_INTERFACE_DATA If; If.cbSize = sizeof(If);
		for (DWORD I = 0; A.EnumIf(Set, nullptr, &G, I, &If); ++I)
		{
			DWORD Need = 0; A.IfDetail(Set, &If, nullptr, 0, &Need, nullptr); if (!Need) continue;
			TArray<uint8> Buf; Buf.SetNumZeroed(Need + 8); PSP_DEVICE_INTERFACE_DETAIL_DATA_W D = (PSP_DEVICE_INTERFACE_DETAIL_DATA_W)Buf.GetData(); D->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
			if (!A.IfDetail(Set, &If, D, Need, nullptr, nullptr)) continue;
			const FString Path(D->DevicePath); if (!Path.Contains(TEXT("054c"))) continue;
			HANDLE H = CreateFileW(D->DevicePath, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr); if (H == INVALID_HANDLE_VALUE) continue;
			FHidAttr At; FMemory::Memzero(At); At.Size = sizeof(At); const EKind K = A.GetAttr(H, &At) ? KindOf(At.VendorID, At.ProductID) : EKind::None; CloseHandle(H);
			if (K != EKind::None) Out.Add({ Path, K });
		}
		A.Destroy(Set); return Out;
	}

	enum EBit : int32 { bCross, bCircle, bSquare, bTriangle, bL1, bR1, bL2, bR2, bL3, bR3, bOptions, bSpecial, bUp, bDown, bLeft, bRight, bLsU, bLsD, bLsL, bLsR, bRsU, bRsD, bRsL, bRsR, bCount };
	static const FName& KeyOf(int32 B)
	{
		static const FName K[bCount] = { FGamepadKeyNames::FaceButtonBottom, FGamepadKeyNames::FaceButtonRight, FGamepadKeyNames::FaceButtonLeft, FGamepadKeyNames::FaceButtonTop, FGamepadKeyNames::LeftShoulder, FGamepadKeyNames::RightShoulder,
			FGamepadKeyNames::LeftTriggerThreshold, FGamepadKeyNames::RightTriggerThreshold, FGamepadKeyNames::LeftThumb, FGamepadKeyNames::RightThumb, FGamepadKeyNames::SpecialRight, FGamepadKeyNames::SpecialLeft,
			FGamepadKeyNames::DPadUp, FGamepadKeyNames::DPadDown, FGamepadKeyNames::DPadLeft, FGamepadKeyNames::DPadRight, FGamepadKeyNames::LeftStickUp, FGamepadKeyNames::LeftStickDown, FGamepadKeyNames::LeftStickLeft, FGamepadKeyNames::LeftStickRight,
			FGamepadKeyNames::RightStickUp, FGamepadKeyNames::RightStickDown, FGamepadKeyNames::RightStickLeft, FGamepadKeyNames::RightStickRight };
		return K[B];
	}
	struct FState { float Lx = 0, Ly = 0, Rx = 0, Ry = 0, L2 = 0, R2 = 0; bool B[bCount] = {}; };

	struct FPad
	{
		FString Path; EKind Kind = EKind::None; bool bBt = false; HANDLE H = INVALID_HANDLE_VALUE; OVERLAPPED Ov; TArray<uint8> Buf; bool bPending = false; OVERLAPPED Ow; TArray<uint8> Out; bool bSends = false; int32 OutLen = 0; uint8 Big = 0, Small = 0, WasBig = 0, WasSmall = 0, Turn = 0; double Sent2 = 0;
		FState Now, Sent; FInputDeviceId Id = INPUTDEVICEID_NONE; FPlatformUserId User = PLATFORMUSERID_NONE; int32 Nr = 0;
	};

	class FDevice : public IInputDevice
	{
	public:
		explicit FDevice(const TSharedRef<FGenericApplicationMessageHandler>& In) : Handler(In) { UE_LOG(LogTemp, Display, TEXT("DsPad: PlayStation pad reader is on (DualShock 4 / DualSense over USB or Bluetooth)")); }
		virtual ~FDevice() override { for (TUniquePtr<FPad>& P : Pads) Shut(*P, false); Pads.Empty(); }
		virtual void Tick(float) override
		{
			const double Now = FPlatformTime::Seconds();
			if (Scanning.IsValid() && Scanning.IsReady()) { const TArray<FFound> F = Scanning.Get(); Scanning = TFuture<TArray<FFound>>(); for (const FFound& X : F) if (!Pads.ContainsByPredicate([&X](const TUniquePtr<FPad>& P) { return P->Path == X.Path; })) Open(X); }

			if (!Scanning.IsValid() && Now >= NextScan) { NextScan = Now + 2.0; Scanning = Async(EAsyncExecution::ThreadPool, []() { return Scan(); }); }
		}
		virtual void SendControllerEvents() override
		{
			for (int32 I = Pads.Num() - 1; I >= 0; --I)
			{
				FPad& P = *Pads[I]; FInputDeviceScope Scope(this, SonyName, P.Nr, P.Kind == EKind::DualSense ? TEXT("DualSense") : TEXT("DualShock4"));
				bool bLost = false; Drain(P, bLost);
				Analog(P);
				if (bLost) { Shut(P, true); Pads.RemoveAt(I); GSony = Pads.Num() > 0; }
			}
		}
		virtual void SetMessageHandler(const TSharedRef<FGenericApplicationMessageHandler>& In) override { Handler = In; }
		virtual bool Exec(UWorld*, const TCHAR*, FOutputDevice&) override { return false; }
		virtual void SetChannelValue(int32, FForceFeedbackChannelType Ch, float V) override
		{
			const uint8 B = uint8(FMath::RoundToInt32(FMath::Clamp(V, 0.f, 1.f) * 255)); for (TUniquePtr<FPad>& P : Pads) { if (Ch == FForceFeedbackChannelType::LEFT_LARGE) P->Big = B; else if (Ch == FForceFeedbackChannelType::RIGHT_SMALL) P->Small = B; Shake(*P); }
		}
		virtual void SetChannelValues(int32, const FForceFeedbackValues& V) override
		{
			for (TUniquePtr<FPad>& P : Pads) { P->Big = uint8(FMath::RoundToInt32(FMath::Clamp(FMath::Max(V.LeftLarge, V.RightLarge), 0.f, 1.f) * 255)); P->Small = uint8(FMath::RoundToInt32(FMath::Clamp(FMath::Max(V.LeftSmall, V.RightSmall), 0.f, 1.f) * 255)); Shake(*P); }
		}
		virtual bool SupportsForceFeedback(int32) override { return Pads.Num() > 0; }
		virtual bool IsGamepadAttached() const override { return Pads.Num() > 0; }
	private:
		TSharedRef<FGenericApplicationMessageHandler> Handler; TArray<TUniquePtr<FPad>> Pads;   TFuture<TArray<FFound>> Scanning; double NextScan = 0; int32 Opened = 0;

		static uint32 Sum(const uint8* D, int32 N) { uint32 C = 0xFFFFFFFFu; auto One = [&C](uint8 B) { C ^= B; for (int32 k = 0; k < 8; ++k) C = (C >> 1) ^ (0xEDB88320u & (0u - (C & 1))); }; One(0xA2); for (int32 i = 0; i < N; ++i) One(D[i]); return ~C; }
		static void Shake(FPad& P)
		{
			if (P.H == INVALID_HANDLE_VALUE || !P.Ow.hEvent) return; if (P.bSends) { DWORD Got = 0; if (!GetOverlappedResult(P.H, &P.Ow, &Got, FALSE) && GetLastError() == ERROR_IO_INCOMPLETE) return; P.bSends = false; }
			const double Now = FPlatformTime::Seconds(); if (P.Big == P.WasBig && P.Small == P.WasSmall && ((!P.Big && !P.Small) || Now - P.Sent2 < 1)) return; if (Now - P.Sent2 < 0.012 && (P.Big || P.Small)) return;
			TArray<uint8>& O = P.Out; int32 At; if (P.Kind == EKind::DualSense) { O.Init(0, P.bBt ? 78 : 48); O[0] = P.bBt ? 0x31 : 0x02; At = 1; if (P.bBt) { O[1] = uint8(P.Turn << 4); O[2] = 0x10; P.Turn = (P.Turn + 1) & 15; At = 3; } O[At] = 0x03; O[At + 2] = P.Small; O[At + 3] = P.Big; }
			else { O.Init(0, P.bBt ? 78 : 32); O[0] = P.bBt ? 0x11 : 0x05; At = 1; if (P.bBt) { O[1] = 0xC0; At = 3; } O[At] = 0x01; O[At + 3] = P.Small; O[At + 4] = P.Big; }
			if (P.bBt) { const uint32 C = Sum(O.GetData(), 74); FMemory::Memcpy(O.GetData() + 74, &C, 4); }
			if (O.Num() < P.OutLen) O.SetNumZeroed(P.OutLen);
			ResetEvent(P.Ow.hEvent); if (WriteFile(P.H, O.GetData(), (DWORD)O.Num(), nullptr, &P.Ow) || GetLastError() == ERROR_IO_PENDING) P.bSends = true; P.WasBig = P.Big; P.WasSmall = P.Small; P.Sent2 = Now;
		}
		void Open(const FFound& X)
		{
			const FApi& A = Api(); HANDLE H = CreateFileW(*X.Path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
			if (H == INVALID_HANDLE_VALUE) H = CreateFileW(*X.Path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
			if (H == INVALID_HANDLE_VALUE) return;
			void* Pre = nullptr; FHidCaps Caps; FMemory::Memzero(Caps); if (A.GetPre(H, &Pre)) { A.GetCaps(Pre, &Caps); A.FreePre(Pre); }

			if (Caps.UsagePage != 0x01 || (Caps.Usage != 0x05 && Caps.Usage != 0x04) || Caps.InLen < 10) { CloseHandle(H); return; }
			TUniquePtr<FPad> Q = MakeUnique<FPad>(); FPad& P = *Q; P.Path = X.Path; P.Kind = X.Kind; P.H = H; P.Buf.SetNumZeroed(Caps.InLen); FMemory::Memzero(P.Ov); P.Ov.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr); P.OutLen = Caps.OutLen; FMemory::Memzero(P.Ow); P.Ow.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
			P.bBt = X.Path.Contains(TEXT("00001124-0000-1000-8000-00805f9b34fb")) || X.Path.Contains(TEXT("bth"));
			IPlatformInputDeviceMapper& M = IPlatformInputDeviceMapper::Get(); P.Id = M.AllocateNewInputDeviceId(); P.User = M.GetPlatformUserForNewlyConnectedDevice(); M.Internal_MapInputDeviceToUser(P.Id, P.User, EInputDeviceConnectionState::Connected);
			P.Nr = Opened++; Pads.Add(MoveTemp(Q)); GSony = true;
			UE_LOG(LogTemp, Display, TEXT("DsPad: %s connected over %s (report %d bytes)"), X.Kind == EKind::DualSense ? TEXT("DualSense") : TEXT("DualShock 4"), Pads.Last()->bBt ? TEXT("Bluetooth") : TEXT("USB"), (int32)Caps.InLen);
		}
		void Shut(FPad& P, bool bSend)
		{
			if (bSend)
			{

				FState Zero; Edges(P, Zero); P.Now = Zero; Analog(P);
				IPlatformInputDeviceMapper& M = IPlatformInputDeviceMapper::Get(); M.Internal_MapInputDeviceToUser(P.Id, M.GetUserForUnpairedInputDevices(), EInputDeviceConnectionState::Disconnected);
				UE_LOG(LogTemp, Display, TEXT("DsPad: PlayStation pad disconnected"));
			}
			if (P.H != INVALID_HANDLE_VALUE && P.Ow.hEvent) { if (P.WasBig || P.WasSmall) { P.Big = P.Small = 0; if (P.bSends) { DWORD Got = 0; GetOverlappedResultEx(P.H, &P.Ow, &Got, 50, FALSE); } Shake(P); } if (P.bSends) { DWORD Got = 0; if (!GetOverlappedResultEx(P.H, &P.Ow, &Got, 50, FALSE)) { CancelIoEx(P.H, &P.Ow); GetOverlappedResult(P.H, &P.Ow, &Got, TRUE); } P.bSends = false; } CloseHandle(P.Ow.hEvent); P.Ow.hEvent = nullptr; }
			if (P.H != INVALID_HANDLE_VALUE) { if (P.bPending) { DWORD Got = 0; CancelIo(P.H); GetOverlappedResult(P.H, &P.Ov, &Got, TRUE); P.bPending = false; } CloseHandle(P.H); P.H = INVALID_HANDLE_VALUE; }
			if (P.Ov.hEvent) { CloseHandle(P.Ov.hEvent); P.Ov.hEvent = nullptr; }
		}

		void Drain(FPad& P, bool& bLost)
		{
			for (int32 Guard = 0; Guard < 64; ++Guard)
			{
				if (!P.bPending)
				{
					ResetEvent(P.Ov.hEvent);
					if (!ReadFile(P.H, P.Buf.GetData(), (DWORD)P.Buf.Num(), nullptr, &P.Ov) && GetLastError() != ERROR_IO_PENDING) { bLost = true; return; }
					P.bPending = true;
				}
				DWORD Got = 0;
				if (!GetOverlappedResult(P.H, &P.Ov, &Got, FALSE)) { if (GetLastError() == ERROR_IO_INCOMPLETE) return; bLost = true; return; }
				P.bPending = false; FState S = P.Now; if (Parse(P, P.Buf.GetData(), (int32)Got, S)) { Edges(P, S); P.Now = S; }
			}
		}
	public:
		static bool Parse(const FPad& P, const uint8* D, int32 N, FState& S)
		{
			if (N < 10) return false; int32 O = -1; bool bSense = false; const uint8 Id = D[0];
			if (P.Kind == EKind::DS4) { if (Id == 0x01) O = 1; else if (Id == 0x11 && N >= 13) O = 3; }
			else { if (Id == 0x01 && !P.bBt && N >= 11) { O = 1; bSense = true; } else if (Id == 0x01) O = 1; else if (Id == 0x31 && N >= 12) { O = 2; bSense = true; } }
			if (O < 0) return false;
			auto Ax = [](uint8 V) { return FMath::Clamp(((float)V - 128.f) / 127.f, -1.f, 1.f); };
			S.Lx = Ax(D[O]); S.Ly = -Ax(D[O + 1]); S.Rx = Ax(D[O + 2]); S.Ry = -Ax(D[O + 3]);
			uint8 Face, Sh, Sys;
			if (bSense) { S.L2 = D[O + 4] / 255.f; S.R2 = D[O + 5] / 255.f; Face = D[O + 7]; Sh = D[O + 8]; Sys = D[O + 9]; }
			else { Face = D[O + 4]; Sh = D[O + 5]; Sys = D[O + 6]; S.L2 = D[O + 7] / 255.f; S.R2 = D[O + 8] / 255.f; }
			const int32 Hat = Face & 0x0F;
			S.B[bUp] = Hat == 0 || Hat == 1 || Hat == 7; S.B[bRight] = Hat >= 1 && Hat <= 3; S.B[bDown] = Hat >= 3 && Hat <= 5; S.B[bLeft] = Hat >= 5 && Hat <= 7;
			S.B[bSquare] = (Face & 0x10) != 0; S.B[bCross] = (Face & 0x20) != 0; S.B[bCircle] = (Face & 0x40) != 0; S.B[bTriangle] = (Face & 0x80) != 0;
			S.B[bL1] = (Sh & 0x01) != 0; S.B[bR1] = (Sh & 0x02) != 0; S.B[bOptions] = (Sh & 0x20) != 0; S.B[bL3] = (Sh & 0x40) != 0; S.B[bR3] = (Sh & 0x80) != 0;

			S.B[bSpecial] = (Sh & 0x10) != 0 || (Sys & 0x02) != 0;

			S.B[bL2] = S.L2 > 30.f / 255.f; S.B[bR2] = S.R2 > 30.f / 255.f;

			const float Dz = 7849.f / 32767.f; S.B[bLsU] = S.Ly > Dz; S.B[bLsD] = S.Ly < -Dz; S.B[bLsL] = S.Lx < -Dz; S.B[bLsR] = S.Lx > Dz;
			S.B[bRsU] = S.Ry > Dz; S.B[bRsD] = S.Ry < -Dz; S.B[bRsL] = S.Rx < -Dz; S.B[bRsR] = S.Rx > Dz;
			return true;
		}
	private:
		void Edges(FPad& P, const FState& S)
		{
			for (int32 B = 0; B < bCount; ++B) if (S.B[B] != P.Sent.B[B])
			{
				P.Sent.B[B] = S.B[B]; GKind = P.Kind == EKind::DS4 ? 4 : 5;
				if (S.B[B]) Handler->OnControllerButtonPressed(KeyOf(B), P.User, P.Id, false); else Handler->OnControllerButtonReleased(KeyOf(B), P.User, P.Id, false);
			}
		}
		void Analog(FPad& P)
		{
			auto One = [&](const FName& K, float V, float& Was, float Dz) { if (V != Was || FMath::Abs(V) > Dz) { Handler->OnControllerAnalog(K, P.User, P.Id, V); Was = V; } };
			One(FGamepadKeyNames::LeftAnalogX, P.Now.Lx, P.Sent.Lx, 0.24f); One(FGamepadKeyNames::LeftAnalogY, P.Now.Ly, P.Sent.Ly, 0.24f);
			One(FGamepadKeyNames::RightAnalogX, P.Now.Rx, P.Sent.Rx, 0.27f); One(FGamepadKeyNames::RightAnalogY, P.Now.Ry, P.Sent.Ry, 0.27f);
			One(FGamepadKeyNames::LeftTriggerAnalog, P.Now.L2, P.Sent.L2, 0.12f); One(FGamepadKeyNames::RightTriggerAnalog, P.Now.R2, P.Sent.R2, 0.12f);
		}
	};

	static TArray<TUniquePtr<FPad>> GPeek; static double GPeekScan = 0, GPeekEmpty[4] = {};
	static void PeekShut(FPad& P)
	{
		if (P.H != INVALID_HANDLE_VALUE) { if (P.bPending) { DWORD Got = 0; CancelIo(P.H); GetOverlappedResult(P.H, &P.Ov, &Got, TRUE); P.bPending = false; } CloseHandle(P.H); P.H = INVALID_HANDLE_VALUE; }
		if (P.Ov.hEvent) { CloseHandle(P.Ov.hEvent); P.Ov.hEvent = nullptr; }
	}
	static void PeekOpen(const FFound& X)
	{
		const FApi& A = Api(); HANDLE H = CreateFileW(*X.Path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr); if (H == INVALID_HANDLE_VALUE) return;
		void* Pre = nullptr; FHidCaps Caps; FMemory::Memzero(Caps); if (A.GetPre(H, &Pre)) { A.GetCaps(Pre, &Caps); A.FreePre(Pre); }
		if (Caps.UsagePage != 0x01 || (Caps.Usage != 0x05 && Caps.Usage != 0x04) || Caps.InLen < 10) { CloseHandle(H); return; }
		TUniquePtr<FPad> Q = MakeUnique<FPad>(); FPad& P = *Q; P.Path = X.Path; P.Kind = X.Kind; P.H = H; P.Buf.SetNumZeroed(Caps.InLen); FMemory::Memzero(P.Ov); P.Ov.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		P.bBt = X.Path.Contains(TEXT("00001124-0000-1000-8000-00805f9b34fb")) || X.Path.Contains(TEXT("bth")); GPeek.Add(MoveTemp(Q));
	}

	static bool PeekRead(FPad& P)
	{
		for (int32 Guard = 0; Guard < 64; ++Guard)
		{
			if (!P.bPending)
			{
				ResetEvent(P.Ov.hEvent); if (!ReadFile(P.H, P.Buf.GetData(), (DWORD)P.Buf.Num(), nullptr, &P.Ov) && GetLastError() != ERROR_IO_PENDING) return false; P.bPending = true;
			}
			DWORD Got = 0; if (!GetOverlappedResult(P.H, &P.Ov, &Got, FALSE)) return GetLastError() == ERROR_IO_INCOMPLETE;
			P.bPending = false; FState S = P.Now; if (FDevice::Parse(P, P.Buf.GetData(), (int32)Got, S)) P.Now = S;
		}
		return true;
	}

	struct FXState { DWORD Packet; WORD Buttons; BYTE Lt, Rt; SHORT Lx, Ly, Rx, Ry; };
	typedef DWORD(WINAPI* FXGet)(DWORD, FXState*);

	class FFeature : public IInputDeviceModule
	{
	public:
		virtual TSharedPtr<IInputDevice> CreateInputDevice(const TSharedRef<FGenericApplicationMessageHandler>& In) override { return MakeShared<FDevice>(In); }
	};
	static FFeature* GFeature = nullptr;
#endif
}

void DsPad::Start()
{
	using namespace DsPadImpl;
#if PLATFORM_WINDOWS

	if (!GFeature && !FParse::Param(FCommandLine::Get(), TEXT("NoDsPad")) && !IsRunningCommandlet()) { GFeature = new FFeature(); IModularFeatures::Get().RegisterModularFeature(IInputDeviceModule::GetModularFeatureName(), GFeature); }
#endif
}
void DsPad::Stop()
{
	using namespace DsPadImpl;
	if (GWatch.IsValid() && FSlateApplication::IsInitialized()) FSlateApplication::Get().UnregisterInputPreProcessor(GWatch); GWatch.Reset();
#if PLATFORM_WINDOWS

	if (GFeature) { IModularFeatures::Get().UnregisterModularFeature(IInputDeviceModule::GetModularFeatureName(), GFeature); GFeature = nullptr; }
#endif
}
bool DsPad::SonyConnected() { return DsPadImpl::GSony; }

void DsPad::Peek(bool& bHeld, bool& bSony, bool& bXbox)
{
	using namespace DsPadImpl; bHeld = bSony = bXbox = false;
#if PLATFORM_WINDOWS
	const double Now = FPlatformTime::Seconds(); static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("NoDsPad"));
	if (!bOff && Now >= GPeekScan) { GPeekScan = Now + 2; for (const FFound& X : Scan()) if (!GPeek.ContainsByPredicate([&X](const TUniquePtr<FPad>& P) { return P->Path == X.Path; })) PeekOpen(X); }
	for (int32 I = GPeek.Num() - 1; I >= 0; --I) { if (!PeekRead(*GPeek[I])) { PeekShut(*GPeek[I]); GPeek.RemoveAt(I); } else { bSony = true; bHeld |= GPeek[I]->Now.B[bCross]; } }
	static FXGet Get = [] { HMODULE H = LoadLibraryW(L"xinput1_4.dll"); if (!H) H = LoadLibraryW(L"xinput9_1_0.dll"); return H ? (FXGet)(void*)GetProcAddress(H, "XInputGetState") : nullptr; }();

	if (Get) for (DWORD I = 0; I < 4; ++I) { if (Now < GPeekEmpty[I]) continue; FXState S; FMemory::Memzero(S); if (Get(I, &S) == ERROR_SUCCESS) { bXbox = true; bHeld |= (S.Buttons & 0x1000) != 0; } else GPeekEmpty[I] = Now + 2; }
#endif
}
void DsPad::PeekEnd()
{
#if PLATFORM_WINDOWS
	using namespace DsPadImpl; for (TUniquePtr<FPad>& P : GPeek) PeekShut(*P); GPeek.Empty(); GPeekScan = 0;
#endif
}

DsPad::EDev DsPad::Dev()
{
	using namespace DsPadImpl; Hook();

	const int32 Want = DsOpt::Prompts;
	  if (Shown() > 0) return Shown() == 1 ? EDev::PlayStation : EDev::Xbox;
	if (Want == 3) return EDev::Keys;
	if (GLast == EDev::Keys) return EDev::Keys;
	return Want == 1 ? EDev::PlayStation : Want == 2 ? EDev::Xbox : GLastPad;
}

DsPad::EDev DsPad::Used() { using namespace DsPadImpl; Hook(); return Shown() == 1 ? EDev::PlayStation : Shown() == 2 ? EDev::Xbox : GLast; }
FString DsPad::Kind()
{
	using namespace DsPadImpl; const EDev D = Used(); return D == EDev::Keys ? TEXT("Keyboard and Mouse") : D == EDev::Xbox ? TEXT("Xbox Controller") : GKind == 4 ? TEXT("PlayStation 4 Controller") : GKind == 5 ? TEXT("PlayStation 5 Controller") : TEXT("PlayStation Controller");
}

DsPad::EBtn DsPad::FromKey(const FString& K, EUse Use)
{

	if (K == TEXT("E") || K == TEXT("enter")) return EBtn::Cross;
	if (K == TEXT("space") || K == TEXT("esc") || K == TEXT("escape") || K == TEXT("backspace")) return EBtn::Circle;
	if (K == TEXT("R")) return EBtn::Square;
	if (K == TEXT("T")) return EBtn::Triangle;
	if (K == TEXT("wasd")) return EBtn::LStick;
	if (K == TEXT("mouse")) return EBtn::RStick;
	if (K == TEXT("left")) return EBtn::Left;
	if (K == TEXT("right")) return EBtn::Right;
	if (K == TEXT("up")) return EBtn::Up;
	if (K == TEXT("down")) return EBtn::Down;
	if (Use == EUse::Game)
	{

		if (K == TEXT("mouse_l")) return EBtn::R1;
		if (K == TEXT("shift+mouse_l")) return EBtn::R2;
		if (K == TEXT("mouse_r")) return EBtn::L1;
		if (K == TEXT("F")) return EBtn::L2;
		if (K == TEXT("Q")) return EBtn::R3;
		if (K == TEXT("1")) return EBtn::Left;
		if (K == TEXT("2")) return EBtn::Right;
		if (K == TEXT("3")) return EBtn::Down;
		if (K == TEXT("4")) return EBtn::Up;
		if (K == TEXT("tab")) return EBtn::Options;

		if (K == TEXT("wheel")) return EBtn::UpDown;
		return EBtn::None;
	}

	if (K == TEXT("F")) return EBtn::Triangle;
	if (K == TEXT("Q")) return EBtn::L1;
	if (K == TEXT("G")) return EBtn::R3;
	if (K == TEXT("mouse_r")) return EBtn::Circle;
	if (K == TEXT("tab")) return EBtn::R1;
	if (K == TEXT("W")) return EBtn::Up;
	if (K == TEXT("S")) return EBtn::Down;
	if (K == TEXT("A")) return EBtn::Left;
	if (K == TEXT("D")) return EBtn::Right;
	return EBtn::None;
}

FString DsPad::ToKey(EBtn B, EUse Use)
{
	switch (B)
	{
	case EBtn::Cross: return TEXT("E"); case EBtn::Circle: return TEXT("space"); case EBtn::Square: return TEXT("R"); case EBtn::Triangle: return Use == EUse::Game ? TEXT("T") : TEXT("F");
	case EBtn::L1: return Use == EUse::Game ? TEXT("mouse_r") : TEXT("Q"); case EBtn::R1: return Use == EUse::Game ? TEXT("mouse_l") : TEXT("R"); case EBtn::L2: return TEXT("F"); case EBtn::R2: return TEXT("shift+mouse_l");
	case EBtn::L3: return TEXT("alt"); case EBtn::R3: return Use == EUse::Game ? TEXT("Q") : TEXT("G"); case EBtn::Options: return TEXT("tab"); case EBtn::Create: case EBtn::Touchpad: return TEXT("tab");
	case EBtn::Up: return Use == EUse::Game ? TEXT("4") : TEXT("up"); case EBtn::Down: return Use == EUse::Game ? TEXT("3") : TEXT("down"); case EBtn::Left: return Use == EUse::Game ? TEXT("1") : TEXT("left"); case EBtn::Right: return Use == EUse::Game ? TEXT("2") : TEXT("right");
	case EBtn::UpDown: return Use == EUse::Game ? TEXT("wheel") : TEXT("up"); case EBtn::LeftRight: return TEXT("left"); case EBtn::LStick: return TEXT("wasd"); case EBtn::RStick: return TEXT("mouse");
	default: return FString();
	}
}

DsPad::EBtn DsPad::Parse(const FString& S)
{
	static const TPair<const TCHAR*, EBtn> N[] = { { TEXT("Cross"), EBtn::Cross }, { TEXT("A"), EBtn::Cross }, { TEXT("Circle"), EBtn::Circle }, { TEXT("B"), EBtn::Circle }, { TEXT("Square"), EBtn::Square }, { TEXT("X"), EBtn::Square },
		{ TEXT("Triangle"), EBtn::Triangle }, { TEXT("Y"), EBtn::Triangle }, { TEXT("L1"), EBtn::L1 }, { TEXT("LB"), EBtn::L1 }, { TEXT("R1"), EBtn::R1 }, { TEXT("RB"), EBtn::R1 }, { TEXT("L2"), EBtn::L2 }, { TEXT("LT"), EBtn::L2 },
		{ TEXT("R2"), EBtn::R2 }, { TEXT("RT"), EBtn::R2 }, { TEXT("L3"), EBtn::L3 }, { TEXT("LS"), EBtn::L3 }, { TEXT("R3"), EBtn::R3 }, { TEXT("RS"), EBtn::R3 }, { TEXT("Options"), EBtn::Options }, { TEXT("Menu"), EBtn::Options },
		{ TEXT("Create"), EBtn::Create }, { TEXT("Share"), EBtn::Create }, { TEXT("View"), EBtn::Create }, { TEXT("Touchpad"), EBtn::Touchpad }, { TEXT("Up"), EBtn::Up }, { TEXT("Down"), EBtn::Down }, { TEXT("Left"), EBtn::Left },
		{ TEXT("Right"), EBtn::Right }, { TEXT("UpDown"), EBtn::UpDown }, { TEXT("LeftRight"), EBtn::LeftRight }, { TEXT("LStick"), EBtn::LStick }, { TEXT("RStick"), EBtn::RStick } };
	for (const auto& P : N) if (S == P.Key) return P.Value;
	return EBtn::None;
}

FString DsPad::Name(EBtn B, EDev D)
{
	static const TCHAR* Ps[(int32)EBtn::Count] = { TEXT(""), TEXT("Cross"), TEXT("Circle"), TEXT("Square"), TEXT("Triangle"), TEXT("L1"), TEXT("R1"), TEXT("L2"), TEXT("R2"), TEXT("L3"), TEXT("R3"), TEXT("Options"), TEXT("Create"), TEXT("Touchpad"),
		TEXT("Up"), TEXT("Down"), TEXT("Left"), TEXT("Right"), TEXT("Up/Down"), TEXT("Left/Right"), TEXT("Left Stick"), TEXT("Right Stick") };
	static const TCHAR* Xb[(int32)EBtn::Count] = { TEXT(""), TEXT("A"), TEXT("B"), TEXT("X"), TEXT("Y"), TEXT("LB"), TEXT("RB"), TEXT("LT"), TEXT("RT"), TEXT("LS"), TEXT("RS"), TEXT("Menu"), TEXT("View"), TEXT("View"),
		TEXT("Up"), TEXT("Down"), TEXT("Left"), TEXT("Right"), TEXT("Up/Down"), TEXT("Left/Right"), TEXT("Left Stick"), TEXT("Right Stick") };
	const int32 I = FMath::Clamp((int32)B, 0, (int32)EBtn::Count - 1);
	return D == EDev::Xbox ? Xb[I] : Ps[I];
}

FString DsPad::Say(const FString& T, EUse Use)
{
	const EDev D = Dev(); FString O; int32 I = 0;
	while (I < T.Len())
	{
		const int32 A = T.Find(TEXT("["), ESearchCase::CaseSensitive, ESearchDir::FromStart, I); if (A < 0) { O += T.Mid(I); break; }
		const int32 B = T.Find(TEXT("]"), ESearchCase::CaseSensitive, ESearchDir::FromStart, A); if (B < 0) { O += T.Mid(I); break; }
		O += T.Mid(I, A - I); FString In = T.Mid(A + 1, B - A - 1), Keys = In, Pads; const bool bSplit = In.Split(TEXT("|"), &Keys, &Pads);
		if (D == EDev::Keys) { TArray<FString> P; Keys.ParseIntoArray(P, TEXT("/")); for (FString& X : P) X = DsBind::Shown(X, Use == EUse::Game); O += TEXT("[") + FString::Join(P, TEXT("/")) + TEXT("]"); }
		else
		{
			TArray<FString> Parts; (bSplit ? Pads : Keys).ParseIntoArray(Parts, TEXT("/")); FString R;
			for (const FString& P : Parts) { const EBtn K = bSplit ? Parse(P) : FromKey(P, Use); if (!R.IsEmpty()) R += TEXT("/"); R += K != EBtn::None ? Name(K, D) : P; }
			O += TEXT("[") + R + TEXT("]");
		}
		I = B + 1;
	}
	return O;
}

const TCHAR* DsPad::PsArt(EBtn B)
{
	switch (B)
	{
	case EBtn::Cross: return TEXT("buttonicons/ps4_button_cross"); case EBtn::Circle: return TEXT("buttonicons/ps4_button_circle"); case EBtn::Square: return TEXT("buttonicons/ps4_button_square"); case EBtn::Triangle: return TEXT("buttonicons/ps4_button_triangle");
	case EBtn::L1: return TEXT("buttonicons/ps4_l1"); case EBtn::R1: return TEXT("buttonicons/ps4_r1"); case EBtn::L2: return TEXT("buttonicons/ps4_l2"); case EBtn::R2: return TEXT("buttonicons/ps4_r2");
	case EBtn::L3: return TEXT("buttonicons/ps4_l3"); case EBtn::R3: return TEXT("buttonicons/ps4_r3"); case EBtn::Options: return TEXT("buttonicons/ps4_options"); case EBtn::Create: return TEXT("buttonicons/ps4_share"); case EBtn::Touchpad: return TEXT("buttonicons/ps4_touchpad");
	case EBtn::Up: return TEXT("buttonicons/ps4_dpad_u"); case EBtn::Down: return TEXT("buttonicons/ps4_dpad_d"); case EBtn::Left: return TEXT("buttonicons/ps4_dpad_l"); case EBtn::Right: return TEXT("buttonicons/ps4_dpad_r");
	case EBtn::UpDown: return TEXT("buttonicons/ps4_dpad_ud"); case EBtn::LeftRight: return TEXT("buttonicons/ps4_dpad_lr"); case EBtn::LStick: return TEXT("buttonicons/ps4_stick_l"); case EBtn::RStick: return TEXT("buttonicons/ps4_stick_r");
	default: return nullptr;
	}
}

bool DsPad::HasKeyArt(const FString& K)
{
	static const TCHAR* Have[] = { TEXT("1"), TEXT("2"), TEXT("3"), TEXT("4"), TEXT("E"), TEXT("F"), TEXT("G"), TEXT("Q"), TEXT("R"), TEXT("T"), TEXT("hidden"), TEXT("left"), TEXT("mouse"), TEXT("mouse_l"), TEXT("mouse_r"), TEXT("right"), TEXT("shift"), TEXT("space"), TEXT("wasd"), TEXT("wheel") };
	for (const TCHAR* H : Have) if (K.Equals(H, ESearchCase::IgnoreCase)) return true;
	return false;
}

#if PLATFORM_WINDOWS
#include "Windows/HideWindowsPlatformTypes.h"
#endif
