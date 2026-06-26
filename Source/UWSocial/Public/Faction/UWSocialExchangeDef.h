// Copyright NALWorlds Team. All Rights Reserved.
//
// Comme il Faut-style social exchange definition.
// See Game AI Pro chapter 43 (McCoy/Mateas/Wardrip-Fruin) for design notes.
//
// An exchange is a single conversational/social move (compliment, insult,
// favor, gift). Designers create UDataAsset instances describing required
// preconditions (personality tags, mood tags, faction state), effects
// (reputation delta, gameplay effects), and the witness rules used for
// OCC appraisal by bystanders.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "UWSocialExchangeDef.generated.h"

class UGameplayEffect;

/**
 * UUWSocialExchangeDef — Designer-authored social move.
 *
 * Loaded by a runtime planner (Phase 2: full Comme il Faut planner; today:
 * dialogue/AI nodes referencing the exchange directly). The runtime checks
 * InitiatorQuery and TargetQuery against the participants' GameplayTag
 * containers, verifies the reputation window, then applies the configured
 * effects.
 */
UCLASS(BlueprintType)
class UWSOCIAL_API UUWSocialExchangeDef : public UDataAsset
{
    GENERATED_BODY()

public:
    // ========== Identity ==========

    /** Canonical tag for this exchange (e.g., UW.Social.Exchange.Compliment). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FGameplayTag ExchangeTag;

    /** Human-readable name for editor tooling and debug UI. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FText DisplayName;

    // ========== Preconditions ==========

    /** Initiator must satisfy this query against their tag container (personality, mood, faction). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preconditions")
    FGameplayTagQuery InitiatorQuery;

    /** Target must satisfy this query. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preconditions")
    FGameplayTagQuery TargetQuery;

    /** Minimum reputation between initiator's faction and target's faction. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preconditions")
    int32 MinReputation = -1000;

    /** Maximum reputation between initiator's faction and target's faction. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Preconditions")
    int32 MaxReputation = 1000;

    // ========== Effects ==========

    /** Reputation change applied to initiator's faction with target's faction on success. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects")
    int32 ReputationDelta = 10;

    /** Possible reactions from the target (follow-up exchange tags the planner can chain). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects")
    TArray<FGameplayTag> PossibleReactions;

    /** GameplayEffect applied to the initiator on success. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects")
    TSoftClassPtr<UGameplayEffect> InitiatorEffect;

    /** GameplayEffect applied to the target on success. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects")
    TSoftClassPtr<UGameplayEffect> TargetEffect;

    /** Event tag broadcast on success (for OCC appraisal by witnesses, via UUWGameplayMessageSubsystem). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects")
    FGameplayTag SuccessEventTag;

    /** Witness radius (cm) for OCC appraisal. Anyone within this sphere of the initiator is informed. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects", meta = (ClampMin = "0.0"))
    float WitnessRadiusCm = 1500.f;

    // ========== Helpers ==========

    /** Returns true if (Initiator, Target, ReputationBetween) satisfy all preconditions of this exchange. */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Social")
    bool CanExchange(const FGameplayTagContainer& InitiatorTags,
                     const FGameplayTagContainer& TargetTags,
                     int32 ReputationBetween) const;
};
