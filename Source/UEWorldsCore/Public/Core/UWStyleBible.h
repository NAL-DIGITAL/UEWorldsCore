// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWStyleBible.generated.h"

/**
 * Style constraints for a world ("Style Bible").
 *
 * Stored inside FUWWorldMetadata (*.uworld.json) and injected into LLM prompts
 * by UUWLuaContextProvider so AI-assisted world generation stays visually and
 * thematically cohesive instead of mixing clashing assets.
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWWorldStyleBible
{
	GENERATED_BODY()

	/** Short aesthetic theme summary (e.g. "Brutalist desert scrapyard at golden hour"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Style")
	FString Theme;

	/** Lighting/atmosphere preset identifier (e.g. "GoldenHour", "OvercastNoir", "NeonNight"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Style")
	FString LightingPreset;

	/** Preferred palette/mood tags (e.g. "Rust", "Sandstone", "TealAccent"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Style")
	TArray<FString> PaletteKeywords;

	/** Preferred material/surface gameplay tags. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Style")
	FGameplayTagContainer PreferredMaterialTags;

	/** Allowed asset pack prefixes/names to constrain uw.find_assets() choices. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Style")
	TArray<FString> AllowedAssetPacks;

	/** Tags or aesthetic elements explicitly forbidden in this world. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Style")
	FGameplayTagContainer ForbiddenTags;

	/** Additional concise authoring instructions for the AI Editor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Style")
	FString GuidanceNotes;

	bool IsEmpty() const
	{
		return Theme.IsEmpty()
			&& LightingPreset.IsEmpty()
			&& PaletteKeywords.Num() == 0
			&& PreferredMaterialTags.IsEmpty()
			&& AllowedAssetPacks.Num() == 0
			&& ForbiddenTags.IsEmpty()
			&& GuidanceNotes.IsEmpty();
	}

	/** Format style constraints as a compact LLM prompt section. */
	FString FormatForPrompt() const
	{
		if (IsEmpty())
		{
			return FString();
		}

		FString Out = TEXT("## World Style Bible (STRICT)\n");
		if (!Theme.IsEmpty())
		{
			Out += FString::Printf(TEXT("Theme: %s\n"), *Theme);
		}
		if (!LightingPreset.IsEmpty())
		{
			Out += FString::Printf(TEXT("Lighting: %s\n"), *LightingPreset);
		}
		if (PaletteKeywords.Num() > 0)
		{
			Out += FString::Printf(TEXT("Palette: %s\n"), *FString::Join(PaletteKeywords, TEXT(", ")));
		}
		if (!PreferredMaterialTags.IsEmpty())
		{
			Out += FString::Printf(TEXT("PreferredMaterials: %s\n"), *PreferredMaterialTags.ToStringSimple());
		}
		if (AllowedAssetPacks.Num() > 0)
		{
			Out += FString::Printf(TEXT("AllowedAssetPacks: %s\n"), *FString::Join(AllowedAssetPacks, TEXT(", ")));
		}
		if (!ForbiddenTags.IsEmpty())
		{
			Out += FString::Printf(TEXT("ForbiddenTags: %s\n"), *ForbiddenTags.ToStringSimple());
		}
		if (!GuidanceNotes.IsEmpty())
		{
			Out += FString::Printf(TEXT("Guidance: %s\n"), *GuidanceNotes);
		}
		return Out;
	}
};
