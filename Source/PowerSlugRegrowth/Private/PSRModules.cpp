#include "PSRModules.h"
#include "PSRSubsystem.h"
#include "PowerSlugRegrowthModule.h"
#include "Configuration/Properties/ConfigPropertySection.h"
#include "Configuration/Properties/WidgetExtension/CP_Integer.h"
#include "Configuration/Properties/WidgetExtension/CP_Section.h"

#define LOCTEXT_NAMESPACE "PowerSlugRegrowth"

UPSRModConfiguration::UPSRModConfiguration()
{
	ConfigId.ModReference = TEXT("PowerSlugRegrowth");
	DisplayName = LOCTEXT("ConfigName", "Power Slug Regrowth");
	Description = LOCTEXT("ConfigDescription", "How long collected power slugs take to grow back.");
}

UPSRGameInstanceModule::UPSRGameInstanceModule()
{
	bRootModule = true;
	ModConfigurations.Add(UPSRModConfiguration::StaticClass());
}

void UPSRGameInstanceModule::DispatchLifecycleEvent(ELifecyclePhase Phase)
{
	// The settings are registered during INITIALIZATION (in Super), so they must exist by then.
	if (Phase == ELifecyclePhase::INITIALIZATION)
	{
		BuildConfiguration();
	}
	Super::DispatchLifecycleEvent(Phase);
}

void UPSRGameInstanceModule::BuildConfiguration()
{
	UPSRModConfiguration* Config = GetMutableDefault<UPSRModConfiguration>();
	if (Config->RootSection)
	{
		return;
	}

	// SML's Blueprint property classes carry the menu widgets. Fall back to the plain classes if they ever move.
	UClass* SectionClass = LoadClass<UConfigPropertySection>(nullptr,
		TEXT("/SML/Interface/UI/Menu/Mods/ConfigProperties/BP_ConfigPropertySection.BP_ConfigPropertySection_C"));
	UClass* IntegerClass = LoadClass<UConfigPropertyInteger>(nullptr,
		TEXT("/SML/Interface/UI/Menu/Mods/ConfigProperties/BP_ConfigPropertyInteger.BP_ConfigPropertyInteger_C"));
	if (!SectionClass || !IntegerClass)
	{
		UE_LOG(LogPowerSlugRegrowth, Warning, TEXT("SML config property classes not found; using plain ones (section: %s, integer: %s)"),
			SectionClass ? TEXT("ok") : TEXT("missing"), IntegerClass ? TEXT("ok") : TEXT("missing"));
	}

	UConfigPropertySection* Root = NewObject<UConfigPropertySection>(Config,
		SectionClass ? SectionClass : UConfigPropertySection::StaticClass(), TEXT("RootSection"));
	// SML's classes default to one wide row that can only be edited from the main menu. We want a list that also works
	// from the pause menu (the setting is read again on every check).
	Root->bRequiresWorldReload = false;
	if (UCP_Section* Section = Cast<UCP_Section>(Root))
	{
		Section->WidgetType = ECP_SectionWidgetType::CPS_Vertical;
	}

	UConfigPropertyInteger* Minutes = NewObject<UConfigPropertyInteger>(Root,
		IntegerClass ? IntegerClass : UConfigPropertyInteger::StaticClass(), TEXT("RegrowthTimeMinutes"));
	Minutes->DisplayName = LOCTEXT("RegrowthTimeName", "Regrowth time (minutes)");
	Minutes->Tooltip = LOCTEXT("RegrowthTimeTooltip",
		"Minutes of play time before a collected power slug grows back where it was.\n"
		"Changes apply right away, also to slugs that are already growing back.");
	Minutes->bRequiresWorldReload = false;
	Minutes->DefaultValue = 60;
	Minutes->Value = 60;
	if (UCP_Integer* Slider = Cast<UCP_Integer>(Minutes))
	{
		Slider->WidgetType = ECP_IntegerWidgetType::CPI_Slider;
		Slider->MinValue = 1;
		Slider->MaxValue = 600;
	}
	Root->SectionProperties.Add(TEXT("RegrowthTimeMinutes"), Minutes);

	Config->RootSection = Root;
}

UPSRGameWorldModule::UPSRGameWorldModule()
{
	bRootModule = true;
	ModSubsystems.Add(APSRSubsystem::StaticClass());
}

#undef LOCTEXT_NAMESPACE
