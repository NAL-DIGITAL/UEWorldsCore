// Copyright NALWorlds Team. All Rights Reserved.

#include "Nodes/UWFlowNode_SpawnActor.h"
#include "Core/UWSubsystem.h"
#include "Primitives/UWPrimitive.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UWFlowNodes.h"

UUWFlowNode_SpawnActor::UUWFlowNode_SpawnActor(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
#if WITH_EDITOR
	Category = TEXT("UW World");
#endif
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Spawned")),
		FFlowPin(TEXT("Failed"))
	};
}

void UUWFlowNode_SpawnActor::ExecuteInput(const FName& PinName)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("SpawnActor: No world available"));
		TriggerOutput(TEXT("Failed"), true);
		return;
	}

	if (!ActorClass)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("SpawnActor: No actor class specified"));
		TriggerOutput(TEXT("Failed"), true);
		return;
	}

	FTransform FinalTransform = SpawnTransform;

	if (bUseTargetPointTag && SpawnPointTag.IsValid())
	{
		bool bFound = false;
		if (UUWSubsystem* Subsystem = UUWSubsystem::Get(this))
		{
			TArray<AUWPrimitive*> Primitives = Subsystem->FindPrimitivesWithTag(SpawnPointTag);
			if (Primitives.Num() > 0 && Primitives[0])
			{
				FinalTransform = Primitives[0]->GetActorTransform();
				bFound = true;
			}
		}

		// Fallback: search for ATargetPoint with matching tag
		if (!bFound)
		{
			for (TActorIterator<ATargetPoint> It(World); It; ++It)
			{
				ATargetPoint* TP = *It;
				if (TP && TP->Tags.Contains(*SpawnPointTag.ToString()))
				{
					FinalTransform = TP->GetActorTransform();
					bFound = true;
					break;
				}
			}
		}

		if (!bFound)
		{
			UE_LOG(LogUWFlowNodes, Warning, TEXT("SpawnActor: Spawn point with tag '%s' not found"), *SpawnPointTag.ToString());
			TriggerOutput(TEXT("Failed"), true);
			return;
		}
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	AActor* SpawnedActor = World->SpawnActor<AActor>(ActorClass, FinalTransform, Params);
	if (SpawnedActor)
	{
		TriggerOutput(TEXT("Spawned"), true);
	}
	else
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("SpawnActor: Failed to spawn actor of class '%s'"), *ActorClass->GetName());
		TriggerOutput(TEXT("Failed"), true);
	}
}

#if WITH_EDITOR
FString UUWFlowNode_SpawnActor::GetNodeDescription() const
{
	if (ActorClass)
	{
		return ActorClass->GetName();
	}
	return TEXT("No class");
}
#endif
