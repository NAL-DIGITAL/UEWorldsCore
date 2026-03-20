// Copyright NALWorlds Team. All Rights Reserved.

#include "Dialogue/UWInkAdapter.h"
#include "Inkpot/InkpotStory.h"
#include "Inkpot/InkpotValueLibrary.h"
#include "Core/UWSubsystem.h"
#include "Primitives/UWPrimitive.h"
#include "Core/UWSignalBus.h"
#include "Character/UWCharacter.h"
#include "Inventory/UWInventoryComponent.h"
#include "Inventory/UWItem.h"
#include "Quest/UWQuestComponent.h"
#include "Quest/UWQuestTypes.h"

void UUWInkAdapter::BindToStory(UInkpotStory* Story, AActor* InContextActor)
{
	if (!Story || !InContextActor)
	{
		return;
	}

	// Unbind previous story if any
	UnbindFromStory();

	BoundStory = Story;
	ContextActor = InContextActor;

	// Bind each external function using the BindInkFunction-style pattern
	FInkpotExternalFunction Func;

	Func.BindDynamic(this, &UUWInkAdapter::Ink_BroadcastSignal);
	Story->BindExternalFunction(TEXT("broadcast_signal"), Func, false);

	Func.BindDynamic(this, &UUWInkAdapter::Ink_HasItem);
	Story->BindExternalFunction(TEXT("has_item"), Func, true);

	Func.BindDynamic(this, &UUWInkAdapter::Ink_GetMetric);
	Story->BindExternalFunction(TEXT("get_metric"), Func, true);

	Func.BindDynamic(this, &UUWInkAdapter::Ink_SetQuestState);
	Story->BindExternalFunction(TEXT("set_quest_state"), Func, false);

	Func.BindDynamic(this, &UUWInkAdapter::Ink_BroadcastChannel);
	Story->BindExternalFunction(TEXT("broadcast_channel"), Func, false);
}

void UUWInkAdapter::UnbindFromStory()
{
	if (UInkpotStory* Story = BoundStory.Get())
	{
		Story->UnbindExternalFunction(TEXT("broadcast_signal"));
		Story->UnbindExternalFunction(TEXT("has_item"));
		Story->UnbindExternalFunction(TEXT("get_metric"));
		Story->UnbindExternalFunction(TEXT("set_quest_state"));
		Story->UnbindExternalFunction(TEXT("broadcast_channel"));
	}

	BoundStory.Reset();
	ContextActor.Reset();
}

// broadcast_signal(target_id, signal_name) → bool
FInkpotValue UUWInkAdapter::Ink_BroadcastSignal(const TArray<FInkpotValue>& Values)
{
	if (Values.Num() < 2)
	{
		return UInkpotValueLibrary::MakeBoolInkpotValue(false);
	}

	const FString TargetID = UInkpotValueLibrary::InkpotArrayValueAsString(Values, 0);
	const FString SignalName = UInkpotValueLibrary::InkpotArrayValueAsString(Values, 1);

	AActor* Ctx = ContextActor.Get();
	if (!Ctx || !Ctx->GetWorld())
	{
		return UInkpotValueLibrary::MakeBoolInkpotValue(false);
	}

	UUWSubsystem* Subsystem = UUWSubsystem::Get(Ctx);
	if (!Subsystem)
	{
		return UInkpotValueLibrary::MakeBoolInkpotValue(false);
	}

	AUWPrimitive* Target = Subsystem->FindPrimitiveByID(FName(*TargetID));
	if (!Target)
	{
		return UInkpotValueLibrary::MakeBoolInkpotValue(false);
	}

	FUWSignalPayload Payload;
	Payload.SignalName = FName(*SignalName);
	Payload.RelatedActor = Ctx;
	Target->ReceiveSignal(nullptr, Payload.SignalName, Payload);

	return UInkpotValueLibrary::MakeBoolInkpotValue(true);
}

// has_item(item_id) → bool
FInkpotValue UUWInkAdapter::Ink_HasItem(const TArray<FInkpotValue>& Values)
{
	if (Values.Num() < 1)
	{
		return UInkpotValueLibrary::MakeBoolInkpotValue(false);
	}

	const FString ItemID = UInkpotValueLibrary::InkpotArrayValueAsString(Values, 0);

	AActor* Ctx = ContextActor.Get();
	if (!Ctx)
	{
		return UInkpotValueLibrary::MakeBoolInkpotValue(false);
	}

	UUWInventoryComponent* Inventory = Ctx->FindComponentByClass<UUWInventoryComponent>();
	if (!Inventory)
	{
		return UInkpotValueLibrary::MakeBoolInkpotValue(false);
	}

	// Search inventory slots for matching ItemID
	const FName SearchID(*ItemID);
	for (const FUWInventorySlot& Slot : Inventory->GetSlots())
	{
		if (Slot.ItemStack.Item && Slot.ItemStack.Item->ItemID == SearchID && Slot.ItemStack.Count > 0)
		{
			return UInkpotValueLibrary::MakeBoolInkpotValue(true);
		}
	}

	return UInkpotValueLibrary::MakeBoolInkpotValue(false);
}

// get_metric(metric_name) → float
FInkpotValue UUWInkAdapter::Ink_GetMetric(const TArray<FInkpotValue>& Values)
{
	if (Values.Num() < 1)
	{
		return UInkpotValueLibrary::MakeFloatInkpotValue(0.0f);
	}

	const FString MetricName = UInkpotValueLibrary::InkpotArrayValueAsString(Values, 0);

	AActor* Ctx = ContextActor.Get();
	if (!Ctx)
	{
		return UInkpotValueLibrary::MakeFloatInkpotValue(0.0f);
	}

	AUWCharacter* Character = Cast<AUWCharacter>(Ctx);
	if (!Character)
	{
		return UInkpotValueLibrary::MakeFloatInkpotValue(0.0f);
	}

	FUWCharacterMetric Metric = Character->GetMetric(FName(*MetricName));
	return UInkpotValueLibrary::MakeFloatInkpotValue(Metric.CurrentValue);
}

// set_quest_state(quest_id, state_name) → bool
// state_name: "accept", "complete", "fail", "abandon"
FInkpotValue UUWInkAdapter::Ink_SetQuestState(const TArray<FInkpotValue>& Values)
{
	if (Values.Num() < 2)
	{
		return UInkpotValueLibrary::MakeBoolInkpotValue(false);
	}

	const FString QuestID = UInkpotValueLibrary::InkpotArrayValueAsString(Values, 0);
	const FString StateName = UInkpotValueLibrary::InkpotArrayValueAsString(Values, 1).ToLower();

	AActor* Ctx = ContextActor.Get();
	if (!Ctx)
	{
		return UInkpotValueLibrary::MakeBoolInkpotValue(false);
	}

	UUWQuestComponent* QuestComp = Ctx->FindComponentByClass<UUWQuestComponent>();
	if (!QuestComp)
	{
		return UInkpotValueLibrary::MakeBoolInkpotValue(false);
	}

	// Find the active quest matching this ID
	// Quest operations use UUWQuest* — search active quests for matching QuestID
	const FName SearchID(*QuestID);
	bool bSuccess = false;

	if (StateName == TEXT("accept"))
	{
		// For accept, we'd need the UUWQuest asset — this requires the quest to already
		// be in the component's available list. Search active instances first.
		for (const FUWQuestInstance& Instance : QuestComp->GetActiveQuests())
		{
			if (Instance.Quest && Instance.Quest->GetFName() == SearchID)
			{
				bSuccess = true; // Already active
				break;
			}
		}
	}
	else
	{
		// Find active quest by name and apply state change
		for (const FUWQuestInstance& Instance : QuestComp->GetActiveQuests())
		{
			if (!Instance.Quest)
			{
				continue;
			}

			if (Instance.Quest->GetFName() == SearchID)
			{
				if (StateName == TEXT("complete"))
				{
					bSuccess = QuestComp->CompleteQuest(Instance.Quest);
				}
				else if (StateName == TEXT("fail"))
				{
					bSuccess = QuestComp->FailQuest(Instance.Quest);
				}
				else if (StateName == TEXT("abandon"))
				{
					bSuccess = QuestComp->AbandonQuest(Instance.Quest);
				}
				break;
			}
		}
	}

	return UInkpotValueLibrary::MakeBoolInkpotValue(bSuccess);
}

// broadcast_channel(channel_tag) → bool
FInkpotValue UUWInkAdapter::Ink_BroadcastChannel(const TArray<FInkpotValue>& Values)
{
	if (Values.Num() < 1)
	{
		return UInkpotValueLibrary::MakeBoolInkpotValue(false);
	}

	const FString ChannelTagStr = UInkpotValueLibrary::InkpotArrayValueAsString(Values, 0);

	AActor* Ctx = ContextActor.Get();
	if (!Ctx || !Ctx->GetWorld())
	{
		return UInkpotValueLibrary::MakeBoolInkpotValue(false);
	}

	FGameplayTag ChannelTag = FGameplayTag::RequestGameplayTag(FName(*ChannelTagStr), false);
	if (!ChannelTag.IsValid())
	{
		return UInkpotValueLibrary::MakeBoolInkpotValue(false);
	}

	UUWSignalBus* Bus = Ctx->GetWorld()->GetSubsystem<UUWSignalBus>();
	if (!Bus)
	{
		return UInkpotValueLibrary::MakeBoolInkpotValue(false);
	}

	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("InkBroadcast"));
	Payload.RelatedActor = Ctx;
	Bus->Broadcast(ChannelTag, Payload);

	return UInkpotValueLibrary::MakeBoolInkpotValue(true);
}
