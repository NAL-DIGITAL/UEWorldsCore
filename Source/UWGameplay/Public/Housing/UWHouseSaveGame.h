// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Housing/UWHousingTypes.h"
#include "UWHouseSaveGame.generated.h"

/**
 * Save game object for persisting a single player's house data.
 * Each player gets their own save slot ("UWHouse_<PlayerID>").
 *
 * Contains the full FUWHouseData: metadata + serialized world document JSON.
 */
UCLASS()
class UWGAMEPLAY_API UUWHouseSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	/** Complete house data including metadata and world document payload. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "UW Housing|Save")
	FUWHouseData HouseData;
};
