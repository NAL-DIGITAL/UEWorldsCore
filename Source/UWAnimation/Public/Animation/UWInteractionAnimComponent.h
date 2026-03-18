// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Animation/UWAnimationTypes.h"
#include "UWInteractionAnimComponent.generated.h"

class UAnimMontage;
class UAnimInstance;

// ============================================================================
// FUWInteractionAnimEntry — maps an affordance tag to a pool of montages
// ============================================================================

/**
 * FUWInteractionAnimEntry — single entry mapping an affordance tag to interaction montages.
 *
 * The interaction system checks target actors for affordance tags (e.g., UW.Affordance.Sit)
 * and selects a random montage from the matching entry's pool.
 */
USTRUCT(BlueprintType)
struct UWANIMATION_API FUWInteractionAnimEntry
{
	GENERATED_BODY()

	/** Affordance tag to match (e.g., UW.Affordance.Sit, UW.Affordance.Grab) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Interaction")
	FGameplayTag AffordanceTag;

	/** Pool of montages — one is selected randomly when this entry matches */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Interaction")
	TArray<TSoftObjectPtr<UAnimMontage>> Montages;

	/** Optional: only use this entry if the NPC has this animation style tag (empty = any style) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Interaction")
	FGameplayTag RequiredStyleTag;

	/** Duration override. 0 = use montage's native length. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Interaction", meta = (ClampMin = 0.0))
	float Duration = 0.0f;

	/** If true, the NPC must face the target object before playing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Interaction")
	bool bRequiresFacing = true;

	/** If true, the montage uses root motion (disables manual movement) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Interaction")
	bool bRootMotion = false;
};

// ============================================================================
// UUWInteractionAnimData — data asset holding interaction animation mappings
// ============================================================================

/**
 * UUWInteractionAnimData — data asset defining affordance-to-montage mappings.
 *
 * Create instances in the editor for different NPC archetypes or interaction sets.
 * Each entry maps an affordance gameplay tag to a pool of animation montages.
 */
UCLASS(BlueprintType)
class UWANIMATION_API UUWInteractionAnimData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Interaction animation entries (affordance tag → montage pool) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Interaction")
	TArray<FUWInteractionAnimEntry> Entries;
};

// ============================================================================
// UUWInteractionAnimComponent — handles object interaction animations
// ============================================================================

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnInteractionAnimStarted, AActor*, TargetActor, FGameplayTag, AffordanceTag);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnInteractionAnimEnded, AActor*, TargetActor, FGameplayTag, AffordanceTag);

/**
 * UUWInteractionAnimComponent — handles object interaction animations using affordance tags.
 *
 * When an NPC approaches a tagged object, this component:
 * 1. Reads affordance tags from the target via IGameplayTagAssetInterface
 * 2. Matches against InteractionData entries
 * 3. Optionally filters by NPC's current animation style
 * 4. Selects a random montage from the matching pool
 * 5. Plays it on the owning character's AnimInstance
 *
 * Attach to any character that needs context-aware interaction animations.
 */
UCLASS(ClassGroup = "UW|Animation", meta = (BlueprintSpawnableComponent))
class UWANIMATION_API UUWInteractionAnimComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWInteractionAnimComponent();

	// ===== Configuration =====

	/** Data asset mapping affordance tags to interaction montages */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Interaction")
	TObjectPtr<UUWInteractionAnimData> InteractionData;

	/** Maximum distance to the target for an interaction to trigger */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Interaction", meta = (ClampMin = 0.0))
	float InteractionRange = 200.0f;

	/** Montage blend-in time */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Interaction", meta = (ClampMin = 0.0))
	float BlendInTime = 0.25f;

	/** Montage blend-out time */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Animation|Interaction", meta = (ClampMin = 0.0))
	float BlendOutTime = 0.25f;

	// ===== API =====

	/**
	 * Try to play an interaction animation with the target actor.
	 * Checks affordance tags on target, finds the best matching montage, and plays it.
	 *
	 * @param TargetActor The actor to interact with (must implement IGameplayTagAssetInterface)
	 * @return true if an interaction montage was started
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Animation|Interaction")
	bool TryPlayInteraction(AActor* TargetActor);

	/** Stop the currently playing interaction montage */
	UFUNCTION(BlueprintCallable, Category = "UW|Animation|Interaction")
	void StopInteraction();

	/** Is an interaction montage currently playing? */
	UFUNCTION(BlueprintPure, Category = "UW|Animation|Interaction")
	bool IsInteracting() const { return bIsInteracting; }

	/** Get the affordance tag of the current interaction (invalid if not interacting) */
	UFUNCTION(BlueprintPure, Category = "UW|Animation|Interaction")
	FGameplayTag GetCurrentInteractionTag() const { return CurrentInteractionTag; }

	/** Get the actor we are currently interacting with (null if not interacting) */
	UFUNCTION(BlueprintPure, Category = "UW|Animation|Interaction")
	AActor* GetCurrentInteractionTarget() const { return CurrentTargetActor.Get(); }

	// ===== Events =====

	/** Fired when an interaction montage begins */
	UPROPERTY(BlueprintAssignable, Category = "UW|Animation|Events")
	FOnInteractionAnimStarted OnInteractionStarted;

	/** Fired when an interaction montage ends (completed or interrupted) */
	UPROPERTY(BlueprintAssignable, Category = "UW|Animation|Events")
	FOnInteractionAnimEnded OnInteractionEnded;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/**
	 * Find the best matching interaction entry for the given affordance tags.
	 * Considers RequiredStyleTag filtering against current animation style.
	 *
	 * @return Pointer to the best entry, or nullptr if no match
	 */
	const FUWInteractionAnimEntry* FindBestEntry(const FGameplayTagContainer& AffordanceTags) const;

	/** Get the current animation style tag from AnimationStyleComponent (if present) */
	FGameplayTag GetCurrentStyleTag() const;

	/** Get the AnimInstance from the owning character */
	UAnimInstance* GetOwnerAnimInstance() const;

	/** Check if the owner is facing the target (within threshold) */
	bool IsOwnerFacingTarget(AActor* TargetActor, float ThresholdDegrees = 45.0f) const;

	/** Called when the interaction montage ends or is interrupted */
	UFUNCTION()
	void OnMontageEnded(UAnimMontage* Montage, bool bInterrupted);

	/** Clear interaction state and fire OnInteractionEnded */
	void ClearInteractionState();

	// State
	bool bIsInteracting = false;
	FGameplayTag CurrentInteractionTag;
	TWeakObjectPtr<AActor> CurrentTargetActor;
	TWeakObjectPtr<UAnimMontage> CurrentMontage;

	FDelegateHandle MontageEndedDelegateHandle;
};
