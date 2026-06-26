// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWPsychPersonalityComponent.generated.h"

class UAbilitySystemComponent;
class UUWPersonalityAttributeSet;

/**
 * Owns the Big Five trait vector for a character (read/written through the
 * actor's ASC + UUWPersonalityAttributeSet) and exposes high-level queries:
 *
 *   - GetBigFive       : read all five OCEAN traits at once.
 *   - SetTrait         : write a single trait by UW.Personality.* tag.
 *   - ComputeCompatibility : Wildermyth-style pairwise score in [-5, +5].
 *   - RollRandomPersonality : seeded random initialiser used by spawners.
 *
 * The component intentionally does not add the attribute set to the ASC —
 * external character init code (e.g., AUWCharacter) is expected to register
 * the attribute set so this component can simply read/write its values.
 *
 * Naming note: this class is named UUWPsychPersonalityComponent (and lives in
 * a file with a matching name) because UWAI already exports a different
 * UUWPersonalityComponent (a Profile/spectrum-based one) for the legacy NPC
 * personality system.  UHT requires unique header filenames across the
 * project, so this module's component carries the Psych- prefix.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent, DisplayName = "UW Psych Personality"))
class UWPSYCH_API UUWPsychPersonalityComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWPsychPersonalityComponent();

	/** Read out the Big Five vector (each value 0-100). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Personality")
	void GetBigFive(float& O, float& C, float& E, float& A, float& N) const;

	/** Set a single trait by its UW.Personality.* tag.  Unknown tags are ignored. */
	UFUNCTION(BlueprintCallable, Category = "UW|Personality")
	void SetTrait(FGameplayTag TraitTag, float Value);

	/**
	 * Wildermyth-style pairwise compatibility score in [-5, +5].
	 *
	 *  - Pairs of matching high traits (both >= 50) add +1 when the combination
	 *    is socially complementary (e.g., high Extraversion + high Agreeableness).
	 *  - Mutually high Neuroticism gives -1 (two anxious souls amplify each other).
	 *  - Mutually low Agreeableness gives -1 (both abrasive).
	 *  - High Openness pairs and high Conscientiousness pairs give +1 each.
	 *
	 * The score is clamped to [-5, +5] so it can be presented directly as a
	 * five-star meter.
	 */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Personality")
	static int32 ComputeCompatibility(const UUWPsychPersonalityComponent* A, const UUWPsychPersonalityComponent* B);

	/**
	 * Seed-rolled personality for spawners.  Equivalent to calling
	 * RollRandomPersonalityByArchetype with an empty archetype name, which
	 * yields a uniform random Big Five vector ("Wildcard").
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Personality")
	void RollRandomPersonality(int32 Seed);

	/**
	 * Variant of RollRandomPersonality that biases the roll toward a named
	 * archetype.  ArchetypeName is one of "Hero", "Villain", "Civilian",
	 * "Wildcard" (case-insensitive).  Empty / unknown names fall back to
	 * "Wildcard".
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Personality")
	void RollRandomPersonalityByArchetype(int32 Seed, FName ArchetypeName);

protected:
	virtual void BeginPlay() override;

	/** Resolve the attribute set off the owner's ASC.  Returns nullptr if absent. */
	UUWPersonalityAttributeSet* GetAttributeSet() const;

	/** Resolve the owner's ASC. */
	UAbilitySystemComponent* GetOwnerASC() const;
};
