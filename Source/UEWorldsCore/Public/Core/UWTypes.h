// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWTypes.generated.h"

// Forward declarations
class AUWPrimitive;
class AUWZone;
class AUWEvent;

// ========== Trigger Enums ==========

UENUM(BlueprintType)
enum class EUWTriggerCondition : uint8
{
	ZoneEnter,
	ZoneExit,
	ZoneOccupied,
	ZoneEmpty,
	MetricThreshold,
	MetricChanged,
	TimeElapsed,
	EventReceived,
	PlayerCount,
	Custom
};

UENUM(BlueprintType)
enum class EUWTriggerMode : uint8
{
	Once,
	OncePerActor,
	Repeatable,
	Toggle
};

UENUM(BlueprintType)
enum class EUWComparisonOp : uint8
{
	Equal,
	NotEqual,
	Greater,
	GreaterOrEqual,
	Less,
	LessOrEqual
};

// ========== Event Enums ==========

UENUM(BlueprintType)
enum class EUWEventTarget : uint8
{
	World,
	Instigator,
	AllPlayers,
	Zone,
	Primitive
};

UENUM(BlueprintType)
enum class EUWEventEffect : uint8
{
	ModifyMetric,
	SetMetric,
	EnablePrimitive,
	DisablePrimitive,
	TogglePrimitive,
	ActivatePrimitive,
	DeactivatePrimitive,
	SendSignal,
	SpawnActor,
	DestroyActor,
	PlayEffect,
	Custom
};

// ========== Trigger Structs ==========

USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWTriggerConditionDef
{
	GENERATED_BODY()

	/** Type of condition */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Condition")
	EUWTriggerCondition Type = EUWTriggerCondition::ZoneEnter;

	/** Zone reference for zone-based conditions */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Condition", meta = (EditCondition = "Type == EUWTriggerCondition::ZoneEnter || Type == EUWTriggerCondition::ZoneExit || Type == EUWTriggerCondition::ZoneOccupied || Type == EUWTriggerCondition::ZoneEmpty"))
	TSoftObjectPtr<AUWZone> Zone;

	/** Minimum occupants for ZoneOccupied condition */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Condition", meta = (EditCondition = "Type == EUWTriggerCondition::ZoneOccupied", ClampMin = "1"))
	int32 MinOccupants = 1;

	/** State key for metric conditions */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Condition", meta = (EditCondition = "Type == EUWTriggerCondition::MetricThreshold || Type == EUWTriggerCondition::MetricChanged"))
	FName MetricKey;

	/** Comparison operation for metric threshold */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Condition", meta = (EditCondition = "Type == EUWTriggerCondition::MetricThreshold"))
	EUWComparisonOp ComparisonOp = EUWComparisonOp::GreaterOrEqual;

	/** Threshold value for metric conditions */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Condition", meta = (EditCondition = "Type == EUWTriggerCondition::MetricThreshold"))
	float ThresholdValue = 0.0f;

	/** Time in seconds for TimeElapsed condition */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Condition", meta = (EditCondition = "Type == EUWTriggerCondition::TimeElapsed", ClampMin = "0.0"))
	float TimeSeconds = 0.0f;

	/** Event ID for EventReceived condition */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Condition", meta = (EditCondition = "Type == EUWTriggerCondition::EventReceived"))
	FName EventID;

	/** Player count for PlayerCount condition */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Condition", meta = (EditCondition = "Type == EUWTriggerCondition::PlayerCount", ClampMin = "0"))
	int32 RequiredPlayerCount = 1;

	/** Comparison operation for player count */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Condition", meta = (EditCondition = "Type == EUWTriggerCondition::PlayerCount"))
	EUWComparisonOp PlayerCountComparisonOp = EUWComparisonOp::GreaterOrEqual;
};

// ========== Event Structs ==========

USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWEventEffectDef
{
	GENERATED_BODY()

	/** Type of effect */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	EUWEventEffect Effect = EUWEventEffect::SendSignal;

	/** Target for this effect */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect")
	EUWEventTarget Target = EUWEventTarget::World;

	/** Metric key for metric effects */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (EditCondition = "Effect == EUWEventEffect::ModifyMetric || Effect == EUWEventEffect::SetMetric"))
	FName MetricKey;

	/** Value for metric effects */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (EditCondition = "Effect == EUWEventEffect::ModifyMetric || Effect == EUWEventEffect::SetMetric"))
	float MetricValue = 0.0f;

	/** Target primitive for primitive effects */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (EditCondition = "Effect == EUWEventEffect::EnablePrimitive || Effect == EUWEventEffect::DisablePrimitive || Effect == EUWEventEffect::TogglePrimitive || Effect == EUWEventEffect::ActivatePrimitive || Effect == EUWEventEffect::DeactivatePrimitive"))
	TSoftObjectPtr<AUWPrimitive> TargetPrimitive;

	/** Signal name for SendSignal effect */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (EditCondition = "Effect == EUWEventEffect::SendSignal"))
	FName SignalName;

	/** Actor class to spawn for SpawnActor effect */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (EditCondition = "Effect == EUWEventEffect::SpawnActor"))
	TSubclassOf<AActor> ActorToSpawn;

	/** Zone to spawn in for SpawnActor effect */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (EditCondition = "Effect == EUWEventEffect::SpawnActor"))
	TSoftObjectPtr<AUWZone> SpawnZone;

	/** Effect tag for PlayEffect */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (EditCondition = "Effect == EUWEventEffect::PlayEffect"))
	FGameplayTag EffectTag;

	/** Intensity/scale for effects */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (ClampMin = "0.0"))
	float Intensity = 1.0f;

	/** Delay before this specific effect executes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effect", meta = (ClampMin = "0.0"))
	float EffectDelay = 0.0f;
};
