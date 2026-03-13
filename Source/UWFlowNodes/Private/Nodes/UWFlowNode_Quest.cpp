// Copyright NALWorlds Team. All Rights Reserved.

#include "Nodes/UWFlowNode_Quest.h"
#include "Quest/UWQuest.h"
#include "Quest/UWQuestComponent.h"
#include "UWFlowNodes.h"

// ========== Base ==========

UUWFlowNode_QuestBase::UUWFlowNode_QuestBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
#if WITH_EDITOR
	Category = TEXT("UW Quest");
#endif
}

UUWQuestComponent* UUWFlowNode_QuestBase::FindQuestComponent() const
{
	if (AActor* Owner = TryGetRootFlowActorOwner())
	{
		return Owner->FindComponentByClass<UUWQuestComponent>();
	}

	// If no direct owner, try to find player pawn
	if (UWorld* World = GetWorld())
	{
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			if (APawn* Pawn = PC->GetPawn())
			{
				return Pawn->FindComponentByClass<UUWQuestComponent>();
			}
		}
	}

	return nullptr;
}

UUWQuest* UUWFlowNode_QuestBase::LoadQuest() const
{
	return Quest.LoadSynchronous();
}

#if WITH_EDITOR
FString UUWFlowNode_QuestBase::GetNodeDescription() const
{
	if (!Quest.IsNull())
	{
		return Quest.GetAssetName();
	}
	return TEXT("No Quest");
}
#endif

// ========== Accept Quest ==========

UUWFlowNode_AcceptQuest::UUWFlowNode_AcceptQuest(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Accepted")),
		FFlowPin(TEXT("CannotAccept")),
		FFlowPin(TEXT("NoComponent"))
	};
}

void UUWFlowNode_AcceptQuest::ExecuteInput(const FName& PinName)
{
	UUWQuestComponent* QuestComp = FindQuestComponent();
	if (!QuestComp)
	{
		TriggerOutput(TEXT("NoComponent"), true);
		return;
	}

	UUWQuest* QuestAsset = LoadQuest();
	if (!QuestAsset)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("AcceptQuest: Quest asset not set"));
		TriggerOutput(TEXT("CannotAccept"), true);
		return;
	}

	if (QuestComp->AcceptQuest(QuestAsset))
	{
		TriggerOutput(TEXT("Accepted"), true);
	}
	else
	{
		TriggerOutput(TEXT("CannotAccept"), true);
	}
}

// ========== Complete Quest ==========

UUWFlowNode_CompleteQuest::UUWFlowNode_CompleteQuest(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Completed")),
		FFlowPin(TEXT("CannotComplete")),
		FFlowPin(TEXT("NoComponent"))
	};
}

void UUWFlowNode_CompleteQuest::ExecuteInput(const FName& PinName)
{
	UUWQuestComponent* QuestComp = FindQuestComponent();
	if (!QuestComp)
	{
		TriggerOutput(TEXT("NoComponent"), true);
		return;
	}

	UUWQuest* QuestAsset = LoadQuest();
	if (!QuestAsset)
	{
		TriggerOutput(TEXT("CannotComplete"), true);
		return;
	}

	if (QuestComp->CompleteQuest(QuestAsset))
	{
		TriggerOutput(TEXT("Completed"), true);
	}
	else
	{
		TriggerOutput(TEXT("CannotComplete"), true);
	}
}

// ========== Fail Quest ==========

UUWFlowNode_FailQuest::UUWFlowNode_FailQuest(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Failed")),
		FFlowPin(TEXT("CannotFail")),
		FFlowPin(TEXT("NoComponent"))
	};
}

void UUWFlowNode_FailQuest::ExecuteInput(const FName& PinName)
{
	UUWQuestComponent* QuestComp = FindQuestComponent();
	if (!QuestComp)
	{
		TriggerOutput(TEXT("NoComponent"), true);
		return;
	}

	UUWQuest* QuestAsset = LoadQuest();
	if (!QuestAsset)
	{
		TriggerOutput(TEXT("CannotFail"), true);
		return;
	}

	if (QuestComp->FailQuest(QuestAsset))
	{
		TriggerOutput(TEXT("Failed"), true);
	}
	else
	{
		TriggerOutput(TEXT("CannotFail"), true);
	}
}

// ========== Abandon Quest ==========

UUWFlowNode_AbandonQuest::UUWFlowNode_AbandonQuest(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Abandoned")),
		FFlowPin(TEXT("CannotAbandon")),
		FFlowPin(TEXT("NoComponent"))
	};
}

void UUWFlowNode_AbandonQuest::ExecuteInput(const FName& PinName)
{
	UUWQuestComponent* QuestComp = FindQuestComponent();
	if (!QuestComp)
	{
		TriggerOutput(TEXT("NoComponent"), true);
		return;
	}

	UUWQuest* QuestAsset = LoadQuest();
	if (!QuestAsset)
	{
		TriggerOutput(TEXT("CannotAbandon"), true);
		return;
	}

	if (QuestComp->AbandonQuest(QuestAsset))
	{
		TriggerOutput(TEXT("Abandoned"), true);
	}
	else
	{
		TriggerOutput(TEXT("CannotAbandon"), true);
	}
}

// ========== Check Quest Status ==========

UUWFlowNode_CheckQuestStatus::UUWFlowNode_CheckQuestStatus(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("NotStarted")),
		FFlowPin(TEXT("Active")),
		FFlowPin(TEXT("ReadyToComplete")),
		FFlowPin(TEXT("Completed")),
		FFlowPin(TEXT("NoComponent"))
	};
}

void UUWFlowNode_CheckQuestStatus::ExecuteInput(const FName& PinName)
{
	UUWQuestComponent* QuestComp = FindQuestComponent();
	if (!QuestComp)
	{
		TriggerOutput(TEXT("NoComponent"), true);
		return;
	}

	UUWQuest* QuestAsset = LoadQuest();
	if (!QuestAsset)
	{
		TriggerOutput(TEXT("NotStarted"), true);
		return;
	}

	if (QuestComp->IsQuestCompleted(QuestAsset))
	{
		TriggerOutput(TEXT("Completed"), true);
	}
	else if (QuestComp->IsQuestReadyToComplete(QuestAsset))
	{
		TriggerOutput(TEXT("ReadyToComplete"), true);
	}
	else if (QuestComp->IsQuestActive(QuestAsset))
	{
		TriggerOutput(TEXT("Active"), true);
	}
	else
	{
		TriggerOutput(TEXT("NotStarted"), true);
	}
}

// ========== Report Objective Progress ==========

UUWFlowNode_ReportObjectiveProgress::UUWFlowNode_ReportObjectiveProgress(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = { UFlowNode::DefaultOutputPin };
}

void UUWFlowNode_ReportObjectiveProgress::ExecuteInput(const FName& PinName)
{
	UUWQuestComponent* QuestComp = FindQuestComponent();
	UUWQuest* QuestAsset = LoadQuest();

	if (QuestComp && QuestAsset && !ObjectiveID.IsNone())
	{
		QuestComp->ReportObjectiveProgress(QuestAsset, ObjectiveID, Amount);
	}

	TriggerFirstOutput(true);
}

#if WITH_EDITOR
FString UUWFlowNode_ReportObjectiveProgress::GetNodeDescription() const
{
	FString BaseDesc = Super::GetNodeDescription();
	return FString::Printf(TEXT("%s\nObjective: %s (+%d)"), *BaseDesc, *ObjectiveID.ToString(), Amount);
}
#endif

// ========== Complete Objective ==========

UUWFlowNode_CompleteObjective::UUWFlowNode_CompleteObjective(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = { UFlowNode::DefaultOutputPin };
}

void UUWFlowNode_CompleteObjective::ExecuteInput(const FName& PinName)
{
	UUWQuestComponent* QuestComp = FindQuestComponent();
	UUWQuest* QuestAsset = LoadQuest();

	if (QuestComp && QuestAsset && !ObjectiveID.IsNone())
	{
		QuestComp->CompleteObjective(QuestAsset, ObjectiveID);
	}

	TriggerFirstOutput(true);
}

#if WITH_EDITOR
FString UUWFlowNode_CompleteObjective::GetNodeDescription() const
{
	FString BaseDesc = Super::GetNodeDescription();
	return FString::Printf(TEXT("%s\nComplete: %s"), *BaseDesc, *ObjectiveID.ToString());
}
#endif
