// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "UWCreatorGameMode.generated.h"

/**
 * Creator-focused game mode with free camera, no damage, god mode.
 * On BeginPlay: logs creator mode activation and fires blueprint event.
 * Subsystem wiring (UWCreatorSubsystem, HTTP server) connected in later tasks.
 */
UCLASS(Blueprintable)
class UEWORLDSGAMEPLAY_API AUWCreatorGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AUWCreatorGameMode();

	// ===== Grid Settings =====

	/** Grid snap distance in world units */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Creator|Grid")
	float GridSize = 100.0f;

	/** Rotation snap granularity in degrees */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Creator|Grid")
	float RotationSnap = 15.0f;

	/** Scale snap granularity */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Creator|Grid")
	float ScaleSnap = 0.25f;

	/** Whether grid snapping is enabled */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Creator|Grid")
	bool bEnableGridSnapping = false;

	// ===== HTTP Server =====

	/** Port for the creator HTTP server */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Creator|Server")
	int32 HttpServerPort = 8080;

	/** Auto-start the HTTP server on BeginPlay */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Creator|Server")
	bool bAutoStartServer = true;

	// ===== Snapping =====

	/** Snap a location to the grid */
	UFUNCTION(BlueprintCallable, Category = "UW Creator|Grid")
	FVector SnapToGrid(FVector Location) const;

	/** Snap a rotation to the rotation snap granularity */
	UFUNCTION(BlueprintCallable, Category = "UW Creator|Grid")
	FRotator SnapRotation(FRotator Rotation) const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Blueprint hook for UI setup when creator mode starts */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Creator|Events", meta = (DisplayName = "On Creator Mode Started"))
	void K2_OnCreatorModeStarted();

	/** Blueprint hook for actor selection in creator mode */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Creator|Events", meta = (DisplayName = "On Actor Selected"))
	void K2_OnActorSelected(AActor* SelectedActor);
};
