// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "UWMatchFlowConfig.generated.h"

UENUM(BlueprintType)
enum class EUWMatchPhase : uint8
{
	Lobby,
	Warmup,
	InProgress,
	RoundEnd,
	PostMatch
};

/**
 * Data asset defining match flow parameters: durations, round counts, and auto-start settings.
 */
UCLASS(BlueprintType)
class UEWORLDSGAMEPLAY_API UUWMatchFlowConfig : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** How long the warmup phase lasts (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Match")
	float WarmupDuration = 10.0f;

	/** Duration of each round (seconds). 0 = no time limit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Match")
	float RoundDuration = 300.0f;

	/** Maximum number of rounds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Match")
	int32 MaxRounds = 1;

	/** Score limit to end a round early. 0 = no score limit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Match")
	int32 ScoreLimit = 0;

	/** How long the post-match phase lasts before returning to lobby (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Match")
	float PostMatchDuration = 15.0f;

	/** If true, automatically start the match when MinPlayersToStart is reached. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Match")
	bool bAutoStartOnMinPlayers = true;

	/** Minimum players required to auto-start the match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Match")
	int32 MinPlayersToStart = 2;
};
