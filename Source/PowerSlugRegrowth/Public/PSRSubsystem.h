#pragma once

#include "CoreMinimal.h"
#include "Subsystem/ModSubsystem.h"
#include "FGSaveInterface.h"
#include "PSRSubsystem.generated.h"

class AFGItemPickup;
class UFGItemDescriptor;

/** A power slug that has been collected and is waiting to grow back. */
USTRUCT()
struct FPSRCollectedSlug
{
	GENERATED_BODY()

	/** Total play time (seconds) when it was collected. */
	UPROPERTY(SaveGame)
	int32 CollectedAt = 0;

	/** What it held, so it grows back as the same colour. */
	UPROPERTY(SaveGame)
	TSubclassOf<UFGItemDescriptor> ItemClass;

	UPROPERTY(SaveGame)
	int32 NumItems = 0;
};

/**
 * Every second it looks at the power slugs in loaded parts of the map:
 *  - collected slugs stay hidden until they have waited long enough, then grow back (host only);
 *  - on clients it only keeps the look (hidden or shown) in step with what the host replicates.
 *
 * Setting (Mods menu): RegrowthTimeMinutes (integer slider) - minutes of play time before a collected slug grows back.
 * Slugs collected before the mod was installed are brought back by FPSRCore when their area loads.
 */
UCLASS()
class POWERSLUGREGROWTH_API APSRSubsystem : public AModSubsystem, public IFGSaveInterface
{
	GENERATED_BODY()
public:
	APSRSubsystem();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// Begin IFGSaveInterface
	virtual void PreSaveGame_Implementation(int32 SaveVersion, int32 GameVersion) override {}
	virtual void PostSaveGame_Implementation(int32 SaveVersion, int32 GameVersion) override {}
	virtual void PreLoadGame_Implementation(int32 SaveVersion, int32 GameVersion) override {}
	virtual void PostLoadGame_Implementation(int32 SaveVersion, int32 GameVersion) override {}
	virtual void GatherDependencies_Implementation(TArray<UObject*>& OutDependentObjects) override {}
	virtual bool NeedTransform_Implementation() override { return false; }
	virtual bool ShouldSave_Implementation() const override { return true; }
	// End IFGSaveInterface

	/** Called by the pickup hook right after a player collects a power slug. */
	void OnSlugCollected(AFGItemPickup* Slug);

	/** Runs one pass now. */
	UFUNCTION(BlueprintCallable, Category = "Power Slug Regrowth")
	void RunPass();

private:
	/** Minutes of play time before a collected slug grows back, from the Mods menu. */
	int32 ReadRegrowthMinutes() const;
	int32 GetPlaySeconds() const;

	/** Collected slugs waiting to grow back, keyed by FPSRCore::SlugKey. */
	UPROPERTY(SaveGame)
	TMap<FString, FPSRCollectedSlug> mCollected;

	/** Total slugs grown back this session (diagnostic). */
	int32 mRegrownThisSession = 0;
	bool mLoggedFirstPass = false;

	FTimerHandle mPassTimer;
};
