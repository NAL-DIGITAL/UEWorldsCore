// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Conditions/UWCondition.h"
#include "GameplayTagContainer.h"
#include "UWConditionTypes.generated.h"

// ============================================================================
// Tag Match — check if actor has specific GameplayTags
// ============================================================================

UENUM(BlueprintType)
enum class EUWTagMatchType : uint8
{
	/** Actor has ALL specified tags */
	HasAll,
	/** Actor has ANY of the specified tags */
	HasAny,
	/** Actor has NONE of the specified tags */
	HasNone
};

/** Check if the context actor has matching GameplayTags. */
UCLASS(DisplayName = "Tag Match")
class UEWORLDSCORE_API UUWCondition_TagMatch : public UUWCondition
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "UW Conditions")
	FGameplayTagContainer RequiredTags;

	UPROPERTY(EditAnywhere, Category = "UW Conditions")
	EUWTagMatchType MatchType = EUWTagMatchType::HasAll;

	virtual bool Evaluate_Implementation(AActor* Context) const override;
	virtual FString GetDescription() const override;
};

// ============================================================================
// Property Compare — generic numeric property comparison via UE reflection
// Covers: MetricCompare (Health > 50), CounterValue (CurrentCount >= 3), etc.
// ============================================================================

UENUM(BlueprintType)
enum class EUWCompareOp : uint8
{
	Equal,
	NotEqual,
	GreaterThan,
	GreaterThanOrEqual,
	LessThan,
	LessThanOrEqual
};

/** Compare a named float/int UPROPERTY on the context actor against a threshold. */
UCLASS(DisplayName = "Property Compare")
class UEWORLDSCORE_API UUWCondition_PropertyCompare : public UUWCondition
{
	GENERATED_BODY()

public:
	/** Property name to read (e.g., "Health", "CurrentCount", "Speed") */
	UPROPERTY(EditAnywhere, Category = "UW Conditions")
	FName PropertyName;

	UPROPERTY(EditAnywhere, Category = "UW Conditions")
	EUWCompareOp Operator = EUWCompareOp::GreaterThanOrEqual;

	UPROPERTY(EditAnywhere, Category = "UW Conditions")
	float Threshold = 0.0f;

	virtual bool Evaluate_Implementation(AActor* Context) const override;
	virtual FString GetDescription() const override;

private:
	/** Try to read a float value from a named property on the actor. */
	bool TryReadFloat(AActor* Actor, float& OutValue) const;
};

// ============================================================================
// Zone Occupied — check actor overlap count in a target zone
// ============================================================================

/** Check if a zone primitive has at least N overlapping actors. */
UCLASS(DisplayName = "Zone Occupied")
class UEWORLDSCORE_API UUWCondition_ZoneOccupied : public UUWCondition
{
	GENERATED_BODY()

public:
	/** ActorID or tag of the zone to check */
	UPROPERTY(EditAnywhere, Category = "UW Conditions")
	FName ZoneActorID;

	/** Minimum number of overlapping actors */
	UPROPERTY(EditAnywhere, Category = "UW Conditions", meta = (ClampMin = "1"))
	int32 MinOccupants = 1;

	virtual bool Evaluate_Implementation(AActor* Context) const override;
	virtual FString GetDescription() const override;
};
