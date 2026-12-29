#include "Modules/ModuleManager.h"
#include "DsPad.h"
#include "DsMenu.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

class FNexusUEModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
#if UE_BUILD_SHIPPING

		if (!FParse::Param(FCommandLine::Get(), TEXT("NotInstalled")))
		{
			FProcHandle H = FPlatformProcess::CreateProc(FPlatformProcess::ExecutablePath(), *(FString(TEXT("-NotInstalled ")) + FCommandLine::Get()), true, false, false, nullptr, 0, nullptr, nullptr);
			if (H.IsValid()) { FPlatformProcess::CloseProc(H); FPlatformMisc::RequestExit(true); return; }
		}
#endif
		DsPad::Start(); DsOpt::GenStart();
	}
	virtual void ShutdownModule() override { DsPad::Stop(); }
};
IMPLEMENT_PRIMARY_GAME_MODULE(FNexusUEModule, NexusUE, "NexusUE");
