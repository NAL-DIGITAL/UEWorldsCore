// Copyright NALWorlds Team. All Rights Reserved.

#include "Nodes/UWFlowNode_Dialogue.h"

#include "Dialogue/UWDialogueComponent.h"
#include "Dialogue/UWDialogueSubsystem.h"
#include "Dialogue/UWDialogueTree.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "UWFlowNodes.h"

// ========== Base ==========

UUWFlowNode_DialogueBase::UUWFlowNode_DialogueBase()
	: Super()
{
#if WITH_EDITOR
	Category = TEXT("UW Dialogue");
#endif
}

UUWDialogueComponent* UUWFlowNode_DialogueBase::FindDialogueComponent() const
{
	if (AActor* Owner = TryGetRootFlowActorOwner())
	{
		if (UUWDialogueComponent* Component = Owner->FindComponentByClass<UUWDialogueComponent>())
		{
			return Component;
		}
	}

	// No owning actor - a Flow asset run from a game mode or a subsystem. Fall back to the
	// NPC the player is already talking to, which is the only unambiguous answer available:
	// picking "some NPC with a dialogue component" out of a level would be a coin toss.
	UWorld* World = GetWorld();
	AActor* Player = FindPlayerActor();
	if (!World || !Player)
	{
		return nullptr;
	}

	if (const UUWDialogueSubsystem* Subsystem = World->GetSubsystem<UUWDialogueSubsystem>())
	{
		if (AActor* Partner = Subsystem->GetConversationPartner(Player))
		{
			return Partner->FindComponentByClass<UUWDialogueComponent>();
		}
	}

	return nullptr;
}

AActor* UUWFlowNode_DialogueBase::FindPlayerActor() const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	APlayerController* Controller = World->GetFirstPlayerController();
	if (!Controller)
	{
		return nullptr;
	}

	// The pawn is the actor a conversation is with; the controller stands in when there is
	// no pawn yet, so a conversation in a menu or a cutscene still has an identity to key on.
	return Controller->GetPawn() ? static_cast<AActor*>(Controller->GetPawn()) : Controller;
}

// ========== Start Dialogue ==========

UUWFlowNode_StartDialogue::UUWFlowNode_StartDialogue()
	: Super()
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Started")),
		FFlowPin(TEXT("CannotStart")),
		FFlowPin(TEXT("NoComponent"))
	};
}

void UUWFlowNode_StartDialogue::ExecuteInput(const FName& PinName)
{
	UUWDialogueComponent* Component = FindDialogueComponent();
	AActor* Player = FindPlayerActor();
	if (!Component || !Player)
	{
		UE_LOG(LogUWFlowNodes, Warning,
			TEXT("StartDialogue: no dialogue component (%d) or no player (%d)"),
			Component != nullptr, Player != nullptr);
		TriggerOutput(TEXT("NoComponent"), true);
		return;
	}

	bool bStarted = false;
	if (Tree.IsNull())
	{
		bStarted = Component->StartDialogue(Player);
	}
	else if (UUWDialogueTree* Asset = Tree.LoadSynchronous())
	{
		bStarted = Component->StartDialogueWithTree(Player, Asset);
	}
	else
	{
		// A Tree that is set but will not load is a broken reference, not "nothing to say".
		UE_LOG(LogUWFlowNodes, Warning, TEXT("StartDialogue: dialogue tree '%s' failed to load"),
			*Tree.ToString());
	}

	TriggerOutput(bStarted ? TEXT("Started") : TEXT("CannotStart"), true);
}

#if WITH_EDITOR
FString UUWFlowNode_StartDialogue::GetNodeDescription() const
{
	return Tree.IsNull() ? TEXT("Best available") : Tree.GetAssetName();
}
#endif

// ========== End Dialogue ==========

UUWFlowNode_EndDialogue::UUWFlowNode_EndDialogue()
	: Super()
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Ended")),
		FFlowPin(TEXT("NotInConversation")),
		FFlowPin(TEXT("NoComponent"))
	};
}

void UUWFlowNode_EndDialogue::ExecuteInput(const FName& PinName)
{
	UUWDialogueComponent* Component = FindDialogueComponent();
	AActor* Player = FindPlayerActor();
	if (!Component || !Player)
	{
		TriggerOutput(TEXT("NoComponent"), true);
		return;
	}

	if (!Component->IsInConversationWith(Player))
	{
		TriggerOutput(TEXT("NotInConversation"), true);
		return;
	}

	Component->EndDialogue(Player);
	TriggerOutput(TEXT("Ended"), true);
}

// ========== Wait For Dialogue End ==========

UUWFlowNode_WaitForDialogueEnd::UUWFlowNode_WaitForDialogueEnd()
	: Super()
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Ended")),
		FFlowPin(TEXT("NotInConversation")),
		FFlowPin(TEXT("NoComponent"))
	};
}

void UUWFlowNode_WaitForDialogueEnd::ExecuteInput(const FName& PinName)
{
	UUWDialogueComponent* Component = FindDialogueComponent();
	AActor* Player = FindPlayerActor();
	if (!Component || !Player)
	{
		TriggerOutput(TEXT("NoComponent"), true);
		return;
	}

	// Waiting for the end of a conversation that is not happening would wait forever, and a
	// graph stuck on a node it will never leave is the worst of the three answers.
	if (!Component->IsInConversationWith(Player))
	{
		TriggerOutput(TEXT("NotInConversation"), true);
		return;
	}

	BoundComponent = Component;
	WaitingForPlayer = Player;
	Component->OnDialogueEnded.AddDynamic(this, &UUWFlowNode_WaitForDialogueEnd::HandleDialogueEnded);
}

void UUWFlowNode_WaitForDialogueEnd::HandleDialogueEnded(AActor* NPCActor, AActor* PlayerActor)
{
	// One NPC can be talking to several players at once, and this node is waiting on one of
	// them. Firing on somebody else's goodbye would open the gate for the wrong person.
	if (PlayerActor != WaitingForPlayer.Get())
	{
		return;
	}

	Cleanup();
	TriggerOutput(TEXT("Ended"), true);
}

void UUWFlowNode_WaitForDialogueEnd::Cleanup()
{
	if (UUWDialogueComponent* Component = BoundComponent.Get())
	{
		Component->OnDialogueEnded.RemoveDynamic(this, &UUWFlowNode_WaitForDialogueEnd::HandleDialogueEnded);
	}
	BoundComponent.Reset();
	WaitingForPlayer.Reset();
}

// ========== Set Dialogue Flag ==========

UUWFlowNode_SetDialogueFlag::UUWFlowNode_SetDialogueFlag()
	: Super()
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Out")),
		FFlowPin(TEXT("NoComponent"))
	};
}

void UUWFlowNode_SetDialogueFlag::ExecuteInput(const FName& PinName)
{
	UUWDialogueComponent* Component = FindDialogueComponent();
	AActor* Player = FindPlayerActor();
	if (!Component || !Player || FlagName.IsNone())
	{
		if (FlagName.IsNone())
		{
			UE_LOG(LogUWFlowNodes, Warning, TEXT("SetDialogueFlag: no FlagName set"));
		}
		TriggerOutput(TEXT("NoComponent"), true);
		return;
	}

	if (bSet)
	{
		Component->SetDialogueFlag(Player, FlagName);
	}
	else
	{
		Component->ClearDialogueFlag(Player, FlagName);
	}

	TriggerOutput(TEXT("Out"), true);
}

#if WITH_EDITOR
FString UUWFlowNode_SetDialogueFlag::GetNodeDescription() const
{
	if (FlagName.IsNone())
	{
		return TEXT("No flag");
	}
	return FString::Printf(TEXT("%s %s"), bSet ? TEXT("Set") : TEXT("Clear"), *FlagName.ToString());
}
#endif

// ========== Branch On Dialogue Flag ==========

UUWFlowNode_BranchOnDialogueFlag::UUWFlowNode_BranchOnDialogueFlag()
	: Super()
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Set")),
		FFlowPin(TEXT("NotSet")),
		FFlowPin(TEXT("NoComponent"))
	};
}

void UUWFlowNode_BranchOnDialogueFlag::ExecuteInput(const FName& PinName)
{
	UUWDialogueComponent* Component = FindDialogueComponent();
	AActor* Player = FindPlayerActor();
	if (!Component || !Player || FlagName.IsNone())
	{
		if (FlagName.IsNone())
		{
			UE_LOG(LogUWFlowNodes, Warning, TEXT("BranchOnDialogueFlag: no FlagName set"));
		}
		TriggerOutput(TEXT("NoComponent"), true);
		return;
	}

	TriggerOutput(Component->HasDialogueFlag(Player, FlagName) ? TEXT("Set") : TEXT("NotSet"), true);
}

#if WITH_EDITOR
FString UUWFlowNode_BranchOnDialogueFlag::GetNodeDescription() const
{
	return FlagName.IsNone() ? TEXT("No flag") : FlagName.ToString();
}
#endif
