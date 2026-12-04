#pragma once

#include "CoreMinimal.h"
#include "FGInventoryComponent.h"

class AFGItemPickup;
class UFGSaveSession;

/**
 * Everything that touches the game's private pickup and save data lives here.
 * FPSRCore is a friend of AFGItemPickup, UFGSaveSession and AFGScannableSubsystem
 * through Config/AccessTransformers.ini.
 */
class POWERSLUGREGROWTH_API FPSRCore
{
public:
	/**
	 * Hooks the game so that:
	 *  - a power slug that gets collected stays in the world (empty and hidden) instead of being destroyed,
	 *    so it can grow back later without reloading;
	 *  - power slugs the save says were destroyed (collected before this mod) are not destroyed on load.
	 */
	static void InstallHooks();

	/** True for a power slug placed in the map, whether or not it has been collected. Player-dropped slugs are not included. */
	static bool IsPowerSlug(const AFGItemPickup* Pickup);

	/** Stable key used to remember a slug in the save. */
	static FString SlugKey(const AFGItemPickup* Pickup);

	/** The items this kind of slug holds before anyone collects it. */
	static FInventoryStack DefaultItems(const AFGItemPickup* Pickup);

	/** Makes sure collecting this slug will not destroy it. */
	static void KeepOnPickup(AFGItemPickup* Pickup);

	/** Server: gives a collected slug its items back. */
	static void Refill(AFGItemPickup* Pickup, const FInventoryStack& Items);

	/** Hides a collected slug (mesh, glow, sound, collision), or shows it again. Safe to call every pass. */
	static void SetCollectedLook(AFGItemPickup* Pickup, bool bCollected);

	/** Server: keeps the object scanner's list of collected pickups in step, so it only points at slugs that are there. */
	static void SetScannerCollected(UWorld* World, const AFGItemPickup* Pickup, bool bCollected);
	static void SetScannerCollected(UWorld* World, const FGuid& PickupGuid, bool bCollected);

	/** How many slugs this session were taken off the save's "destroyed" lists (diagnostic). */
	static int32 NumRestoredFromSave();

	/** Set by the pickup hook: the items a slug held right before it was collected. */
	static bool ConsumeLastPickedItems(const AFGItemPickup* Pickup, FInventoryStack& OutItems);

private:
	/** Removes every power slug from the save's "destroyed actors" lists that apply to this level. */
	static void StripDestroyedSlugs(UFGSaveSession* Session, ULevel* Level, bool bIncludePersistentLists);
};
