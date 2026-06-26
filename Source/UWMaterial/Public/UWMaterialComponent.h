// Copyright NALWorlds Team. All Rights Reserved.
//
// UUWMaterialComponent — per-actor material identity.
//
// Stores a replicated MaterialTag and exposes the resolved UUWMaterialDef
// via the registry. Phase transitions (handled by UUWThermalMaterialComponent
// or reaction rules) call SetMaterial() on the server, which replicates and
// fires OnMaterialChanged.
//
// Architectural rule: state lives in this tag, not in a parallel store
// (see arch doc section 10, rule #1).

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWMaterialComponent.generated.h"

class UUWMaterialDef;

/** Broadcast when MaterialTag changes (either server-set or replicated to client). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnMaterialChanged, FGameplayTag, OldTag, FGameplayTag, NewTag);

UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWMATERIAL_API UUWMaterialComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWMaterialComponent();

	/** Current material identity. Server-authoritative; replicated to clients. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Material", ReplicatedUsing = OnRep_MaterialTag)
	FGameplayTag MaterialTag;

	/** RepNotify — fires OnMaterialChanged on clients. */
	UFUNCTION()
	void OnRep_MaterialTag(FGameplayTag OldTag);

	/** Resolve the current material def via the registry. nullptr if unregistered. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Material")
	UUWMaterialDef* GetMaterialDef() const;

	/**
	 * Server-only setter. On the client this is silently ignored — call from the
	 * server (or via a server RPC on the owning actor). Triggers OnMaterialChanged
	 * locally on the server immediately, and on clients after replication.
	 */
	UFUNCTION(BlueprintCallable, Category = "Material")
	void SetMaterial(FGameplayTag NewTag);

	// UActorComponent interface — needed for replication
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Multicast event raised whenever MaterialTag changes (server + clients). */
	UPROPERTY(BlueprintAssignable, Category = "Material")
	FUWOnMaterialChanged OnMaterialChanged;
};
