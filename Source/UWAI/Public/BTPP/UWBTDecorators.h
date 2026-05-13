// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "BTPP/UWBTNode.h"
#include "BTPP/UWBTPPTypes.h"
#include "UWBTDecorators.generated.h"

/**
 * Decorator base. Decorators wrap exactly one child (Children[0]).
 * If a decorator is configured with more than one child, only the first
 * is ticked — extras are ignored with a runtime warning.
 */
UCLASS(Abstract)
class UWAI_API UUWBTDecorator : public UUWBTNode
{
	GENERATED_BODY()

public:
	virtual void OnHalt() override;

protected:
	UUWBTNode* GetChild() const;
};

/** NOT — inverts Success↔Failure of child. Running passes through. */
UCLASS(BlueprintType)
class UWAI_API UUWBTInverter : public UUWBTDecorator
{
	GENERATED_BODY()

protected:
	virtual EUWBTNodeStatus ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard) override;
};

/**
 * Repeater. Modes:
 *   "Count"          — Repeat child Count times (any final status counts).
 *   "UntilSuccess"   — Tick child until it returns Success (Failure → restart).
 *   "UntilFailure"   — Tick child until it returns Failure (Success → restart).
 *
 * Param keys: Count (int, default 1), Mode (Name, default "Count").
 */
UCLASS(BlueprintType)
class UWAI_API UUWBTRepeater : public UUWBTDecorator
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP|Repeater")
	int32 Count = 1;

	/** "Count" | "UntilSuccess" | "UntilFailure". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP|Repeater")
	FName Mode = TEXT("Count");

	virtual void SetConfig(const FUWBTNodeConfig& Config) override;

protected:
	virtual EUWBTNodeStatus ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard) override;

private:
	UPROPERTY(Transient)
	int32 CompletedCycles = 0;
};

/**
 * Timeout: returns Failure if the wrapped child has not completed
 * within TimeoutSeconds since first tick of this activation.
 *
 * Param key: Timeout (float seconds).
 */
UCLASS(BlueprintType)
class UWAI_API UUWBTTimeoutDecorator : public UUWBTDecorator
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP|Timeout")
	float TimeoutSeconds = 5.f;

	virtual void SetConfig(const FUWBTNodeConfig& Config) override;
	virtual void OnHalt() override;

protected:
	virtual EUWBTNodeStatus ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard) override;

private:
	UPROPERTY(Transient)
	float Elapsed = 0.f;
};

/**
 * Cooldown: when child completes (Success or Failure), the next activation
 * is blocked (returns Failure) until CooldownSeconds has elapsed in real time.
 *
 * Param key: Cooldown (float seconds).
 */
UCLASS(BlueprintType)
class UWAI_API UUWBTCooldownDecorator : public UUWBTDecorator
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP|Cooldown")
	float CooldownSeconds = 1.f;

	virtual void SetConfig(const FUWBTNodeConfig& Config) override;

protected:
	virtual EUWBTNodeStatus ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard) override;

private:
	/** Game-time of next allowed activation, in seconds since world start. */
	UPROPERTY(Transient)
	float NextAvailableTime = 0.f;
};

/**
 * Blackboard Condition: ticks child only if a blackboard expression matches.
 *
 * Param keys:
 *   Key      (Name)    — blackboard key to inspect.
 *   Op       (Name)    — "Exists"|"NotExists"|"Equals"|"NotEquals"|"Greater"|"Less".
 *   Value    (String)  — comparison value (interpreted as float for Greater/Less).
 *
 * If gate fails, returns Failure without ticking child.
 */
UCLASS(BlueprintType)
class UWAI_API UUWBTBlackboardConditionDecorator : public UUWBTDecorator
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP|BBCond")
	FName Key;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP|BBCond")
	FName Op = TEXT("Exists");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BTPP|BBCond")
	FString Value;

	virtual void SetConfig(const FUWBTNodeConfig& Config) override;

protected:
	virtual EUWBTNodeStatus ExecuteTick_Implementation(float DeltaTime, UUWBTBlackboard* Blackboard) override;
};
