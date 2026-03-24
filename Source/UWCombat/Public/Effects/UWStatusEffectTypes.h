// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Engine/Scene.h"
#include "UWStatusEffectTypes.generated.h"

class UNiagaraSystem;
class USoundBase;

/**
 * Visual status effect types that can be applied to characters.
 * Each type maps to a specific GAS gameplay tag and visual configuration.
 */
UENUM(BlueprintType)
enum class EUWStatusEffectVisual : uint8
{
	None         UMETA(DisplayName = "None"),
	Burning      UMETA(DisplayName = "Burning"),
	Freezing     UMETA(DisplayName = "Freezing"),
	Poisoned     UMETA(DisplayName = "Poisoned"),
	Electrified  UMETA(DisplayName = "Electrified"),
	Bleeding     UMETA(DisplayName = "Bleeding"),
	Shielded     UMETA(DisplayName = "Shielded"),
	Healing      UMETA(DisplayName = "Healing"),
	Stunned      UMETA(DisplayName = "Stunned"),
	Slowed       UMETA(DisplayName = "Slowed"),
	Hasted       UMETA(DisplayName = "Hasted"),
	Invisible    UMETA(DisplayName = "Invisible")
};

/**
 * Visual configuration for a single status effect.
 * Defines body tint, particles, post-process, sound, and animation parameters
 * that are applied when the corresponding GAS tag is active.
 */
USTRUCT(BlueprintType)
struct UWCOMBAT_API FUWStatusEffectVisualConfig
{
	GENERATED_BODY()

	/** Which visual effect type this config represents */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Status Effects|Config")
	EUWStatusEffectVisual EffectType = EUWStatusEffectVisual::None;

	/** GAS gameplay tag that triggers this visual (e.g. UW.Status.Burning) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Status Effects|Config")
	FGameplayTag TriggerTag;

	// --- Material Overlay ---

	/** Color to tint the character mesh material */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Status Effects|Material")
	FLinearColor BodyTint = FLinearColor::White;

	/** Intensity of the body tint overlay (0 = no tint, 1 = full tint) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Status Effects|Material", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BodyTintIntensity = 0.0f;

	/** Emissive color applied to the character mesh */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Status Effects|Material")
	FLinearColor EmissiveColor = FLinearColor::Black;

	/** Emissive intensity multiplier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Status Effects|Material", meta = (ClampMin = "0.0"))
	float EmissiveIntensity = 0.0f;

	/** Material parameter name for the tint color (on the dynamic material instance) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Status Effects|Material")
	FName MaterialParameterName = FName("StatusTint");

	/** Dissolve amount for effects like Freezing (0 = normal, 1 = fully frozen visual) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Status Effects|Material", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DissolveAmount = 0.0f;

	// --- Particles ---

	/** Niagara particle system to spawn on the body */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Status Effects|Particles")
	TSoftObjectPtr<UNiagaraSystem> ParticleSystem;

	/** Skeletal mesh socket to attach particles to (empty = root component) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Status Effects|Particles")
	FName ParticleAttachSocket = NAME_None;

	// --- Post Process ---

	/** Post-process settings applied to the local player's camera */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Status Effects|PostProcess")
	FPostProcessSettings PostProcessEffect;

	/** Whether this effect modifies the local player's post-process (only for locally controlled pawns) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Status Effects|PostProcess")
	bool bAffectsPostProcess = false;

	// --- Audio ---

	/** Ambient sound loop played while this effect is active */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Status Effects|Audio")
	TSoftObjectPtr<USoundBase> SoundLoop;

	// --- Animation ---

	/** Animation playback rate scale (1.0 = normal, 0.5 = half speed for Frozen/Stunned, 1.5 = fast for Hasted) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Status Effects|Animation", meta = (ClampMin = "0.0", ClampMax = "5.0"))
	float AnimRateScale = 1.0f;

	// --- Pulse ---

	/** Whether the effect intensity should oscillate (pulse) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Status Effects|Pulse")
	bool bPulsing = false;

	/** Pulse oscillation frequency in Hz */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Status Effects|Pulse", meta = (ClampMin = "0.1", ClampMax = "20.0", EditCondition = "bPulsing"))
	float PulseFrequency = 2.0f;
};
