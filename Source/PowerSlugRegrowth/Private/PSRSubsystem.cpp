#include "PSRSubsystem.h"
#include "PSRCore.h"
#include "PowerSlugRegrowthModule.h"
#include "FGItemPickup.h"
#include "FGGameState.h"
#include "Configuration/ConfigManager.h"
#include "Configuration/ModConfiguration.h"
#include "Configuration/Properties/ConfigPropertySection.h"
#include "Configuration/Properties/ConfigPropertyInteger.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "TimerManager.h"

namespace
{
	const TCHAR* ModReference = TEXT("PowerSlugRegrowth");

	/** Seconds between passes. A pass only looks at slugs in loaded areas, so it is cheap. */
	constexpr float PassIntervalSeconds = 1.f;

	constexpr int32 DefaultRegrowthMinutes = 60;
	constexpr int32 MinRegrowthMinutes = 1;
	constexpr int32 MaxRegrowthMinutes = 600;
}

APSRSubsystem::APSRSubsystem()
{
	// Replicated so clients also run a pass, which keeps collected slugs hidden on their screens.
	ReplicationPolicy = ESubsystemReplicationPolicy::SpawnOnServer_Replicate;
}

void APSRSubsystem::BeginPlay()
{
	Super::BeginPlay();
	GetWorldTimerManager().SetTimer(mPassTimer, this, &APSRSubsystem::RunPass, PassIntervalSeconds, /*bLoop*/ true);
}

void APSRSubsystem::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(mPassTimer);
	Super::EndPlay(EndPlayReason);
}

int32 APSRSubsystem::ReadRegrowthMinutes() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	UConfigManager* ConfigManager = GameInstance ? GameInstance->GetSubsystem<UConfigManager>() : nullptr;
	if (!ConfigManager)
	{
		return DefaultRegrowthMinutes;
	}
	FConfigId ConfigId;
	ConfigId.ModReference = ModReference;
	const UConfigPropertySection* Root = ConfigManager->GetConfigurationRootSection(ConfigId);
	const UConfigPropertyInteger* Minutes = Root ? Cast<UConfigPropertyInteger>(Root->SectionProperties.FindRef(TEXT("RegrowthTimeMinutes"))) : nullptr;
	return Minutes ? FMath::Clamp(Minutes->Value, MinRegrowthMinutes, MaxRegrowthMinutes) : DefaultRegrowthMinutes;
}

int32 APSRSubsystem::GetPlaySeconds() const
{
	const AFGGameState* GameState = GetWorld() ? GetWorld()->GetGameState<AFGGameState>() : nullptr;
	return GameState ? GameState->GetTotalPlayDuration() : 0;
}

void APSRSubsystem::OnSlugCollected(AFGItemPickup* Slug)
{
	if (!HasAuthority() || !Slug)
	{
		return;
	}
	FPSRCollectedSlug Record;
	Record.CollectedAt = GetPlaySeconds();
	FInventoryStack Items;
	if (!FPSRCore::ConsumeLastPickedItems(Slug, Items))
	{
		Items = FPSRCore::DefaultItems(Slug);
	}
	Record.ItemClass = Items.Item.GetItemClass();
	Record.NumItems = Items.NumItems;
	mCollected.Add(FPSRCore::SlugKey(Slug), Record);
	FPSRCore::SetScannerCollected(GetWorld(), Slug, true);
}

void APSRSubsystem::RunPass()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Clients: only keep the look in step with the host.
	if (!HasAuthority())
	{
		for (TActorIterator<AFGItemPickup> It(World); It; ++It)
		{
			if (FPSRCore::IsPowerSlug(*It))
			{
				// Collecting must never remove it on this machine either, or it couldn't grow back here.
				FPSRCore::KeepOnPickup(*It);
				FPSRCore::SetCollectedLook(*It, It->IsPickedUp());
			}
		}
		return;
	}

	const double StartTime = FPlatformTime::Seconds();
	const int32 Now = GetPlaySeconds();
	const int32 RequiredSeconds = ReadRegrowthMinutes() * 60;

	int32 LoadedSlugs = 0;
	int32 Waiting = 0;
	int32 RegrownNow = 0;
	TSet<FString> LoadedKeys;

	for (TActorIterator<AFGItemPickup> It(World); It; ++It)
	{
		AFGItemPickup* Slug = *It;
		if (!FPSRCore::IsPowerSlug(Slug))
		{
			continue;
		}
		++LoadedSlugs;
		FPSRCore::KeepOnPickup(Slug); // in case it gets collected before the pickup hook sees it
		const FString Key = FPSRCore::SlugKey(Slug);
		LoadedKeys.Add(Key);

		if (!Slug->IsPickedUp())
		{
			mCollected.Remove(Key);
			FPSRCore::SetCollectedLook(Slug, false);
			FPSRCore::SetScannerCollected(World, Slug, false);
			continue;
		}

		FPSRCollectedSlug* Record = mCollected.Find(Key);
		if (!Record)
		{
			// Collected without us noticing: start its timer now.
			const FInventoryStack Defaults = FPSRCore::DefaultItems(Slug);
			FPSRCollectedSlug NewRecord;
			NewRecord.CollectedAt = Now;
			NewRecord.ItemClass = Defaults.Item.GetItemClass();
			NewRecord.NumItems = Defaults.NumItems;
			Record = &mCollected.Add(Key, NewRecord);
		}

		if (Now - Record->CollectedAt < RequiredSeconds)
		{
			++Waiting;
			FPSRCore::SetCollectedLook(Slug, true);
			FPSRCore::SetScannerCollected(World, Slug, true);
			continue;
		}

		// Grow back as the same colour it was.
		FInventoryStack Items = Record->ItemClass && Record->NumItems > 0
			? FInventoryStack(Record->NumItems, Record->ItemClass)
			: FPSRCore::DefaultItems(Slug);
		if (!Items.HasItems())
		{
			continue; // nothing known to put back; try again next pass
		}
		FPSRCore::Refill(Slug, Items);
		FPSRCore::SetCollectedLook(Slug, false);
		FPSRCore::SetScannerCollected(World, Slug, false);
		mCollected.Remove(Key);
		++RegrownNow;
	}

	// Slugs in areas that aren't loaded: once their time is up, let the object scanner find them again.
	// The slug itself grows back as soon as its area loads.
	int32 ReadyElsewhere = 0;
	for (const auto& Entry : mCollected)
	{
		if (!LoadedKeys.Contains(Entry.Key) && Now - Entry.Value.CollectedAt >= RequiredSeconds)
		{
			FGuid Guid;
			if (FGuid::Parse(Entry.Key, Guid))
			{
				FPSRCore::SetScannerCollected(World, Guid, false);
			}
			++ReadyElsewhere;
		}
	}

	mRegrownThisSession += RegrownNow;
	if (RegrownNow > 0 || !mLoggedFirstPass)
	{
		mLoggedFirstPass = true;
		UE_LOG(LogPowerSlugRegrowth, Log,
			TEXT("Pass (%.2f ms, regrowth time %d min): %d slugs loaded, %d grew back now (%d this session), %d waiting nearby, ")
			TEXT("%d tracked in total, %d ready in unloaded areas, %d brought back from the save's destroyed list this session"),
			(FPlatformTime::Seconds() - StartTime) * 1000.0, RequiredSeconds / 60, LoadedSlugs, RegrownNow, mRegrownThisSession,
			Waiting, mCollected.Num(), ReadyElsewhere, FPSRCore::NumRestoredFromSave());
	}
}
