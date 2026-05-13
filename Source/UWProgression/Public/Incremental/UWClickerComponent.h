// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UWClickerComponent.generated.h"

class UUWIncrementalSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnClickerClicked, FName, GeneratorID);

/**
 * Player-side component that turns user input into manual production clicks
 * against UUWIncrementalSubsystem.
 *
 * Attach to a player Pawn or PlayerController. Call OnClick() from a button
 * press / touch / Lua script. ClickPowerMultiplier scales the credit awarded.
 * Setting bAutoClickerEnabled fires OnClick() automatically at AutoClickerRate
 * — useful for prestige rewards that grant idle automation.
 */
UCLASS(ClassGroup = (UW), meta = (BlueprintSpawnableComponent))
class UWPROGRESSION_API UUWClickerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWClickerComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/**
	 * Register a manual click against `GeneratorID`. The subsystem credits the
	 * configured production amount scaled by ClickPowerMultiplier. Returns true
	 * when the click was accepted (i.e. cooldown elapsed and generator known).
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Incremental|Clicker")
	bool OnClick(FName GeneratorID);

	/** Set the auto-clicker target. Empty FName disables auto-clicking even when bAutoClickerEnabled is true. */
	UFUNCTION(BlueprintCallable, Category = "UW|Incremental|Clicker")
	void SetAutoClickerTarget(FName GeneratorID) { AutoClickerTarget = GeneratorID; }

	/** Multiplier applied to the production amount each click credits. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental|Clicker", meta = (ClampMin = "0.0"))
	double ClickPowerMultiplier = 1.0;

	/** Master toggle for auto-clicking. Auto-clicker also requires AutoClickerTarget. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental|Clicker")
	bool bAutoClickerEnabled = false;

	/** Clicks per second the auto-clicker fires when enabled. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental|Clicker", meta = (ClampMin = "0.01"))
	float AutoClickerRate = 1.0f;

	/** Generator the auto-clicker targets. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental|Clicker")
	FName AutoClickerTarget;

	UPROPERTY(BlueprintAssignable, Category = "UW|Incremental|Clicker")
	FUWOnClickerClicked OnClicked;

protected:
	/** Resolve the subsystem lazily — Pawn->GameInstance traversal only works after BeginPlay. */
	UUWIncrementalSubsystem* GetSubsystem() const;

	/** Cache for the resolved subsystem, refreshed if it goes stale. */
	UPROPERTY(Transient)
	mutable TWeakObjectPtr<UUWIncrementalSubsystem> CachedSubsystem;

	/** Auto-clicker accumulator (seconds since last fire). */
	float AutoClickerAccumulator = 0.0f;
};
