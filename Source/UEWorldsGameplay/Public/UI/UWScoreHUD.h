// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "UWScoreHUD.generated.h"

class AUWPlayerState;
class AUWGameStateBase;

/**
 * UWScoreHUD - Simple HUD for displaying scores in deathmatch.
 */
UCLASS()
class UEWORLDSGAMEPLAY_API AUWScoreHUD : public AHUD
{
	GENERATED_BODY()

public:
	AUWScoreHUD();

	virtual void DrawHUD() override;

protected:
	/** Draw player's own stats */
	void DrawPlayerStats();

	/** Draw scoreboard (top players) */
	void DrawScoreboard();

	/** Draw match info (time, state) */
	void DrawMatchInfo();

	/** Draw team scores */
	void DrawTeamScores();

	/** Font for HUD text */
	UPROPERTY()
	UFont* HUDFont;

	/** Show full scoreboard? */
	UPROPERTY(BlueprintReadWrite, Category = "UW|HUD")
	bool bShowScoreboard = false;

	/** Number of players to show on scoreboard */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|HUD")
	int32 MaxScoreboardEntries = 10;
};
