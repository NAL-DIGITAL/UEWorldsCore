// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AlsxtCharacterAdvanced.h"
#include "GameplayTagAssetInterface.h"
#include "InputActionValue.h"
#include "Character/UWCharacterTypes.h"
#include "Core/UWGameplayTags.h"
#include "Core/UWScriptableTarget.h"
#include "GAS/UWAbilitySystemComponent.h"
#include "GAS/UWAttributeSet.h"
#include "Network/UWNetworkOptimizationComponent.h"
#include "UWCharacter.generated.h"

// AUWWater forward decl removed — UWWater lives in UWObjects, which already depends
// on UWCharacter. To avoid a cyclic DLL dep, water APIs here use AActor* and the
// caller (AUWWater) supplies itself as the volume. See UWWater.cpp.
class AUWPrimitive;
class AUWInteraction;
class UUWSubsystem;
class UUWInputConfig;
class UUWInputComponent;
class UUWAttributeSyncBridge;
class UIKRetargeter;

struct FAttackDoubleHitResult;
struct FAlsxtDamageResult;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWCustomMetricsReplicatedDelegate);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWActiveModifiersReplicatedDelegate);

/**
 * UWCharacter - Base character class for UE Worlds.
 * Combines ALSXT advanced locomotion + combat with UW systems (metrics, modifiers, interactions).
 * Inherits 22 mesh slots, 807 animations, impact reactions, target lock, and camera effects.
 */
UCLASS(Blueprintable)
class UWCHARACTER_API AUWCharacter : public AAlsxtCharacterAdvanced, public IGameplayTagAssetInterface, public IUWScriptableTarget
{
	GENERATED_BODY()

public:
	explicit AUWCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	// ========== IGameplayTagAssetInterface ==========
	virtual void GetOwnedGameplayTags(FGameplayTagContainer& TagContainer) const override;

	// ========== IAbilitySystemInterface (override ALSXT's version) ==========
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	// ========== Identity ==========

	/** Unique character ID */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Character|Identity", Replicated)
	FName CharacterID;

	/** Character display name */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Character|Identity", Replicated)
	FText CharacterDisplayName;

	/** Character tags for filtering and queries */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Character|Identity")
	FGameplayTagContainer CharacterTags;

	// ========== Metrics ==========

	/** Health metric — populated from GAS attributes on clients, struct is NOT replicated.
	 *  GAS Health/MaxHealth are the canonical network source of truth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Character|Metrics")
	FUWCharacterMetric Health;

	/** Stamina metric — populated from GAS attributes on clients, struct is NOT replicated.
	 *  GAS Stamina/MaxStamina are the canonical network source of truth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Character|Metrics")
	FUWCharacterMetric Stamina;

	/** Additional custom metrics */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_CustomMetrics, Category = "UW Character|Metrics")
	TArray<FUWCharacterMetric> CustomMetrics;

	/** Metrics managed by GAS AttributeSets — read-only via ModifyMetric, writable via ForceSetMetric */
	UPROPERTY()
	TSet<FName> GASManagedMetrics;

	/** Force-set a metric value without triggering GAS sync (used by AttributeSyncBridge).
	 *  Bypasses read-only guard for GAS-managed metrics. */
	UFUNCTION(BlueprintCallable, Category = "UW Character|Metrics")
	void ForceSetMetric(FName MetricName, float NewValue);

	/** Mark a metric as GAS-managed (read-only via ModifyMetric) */
	void MarkMetricAsGASManaged(FName MetricName);

	/** Get metric by name */
	UFUNCTION(BlueprintPure, Category = "UW Character|Metrics")
	FUWCharacterMetric GetMetric(FName MetricName) const;

	/** Get metric value */
	UFUNCTION(BlueprintPure, Category = "UW Character|Metrics")
	float GetMetricValue(FName MetricName) const;

	/** Get metric percent (0-1) */
	UFUNCTION(BlueprintPure, Category = "UW Character|Metrics")
	float GetMetricPercent(FName MetricName) const;

	/** Modify metric value */
	UFUNCTION(BlueprintCallable, Category = "UW Character|Metrics")
	void ModifyMetric(FName MetricName, float Delta, AActor* Causer = nullptr, bool bIsDamage = false);

	/** Set metric value directly */
	UFUNCTION(BlueprintCallable, Category = "UW Character|Metrics")
	void SetMetricValue(FName MetricName, float NewValue, AActor* Causer = nullptr);

	/** Shortcut for health */
	UFUNCTION(BlueprintPure, Category = "UW Character|Metrics")
	float GetHealth() const { return Health.CurrentValue; }

	UFUNCTION(BlueprintPure, Category = "UW Character|Metrics")
	float GetHealthPercent() const { return Health.GetPercent(); }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW Character|State")
	bool IsAlive() const { return CharacterLifeState == UWTags::State_Character_Alive || !CharacterLifeState.IsValid(); }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW Character|State")
	bool IsDead() const { return CharacterLifeState == UWTags::State_Character_Dead; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW Character|State")
	bool IsDying() const { return CharacterLifeState == UWTags::State_Character_Dying; }

	UFUNCTION(BlueprintCallable, Category = "UW Character|State")
	void SetCharacterLifeState(FGameplayTag NewState);

	/** Shortcut for stamina */
	UFUNCTION(BlueprintPure, Category = "UW Character|Metrics")
	float GetStamina() const { return Stamina.CurrentValue; }

	UFUNCTION(BlueprintPure, Category = "UW Character|Metrics")
	float GetStaminaPercent() const { return Stamina.GetPercent(); }

	// ========== Death ==========

	/** Current character life state (replaces EUWDeathState) */
	UPROPERTY(ReplicatedUsing = OnRep_CharacterLifeState, VisibleAnywhere, BlueprintReadOnly, Category = "UW Character|State")
	FGameplayTag CharacterLifeState;

	/** Duration to remain in Dying state before transitioning to Dead (allows death animations/effects) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Character|Death")
	float DyingDuration = 2.0f;

	/** Time to wait before respawn (-1 = no auto respawn) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Character|Death")
	float RespawnDelay = 5.0f;

	/** Kill the character */
	UFUNCTION(BlueprintCallable, Category = "UW Character|Death")
	virtual void Kill(AActor* Killer = nullptr);

	/** Start respawn process */
	UFUNCTION(BlueprintCallable, Category = "UW Character|Death")
	virtual void StartRespawn();

	/** Complete respawn */
	UFUNCTION(BlueprintCallable, Category = "UW Character|Death")
	virtual void FinishRespawn();

	// ========== Modifiers ==========

	/** Currently active modifiers */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_ActiveModifiers, Category = "UW Character|Modifiers")
	TArray<FUWActiveModifier> ActiveModifiers;

	/** Apply a modifier */
	UFUNCTION(BlueprintCallable, Category = "UW Character|Modifiers")
	void ApplyModifier(const FUWActiveModifier& Modifier);

	/** Remove modifier by ID */
	UFUNCTION(BlueprintCallable, Category = "UW Character|Modifiers")
	void RemoveModifier(FName ModifierID);

	// ========== Server RPCs ==========

	UFUNCTION(Server, Reliable, WithValidation)
	void Server_ModifyMetric(FName MetricName, float Delta, AActor* Causer, bool bIsDamage);

	UFUNCTION(Server, Reliable, WithValidation)
	void Server_ApplyModifier(const FUWActiveModifier& Modifier);

	UFUNCTION(Server, Reliable, WithValidation)
	void Server_RemoveModifier(FName ModifierID);

	/** Remove all modifiers from source */
	UFUNCTION(BlueprintCallable, Category = "UW Character|Modifiers")
	void RemoveModifiersFromSource(AActor* Source);

	/** Check if has modifier with tag */
	UFUNCTION(BlueprintPure, Category = "UW Character|Modifiers")
	bool HasModifierWithTag(FGameplayTag Tag) const;

	/** Get total modifier value for metric */
	UFUNCTION(BlueprintPure, Category = "UW Character|Modifiers")
	float GetTotalModifierValue(FName MetricName) const;

	// ========== Interactions ==========

	/** Current interaction capability */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Character|Interaction")
	EUWInteractionCapability InteractionCapability = EUWInteractionCapability::Full;

	/** Maximum interaction distance */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Character|Interaction", meta = (ClampMin = "0.0"))
	float InteractionRange = 300.0f;

	/** Currently focused interaction */
	UPROPERTY(BlueprintReadOnly, Category = "UW Character|Interaction")
	TWeakObjectPtr<AUWInteraction> FocusedInteraction;

	/** Can this character interact? */
	UFUNCTION(BlueprintPure, Category = "UW Character|Interaction")
	bool CanInteract() const;

	/** Try to interact with focused object */
	UFUNCTION(BlueprintCallable, Category = "UW Character|Interaction")
	bool TryInteract();

	/** Find nearest interaction in range */
	UFUNCTION(BlueprintCallable, Category = "UW Character|Interaction")
	AUWInteraction* FindNearestInteraction();

	/** Update interaction focus (call periodically or on input) */
	UFUNCTION(BlueprintCallable, Category = "UW Character|Interaction")
	void UpdateInteractionFocus();

	// ========== Events ==========

	/** Called when any metric changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Character|Events")
	FUWMetricChangedDelegate OnMetricChanged;

	/** Called when character dies */
	UPROPERTY(BlueprintAssignable, Category = "UW Character|Events")
	FUWCharacterDeathDelegate OnDeath;

	/** Called when modifier is applied */
	UPROPERTY(BlueprintAssignable, Category = "UW Character|Events")
	FUWModifierDelegate OnModifierApplied;

	/** Called when modifier is removed */
	UPROPERTY(BlueprintAssignable, Category = "UW Character|Events")
	FUWModifierDelegate OnModifierRemoved;

	/** Called when CustomMetrics array replicates to clients */
	UPROPERTY(BlueprintAssignable, Category = "UW Character|Events")
	FUWCustomMetricsReplicatedDelegate OnCustomMetricsReplicated;

	/** Called when ActiveModifiers array replicates to clients */
	UPROPERTY(BlueprintAssignable, Category = "UW Character|Events")
	FUWActiveModifiersReplicatedDelegate OnActiveModifiersReplicated;

	// ========== Input ==========

	/**
	 * Input configuration (tag→InputAction mapping + platform IMCs).
	 * Assign via Blueprint defaults or per-world game mode.
	 * If null, input binding is skipped (for AI-controlled characters).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW Character|Input")
	TObjectPtr<UUWInputConfig> InputConfig;

	/** Mouse look sensitivity multiplier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Character|Input", meta = (ClampMin = "0.1", ClampMax = "10.0"))
	float LookSensitivityMouse = 1.0f;

	/** Stick look sensitivity (degrees/sec at full deflection) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Character|Input", meta = (ClampMin = "10.0", ClampMax = "300.0"))
	float LookSensitivityStick = 75.0f;

	/** Whether sprint is toggle or hold */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Character|Input")
	bool bSprintToggle = false;

	/** Whether crouch is toggle or hold */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Character|Input")
	bool bCrouchToggle = true;

	// ========== VRM Dual-Mode ==========
	UPROPERTY(ReplicatedUsing = OnRep_MeshMode, EditAnywhere, BlueprintReadWrite, Category = "UW Character|Mesh")
	EUWCharacterMeshMode MeshMode = EUWCharacterMeshMode::Modular;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Character|Mesh",
		meta = (EditCondition = "MeshMode == EUWCharacterMeshMode::VRM"))
	TSoftObjectPtr<USkeletalMesh> VRMMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Character|Mesh",
		meta = (EditCondition = "MeshMode == EUWCharacterMeshMode::VRM"))
	TSoftObjectPtr<UIKRetargeter> VRMRetargeter;

	UFUNCTION()
	void OnRep_MeshMode();
	void SetupMeshMode();

	// ========== Swimming ==========

	/** Whether the character is currently in a water volume */
	UPROPERTY(ReplicatedUsing = OnRep_bIsSwimming, BlueprintReadOnly, Category = "UW Swimming|State")
	bool bIsSwimming = false;

	/** Whether the character's head is below the water surface */
	UPROPERTY(ReplicatedUsing = OnRep_bIsUnderwater, BlueprintReadOnly, Category = "UW Swimming|State")
	bool bIsUnderwater = false;

	/** The water volume the character is currently in (null if not in water).
	 *  Typed as AActor to decouple from UWObjects (which would otherwise create a
	 *  cyclic UWCharacter ↔ UWObjects DLL dependency). At runtime this is always
	 *  an AUWWater* from UWObjects. */
	UPROPERTY(BlueprintReadOnly, Category = "UW Swimming|State")
	TWeakObjectPtr<AActor> CurrentWaterVolume;

	/** Multiplier applied to the water volume's swim speed for this character */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Swimming|Config", meta = (ClampMin = "0.1", ClampMax = "5.0"))
	float SwimSpeedMultiplier = 1.0f;

	/** Called by AUWWater when the character enters a water volume.
	 *  WaterVolume is typed as AActor to keep UWCharacter decoupled from UWObjects;
	 *  the actual runtime type is AUWWater*.
	 *  @param WaterVolume The water volume being entered
	 *  @param WaterSwimSpeed The swim speed configured on the water volume
	 *  @param WaterOxygenDrainRate The oxygen drain rate configured on the water volume */
	UFUNCTION(BlueprintCallable, Category = "UW Swimming")
	void EnterWater(AActor* WaterVolume, float WaterSwimSpeed = 300.0f, float WaterOxygenDrainRate = 2.0f);

	/** Called by AUWWater when the character exits a water volume */
	UFUNCTION(BlueprintCallable, Category = "UW Swimming")
	void ExitWater();

	/** Get the effective swim speed (water volume speed * multiplier) */
	UFUNCTION(BlueprintPure, Category = "UW Swimming")
	float GetSwimSpeed() const;

	/** Is the character currently swimming? */
	UFUNCTION(BlueprintPure, Category = "UW Swimming")
	bool IsSwimming() const { return bIsSwimming; }

	/** Is the character's head below the water surface? */
	UFUNCTION(BlueprintPure, Category = "UW Swimming")
	bool IsUnderwater() const { return bIsUnderwater; }

	/** Set underwater state (called by AUWWater during submersion tracking) */
	void SetIsUnderwater(bool bNewUnderwater);

	/** Returns true if this character has a UWSurvivalStatsComponent with oxygen tracking.
	 *  Used by AUWWater to decide between legacy breath-timer drowning and oxygen-based drowning. */
	UFUNCTION(BlueprintPure, Category = "UW Swimming")
	bool HasOxygenSystem() const;

	// ========== Bridge Components ==========
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW Character|Bridges")
	TObjectPtr<UUWAttributeSyncBridge> AttributeSyncBridge;

	// ========== ALSXT Interface Overrides ==========
	UFUNCTION(BlueprintCallable, Category = "UW Character|Metrics")
	FGameplayTag GetCurrentStatusTag() const;
	UFUNCTION(BlueprintCallable, Category = "UW Character|Metrics")
	FGameplayTag GetStaminaLevelTag() const;

	virtual void OnActorAttackCollision_Implementation(FAttackDoubleHitResult Hit) override;
	virtual FAlsxtDamageResult CalculateActualDamage_Implementation(FAttackDoubleHitResult Hit) override;
	virtual void AddCollisionImpulse_Implementation(FVector NewImpulse) override;

protected:
	friend class UUWAttributeSyncBridge;
	friend class UUWAttributeSet;

	// ========== Input Callbacks ==========

	/** Movement input (WASD / Left Stick) → AddMovementInput for ALS */
	void Input_Move(const FInputActionValue& Value);

	/** Mouse look → direct controller rotation */
	void Input_LookMouse(const FInputActionValue& Value);

	/** Gamepad stick look → delta-time-scaled rotation */
	void Input_LookStick(const FInputActionValue& Value);

	/** Jump started */
	void Input_Jump(const FInputActionValue& Value);

	/** Jump released (variable jump height) */
	void Input_StopJump(const FInputActionValue& Value);

	/** Sprint pressed */
	void Input_Sprint(const FInputActionValue& Value);

	/** Sprint released (for hold mode) */
	void Input_StopSprint(const FInputActionValue& Value);

	/** Crouch toggle */
	void Input_Crouch(const FInputActionValue& Value);

	/** Interact with focused object */
	void Input_Interact(const FInputActionValue& Value);

	/** Auto-run toggle */
	void Input_AutoRun(const FInputActionValue& Value);

	/** Toggle camera view mode (1st person ↔ 3rd person) */
	void Input_CameraToggle(const FInputActionValue& Value);

	/** GAS bridge — ability input pressed (tag passed from binding) */
	void Input_AbilityInputTagPressed(FGameplayTag InputTag);

	/** GAS bridge — ability input released */
	void Input_AbilityInputTagReleased(FGameplayTag InputTag);

	// ========== GAS ==========

	/** Network optimization component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Network")
	TObjectPtr<UUWNetworkOptimizationComponent> NetworkOptimizationComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW Character|GAS")
	TObjectPtr<UUWAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY()
	TObjectPtr<UUWAttributeSet> AttributeSet;

	virtual void PossessedBy(AController* NewController) override;
	virtual void Restart() override;
	virtual void OnRep_PlayerState() override;

	/** Check if ALS is properly configured (Settings + Mesh + AnimInstance) */
	bool IsALSReady() const;
	void InitializeAbilitySystem();

	// ========== Lifecycle ==========

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ========== Blueprint Events ==========

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Character|Events", meta = (DisplayName = "On Metric Changed"))
	void K2_OnMetricChanged(const FUWMetricChangeInfo& ChangeInfo);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Character|Events", meta = (DisplayName = "On Death"))
	void K2_OnDeath(const FUWDeathContext& DeathContext);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Character|Events", meta = (DisplayName = "On Respawn"))
	void K2_OnRespawn();

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Character|Events", meta = (DisplayName = "On Modifier Applied"))
	void K2_OnModifierApplied(const FUWActiveModifier& Modifier);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Character|Events", meta = (DisplayName = "On Modifier Removed"))
	void K2_OnModifierRemoved(const FUWActiveModifier& Modifier);

	/** Blueprint event when character enters water. WaterVolume is the actor (always AUWWater at runtime).
	 *  Typed as AActor* to keep UWCharacter decoupled from UWObjects (cf. CurrentWaterVolume). */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Swimming|Events", meta = (DisplayName = "On Entered Water"))
	void K2_OnEnteredWater(AActor* WaterVolume);

	/** Blueprint event when character exits water */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Swimming|Events", meta = (DisplayName = "On Exited Water"))
	void K2_OnExitedWater();

	/** Blueprint event when character becomes fully submerged */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Swimming|Events", meta = (DisplayName = "On Submerged"))
	void K2_OnSubmerged();

	/** Blueprint event when character surfaces from underwater */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Swimming|Events", meta = (DisplayName = "On Surfaced"))
	void K2_OnSurfaced();

	// ========== Replication ==========

	UFUNCTION()
	void OnRep_CharacterLifeState();

	UFUNCTION()
	void OnRep_CustomMetrics();

	UFUNCTION()
	void OnRep_ActiveModifiers();

	UFUNCTION()
	void OnRep_bIsSwimming();

	UFUNCTION()
	void OnRep_bIsUnderwater();

	// ========== Internal ==========

	/** Apply damage to health */
	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	/** Internal metric modification */
	void Internal_ModifyMetric(FUWCharacterMetric& Metric, float Delta, AActor* Causer, bool bIsDamage);

	/** Find metric by name */
	FUWCharacterMetric* FindMetricMutable(FName MetricName);
	const FUWCharacterMetric* FindMetric(FName MetricName) const;

	/** Sync a metric's current/max values to the corresponding GAS attribute (if any).
	 *  Called on SERVER after metric struct is modified (ModifyMetric path). */
	void SyncMetricToGAS(const FUWCharacterMetric& Metric);

	/** Update metric struct from a GAS attribute change.
	 *  Called from UUWAttributeSet OnRep (CLIENT) and PostGameplayEffectExecute (SERVER).
	 *  Does NOT call SyncMetricToGAS — avoids feedback loops. */
	void UpdateMetricFromGAS(const FGameplayAttribute& Attr, float NewValue);

	/** Update metric regeneration */
	void UpdateMetricRegeneration(float DeltaTime);

	/** Update active modifiers (tick down durations) */
	void UpdateModifiers(float DeltaTime);

	/** Update swimming state: applies buoyancy, checks submersion, handles oxygen via UWSurvivalStatsComponent */
	void UpdateSwimming(float DeltaTime);

	/** Handle death */
	void HandleDeath(AActor* Killer);

private:
	/** Handles for ability input bindings (for cleanup) */
	TArray<uint32> AbilityInputBindHandles;

	/** Auto-run state */
	bool bAutoRunning = false;

	/** Timers for regeneration delay */
	TMap<FName, float> RegenDelayTimers;

	/** Cached subsystem reference */
	UPROPERTY()
	TObjectPtr<UUWSubsystem> CachedSubsystem;

	UUWSubsystem* GetSubsystem();

	/** Respawn timer handle */
	FTimerHandle RespawnTimerHandle;

	/** Cached swim speed from current water volume */
	float CachedWaterSwimSpeed = 300.0f;

	/** Cached oxygen drain rate from current water volume */
	float CachedWaterOxygenDrainRate = 2.0f;
};
