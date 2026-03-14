// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Social/UWNameplateTypes.h"
#include "UWNameplateComponent.generated.h"

class UWidgetComponent;

/**
 * UWNameplateComponent - Attaches a floating nameplate widget above an actor.
 * Handles visibility by distance/look-at, health bar updates, and style changes.
 * Replicates nameplate config from server to clients.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UEWORLDSGAMEPLAY_API UUWNameplateComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWNameplateComponent();

	// ========== Configuration ==========

	/** Nameplate configuration */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Social|Nameplate", ReplicatedUsing = OnRep_NameplateConfig)
	FUWNameplateConfig NameplateConfig;

	/** Widget class to use for the nameplate (can be overridden in Blueprint) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Social|Nameplate")
	TSubclassOf<UUserWidget> NameplateWidgetClass;

	// ========== Public API ==========

	/** Set the display name */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Nameplate")
	void SetDisplayName(const FText& NewName);

	/** Set the title/subtitle */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Nameplate")
	void SetTitle(const FText& NewTitle);

	/** Set the nameplate style */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Nameplate")
	void SetNameplateStyle(EUWNameplateStyle NewStyle);

	/** Set visibility mode */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Nameplate")
	void SetVisibilityMode(EUWNameplateVisibility NewVisibility);

	/** Set the health percentage (0.0 - 1.0) for the health bar */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Nameplate")
	void SetHealthPercent(float Percent);

	/** Show or hide the nameplate entirely */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Nameplate")
	void SetNameplateVisible(bool bVisible);

	/** Check if the nameplate is currently visible */
	UFUNCTION(BlueprintPure, Category = "UW Social|Nameplate")
	bool IsNameplateVisible() const;

	/** Update the full nameplate configuration */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Nameplate")
	void SetNameplateConfig(const FUWNameplateConfig& NewConfig);

	// ========== Events ==========

	/** Fired when nameplate config changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|Nameplate|Events")
	FUWOnNameplateConfigChanged OnNameplateConfigChanged;

	/** Called when the nameplate config is updated (Blueprint override) */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Social|Nameplate|Events", meta = (DisplayName = "On Nameplate Updated"))
	void K2_OnNameplateUpdated();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_NameplateConfig();

	/** Current health percentage for the health bar */
	UPROPERTY(Replicated)
	float HealthPercent = 1.0f;

	/** Whether the nameplate is force-hidden */
	bool bForceHidden = false;

	/** Widget component created at runtime */
	UPROPERTY()
	TObjectPtr<UWidgetComponent> WidgetComponent;

	/** Update widget visibility based on distance and look-at */
	void UpdateVisibility();

	/** Create the widget component and attach it to the owner */
	void CreateWidget();

	/** Refresh the widget display from current config */
	void RefreshWidget();
};
