// Copyright NALWorlds Team. All Rights Reserved.

#include "Nodes/UWFlowNode_InkStory.h"
#include "Inkpot/InkpotStory.h"
#include "Asset/InkpotStoryAsset.h"
#include "Inkpot/Inkpot.h"

UUWFlowNode_InkStory::UUWFlowNode_InkStory()
{
#if WITH_EDITOR
	Category = TEXT("Narrative");
	NodeDisplayStyle = FlowNodeStyle::Custom;
#endif

	InputPins = {
		FFlowPin(TEXT("Start")),
		FFlowPin(TEXT("MakeChoice"))
	};

	OutputPins = {
		FFlowPin(TEXT("OnLine")),
		FFlowPin(TEXT("OnChoices")),
		FFlowPin(TEXT("OnEnd"))
	};
}

void UUWFlowNode_InkStory::ExecuteInput(const FName& PinName)
{
	if (PinName == TEXT("Start"))
	{
		if (!StoryAsset)
		{
			LogError(TEXT("No StoryAsset assigned"));
			return;
		}

		UInkpot* InkpotSubsystem = GEngine->GetEngineSubsystem<UInkpot>();
		if (!InkpotSubsystem)
		{
			LogError(TEXT("Inkpot engine subsystem not found"));
			return;
		}

		ActiveStory = InkpotSubsystem->BeginStory(StoryAsset);
		if (!ActiveStory)
		{
			LogError(TEXT("Failed to begin Ink story"));
			return;
		}

		ContinueStory();
	}
	else if (PinName == TEXT("MakeChoice"))
	{
		if (!ActiveStory)
		{
			LogError(TEXT("No active story"));
			return;
		}

		const TArray<UInkpotChoice*>& Choices = ActiveStory->GetCurrentChoices();
		if (ChoiceIndex >= 0 && ChoiceIndex < Choices.Num())
		{
			ActiveStory->ChooseChoiceIndex(ChoiceIndex);
			ContinueStory();
		}
		else
		{
			LogError(FString::Printf(TEXT("Invalid choice index %d (choices: %d)"),
				ChoiceIndex, Choices.Num()));
		}
	}
}

void UUWFlowNode_InkStory::ContinueStory()
{
	if (!ActiveStory)
	{
		return;
	}

	// Drain all available text lines, firing OnLine for each
	while (ActiveStory->CanContinue())
	{
		CurrentText = ActiveStory->Continue();
		CurrentTags = ActiveStory->GetCurrentTags();
		TriggerOutput(TEXT("OnLine"));
	}

	// Check for choices
	CurrentChoices.Empty();
	const TArray<UInkpotChoice*>& Choices = ActiveStory->GetCurrentChoices();
	if (Choices.Num() > 0)
	{
		for (UInkpotChoice* Choice : Choices)
		{
			if (Choice)
			{
				CurrentChoices.Add(Choice->GetString());
			}
		}
		TriggerOutput(TEXT("OnChoices"));
	}
	else if (!ActiveStory->CanContinue())
	{
		// Story ended
		TriggerOutput(TEXT("OnEnd"));
	}
}

void UUWFlowNode_InkStory::Cleanup()
{
	ActiveStory = nullptr;
	CurrentText.Empty();
	CurrentTags.Empty();
	CurrentChoices.Empty();

	Super::Cleanup();
}

#if WITH_EDITOR
FString UUWFlowNode_InkStory::GetNodeDescription() const
{
	if (StoryAsset)
	{
		return FString::Printf(TEXT("Ink: %s"), *StoryAsset->GetName());
	}
	return TEXT("Ink Story (no asset)");
}
#endif
