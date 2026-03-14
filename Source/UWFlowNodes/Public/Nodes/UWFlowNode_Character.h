// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Nodes/FlowNode.h"
#include "Character/UWCharacterTypes.h"
#include "UWFlowNode_Character.generated.h"

class AUWCharacter;

/**
 * Base class for UW Character flow nodes.
 */
UCLASS(Abstract)
class UWFLOWNODES_API UUWFlowNode_CharacterBase : public UFlowNode
{
	GENERATED_BODY()

public:
	UUWFlowNode_CharacterBase();

protected:
	/** Find UW character on the flow owner actor or player */
	AUWCharacter* FindCharacter() const;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};

/**
 * Modify character metric (Health, Stamina, custom)
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Modify Metric"))
class UWFLOWNODES_API UUWFlowNode_ModifyMetric : public UUWFlowNode_CharacterBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_ModifyMetric();

protected:
	/** Metric name to modify */
	UPROPERTY(EditAnywhere, Category = "UW Character")
	FName MetricName = FName("Health");

	/** Amount to add (negative to subtract) */
	UPROPERTY(EditAnywhere, Category = "UW Character")
	float Delta = 0.0f;

	/** If true, treat as damage (triggers regen delay) */
	UPROPERTY(EditAnywhere, Category = "UW Character")
	bool bIsDamage = false;

	virtual void ExecuteInput(const FName& PinName) override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};

/**
 * Set character metric value directly
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Set Metric"))
class UWFLOWNODES_API UUWFlowNode_SetMetric : public UUWFlowNode_CharacterBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_SetMetric();

protected:
	/** Metric name to set */
	UPROPERTY(EditAnywhere, Category = "UW Character")
	FName MetricName = FName("Health");

	/** New value */
	UPROPERTY(EditAnywhere, Category = "UW Character")
	float Value = 100.0f;

	virtual void ExecuteInput(const FName& PinName) override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};

/**
 * Check character metric value
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Check Metric"))
class UWFLOWNODES_API UUWFlowNode_CheckMetric : public UUWFlowNode_CharacterBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_CheckMetric();

protected:
	/** Metric name to check */
	UPROPERTY(EditAnywhere, Category = "UW Character")
	FName MetricName = FName("Health");

	/** Threshold value */
	UPROPERTY(EditAnywhere, Category = "UW Character")
	float Threshold = 50.0f;

	/** If true, check if value >= threshold; else check if value < threshold */
	UPROPERTY(EditAnywhere, Category = "UW Character")
	bool bCheckGreaterOrEqual = true;

	virtual void ExecuteInput(const FName& PinName) override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};

/**
 * Apply modifier to character
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Apply Modifier"))
class UWFLOWNODES_API UUWFlowNode_ApplyModifier : public UUWFlowNode_CharacterBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_ApplyModifier();

protected:
	/** Modifier configuration */
	UPROPERTY(EditAnywhere, Category = "UW Character")
	FUWActiveModifier Modifier;

	virtual void ExecuteInput(const FName& PinName) override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};

/**
 * Remove modifier from character
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Remove Modifier"))
class UWFLOWNODES_API UUWFlowNode_RemoveModifier : public UUWFlowNode_CharacterBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_RemoveModifier();

protected:
	/** Modifier ID to remove */
	UPROPERTY(EditAnywhere, Category = "UW Character")
	FName ModifierID;

	virtual void ExecuteInput(const FName& PinName) override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};

/**
 * Kill character
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Kill Character"))
class UWFLOWNODES_API UUWFlowNode_KillCharacter : public UUWFlowNode_CharacterBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_KillCharacter();

protected:
	virtual void ExecuteInput(const FName& PinName) override;
};

/**
 * Respawn character
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Respawn Character"))
class UWFLOWNODES_API UUWFlowNode_RespawnCharacter : public UUWFlowNode_CharacterBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_RespawnCharacter();

protected:
	virtual void ExecuteInput(const FName& PinName) override;
};

/**
 * Check character death state
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Check Death State"))
class UWFLOWNODES_API UUWFlowNode_CheckDeathState : public UUWFlowNode_CharacterBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_CheckDeathState();

protected:
	virtual void ExecuteInput(const FName& PinName) override;
};
