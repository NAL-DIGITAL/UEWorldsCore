// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Components/SphereComponent.h"
#include "UWInteraction.generated.h"

class AUWEvent;

UENUM(BlueprintType)
enum class EUWInteractionType : uint8
{
	/** Single press interaction */
	Press,
	/** Hold for duration */
	Hold,
	/** Requires looking at target */
	Observe,
	/** Requires confirmation (e.g., dialog) */
	Commit,
	/** Multiple choice interaction */
	Choice
};

USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWInteractionOutcome
{
	GENERATED_BODY()

	/** Probability of this outcome (0-1) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Outcome", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Probability = 1.0f;

	/** Event to execute if this outcome is selected */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Outcome")
	TSoftObjectPtr<AUWEvent> ResultEvent;

	/** Feedback text to display */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Outcome")
	FText FeedbackText;

	/** Whether this outcome is considered success */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Outcome")
	bool bIsSuccess = true;
};

USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWInteractionChoice
{
	GENERATED_BODY()

	/** Display text for this choice */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Choice")
	FText ChoiceText;

	/** Event to execute when this choice is selected */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Choice")
	TSoftObjectPtr<AUWEvent> ChoiceEvent;

	/** Required metric value to unlock this choice (optional) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Choice")
	FName RequiredMetric;

	/** Minimum value for required metric */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Choice", meta = (EditCondition = "!RequiredMetric.IsNone()"))
	float RequiredMetricValue = 0.0f;

	/** Whether to show this choice even if locked */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Choice")
	bool bShowWhenLocked = true;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWInteractionStartedDelegate, AUWInteraction*, Interaction, APlayerController*, Player);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWInteractionCompletedDelegate, AUWInteraction*, Interaction, APlayerController*, Player, bool, bSuccess);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWInteractionCancelledDelegate, AUWInteraction*, Interaction, APlayerController*, Player);

/**
 * UWInteraction - Conscious player action primitive.
 * Represents a point where players can interact with the world.
 * Can have costs, risks (probabilistic outcomes), and consequences.
 */
UCLASS(Blueprintable)
class UEWORLDSCORE_API AUWInteraction : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWInteraction();

	// ========== Presentation ==========

	/** Prompt text shown to player */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Interaction|Presentation")
	FText PromptText;

	/** Description of the interaction */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Interaction|Presentation")
	FText Description;

	/** Icon for UI display */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Interaction|Presentation")
	TSoftObjectPtr<UTexture2D> Icon;

	// ========== Configuration ==========

	/** Type of interaction */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Interaction|Configuration")
	EUWInteractionType InteractionType = EUWInteractionType::Press;

	/** Distance at which interaction is available */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Interaction|Configuration", meta = (ClampMin = "0.0"))
	float InteractionDistance = 200.0f;

	/** Duration for Hold interaction type */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Interaction|Configuration", meta = (EditCondition = "InteractionType == EUWInteractionType::Hold", ClampMin = "0.1"))
	float HoldDuration = 1.0f;

	/** Required line of sight for Observe type */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Interaction|Configuration", meta = (EditCondition = "InteractionType == EUWInteractionType::Observe"))
	float ObserveDuration = 2.0f;

	// ========== Cost ==========

	/** Metric required to interact */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Interaction|Cost")
	FName CostMetric;

	/** Amount of metric consumed */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Interaction|Cost", meta = (EditCondition = "!CostMetric.IsNone()"))
	float CostAmount = 0.0f;

	/** Whether to show cost in UI */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Interaction|Cost")
	bool bShowCost = true;

	// ========== Outcomes ==========

	/** Possible outcomes with probabilities */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Interaction|Outcomes")
	TArray<FUWInteractionOutcome> PossibleOutcomes;

	/** Default success event (if no outcomes defined) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Interaction|Outcomes")
	TSoftObjectPtr<AUWEvent> SuccessEvent;

	/** Whether to show outcome probabilities in UI */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Interaction|Outcomes")
	bool bShowProbabilities = false;

	// ========== Choices (for Choice type) ==========

	/** Available choices */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Interaction|Choices", meta = (EditCondition = "InteractionType == EUWInteractionType::Choice"))
	TArray<FUWInteractionChoice> Choices;

	// ========== Restrictions ==========

	/** If true, can only be used once */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Interaction|Restrictions")
	bool bSingleUse = false;

	/** Cooldown between uses */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Interaction|Restrictions", meta = (ClampMin = "0.0"))
	float Cooldown = 0.0f;

	/** Maximum number of uses (0 = unlimited) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Interaction|Restrictions", meta = (ClampMin = "0"))
	int32 MaxUses = 0;

	/** Required tags on player to interact */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Interaction|Restrictions")
	FGameplayTagContainer RequiredPlayerTags;

	// ========== State ==========

	/** Has been used */
	UPROPERTY(BlueprintReadOnly, Category = "UW Interaction|State")
	bool bWasUsed = false;

	/** Last use time */
	UPROPERTY(BlueprintReadOnly, Category = "UW Interaction|State")
	float LastUseTime = -9999.0f;

	/** Current use count */
	UPROPERTY(BlueprintReadOnly, Category = "UW Interaction|State")
	int32 UseCount = 0;

	/** Get remaining uses (0 = unlimited or exhausted) */
	UFUNCTION(BlueprintPure, Category = "UW Interaction|State")
	int32 GetRemainingUses() const;

	/** Check if interaction is on cooldown */
	UFUNCTION(BlueprintPure, Category = "UW Interaction|State")
	bool IsOnCooldown() const;

	/** Check if player can interact */
	UFUNCTION(BlueprintPure, Category = "UW Interaction|State")
	bool CanInteract(APlayerController* Player) const;

	/** Check if player is in range */
	UFUNCTION(BlueprintPure, Category = "UW Interaction|State")
	bool IsPlayerInRange(APlayerController* Player) const;

	/** Check if player can afford the cost */
	UFUNCTION(BlueprintPure, Category = "UW Interaction|State")
	bool CanAffordCost(APlayerController* Player) const;

	// ========== Events ==========

	/** Called when interaction starts */
	UPROPERTY(BlueprintAssignable, Category = "UW Interaction|Events")
	FUWInteractionStartedDelegate OnInteractionStarted;

	/** Called when interaction completes */
	UPROPERTY(BlueprintAssignable, Category = "UW Interaction|Events")
	FUWInteractionCompletedDelegate OnInteractionCompleted;

	/** Called when interaction is cancelled */
	UPROPERTY(BlueprintAssignable, Category = "UW Interaction|Events")
	FUWInteractionCancelledDelegate OnInteractionCancelled;

	// ========== Control ==========

	/** Start the interaction */
	UFUNCTION(BlueprintCallable, Category = "UW Interaction|Control")
	bool StartInteraction(APlayerController* Player);

	/** Complete the interaction (for Hold/Observe types) */
	UFUNCTION(BlueprintCallable, Category = "UW Interaction|Control")
	void CompleteInteraction(APlayerController* Player);

	/** Cancel ongoing interaction */
	UFUNCTION(BlueprintCallable, Category = "UW Interaction|Control")
	void CancelInteraction(APlayerController* Player);

	/** Select a choice (for Choice type) */
	UFUNCTION(BlueprintCallable, Category = "UW Interaction|Control")
	void SelectChoice(APlayerController* Player, int32 ChoiceIndex);

	/** Reset the interaction */
	virtual void Reset() override;

	/** Get the interaction point component */
	UFUNCTION(BlueprintPure, Category = "UW Interaction")
	USphereComponent* GetInteractionVolume() const { return InteractionVolume; }

protected:
	virtual void BeginPlay() override;

	/** Resolve which outcome occurs */
	virtual FUWInteractionOutcome ResolveOutcome() const;

	/** Execute the interaction result */
	virtual void ExecuteResult(APlayerController* Player, const FUWInteractionOutcome& Outcome);

	/** Consume the cost */
	virtual void ConsumeCost(APlayerController* Player);

	/** Blueprint event for interaction started */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Interaction|Events", meta = (DisplayName = "On Interaction Started"))
	void K2_OnInteractionStarted(APlayerController* Player);

	/** Blueprint event for interaction completed */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Interaction|Events", meta = (DisplayName = "On Interaction Completed"))
	void K2_OnInteractionCompleted(APlayerController* Player, bool bSuccess);

	/** Blueprint event for interaction cancelled */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Interaction|Events", meta = (DisplayName = "On Interaction Cancelled"))
	void K2_OnInteractionCancelled(APlayerController* Player);

	/** Blueprint-implementable custom can interact check */
	UFUNCTION(BlueprintNativeEvent, Category = "UW Interaction")
	bool CanInteractCustom(APlayerController* Player) const;

private:
	/** Interaction volume for range detection */
	UPROPERTY(VisibleAnywhere, Category = "UW Interaction")
	TObjectPtr<USphereComponent> InteractionVolume;

	/** Currently interacting players (for Hold/Observe types) */
	UPROPERTY()
	TMap<TWeakObjectPtr<APlayerController>, float> ActiveInteractions;

	/** Timer handles for hold interactions */
	TMap<TWeakObjectPtr<APlayerController>, FTimerHandle> HoldTimerHandles;
};
