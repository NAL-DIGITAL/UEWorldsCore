// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWAIController.h"
#include "AI/UWAINPCData.h"
#include "AI/UWAISubsystem.h"
#include "AI/UWAIPerceptionComponent.h"
#include "AI/UWAIMemoryComponent.h"
#include "AI/UWRpaiStateAdapter.h"
#include "Composer/RPAIComposerBrainComponent.h"
#include "Composer/RpaiComposerBehavior.h"
#include "Character/UWCharacter.h"
#include "UWAI.h"

AUWAIController::AUWAIController()
{
}

void AUWAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	if (!InPawn)
	{
		return;
	}

	// Create perception, memory, and state adapter on the pawn
	InitializeComponents(InPawn);

	// Register with AI subsystem
	AUWCharacter* UWChar = Cast<AUWCharacter>(InPawn);
	if (UWChar && NPCData)
	{
		if (UUWAISubsystem* AISub = GetWorld()->GetSubsystem<UUWAISubsystem>())
		{
			AISub->RegisterNPC(UWChar, NPCData);
		}
	}

	// Set up RPAI brain
	InitializeRpaiBrain(InPawn);

	UE_LOG(LogUWAI, Log, TEXT("UWAIController [%s]: Possessed %s"), *GetName(), *InPawn->GetName());

	OnNPCInitialized();
}

void AUWAIController::OnUnPossess()
{
	APawn* PawnToUnregister = GetPawn();
	AUWCharacter* UWChar = PawnToUnregister ? Cast<AUWCharacter>(PawnToUnregister) : nullptr;
	if (UWChar)
	{
		if (UUWAISubsystem* AISub = GetWorld()->GetSubsystem<UUWAISubsystem>())
		{
			AISub->UnregisterNPC(UWChar);
		}
	}

	// Stop RPAI brain
	if (RpaiBrain)
	{
		RpaiBrain->StopLogic(TEXT("Unpossessed"));
	}

	Super::OnUnPossess();
}

void AUWAIController::OnNPCInitialized_Implementation()
{
	// Default: nothing. Subclasses can override.
}

void AUWAIController::InitializeComponents(APawn* InPawn)
{
	// Perception
	PerceptionComp = InPawn->FindComponentByClass<UUWAIPerceptionComponent>();
	if (!PerceptionComp)
	{
		PerceptionComp = NewObject<UUWAIPerceptionComponent>(InPawn, TEXT("UWAIPerception"));
		PerceptionComp->RegisterComponent();
	}

	// Memory
	MemoryComp = InPawn->FindComponentByClass<UUWAIMemoryComponent>();
	if (!MemoryComp)
	{
		MemoryComp = NewObject<UUWAIMemoryComponent>(InPawn, TEXT("UWAIMemory"));
		MemoryComp->RegisterComponent();
	}

	// State Adapter
	StateAdapter = InPawn->FindComponentByClass<UUWRpaiStateAdapter>();
	if (!StateAdapter)
	{
		StateAdapter = NewObject<UUWRpaiStateAdapter>(InPawn, TEXT("UWRpaiStateAdapter"));
		StateAdapter->RegisterComponent();
	}
}

void AUWAIController::InitializeRpaiBrain(APawn* InPawn)
{
	if (!NPCData || !NPCData->RpaiBehavior)
	{
		UE_LOG(LogUWAI, Log, TEXT("UWAIController [%s]: No RPAI behavior assigned — running without planner"),
			*GetName());
		return;
	}

	// Find or create the RPAI Composer Brain on this controller
	RpaiBrain = FindComponentByClass<URpaiComposerBrainComponent>();
	if (!RpaiBrain)
	{
		RpaiBrain = NewObject<URpaiComposerBrainComponent>(this, TEXT("RpaiBrain"));
		RpaiBrain->RegisterComponent();
	}

	// Assign the behavior data asset
	RpaiBrain->SetReasonablePlanningBehavior(NPCData->RpaiBehavior);

	// Start the GOAP loop
	RpaiBrain->StartLogic();

	UE_LOG(LogUWAI, Log, TEXT("UWAIController [%s]: RPAI brain started with behavior %s"),
		*GetName(), *NPCData->RpaiBehavior->GetName());
}
