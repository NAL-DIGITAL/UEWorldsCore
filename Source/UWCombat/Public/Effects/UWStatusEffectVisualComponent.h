// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ActiveGameplayEffectHandle.h"
#include "GameplayEffectTypes.h"
#include "Effects/UWStatusEffectTypes.h"
#include "UWStatusEffectVisualComponent.generated.h"

class UAbilitySystemComponent;
class UNiagaraComponent;
class UAudioComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USkeletalMeshComponent;

struct FActiveGameplayEffect;
struct FGameplayEffectSpec;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnStatusEffectApplied, EUWStatusEffectVisual, Effect);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnStatusEffectRemoved, EUWStatusEffectVisual, Effect);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnStatusEffectExpired, EUWStatusEffectVisual, Effect);

/**
 * Manages visual feedback for status effects (burning, frozen, poisoned, etc.).
 *
 * Integrates with GAS to automatically apply/remove visuals when gameplay effects
 * with matching tags are added/removed. Can also be driven manually via ApplyEffect/RemoveEffect.
 *
 * Visual layers:
 * - Body tint (dynamic material instance color overlay)
 * - Emissive glow (dynamic material emissive channel)
 * - Particle systems (Niagara, attached to mesh sockets)
 * - Post-process (local player only)
 * - Sound loops (spatialized audio)
 * - Animation rate scaling (slow/fast motion per-character)
 * - Pulsing intensity oscillation
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWCOMBAT_API UUWStatusEffectVisualComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWStatusEffectVisualComponent();

	// ========== Configuration ==========

	/** Per-effect visual configurations. If empty, uses built-in defaults. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Status Effects|Config")
	TArray<FUWStatusEffectVisualConfig> EffectConfigs;

	// ========== Apply / Remove ==========

	/** Apply a visual status effect with optional duration. Duration -1 = indefinite. */
	UFUNCTION(BlueprintCallable, Category = "UW Status Effects|Control")
	void ApplyEffect(EUWStatusEffectVisual Effect, float Duration = -1.0f);

	/** Remove a visual status effect immediately */
	UFUNCTION(BlueprintCallable, Category = "UW Status Effects|Control")
	void RemoveEffect(EUWStatusEffectVisual Effect);

	/** Check if a specific effect is currently active */
	UFUNCTION(BlueprintPure, Category = "UW Status Effects|Query")
	bool HasEffect(EUWStatusEffectVisual Effect) const;

	/** Get all currently active effect types */
	UFUNCTION(BlueprintCallable, Category = "UW Status Effects|Query")
	TArray<EUWStatusEffectVisual> GetActiveEffects() const;

	/** Remove all active effects */
	UFUNCTION(BlueprintCallable, Category = "UW Status Effects|Control")
	void ClearAllEffects();

	// ========== GAS Integration ==========

	/** Called when a GAS gameplay effect is applied to the owning actor's ASC */
	void OnGameplayEffectApplied(UAbilitySystemComponent* ASC, const FGameplayEffectSpec& Spec, FActiveGameplayEffectHandle Handle);

	/** Called when a GAS gameplay effect is removed from the owning actor's ASC */
	void OnGameplayEffectRemoved(const FActiveGameplayEffect& Effect);

	// ========== Events ==========

	/** Broadcast when a status effect visual is applied */
	UPROPERTY(BlueprintAssignable, Category = "UW Status Effects|Events")
	FOnStatusEffectApplied OnEffectApplied;

	/** Broadcast when a status effect visual is removed (manually or via GAS) */
	UPROPERTY(BlueprintAssignable, Category = "UW Status Effects|Events")
	FOnStatusEffectRemoved OnEffectRemoved;

	/** Broadcast when a timed status effect expires naturally */
	UPROPERTY(BlueprintAssignable, Category = "UW Status Effects|Events")
	FOnStatusEffectExpired OnEffectExpired;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	// ========== Internal State ==========

	/** Active effects mapped to remaining duration (-1 = indefinite) */
	TMap<EUWStatusEffectVisual, float> ActiveEffectDurations;

	/** Cached dynamic material instances (created from owner's mesh materials) */
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> DynamicMaterials;

	/** Original materials saved for cleanup/restore */
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInterface>> OriginalMaterials;

	/** Active Niagara particle components per effect */
	UPROPERTY()
	TMap<EUWStatusEffectVisual, TObjectPtr<UNiagaraComponent>> ActiveParticles;

	/** Active looping sound components per effect */
	UPROPERTY()
	TMap<EUWStatusEffectVisual, TObjectPtr<UAudioComponent>> ActiveSounds;

	/** Original animation play rate before any modification */
	float OriginalAnimRate = 1.0f;

	/** Whether we have stored the original anim rate */
	bool bHasStoredOriginalAnimRate = false;

	/** Whether dynamic materials have been initialized */
	bool bDynamicMaterialsInitialized = false;

	/** Running time accumulator for pulse calculations */
	float PulseTimeAccumulator = 0.0f;

	/** Cached reference to the owner's skeletal mesh */
	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> CachedMesh;

	/** Cached reference to the owner's ability system component */
	UPROPERTY()
	TObjectPtr<UAbilitySystemComponent> CachedASC;

	// ========== Visual Application (Internal) ==========

	/** Create dynamic material instances from the owner mesh and apply body tint */
	void ApplyBodyTint(const FLinearColor& Color, float Intensity, const FLinearColor& Emissive, float EmissiveIntensity, FName ParamName, float Dissolve);

	/** Spawn a Niagara particle system attached to the mesh */
	void ApplyParticleEffect(EUWStatusEffectVisual Effect, const FUWStatusEffectVisualConfig& Config);

	/** Apply post-process effect to local player camera */
	void ApplyPostProcess(const FPostProcessSettings& Settings);

	/** Modify the character's animation playback rate */
	void ApplyAnimRateScale(float Scale);

	/** Spawn a looping sound component */
	void PlaySoundLoop(EUWStatusEffectVisual Effect, const FUWStatusEffectVisualConfig& Config);

	// ========== Visual Removal (Internal) ==========

	/** Remove body tint and restore original materials */
	void RemoveBodyTint();

	/** Destroy particle component for a specific effect */
	void RemoveParticleEffect(EUWStatusEffectVisual Effect);

	/** Remove post-process modifications */
	void RemovePostProcess();

	/** Restore original animation play rate */
	void RestoreAnimRate();

	/** Stop and destroy sound component for a specific effect */
	void RemoveSoundLoop(EUWStatusEffectVisual Effect);

	// ========== Helpers ==========

	/** Find config for a given effect type. Returns nullptr if not found. */
	const FUWStatusEffectVisualConfig* FindConfig(EUWStatusEffectVisual Effect) const;

	/** Map a gameplay tag to a status effect visual type. Returns None if no mapping. */
	EUWStatusEffectVisual MapTagToEffect(const FGameplayTag& Tag) const;

	/** Ensure dynamic material instances are created from the owner's mesh */
	void EnsureDynamicMaterials();

	/** Get the owner's skeletal mesh component (cached) */
	USkeletalMeshComponent* GetOwnerMesh();

	/** Bind to the owner's AbilitySystemComponent delegates */
	void BindToASC();

	/** Unbind from ASC delegates */
	void UnbindFromASC();

	/** Populate default configs for all effect types (used when EffectConfigs is empty) */
	void PopulateDefaultConfigs();

	/** Recompute blended visuals from all active effects */
	void RecomputeBlendedVisuals();

	/** Apply all visuals for a single effect */
	void ApplyVisualsForEffect(EUWStatusEffectVisual Effect, const FUWStatusEffectVisualConfig& Config);

	/** Remove all visuals for a single effect */
	void RemoveVisualsForEffect(EUWStatusEffectVisual Effect);

	/** Compute the lowest anim rate scale among all active effects */
	float ComputeBlendedAnimRate() const;

	/** Check if any active effect has post-process */
	bool HasAnyPostProcessEffect() const;
};
