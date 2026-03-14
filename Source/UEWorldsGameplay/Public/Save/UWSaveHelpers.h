// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Save/UWSaveTypes.h"
#include "Inventory/UWInventoryComponent.h"
#include "Quest/UWQuestComponent.h"
#include "UWSaveHelpers.generated.h"

class AUWCharacter;

/**
 * Blueprint function library for save/load operations.
 * Provides serialization helpers for gameplay objects.
 */
UCLASS()
class UEWORLDSGAMEPLAY_API UUWSaveHelpers : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// --- Character Serialization ---

	/** Save character data to struct */
	UFUNCTION(BlueprintCallable, Category = "UW|Save")
	static FUWSavedCharacter SaveCharacterData(AUWCharacter* Character);

	/** Load character data from struct */
	UFUNCTION(BlueprintCallable, Category = "UW|Save")
	static bool LoadCharacterData(AUWCharacter* Character, const FUWSavedCharacter& SavedData);

	// --- Inventory Serialization ---

	/** Save inventory to struct */
	UFUNCTION(BlueprintCallable, Category = "UW|Save")
	static FUWSavedInventory SaveInventoryData(UUWInventoryComponent* Inventory);

	/** Load inventory from struct */
	UFUNCTION(BlueprintCallable, Category = "UW|Save")
	static bool LoadInventoryData(UUWInventoryComponent* Inventory, const FUWSavedInventory& SavedData);

	// --- Quest Serialization ---

	/** Save quest data to struct */
	UFUNCTION(BlueprintCallable, Category = "UW|Save")
	static FUWSavedQuestData SaveQuestData(UUWQuestComponent* QuestComponent);

	/** Load quest data from struct */
	UFUNCTION(BlueprintCallable, Category = "UW|Save")
	static bool LoadQuestData(UUWQuestComponent* QuestComponent, const FUWSavedQuestData& SavedData);
};
