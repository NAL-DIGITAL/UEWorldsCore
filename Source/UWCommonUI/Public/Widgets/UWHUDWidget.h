// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "CommonUserWidget.h"
#include "Character/UWCharacterTypes.h"
#include "Types/UWDamageTypes.h"
#include "UWHUDWidget.generated.h"

class AUWCharacter;

/**
 * Base widget for game HUD.
 * Provides common functionality for in-game UI overlay.
 */
UCLASS(Abstract)
class UWCOMMONUI_API UUWHUDWidget : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	UUWHUDWidget(const FObjectInitializer& ObjectInitializer);

	// Bind to a character for HUD display
	UFUNCTION(BlueprintCallable, Category = "UW|HUD")
	void BindToCharacter(AUWCharacter* InCharacter);

	// Unbind from current character
	UFUNCTION(BlueprintCallable, Category = "UW|HUD")
	void UnbindFromCharacter();

	// Get bound character
	UFUNCTION(BlueprintPure, Category = "UW|HUD")
	AUWCharacter* GetBoundCharacter() const { return BoundCharacter.Get(); }

protected:
	// UCommonActivatableWidget interface
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	// Called when bound character changes
	UFUNCTION(BlueprintNativeEvent, Category = "UW|HUD")
	void OnCharacterBound(AUWCharacter* Character);

	// Called when character metrics change
	UFUNCTION(BlueprintNativeEvent, Category = "UW|HUD")
	void OnMetricChanged(const FUWMetricChangeInfo& ChangeInfo);

	// Called when character dies
	UFUNCTION(BlueprintNativeEvent, Category = "UW|HUD")
	void OnCharacterDeath(const FUWDeathContext& DeathContext);

	// Called every tick for continuous updates (e.g., stamina regen)
	UFUNCTION(BlueprintNativeEvent, Category = "UW|HUD")
	void OnHUDTick(float DeltaTime);

	// Handle metric change
	UFUNCTION()
	void HandleMetricChanged(AUWCharacter* Character, const FUWMetricChangeInfo& ChangeInfo);

	// Handle death
	UFUNCTION()
	void HandleDeath(AUWCharacter* Character, const FUWDeathContext& DeathContext);

private:
	UPROPERTY()
	TWeakObjectPtr<AUWCharacter> BoundCharacter;
};

/**
 * Widget for displaying a metric bar (health, stamina, etc.)
 */
UCLASS(Abstract)
class UWCOMMONUI_API UUWMetricBarWidget : public UCommonUserWidget
{
	GENERATED_BODY()

public:
	// Set the metric this bar displays
	UFUNCTION(BlueprintCallable, Category = "UW|HUD")
	void SetMetricName(FName InMetricName);

	// Bind to a character's metric
	UFUNCTION(BlueprintCallable, Category = "UW|HUD")
	void BindToCharacter(AUWCharacter* InCharacter);

	// Unbind from character
	UFUNCTION(BlueprintCallable, Category = "UW|HUD")
	void UnbindFromCharacter();

	// Update the displayed value
	UFUNCTION(BlueprintCallable, Category = "UW|HUD")
	void UpdateValue(float CurrentValue, float MaxValue);

protected:
	// Called when value changes
	UFUNCTION(BlueprintNativeEvent, Category = "UW|HUD")
	void OnValueChanged(float CurrentValue, float MaxValue, float Percent);

	// Handle metric change from character
	UFUNCTION()
	void HandleMetricChanged(AUWCharacter* Character, const FUWMetricChangeInfo& ChangeInfo);

	// The metric this bar displays
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|HUD")
	FName MetricName;

private:
	UPROPERTY()
	TWeakObjectPtr<AUWCharacter> BoundCharacter;
};
