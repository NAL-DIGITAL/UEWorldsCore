// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerStart.h"
#include "GameModes/UWScoreTypes.h"
#include "UWPlayerStart.generated.h"

/**
 * UWPlayerStart - Team-aware spawn point.
 */
UCLASS()
class UEWORLDSGAMEPLAY_API AUWPlayerStart : public APlayerStart
{
	GENERATED_BODY()

public:
	AUWPlayerStart(const FObjectInitializer& ObjectInitializer);

	/** Team that can spawn here (UWTeam::None = any team) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Spawn")
	int32 TeamId = UWTeam::None;

	/** Priority (higher = preferred) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Spawn")
	int32 Priority = 0;

	/** Is this an initial spawn point (for match start)? */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Spawn")
	bool bInitialSpawn = true;

	/** Minimum distance from enemies to use this spawn */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Spawn")
	float MinEnemyDistance = 1000.0f;

	/** Is spawn point currently available? */
	UFUNCTION(BlueprintCallable, Category = "UW|Spawn")
	bool IsAvailable(AController* Player) const;

	/** Get spawn score (higher = better choice) */
	UFUNCTION(BlueprintCallable, Category = "UW|Spawn")
	float GetSpawnScore(AController* Player) const;

protected:
#if WITH_EDITORONLY_DATA
	/** Team color visualization */
	UPROPERTY()
	TObjectPtr<class UBillboardComponent> TeamIcon;
#endif

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};
