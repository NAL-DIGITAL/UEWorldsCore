// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWCombatReactionBridge.generated.h"

struct FAttackDoubleHitResult;
struct FHitResult;
class UAlsxtImpactReactionComponent;

/**
 * UUWCombatReactionBridge -- translates UWCombat damage events into ALSXT visual reactions.
 *
 * Listens to OnHitTarget (for FHitResult data) and OnDamageDealt (for damage amount/type),
 * converts to FAttackDoubleHitResult, and calls ImpactReactionComponent::AttackReaction().
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWCOMBAT_API UUWCombatReactionBridge : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWCombatReactionBridge();

	virtual void BeginPlay() override;

	/** Convert damage amount to ALSXT strength tag using configurable thresholds */
	UFUNCTION(BlueprintCallable, Category = "UW|Bridge")
	FGameplayTag DamageToStrengthTag(float Damage) const;

	/** Convert UW damage type tag to ALSXT impact form tag */
	UFUNCTION(BlueprintCallable, Category = "UW|Bridge")
	static FGameplayTag DamageTypeToImpactFormTag(const FGameplayTag& DamageType);

	/** Convert bone name to ALSXT impact location tag */
	UFUNCTION(BlueprintCallable, Category = "UW|Bridge")
	static FGameplayTag BoneToImpactLocationTag(FName BoneName);

	/** Configurable damage thresholds */
	UPROPERTY(EditAnywhere, Category = "UW|Bridge")
	float MediumDamageThreshold = 20.0f;

	UPROPERTY(EditAnywhere, Category = "UW|Bridge")
	float HeavyDamageThreshold = 50.0f;

private:
	UFUNCTION()
	void OnWeaponHit(const FHitResult& HitResult);

	UFUNCTION()
	void OnWeaponDamageDealt(AActor* DamagedActor, float DamageAmount,
		const FGameplayTag& DamageType, AActor* Instigator);

	UFUNCTION()
	void OnMeleeHit(AActor* HitActor, const FHitResult& HitResult, int32 ComboIndex);

	UFUNCTION()
	void OnMeleeDamageDealt(AActor* DamagedActor, float DamageAmount,
		const FGameplayTag& DamageType, AActor* Instigator);

	void TriggerImpactReaction(AActor* Victim, float Damage,
		const FGameplayTag& DamageType, const FHitResult* CachedHit);

	/** Cached hit results per victim (from OnHitTarget, consumed by OnDamageDealt) */
	TMap<TWeakObjectPtr<AActor>, FHitResult> CachedHitResults;

	static TMap<FGameplayTag, FGameplayTag> DamageTypeToFormMap;
	static TMap<FName, FGameplayTag> BoneToLocationMap;
	static bool bMapsInitialized;
	static void InitializeMaps();
};
