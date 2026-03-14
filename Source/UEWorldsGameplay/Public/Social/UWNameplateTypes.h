// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWNameplateTypes.generated.h"

/** Visibility rules for nameplates */
UENUM(BlueprintType)
enum class EUWNameplateVisibility : uint8
{
	Always     UMETA(DisplayName = "Always Visible"),
	InRange    UMETA(DisplayName = "In Range"),
	OnLook     UMETA(DisplayName = "When Looked At"),
	Never      UMETA(DisplayName = "Never")
};

/** Nameplate style preset */
UENUM(BlueprintType)
enum class EUWNameplateStyle : uint8
{
	Default    UMETA(DisplayName = "Default"),
	Friendly   UMETA(DisplayName = "Friendly"),
	Hostile    UMETA(DisplayName = "Hostile"),
	Neutral    UMETA(DisplayName = "Neutral"),
	NPC        UMETA(DisplayName = "NPC"),
	Custom     UMETA(DisplayName = "Custom")
};

/**
 * Configuration for a nameplate display.
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWNameplateConfig
{
	GENERATED_BODY()

	/** Display name text */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Nameplate")
	FText DisplayName;

	/** Optional title/subtitle shown under the name */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Nameplate")
	FText Title;

	/** Nameplate style */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Nameplate")
	EUWNameplateStyle Style = EUWNameplateStyle::Default;

	/** Visibility rule */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Nameplate")
	EUWNameplateVisibility Visibility = EUWNameplateVisibility::InRange;

	/** Maximum distance at which the nameplate is visible (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Nameplate", meta = (ClampMin = "0.0"))
	float MaxVisibleDistance = 3000.0f;

	/** Name color override */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Nameplate")
	FLinearColor NameColor = FLinearColor::White;

	/** Whether to show a health bar on the nameplate */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Nameplate")
	bool bShowHealthBar = true;

	/** Whether to show the title text */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Nameplate")
	bool bShowTitle = false;

	/** Whether to show group/guild tag */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Nameplate")
	bool bShowGroupTag = true;

	/** Vertical offset from the actor's root (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Nameplate")
	float VerticalOffset = 120.0f;

	/** Scale factor for the nameplate widget */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Nameplate", meta = (ClampMin = "0.1", ClampMax = "5.0"))
	float Scale = 1.0f;

	/** Tags controlling nameplate behavior */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Nameplate")
	FGameplayTagContainer NameplateTags;
};

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnNameplateConfigChanged, const FUWNameplateConfig&, NewConfig);
