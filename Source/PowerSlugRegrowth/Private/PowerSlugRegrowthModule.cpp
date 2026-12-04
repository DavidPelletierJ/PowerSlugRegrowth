#include "PowerSlugRegrowthModule.h"
#include "PSRCore.h"

DEFINE_LOG_CATEGORY(LogPowerSlugRegrowth);

void FPowerSlugRegrowthModule::StartupModule()
{
	// SML native hooks only work in the packaged game, not in the editor.
#if !WITH_EDITOR
	FPSRCore::InstallHooks();
#endif
}

void FPowerSlugRegrowthModule::ShutdownModule()
{
}

IMPLEMENT_MODULE(FPowerSlugRegrowthModule, PowerSlugRegrowth)
