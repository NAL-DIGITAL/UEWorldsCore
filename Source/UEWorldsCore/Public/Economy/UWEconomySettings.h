// UWEconomySettings.h
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UWEconomySettings.generated.h"

/**
 * Global economy limits for creator monetization.
 * Configurable in Project Settings > Game > UW Economy.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "UW Economy Settings"))
class UEWORLDSCORE_API UUWEconomySettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UUWEconomySettings()
	{
		CategoryName = TEXT("Game");
		SectionName = TEXT("UW Economy");
	}

	/** Maximum price a single paywall door can charge (credits) */
	UPROPERTY(Config, EditAnywhere, Category = "Limits", meta = (ClampMin = "1.0"))
	float MaxPaywallDoorPrice = 500.0f;

	/** Maximum price a single shop item can cost (credits) */
	UPROPERTY(Config, EditAnywhere, Category = "Limits", meta = (ClampMin = "1.0"))
	float MaxShopItemPrice = 1000.0f;

	/** Maximum total a player can spend per calendar day across all worlds (credits) */
	UPROPERTY(Config, EditAnywhere, Category = "Limits", meta = (ClampMin = "1.0"))
	float MaxDailySpend = 5000.0f;

	/** Maximum single donation amount (credits) */
	UPROPERTY(Config, EditAnywhere, Category = "Limits", meta = (ClampMin = "1.0"))
	float MaxDonationAmount = 500.0f;

	/** Confirmation dialog is shown for ALL purchases (no threshold bypass) */
	UPROPERTY(Config, EditAnywhere, Category = "UX")
	bool bAlwaysConfirm = true;

	/** Get singleton instance */
	static const UUWEconomySettings* Get()
	{
		return GetDefault<UUWEconomySettings>();
	}
};
