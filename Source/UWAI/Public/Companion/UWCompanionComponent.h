// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/OnlineReplStructs.h"
#include "Companion/UWCompanionTypes.h"
#include "UWCompanionComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWCompanionStateChangedDelegate, AActor*, Companion, EUWCompanionState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWCompanionTamedDelegate, AActor*, Companion, AActor*, Tamer);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWCompanionDiedDelegate, AActor*, Companion, AActor*, Killer);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWCompanionMountedDelegate, AActor*, Companion, ACharacter*, Rider);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWCompanionDismountedDelegate, AActor*, Companion, ACharacter*, Rider);

/**
 * UWCompanionComponent — Core companion logic attached to any companion actor.
 *
 * Manages companion state machine (follow/guard/attack/mount/rest/dead),
 * taming, feeding, hunger/mood simulation, and basic AI movement.
 *
 * Movement uses simple vector-math following with arrival behavior.
 * For Combat role companions, attack behavior uses a basic melee range check.
 *
 * Attach to any actor that should behave as a player's companion. The
 * UWCompanionSubsystem manages spawning and registration; this component
 * handles per-instance behavior.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWAI_API UUWCompanionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWCompanionComponent();

	// ===== Configuration =====

	/** Companion definition (role, stats template, mount settings, etc.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Config")
	FUWCompanionDefinition Definition;

	/** Player who owns/tamed this companion */
	UPROPERTY(ReplicatedUsing = OnRep_OwnerPlayerID, BlueprintReadOnly, Category = "UW Companion|State")
	FUniqueNetIdRepl OwnerPlayerID;

	/** Current behavioral state */
	UPROPERTY(ReplicatedUsing = OnRep_CurrentState, BlueprintReadOnly, Category = "UW Companion|State")
	EUWCompanionState CurrentState = EUWCompanionState::Idle;

	/** Current mood (affects animations and behavior thresholds) */
	UPROPERTY(ReplicatedUsing = OnRep_CurrentMood, BlueprintReadOnly, Category = "UW Companion|State")
	EUWCompanionMood CurrentMood = EUWCompanionMood::Neutral;

	/** Live runtime stats */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Stats")
	FUWCompanionStats Stats;

	/** Actor to follow (usually the owner's character) */
	UPROPERTY(BlueprintReadWrite, Category = "UW Companion|Movement")
	TWeakObjectPtr<AActor> FollowTarget;

	/** Distance to maintain from follow target */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Movement", meta = (ClampMin = "50.0"))
	float FollowDistance = 200.0f;

	/** Location to guard when in Guard state */
	UPROPERTY(BlueprintReadWrite, Category = "UW Companion|Movement")
	FVector GuardLocation = FVector::ZeroVector;

	/** Radius around guard location to detect hostiles */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Movement", meta = (ClampMin = "100.0"))
	float GuardRadius = 500.0f;

	/** Whether this companion has not been tamed yet */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Taming")
	bool bIsWild = true;

	/** Hunger drain rate per second */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Config", meta = (ClampMin = "0.0"))
	float HungerDrainRate = 0.05f;

	/** Loyalty loss rate per second when hunger is at 100 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Config", meta = (ClampMin = "0.0"))
	float LoyaltyLossRate = 0.1f;

	/** Stamina drain rate per second when mount is sprinting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Config", meta = (ClampMin = "0.0"))
	float StaminaDrainRate = 5.0f;

	/** Stamina regen rate per second when not sprinting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Config", meta = (ClampMin = "0.0"))
	float StaminaRegenRate = 10.0f;

	/** Attack range for Combat companions */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Combat", meta = (ClampMin = "50.0"))
	float AttackRange = 150.0f;

	/** Cooldown between attacks (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Combat", meta = (ClampMin = "0.1"))
	float AttackCooldown = 1.5f;

	/** Health regeneration rate per second when resting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Config", meta = (ClampMin = "0.0"))
	float RestingHealthRegen = 5.0f;

	/** Hunger restored when fed (subtracted from current hunger) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Config", meta = (ClampMin = "1.0"))
	float FeedHungerRestore = 30.0f;

	/** Loyalty gained when fed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Config", meta = (ClampMin = "0.0"))
	float FeedLoyaltyBonus = 5.0f;

	// ===== Commands =====

	/** Assign an owner to this companion (tame/claim) */
	UFUNCTION(BlueprintCallable, Category = "UW Companion|Ownership")
	void SetCompanionOwner(const FUniqueNetIdRepl& NewOwnerID);

	/** Transition to a new behavioral state */
	UFUNCTION(BlueprintCallable, Category = "UW Companion|State")
	void SetState(EUWCompanionState NewState);

	/** Command: follow a target actor */
	UFUNCTION(BlueprintCallable, Category = "UW Companion|Commands")
	void CommandFollow(AActor* Target);

	/** Command: stay and guard current location */
	UFUNCTION(BlueprintCallable, Category = "UW Companion|Commands")
	void CommandStay();

	/** Command: attack a target (Combat role only) */
	UFUNCTION(BlueprintCallable, Category = "UW Companion|Commands")
	void CommandAttack(AActor* Target);

	/** Command: return to owner */
	UFUNCTION(BlueprintCallable, Category = "UW Companion|Commands")
	void CommandReturn();

	/** Dismiss (despawn) this companion */
	UFUNCTION(BlueprintCallable, Category = "UW Companion|Commands")
	void Dismiss();

	/** Feed the companion to restore hunger and increase loyalty */
	UFUNCTION(BlueprintCallable, Category = "UW Companion|Commands")
	void Feed(FName ItemID);

	/** Attempt to tame a wild companion. Returns true on success. */
	UFUNCTION(BlueprintCallable, Category = "UW Companion|Taming")
	bool TryTame(AActor* Player, FName ItemID);

	/** Mount this companion (for mountable companions) */
	UFUNCTION(BlueprintCallable, Category = "UW Companion|Mount")
	bool Mount(ACharacter* Rider);

	/** Dismount the current rider */
	UFUNCTION(BlueprintCallable, Category = "UW Companion|Mount")
	void Dismount();

	/** Apply damage to the companion */
	UFUNCTION(BlueprintCallable, Category = "UW Companion|Combat")
	void ApplyDamage(float DamageAmount, AActor* DamageCauser);

	/** Revive a dead companion with a percentage of max health */
	UFUNCTION(BlueprintCallable, Category = "UW Companion|Commands")
	void Revive(float HealthPercent = 0.5f);

	// ===== Queries =====

	UFUNCTION(BlueprintPure, Category = "UW Companion|State")
	bool IsAlive() const { return Stats.IsAlive(); }

	UFUNCTION(BlueprintPure, Category = "UW Companion|State")
	bool IsMounted() const { return CurrentState == EUWCompanionState::Mounted; }

	UFUNCTION(BlueprintPure, Category = "UW Companion|State")
	bool IsWild() const { return bIsWild; }

	UFUNCTION(BlueprintPure, Category = "UW Companion|State")
	EUWCompanionRole GetRole() const { return Definition.Role; }

	UFUNCTION(BlueprintPure, Category = "UW Companion|State")
	ACharacter* GetCurrentRider() const { return CurrentRider.Get(); }

	UFUNCTION(BlueprintPure, Category = "UW Companion|State")
	AActor* GetAttackTarget() const { return AttackTarget.Get(); }

	/** Set whether the mount is sprinting (drives stamina drain in TickMounted) */
	UFUNCTION(BlueprintCallable, Category = "UW Companion|Mount")
	void SetMountSprinting(bool bSprinting) { bMountSprinting = bSprinting; }

	// ===== Delegates =====

	UPROPERTY(BlueprintAssignable, Category = "UW Companion|Events")
	FUWCompanionStateChangedDelegate OnCompanionStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "UW Companion|Events")
	FUWCompanionTamedDelegate OnCompanionTamed;

	UPROPERTY(BlueprintAssignable, Category = "UW Companion|Events")
	FUWCompanionDiedDelegate OnCompanionDied;

	UPROPERTY(BlueprintAssignable, Category = "UW Companion|Events")
	FUWCompanionMountedDelegate OnCompanionMounted;

	UPROPERTY(BlueprintAssignable, Category = "UW Companion|Events")
	FUWCompanionDismountedDelegate OnCompanionDismounted;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_OwnerPlayerID();

	UFUNCTION()
	void OnRep_CurrentState();

	UFUNCTION()
	void OnRep_CurrentMood();

private:
	/** Current attack target (for Combat companions) */
	TWeakObjectPtr<AActor> AttackTarget;

	/** Current rider (when mounted) */
	TWeakObjectPtr<ACharacter> CurrentRider;

	/** Time since last attack */
	float AttackCooldownTimer = 0.0f;

	/** Whether the mount is currently sprinting */
	bool bMountSprinting = false;

	// --- Tick Sub-Routines ---
	void TickFollowing(float DeltaTime);
	void TickGuarding(float DeltaTime);
	void TickAttacking(float DeltaTime);
	void TickMounted(float DeltaTime);
	void TickResting(float DeltaTime);
	void TickHunger(float DeltaTime);
	void UpdateMood();

	/** Simple movement: move owner actor toward a target point at the companion's move speed */
	void MoveToward(const FVector& TargetLocation, float DeltaTime, float AcceptanceRadius);
};
