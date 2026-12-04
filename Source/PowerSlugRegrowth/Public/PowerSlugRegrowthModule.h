#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

POWERSLUGREGROWTH_API DECLARE_LOG_CATEGORY_EXTERN(LogPowerSlugRegrowth, Log, All);

class FPowerSlugRegrowthModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
