// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWCombatAIBridge.generated.h"

class UUWWeaponComponent;
class UUWMeleeAttack;
class UUWAggroComponent;
class UUWAIPerceptionComponent;
class UUWAIMemoryComponent;
class UUWRpaiStateAdapter;

/**
 * UWCombatAIBridge - Connects UWCombat damage events to the UWAI perception/aggro pipeline.
 * Add this to NPC pawns that have both combat and AI components.
 *
 * When the NPC takes damage (via weapon, melee, or projectile), this component:
 * 1. Adds threat to the AggroComponent from the attacker
 * 2. Broadcasts a combat stimulus so nearby NPCs become alert
 * 3. Stores the attacker in AI memory for investigation/pursuit
 * 4. Updates the RPAI state adapter's health + combat state
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWAI_API UUWCombatAIBridge : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWCombatAIBridge();

	/** Threat multiplier applied to damage amount when adding to aggro table */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Combat", meta = (ClampMin = "0.0"))
	float ThreatPerDamage = 1.0f;

	/** Radius to broadcast combat stimulus when this NPC takes damage */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Combat", meta = (ClampMin = "0.0"))
	float DamageStimulusRange = 1500.0f;

	/** Tag used for damage-related stimuli */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Combat")
	FGameplayTag DamageStimulusTag;

	/** Radius of threat influence registered on the influence map when damaged */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Combat", meta = (ClampMin = "0.0"))
	float ThreatInfluenceRadius = 2000.0f;

	/** Seconds before the threat source is removed from the influence map */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Combat", meta = (ClampMin = "0.0"))
	float ThreatInfluenceDecayTime = 10.0f;

	/** Manually notify this NPC that it was damaged (for non-weapon damage sources) */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Combat")
	void NotifyDamageReceived(AActor* Attacker, float DamageAmount, const FGameplayTag& DamageType);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Cached references to sibling components */
	UPROPERTY()
	TObjectPtr<UUWAggroComponent> AggroComp;

	UPROPERTY()
	TObjectPtr<UUWAIPerceptionComponent> PerceptionComp;

	UPROPERTY()
	TObjectPtr<UUWAIMemoryComponent> MemoryComp;

	UPROPERTY()
	TObjectPtr<UUWRpaiStateAdapter> StateAdapter;

	/** Bind to OnDamageDealt on any weapon/melee components on the owner's attacker.
	 *  We listen on the VICTIM side by binding to OnAnyDamage instead. */
	void BindToDamageEvents();
	void UnbindFromDamageEvents();

	/** UE built-in damage callback — catches all damage sources */
	UFUNCTION()
	void OnOwnerTakeAnyDamage(AActor* DamagedActor, float DamageAmount,
		const UDamageType* InDamageType, AController* InstigatedBy, AActor* DamageCauser);

	/** Process damage from any source */
	void HandleDamage(AActor* Attacker, float DamageAmount);

	/** Attacker → influence map source handle for threat layer */
	TMap<TWeakObjectPtr<AActor>, uint32> ThreatSourceHandles;

	/** Attacker → timer handle for auto-removal of threat sources */
	TMap<TWeakObjectPtr<AActor>, FTimerHandle> ThreatDecayTimers;

	/** Remove a threat source from the influence map and clean up tracking state */
	void RemoveThreatSource(AActor* Attacker);
};
