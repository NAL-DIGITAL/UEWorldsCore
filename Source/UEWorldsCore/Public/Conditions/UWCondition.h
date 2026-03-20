// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "UWCondition.generated.h"

/**
 * Base class for composable conditions.
 * Evaluated against an actor context (the "subject" of the condition).
 * Subclasses override Evaluate_Implementation with their logic.
 */
UCLASS(Abstract, EditInlineNew, DefaultToInstanced, BlueprintType, Blueprintable)
class UEWORLDSCORE_API UUWCondition : public UObject
{
	GENERATED_BODY()

public:
	/** Evaluate this condition against a context actor. */
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "UW Conditions")
	bool Evaluate(AActor* Context) const;
	virtual bool Evaluate_Implementation(AActor* Context) const { return false; }

	/** Human-readable description for editor/debugging. */
	UFUNCTION(BlueprintCallable, Category = "UW Conditions")
	virtual FString GetDescription() const { return TEXT("Unknown Condition"); }
};

// ============================================================================
// Composition Conditions (And / Or / Not)
// ============================================================================

/** All sub-conditions must be true. */
UCLASS(DisplayName = "AND (All True)")
class UEWORLDSCORE_API UUWCondition_And : public UUWCondition
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Instanced, Category = "UW Conditions")
	TArray<TObjectPtr<UUWCondition>> Conditions;

	virtual bool Evaluate_Implementation(AActor* Context) const override;
	virtual FString GetDescription() const override;
};

/** Any sub-condition must be true. */
UCLASS(DisplayName = "OR (Any True)")
class UEWORLDSCORE_API UUWCondition_Or : public UUWCondition
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Instanced, Category = "UW Conditions")
	TArray<TObjectPtr<UUWCondition>> Conditions;

	virtual bool Evaluate_Implementation(AActor* Context) const override;
	virtual FString GetDescription() const override;
};

/** Inverts a sub-condition. */
UCLASS(DisplayName = "NOT (Invert)")
class UEWORLDSCORE_API UUWCondition_Not : public UUWCondition
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Instanced, Category = "UW Conditions")
	TObjectPtr<UUWCondition> Condition;

	virtual bool Evaluate_Implementation(AActor* Context) const override;
	virtual FString GetDescription() const override;
};
