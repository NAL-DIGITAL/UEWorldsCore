// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWProcessingComponent.generated.h"

/**
 * Status of a processing node
 */
UENUM(BlueprintType)
enum class EUWProcessingStatus : uint8
{
	Idle,           // No recipe active
	Processing,     // Actively converting inputs to outputs
	Blocked,        // Output full, cannot produce
	InputStarved,   // Missing required inputs
	PowerLoss,      // Insufficient power
	Disabled        // Manually disabled
};

/**
 * A resource stack — type + quantity
 */
USTRUCT(BlueprintType)
struct UWOBJECTS_API FUWResourceStack
{
	GENERATED_BODY()

	/** Resource type tag (UW.Resource.Iron, UW.Resource.Energy, etc.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Processing")
	FGameplayTag ResourceTag;

	/** Quantity */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Processing", meta = (ClampMin = "0"))
	float Amount = 0.0f;

	bool IsValid() const { return ResourceTag.IsValid() && Amount > 0.0f; }
};

/**
 * A processing recipe — inputs consumed → outputs produced
 */
USTRUCT(BlueprintType)
struct UWOBJECTS_API FUWProcessingRecipe
{
	GENERATED_BODY()

	/** Display name */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Processing")
	FText DisplayName;

	/** Required input resources per cycle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Processing")
	TArray<FUWResourceStack> Inputs;

	/** Produced output resources per cycle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Processing")
	TArray<FUWResourceStack> Outputs;

	/** Time in seconds per processing cycle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Processing", meta = (ClampMin = "0.1"))
	float CycleTime = 5.0f;

	/** Power required per cycle (0 = no power needed) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Processing", meta = (ClampMin = "0"))
	float PowerCost = 0.0f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnProcessingStatusChanged, EUWProcessingStatus, OldStatus, EUWProcessingStatus, NewStatus);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnProcessingCycleComplete, const FUWProcessingRecipe&, Recipe);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnResourceChanged, FGameplayTag, ResourceTag, float, NewAmount);

/**
 * Processing component — converts input resources to output resources.
 * Inspired by AstralShipwright's UNovaSpacecraftProcessingSystem.
 *
 * Attach to any actor to enable factory/automation gameplay:
 * - Configure recipes (input resources → output resources)
 * - Feed input resources via AddResource()
 * - Processing runs automatically when inputs are available
 * - Output resources collected via ConsumeResource()
 *
 * Integrates with Signal System: connect resource producers → processors → consumers.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWOBJECTS_API UUWProcessingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWProcessingComponent();

	// --- Configuration ---

	/** Available recipes for this processor */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Processing")
	TArray<FUWProcessingRecipe> Recipes;

	/** Index of the currently active recipe (-1 = none) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Processing")
	int32 ActiveRecipeIndex = 0;

	/** Maximum storage capacity per resource type */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Processing", meta = (ClampMin = "1"))
	float StorageCapacity = 100.0f;

	/** Current power supply (set by external power source) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Processing", meta = (ClampMin = "0"))
	float AvailablePower = 0.0f;

	/** Auto-start processing when inputs are available */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Processing")
	bool bAutoProcess = true;

	// --- Resource Management ---

	/** Add resources to input storage. Returns amount actually added. */
	UFUNCTION(BlueprintCallable, Category = "UW|Processing")
	float AddResource(FGameplayTag ResourceTag, float Amount);

	/** Consume resources from output storage. Returns amount actually consumed. */
	UFUNCTION(BlueprintCallable, Category = "UW|Processing")
	float ConsumeResource(FGameplayTag ResourceTag, float Amount);

	/** Get current amount of a resource in storage */
	UFUNCTION(BlueprintPure, Category = "UW|Processing")
	float GetResourceAmount(FGameplayTag ResourceTag) const;

	/** Get all stored resources */
	UFUNCTION(BlueprintCallable, Category = "UW|Processing")
	TArray<FUWResourceStack> GetAllResources() const;

	// --- Control ---

	/** Set the active recipe by index */
	UFUNCTION(BlueprintCallable, Category = "UW|Processing")
	void SetActiveRecipe(int32 RecipeIndex);

	/** Start/resume processing */
	UFUNCTION(BlueprintCallable, Category = "UW|Processing")
	void StartProcessing();

	/** Pause processing */
	UFUNCTION(BlueprintCallable, Category = "UW|Processing")
	void StopProcessing();

	// --- Queries ---

	/** Get current processing status */
	UFUNCTION(BlueprintPure, Category = "UW|Processing")
	EUWProcessingStatus GetStatus() const { return Status; }

	/** Get progress of current cycle (0-1) */
	UFUNCTION(BlueprintPure, Category = "UW|Processing")
	float GetCycleProgress() const;

	/** Can the active recipe start processing? */
	UFUNCTION(BlueprintPure, Category = "UW|Processing")
	bool CanProcess() const;

	/** Get the active recipe (nullptr if none) */
	UFUNCTION(BlueprintPure, Category = "UW|Processing")
	bool GetActiveRecipe(FUWProcessingRecipe& OutRecipe) const;

	// --- Events ---

	UPROPERTY(BlueprintAssignable, Category = "UW|Processing")
	FOnProcessingStatusChanged OnStatusChanged;

	UPROPERTY(BlueprintAssignable, Category = "UW|Processing")
	FOnProcessingCycleComplete OnCycleComplete;

	UPROPERTY(BlueprintAssignable, Category = "UW|Processing")
	FOnResourceChanged OnResourceChanged;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Resource storage: tag → amount */
	TMap<FGameplayTag, float> ResourceStorage;

	/** Current status */
	EUWProcessingStatus Status = EUWProcessingStatus::Idle;

	/** Progress through current cycle (seconds elapsed) */
	float CycleElapsed = 0.0f;

	/** Whether processing is enabled */
	bool bProcessingEnabled = false;

	void SetStatus(EUWProcessingStatus NewStatus);
	bool HasInputs(const FUWProcessingRecipe& Recipe) const;
	bool HasOutputSpace(const FUWProcessingRecipe& Recipe) const;
	void ConsumeInputs(const FUWProcessingRecipe& Recipe);
	void ProduceOutputs(const FUWProcessingRecipe& Recipe);
	void UpdateStatus();
};
