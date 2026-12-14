// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dialogue/UWDialogueTree.h"
#include "Nodes/UWFlowNode_Dialogue.h"
#include "UWDialogueFlowTestDoubles.generated.h"

/**
 * Probes for the five UW Dialogue flow nodes.
 *
 * A flow node is normally driven by a graph, and its answer is which output pin it fired.
 * Each probe below does two things and nothing else: it exposes ExecuteInput (which is
 * protected, and rightly so - only the graph should call it), and it captures TriggerOutput
 * instead of forwarding it, so a test can read the pin without building a graph, a
 * subsystem and a set of connections to read it through.
 *
 * Not calling Super::TriggerOutput is the point: the real one calls Finish(), which reaches
 * back into the owning FlowAsset. Deliberately stopping at the pin keeps these tests about
 * the node's decision - which pin, given what state - rather than about FlowGraph's
 * lifecycle, which is FlowGraph's own business.
 *
 * They are written out one by one rather than generated from a macro because UHT parses
 * source text and never sees a UCLASS that a preprocessor would have produced.
 */

UCLASS()
class UUWStartDialogueProbe : public UUWFlowNode_StartDialogue
{
	GENERATED_BODY()

public:
	/** The output pins fired, in order. Normally exactly one. */
	UPROPERTY()
	TArray<FName> FiredPins;

	void Run() { ExecuteInput(UFlowNode::DefaultInputPin.PinName); }
	FName FiredPin() const { return FiredPins.Num() == 1 ? FiredPins[0] : NAME_None; }

	/** Force one conversation instead of letting the NPC choose. */
	void SetTree(UUWDialogueTree* InTree) { Tree = InTree; }

	virtual void TriggerOutput(FName PinName, const bool bFinish,
		const EFlowPinActivationType ActivationType) override
	{
		FiredPins.Add(PinName);
	}
};

UCLASS()
class UUWEndDialogueProbe : public UUWFlowNode_EndDialogue
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TArray<FName> FiredPins;

	void Run() { ExecuteInput(UFlowNode::DefaultInputPin.PinName); }
	FName FiredPin() const { return FiredPins.Num() == 1 ? FiredPins[0] : NAME_None; }

	virtual void TriggerOutput(FName PinName, const bool bFinish,
		const EFlowPinActivationType ActivationType) override
	{
		FiredPins.Add(PinName);
	}
};

UCLASS()
class UUWWaitForDialogueEndProbe : public UUWFlowNode_WaitForDialogueEnd
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TArray<FName> FiredPins;

	void Run() { ExecuteInput(UFlowNode::DefaultInputPin.PinName); }
	FName FiredPin() const { return FiredPins.Num() == 1 ? FiredPins[0] : NAME_None; }

	virtual void TriggerOutput(FName PinName, const bool bFinish,
		const EFlowPinActivationType ActivationType) override
	{
		FiredPins.Add(PinName);
	}
};

UCLASS()
class UUWSetDialogueFlagProbe : public UUWFlowNode_SetDialogueFlag
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TArray<FName> FiredPins;

	void Run() { ExecuteInput(UFlowNode::DefaultInputPin.PinName); }
	FName FiredPin() const { return FiredPins.Num() == 1 ? FiredPins[0] : NAME_None; }

	void Configure(FName InFlagName, bool bInSet)
	{
		FlagName = InFlagName;
		bSet = bInSet;
	}

	virtual void TriggerOutput(FName PinName, const bool bFinish,
		const EFlowPinActivationType ActivationType) override
	{
		FiredPins.Add(PinName);
	}
};

UCLASS()
class UUWBranchOnDialogueFlagProbe : public UUWFlowNode_BranchOnDialogueFlag
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TArray<FName> FiredPins;

	void Run() { ExecuteInput(UFlowNode::DefaultInputPin.PinName); }
	FName FiredPin() const { return FiredPins.Num() == 1 ? FiredPins[0] : NAME_None; }

	void Configure(FName InFlagName) { FlagName = InFlagName; }

	virtual void TriggerOutput(FName PinName, const bool bFinish,
		const EFlowPinActivationType ActivationType) override
	{
		FiredPins.Add(PinName);
	}
};
