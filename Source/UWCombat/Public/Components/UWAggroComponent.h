// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWAggroComponent.generated.h"

/**
 * Maintains a threat/aggro table for AI-controlled actors.
 * Tracks threat per source actor, decays over time, and provides the
 * highest-threat target for AI decision-making.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWCOMBAT_API UUWAggroComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWAggroComponent();

	/** Threat decay rate per second applied to all entries each tick */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Aggro", meta = (ClampMin = "0.0"))
	float ThreatDecayRate = 5.0f;

	/** Maximum distance from owner before a threat entry is discarded */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Aggro", meta = (ClampMin = "0.0"))
	float AggroRadius = 2000.0f;

	/** If owner has this tag active, the taunt source overrides normal threat selection */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Aggro")
	FGameplayTag TauntTag;

	/** Add (or accumulate) threat from a source actor */
	UFUNCTION(BlueprintCallable, Category = "UW|Aggro")
	void AddThreat(AActor* Source, float Amount);

	/** Returns the actor with the highest accumulated threat, or the taunt target */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Aggro")
	AActor* GetHighestThreatTarget() const;

	/** Remove all entries from the threat table */
	UFUNCTION(BlueprintCallable, Category = "UW|Aggro")
	void ClearThreatTable();

	/** Get the current threat value for a specific actor (0 if not in table) */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Aggro")
	float GetThreatForActor(AActor* Source) const;

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Maps source actors to their accumulated threat values.
	 *  Uses TWeakObjectPtr so entries become invalid when actors are destroyed.
	 *  Stale entries are cleaned up during TickComponent. */
	TMap<TWeakObjectPtr<AActor>, float> ThreatTable;

	/** Actor that forced aggro via taunt (set externally or through gameplay ability) */
	TWeakObjectPtr<AActor> TauntSource;
};
