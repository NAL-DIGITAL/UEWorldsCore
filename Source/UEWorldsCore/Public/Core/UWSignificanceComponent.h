// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UWSignificanceComponent.generated.h"

/**
 * LOD level for significance-based optimization.
 */
UENUM(BlueprintType)
enum class EUWSignificanceLevel : uint8
{
	/** Actor is in direct view, close range — full detail */
	Highest,
	/** Actor is visible but at medium range — reduced detail */
	Medium,
	/** Actor is far away or at screen edge — minimal detail */
	Low,
	/** Actor is not visible or beyond relevance — can be disabled */
	Hidden
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSignificanceChanged, EUWSignificanceLevel, NewLevel);

/**
 * Significance component — distance-based LOD for gameplay systems.
 * Inspired by ActionRoguelike's RogueSignificanceComponent.
 *
 * Attach to actors that should adapt their behavior based on distance to camera:
 * - NPCs: reduce AI tick frequency, disable animations, hide meshes
 * - Primitives: reduce signal checking frequency
 * - Particles: reduce emission rates
 *
 * Evaluates distance to the nearest player camera each frame (via aggregate tick)
 * and broadcasts significance level changes.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UEWORLDSCORE_API UUWSignificanceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWSignificanceComponent();

	/** Distance thresholds for significance levels (in UE units). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Significance")
	float HighToMediumDistance = 3000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Significance")
	float MediumToLowDistance = 8000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Significance")
	float LowToHiddenDistance = 15000.0f;

	/** How often to re-evaluate significance (seconds). Lower = more responsive, higher = cheaper. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Significance", meta = (ClampMin = "0.05"))
	float EvaluationInterval = 0.25f;

	/** Get current significance level. */
	UFUNCTION(BlueprintPure, Category = "UW|Significance")
	EUWSignificanceLevel GetSignificanceLevel() const { return CurrentLevel; }

	/** Get distance to nearest camera. */
	UFUNCTION(BlueprintPure, Category = "UW|Significance")
	float GetDistanceToCamera() const { return DistanceToCamera; }

	/** Force re-evaluation now. */
	UFUNCTION(BlueprintCallable, Category = "UW|Significance")
	void ForceEvaluate();

	/** Event fired when significance level changes. */
	UPROPERTY(BlueprintAssignable, Category = "UW|Significance")
	FOnSignificanceChanged OnSignificanceChanged;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	EUWSignificanceLevel CurrentLevel = EUWSignificanceLevel::Highest;
	float DistanceToCamera = 0.0f;
	float TimeSinceLastEval = 0.0f;

	EUWSignificanceLevel CalculateSignificance(float Distance) const;
};
