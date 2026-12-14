// Copyright NALWorlds Team. All Rights Reserved.

#include "MOBA/UWMOBASubsystem.h"
#include "MOBA/UWLanePath.h"
#include "MOBA/UWWardVolume.h"
#include "MOBA/UWMinion.h"

#include "Core/UWGameplayMessageSubsystem.h"
#include "Core/UWMOBAGameplayTags.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"

// We do not include UWAttackManagerSubsystem.h or UWInfluenceMapSubsystem.h
// here — those live in UWAI which UWGameplay accesses only privately and via
// .cpp (not public headers).  Lookups are by class name to keep the subsystem
// self-contained at the public-header layer.

void UUWMOBASubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
}

void UUWMOBASubsystem::Deinitialize()
{
	LanePaths.Reset();
	ActiveWards.Reset();
	ActiveBuffs.Reset();
	Super::Deinitialize();
}

void UUWMOBASubsystem::RegisterLane(AUWLanePath* Lane)
{
	if (Lane)
	{
		LanePaths.AddUnique(Lane);
	}
}

void UUWMOBASubsystem::RegisterWard(AUWWardVolume* Ward)
{
	if (!Ward)
	{
		return;
	}

	ActiveWards.AddUnique(Ward);

	// Auto-clean stale weak entries opportunistically.
	ActiveWards.RemoveAll([](const TWeakObjectPtr<AUWWardVolume>& W) { return !W.IsValid(); });
}

void UUWMOBASubsystem::UnregisterWard(AUWWardVolume* Ward)
{
	if (!Ward)
	{
		return;
	}

	ActiveWards.RemoveAll([Ward](const TWeakObjectPtr<AUWWardVolume>& W)
	{
		return !W.IsValid() || W.Get() == Ward;
	});
}

TArray<AActor*> UUWMOBASubsystem::GetVisibleActorsForTeam(int32 TeamID) const
{
	TArray<AActor*> Result;

	// Aggregate ward coverage.
	for (const TWeakObjectPtr<AUWWardVolume>& WardPtr : ActiveWards)
	{
		AUWWardVolume* Ward = WardPtr.Get();
		if (!Ward) continue;
		if (Ward->PlacingTeamID != TeamID) continue;

		const TArray<AActor*> Visible = Ward->GetVisibleActors();
		for (AActor* A : Visible)
		{
			Result.AddUnique(A);
		}
	}

	// Hero vision: every Pawn on this team contributes its own DetectionRadius.
	// We treat any Pawn whose owner controller has matching team id as a hero.
	// Future work: add a UWTeamComponent to make this query O(1).
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<APawn> It(World); It; ++It)
		{
			APawn* Pawn = *It;
			if (!Pawn) continue;

			// Read TeamID off AUWMinion when present — heroes are out of scope
			// here (they live in UWCharacter which is not a public dep).
			if (AUWMinion* Minion = Cast<AUWMinion>(Pawn))
			{
				if (Minion->TeamID == TeamID)
				{
					Result.AddUnique(Minion);
				}
			}
		}
	}

	return Result;
}

void UUWMOBASubsystem::StartMatch()
{
	for (const TWeakObjectPtr<AUWLanePath>& LanePtr : LanePaths)
	{
		if (AUWLanePath* Lane = LanePtr.Get())
		{
			Lane->StartSpawning();
		}
	}

	NexusHealth.FindOrAdd(0, 1000);
	NexusHealth.FindOrAdd(1, 1000);

	// Initialise jungle camps: spawn each camp immediately at match start, and
	// schedule a recurring tick that drives the respawn FSM thereafter.
	for (FUWJungleCamp& Camp : JungleCamps)
	{
		Camp.bAlive = false;
		Camp.TimeUntilRespawn = 0.f;
		Camp.LiveActor.Reset();
	}

	if (UWorld* World = GetWorld())
	{
		const float Interval = FMath::Max(JungleTickInterval, 0.1f);
		World->GetTimerManager().SetTimer(
			JungleCampTimerHandle,
			FTimerDelegate::CreateUObject(this, &UUWMOBASubsystem::TickJungleCamps, Interval),
			Interval,
			/*bLoop=*/true);
	}
}

void UUWMOBASubsystem::EndMatch(int32 WinningTeamID)
{
	for (const TWeakObjectPtr<AUWLanePath>& LanePtr : LanePaths)
	{
		if (AUWLanePath* Lane = LanePtr.Get())
		{
			Lane->StopSpawning();
		}
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(JungleCampTimerHandle);

		if (UGameInstance* GI = World->GetGameInstance())
		{
			if (UUWGameplayMessageSubsystem* Bus = GI->GetSubsystem<UUWGameplayMessageSubsystem>())
			{
				FUWGameplayMessage Message;
				Message.Channel = UWTags::MOBA_Event_NexusDestroyed;
				Message.IntValue = WinningTeamID;
				Bus->BroadcastMessage(UWTags::MOBA_Event_NexusDestroyed, Message);
			}
		}
	}
}

const FUWMOBAItem* UUWMOBASubsystem::FindItem(FName ItemID) const
{
	return ItemShop.FindByPredicate([ItemID](const FUWMOBAItem& Item) { return Item.ItemID == ItemID; });
}

bool UUWMOBASubsystem::PurchaseItem(AActor* Buyer, FName ItemID)
{
	if (!Buyer)
	{
		return false;
	}

	const FUWMOBAItem* Item = FindItem(ItemID);
	if (!Item)
	{
		return false;
	}

	return ApplyPurchase(Buyer, *Item);
}

bool UUWMOBASubsystem::ApplyPurchase(AActor* Buyer, const FUWMOBAItem& Item)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	UGameInstance* GI = World->GetGameInstance();
	if (!GI)
	{
		return false;
	}

	// Resolve UUWEconomySubsystem dynamically by class name (lives in UWProgression).
	const TArray<UGameInstanceSubsystem*> Subs = GI->GetSubsystemArrayCopy<UGameInstanceSubsystem>();
	for (UGameInstanceSubsystem* Sub : Subs)
	{
		if (!Sub) continue;
		const UClass* Cls = Sub->GetClass();
		if (!Cls) continue;
		if (Cls->GetName() == TEXT("UWEconomySubsystem"))
		{
			UFunction* RemoveFn = Cls->FindFunctionByName(TEXT("RemoveCurrency"));
			if (RemoveFn)
			{
				struct FParams
				{
					FName CurrencyID;
					int64 Amount;
					uint8 Reason;
					bool bReturnValue;
				};
				FParams Params;
				Params.CurrencyID = Item.CurrencyID;
				Params.Amount = Item.Cost;
				Params.Reason = 1; // 1 = Spend (defensive default)
				Params.bReturnValue = false;
				Sub->ProcessEvent(RemoveFn, &Params);
				if (!Params.bReturnValue)
				{
					return false; // Buyer could not afford.
				}
			}
			break;
		}
	}

	// Stamp the active buffs onto the buyer.
	FGameplayTagContainer& Buffs = ActiveBuffs.FindOrAdd(Buyer);
	Buffs.AppendTags(Item.Effects);

	return true;
}

// ----------------------------------------------------------------------------
// Jungle camps
// ----------------------------------------------------------------------------

void UUWMOBASubsystem::TickJungleCamps(float DeltaTime)
{
	for (FUWJungleCamp& Camp : JungleCamps)
	{
		// If the live actor was destroyed externally without going through
		// NotifyJungleCampDied, reconcile state here.
		if (Camp.bAlive && !Camp.LiveActor.IsValid())
		{
			Camp.bAlive = false;
			Camp.TimeUntilRespawn = FMath::Max(Camp.RespawnSeconds, 1.f);
		}

		if (Camp.bAlive)
		{
			continue;
		}

		Camp.TimeUntilRespawn -= DeltaTime;
		if (Camp.TimeUntilRespawn <= 0.f)
		{
			SpawnJungleCampActor(Camp);
		}
	}
}

void UUWMOBASubsystem::SpawnJungleCampActor(FUWJungleCamp& Camp)
{
	UWorld* World = GetWorld();
	if (!World || !Camp.MinionClass.Get())
	{
		// No class to spawn — stay dead but reset cooldown so we don't churn.
		Camp.TimeUntilRespawn = FMath::Max(Camp.RespawnSeconds, 1.f);
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	AActor* Spawned = World->SpawnActor<AActor>(Camp.MinionClass, Camp.Location, FRotator::ZeroRotator, Params);
	if (!Spawned)
	{
		Camp.TimeUntilRespawn = FMath::Max(Camp.RespawnSeconds, 1.f);
		return;
	}

	Camp.LiveActor = Spawned;
	Camp.bAlive = true;
	Camp.TimeUntilRespawn = 0.f;
}

void UUWMOBASubsystem::NotifyJungleCampDied(AActor* DeadCampActor)
{
	if (!DeadCampActor)
	{
		return;
	}

	for (FUWJungleCamp& Camp : JungleCamps)
	{
		if (Camp.LiveActor.Get() == DeadCampActor)
		{
			Camp.bAlive = false;
			Camp.LiveActor.Reset();
			Camp.TimeUntilRespawn = FMath::Max(Camp.RespawnSeconds, 1.f);
			return;
		}
	}
}

void UUWMOBASubsystem::RegisterMinion(AUWMinion* Minion)
{
	if (!Minion)
	{
		return;
	}

	// Compact while we are here. This is the only call that grows the array, and a minion
	// torn down with the level never runs EndPlay, so without this the registry would keep
	// stale entries for the lifetime of the world.
	LiveMinions.RemoveAll([](const TWeakObjectPtr<AUWMinion>& Entry) { return !Entry.IsValid(); });
	LiveMinions.AddUnique(Minion);
}

void UUWMOBASubsystem::UnregisterMinion(AUWMinion* Minion)
{
	LiveMinions.RemoveAll([Minion](const TWeakObjectPtr<AUWMinion>& Entry)
	{
		return !Entry.IsValid() || Entry.Get() == Minion;
	});
}
