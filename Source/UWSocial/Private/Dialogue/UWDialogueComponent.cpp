// Copyright NALWorlds Team. All Rights Reserved.

#include "Dialogue/UWDialogueComponent.h"
#include "Dialogue/UWDialogueTree.h"
#include "Dialogue/UWDialogueSubsystem.h"
#include "UWSocial.h"

#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

DEFINE_LOG_CATEGORY_STATIC(LogUWDialogueComp, Log, All);

// Static empty set for safe const ref returns
const TSet<FName> UUWDialogueComponent::EmptyFlagSet;

// ============================================================================
// Constructor
// ============================================================================

UUWDialogueComponent::UUWDialogueComponent()
{
	// Ticks only while actually facing somebody: a town full of idle NPCs pays nothing.
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	SetIsReplicatedByDefault(true);
}

// ============================================================================
// Lifecycle
// ============================================================================

void UUWDialogueComponent::BeginPlay()
{
	Super::BeginPlay();

	// Sort dialogue trees by priority (highest first) so SelectBestTree iterates in order
	DialogueTrees.Sort([](const UUWDialogueTree& A, const UUWDialogueTree& B)
	{
		return A.Priority > B.Priority;
	});

	UE_LOG(LogUWDialogueComp, Verbose, TEXT("UWDialogueComponent on '%s' initialized with %d dialogue trees"),
		*GetOwner()->GetName(), DialogueTrees.Num());
}

void UUWDialogueComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// End all active conversations when the NPC is destroyed/removed
	TArray<FString> ActiveKeys;
	ActiveConversations.GetKeys(ActiveKeys);
	for (const FString& Key : ActiveKeys)
	{
		FUWActiveConversation& Conv = ActiveConversations[Key];
		if (Conv.PlayerActor.IsValid())
		{
			EndDialogue(Conv.PlayerActor.Get());
		}
	}

	Super::EndPlay(EndPlayReason);
}

void UUWDialogueComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	UpdateFacing(DeltaTime);
}

void UUWDialogueComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	// DialogueTrees are data assets and don't need replication
	// Active conversation state is managed by the subsystem (server-side)
}

// ============================================================================
// Player Key
// ============================================================================

FString UUWDialogueComponent::GetPlayerKey(AActor* PlayerActor)
{
	if (!PlayerActor)
	{
		return FString();
	}

	if (APawn* Pawn = Cast<APawn>(PlayerActor))
	{
		if (APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
		{
			if (APlayerState* PS = PC->PlayerState)
			{
				return PS->GetUniqueId().ToString();
			}
		}
	}

	return PlayerActor->GetName();
}

// ============================================================================
// Dialogue Flow
// ============================================================================

bool UUWDialogueComponent::StartDialogue(AActor* PlayerActor)
{
	UUWDialogueTree* BestTree = SelectBestTree(PlayerActor);
	if (!BestTree)
	{
		UE_LOG(LogUWDialogueComp, Log, TEXT("No available dialogue tree for player '%s' on NPC '%s'"),
			PlayerActor ? *PlayerActor->GetName() : TEXT("null"), *GetOwner()->GetName());
		return false;
	}

	return StartDialogueWithTree(PlayerActor, BestTree);
}

bool UUWDialogueComponent::StartDialogueWithTree(AActor* PlayerActor, UUWDialogueTree* Tree)
{
	if (!PlayerActor || !Tree)
	{
		return false;
	}

	// Deliberately NOT CanStartDialogue: that one ends by asking SelectBestTree whether the
	// NPC has anything of its OWN to say, and this entry point exists to override exactly
	// that - a scripted moment pins a tree the NPC does not carry in its list. What still
	// has to hold is everything unrelated to selection, plus the forced tree's own one-shot
	// and cooldown record, which EndDialogue writes for it either way.
	if (!CanTalkTo(PlayerActor) || !IsTreeAvailable(PlayerActor, Tree))
	{
		UE_LOG(LogUWDialogueComp, Warning, TEXT("Cannot start dialogue: preconditions not met"));
		return false;
	}

	UUWDialogueSubsystem* Subsystem = GetDialogueSubsystem();
	if (!Subsystem)
	{
		UE_LOG(LogUWDialogueComp, Warning, TEXT("Cannot start dialogue: UWDialogueSubsystem not available"));
		return false;
	}

	const FString PlayerKey = GetPlayerKey(PlayerActor);

	// Get combined flags: persistent + conversation-scoped
	const TSet<FName>& PFlags = GetDialogueFlags(PlayerActor);

	// Find best entry node
	const FUWDialogueNode* EntryNode = Tree->FindBestEntryNode(GetOwner(), PlayerActor, PFlags);
	if (!EntryNode)
	{
		UE_LOG(LogUWDialogueComp, Warning, TEXT("No valid entry node found in tree '%s' for player '%s'"),
			*Tree->DialogueID.ToString(), *PlayerKey);
		return false;
	}

	// Register with subsystem
	const FGuid ConversationID = Subsystem->RegisterConversation(Tree, GetOwner(), PlayerActor, EntryNode->NodeID);
	if (!ConversationID.IsValid())
	{
		return false;
	}

	// Store in our local active conversations map
	FUWActiveConversation LocalConv;
	LocalConv.ConversationID = ConversationID;
	LocalConv.DialogueTree = Tree;
	LocalConv.NPCActor = GetOwner();
	LocalConv.PlayerActor = PlayerActor;
	LocalConv.CurrentNodeID = EntryNode->NodeID;
	LocalConv.StartTime = GetWorld()->GetTimeSeconds();
	ActiveConversations.Add(PlayerKey, LocalConv);

	// Execute OnEnter effects of the entry node
	if (EntryNode->OnEnterEffects.Num() > 0)
	{
		Subsystem->ExecuteEffects(EntryNode->OnEnterEffects, GetOwner(), PlayerActor, ConversationID);
	}

	// Turn to the player before anything is said, so the first line is not delivered to
	// the back of the NPC's head.
	BeginFacing(PlayerActor);

	// Fire delegates
	OnDialogueStarted.Broadcast(GetOwner(), PlayerActor, Tree);
	OnDialogueNodeEntered.Broadcast(GetOwner(), PlayerActor, Tree, EntryNode->NodeID);
	K2_OnDialogueStarted(PlayerActor, Tree);
	K2_OnNodeEntered(PlayerActor, EntryNode->NodeID);

	UE_LOG(LogUWDialogueComp, Log, TEXT("Dialogue started: NPC='%s' Player='%s' Tree='%s' EntryNode='%s'"),
		*GetOwner()->GetName(), *PlayerKey, *Tree->DialogueID.ToString(), *EntryNode->NodeID.ToString());

	return true;
}

void UUWDialogueComponent::AdvanceToNode(AActor* PlayerActor, FName NodeID)
{
	if (!PlayerActor)
	{
		return;
	}

	const FString PlayerKey = GetPlayerKey(PlayerActor);
	FUWActiveConversation* Conv = ActiveConversations.Find(PlayerKey);
	if (!Conv || !Conv->DialogueTree)
	{
		return;
	}

	UUWDialogueSubsystem* Subsystem = GetDialogueSubsystem();
	if (!Subsystem)
	{
		return;
	}

	// Execute OnExit effects of current node
	const FUWDialogueNode* CurrentNode = Conv->DialogueTree->FindNode(Conv->CurrentNodeID);
	if (CurrentNode && CurrentNode->OnExitEffects.Num() > 0)
	{
		Subsystem->ExecuteEffects(CurrentNode->OnExitEffects, GetOwner(), PlayerActor, Conv->ConversationID);
	}

	// If target is NAME_None, end the dialogue
	if (NodeID.IsNone())
	{
		EndDialogue(PlayerActor);
		return;
	}

	// Find target node
	const FUWDialogueNode* NextNode = Conv->DialogueTree->FindNode(NodeID);
	if (!NextNode)
	{
		UE_LOG(LogUWDialogueComp, Warning, TEXT("Advance to node '%s' failed — node not found in tree '%s'"),
			*NodeID.ToString(), *Conv->DialogueTree->DialogueID.ToString());
		EndDialogue(PlayerActor);
		return;
	}

	// Update state
	Conv->CurrentNodeID = NodeID;
	Subsystem->SetCurrentNode(PlayerActor, NodeID);

	// Execute OnEnter effects of new node
	if (NextNode->OnEnterEffects.Num() > 0)
	{
		Subsystem->ExecuteEffects(NextNode->OnEnterEffects, GetOwner(), PlayerActor, Conv->ConversationID);
	}

	// Fire delegate
	OnDialogueNodeEntered.Broadcast(GetOwner(), PlayerActor, Conv->DialogueTree, NodeID);
	K2_OnNodeEntered(PlayerActor, NodeID);

	UE_LOG(LogUWDialogueComp, Verbose, TEXT("Advanced to node '%s' for player '%s'"),
		*NodeID.ToString(), *PlayerKey);

	// If this is a pass-through node (no responses, has NextNodeID), handle auto-advance
	if (NextNode->Responses.Num() == 0 && !NextNode->NextNodeID.IsNone())
	{
		if (NextNode->AutoAdvanceDelay > 0.0f)
		{
			// Schedule delayed advance
			FTimerHandle TimerHandle;
			TWeakObjectPtr<UUWDialogueComponent> WeakThis(this);
			TWeakObjectPtr<AActor> WeakPlayer(PlayerActor);
			FName TargetNode = NextNode->NextNodeID;

			GetWorld()->GetTimerManager().SetTimer(TimerHandle, [WeakThis, WeakPlayer, TargetNode]()
			{
				if (WeakThis.IsValid() && WeakPlayer.IsValid())
				{
					WeakThis->AdvanceToNode(WeakPlayer.Get(), TargetNode);
				}
			}, NextNode->AutoAdvanceDelay, false);
		}
		// If delay is 0, the UI is expected to call AdvanceToNode or the player clicks to continue
	}
	else if (NextNode->Responses.Num() == 0 && NextNode->NextNodeID.IsNone())
	{
		// Terminal node with no responses and no next — end dialogue
		EndDialogue(PlayerActor);
	}
}

bool UUWDialogueComponent::SelectResponse(AActor* PlayerActor, int32 ResponseIndex)
{
	if (!PlayerActor)
	{
		return false;
	}

	const FString PlayerKey = GetPlayerKey(PlayerActor);
	FUWActiveConversation* Conv = ActiveConversations.Find(PlayerKey);
	if (!Conv || !Conv->DialogueTree)
	{
		UE_LOG(LogUWDialogueComp, Warning, TEXT("SelectResponse: no active conversation for player '%s'"), *PlayerKey);
		return false;
	}

	const FUWDialogueNode* CurrentNode = Conv->DialogueTree->FindNode(Conv->CurrentNodeID);
	if (!CurrentNode)
	{
		return false;
	}

	// Get available (condition-filtered) responses
	TArray<FUWDialogueResponse> AvailableResponses = GetAvailableResponses(PlayerActor);
	if (!AvailableResponses.IsValidIndex(ResponseIndex))
	{
		UE_LOG(LogUWDialogueComp, Warning, TEXT("SelectResponse: invalid index %d (available: %d)"),
			ResponseIndex, AvailableResponses.Num());
		return false;
	}

	const FUWDialogueResponse& Response = AvailableResponses[ResponseIndex];

	UUWDialogueSubsystem* Subsystem = GetDialogueSubsystem();
	if (!Subsystem)
	{
		return false;
	}

	// Execute response effects
	if (Response.Effects.Num() > 0)
	{
		Subsystem->ExecuteEffects(Response.Effects, GetOwner(), PlayerActor, Conv->ConversationID);
	}

	// Fire delegate
	OnDialogueResponseSelected.Broadcast(GetOwner(), PlayerActor, Conv->CurrentNodeID, ResponseIndex);

	UE_LOG(LogUWDialogueComp, Verbose, TEXT("Player '%s' selected response %d -> target '%s'"),
		*PlayerKey, ResponseIndex, *Response.TargetNodeID.ToString());

	// Advance to target node
	AdvanceToNode(PlayerActor, Response.TargetNodeID);

	return true;
}

void UUWDialogueComponent::EndDialogue(AActor* PlayerActor)
{
	if (!PlayerActor)
	{
		return;
	}

	const FString PlayerKey = GetPlayerKey(PlayerActor);
	FUWActiveConversation* Conv = ActiveConversations.Find(PlayerKey);
	if (!Conv)
	{
		return;
	}

	UUWDialogueSubsystem* Subsystem = GetDialogueSubsystem();

	// Execute OnExit effects of current node
	if (Conv->DialogueTree)
	{
		const FUWDialogueNode* CurrentNode = Conv->DialogueTree->FindNode(Conv->CurrentNodeID);
		if (CurrentNode && CurrentNode->OnExitEffects.Num() > 0 && Subsystem)
		{
			Subsystem->ExecuteEffects(CurrentNode->OnExitEffects, GetOwner(), PlayerActor, Conv->ConversationID);
		}
	}

	// Merge conversation flags into persistent flags
	for (const FName& Flag : Conv->ConversationFlags)
	{
		PersistentFlags.FindOrAdd(PlayerKey).Add(Flag);
	}

	// Record one-shot/cooldown
	if (Conv->DialogueTree)
	{
		RecordTreeCompletion(PlayerActor, Conv->DialogueTree);
	}

	// Unregister from subsystem
	if (Subsystem)
	{
		Subsystem->UnregisterConversation(PlayerActor);
	}

	// Remove local tracking
	ActiveConversations.Remove(PlayerKey);

	// After the removal, so the search for "anyone still talking" cannot pick the player
	// whose conversation just ended.
	StopFacing(PlayerActor);

	// Fire delegates
	OnDialogueEnded.Broadcast(GetOwner(), PlayerActor);
	K2_OnDialogueEnded(PlayerActor);

	UE_LOG(LogUWDialogueComp, Log, TEXT("Dialogue ended: NPC='%s' Player='%s'"),
		*GetOwner()->GetName(), *PlayerKey);
}

// ============================================================================
// State Queries
// ============================================================================

bool UUWDialogueComponent::IsInConversation() const
{
	return ActiveConversations.Num() > 0;
}

bool UUWDialogueComponent::IsInConversationWith(AActor* PlayerActor) const
{
	const FString PlayerKey = GetPlayerKey(PlayerActor);
	return ActiveConversations.Contains(PlayerKey);
}

bool UUWDialogueComponent::CanStartDialogue(AActor* PlayerActor) const
{
	// Everything that is not about which tree, plus the question of whether this NPC has
	// anything of its own to say.
	return CanTalkTo(PlayerActor) && SelectBestTree(PlayerActor) != nullptr;
}

bool UUWDialogueComponent::CanTalkTo(AActor* PlayerActor) const
{
	if (!PlayerActor || !GetOwner())
	{
		return false;
	}

	// Check if player is already in a conversation anywhere
	const UUWDialogueSubsystem* Subsystem = GetOwner()->GetWorld()
		? GetOwner()->GetWorld()->GetSubsystem<UUWDialogueSubsystem>()
		: nullptr;

	if (Subsystem && Subsystem->IsPlayerInConversation(PlayerActor))
	{
		return false;
	}

	// Check if already talking to this player
	if (IsInConversationWith(PlayerActor))
	{
		return false;
	}

	// Check range
	if (MaxConversationRange > 0.0f)
	{
		const float Distance = FVector::Dist(GetOwner()->GetActorLocation(), PlayerActor->GetActorLocation());
		if (Distance > MaxConversationRange)
		{
			return false;
		}
	}

	return true;
}

UUWDialogueTree* UUWDialogueComponent::GetActiveTree(AActor* PlayerActor) const
{
	const FString PlayerKey = GetPlayerKey(PlayerActor);
	const FUWActiveConversation* Conv = ActiveConversations.Find(PlayerKey);
	return Conv ? Conv->DialogueTree : nullptr;
}

FName UUWDialogueComponent::GetCurrentNodeID(AActor* PlayerActor) const
{
	const FString PlayerKey = GetPlayerKey(PlayerActor);
	const FUWActiveConversation* Conv = ActiveConversations.Find(PlayerKey);
	return Conv ? Conv->CurrentNodeID : NAME_None;
}

TArray<FUWDialogueResponse> UUWDialogueComponent::GetAvailableResponses(AActor* PlayerActor) const
{
	TArray<FUWDialogueResponse> Result;

	const FString PlayerKey = GetPlayerKey(PlayerActor);
	const FUWActiveConversation* Conv = ActiveConversations.Find(PlayerKey);
	if (!Conv || !Conv->DialogueTree)
	{
		return Result;
	}

	const FUWDialogueNode* Node = Conv->DialogueTree->FindNode(Conv->CurrentNodeID);
	if (!Node)
	{
		return Result;
	}

	const UUWDialogueSubsystem* Subsystem = GetOwner()->GetWorld()
		? GetOwner()->GetWorld()->GetSubsystem<UUWDialogueSubsystem>()
		: nullptr;

	if (!Subsystem)
	{
		return Result;
	}

	// Combine persistent + conversation flags for condition evaluation
	TSet<FName> CombinedFlags;
	const TSet<FName>* PFlags = PersistentFlags.Find(PlayerKey);
	if (PFlags)
	{
		CombinedFlags = *PFlags;
	}
	CombinedFlags.Append(Conv->ConversationFlags);

	for (const FUWDialogueResponse& Response : Node->Responses)
	{
		if (Response.Conditions.Num() == 0 ||
			Subsystem->EvaluateConditions(Response.Conditions, GetOwner(), PlayerActor, CombinedFlags))
		{
			Result.Add(Response);
		}
	}

	// Sort by priority (higher first), stable within same priority.
	//
	// StableSort, not Sort: TArray::Sort is an introsort and reorders equal elements freely.
	// SortPriority defaults to 0, so equal elements are the NORMAL case - an ordinary node
	// whose responses an author simply listed in order. Worse, this function is called twice
	// per choice: once by the UI to draw the list, and again inside SelectResponse to resolve
	// the index the player clicked. Two unstable sorts of the same equal-priority list can
	// disagree, and the player says one line and hears another.
	Result.StableSort([](const FUWDialogueResponse& A, const FUWDialogueResponse& B)
	{
		return A.SortPriority > B.SortPriority;
	});

	return Result;
}

const FUWDialogueNode* UUWDialogueComponent::GetCurrentNode(AActor* PlayerActor) const
{
	const FString PlayerKey = GetPlayerKey(PlayerActor);
	const FUWActiveConversation* Conv = ActiveConversations.Find(PlayerKey);
	if (!Conv || !Conv->DialogueTree)
	{
		return nullptr;
	}
	return Conv->DialogueTree->FindNode(Conv->CurrentNodeID);
}

bool UUWDialogueComponent::GetCurrentDialogueNode(AActor* PlayerActor, FUWDialogueNode& OutNode) const
{
	const FUWDialogueNode* Node = GetCurrentNode(PlayerActor);
	if (Node)
	{
		OutNode = *Node;
		return true;
	}
	return false;
}

UUWDialogueTree* UUWDialogueComponent::SelectBestTree(AActor* PlayerActor) const
{
	if (!PlayerActor)
	{
		return nullptr;
	}

	const UUWDialogueSubsystem* Subsystem = GetOwner()->GetWorld()
		? GetOwner()->GetWorld()->GetSubsystem<UUWDialogueSubsystem>()
		: nullptr;

	if (!Subsystem)
	{
		return nullptr;
	}

	const FString PlayerKey = GetPlayerKey(PlayerActor);
	const TSet<FName>* PFlags = PersistentFlags.Find(PlayerKey);
	TSet<FName> FlagsForEval;
	if (PFlags)
	{
		FlagsForEval = *PFlags;
	}

	for (const TObjectPtr<UUWDialogueTree>& Tree : DialogueTrees)
	{
		if (!Tree)
		{
			continue;
		}

		// Check availability (one-shot, cooldowns)
		if (!IsTreeAvailable(PlayerActor, Tree))
		{
			continue;
		}

		// Check tree-level availability conditions
		if (Tree->AvailabilityConditions.Num() > 0)
		{
			if (!Subsystem->EvaluateConditions(Tree->AvailabilityConditions, GetOwner(), PlayerActor, FlagsForEval))
			{
				continue;
			}
		}

		// Check if tree has at least one valid entry node
		const FUWDialogueNode* EntryNode = Tree->FindBestEntryNode(GetOwner(), PlayerActor, FlagsForEval);
		if (EntryNode)
		{
			return Tree;
		}
	}

	return nullptr;
}

// ============================================================================
// Dialogue Flags
// ============================================================================

bool UUWDialogueComponent::HasDialogueFlag(AActor* PlayerActor, FName FlagName) const
{
	const FString PlayerKey = GetPlayerKey(PlayerActor);

	// Check persistent flags
	const TSet<FName>* PFlags = PersistentFlags.Find(PlayerKey);
	if (PFlags && PFlags->Contains(FlagName))
	{
		return true;
	}

	// Check active conversation flags
	const FUWActiveConversation* Conv = ActiveConversations.Find(PlayerKey);
	if (Conv && Conv->ConversationFlags.Contains(FlagName))
	{
		return true;
	}

	return false;
}

void UUWDialogueComponent::SetDialogueFlag(AActor* PlayerActor, FName FlagName)
{
	const FString PlayerKey = GetPlayerKey(PlayerActor);
	PersistentFlags.FindOrAdd(PlayerKey).Add(FlagName);
}

void UUWDialogueComponent::ClearDialogueFlag(AActor* PlayerActor, FName FlagName)
{
	const FString PlayerKey = GetPlayerKey(PlayerActor);
	TSet<FName>* PFlags = PersistentFlags.Find(PlayerKey);
	if (PFlags)
	{
		PFlags->Remove(FlagName);
	}
}

const TSet<FName>& UUWDialogueComponent::GetDialogueFlags(AActor* PlayerActor) const
{
	const FString PlayerKey = GetPlayerKey(PlayerActor);
	const TSet<FName>* PFlags = PersistentFlags.Find(PlayerKey);
	return PFlags ? *PFlags : EmptyFlagSet;
}

// ============================================================================
// Tree Availability
// ============================================================================

bool UUWDialogueComponent::IsTreeAvailable(AActor* PlayerActor, const UUWDialogueTree* Tree) const
{
	if (!Tree || !PlayerActor)
	{
		return false;
	}

	const FString PlayerKey = GetPlayerKey(PlayerActor);

	// Check one-shot
	if (Tree->bOneShot)
	{
		const TSet<FName>* CompletedTrees = CompletedOneShotTrees.Find(PlayerKey);
		if (CompletedTrees && CompletedTrees->Contains(Tree->DialogueID))
		{
			return false;
		}
	}

	// Check cooldown
	if (Tree->ReplayCooldown > 0.0f && !Tree->bOneShot)
	{
		const TMap<FName, double>* Cooldowns = TreeCooldowns.Find(PlayerKey);
		if (Cooldowns)
		{
			const double* CooldownEnd = Cooldowns->Find(Tree->DialogueID);
			if (CooldownEnd)
			{
				const double CurrentTime = GetOwner()->GetWorld() ? GetOwner()->GetWorld()->GetTimeSeconds() : 0.0;
				if (CurrentTime < *CooldownEnd)
				{
					return false;
				}
			}
		}
	}

	return true;
}

void UUWDialogueComponent::RecordTreeCompletion(AActor* PlayerActor, const UUWDialogueTree* Tree)
{
	if (!Tree || !PlayerActor)
	{
		return;
	}

	const FString PlayerKey = GetPlayerKey(PlayerActor);

	// Record one-shot
	if (Tree->bOneShot)
	{
		CompletedOneShotTrees.FindOrAdd(PlayerKey).Add(Tree->DialogueID);
	}

	// Record cooldown
	if (Tree->ReplayCooldown > 0.0f && !Tree->bOneShot)
	{
		const double CurrentTime = GetOwner()->GetWorld() ? GetOwner()->GetWorld()->GetTimeSeconds() : 0.0;
		TreeCooldowns.FindOrAdd(PlayerKey).Add(Tree->DialogueID, CurrentTime + Tree->ReplayCooldown);
	}
}

// ============================================================================
// Subsystem Access
// ============================================================================

UUWDialogueSubsystem* UUWDialogueComponent::GetDialogueSubsystem() const
{
	if (!GetOwner() || !GetOwner()->GetWorld())
	{
		return nullptr;
	}
	return GetOwner()->GetWorld()->GetSubsystem<UUWDialogueSubsystem>();
}

// ============================================================================
// Facing
// ============================================================================

void UUWDialogueComponent::BeginFacing(AActor* PlayerActor)
{
	if (!bFacePlayerDuringDialogue || !PlayerActor || !GetOwner())
	{
		return;
	}

	FacingTarget = PlayerActor;
	SetComponentTickEnabled(true);

	// One step with no time elapsed: a zero turn rate lands on the player before the UI
	// draws its first line, a real turn rate starts from where the NPC was standing.
	UpdateFacing(0.0f);
}

void UUWDialogueComponent::StopFacing(AActor* PlayerActor)
{
	if (FacingTarget.Get() != PlayerActor)
	{
		return;
	}

	FacingTarget.Reset();

	// Two players at one innkeeper is legal, so one of them leaving means turning to
	// whoever is still talking.
	for (const TPair<FString, FUWActiveConversation>& Pair : ActiveConversations)
	{
		AActor* Other = Pair.Value.PlayerActor.Get();
		if (Other && Other != PlayerActor)
		{
			BeginFacing(Other);
			return;
		}
	}

	SetComponentTickEnabled(false);
}

bool UUWDialogueComponent::GetDesiredFacingYaw(float& OutYaw) const
{
	const AActor* Owner = GetOwner();
	const AActor* Target = FacingTarget.Get();
	if (!Owner || !Target)
	{
		return false;
	}

	const FVector Delta = Target->GetActorLocation() - Owner->GetActorLocation();
	const FVector Flat(Delta.X, Delta.Y, 0.0);
	if (Flat.IsNearlyZero())
	{
		// Standing in the same spot - there is no direction to face, and normalising this
		// would hand back a yaw of zero, i.e. silently turn the NPC due north.
		return false;
	}

	OutYaw = static_cast<float>(Flat.Rotation().Yaw);
	return true;
}

void UUWDialogueComponent::UpdateFacing(float DeltaTime)
{
	AActor* Owner = GetOwner();
	float DesiredYaw = 0.0f;
	if (!Owner || !bFacePlayerDuringDialogue || !GetDesiredFacingYaw(DesiredYaw))
	{
		// The partner was destroyed, or facing was switched off mid-conversation. Stop
		// rather than keep turning toward a location nobody is at.
		if (!FacingTarget.IsValid() || !bFacePlayerDuringDialogue)
		{
			FacingTarget.Reset();
			SetComponentTickEnabled(false);
		}
		return;
	}

	const FRotator Current = Owner->GetActorRotation();
	const float ToGo = FMath::FindDeltaAngleDegrees(Current.Yaw, DesiredYaw);

	// Rate 0 means snap: a whole turn is allowed in one step, so the clamp never bites.
	const float Step = FacingTurnRate > 0.0f ? FacingTurnRate * DeltaTime : 360.0f;
	const float Applied = FMath::Clamp(ToGo, -Step, Step);
	if (FMath::IsNearlyZero(Applied))
	{
		return;
	}

	Owner->SetActorRotation(FRotator(Current.Pitch, Current.Yaw + Applied, Current.Roll));
}
