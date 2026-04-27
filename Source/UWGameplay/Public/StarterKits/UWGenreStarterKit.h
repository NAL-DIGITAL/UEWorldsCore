// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameFramework/GameModeBase.h"
#include "UWGenreStarterKit.generated.h"

/**
 * Describes a single recommended primitive for a starter kit.
 * Primitives are categorized as Core (essential), Optional (nice to have),
 * or Advanced (for experienced creators).
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWStarterKitPrimitive
{
	GENERATED_BODY()

	/** The actor class to spawn (e.g., AUWPlatform, AUWConveyorBelt). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Primitive")
	TSubclassOf<AActor> ActorClass;

	/** Human-readable name for UI display. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Primitive")
	FText DisplayName;

	/** Tooltip description explaining what this primitive does in context. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Primitive")
	FText Description;

	/** Importance category: "Core", "Optional", or "Advanced". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Primitive")
	FName Category;
};

/**
 * Describes a subsystem that a starter kit expects to be active,
 * along with default CVar/setting overrides.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWStarterKitSubsystemConfig
{
	GENERATED_BODY()

	/** Subsystem identifier (e.g., "Economy", "Leaderboard", "OfflineProgression"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Subsystem")
	FName SubsystemName;

	/** Human-readable description of why this subsystem is needed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Subsystem")
	FText Description;

	/** CVar name -> value pairs to apply when the kit is activated. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Subsystem")
	TMap<FName, FString> DefaultSettings;
};

/**
 * UUWGenreStarterKit - A data asset that bundles a complete game genre configuration.
 *
 * Creators pick a kit from a gallery and it pre-configures the game mode,
 * lists recommended primitives to place, activates relevant subsystems,
 * and optionally executes a Lua template script to wire up basic gameplay.
 *
 * Kits are registered as PrimaryDataAssets (type "GenreStarterKit") so they
 * can be discovered via the AssetManager at runtime.
 *
 * Example usage:
 *   UUWStarterKitSubsystem* Subsystem = GetWorld()->GetSubsystem<UUWStarterKitSubsystem>();
 *   TArray<UUWGenreStarterKit*> Kits = Subsystem->GetAvailableKits();
 *   Subsystem->ApplyKit(Kits[0]);
 */
UCLASS(BlueprintType)
class UWGAMEPLAY_API UUWGenreStarterKit : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// ========== Identity ==========

	/** Unique machine-readable identifier for this kit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit")
	FName KitID;

	/** Human-readable name shown in the kit gallery. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit")
	FText DisplayName;

	/** Rich description of the gameplay this kit enables. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit", meta = (MultiLine = true))
	FText Description;

	/** Thumbnail image for the kit selection UI. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit")
	TSoftObjectPtr<UTexture2D> Thumbnail;

	// ========== Game Mode ==========

	/** The game mode class to use when this kit is active. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit|GameMode")
	TSubclassOf<AGameModeBase> DefaultGameMode;

	/** Game mode property overrides: property name -> default value string. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit|GameMode")
	TMap<FName, FString> GameModeSettings;

	// ========== Primitives ==========

	/** Recommended primitives for this genre, grouped by importance. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit|Primitives")
	TArray<FUWStarterKitPrimitive> RecommendedPrimitives;

	// ========== Subsystems ==========

	/** Subsystems to activate along with their default configuration. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit|Subsystems")
	TArray<FUWStarterKitSubsystemConfig> RequiredSubsystems;

	// ========== Scripting ==========

	/** Lua template script that wires up basic gameplay when the kit is applied. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit|Scripting", meta = (MultiLine = true))
	FString LuaTemplateScript;

	// ========== Tags & Search ==========

	/** Tags for filtering and searching kits (e.g., "Platformer", "Tycoon", "Horror"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit")
	TArray<FName> Tags;

	// ========== Player Configuration ==========

	/** Minimum number of players this kit is designed for. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit|Players", meta = (ClampMin = "1"))
	int32 MinPlayers = 1;

	/** Maximum number of players this kit supports. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit|Players", meta = (ClampMin = "1"))
	int32 MaxPlayers = 16;

	/** Whether this kit works for single-player experiences. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit|Players")
	bool bSupportsSinglePlayer = true;

	/** Whether this kit supports multiplayer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit|Players")
	bool bSupportsMultiplayer = true;

	// ========== Data Asset Interface ==========

	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(TEXT("GenreStarterKit"), GetFName());
	}
};
