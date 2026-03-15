// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWLevelingComponent.generated.h"

class UCurveFloat;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWOnLevelUp, int32, NewLevel, int32, OldLevel, int32, TotalXP);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWOnXPGained, int32, Amount, int32, NewTotalXP, FGameplayTag, Source);

/**
 * UWLevelingComponent - XP accumulation and level-up system.
 * Tracks experience points, computes level from an XP curve,
 * and broadcasts level-up events. Supports optional stat scaling.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWPROGRESSION_API UUWLevelingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWLevelingComponent();

	// ========== Configuration ==========

	/** XP required per level. X = level, Y = total XP for that level.
	 *  If null, uses a default formula: Level^2 * 100 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Leveling")
	TObjectPtr<UCurveFloat> XPCurve;

	/** Maximum level (0 = no cap) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Leveling", meta = (ClampMin = "0"))
	int32 MaxLevel = 100;

	/** Starting level */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Leveling", meta = (ClampMin = "1"))
	int32 StartingLevel = 1;

	/** Tag source to report to achievement system on level-up (optional) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Leveling")
	FGameplayTag LevelUpAchievementTag;

	// ========== State ==========

	/** Get current level */
	UFUNCTION(BlueprintPure, Category = "UW|Leveling")
	int32 GetCurrentLevel() const { return CurrentLevel; }

	/** Get total accumulated XP */
	UFUNCTION(BlueprintPure, Category = "UW|Leveling")
	int32 GetTotalXP() const { return TotalXP; }

	/** Get XP required for the next level */
	UFUNCTION(BlueprintPure, Category = "UW|Leveling")
	int32 GetXPForNextLevel() const;

	/** Get XP required for a specific level */
	UFUNCTION(BlueprintPure, Category = "UW|Leveling")
	int32 GetXPForLevel(int32 Level) const;

	/** Get XP progress toward next level (current XP - XP at current level) */
	UFUNCTION(BlueprintPure, Category = "UW|Leveling")
	int32 GetXPProgress() const;

	/** Get progress ratio toward next level (0..1) */
	UFUNCTION(BlueprintPure, Category = "UW|Leveling")
	float GetLevelProgress() const;

	/** Is at maximum level? */
	UFUNCTION(BlueprintPure, Category = "UW|Leveling")
	bool IsMaxLevel() const;

	// ========== Actions ==========

	/** Grant XP. May trigger one or more level-ups. */
	UFUNCTION(BlueprintCallable, Category = "UW|Leveling")
	void AddXP(int32 Amount, FGameplayTag Source);

	/** Set level directly (adjusts XP to match). */
	UFUNCTION(BlueprintCallable, Category = "UW|Leveling")
	void SetLevel(int32 NewLevel);

	/** Set total XP directly (recalculates level). */
	UFUNCTION(BlueprintCallable, Category = "UW|Leveling")
	void SetTotalXP(int32 NewXP);

	// ========== Events ==========

	/** Broadcast when a level-up occurs (may fire multiple times if multiple levels gained) */
	UPROPERTY(BlueprintAssignable, Category = "UW|Leveling")
	FUWOnLevelUp OnLevelUp;

	/** Broadcast when XP is gained */
	UPROPERTY(BlueprintAssignable, Category = "UW|Leveling")
	FUWOnXPGained OnXPGained;

	/** Blueprint override for level-up */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW|Leveling", meta = (DisplayName = "On Level Up"))
	void K2_OnLevelUp(int32 NewLevel, int32 OldLevel);

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	/** Current level */
	UPROPERTY(ReplicatedUsing = OnRep_Level)
	int32 CurrentLevel = 1;

	/** Total accumulated XP */
	UPROPERTY(ReplicatedUsing = OnRep_TotalXP)
	int32 TotalXP = 0;

	UFUNCTION()
	void OnRep_Level();

	UFUNCTION()
	void OnRep_TotalXP();

	/** Recalculate level from TotalXP */
	void RecalculateLevel();

	/** Default XP formula when no curve is set */
	int32 DefaultXPForLevel(int32 Level) const;
};
