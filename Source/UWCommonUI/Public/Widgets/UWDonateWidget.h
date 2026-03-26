// UWDonateWidget.h
#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "UWDonateWidget.generated.h"

/**
 * HUD/pause widget for donating credits to the world owner.
 * Shows owner name, preset amounts (10/50/100), custom input.
 * Triggers payment confirmation dialog before processing.
 */
UCLASS(Abstract, Blueprintable)
class UWCOMMONUI_API UUWDonateWidget : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	/** Set the donation target (world owner) */
	UFUNCTION(BlueprintCallable, Category = "Donate")
	void SetDonationTarget(const FText& InOwnerDisplayName, const FString& InOwnerUsername);

	/** Initiate a donation (shows confirmation dialog first) */
	UFUNCTION(BlueprintCallable, Category = "Donate")
	void InitiateDonation(float Amount);

protected:
	/** Called after confirmation dialog is accepted */
	UFUNCTION()
	void OnDonationConfirmed(float Amount);

	/** Process the actual donation via worlds-service */
	void ProcessDonation(float Amount);

	UPROPERTY(BlueprintReadOnly, Category = "Donate")
	FText OwnerDisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "Donate")
	FString OwnerUsername;

	/** Preset donation amounts shown as quick buttons */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Donate")
	TArray<float> PresetAmounts = { 10.0f, 50.0f, 100.0f };
};
