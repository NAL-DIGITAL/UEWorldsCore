// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UWThreatRadiusComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWActorEnteredRadiusDelegate, AActor*, InActor, int32, InLayer);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWActorExitedRadiusDelegate, AActor*, InActor);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWLayerChangedDelegate, AActor*, InActor, int32, OldLayer, int32, NewLayer);

/**
 * Dead by Daylight-style proximity intensity from any threat source.
 * Attach to a threat actor (monster, ghost, stalker) and it will:
 *  - Compute smooth distance-based intensity for nearby players
 *  - Optionally drain sanity proportional to intensity
 *  - Optionally feed the TensionManager with per-player tension
 *  - Fire layer-change events for audio/visual effect tiers
 *
 * Layers are concentric rings: 0 = outside, NumIntensityLayers = innermost.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWGAMEPLAY_API UUWThreatRadiusComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWThreatRadiusComponent();

	// ========== Properties ==========

	/** Maximum detection distance from this threat */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Horror|Threat", meta = (ClampMin = "1.0"))
	float ThreatRadius = 3000.0f;

	/** Number of concentric intensity rings */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Horror|Threat", meta = (ClampMin = "1"))
	int32 NumIntensityLayers = 4;

	/** Distance at which intensity reaches maximum (1.0) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Horror|Threat", meta = (ClampMin = "0.0"))
	float InnerRadius = 200.0f;

	/** Whether proximity to this threat drains player sanity */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Horror|Threat")
	bool bAffectsSanity = true;

	/** Sanity drain multiplier — multiplied by current intensity */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Horror|Threat", meta = (ClampMin = "0.0", EditCondition = "bAffectsSanity"))
	float SanityDrainMultiplier = 2.0f;

	/** Whether to feed tension data to the TensionManagerComponent */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Horror|Threat")
	bool bFeedsTensionManager = true;

	/** Tension fed per second at maximum intensity */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Horror|Threat", meta = (ClampMin = "0.0", EditCondition = "bFeedsTensionManager"))
	float TensionFeedRate = 0.1f;

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW Horror|Events")
	FUWActorEnteredRadiusDelegate OnActorEnteredRadius;

	UPROPERTY(BlueprintAssignable, Category = "UW Horror|Events")
	FUWActorExitedRadiusDelegate OnActorExitedRadius;

	UPROPERTY(BlueprintAssignable, Category = "UW Horror|Events")
	FUWLayerChangedDelegate OnLayerChanged;

	// ========== Functions ==========

	/** Get threat intensity at a world location (0.0 outside, 1.0 at inner radius) */
	UFUNCTION(BlueprintPure, Category = "UW Horror|Threat")
	float GetThreatIntensity(const FVector& InListenerLocation) const;

	/** Get which concentric layer a location falls in (0 = outside, max = innermost) */
	UFUNCTION(BlueprintPure, Category = "UW Horror|Threat")
	int32 GetIntensityLayer(const FVector& InListenerLocation) const;

	/** Get all actors currently within the threat radius */
	UFUNCTION(BlueprintPure, Category = "UW Horror|Threat")
	TArray<AActor*> GetAffectedActors() const;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Cached layer per tracked actor (for detecting layer transitions) */
	TMap<TWeakObjectPtr<AActor>, int32> TrackedActorLayers;

	/** Process a single player pawn — intensity, sanity, tension, layer events */
	void ProcessActor(AActor* InActor, float DeltaTime);

	/** Find the TensionManagerComponent on the GameState (cached) */
	class UUWTensionManagerComponent* GetTensionManager() const;

	/** Cached pointer to TensionManager — lazy-initialized */
	mutable TWeakObjectPtr<class UUWTensionManagerComponent> CachedTensionManager;
	mutable bool bTensionManagerSearched = false;
};
