// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Nodes/FlowNode.h"
#include "UWFlowNode_GenerateDungeon.generated.h"

class ADungeonGenerator;

/**
 * Spawns and triggers a ProceduralDungeon generator actor.
 * Supports seeded generation, reset/regeneration, and automatic cleanup.
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Generate Dungeon"))
class UWFLOWNODES_API UUWFlowNode_GenerateDungeon : public UFlowNode
{
	GENERATED_BODY()

public:
	UUWFlowNode_GenerateDungeon();

	/** Blueprint class derived from ADungeonGenerator to spawn */
	UPROPERTY(EditAnywhere, Category = "UW Dungeon")
	TSubclassOf<ADungeonGenerator> GeneratorClass;

	/** Seed for deterministic generation. Ignored when bUseRandomSeed is true. */
	UPROPERTY(EditAnywhere, Category = "UW Dungeon", meta = (EditCondition = "!bUseRandomSeed"))
	int32 Seed = 0;

	/** If true, a random seed is generated each time */
	UPROPERTY(EditAnywhere, Category = "UW Dungeon")
	bool bUseRandomSeed = true;

	/** World-space origin transform for the dungeon generator actor */
	UPROPERTY(EditAnywhere, Category = "UW Dungeon")
	FTransform SpawnOrigin;

protected:
	virtual void ExecuteInput(const FName& PinName) override;
	virtual void Cleanup() override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif

private:
	/** Spawn the generator actor and trigger generation */
	void SpawnAndGenerate();

	/** Destroy the currently spawned generator */
	void DestroyGenerator();

	/** Callback bound to the generator's OnGenerationSuccessEvent */
	UFUNCTION()
	void HandleGenerationSuccess();

	/** Callback bound to the generator's OnGenerationFailedEvent */
	UFUNCTION()
	void HandleGenerationFailed();

	/** Weak reference to the spawned generator for cleanup */
	TWeakObjectPtr<ADungeonGenerator> SpawnedGenerator;
};
