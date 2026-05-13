// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BTPP/UWBTNode.h"
#include "BTPP/UWBTPPTypes.h"
#include "UWBTComposites.generated.h"

/**
 * Composite base — owns sequencing state shared by Sequence / Fallback variants.
 */
UCLASS(Abstract)
class UWAI_API UUWBTComposite : public UUWBTNode
{
	GENERATED_BODY()

public:
	virtual void OnHalt() override;

protected:
	UPROPERTY(Transient)
	int32 CurrentChildIndex = 0;

	void ResetState();
};

/**
 * Sequence: ticks children in order. First Failure short-circuits the whole
 * sequence to Failure. Returns Success only once every child has succeeded.
 * Resumes from CurrentChildIndex while still Running.
 */
UCLASS(BlueprintType)
class UWAI_API UUWBTSequence : public UUWBTComposite
{
	GENERATED_BODY()

protected:
	virtual EUWBTNodeStatus ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard) override;
};

/**
 * Fallback (Selector): ticks children in order. First Success short-circuits
 * the whole fallback to Success. Returns Failure only if every child failed.
 */
UCLASS(BlueprintType)
class UWAI_API UUWBTFallback : public UUWBTComposite
{
	GENERATED_BODY()

protected:
	virtual EUWBTNodeStatus ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard) override;
};

/**
 * Reactive Sequence: like Sequence, but restarts evaluation from child 0
 * every tick. Any earlier child becoming Failure aborts the in-progress one.
 *
 * Useful for "condition + action" patterns where the condition must be
 * re-checked every frame.
 */
UCLASS(BlueprintType)
class UWAI_API UUWBTReactiveSequence : public UUWBTComposite
{
	GENERATED_BODY()

protected:
	virtual EUWBTNodeStatus ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard) override;
};

/**
 * Parallel: ticks all children every frame, then aggregates per policy:
 *   - RequireAllSuccess: any failure ⇒ Failure; all success ⇒ Success.
 *   - RequireOne:        first success ⇒ Success; only Failure once everyone failed.
 *   - RequireAll:        wait for everyone, then Success if any succeeded.
 *
 * Halts the remaining children once the policy resolves.
 */
UCLASS(BlueprintType)
class UWAI_API UUWBTParallel : public UUWBTComposite
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP|Parallel")
	EUWBTParallelPolicy Policy = EUWBTParallelPolicy::RequireAllSuccess;

	virtual void SetConfig(const FUWBTNodeConfig& Config) override;

protected:
	virtual EUWBTNodeStatus ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard) override;
};
