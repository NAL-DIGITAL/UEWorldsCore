// Copyright NALWorlds Team. All Rights Reserved.

#include "Nodes/UWFlowNode_GenerateDungeon.h"
#include "DungeonGenerator.h"
#include "Engine/World.h"
#include "UWFlowNodes.h"

UUWFlowNode_GenerateDungeon::UUWFlowNode_GenerateDungeon()
	: Super()
{
#if WITH_EDITOR
	Category = TEXT("UW Dungeon");
#endif
	InputPins = {
		FFlowPin(TEXT("Generate")),
		FFlowPin(TEXT("Reset"))
	};
	OutputPins = {
		FFlowPin(TEXT("Generated")),
		FFlowPin(TEXT("Failed"))
	};
}

// ========== Execution ==========

void UUWFlowNode_GenerateDungeon::ExecuteInput(const FName& PinName)
{
	if (PinName == TEXT("Generate"))
	{
		SpawnAndGenerate();
	}
	else if (PinName == TEXT("Reset"))
	{
		// Unload existing dungeon and regenerate
		if (SpawnedGenerator.IsValid())
		{
			SpawnedGenerator->Unload();
		}
		// Destroy old generator and create fresh
		DestroyGenerator();
		SpawnAndGenerate();
	}
}

// ========== Generation ==========

void UUWFlowNode_GenerateDungeon::SpawnAndGenerate()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("GenerateDungeon: No world available"));
		TriggerOutput(TEXT("Failed"), true);
		return;
	}

	if (!GeneratorClass)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("GenerateDungeon: No GeneratorClass specified"));
		TriggerOutput(TEXT("Failed"), true);
		return;
	}

	// Clean up any existing generator first
	DestroyGenerator();

	// Spawn the generator actor
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ADungeonGenerator* Generator = World->SpawnActor<ADungeonGenerator>(
		GeneratorClass,
		SpawnOrigin,
		Params
	);

	if (!Generator)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("GenerateDungeon: Failed to spawn generator of class '%s'"),
			*GeneratorClass->GetName());
		TriggerOutput(TEXT("Failed"), true);
		return;
	}

	SpawnedGenerator = Generator;

	// Configure seed
	if (bUseRandomSeed)
	{
		Generator->SetSeed(FMath::Rand());
	}
	else
	{
		Generator->SetSeed(Seed);
	}

	// Bind completion delegates
	Generator->OnGenerationSuccessEvent.AddDynamic(this, &UUWFlowNode_GenerateDungeon::HandleGenerationSuccess);
	Generator->OnGenerationFailedEvent.AddDynamic(this, &UUWFlowNode_GenerateDungeon::HandleGenerationFailed);

	// Trigger generation
	Generator->Generate();
}

// ========== Callbacks ==========

void UUWFlowNode_GenerateDungeon::HandleGenerationSuccess()
{
	UE_LOG(LogUWFlowNodes, Log, TEXT("GenerateDungeon: Dungeon generated successfully (Seed=%d)"),
		SpawnedGenerator.IsValid() ? SpawnedGenerator->GetSeed() : -1);
	TriggerOutput(TEXT("Generated"), true);
}

void UUWFlowNode_GenerateDungeon::HandleGenerationFailed()
{
	UE_LOG(LogUWFlowNodes, Warning, TEXT("GenerateDungeon: Dungeon generation failed"));
	TriggerOutput(TEXT("Failed"), true);
}

// ========== Cleanup ==========

void UUWFlowNode_GenerateDungeon::DestroyGenerator()
{
	if (SpawnedGenerator.IsValid())
	{
		ADungeonGenerator* Generator = SpawnedGenerator.Get();
		Generator->OnGenerationSuccessEvent.RemoveDynamic(this, &UUWFlowNode_GenerateDungeon::HandleGenerationSuccess);
		Generator->OnGenerationFailedEvent.RemoveDynamic(this, &UUWFlowNode_GenerateDungeon::HandleGenerationFailed);
		Generator->Unload();
		Generator->Destroy();
		SpawnedGenerator = nullptr;
	}
}

void UUWFlowNode_GenerateDungeon::Cleanup()
{
	DestroyGenerator();
	Super::Cleanup();
}

// ========== Editor ==========

#if WITH_EDITOR
FString UUWFlowNode_GenerateDungeon::GetNodeDescription() const
{
	if (GeneratorClass)
	{
		return FString::Printf(TEXT("%s\nSeed: %s"),
			*GeneratorClass->GetName(),
			bUseRandomSeed ? TEXT("Random") : *FString::FromInt(Seed));
	}
	return TEXT("No generator class");
}
#endif
