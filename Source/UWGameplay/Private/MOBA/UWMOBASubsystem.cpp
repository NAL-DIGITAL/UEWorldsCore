// Copyright NALWorlds Team. All Rights Reserved.

#include "MOBA/UWMOBASubsystem.h"
#include "MOBA/UWLanePath.h"
#include "MOBA/UWWardVolume.h"
#include "MOBA/UWMinion.h"

#include "Core/UWGameplayMessageSubsystem.h"
#include "Core/UWMOBAGameplayTags.h"
#include "Engine/World.h"
#include "EngineUtils.h"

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

	// TODO[STUB:agent] Jungle-camp respawn loop driven by a per-camp timer.
	// Camps live in their own set of actors not yet introduced.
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
