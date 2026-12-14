// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DungeonGenerator.h"
#include "GameplayTagContainer.h"
#include "UWDungeonGenerator.generated.h"

class UUWContentPool;
class UUWPacingCurve;
class URoomData;

/**
 * AUWDungeonGenerator -- ProceduralDungeon generator with pacing-aware room selection.
 *
 * Uses UUWContentPool (tagged room entries) + UUWPacingCurve to select rooms
 * whose intensity matches desired pacing at each generation step.
 * Content entries should reference URoomData assets and use IntensityScore.
 *
 * Requires "ProceduralDungeon" in UWAI.Build.cs PrivateDependencyModuleNames.
 */
UCLASS(Blueprintable, meta = (DisplayName = "UW Dungeon Generator"))
class UWAI_API AUWDungeonGenerator : public ADungeonGenerator
{
	GENERATED_BODY()

public:
	AUWDungeonGenerator();

	/** Content pool of room data entries, tagged by theme/difficulty/size. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Dungeon")
	TObjectPtr<UUWContentPool> RoomPool;

	/** Pacing curve controlling difficulty/intensity progression. Optional. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Dungeon")
	TObjectPtr<UUWPacingCurve> PacingCurve;

	/** Target number of rooms for the dungeon. Used to calculate progress [0,1]. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Dungeon", meta = (ClampMin = "3"))
	int32 TargetRoomCount = 15;

	/** Tags required on all room entries (all must match). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Dungeon")
	FGameplayTagContainer RequiredRoomTags;

	/** Tags to exclude from room selection (none must match). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Dungeon")
	FGameplayTagContainer ExcludeRoomTags;

	/** Minimum number of rooms for a dungeon to be considered valid. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Dungeon", meta = (ClampMin = "1"))
	int32 MinValidRoomCount = 3;

protected:
	// -- ADungeonGenerator overrides --
	virtual URoomData* ChooseFirstRoomData_Implementation(FRoomTransform& Transform) override;
	virtual URoomData* ChooseNextRoomData_Implementation(const URoomData* CurrentRoom,
		const TScriptInterface<IReadOnlyRoom>& CurrentRoomInstance,
		const FDoorDef& DoorData, int& DoorIndex) override;
	virtual bool ContinueToAddRoom_Implementation() override;
	virtual bool IsValidDungeon_Implementation() override;

	// -- ADungeonGeneratorBase overrides --
	virtual void OnPreGeneration_Implementation() override;

private:
	/**
	 * Select a room from the pool using pacing curve (if available) or random fallback.
	 * @param Progress Normalized generation progress [0,1].
	 * @return URoomData asset, or nullptr if no valid room could be resolved.
	 */
	URoomData* SelectRoom(float Progress);

	/** Current room count, incremented as rooms are placed. Reset on each generation. */
	int32 CurrentRoomCount = 0;
};
