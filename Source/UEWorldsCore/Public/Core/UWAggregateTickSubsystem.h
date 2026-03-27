// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UWAggregateTickSubsystem.generated.h"

/**
 * Interface for components that want aggregate (batched) ticking.
 * Instead of each component ticking independently (N tick calls per frame),
 * this subsystem ticks all registered components in a single batch.
 *
 * Reduces per-actor tick overhead for primitives and AI components.
 * Pattern from ActionRoguelike's RogueTickablesSubsystem.
 */
UINTERFACE(MinimalAPI)
class UUWAggregateTick : public UInterface
{
	GENERATED_BODY()
};

class UEWORLDSCORE_API IUWAggregateTick
{
	GENERATED_BODY()
public:
	/** Called by the aggregate tick subsystem instead of normal Tick. */
	virtual void AggregateTick(float DeltaTime) = 0;

	/** Priority for tick ordering (lower = earlier). Default 0. */
	virtual int32 GetTickPriority() const { return 0; }
};

/**
 * Aggregate tick subsystem — batches component ticks for reduced overhead.
 *
 * Instead of 200 primitives × individual Tick() calls,
 * this subsystem calls AggregateTick() on all registered components in one pass.
 *
 * Usage:
 * 1. Implement IUWAggregateTick on your component
 * 2. Set PrimaryComponentTick.bCanEverTick = false
 * 3. Call Register/Unregister in BeginPlay/EndPlay
 */
UCLASS()
class UEWORLDSCORE_API UUWAggregateTickSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Register a UObject-based component for aggregate ticking.
	 *  The object must implement IUWAggregateTick. Uses weak references to prevent dangling pointers. */
	void RegisterTickable(UObject* Tickable);

	/** Unregister a component from aggregate ticking. */
	void UnregisterTickable(UObject* Tickable);

	/** Get count of registered tickables (including potentially stale entries awaiting cleanup). */
	UFUNCTION(BlueprintPure, Category = "UW|Performance")
	int32 GetRegisteredCount() const { return Tickables.Num(); }

	// --- TickableWorldSubsystem ---
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickableInEditor() const override { return false; }

private:
	/** Weak references to tickable UObjects. Cast to IUWAggregateTick* on each tick. */
	TArray<TWeakObjectPtr<UObject>> Tickables;
	bool bIsTicking = false;
	TArray<TWeakObjectPtr<UObject>> PendingAdds;
	TArray<TWeakObjectPtr<UObject>> PendingRemoves;
};
