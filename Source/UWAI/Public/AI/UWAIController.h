// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "UWAIController.generated.h"

class UUWAINPCData;
class UUWAIPerceptionComponent;
class UUWAIMemoryComponent;
class UUWRpaiStateAdapter;
class URpaiComposerBrainComponent;
class URpaiComposerBehavior;

/**
 * AUWAIController - Base AI controller for UW NPCs, built on RPAI.
 *
 * On possession:
 * 1. Creates perception, memory, and state adapter components on the pawn
 * 2. Registers with UWAISubsystem
 * 3. Sets up RPAI ComposerBrainComponent with the behavior from UWAINPCData
 * 4. Starts the GOAP planner loop
 *
 * The RPAI composer brain handles goal selection and action planning.
 * UW-specific action tasks (Patrol, Investigate, Engage, Flee, ReturnHome)
 * execute through RPAI's action system, reading state from UWRpaiStateAdapter.
 */
UCLASS()
class UWAI_API AUWAIController : public AAIController
{
	GENERATED_BODY()

public:
	AUWAIController();

	/** NPC data asset (includes behavior tree and RPAI behavior) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI")
	TObjectPtr<UUWAINPCData> NPCData;

	// --- Accessors ---

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|AI")
	UUWAIPerceptionComponent* GetUWPerception() const { return PerceptionComp; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|AI")
	UUWAIMemoryComponent* GetUWMemory() const { return MemoryComp; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|AI")
	UUWRpaiStateAdapter* GetStateAdapter() const { return StateAdapter; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|AI")
	UUWAINPCData* GetNPCData() const { return NPCData; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|AI")
	URpaiComposerBrainComponent* GetRpaiBrain() const { return RpaiBrain; }

protected:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

	/** Called after NPC data is loaded and components are ready. Override for custom setup. */
	UFUNCTION(BlueprintNativeEvent, Category = "UW|AI")
	void OnNPCInitialized();
	virtual void OnNPCInitialized_Implementation();

private:
	UPROPERTY()
	TObjectPtr<UUWAIPerceptionComponent> PerceptionComp;

	UPROPERTY()
	TObjectPtr<UUWAIMemoryComponent> MemoryComp;

	UPROPERTY()
	TObjectPtr<UUWRpaiStateAdapter> StateAdapter;

	UPROPERTY()
	TObjectPtr<URpaiComposerBrainComponent> RpaiBrain;

	void InitializeComponents(APawn* InPawn);
	void InitializeRpaiBrain(APawn* InPawn);
};
