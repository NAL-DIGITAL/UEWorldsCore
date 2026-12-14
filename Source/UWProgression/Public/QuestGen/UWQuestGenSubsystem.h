// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "QuestGen/UWQuestGrammarTypes.h"
#include "QuestGen/UWQuestTemplateLibrary.h"
#include "UWQuestGenSubsystem.generated.h"

class UUWProceduralText;
class UUWQuest;
class UUWQuestComponent;

/**
 * Multicast delegate broadcast every time GenerateQuest produces a quest.
 * Listeners include the AI Editor (for surfacing to the UI) and save systems.
 * Handing the quest to the live runtime is not a listener's job — that is what
 * InstantiateInQuestComponent does.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnQuestGenerated, const FUWGenQuest&, GeneratedQuest);

/**
 * UUWQuestGenSubsystem — game-instance subsystem that generates quests from
 * grammar templates following the "Towards Procedural Quest Generation"
 * approach: structural motif templates (Kill/Gather/Deliver/Escort/Defend/
 * Investigate/Explore) paired with Tracery-style narrative grammars.
 *
 * Composition:
 *   - UUWProceduralText: expands narrative grammars into Title/Description.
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
	 * Turn a generated quest into a live UUWQuest object.
	 *
	 * The result is transient: it is a runtime quest, not an asset, and it is
	 * outered to InOuter (pass the quest component so the quest lives exactly as
	 * long as the component holding it). Returns null for an invalid quest.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Generation")
	UUWQuest* MakeRuntimeQuest(const FUWGenQuest& Quest, UObject* InOuter);

	/**
	 * Hand a generated quest to a specific quest component — the bridge from
	 * generation to the runtime that the UI and FlowGraph actually read.
	 *
	 * Returns true only if the component accepted the quest.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Generation")
	bool InstantiateInQuestComponent(const FUWGenQuest& Quest, UUWQuestComponent* QuestComponent);

	/**
	 * Instantiate a generated quest for the local player: finds the first player
	 * controller's pawn, takes its UUWQuestComponent, and accepts the quest there.
	 *
	 * Returns true only if a component was found AND it accepted the quest.
	 * OnQuestGenerated is broadcast either way, so listeners still see the quest
	 * when there is no player to give it to.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Generation")
	bool InstantiateInActiveQuest(const FUWGenQuest& Quest);

	// === Queries ===

	/** Get the Tracery expander instance. */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Generation")
	UUWProceduralText* GetExpander() const { return Expander; }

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

	/**
	 * Difficulty tag -> 1..5. Easy 1, Normal 2, Hard 4, Epic 5; anything else Normal.
	 *
	 * Public because it is the one table that turns an authored difficulty into a number,
	 * and a second caller now needs it: UWLife's job board reads it as the posting's
	 * danger rating. A private copy there would drift the moment a tier is added.
	 */
	UFUNCTION(BlueprintPure, Category = "UW|Quest|Generation")
	static int32 DifficultyFromTag(const FGameplayTag& DifficultyTag);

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
	TObjectPtr<UUWProceduralText> Expander;

	/** Loaded libraries (designer-authored). */
	UPROPERTY()
	TArray<TObjectPtr<UUWQuestTemplateLibrary>> Libraries;

	/** Templates baked in C++ as universal fallback. */
	UPROPERTY()
	TArray<FUWQuestGenTemplate> DefaultTemplates;
};
