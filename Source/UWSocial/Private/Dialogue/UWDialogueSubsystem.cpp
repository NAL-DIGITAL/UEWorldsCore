// Copyright NALWorlds Team. All Rights Reserved.

#include "Dialogue/UWDialogueSubsystem.h"
#include "Dialogue/UWDialogueTree.h"
#include "Dialogue/UWDialogueComponent.h"
#include "UWSocial.h"

// Integration headers — accessed via private dependency
#include "Quest/UWQuestComponent.h"
#include "Quest/UWQuest.h"
#include "Quest/UWQuestTypes.h"
#include "Inventory/UWInventoryComponent.h"
#include "Inventory/UWItem.h"
#include "AI/UWOpinionComponent.h"
#include "AI/UWOpinionTypes.h"
#include "Primitives/UWPrimitive.h"

#include "GameplayTagAssetInterface.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/PlayerController.h"

DEFINE_LOG_CATEGORY_STATIC(LogUWDialogue, Log, All);

// ============================================================================
// Static Get
// ============================================================================

UUWDialogueSubsystem* UUWDialogueSubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}

	const UWorld* World = WorldContextObject->GetWorld();
	if (!World)
	{
		return nullptr;
	}

	return World->GetSubsystem<UUWDialogueSubsystem>();
}

// ============================================================================
// Lifecycle
// ============================================================================

void UUWDialogueSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UE_LOG(LogUWDialogue, Log, TEXT("UWDialogueSubsystem initialized"));
}

void UUWDialogueSubsystem::Deinitialize()
{
	ActiveConversations.Empty();
	ConversationHistory.Empty();
	Super::Deinitialize();
	UE_LOG(LogUWDialogue, Log, TEXT("UWDialogueSubsystem deinitialized"));
}

// ============================================================================
// Player Key
// ============================================================================

FString UUWDialogueSubsystem::GetPlayerKey(AActor* PlayerActor)
{
	if (!PlayerActor)
	{
		return FString();
	}

	// For pawns controlled by player controllers, use the PlayerState UniqueId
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

	// Fallback: use the actor's unique name
	return PlayerActor->GetName();
}

// ============================================================================
// Conversation Management
// ============================================================================

FGuid UUWDialogueSubsystem::RegisterConversation(UUWDialogueTree* Tree, AActor* NPCActor, AActor* PlayerActor, FName StartNodeID)
{
	if (!Tree || !NPCActor || !PlayerActor)
	{
		return FGuid();
	}

	const FString PlayerKey = GetPlayerKey(PlayerActor);
	if (PlayerKey.IsEmpty())
	{
		UE_LOG(LogUWDialogue, Warning, TEXT("Cannot register conversation: invalid player key"));
		return FGuid();
	}

	// Prevent simultaneous conversations
	if (ActiveConversations.Contains(PlayerKey))
	{
		UE_LOG(LogUWDialogue, Warning, TEXT("Player '%s' is already in a conversation"), *PlayerKey);
		return FGuid();
	}

	// Check capacity
	if (ActiveConversations.Num() >= MaxSimultaneousConversations)
	{
		UE_LOG(LogUWDialogue, Warning, TEXT("Maximum simultaneous conversations (%d) reached"), MaxSimultaneousConversations);
		return FGuid();
	}

	FUWActiveConversation Conversation;
	Conversation.ConversationID = FGuid::NewGuid();
	Conversation.DialogueTree = Tree;
	Conversation.NPCActor = NPCActor;
	Conversation.PlayerActor = PlayerActor;
	Conversation.CurrentNodeID = StartNodeID;
	Conversation.StartTime = GetWorld()->GetTimeSeconds();

	ActiveConversations.Add(PlayerKey, Conversation);

	OnAnyDialogueStarted.Broadcast(NPCActor, PlayerActor, Tree);

	UE_LOG(LogUWDialogue, Log, TEXT("Registered conversation: Tree='%s' NPC='%s' Player='%s' StartNode='%s'"),
		*Tree->DialogueID.ToString(), *NPCActor->GetName(), *PlayerKey, *StartNodeID.ToString());

	return Conversation.ConversationID;
}

void UUWDialogueSubsystem::UnregisterConversation(AActor* PlayerActor)
{
	const FString PlayerKey = GetPlayerKey(PlayerActor);
	if (PlayerKey.IsEmpty())
	{
		return;
	}

	FUWActiveConversation* Conversation = ActiveConversations.Find(PlayerKey);
	if (!Conversation)
	{
		return;
	}

	AActor* NPCActor = Conversation->NPCActor.Get();

	// Record in history before removing
	RecordConversationHistory(*Conversation);

	OnAnyDialogueEnded.Broadcast(NPCActor, PlayerActor);

	UE_LOG(LogUWDialogue, Log, TEXT("Unregistered conversation for player '%s'"), *PlayerKey);

	ActiveConversations.Remove(PlayerKey);
}

FUWActiveConversation* UUWDialogueSubsystem::GetActiveConversation(AActor* PlayerActor)
{
	const FString PlayerKey = GetPlayerKey(PlayerActor);
	return ActiveConversations.Find(PlayerKey);
}

const FUWActiveConversation* UUWDialogueSubsystem::GetActiveConversation(AActor* PlayerActor) const
{
	const FString PlayerKey = GetPlayerKey(PlayerActor);
	return ActiveConversations.Find(PlayerKey);
}

bool UUWDialogueSubsystem::IsPlayerInConversation(AActor* PlayerActor) const
{
	return GetActiveConversation(PlayerActor) != nullptr;
}

AActor* UUWDialogueSubsystem::GetConversationPartner(AActor* PlayerActor) const
{
	const FUWActiveConversation* Conversation = GetActiveConversation(PlayerActor);
	if (Conversation && Conversation->NPCActor.IsValid())
	{
		return Conversation->NPCActor.Get();
	}
	return nullptr;
}

void UUWDialogueSubsystem::SetCurrentNode(AActor* PlayerActor, FName NodeID)
{
	FUWActiveConversation* Conversation = GetActiveConversation(PlayerActor);
	if (Conversation)
	{
		Conversation->CurrentNodeID = NodeID;
	}
}

// ============================================================================
// Condition Evaluation — Blueprint wrapper
// ============================================================================

bool UUWDialogueSubsystem::EvaluateDialogueCondition(const FUWDialogueCondition& Condition, AActor* NPCActor, AActor* PlayerActor) const
{
	// Use flags from active conversation if available
	TSet<FName> Flags;
	const FUWActiveConversation* Conv = GetActiveConversation(PlayerActor);
	if (Conv)
	{
		Flags = Conv->ConversationFlags;
	}
	return EvaluateCondition(Condition, NPCActor, PlayerActor, Flags);
}

// ============================================================================
// Condition Evaluation — Dispatcher
// ============================================================================

bool UUWDialogueSubsystem::EvaluateCondition(const FUWDialogueCondition& Condition, AActor* NPCActor, AActor* PlayerActor, const TSet<FName>& DialogueFlags) const
{
	bool bResult = false;

	switch (Condition.ConditionType)
	{
	case EUWDialogueConditionType::None:
		bResult = true;
		break;

	case EUWDialogueConditionType::HasGameplayTag:
		bResult = EvaluateCondition_HasGameplayTag(Condition, PlayerActor);
		break;

	case EUWDialogueConditionType::QuestState:
		bResult = EvaluateCondition_QuestState(Condition, PlayerActor);
		break;

	case EUWDialogueConditionType::HasItem:
		bResult = EvaluateCondition_HasItem(Condition, PlayerActor);
		break;

	case EUWDialogueConditionType::OpinionAbove:
		bResult = EvaluateCondition_Opinion(Condition, NPCActor, PlayerActor, true);
		break;

	case EUWDialogueConditionType::OpinionBelow:
		bResult = EvaluateCondition_Opinion(Condition, NPCActor, PlayerActor, false);
		break;

	case EUWDialogueConditionType::DialogueFlag:
		bResult = EvaluateCondition_DialogueFlag(Condition, DialogueFlags);
		break;

	case EUWDialogueConditionType::NPCHasTag:
		bResult = EvaluateCondition_NPCHasTag(Condition, NPCActor);
		break;
	}

	// Apply inversion
	return Condition.bInvert ? !bResult : bResult;
}

bool UUWDialogueSubsystem::EvaluateConditions(const TArray<FUWDialogueCondition>& Conditions, AActor* NPCActor, AActor* PlayerActor, const TSet<FName>& DialogueFlags) const
{
	for (const FUWDialogueCondition& Condition : Conditions)
	{
		if (!EvaluateCondition(Condition, NPCActor, PlayerActor, DialogueFlags))
		{
			return false;
		}
	}
	return true;
}

// ============================================================================
// Condition Evaluation — Individual Checks
// ============================================================================

bool UUWDialogueSubsystem::EvaluateCondition_HasGameplayTag(const FUWDialogueCondition& Condition, AActor* PlayerActor) const
{
	if (!PlayerActor || !Condition.RequiredTag.IsValid())
	{
		return false;
	}

	// Check IGameplayTagAssetInterface on the player actor
	if (IGameplayTagAssetInterface* TagInterface = Cast<IGameplayTagAssetInterface>(PlayerActor))
	{
		FGameplayTagContainer OwnedTags;
		TagInterface->GetOwnedGameplayTags(OwnedTags);
		return OwnedTags.HasTag(Condition.RequiredTag);
	}

	return false;
}

bool UUWDialogueSubsystem::EvaluateCondition_QuestState(const FUWDialogueCondition& Condition, AActor* PlayerActor) const
{
	if (!PlayerActor)
	{
		return false;
	}

	UUWQuestComponent* QuestComp = PlayerActor->FindComponentByClass<UUWQuestComponent>();
	if (!QuestComp)
	{
		return false;
	}

	UUWQuest* Quest = Condition.QuestAsset.Get();
	if (!Quest)
	{
		// Try loading the soft reference
		Quest = Condition.QuestAsset.LoadSynchronous();
		if (!Quest)
		{
			UE_LOG(LogUWDialogue, Warning, TEXT("Condition QuestAsset failed to load"));
			return false;
		}
	}

	const FString StateStr = Condition.RequiredQuestState.ToString();

	if (StateStr == TEXT("Active") || StateStr == TEXT("active"))
	{
		return QuestComp->IsQuestActive(Quest);
	}
	if (StateStr == TEXT("Completed") || StateStr == TEXT("completed"))
	{
		return QuestComp->IsQuestCompleted(Quest);
	}
	if (StateStr == TEXT("NotStarted") || StateStr == TEXT("notstarted"))
	{
		return !QuestComp->IsQuestActive(Quest) && !QuestComp->IsQuestCompleted(Quest);
	}
	if (StateStr == TEXT("ReadyToComplete") || StateStr == TEXT("readytocomplete"))
	{
		return QuestComp->IsQuestReadyToComplete(Quest);
	}
	if (StateStr == TEXT("CanAccept") || StateStr == TEXT("canaccept"))
	{
		return QuestComp->CanAcceptQuest(Quest);
	}

	UE_LOG(LogUWDialogue, Warning, TEXT("Unknown RequiredQuestState: '%s'. Valid: Active, Completed, NotStarted, ReadyToComplete, CanAccept"), *StateStr);
	return false;
}

bool UUWDialogueSubsystem::EvaluateCondition_HasItem(const FUWDialogueCondition& Condition, AActor* PlayerActor) const
{
	if (!PlayerActor)
	{
		return false;
	}

	UUWInventoryComponent* InventoryComp = PlayerActor->FindComponentByClass<UUWInventoryComponent>();
	if (!InventoryComp)
	{
		return false;
	}

	UUWItem* Item = Condition.ItemAsset.Get();
	if (!Item)
	{
		Item = Condition.ItemAsset.LoadSynchronous();
		if (!Item)
		{
			UE_LOG(LogUWDialogue, Warning, TEXT("Condition ItemAsset failed to load"));
			return false;
		}
	}

	return InventoryComp->HasItem(Item, Condition.RequiredItemCount);
}

bool UUWDialogueSubsystem::EvaluateCondition_Opinion(const FUWDialogueCondition& Condition, AActor* NPCActor, AActor* PlayerActor, bool bAbove) const
{
	if (!NPCActor || !PlayerActor)
	{
		return false;
	}

	UUWOpinionComponent* OpinionComp = NPCActor->FindComponentByClass<UUWOpinionComponent>();
	if (!OpinionComp)
	{
		return false;
	}

	const FUWOpinion Opinion = OpinionComp->GetOpinion(PlayerActor);

	float AxisValue = 0.5f;
	switch (Condition.OpinionAxis)
	{
	case EUWOpinionAxis::Trust:     AxisValue = Opinion.Trust;     break;
	case EUWOpinionAxis::Respect:   AxisValue = Opinion.Respect;   break;
	case EUWOpinionAxis::Fear:      AxisValue = Opinion.Fear;      break;
	case EUWOpinionAxis::Affection: AxisValue = Opinion.Affection; break;
	case EUWOpinionAxis::Rivalry:   AxisValue = Opinion.Rivalry;   break;
	}

	if (bAbove)
	{
		return AxisValue >= Condition.OpinionThreshold;
	}
	else
	{
		return AxisValue <= Condition.OpinionThreshold;
	}
}

bool UUWDialogueSubsystem::EvaluateCondition_DialogueFlag(const FUWDialogueCondition& Condition, const TSet<FName>& DialogueFlags) const
{
	if (Condition.DialogueFlagName.IsNone())
	{
		return false;
	}

	return DialogueFlags.Contains(Condition.DialogueFlagName);
}

bool UUWDialogueSubsystem::EvaluateCondition_NPCHasTag(const FUWDialogueCondition& Condition, AActor* NPCActor) const
{
	if (!NPCActor || !Condition.RequiredTag.IsValid())
	{
		return false;
	}

	if (IGameplayTagAssetInterface* TagInterface = Cast<IGameplayTagAssetInterface>(NPCActor))
	{
		FGameplayTagContainer OwnedTags;
		TagInterface->GetOwnedGameplayTags(OwnedTags);
		return OwnedTags.HasTag(Condition.RequiredTag);
	}

	return false;
}

// ============================================================================
// Effect Execution — Dispatcher
// ============================================================================

void UUWDialogueSubsystem::ExecuteEffect(const FUWDialogueEffect& Effect, AActor* NPCActor, AActor* PlayerActor, const FGuid& ConversationID)
{
	switch (Effect.EffectType)
	{
	case EUWDialogueEffectType::None:
		break;

	case EUWDialogueEffectType::StartQuest:
		ExecuteEffect_Quest(Effect, PlayerActor, true);
		break;

	case EUWDialogueEffectType::CompleteQuest:
		ExecuteEffect_Quest(Effect, PlayerActor, false);
		break;

	case EUWDialogueEffectType::GrantItem:
		ExecuteEffect_Item(Effect, PlayerActor, true);
		break;

	case EUWDialogueEffectType::RemoveItem:
		ExecuteEffect_Item(Effect, PlayerActor, false);
		break;

	case EUWDialogueEffectType::ModifyOpinion:
		ExecuteEffect_ModifyOpinion(Effect, NPCActor, PlayerActor);
		break;

	case EUWDialogueEffectType::GrantTag:
		ExecuteEffect_Tag(Effect, PlayerActor, true);
		break;

	case EUWDialogueEffectType::RemoveTag:
		ExecuteEffect_Tag(Effect, PlayerActor, false);
		break;

	case EUWDialogueEffectType::SetDialogueFlag:
		ExecuteEffect_DialogueFlag(Effect, PlayerActor, ConversationID, true);
		break;

	case EUWDialogueEffectType::ClearDialogueFlag:
		ExecuteEffect_DialogueFlag(Effect, PlayerActor, ConversationID, false);
		break;

	case EUWDialogueEffectType::BroadcastSignal:
		ExecuteEffect_BroadcastSignal(Effect, NPCActor);
		break;

	case EUWDialogueEffectType::ApplyOpinionEvent:
		ExecuteEffect_ApplyOpinionEvent(Effect, NPCActor, PlayerActor);
		break;
	}
}

void UUWDialogueSubsystem::ExecuteEffects(const TArray<FUWDialogueEffect>& Effects, AActor* NPCActor, AActor* PlayerActor, const FGuid& ConversationID)
{
	for (const FUWDialogueEffect& Effect : Effects)
	{
		ExecuteEffect(Effect, NPCActor, PlayerActor, ConversationID);
	}
}

// ============================================================================
// Effect Execution — Individual Effects
// ============================================================================

void UUWDialogueSubsystem::ExecuteEffect_Quest(const FUWDialogueEffect& Effect, AActor* PlayerActor, bool bStart) const
{
	if (!PlayerActor)
	{
		return;
	}

	UUWQuestComponent* QuestComp = PlayerActor->FindComponentByClass<UUWQuestComponent>();
	if (!QuestComp)
	{
		UE_LOG(LogUWDialogue, Warning, TEXT("Cannot execute quest effect: player '%s' has no UWQuestComponent"), *PlayerActor->GetName());
		return;
	}

	UUWQuest* Quest = Effect.QuestAsset.Get();
	if (!Quest)
	{
		Quest = Effect.QuestAsset.LoadSynchronous();
		if (!Quest)
		{
			UE_LOG(LogUWDialogue, Warning, TEXT("Quest effect: QuestAsset failed to load"));
			return;
		}
	}

	if (bStart)
	{
		if (QuestComp->CanAcceptQuest(Quest))
		{
			QuestComp->AcceptQuest(Quest);
			UE_LOG(LogUWDialogue, Log, TEXT("Dialogue effect: Started quest '%s' for player '%s'"),
				*Quest->QuestID.ToString(), *PlayerActor->GetName());
		}
		else
		{
			UE_LOG(LogUWDialogue, Warning, TEXT("Dialogue effect: Cannot start quest '%s' — player cannot accept"),
				*Quest->QuestID.ToString());
		}
	}
	else
	{
		if (QuestComp->IsQuestActive(Quest))
		{
			QuestComp->CompleteQuest(Quest);
			UE_LOG(LogUWDialogue, Log, TEXT("Dialogue effect: Completed quest '%s' for player '%s'"),
				*Quest->QuestID.ToString(), *PlayerActor->GetName());
		}
		else
		{
			UE_LOG(LogUWDialogue, Warning, TEXT("Dialogue effect: Cannot complete quest '%s' — not active"),
				*Quest->QuestID.ToString());
		}
	}
}

void UUWDialogueSubsystem::ExecuteEffect_Item(const FUWDialogueEffect& Effect, AActor* PlayerActor, bool bGrant) const
{
	if (!PlayerActor)
	{
		return;
	}

	UUWInventoryComponent* InventoryComp = PlayerActor->FindComponentByClass<UUWInventoryComponent>();
	if (!InventoryComp)
	{
		UE_LOG(LogUWDialogue, Warning, TEXT("Cannot execute item effect: player '%s' has no UWInventoryComponent"), *PlayerActor->GetName());
		return;
	}

	UUWItem* Item = Effect.ItemAsset.Get();
	if (!Item)
	{
		Item = Effect.ItemAsset.LoadSynchronous();
		if (!Item)
		{
			UE_LOG(LogUWDialogue, Warning, TEXT("Item effect: ItemAsset failed to load"));
			return;
		}
	}

	if (bGrant)
	{
		const bool bAdded = InventoryComp->AddItem(Item, Effect.ItemCount);
		UE_LOG(LogUWDialogue, Log, TEXT("Dialogue effect: %s granted %dx '%s' to player '%s'"),
			bAdded ? TEXT("Successfully") : TEXT("Failed to grant"),
			Effect.ItemCount, *Item->ItemID.ToString(), *PlayerActor->GetName());
	}
	else
	{
		const bool bRemoved = InventoryComp->RemoveItem(Item, Effect.ItemCount);
		UE_LOG(LogUWDialogue, Log, TEXT("Dialogue effect: %s removed %dx '%s' from player '%s'"),
			bRemoved ? TEXT("Successfully") : TEXT("Failed to remove"),
			Effect.ItemCount, *Item->ItemID.ToString(), *PlayerActor->GetName());
	}
}

void UUWDialogueSubsystem::ExecuteEffect_ModifyOpinion(const FUWDialogueEffect& Effect, AActor* NPCActor, AActor* PlayerActor) const
{
	if (!NPCActor || !PlayerActor)
	{
		return;
	}

	UUWOpinionComponent* OpinionComp = NPCActor->FindComponentByClass<UUWOpinionComponent>();
	if (!OpinionComp)
	{
		UE_LOG(LogUWDialogue, Warning, TEXT("Cannot modify opinion: NPC '%s' has no UWOpinionComponent"), *NPCActor->GetName());
		return;
	}

	FUWOpinion CurrentOpinion = OpinionComp->GetOpinion(PlayerActor);

	switch (Effect.OpinionAxis)
	{
	case EUWOpinionAxis::Trust:
		CurrentOpinion.Trust = FMath::Clamp(CurrentOpinion.Trust + Effect.OpinionDelta, 0.0f, 1.0f);
		break;
	case EUWOpinionAxis::Respect:
		CurrentOpinion.Respect = FMath::Clamp(CurrentOpinion.Respect + Effect.OpinionDelta, 0.0f, 1.0f);
		break;
	case EUWOpinionAxis::Fear:
		CurrentOpinion.Fear = FMath::Clamp(CurrentOpinion.Fear + Effect.OpinionDelta, 0.0f, 1.0f);
		break;
	case EUWOpinionAxis::Affection:
		CurrentOpinion.Affection = FMath::Clamp(CurrentOpinion.Affection + Effect.OpinionDelta, 0.0f, 1.0f);
		break;
	case EUWOpinionAxis::Rivalry:
		CurrentOpinion.Rivalry = FMath::Clamp(CurrentOpinion.Rivalry + Effect.OpinionDelta, 0.0f, 1.0f);
		break;
	}

	OpinionComp->SetOpinion(PlayerActor, CurrentOpinion);

	UE_LOG(LogUWDialogue, Log, TEXT("Dialogue effect: Modified %s opinion by %.2f on NPC '%s' toward player '%s'"),
		*UEnum::GetValueAsString(Effect.OpinionAxis), Effect.OpinionDelta,
		*NPCActor->GetName(), *PlayerActor->GetName());
}

void UUWDialogueSubsystem::ExecuteEffect_Tag(const FUWDialogueEffect& Effect, AActor* PlayerActor, bool bGrant) const
{
	if (!PlayerActor || !Effect.TargetTag.IsValid())
	{
		return;
	}

	// Check for IGameplayTagAssetInterface — UWPrimitive, UWCharacter etc. implement this
	IGameplayTagAssetInterface* TagInterface = Cast<IGameplayTagAssetInterface>(PlayerActor);
	if (!TagInterface)
	{
		UE_LOG(LogUWDialogue, Warning, TEXT("Cannot modify tags: player '%s' does not implement IGameplayTagAssetInterface"),
			*PlayerActor->GetName());
		return;
	}

	// We need to get mutable tag container. In UE's tag system, GetOwnedGameplayTags returns const.
	// For actors that support it, we look for a tag container component or direct access.
	// For now, we broadcast a signal that the UI/game mode can listen to.
	// A more robust approach would require the actor to have a mutable tag container.
	UE_LOG(LogUWDialogue, Log, TEXT("Dialogue effect: %s tag '%s' on player '%s'"),
		bGrant ? TEXT("Granting") : TEXT("Removing"),
		*Effect.TargetTag.ToString(), *PlayerActor->GetName());

	// Check if this is a UWPrimitive (which has PrimitiveTags)
	if (AUWPrimitive* Primitive = Cast<AUWPrimitive>(PlayerActor))
	{
		if (bGrant)
		{
			Primitive->PrimitiveTags.AddTag(Effect.TargetTag);
		}
		else
		{
			Primitive->PrimitiveTags.RemoveTag(Effect.TargetTag);
		}
		return;
	}

	// For generic actors, broadcast a signal that gameplay systems can listen to
	// This is the safest approach that doesn't break encapsulation
	if (bGrant)
	{
		UE_LOG(LogUWDialogue, Verbose, TEXT("Tag grant on non-primitive actor — systems should listen to dialogue events"));
	}
}

void UUWDialogueSubsystem::ExecuteEffect_DialogueFlag(const FUWDialogueEffect& Effect, AActor* PlayerActor, const FGuid& ConversationID, bool bSet)
{
	if (!PlayerActor || Effect.DialogueFlagName.IsNone())
	{
		return;
	}

	const FString PlayerKey = GetPlayerKey(PlayerActor);
	FUWActiveConversation* Conversation = ActiveConversations.Find(PlayerKey);
	if (!Conversation)
	{
		return;
	}

	if (bSet)
	{
		Conversation->ConversationFlags.Add(Effect.DialogueFlagName);
		UE_LOG(LogUWDialogue, Verbose, TEXT("Dialogue effect: Set flag '%s' for player '%s'"),
			*Effect.DialogueFlagName.ToString(), *PlayerKey);
	}
	else
	{
		Conversation->ConversationFlags.Remove(Effect.DialogueFlagName);
		UE_LOG(LogUWDialogue, Verbose, TEXT("Dialogue effect: Cleared flag '%s' for player '%s'"),
			*Effect.DialogueFlagName.ToString(), *PlayerKey);
	}

	// Also update on the dialogue component for persistent flags
	if (Conversation->NPCActor.IsValid())
	{
		UUWDialogueComponent* DialogueComp = Conversation->NPCActor->FindComponentByClass<UUWDialogueComponent>();
		if (DialogueComp)
		{
			if (bSet)
			{
				DialogueComp->SetDialogueFlag(PlayerActor, Effect.DialogueFlagName);
			}
			else
			{
				DialogueComp->ClearDialogueFlag(PlayerActor, Effect.DialogueFlagName);
			}
		}
	}
}

void UUWDialogueSubsystem::ExecuteEffect_BroadcastSignal(const FUWDialogueEffect& Effect, AActor* NPCActor) const
{
	if (!NPCActor || Effect.SignalName.IsNone())
	{
		return;
	}

	// If the NPC is a UWPrimitive, use its signal system directly
	AUWPrimitive* Primitive = Cast<AUWPrimitive>(NPCActor);
	if (Primitive)
	{
		FUWSignalPayload Payload;
		Payload.SignalName = Effect.SignalName;
		Payload.Value = Effect.SignalValue;
		Payload.Location = NPCActor->GetActorLocation();
		Payload.RelatedActor = NPCActor;

		Primitive->SendSignal(Effect.SignalName, Payload);

		UE_LOG(LogUWDialogue, Log, TEXT("Dialogue effect: Broadcast signal '%s' (value=%.2f) from NPC '%s'"),
			*Effect.SignalName.ToString(), Effect.SignalValue, *NPCActor->GetName());
	}
	else
	{
		UE_LOG(LogUWDialogue, Warning, TEXT("Dialogue effect: Cannot broadcast signal — NPC '%s' is not a UWPrimitive"),
			*NPCActor->GetName());
	}
}

void UUWDialogueSubsystem::ExecuteEffect_ApplyOpinionEvent(const FUWDialogueEffect& Effect, AActor* NPCActor, AActor* PlayerActor) const
{
	if (!NPCActor || !PlayerActor || !Effect.OpinionEventTag.IsValid())
	{
		return;
	}

	UUWOpinionComponent* OpinionComp = NPCActor->FindComponentByClass<UUWOpinionComponent>();
	if (!OpinionComp)
	{
		UE_LOG(LogUWDialogue, Warning, TEXT("Cannot apply opinion event: NPC '%s' has no UWOpinionComponent"), *NPCActor->GetName());
		return;
	}

	OpinionComp->ApplyOpinionEvent(PlayerActor, Effect.OpinionEventTag);

	UE_LOG(LogUWDialogue, Log, TEXT("Dialogue effect: Applied opinion event '%s' on NPC '%s' toward player '%s'"),
		*Effect.OpinionEventTag.ToString(), *NPCActor->GetName(), *PlayerActor->GetName());
}

// ============================================================================
// History
// ============================================================================

TArray<FUWDialogueHistoryEntry> UUWDialogueSubsystem::GetConversationHistory(AActor* PlayerActor) const
{
	const FString PlayerKey = GetPlayerKey(PlayerActor);
	const TArray<FUWDialogueHistoryEntry>* History = ConversationHistory.Find(PlayerKey);
	return History ? *History : TArray<FUWDialogueHistoryEntry>();
}

bool UUWDialogueSubsystem::HasCompletedDialogue(AActor* PlayerActor, UUWDialogueTree* Tree) const
{
	return GetDialogueCompletionCount(PlayerActor, Tree) > 0;
}

int32 UUWDialogueSubsystem::GetDialogueCompletionCount(AActor* PlayerActor, UUWDialogueTree* Tree) const
{
	if (!Tree)
	{
		return 0;
	}

	const FString PlayerKey = GetPlayerKey(PlayerActor);
	const TArray<FUWDialogueHistoryEntry>* History = ConversationHistory.Find(PlayerKey);
	if (!History)
	{
		return 0;
	}

	int32 Count = 0;
	for (const FUWDialogueHistoryEntry& Entry : *History)
	{
		if (Entry.DialogueTree.Get() == Tree || Entry.DialogueTree.ToSoftObjectPath() == FSoftObjectPath(Tree))
		{
			++Count;
		}
	}
	return Count;
}

void UUWDialogueSubsystem::RecordConversationHistory(const FUWActiveConversation& Conversation)
{
	if (!Conversation.PlayerActor.IsValid())
	{
		return;
	}

	const FString PlayerKey = GetPlayerKey(Conversation.PlayerActor.Get());

	FUWDialogueHistoryEntry Entry;
	Entry.DialogueTree = Conversation.DialogueTree;
	if (Conversation.NPCActor.IsValid())
	{
		Entry.NPCClass = Conversation.NPCActor->GetClass();
	}
	Entry.EndTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	Entry.FinalNodeID = Conversation.CurrentNodeID;
	Entry.FlagsSet = Conversation.ConversationFlags;

	TArray<FUWDialogueHistoryEntry>& History = ConversationHistory.FindOrAdd(PlayerKey);
	History.Insert(Entry, 0); // Most recent first

	// Cap history
	if (History.Num() > MaxHistoryPerPlayer)
	{
		History.SetNum(MaxHistoryPerPlayer);
	}
}
