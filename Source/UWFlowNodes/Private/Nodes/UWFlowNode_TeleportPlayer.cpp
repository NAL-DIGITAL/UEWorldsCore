// Copyright NALWorlds Team. All Rights Reserved.

#include "Nodes/UWFlowNode_TeleportPlayer.h"
#include "Core/UWSubsystem.h"
#include "Primitives/UWPrimitive.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "UWFlowNodes.h"

UUWFlowNode_TeleportPlayer::UUWFlowNode_TeleportPlayer(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
#if WITH_EDITOR
	Category = TEXT("UW World");
#endif
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Done")),
		FFlowPin(TEXT("Failed"))
	};
}

void UUWFlowNode_TeleportPlayer::ExecuteInput(const FName& PinName)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("TeleportPlayer: No world available"));
		TriggerOutput(TEXT("Failed"), true);
		return;
	}

	if (!TargetTag.IsValid())
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("TeleportPlayer: No target tag set"));
		TriggerOutput(TEXT("Failed"), true);
		return;
	}

	// Find target location
	FTransform TargetTransform = FTransform::Identity;
	bool bFound = false;

	// Try UWSubsystem primitives first
	if (UUWSubsystem* Subsystem = UUWSubsystem::Get(this))
	{
		TArray<AUWPrimitive*> Primitives = Subsystem->FindPrimitivesWithTag(TargetTag);
		if (Primitives.Num() > 0 && Primitives[0])
		{
			TargetTransform = Primitives[0]->GetActorTransform();
			bFound = true;
		}
	}

	// Fallback: search for ATargetPoint with matching tag
	if (!bFound)
	{
		for (TActorIterator<ATargetPoint> It(World); It; ++It)
		{
			ATargetPoint* TP = *It;
			if (TP && TP->Tags.Contains(*TargetTag.ToString()))
			{
				TargetTransform = TP->GetActorTransform();
				bFound = true;
				break;
			}
		}
	}

	if (!bFound)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("TeleportPlayer: Target with tag '%s' not found"), *TargetTag.ToString());
		TriggerOutput(TEXT("Failed"), true);
		return;
	}

	const FVector TargetLocation = TargetTransform.GetLocation();
	const FRotator TargetRotation = TargetTransform.GetRotation().Rotator();

	if (bAllPlayers)
	{
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			if (APlayerController* PC = It->Get())
			{
				if (APawn* Pawn = PC->GetPawn())
				{
					Pawn->TeleportTo(TargetLocation, TargetRotation);
				}
			}
		}
	}
	else
	{
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			if (APawn* Pawn = PC->GetPawn())
			{
				Pawn->TeleportTo(TargetLocation, TargetRotation);
			}
		}
	}

	TriggerOutput(TEXT("Done"), true);
}

#if WITH_EDITOR
FString UUWFlowNode_TeleportPlayer::GetNodeDescription() const
{
	FString Desc = TargetTag.IsValid() ? TargetTag.ToString() : TEXT("No target");
	if (bAllPlayers)
	{
		Desc += TEXT(" (All Players)");
	}
	return Desc;
}
#endif
