// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Nodes/FlowNode.h"
#include "GameplayTagContainer.h"
#include "UWFlowNode_Primitive.generated.h"

class AUWPrimitive;

/**
 * Base class for UW Primitive flow nodes.
 * Provides common functionality for finding primitives by ID or tags.
 */
UCLASS(Abstract)
class UWFLOWNODES_API UUWFlowNode_PrimitiveBase : public UFlowNode
{
	GENERATED_BODY()

public:
	UUWFlowNode_PrimitiveBase();

protected:
	/** Primitive ID to target (if empty, uses tags) */
	UPROPERTY(EditAnywhere, Category = "UW Primitive")
	FName PrimitiveID;

	/** Tags to find primitives (if PrimitiveID is empty) */
	UPROPERTY(EditAnywhere, Category = "UW Primitive", meta = (EditCondition = "PrimitiveID.IsNone()"))
	FGameplayTagContainer PrimitiveTags;

	/** Find target primitives based on ID or tags */
	TArray<AUWPrimitive*> FindTargetPrimitives() const;

	/** Find single primitive by ID */
	AUWPrimitive* FindPrimitiveByID() const;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};

/**
 * Activate UW Primitive(s)
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Activate Primitive"))
class UWFLOWNODES_API UUWFlowNode_ActivatePrimitive : public UUWFlowNode_PrimitiveBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_ActivatePrimitive();

protected:
	virtual void ExecuteInput(const FName& PinName) override;
};

/**
 * Deactivate UW Primitive(s)
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Deactivate Primitive"))
class UWFLOWNODES_API UUWFlowNode_DeactivatePrimitive : public UUWFlowNode_PrimitiveBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_DeactivatePrimitive();

protected:
	virtual void ExecuteInput(const FName& PinName) override;
};

/**
 * Reset UW Primitive(s)
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Reset Primitive"))
class UWFLOWNODES_API UUWFlowNode_ResetPrimitive : public UUWFlowNode_PrimitiveBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_ResetPrimitive();

protected:
	virtual void ExecuteInput(const FName& PinName) override;
};

/**
 * Disable UW Primitive(s)
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Disable Primitive"))
class UWFLOWNODES_API UUWFlowNode_DisablePrimitive : public UUWFlowNode_PrimitiveBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_DisablePrimitive();

protected:
	virtual void ExecuteInput(const FName& PinName) override;
};

/**
 * Send signal to UW Primitive(s)
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Send Signal"))
class UWFLOWNODES_API UUWFlowNode_SendSignal : public UUWFlowNode_PrimitiveBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_SendSignal();

protected:
	/** Signal name to send */
	UPROPERTY(EditAnywhere, Category = "UW Primitive")
	FName SignalName;

	virtual void ExecuteInput(const FName& PinName) override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};

/**
 * Check UW Primitive state
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Check Primitive State"))
class UWFLOWNODES_API UUWFlowNode_CheckPrimitiveState : public UUWFlowNode_PrimitiveBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_CheckPrimitiveState();

protected:
	virtual void ExecuteInput(const FName& PinName) override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};
