#pragma once

#include "CoreMinimal.h"
#include "Configuration/ModConfiguration.h"
#include "Module/GameInstanceModule.h"
#include "Module/GameWorldModule.h"
#include "PSRModules.generated.h"

/**
 * The mod's settings in the Mods menu. Built in C++ (see UPSRGameInstanceModule::BuildConfiguration),
 * so the mod needs no editor-made Blueprint assets.
 */
UCLASS()
class POWERSLUGREGROWTH_API UPSRModConfiguration : public UModConfiguration
{
	GENERATED_BODY()
public:
	UPSRModConfiguration();
};

/** Root game instance module: registers the settings. Found by SML automatically because bRootModule is set. */
UCLASS()
class POWERSLUGREGROWTH_API UPSRGameInstanceModule : public UGameInstanceModule
{
	GENERATED_BODY()
public:
	UPSRGameInstanceModule();
	virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;

private:
	/** Fills in the settings using SML's own property classes, so they get SML's slider widgets. */
	static void BuildConfiguration();
};

/** Root game world module: spawns the regrowth subsystem in every game world. */
UCLASS()
class POWERSLUGREGROWTH_API UPSRGameWorldModule : public UGameWorldModule
{
	GENERATED_BODY()
public:
	UPSRGameWorldModule();
};
