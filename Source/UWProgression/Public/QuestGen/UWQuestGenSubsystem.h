// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "QuestGen/UWQuestGrammarTypes.h"
#include "QuestGen/UWQuestTemplateLibrary.h"
#include "UWQuestGenSubsystem.generated.h"

class UUWTraceryExpander;

/**
 * Multicast delegate broadcast every time GenerateQuest produces a quest.
 * Listeners include AI Editor (for surfacing to the UI), save systems, and
 * — when present — the older UWQuestSubsystem which can adopt the result.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnQuestGenerated, const FUWGenQuest&, GeneratedQuest);

/**
 * UUWQuestGenSubsystem — game-instance subsystem that generates quests from
 * grammar templates following the "Towards Procedural Quest Generation"
 * approach: structural motif templates (Kill/Gather/Deliver/Escort/Defend/
 * Investigate/Explore) paired with Tracery-style narrative grammars.
 *
 * Composition:
 *   - UUWTraceryExpander: expands narrative grammars into Title/Description.
 *   - UUWQuestObjectiveAssembler (static): builds FUWQuestObjective entries
 *     compatible with the existing UUWQuestComponent runtime.
 *   - Templates: either loaded from UUWQuestTemplateLibrary assets or baked
 *     in C++ as defaults (BuildDefaultTemplates).
 *
 * Determinism: callers can pass a RandomSeed via FUWQuestGenerationContext
 * for reproducible results (speedruns, multiplayer sync, replay tests).
 */
UCLASS()
class UWPROGRESSION_API UUWQuestGenSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	// === UGameInstanceSubsystem ===
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// === Library management ===

	/** Register a quest template library so its templates are eligible. */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Generation")
	void RegisterLibrary(UUWQuestTemplateLibrary* Library);

	/** Bulk register multiple libraries (for designer convenience). */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Generation")
	void LoadGrammars(const TArray<UUWQuestTemplateLibrary*>& Libraries);

	/** Unregister a previously registered library. */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Generation")
	void UnregisterLibrary(UUWQuestTemplateLibrary* Library);

	/** Returns every known template (defaults + libraries) as a flat list. */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Generation")
	TArray<FUWQuestGenTemplate> GetAllTemplates() const;

	// === Generation ===

	/**
	 * Generate one quest with the given motif.
	 * @param Motif Tag-like FName, e.g. "Kill", "Gather", "Deliver".
	 * @param Ctx   World grounding + difficulty + RNG seed.
	 * @return Fully-resolved FUWGenQuest. Check IsValid() for success.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Generation")
	FUWGenQuest GenerateQuest(FName Motif, const FUWQuestGenerationContext& Ctx);

	/**
	 * Generate one quest from a specific template.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Generation")
	FUWGenQuest GenerateQuestFromTemplate(const FUWQuestGenTemplate& Template, const FUWQuestGenerationContext& Ctx);

	/**
	 * Live-ops helper: generate a fresh batch of daily quests.
	 * Cycles motifs (Kill -> Gather -> Deliver -> ...) for variety.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Generation")
	TArray<FUWGenQuest> GenerateDailyQuests(int32 Count, const FUWQuestGenerationContext& Ctx);

	/**
	 * Instantiate a generated quest into the live quest system. If a legacy
	 * UWQuestSubsystem (or compatible component) is present, the quest is
	 * registered there; otherwise the OnQuestGenerated delegate is the only
	 * notification.
	 *
	 * Returns true if the quest was claimed by a downstream system.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Generation")
	bool InstantiateInActiveQuest(const FUWGenQuest& Quest);

	// === Queries ===

	/** Get the Tracery expander instance. */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Generation")
	UUWTraceryExpander* GetExpander() const { return Expander; }

	/** Broadcast whenever a quest is generated. */
	UPROPERTY(BlueprintAssignable, Category = "UW|Quest|Generation|Events")
	FUWOnQuestGenerated OnQuestGenerated;

public:
	/**
	 * Populate DefaultTemplates with the 5 built-in baked templates:
	 *   - KillEnemies, GatherItems, DeliverItem, EscortNPC, Investigate.
	 * Called automatically from Initialize() but also callable from tests that
	 * construct the subsystem without a full GameInstance.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Generation")
	void BuildDefaultTemplates();

	/**
	 * Ensure the Tracery expander exists. Test helper.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Generation")
	void EnsureExpander();

protected:

	/** Find a matching template for a motif (libraries first, defaults fallback). */
	bool FindTemplateForMotif(FName Motif, FUWQuestGenTemplate& OutTemplate, int32 Seed) const;

	/**
	 * Map RequiredEntities slots to concrete tokens from Ctx, also choosing the
	 * objective count band. Writes results as Tracery variables on Expander.
	 */
	void BindEntityVariables(const FUWQuestGenTemplate& Template, const FUWQuestGenerationContext& Ctx, int32 OutCount) const;

	/**
	 * Compose objectives appropriate for the template's motif.
	 */
	TArray<FUWQuestObjective> AssembleObjectives(const FUWQuestGenTemplate& Template, const FUWQuestGenerationContext& Ctx, int32 Count, FString& OutPrimaryEntity) const;

	/**
	 * Pick a difficulty band given a player level. Falls back to Normal.
	 */
	FGameplayTag PickDifficultyForLevel(int32 PlayerLevel) const;

	/** Return XP/Currency scale for the given difficulty. */
	float DifficultyMultiplier(const FGameplayTag& DifficultyTag) const;

	/** Build a deterministic-or-random seed from Ctx (0 -> new random). */
	int32 ResolveSeed(int32 InSeed) const;

protected:
	/** Tracery expander instance. */
	UPROPERTY()
	TObjectPtr<UUWTraceryExpander> Expander;

	/** Loaded libraries (designer-authored). */
	UPROPERTY()
	TArray<TObjectPtr<UUWQuestTemplateLibrary>> Libraries;

	/** Templates baked in C++ as universal fallback. */
	UPROPERTY()
	TArray<FUWQuestGenTemplate> DefaultTemplates;
};
