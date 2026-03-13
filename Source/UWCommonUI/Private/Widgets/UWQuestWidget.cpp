// Copyright NALWorlds Team. All Rights Reserved.

#include "Widgets/UWQuestWidget.h"
#include "Quest/UWQuestComponent.h"
#include "Quest/UWQuest.h"
#include "UWCommonUI.h"

// ========== UUWQuestWidget ==========

UUWQuestWidget::UUWQuestWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UUWQuestWidget::BindToQuestComponent(UUWQuestComponent* InQuestComponent)
{
	UnbindFromQuestComponent();

	if (!InQuestComponent)
	{
		return;
	}

	BoundQuestComponent = InQuestComponent;

	// Bind to quest events
	InQuestComponent->OnQuestStateChanged.AddDynamic(this, &UUWQuestWidget::HandleQuestStateChanged);
	InQuestComponent->OnObjectiveProgress.AddDynamic(this, &UUWQuestWidget::HandleObjectiveProgress);

	// Initial refresh
	OnRefreshQuestList();
}

void UUWQuestWidget::UnbindFromQuestComponent()
{
	if (UUWQuestComponent* QuestComp = BoundQuestComponent.Get())
	{
		QuestComp->OnQuestStateChanged.RemoveAll(this);
		QuestComp->OnObjectiveProgress.RemoveAll(this);
	}

	BoundQuestComponent.Reset();
}

void UUWQuestWidget::NativeOnActivated()
{
	Super::NativeOnActivated();

	// Auto-bind to local player's quest component if not already bound
	if (!BoundQuestComponent.IsValid())
	{
		if (APlayerController* PC = GetOwningPlayer())
		{
			if (APawn* Pawn = PC->GetPawn())
			{
				if (UUWQuestComponent* QuestComp = Pawn->FindComponentByClass<UUWQuestComponent>())
				{
					BindToQuestComponent(QuestComp);
				}
			}
		}
	}
}

void UUWQuestWidget::NativeOnDeactivated()
{
	Super::NativeOnDeactivated();
}

void UUWQuestWidget::OnRefreshQuestList_Implementation()
{
	// Blueprint should override
}

void UUWQuestWidget::OnQuestStateChanged_Implementation(UUWQuest* Quest, EUWQuestState NewState)
{
	// Blueprint should override
}

void UUWQuestWidget::OnObjectiveProgressChanged_Implementation(UUWQuest* Quest, FName ObjectiveID, int32 NewCount)
{
	// Blueprint should override
}

void UUWQuestWidget::HandleQuestStateChanged(UUWQuestComponent* QuestComp, UUWQuest* Quest, EUWQuestState NewState)
{
	OnQuestStateChanged(Quest, NewState);

	// Also refresh list when quests are added/removed/completed
	if (NewState == EUWQuestState::Active || NewState == EUWQuestState::Completed ||
		NewState == EUWQuestState::Failed || NewState == EUWQuestState::Abandoned)
	{
		OnRefreshQuestList();
	}
}

void UUWQuestWidget::HandleObjectiveProgress(UUWQuestComponent* QuestComp, UUWQuest* Quest, FName ObjectiveID, int32 NewCount)
{
	OnObjectiveProgressChanged(Quest, ObjectiveID, NewCount);
}

// ========== UUWQuestEntryWidget ==========

void UUWQuestEntryWidget::SetQuest(UUWQuest* InQuest)
{
	DisplayedQuest = InQuest;
	OnQuestSet(InQuest);
	RefreshDisplay();
}

void UUWQuestEntryWidget::OnQuestSet_Implementation(UUWQuest* Quest)
{
	// Blueprint can override
}

void UUWQuestEntryWidget::RefreshDisplay_Implementation()
{
	// Blueprint should override to update visual elements
}
