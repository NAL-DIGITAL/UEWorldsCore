// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "Building/UWBuildingTypes.h"
#include "UWStructuralIntegrityComponent.generated.h"

class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWStructureCollapsedDelegate, AActor*, CollapsedActor);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWMaterialUpgradedDelegate, EUWBuildingMaterial, OldMaterial, EUWBuildingMaterial, NewMaterial);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWStructuralHealthChangedDelegate, float, NewHealth, float, MaxHealth);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWStabilityChangedDelegate, bool, bNewStability);

/**
 * UWStructuralIntegrityComponent
 *
 * Opt-in component added to building pieces when UWBuildingComponent::bEnableStructuralIntegrity
 * is true. Provides Valheim-style structural integrity: pieces need a valid support chain
 * back to the ground. When a supporting piece is destroyed, a BFS cascade check propagates
 * upward — unsupported pieces collapse with a staggered domino-effect delay.
 *
 * Also manages material tiers (Twig → Reinforced), health, damage (with per-type multipliers),
 * repair, and visual mesh swapping on upgrade.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWGAMEPLAY_API UUWStructuralIntegrityComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWStructuralIntegrityComponent();

	// ========== Properties ==========

	/** Whether this piece is directly on terrain or is a grounded foundation */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Building|Integrity")
	bool bIsGrounded = false;

	/** Distance (in hops) from the nearest grounded node. 0 = grounded */
	UPROPERTY(BlueprintReadOnly, Category = "UW Building|Integrity")
	int32 DistanceFromGround = 0;

	/** Maximum allowed hops from ground before this piece is considered unstable */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Building|Integrity", meta = (ClampMin = "1", ClampMax = "20"))
	int32 MaxSupportDistance = 6;

	/** Actors providing structural support to this piece */
	TArray<TWeakObjectPtr<AActor>> SupportingActors;

	/** Actors that this piece structurally supports */
	TArray<TWeakObjectPtr<AActor>> SupportedActors;

	/** Current building material */
	UPROPERTY(ReplicatedUsing = OnRep_CurrentMaterial, EditAnywhere, BlueprintReadWrite, Category = "UW Building|Materials")
	EUWBuildingMaterial CurrentMaterial = EUWBuildingMaterial::Twig;

	/** Current health (replicated) */
	UPROPERTY(ReplicatedUsing = OnRep_CurrentHealth, BlueprintReadOnly, Category = "UW Building|Integrity")
	float CurrentHealth = 50.0f;

	/** Maximum health derived from the material tier */
	UPROPERTY(BlueprintReadOnly, Category = "UW Building|Integrity")
	float MaxHealth = 50.0f;

	/** Whether this piece has a valid support chain to the ground (replicated) */
	UPROPERTY(ReplicatedUsing = OnRep_bIsStable, BlueprintReadOnly, Category = "UW Building|Integrity")
	bool bIsStable = true;

	/** Material tier lookup table. If empty, uses built-in defaults */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Building|Materials")
	TArray<FUWMaterialTier> MaterialTiers;

	/** Delay in seconds per hop for cascade collapse (domino effect). E.g. 0.15 = 0.15s per hop */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Building|Integrity", meta = (ClampMin = "0.0"))
	float CollapseDelayPerHop = 0.15f;

	/** Radius to search for nearby building pieces when auto-detecting support connections */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Building|Integrity", meta = (ClampMin = "10.0"))
	float SupportDetectionRadius = 150.0f;

	/** Distance to trace downward for ground contact detection */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Building|Integrity", meta = (ClampMin = "10.0"))
	float GroundTraceDistance = 50.0f;

	/** Whether the piece is currently upgrading */
	UPROPERTY(BlueprintReadOnly, Category = "UW Building|Materials")
	bool bIsUpgrading = false;

	// ========== Events ==========

	/** Fired when this piece collapses due to lack of structural support */
	UPROPERTY(BlueprintAssignable, Category = "UW Building|Integrity|Events")
	FUWStructureCollapsedDelegate OnCollapsed;

	/** Fired when material tier changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Building|Materials|Events")
	FUWMaterialUpgradedDelegate OnMaterialUpgraded;

	/** Fired when health changes (damage or repair) */
	UPROPERTY(BlueprintAssignable, Category = "UW Building|Integrity|Events")
	FUWStructuralHealthChangedDelegate OnHealthChanged;

	/** Fired when stability status changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Building|Integrity|Events")
	FUWStabilityChangedDelegate OnStabilityChanged;

	// ========== Stability Functions ==========

	/** Recalculate this piece's stability by checking for a valid support chain to any grounded piece via BFS */
	UFUNCTION(BlueprintCallable, Category = "UW Building|Integrity")
	void CalculateStability();

	/** Trace downward to check if this piece is sitting on terrain/ground */
	UFUNCTION(BlueprintPure, Category = "UW Building|Integrity")
	bool CheckGroundContact() const;

	/** Register a mutual support connection between this piece and another */
	UFUNCTION(BlueprintCallable, Category = "UW Building|Integrity")
	void AddSupportConnection(AActor* Other);

	/** Remove a support connection and cascade-check stability */
	UFUNCTION(BlueprintCallable, Category = "UW Building|Integrity")
	void RemoveSupportConnection(AActor* Other);

	/** Called when a supporting piece is removed — triggers recalculation and potential collapse */
	UFUNCTION(BlueprintCallable, Category = "UW Building|Integrity")
	void OnSupportRemoved();

	/** Collapse this piece: play FX, destroy actor, cascade to supported actors */
	UFUNCTION(BlueprintCallable, Category = "UW Building|Integrity")
	void Collapse();

	/** Find nearby building pieces and auto-register support connections */
	UFUNCTION(BlueprintCallable, Category = "UW Building|Integrity")
	void AutoDetectSupportConnections();

	// ========== Material Functions ==========

	/** Upgrade to a new material tier. Returns true if upgrade started successfully */
	UFUNCTION(BlueprintCallable, Category = "UW Building|Materials")
	bool UpgradeMaterial(EUWBuildingMaterial NewMaterial);

	/** Apply damage to this piece. Applies material-specific multipliers. Returns actual damage dealt */
	UFUNCTION(BlueprintCallable, Category = "UW Building|Integrity")
	float ApplyDamage(float Amount, FGameplayTag DamageType);

	/** Repair this piece by the given amount, clamped to MaxHealth */
	UFUNCTION(BlueprintCallable, Category = "UW Building|Integrity")
	void Repair(float Amount);

	/** Get the material tier data for the current material. Returns default if not found */
	UFUNCTION(BlueprintPure, Category = "UW Building|Materials")
	FUWMaterialTier GetMaterialTier() const;

	/** Get the material tier data for a specific material. Returns default if not found */
	UFUNCTION(BlueprintPure, Category = "UW Building|Materials")
	FUWMaterialTier GetMaterialTierFor(EUWBuildingMaterial Material) const;

	/** Get health as a fraction (0-1) */
	UFUNCTION(BlueprintPure, Category = "UW Building|Integrity")
	float GetHealthPercent() const;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ========== Replication Callbacks ==========

	UFUNCTION()
	void OnRep_CurrentHealth();

	UFUNCTION()
	void OnRep_CurrentMaterial();

	UFUNCTION()
	void OnRep_bIsStable();

private:
	/** BFS traversal to find shortest path to any grounded node. Returns hop count, or -1 if unreachable */
	int32 BFSDistanceToGround() const;

	/** Execute the cascade collapse on supported actors with staggered delays */
	void CascadeCollapseToSupported(int32 HopOffset);

	/** Clean stale (destroyed) actors from support arrays */
	void CleanupStaleConnections();

	/** Apply material tier data: set MaxHealth, clamp CurrentHealth */
	void ApplyMaterialTierData(const FUWMaterialTier& Tier);

	/** Swap the static mesh on the owner actor if a MeshOverride is set for the current tier */
	void ApplyMeshOverride(const FUWMaterialTier& Tier);

	/** Initialize default material tiers if MaterialTiers is empty */
	void InitializeDefaultMaterialTiers();

	/** Handle upgrade timer completion */
	void OnUpgradeComplete(EUWBuildingMaterial NewMaterial);

	/** Timer handle for in-progress upgrade */
	FTimerHandle UpgradeTimerHandle;

	/** Timer handle for delayed collapse */
	FTimerHandle CollapseTimerHandle;

	/** Maximum BFS depth to prevent runaway traversals */
	static constexpr int32 MaxBFSDepth = 64;
};
