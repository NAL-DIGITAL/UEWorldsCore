// Copyright NALWorlds Team. All Rights Reserved.

#include "Cooking/UWCookingStationPrimitive.h"

#include "Cooking/UWCookingRecipeLibrary.h"
#include "Inventory/UWInventoryComponent.h"
#include "Inventory/UWInventoryTypes.h"
#include "Inventory/UWItem.h"
#include "Net/UnrealNetwork.h"

AUWCookingStationPrimitive::AUWCookingStationPrimitive()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = true;
}

void AUWCookingStationPrimitive::BeginPlay()
{
	Super::BeginPlay();
}

void AUWCookingStationPrimitive::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AUWCookingStationPrimitive, CurrentBatch);
	DOREPLIFETIME(AUWCookingStationPrimitive, InsertedIngredients);
}

// ========================================================================
// Inventory helpers
// ========================================================================

bool AUWCookingStationPrimitive::ConsumeItemFromPlayer(AActor* Player, FName ItemID)
{
	if (!IsValid(Player) || ItemID.IsNone())
	{
		return false;
	}

	UUWInventoryComponent* Inventory = Player->FindComponentByClass<UUWInventoryComponent>();
	if (!Inventory)
	{
		// Player has no inventory — accept the insertion anyway (e.g. AI Editor / Lua test).
		return true;
	}

	const TArray<FUWInventorySlot>& Slots = Inventory->GetSlots();
	for (int32 i = 0; i < Slots.Num(); ++i)
	{
		const FUWInventorySlot& Slot = Slots[i];
		if (Slot.ItemStack.IsValid() && Slot.ItemStack.Item && Slot.ItemStack.Item->ItemID == ItemID)
		{
			return Inventory->RemoveItemFromSlot(i, 1);
		}
	}
	return false;
}

bool AUWCookingStationPrimitive::GrantItemToPlayer(AActor* Player, FName ItemID, int32 Count, const TSoftObjectPtr<UUWItem>& OptionalAsset)
{
	if (!IsValid(Player) || ItemID.IsNone() || Count <= 0)
	{
		return false;
	}

	UUWInventoryComponent* Inventory = Player->FindComponentByClass<UUWInventoryComponent>();
	if (!Inventory)
	{
		return false;
	}

	// Resolve the item asset. Prefer a directly-set soft pointer; otherwise scan
	// the player's existing inventory for a slot already holding the same ItemID
	// so we get back a reference to the canonical UUWItem.
	UUWItem* ResolvedItem = OptionalAsset.LoadSynchronous();
	if (!ResolvedItem)
	{
		const TArray<FUWInventorySlot>& Slots = Inventory->GetSlots();
		for (const FUWInventorySlot& Slot : Slots)
		{
			if (Slot.ItemStack.IsValid() && Slot.ItemStack.Item && Slot.ItemStack.Item->ItemID == ItemID)
			{
				ResolvedItem = Slot.ItemStack.Item;
				break;
			}
		}
	}

	if (!ResolvedItem)
	{
		return false;
	}

	return Inventory->AddItem(ResolvedItem, Count);
}

// ========================================================================
// Operations
// ========================================================================

bool AUWCookingStationPrimitive::InsertIngredient(AActor* Player, FName ItemID)
{
	if (ItemID.IsNone())
	{
		return false;
	}
	if (CurrentBatch.bIsCooking)
	{
		return false;
	}
	if (InsertedIngredients.Num() >= MaxIngredientSlots)
	{
		return false;
	}

	// Pop from player inventory; failure means the player doesn't have it.
	if (IsValid(Player) && !ConsumeItemFromPlayer(Player, ItemID))
	{
		return false;
	}

	InsertedIngredients.Add(ItemID);
	OnIngredientInserted.Broadcast(this, Player, ItemID);
	return true;
}

bool AUWCookingStationPrimitive::ResolveActiveRecipe(FUWCookingRecipe& OutRecipe) const
{
	if (!RecipeLibrary)
	{
		return false;
	}
	if (CurrentBatch.ActiveRecipeID.IsNone())
	{
		return false;
	}
	return RecipeLibrary->GetRecipeByID(CurrentBatch.ActiveRecipeID, OutRecipe);
}

bool AUWCookingStationPrimitive::StartCooking()
{
	if (CurrentBatch.bIsCooking)
	{
		return false;
	}
	if (!RecipeLibrary || InsertedIngredients.Num() == 0)
	{
		return false;
	}

	FUWCookingRecipe Recipe;
	const bool bMatched = RecipeLibrary->FindRecipeByIngredients(
		InsertedIngredients, StationLevel, HeatType, Recipe);

	if (!bMatched)
	{
		// Bad combo — fail immediately.
		FinishCooking(EUWCookingResult::Failed, NAME_None);
		return false;
	}

	CurrentBatch.ActiveRecipeID = Recipe.RecipeID;
	CurrentBatch.StationLevel = StationLevel;
	CurrentBatch.bIsCooking = true;
	CurrentBatch.CookProgress = 0.0f;
	CurrentBatch.CurrentHeat = HeatType.IsNone() ? 0.5f : 1.0f;
	SetActorTickEnabled(true);

	OnCookingStarted.Broadcast(this, Recipe.RecipeID);
	return true;
}

void AUWCookingStationPrimitive::Cancel(AActor* Player)
{
	if (!CurrentBatch.bIsCooking && InsertedIngredients.Num() == 0)
	{
		return;
	}

	// Return inserted ingredients to the cancelling player (if any inventory is reachable).
	if (IsValid(Player))
	{
		for (const FName& ItemID : InsertedIngredients)
		{
			GrantItemToPlayer(Player, ItemID, 1, nullptr);
		}
	}

	InsertedIngredients.Reset();
	CurrentBatch.bIsCooking = false;
	CurrentBatch.CookProgress = 0.0f;
	CurrentBatch.ActiveRecipeID = NAME_None;
	CurrentBatch.CurrentHeat = 0.0f;
	SetActorTickEnabled(false);
}

void AUWCookingStationPrimitive::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!CurrentBatch.bIsCooking)
	{
		return;
	}

	FUWCookingRecipe Recipe;
	if (!ResolveActiveRecipe(Recipe))
	{
		FinishCooking(EUWCookingResult::Failed, NAME_None);
		return;
	}

	const float CookTime = FMath::Max(0.01f, Recipe.CookTime);
	CurrentBatch.CookProgress += DeltaSeconds / CookTime;

	OnCookingProgress.Broadcast(this, FMath::Clamp(CurrentBatch.CookProgress, 0.0f, 1.0f));

	if (CurrentBatch.CookProgress >= Recipe.BurnMultiplier)
	{
		FinishCooking(EUWCookingResult::Burned, Recipe.ResultItemID);
	}
	// At progress 1.0 we hold — the player must explicitly CollectResult().
	// If they ignore it past BurnMultiplier above, the food burns.
}

bool AUWCookingStationPrimitive::IsResultReady() const
{
	return CurrentBatch.bIsCooking && CurrentBatch.CookProgress >= 1.0f;
}

EUWCookingResult AUWCookingStationPrimitive::PeekResult() const
{
	if (!CurrentBatch.bIsCooking)
	{
		return EUWCookingResult::Failed;
	}

	FUWCookingRecipe Recipe;
	if (!ResolveActiveRecipe(Recipe))
	{
		return EUWCookingResult::Failed;
	}
	if (CurrentBatch.CookProgress >= Recipe.BurnMultiplier)
	{
		return EUWCookingResult::Burned;
	}
	if (CurrentBatch.CookProgress >= 1.0f)
	{
		return EUWCookingResult::Success;
	}
	return EUWCookingResult::Pending;
}

EUWCookingResult AUWCookingStationPrimitive::CollectResult(AActor* Player)
{
	if (!CurrentBatch.bIsCooking)
	{
		return EUWCookingResult::Failed;
	}

	FUWCookingRecipe Recipe;
	if (!ResolveActiveRecipe(Recipe))
	{
		FinishCooking(EUWCookingResult::Failed, NAME_None);
		return EUWCookingResult::Failed;
	}

	if (CurrentBatch.CookProgress < 1.0f)
	{
		// Not ready yet.
		return EUWCookingResult::Pending;
	}

	const bool bBurned = CurrentBatch.CookProgress >= Recipe.BurnMultiplier;
	const EUWCookingResult Outcome = bBurned ? EUWCookingResult::Burned : EUWCookingResult::Success;

	if (Outcome == EUWCookingResult::Success && IsValid(Player))
	{
		GrantItemToPlayer(Player, Recipe.ResultItemID, Recipe.ResultCount, Recipe.ResultItem);
	}

	FinishCooking(Outcome, bBurned ? NAME_None : Recipe.ResultItemID);
	return Outcome;
}

void AUWCookingStationPrimitive::FinishCooking(EUWCookingResult Result, FName ResultItemID)
{
	InsertedIngredients.Reset();
	CurrentBatch.bIsCooking = false;
	CurrentBatch.CookProgress = 0.0f;
	CurrentBatch.ActiveRecipeID = NAME_None;
	CurrentBatch.CurrentHeat = 0.0f;
	SetActorTickEnabled(false);

	OnCookingCompleted.Broadcast(this, Result, ResultItemID);

	// Broadcast a signal so connected primitives (Counter, Door, Pickup spawner, etc.)
	// can react to a cooked dish.
	FUWSignalPayload Payload;
	Payload.SignalName = TEXT("OnCooked");
	Payload.bBoolValue = (Result == EUWCookingResult::Success);
	Payload.Value = static_cast<float>(Result);
	Payload.CustomStrings.Add(TEXT("ResultItemID"), ResultItemID.ToString());
	SendSignal(TEXT("OnCooked"), Payload);
}

// ========================================================================
// Signal handling
// ========================================================================

void AUWCookingStationPrimitive::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == TEXT("Insert"))
	{
		const FString* ItemIDStr = Payload.CustomStrings.Find(TEXT("ItemID"));
		if (ItemIDStr && !ItemIDStr->IsEmpty())
		{
			InsertIngredient(Payload.RelatedActor, FName(**ItemIDStr));
		}
	}
	else if (SignalName == TEXT("StartCooking"))
	{
		StartCooking();
	}
	else if (SignalName == TEXT("Cancel"))
	{
		Cancel(Payload.RelatedActor);
	}
	else if (SignalName == TEXT("Collect"))
	{
		CollectResult(Payload.RelatedActor);
	}
}
