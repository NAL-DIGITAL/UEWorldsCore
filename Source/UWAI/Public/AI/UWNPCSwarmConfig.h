// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "UWNPCTypes.h"
#include "UWNPCSwarmConfig.generated.h"

/**
 * UWNPCSwarmConfig — defines how an NPC participates in group coordination.
 *
 * Two base models:
 * - Peer: equals using Boids emergent behavior (bird flocks, zombie hordes)
 * - Leader: top-down coordination with role assignment (wolf packs, guard squads)
 *
 * NPCs with matching GroupTags can form groups together.
 * Solitary NPCs never join groups.
 */
UCLASS(BlueprintType)
class UWAI_API UUWNPCSwarmConfig : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Group coordination strategy */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Group")
	EUWGroupStrategy GroupStrategy = EUWGroupStrategy::Solitary;

	/** Whether this NPC can become a group leader (Leader groups only) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Group")
	bool bLeaderEligible = false;

	/** NPCs with matching GroupTags can form groups together */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Group")
	FGameplayTagContainer GroupTags;

	/** Movement formation shape */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Group")
	EUWFormationType FormationType = EUWFormationType::None;

	/** Maximum members in a group of this type */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Group", meta = (ClampMin = "1", ClampMax = "50"))
	int32 MaxGroupSize = 8;
};
