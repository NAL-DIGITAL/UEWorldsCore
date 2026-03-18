// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UWDarknessDetectionComponent.generated.h"

class ULightComponent;
class UUWSanityComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWDarknessChangedDelegate, bool, bIsDark, float, LightLevel);

/**
 * UUWDarknessDetectionComponent - Detects ambient light level around the owner actor.
 * Performs periodic traces and light overlap checks to compute a 0-1 light level.
 * When light level falls below DarknessThreshold, automatically sets bIsInDarkness
 * on any UUWSanityComponent attached to the same owner.
 */
UCLASS(ClassGroup = (UW), meta = (BlueprintSpawnableComponent))
class UWGAMEPLAY_API UUWDarknessDetectionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWDarknessDetectionComponent();

	// ========== Configuration ==========

	/** How often (in seconds) to update the light level */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Darkness", meta = (ClampMin = "0.05"))
	float UpdateInterval = 0.25f;

	/** Light level below which the owner is considered "in darkness" (0-1) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Darkness", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DarknessThreshold = 0.3f;

	/** Number of hemispherical trace directions for sky/obstruction checks */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Darkness", meta = (ClampMin = "1", ClampMax = "32"))
	int32 NumTraceDirections = 8;

	/** Maximum distance to detect nearby light sources */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Darkness", meta = (ClampMin = "100.0"))
	float TraceDistance = 2000.0f;

	/** Distance for sky visibility traces */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Darkness", meta = (ClampMin = "1000.0"))
	float SkyTraceDistance = 10000.0f;

	// ========== State ==========

	/** Current computed light level (0 = pitch black, 1 = full light) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Darkness")
	float CurrentLightLevel = 1.0f;

	/** Whether the owner is currently considered to be in darkness */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Darkness")
	bool bIsInDarkness = false;

	// ========== Events ==========

	/** Fired when the darkness state changes */
	UPROPERTY(BlueprintAssignable, Category = "UW|Darkness|Events")
	FUWDarknessChangedDelegate OnDarknessChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Timer handle for periodic light level updates */
	FTimerHandle UpdateTimerHandle;

	/** Main update function — computes light level from environment */
	void UpdateLightLevel();

	/** Calculate light contribution from a single light component */
	float CalculateLightContribution(const ULightComponent* Light) const;

	/** Check sky visibility by tracing upward */
	float CheckSkyVisibility() const;
};
