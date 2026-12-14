// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Nodes/FlowNode.h"
#include "UWFlowNode_Dialogue.generated.h"

class AActor;
class UUWDialogueComponent;
class UUWDialogueTree;

/**
 * Base for the UW Dialogue flow nodes.
 *
 * ── Who the two actors are ──
 *
 * A conversation has two sides and the component lives on only one of them, so every node
 * here has to resolve both. The NPC is the flow graph's owning actor - a Flow asset driving
 * a scene is normally owned by the actor the scene is about - and the player is the local
 * player's pawn. Both fall back the way UWFlowNode_Quest's component lookup does, and a
 * node that cannot find either says so on a NoComponent pin rather than doing nothing.
 *
 * The pin named NoComponent, and not simply "Failed", is deliberate: "this NPC has no
 * dialogue component" and "this NPC had nothing to say" are different mistakes with
 * different fixes, and a graph that cannot tell them apart hides the first one.
 */
UCLASS(Abstract)
class UWFLOWNODES_API UUWFlowNode_DialogueBase : public UFlowNode
{
	GENERATED_BODY()

public:
	UUWFlowNode_DialogueBase();

protected:
	/** The NPC's dialogue component: the flow owner first, then the first one in the world
	 *  that is already talking to this player. Null if there is none. */
	UUWDialogueComponent* FindDialogueComponent() const;

	/** The actor the conversation is with - the local player's pawn, or the controller when
	 *  it has no pawn (a menu-driven conversation still needs an identity to key on). */
	AActor* FindPlayerActor() const;
};

/**
 * Start a conversation between the flow's NPC and the local player.
 *
 * With no Tree set the component chooses one, which is the normal case: the NPC's own
 * priority and availability rules decide what it says now. Setting Tree forces exactly that
 * conversation and bypasses the choice, for the scripted moment where the answer is fixed.
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Start Dialogue"))
class UWFLOWNODES_API UUWFlowNode_StartDialogue : public UUWFlowNode_DialogueBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_StartDialogue();

protected:
	/** Leave unset to let the NPC pick by priority and availability. */
	UPROPERTY(EditAnywhere, Category = "UW Dialogue")
	TSoftObjectPtr<UUWDialogueTree> Tree;

	virtual void ExecuteInput(const FName& PinName) override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};

/** End the conversation this NPC is having with the local player, if there is one. */
UCLASS(NotBlueprintable, meta = (DisplayName = "End Dialogue"))
class UWFLOWNODES_API UUWFlowNode_EndDialogue : public UUWFlowNode_DialogueBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_EndDialogue();

protected:
	virtual void ExecuteInput(const FName& PinName) override;
};

/**
 * Wait until the conversation ends, then continue.
 *
 * This is the node a scene actually needs: talk to the smith, and only once the talking is
 * over open the gate. Without it a graph has to poll or guess a duration, and both are
 * wrong the moment a player reads slowly.
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Wait For Dialogue End"))
class UWFLOWNODES_API UUWFlowNode_WaitForDialogueEnd : public UUWFlowNode_DialogueBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_WaitForDialogueEnd();

protected:
	virtual void ExecuteInput(const FName& PinName) override;
	virtual void Cleanup() override;

private:
	UPROPERTY()
	TWeakObjectPtr<UUWDialogueComponent> BoundComponent;

	UPROPERTY()
	TWeakObjectPtr<AActor> WaitingForPlayer;

	UFUNCTION()
	void HandleDialogueEnded(AActor* NPCActor, AActor* PlayerActor);
};

/**
 * Set or clear a persistent dialogue flag on the player.
 *
 * Flags are how a graph tells the dialogue what happened outside it: the player opened the
 * chest, so the smith now has a line about it. The alternative - a gameplay tag - replicates
 * and shows up in ability queries, which is more machinery than "he knows" needs.
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Set Dialogue Flag"))
class UWFLOWNODES_API UUWFlowNode_SetDialogueFlag : public UUWFlowNode_DialogueBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_SetDialogueFlag();

protected:
	UPROPERTY(EditAnywhere, Category = "UW Dialogue")
	FName FlagName;

	/** False clears the flag instead of setting it. */
	UPROPERTY(EditAnywhere, Category = "UW Dialogue")
	bool bSet = true;

	virtual void ExecuteInput(const FName& PinName) override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};

/** Branch on whether the player carries a dialogue flag with this NPC. */
UCLASS(NotBlueprintable, meta = (DisplayName = "Branch On Dialogue Flag"))
class UWFLOWNODES_API UUWFlowNode_BranchOnDialogueFlag : public UUWFlowNode_DialogueBase
{
	GENERATED_BODY()

public:
	UUWFlowNode_BranchOnDialogueFlag();

protected:
	UPROPERTY(EditAnywhere, Category = "UW Dialogue")
	FName FlagName;

	virtual void ExecuteInput(const FName& PinName) override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};
