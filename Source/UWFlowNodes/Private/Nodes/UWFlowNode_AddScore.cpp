// Copyright NALWorlds Team. All Rights Reserved.

#include "Nodes/UWFlowNode_AddScore.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/PlayerController.h"
#include "UWFlowNodes.h"

// Forward-declared subsystem — include when available
// #include "Teams/UWTeamSubsystem.h"

UUWFlowNode_AddScore::UUWFlowNode_AddScore(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
#if WITH_EDITOR
	Category = TEXT("UW Match");
#endif
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = { FFlowPin(TEXT("Out")) };
}

void UUWFlowNode_AddScore::ExecuteInput(const FName& PinName)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("AddScore: No world available"));
		TriggerOutput(TEXT("Out"), true);
		return;
	}

	if (bPlayerScore)
	{
		// Add to first player's score via PlayerState
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			if (APlayerState* PS = PC->PlayerState)
			{
				PS->SetScore(PS->GetScore() + static_cast<float>(Points));
			}
		}
		TriggerOutput(TEXT("Out"), true);
		return;
	}

	// Team score — UUWTeamSubsystem is being created in parallel — resolve at runtime
	UWorldSubsystem* TeamSubsystem = nullptr;
	for (auto It = World->GetSubsystemArrayCopy<UWorldSubsystem>().CreateConstIterator(); It; ++It)
	{
		if ((*It)->GetClass()->GetName().Contains(TEXT("UWTeamSubsystem")))
		{
			TeamSubsystem = *It;
			break;
		}
	}

	if (!TeamSubsystem)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("AddScore: UWTeamSubsystem not found — subsystem may not be created yet. Falling back to player score."));
		// Fallback: add to player score
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			if (APlayerState* PS = PC->PlayerState)
			{
				PS->SetScore(PS->GetScore() + static_cast<float>(Points));
			}
		}
		TriggerOutput(TEXT("Out"), true);
		return;
	}

	// Call AddTeamScore(TeamId, Points) via reflection
	UFunction* AddScoreFunc = TeamSubsystem->FindFunction(FName("AddTeamScore"));
	if (AddScoreFunc)
	{
		struct FAddScoreParams
		{
			int32 InTeamId;
			int32 InPoints;
		};
		FAddScoreParams Params;
		Params.InTeamId = TeamId;
		Params.InPoints = Points;
		TeamSubsystem->ProcessEvent(AddScoreFunc, &Params);
	}
	else
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("AddScore: AddTeamScore function not found on UWTeamSubsystem"));
	}

	TriggerOutput(TEXT("Out"), true);
}

#if WITH_EDITOR
FString UUWFlowNode_AddScore::GetNodeDescription() const
{
	if (bPlayerScore)
	{
		return FString::Printf(TEXT("Player +%d"), Points);
	}
	return FString::Printf(TEXT("Team %d +%d"), TeamId, Points);
}
#endif
