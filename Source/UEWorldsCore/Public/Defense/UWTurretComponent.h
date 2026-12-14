// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWTurretComponent.generated.h"

/**
 * Target selection policy for the turret.
 * NOTE: named EUWTurretTargetPriority to avoid colliding with the unrelated
 * tower-defense EUWTargetPriority (UWGameplay/TowerDefense) — that enum is NOT
 * team-aware; this turret is.
 */
UENUM(BlueprintType)
enum class EUWTurretTargetPriority : uint8
{
	/** Pick the closest valid enemy. */
	Nearest UMETA(DisplayName = "Nearest"),
	/** Pick the furthest valid enemy (e.g. snipe the back of the lane). */
	Furthest UMETA(DisplayName = "Furthest")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWTurretTargetAcquired, AActor*, Target);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWTurretFired, AActor*, Target, float, Damage);

/**
 * UUWTurretComponent - reusable, team-aware lane-defender logic.
 *
 * WHY a component: any actor (a tower, a vehicle, a character, a static prop)
 * can host this to gain "acquire nearest enemy and shoot it" behavior with ZERO
 * coupling to any specific project. It builds purely on the two core interfaces:
 *   - IUWTeamMember  -> who is an enemy (different, non-neutral team)
 *   - IUWDamageable  -> what we can shoot (and how damage is delivered)
 *
 * Server-authoritative: all mutation/firing only runs where GetOwner()->HasAuthority().
 * Deterministically testable: TickTurret(DeltaTime) is a public entry point so headless
 * tests can drive the logic without a ticking world (mirrors the JankYard brain pattern).
 */
UCLASS(ClassGroup = "UW Defense", meta = (BlueprintSpawnableComponent))
class UEWORLDSCORE_API UUWTurretComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWTurretComponent();

	// ========== Config ==========

	/** Detect enemies within this radius (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Defense|Turret", meta = (ClampMin = "0.0"))
	float AcquireRadius = 1200.f;

	/** Only fire when the target is within this range (cm). Should be <= AcquireRadius. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Defense|Turret", meta = (ClampMin = "0.0"))
	float AttackRange = 1000.f;

	/** Seconds between shots. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Defense|Turret", meta = (ClampMin = "0.0"))
	float AttackInterval = 1.0f;

	/** Damage dealt per shot (passed as FUWDamageContext::BaseDamage). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Defense|Turret", meta = (ClampMin = "0.0"))
	float Damage = 25.f;

	/** Damage type tag stamped onto every shot's FUWDamageContext. Empty is a valid default. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Defense|Turret")
	FGameplayTag DamageType;

	/** How to choose among valid enemies in range. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Defense|Turret")
	EUWTurretTargetPriority Priority = EUWTurretTargetPriority::Nearest;

	/**
	 * KEY lane-defender behavior: keep firing the current target until it dies or leaves
	 * AttackRange before re-acquiring, so the turret does not flicker between targets when
	 * several enemies are clustered in a lane.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Defense|Turret")
	bool bStickyTarget = true;

	// ========== Events ==========

	/** Fired when a new target is locked (sticky or fresh acquisition). */
	UPROPERTY(BlueprintAssignable, Category = "UW Defense|Turret")
	FUWTurretTargetAcquired OnTargetAcquired;

	/** Fired each time the turret shoots a target. */
	UPROPERTY(BlueprintAssignable, Category = "UW Defense|Turret")
	FUWTurretFired OnFired;

	// ========== Team ==========

	/**
	 * Resolve the effective team. Prefers the OWNER's IUWTeamMember::GetTeamId; falls back to
	 * OverrideTeamId for owners that are not team-aware. Returns -1 (neutral) when neither
	 * source provides a real team.
	 */
	UFUNCTION(BlueprintPure, Category = "UW Defense|Turret")
	int32 GetTurretTeamId() const;

	/** Explicit team override, used when the owner does not implement IUWTeamMember. */
	UFUNCTION(BlueprintCallable, Category = "UW Defense|Turret")
	void SetTeamId(int32 NewTeamId) { OverrideTeamId = NewTeamId; }

	// ========== Core logic ==========

	/**
	 * Deterministic per-step turret update. PUBLIC + server-only so headless tests can drive
	 * it directly. In a normally-ticking game this is called from TickComponent.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Defense|Turret")
	void TickTurret(float DeltaTime);

	/**
	 * Scan the world for the best valid enemy within AcquireRadius and return it (or nullptr).
	 * A valid candidate: not self/owner, implements BOTH IUWTeamMember AND IUWDamageable,
	 * on a real different team (both teams != -1), and within AcquireRadius. Among valid
	 * candidates, picks by Priority. (TActorIterator per call is fine for a handful of turrets;
	 * a many-turret project can swap in an overlap-sphere variant later.)
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Defense|Turret")
	AActor* AcquireTarget() const;

	/** The locked target, if any. Exposed for tests/UI. */
	UFUNCTION(BlueprintPure, Category = "UW Defense|Turret")
	AActor* GetCurrentTarget() const { return CurrentTarget.Get(); }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Build the damage context and deliver it via IUWDamageable. Server-only path. */
	void FireAt(AActor* Target);

	/** True if Target is a live, in-range, currently-enemy IUWDamageable we may keep/shoot. */
	bool IsValidEnemyInRange(AActor* Target) const;

private:
	/** Currently locked target (weak so a destroyed target naturally clears). */
	TWeakObjectPtr<AActor> CurrentTarget;

	/** Accumulates toward AttackInterval. */
	float AttackTimer = 0.f;

	/** Team fallback when the owner is not team-aware. -1 = neutral/unset. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Defense|Turret", meta = (AllowPrivateAccess = "true"))
	int32 OverrideTeamId = -1;
};
