#include "PSRCore.h"
#include "PowerSlugRegrowthModule.h"
#include "PSRSubsystem.h"
#include "FGItemPickup.h"
#include "FGItemPickup_Spawnable.h"
#include "FGSaveSession.h"
#include "FGObjectReference.h"
#include "FGScannableSubsystem.h"
#include "FGCharacterPlayer.h"
#include "Resources/FGItemDescriptor.h"
#include "Particles/ParticleSystemComponent.h"
#include "Subsystem/SubsystemActorManager.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "Patching/NativeHookManager.h"

namespace
{
	int32 GRestoredFromSave = 0;

	/** Items held by the slug currently being collected (set before the pickup runs, read right after). */
	TWeakObjectPtr<const AFGItemPickup> GPickingUp;
	FInventoryStack GPickingUpItems;

	bool IsSlugItem(const UClass* ItemClass)
	{
		if (!ItemClass)
		{
			return false;
		}
		// Blue, yellow and purple power slugs. Power shards (Desc_CrystalShard_C) are deliberately not included.
		static const FName Blue(TEXT("Desc_Crystal_C"));
		static const FName Yellow(TEXT("Desc_Crystal_mk2_C"));
		static const FName Purple(TEXT("Desc_Crystal_mk3_C"));
		const FName Name = ItemClass->GetFName();
		return Name == Blue || Name == Yellow || Name == Purple;
	}

	bool IsAmbientComponent(const UActorComponent* Component)
	{
		// Glow particles and the slug's hum (Wwise "Ak" components; we don't link the AkAudio module).
		return Component->IsA<UFXSystemComponent>() || Component->GetClass()->GetName().StartsWith(TEXT("Ak"));
	}
}

FInventoryStack FPSRCore::DefaultItems(const AFGItemPickup* Pickup)
{
	const AFGItemPickup* Archetype = Pickup ? Cast<AFGItemPickup>(Pickup->GetArchetype()) : nullptr;
	return Archetype ? Archetype->mPickupItems : FInventoryStack();
}

bool FPSRCore::IsPowerSlug(const AFGItemPickup* Pickup)
{
	if (!IsValid(Pickup) || Pickup->IsA<AFGItemPickup_Spawnable>())
	{
		return false; // spawnable pickups are item stacks players dropped, not map slugs
	}
	if (!Pickup->HasAnyFlags(RF_WasLoaded) && !Pickup->IsNetStartupActor())
	{
		return false; // only slugs that are part of the map
	}
	if (IsSlugItem(Pickup->GetPickupItemClass()))
	{
		return true;
	}
	// Already collected: look at what this kind of pickup normally holds.
	static TMap<const UClass*, bool> ClassCache;
	if (const bool* Cached = ClassCache.Find(Pickup->GetClass()))
	{
		return *Cached;
	}
	const bool bSlug = IsSlugItem(DefaultItems(Pickup).Item.GetItemClass());
	ClassCache.Add(Pickup->GetClass(), bSlug);
	return bSlug;
}

FString FPSRCore::SlugKey(const AFGItemPickup* Pickup)
{
	const FGuid& Guid = Pickup->GetItemPickupGuid();
	return Guid.IsValid() ? Guid.ToString(EGuidFormats::Digits) : Pickup->GetPathName();
}

void FPSRCore::KeepOnPickup(AFGItemPickup* Pickup)
{
	Pickup->mDestroyOnPickup = false;
}

void FPSRCore::Refill(AFGItemPickup* Pickup, const FInventoryStack& Items)
{
	Pickup->mPickupItems = Items;
	Pickup->FlushNetDormancy();
	Pickup->ForceNetUpdate();
	Pickup->UpdateVisuals();
}

void FPSRCore::SetCollectedLook(AFGItemPickup* Pickup, bool bCollected)
{
	// The tag marks slugs we hid, so we only ever undo our own changes. Tags are not saved:
	// after a reload a collected slug is simply hidden again.
	static const FName HiddenTag(TEXT("PSR_Collected"));
	if (Pickup->ActorHasTag(HiddenTag) == bCollected)
	{
		return;
	}
	if (bCollected)
	{
		Pickup->Tags.AddUnique(HiddenTag);
	}
	else
	{
		Pickup->Tags.Remove(HiddenTag);
	}
	Pickup->SetActorHiddenInGame(bCollected);
	Pickup->SetActorEnableCollision(!bCollected);
	if (!bCollected)
	{
		// A player who joined only hears that the slug is back: redraw it here, as the host does when it refills it.
		Pickup->UpdateVisuals();
	}
	TInlineComponentArray<UActorComponent*> Components(Pickup);
	for (UActorComponent* Component : Components)
	{
		if (Component && IsAmbientComponent(Component))
		{
			if (bCollected)
			{
				Component->Deactivate();
			}
			else
			{
				Component->Activate(/*bReset*/ true);
			}
		}
	}
}

void FPSRCore::SetScannerCollected(UWorld* World, const FGuid& PickupGuid, bool bCollected)
{
	AFGScannableSubsystem* Scannable = World && PickupGuid.IsValid() ? AFGScannableSubsystem::Get(World) : nullptr;
	if (!Scannable)
	{
		return;
	}
	if (bCollected)
	{
		Scannable->mDestroyedPickups.Add(PickupGuid);
	}
	else
	{
		Scannable->mDestroyedPickups.Remove(PickupGuid);
	}
}

void FPSRCore::SetScannerCollected(UWorld* World, const AFGItemPickup* Pickup, bool bCollected)
{
	SetScannerCollected(World, Pickup->GetItemPickupGuid(), bCollected);
}

int32 FPSRCore::NumRestoredFromSave()
{
	return GRestoredFromSave;
}

bool FPSRCore::ConsumeLastPickedItems(const AFGItemPickup* Pickup, FInventoryStack& OutItems)
{
	if (GPickingUp.Get() != Pickup)
	{
		return false;
	}
	OutItems = GPickingUpItems;
	GPickingUp.Reset();
	return OutItems.HasItems();
}

void FPSRCore::StripDestroyedSlugs(UFGSaveSession* Session, ULevel* Level, bool bIncludePersistentLists)
{
	UWorld* World = Level ? Level->GetWorld() : nullptr;
	if (!Session || !World)
	{
		return;
	}

	// The actors are still alive at this point: the game is about to destroy everything on these lists.
	auto StripList = [World](TArray<FObjectReferenceDisc>& List, bool bNameFilter)
	{
		return List.RemoveAll([World, bNameFilter](const FObjectReferenceDisc& Ref)
		{
			if (bNameFilter && !Ref.PathName.Contains(TEXT("Crystal")))
			{
				return false; // cheap filter for the potentially huge legacy list
			}
			const AFGItemPickup* Pickup = Cast<AFGItemPickup>(Ref.Resolve(World));
			return Pickup && IsPowerSlug(Pickup);
		});
	};

	int32 Removed = 0;
	if (TUniquePtr<FPerStreamingLevelSaveData>* LevelData = Session->mPerLevelDataMap.Find(UFGSaveSession::GetSaveLevelName(Level)))
	{
		if (LevelData->IsValid())
		{
			Removed += StripList((*LevelData)->DestroyedActors, false);
		}
	}
	if (bIncludePersistentLists)
	{
		Removed += StripList(Session->mPersistentAndRuntimeData.DestroyedActors, false);
		for (auto& LevelAndList : Session->mPersistentAndRuntimeData.LevelToDestroyedActorsMap)
		{
			Removed += StripList(LevelAndList.Value, false);
		}
	}
	Removed += StripList(Session->mUnresolvedWorldSaveData.DestroyedActors, true);

	if (Removed > 0)
	{
		GRestoredFromSave += Removed;
		UE_LOG(LogPowerSlugRegrowth, Log, TEXT("Level %s: %d collected power slugs brought back (%d so far this session)"),
			*UFGSaveSession::GetSaveLevelName(Level), Removed, GRestoredFromSave);
	}
}

void FPSRCore::InstallHooks()
{
	// Handlers are defined outside the macros: commas inside template arguments would break macro parsing.

	// A level streams in and the save system is about to destroy what was destroyed before: spare the power slugs.
	auto BeforeLoadDestroyActors = [](auto& Scope, UFGSaveSession* Self, ULevel* Level)
	{
		StripDestroyedSlugs(Self, Level, Level && Level->IsPersistentLevel());
	};
	SUBSCRIBE_METHOD(UFGSaveSession::LoadDestroyActors, BeforeLoadDestroyActors);

	// Older saves keep destroyed actors in a separate "unresolved" list that is applied here.
	auto BeforeResolveLegacy = [](auto& Scope, UFGSaveSession* Self, ULevel* Level)
	{
		StripDestroyedSlugs(Self, Level, false);
	};
	SUBSCRIBE_METHOD(UFGSaveSession::TryResolveLegacyDestroyedActors, BeforeResolveLegacy);

	// A player collects something. If it's a power slug, keep the actor so it can grow back.
	auto BeforePickUp = [](auto& Scope, AFGItemPickup* Self, AFGCharacterPlayer* ByCharacter)
	{
		if (IsPowerSlug(Self))
		{
			KeepOnPickup(Self);
			GPickingUp = Self;
			GPickingUpItems = Self->GetPickupItems();
		}
	};
	SUBSCRIBE_METHOD(AFGItemPickup::PickUpByCharacter, BeforePickUp);

	auto AfterPickUp = [](AFGItemPickup* Self, AFGCharacterPlayer* ByCharacter)
	{
		if (!IsValid(Self) || !IsPowerSlug(Self) || !Self->IsPickedUp())
		{
			return;
		}
		if (Self->HasAuthority())
		{
			// The game normally deletes a collected slug, so it never tells players it's empty. We keep it, so wake it
			// up on the network: players who joined must hear it was collected, or they never see it grow back.
			Self->FlushNetDormancy();
			Self->ForceNetUpdate();
		}
		SetCollectedLook(Self, true);
		UWorld* World = Self->GetWorld();
		USubsystemActorManager* Manager = World ? World->GetSubsystem<USubsystemActorManager>() : nullptr;
		if (APSRSubsystem* Subsystem = Manager ? Manager->GetSubsystemActor<APSRSubsystem>() : nullptr)
		{
			Subsystem->OnSlugCollected(Self);
		}
	};
	SUBSCRIBE_METHOD_AFTER(AFGItemPickup::PickUpByCharacter, AfterPickUp);

	UE_LOG(LogPowerSlugRegrowth, Log, TEXT("Power slug hooks installed"));
}
