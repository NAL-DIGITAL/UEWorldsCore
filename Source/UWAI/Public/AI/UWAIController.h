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
class UUWPersonalityComponent;
class UUWEmotionComponent;
class UUWOpinionComponent;
class UUWEpisodicMemoryComponent;
class UUWTacticalComponent;
class UUWStrategicComponent;
class UUWGraphMemoryBridge;
class UUWReflectiveComponent;
class UUWSteeringComponent;
class UUWBossComponent;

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

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|AI")
	UUWPersonalityComponent* GetPersonality() const { return PersonalityComp; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|AI")
	UUWEmotionComponent* GetEmotion() const { return EmotionComp; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|AI")
	UUWOpinionComponent* GetOpinion() const { return OpinionComp; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|AI")
	UUWEpisodicMemoryComponent* GetEpisodicMemory() const { return EpisodicComp; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|AI")
	UUWTacticalComponent* GetTactical() const { return TacticalComp; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|AI")
	UUWStrategicComponent* GetStrategic() const { return StrategicComp; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|AI")
	UUWGraphMemoryBridge* GetGraphBridge() const { return GraphBridgeComp; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|AI")
	UUWReflectiveComponent* GetReflective() const { return ReflectiveComp; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|AI")
	UUWSteeringComponent* GetSteering() const { return SteeringComp; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|AI")
	UUWBossComponent* GetBoss() const { return BossComp; }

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

	UPROPERTY()
	TObjectPtr<UUWPersonalityComponent> PersonalityComp;

	UPROPERTY()
	TObjectPtr<UUWEmotionComponent> EmotionComp;

	UPROPERTY()
	TObjectPtr<UUWOpinionComponent> OpinionComp;

	UPROPERTY()
	TObjectPtr<UUWEpisodicMemoryComponent> EpisodicComp;

	UPROPERTY()
	TObjectPtr<UUWTacticalComponent> TacticalComp;

	UPROPERTY()
	TObjectPtr<UUWStrategicComponent> StrategicComp;

	UPROPERTY()
	TObjectPtr<UUWGraphMemoryBridge> GraphBridgeComp;

	UPROPERTY()
	TObjectPtr<UUWReflectiveComponent> ReflectiveComp;

	UPROPERTY()
	TObjectPtr<UUWSteeringComponent> SteeringComp;

	UPROPERTY()
	TObjectPtr<UUWBossComponent> BossComp;

	void InitializeComponents(APawn* InPawn);
	void InitializeRpaiBrain(APawn* InPawn);
	void InitializeNPCSystemComponents(APawn* InPawn);
};
