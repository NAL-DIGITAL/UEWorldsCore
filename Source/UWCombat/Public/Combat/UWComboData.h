// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "UWComboData.generated.h"

class UAnimMontage;

/**
 * FUWComboStep -- A single step in a combo chain.
 * Defines the attack tag, input trigger, timing window, damage, knockback,
 * status effects, branching rules, and the animation montage to play.
 */
USTRUCT(BlueprintType)
struct UWCOMBAT_API FUWComboStep
{
	GENERATED_BODY()

	/** Identifies this specific attack (e.g. UW.Combo.LightAttack) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combo|Step")
	FGameplayTag AttackTag;

	/** The input tag that triggers this step (e.g. UW.Combo.LightAttack) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combo|Step")
	FGameplayTag RequiredInputTag;

	/** Multiplier applied to base damage for this step */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combo|Damage", meta = (ClampMin = "0.0"))
	float DamageMultiplier = 1.0f;

	/** Seconds after the previous step when the input window opens */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combo|Timing", meta = (ClampMin = "0.0"))
	float WindowStartTime = 0.2f;

	/** Seconds after the previous step when the input window closes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combo|Timing", meta = (ClampMin = "0.0"))
	float WindowEndTime = 0.8f;

	/** How long this step's animation takes in seconds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combo|Timing", meta = (ClampMin = "0.01"))
	float AnimationDuration = 0.6f;

	/** Stagger duration applied to the target on hit */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combo|Effects", meta = (ClampMin = "0.0"))
	float HitStunDuration = 0.0f;

	/** Knockback impulse magnitude */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combo|Effects", meta = (ClampMin = "0.0"))
	float KnockbackForce = 0.0f;

	/** Knockback direction relative to the attacker (e.g. Forward+Up) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combo|Effects")
	FVector KnockbackDirection = FVector::ForwardVector;

	/** Optional status effect applied on hit (e.g. UW.Status.Stunned) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combo|Effects")
	FGameplayTag StatusEffectToApply;

	/** Probability (0-1) the status effect is applied */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combo|Effects", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float StatusEffectChance = 0.0f;

	/** If true, this step can branch into the heavy attack chain */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combo|Branching")
	bool bCanBranchToHeavy = false;

	/** If true, this is the final hit in the chain with extra effects */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combo|Branching")
	bool bIsFinisher = false;

	/** The animation montage to play for this attack step */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combo|Animation")
	TObjectPtr<UAnimMontage> AttackMontage = nullptr;
};

/**
 * UUWComboData -- Data asset defining a complete combo chain.
 * Contains a light attack sequence, an optional heavy branch sequence,
 * and timing/bonus parameters for the combo system.
 */
UCLASS(BlueprintType)
class UWCOMBAT_API UUWComboData : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Display name for this combo set */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Combo|Identity")
	FText ComboName;

	/** Category tag (e.g. Sword, Fist, Staff) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Combo|Identity")
	FGameplayTag ComboCategory;

	/** The main light attack combo sequence */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Combo|Chains")
	TArray<FUWComboStep> LightChain;

	/** Branch sequence triggered from any bCanBranchToHeavy step */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Combo|Chains")
	TArray<FUWComboStep> HeavyBranch;

	/** Time (seconds) after the last input before the combo resets */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Combo|Config", meta = (ClampMin = "0.0"))
	float ComboResetTime = 2.0f;

	/** Minimum steps completed to qualify for the full-chain bonus */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Combo|Config", meta = (ClampMin = "1"))
	int32 MinimumStepsForBonus = 3;

	/** Damage multiplier awarded when the full chain is completed */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Combo|Config", meta = (ClampMin = "1.0"))
	float FullChainBonusDamageMultiplier = 1.5f;
};
