// Copyright NALWorlds Team. All Rights Reserved.
//
// UUWTraitComponent — per-actor permanent trait manager.
// Simpler than UWConditionComponent: no severity, no stages, no decay.
// Sprint 1 C5+C6: CDDA mutations are traits; conditions remain Hediff-style.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWTraitComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnTraitAdded, FGameplayTag, TraitTag);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnTraitRemoved, FGameplayTag, TraitTag);

UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWBIO_API UUWTraitComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWTraitComponent();

	/**
	 * Add a permanent trait. Server-authoritative: clients receive via replication.
	 * Idempotent — adding an already-present trait is a no-op.
	 * Broadcasts OnTraitAdded and UW.Event.TraitAdded gameplay message.
	 */
	UFUNCTION(BlueprintCallable, Category = "Trait")
	void AddTrait(FGameplayTag TraitTag);

	/** Remove a trait. Server-authoritative. */
	UFUNCTION(BlueprintCallable, Category = "Trait")
	void RemoveTrait(FGameplayTag TraitTag);

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Trait")
	bool HasTrait(FGameplayTag TraitTag) const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Trait")
	void GetTraits(TArray<FGameplayTag>& OutTraits) const;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(BlueprintAssignable, Category = "Trait")
	FUWOnTraitAdded OnTraitAdded;

	UPROPERTY(BlueprintAssignable, Category = "Trait")
	FUWOnTraitRemoved OnTraitRemoved;

protected:
	virtual void BeginPlay() override;

	/** Broadcasts UW.Event.TraitAdded through UUWGameplayMessageSubsystem. */
	void BroadcastTraitAdded(FGameplayTag TraitTag) const;

	/** Replicated array of currently-active permanent traits. */
	UPROPERTY(Replicated)
	TArray<FGameplayTag> ActiveTraits;
};
