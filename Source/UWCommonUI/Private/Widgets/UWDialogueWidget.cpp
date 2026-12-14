// Copyright NALWorlds Team. All Rights Reserved.

#include "Widgets/UWDialogueWidget.h"

#include "Dialogue/UWDialogueComponent.h"
#include "Dialogue/UWDialogueSubsystem.h"
#include "Dialogue/UWDialogueTree.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

// ============================================================================
// UUWDialogueWidget
// ============================================================================

UUWDialogueWidget::UUWDialogueWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UUWDialogueWidget::BindToDialogueComponent(UUWDialogueComponent* InComponent, AActor* InPlayerActor)
{
	UnbindFromDialogueComponent();

	if (!InComponent || !InPlayerActor)
	{
		return;
	}

	BoundComponent = InComponent;
	BoundPlayerActor = InPlayerActor;

	InComponent->OnDialogueStarted.AddDynamic(this, &UUWDialogueWidget::HandleDialogueStarted);
	InComponent->OnDialogueNodeEntered.AddDynamic(this, &UUWDialogueWidget::HandleNodeEntered);
	InComponent->OnDialogueEnded.AddDynamic(this, &UUWDialogueWidget::HandleDialogueEnded);

	// A widget opened onto a conversation already in progress - the ordinary case, since the
	// UI is usually shown in response to the dialogue starting - must draw the current line
	// rather than waiting for the next event, which may never come on a one-line greeting.
	if (InComponent->IsInConversationWith(InPlayerActor))
	{
		OnDialogueOpened(InComponent->GetActiveTree(InPlayerActor));
		RefreshFromComponent();
	}
}

bool UUWDialogueWidget::BindToActiveConversation(AActor* InPlayerActor)
{
	if (!InPlayerActor)
	{
		return false;
	}

	const UWorld* World = InPlayerActor->GetWorld();
	const UUWDialogueSubsystem* Subsystem = World ? World->GetSubsystem<UUWDialogueSubsystem>() : nullptr;
	if (!Subsystem)
	{
		return false;
	}

	AActor* Partner = Subsystem->GetConversationPartner(InPlayerActor);
	UUWDialogueComponent* Component = Partner ? Partner->FindComponentByClass<UUWDialogueComponent>() : nullptr;
	if (!Component)
	{
		return false;
	}

	BindToDialogueComponent(Component, InPlayerActor);
	return true;
}

void UUWDialogueWidget::UnbindFromDialogueComponent()
{
	if (UUWDialogueComponent* Component = BoundComponent.Get())
	{
		Component->OnDialogueStarted.RemoveDynamic(this, &UUWDialogueWidget::HandleDialogueStarted);
		Component->OnDialogueNodeEntered.RemoveDynamic(this, &UUWDialogueWidget::HandleNodeEntered);
		Component->OnDialogueEnded.RemoveDynamic(this, &UUWDialogueWidget::HandleDialogueEnded);
	}

	BoundComponent.Reset();
	BoundPlayerActor.Reset();
	DisplayedResponses.Reset();
}

void UUWDialogueWidget::NativeOnDeactivated()
{
	// A widget that stays bound while hidden keeps answering a conversation nobody can see.
	UnbindFromDialogueComponent();
	Super::NativeOnDeactivated();
}

bool UUWDialogueWidget::IsOurConversation(AActor* PlayerActor) const
{
	return PlayerActor != nullptr && PlayerActor == BoundPlayerActor.Get();
}

// ========== What to draw ==========

bool UUWDialogueWidget::GetCurrentLine(FUWDialogueNode& OutNode) const
{
	UUWDialogueComponent* Component = BoundComponent.Get();
	AActor* Player = BoundPlayerActor.Get();
	if (!Component || !Player)
	{
		return false;
	}

	return Component->GetCurrentDialogueNode(Player, OutNode);
}

void UUWDialogueWidget::RefreshFromComponent()
{
	UUWDialogueComponent* Component = BoundComponent.Get();
	AActor* Player = BoundPlayerActor.Get();

	FUWDialogueNode Node;
	if (!Component || !Player || !Component->GetCurrentDialogueNode(Player, Node))
	{
		DisplayedResponses.Reset();
		return;
	}

	DisplayedResponses = Component->GetAvailableResponses(Player);
	OnLineChanged(Node, DisplayedResponses);
}

// ========== Driving the conversation ==========

bool UUWDialogueWidget::SelectDisplayedResponse(int32 Index)
{
	UUWDialogueComponent* Component = BoundComponent.Get();
	AActor* Player = BoundPlayerActor.Get();
	if (!Component || !Player || !DisplayedResponses.IsValidIndex(Index))
	{
		return false;
	}

	// The check the whole snapshot exists for. Comparing the target node and the text is
	// enough: two responses that lead to the same node with the same words are the same
	// choice from the player's side, whichever of them is taken.
	const TArray<FUWDialogueResponse> LiveResponses = Component->GetAvailableResponses(Player);
	const FUWDialogueResponse& Displayed = DisplayedResponses[Index];

	const bool bStillThere =
		LiveResponses.IsValidIndex(Index)
		&& LiveResponses[Index].TargetNodeID == Displayed.TargetNodeID
		&& LiveResponses[Index].ResponseText.EqualTo(Displayed.ResponseText);

	if (!bStillThere)
	{
		RefreshFromComponent();
		OnStaleResponseRejected(Index);
		return false;
	}

	return Component->SelectResponse(Player, Index);
}

bool UUWDialogueWidget::AdvanceLine()
{
	UUWDialogueComponent* Component = BoundComponent.Get();
	AActor* Player = BoundPlayerActor.Get();
	if (!Component || !Player)
	{
		return false;
	}

	FUWDialogueNode Node;
	if (!Component->GetCurrentDialogueNode(Player, Node))
	{
		return false;
	}

	// A line with choices is answered, never skipped: advancing past it would take its
	// NextNodeID (usually None, which ends the conversation) and throw the choice away.
	if (Node.Responses.Num() > 0)
	{
		return false;
	}

	Component->AdvanceToNode(Player, Node.NextNodeID);
	return true;
}

void UUWDialogueWidget::EndDialogue()
{
	UUWDialogueComponent* Component = BoundComponent.Get();
	AActor* Player = BoundPlayerActor.Get();
	if (Component && Player)
	{
		Component->EndDialogue(Player);
	}
}

// ========== Component events ==========

void UUWDialogueWidget::HandleDialogueStarted(AActor* NPCActor, AActor* PlayerActor, UUWDialogueTree* Tree)
{
	if (!IsOurConversation(PlayerActor))
	{
		return;
	}

	// Announce, but do not draw: UUWDialogueComponent broadcasts OnDialogueNodeEntered for
	// the entry node immediately after this, and that is what draws. Refreshing here as well
	// would rebuild the response list twice on every conversation, which a UI that animates
	// its buttons in shows as a flicker.
	OnDialogueOpened(Tree);
}

void UUWDialogueWidget::HandleNodeEntered(AActor* NPCActor, AActor* PlayerActor, UUWDialogueTree* Tree, FName NodeID)
{
	if (!IsOurConversation(PlayerActor))
	{
		return;
	}

	RefreshFromComponent();
}

void UUWDialogueWidget::HandleDialogueEnded(AActor* NPCActor, AActor* PlayerActor)
{
	if (!IsOurConversation(PlayerActor))
	{
		return;
	}

	DisplayedResponses.Reset();
	OnDialogueClosed();
}

// ========== Blueprint defaults ==========

void UUWDialogueWidget::OnDialogueOpened_Implementation(UUWDialogueTree* Tree)
{
}

void UUWDialogueWidget::OnLineChanged_Implementation(const FUWDialogueNode& Node,
	const TArray<FUWDialogueResponse>& Responses)
{
}

void UUWDialogueWidget::OnDialogueClosed_Implementation()
{
}

void UUWDialogueWidget::OnStaleResponseRejected_Implementation(int32 Index)
{
}

// ============================================================================
// UUWDialogueResponseWidget
// ============================================================================

void UUWDialogueResponseWidget::SetResponse(const FUWDialogueResponse& InResponse, int32 InIndex)
{
	Response = InResponse;
	ResponseIndex = InIndex;
	OnResponseSet(InResponse, InIndex);
}

void UUWDialogueResponseWidget::OnResponseSet_Implementation(const FUWDialogueResponse& InResponse, int32 InIndex)
{
}
