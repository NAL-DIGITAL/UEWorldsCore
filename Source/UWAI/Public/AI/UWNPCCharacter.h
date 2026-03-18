// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/UWCharacter.h"
#include "Interfaces/UWSaveable.h"
#include "UWNPCTypes.h"
#include "UWNPCCharacter.generated.h"

class UUWAINPCData;
class UUWPersonalityComponent;
class UUWEmotionComponent;
class UUWOpinionComponent;
class UUWEpisodicMemoryComponent;
class UUWSteeringComponent;
class UUWBossComponent;

/**
 * AUWNPCCharacter — NPC-specific character with pre-created brain components.
 *
 * Extends AUWCharacter with Personality, Emotion, Opinion, and EpisodicMemory
 * created in the constructor. The AI Controller will find these via
 * FindComponentByClass and skip creation (the FindOrCreate pattern).
 *
 * Use this class for NPCs that need the full cognitive architecture.
 * Generic AUWCharacter pawns still work — the AI controller creates
 * components dynamically on possession.
 */
UCLASS(Blueprintable)
class UWAI_API AUWNPCCharacter : public AUWCharacter, public IUWSaveable
{
	GENERATED_BODY()

public:
	explicit AUWNPCCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	/** NPC data asset. Set in editor or at spawn time. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|NPC")
	TObjectPtr<UUWAINPCData> NPCData;

	/** Cross-layer NPC identity handle */
	UPROPERTY(BlueprintReadOnly, Category = "UW|AI|NPC")
	FUWNPCHandle NPCHandle;

	// ===== Component Accessors =====

	UFUNCTION(BlueprintPure, Category = "UW|AI|NPC")
	UUWPersonalityComponent* GetPersonality() const { return PersonalityComp; }

	UFUNCTION(BlueprintPure, Category = "UW|AI|NPC")
	UUWEmotionComponent* GetEmotion() const { return EmotionComp; }

	UFUNCTION(BlueprintPure, Category = "UW|AI|NPC")
	UUWOpinionComponent* GetOpinion() const { return OpinionComp; }

	UFUNCTION(BlueprintPure, Category = "UW|AI|NPC")
	UUWEpisodicMemoryComponent* GetEpisodicMemory() const { return EpisodicComp; }

	UFUNCTION(BlueprintPure, Category = "UW|AI|NPC")
	UUWSteeringComponent* GetSteering() const { return SteeringComp; }

	UFUNCTION(BlueprintPure, Category = "UW|AI|NPC")
	UUWBossComponent* GetBoss() const { return BossComp; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|AI|NPC")
	TObjectPtr<UUWPersonalityComponent> PersonalityComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|AI|NPC")
	TObjectPtr<UUWEmotionComponent> EmotionComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|AI|NPC")
	TObjectPtr<UUWOpinionComponent> OpinionComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|AI|NPC")
	TObjectPtr<UUWEpisodicMemoryComponent> EpisodicComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|AI|NPC")
	TObjectPtr<UUWSteeringComponent> SteeringComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|AI|NPC")
	TObjectPtr<UUWBossComponent> BossComp;

	// --- IUWSaveable ---
	virtual void WriteSaveData_Implementation(FUWActorSaveData& OutData) override;
	virtual void ReadSaveData_Implementation(const FUWActorSaveData& InData) override;
	virtual FName GetSaveID_Implementation() const override;
};
