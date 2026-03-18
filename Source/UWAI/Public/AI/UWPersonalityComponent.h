// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AI/UWPersonalityTypes.h"
#include "UWPersonalityComponent.generated.h"

/**
 * UUWPersonalityComponent — Stores an NPC's personality profile and exposes it to other systems.
 *
 * Created on the pawn by UWAIController during possession, or pre-created
 * on AUWNPCCharacter via CreateDefaultSubobject.
 *
 * Other components (Emotion, Opinion, Tactical, StateAdapter) read from this
 * to modulate their behavior based on personality.
 */
UCLASS(ClassGroup = (AI), meta = (BlueprintSpawnableComponent))
class UWAI_API UUWPersonalityComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWPersonalityComponent();

	/** The personality profile. Editable per-instance or set from NPCData. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Personality")
	FUWPersonalityProfile Profile;

	/** Copy values from an external profile (e.g., from NPCData defaults). */
	void InitializeFromProfile(const FUWPersonalityProfile& InProfile);

	/** Get spectrum value by tag. */
	UFUNCTION(BlueprintPure, Category = "UW|AI|Personality")
	float GetSpectrum(FGameplayTag SpectrumTag) const;

	/** Get effective facet value by tag. */
	UFUNCTION(BlueprintPure, Category = "UW|AI|Personality")
	float GetFacet(FGameplayTag FacetTag) const;
};
