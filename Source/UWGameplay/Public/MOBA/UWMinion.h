// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "UWMinion.generated.h"

class AUWLanePath;

/**
 * Targeting priority used by AUWMinion::SelectTarget — classic MOBA rules:
 *   1. Nearest enemy minion currently attacking us
 *   2. Nearest enemy tower in range
 *   3. Nearest enemy champion in range
 *   4. Nexus
 */
UENUM(BlueprintType)
enum class EUWMinionTargetingPriority : uint8
{
	NearestEnemyMinion,
	NearestEnemyTower,
	Champion,
	Nexus
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnMinionKilled, AUWMinion*, Victim, AActor*, Killer);

/**
 * AUWMinion — Lane-bound NPC unit that walks a spline lane attacking the
 * priority target in range.  Inherits ACharacter directly to keep UWGameplay
 * free of a public dependency on UWAI's AUWNPCCharacter; cognitive components
 * (personality, emotion) are not relevant for lane creeps.
 *
 * AI loop:  AI controller / behaviour tree calls SelectTarget() each tick;
 * if a target is in attack range it fires; otherwise it advances along the
 * lane spline by Speed * DT.
 */
UCLASS(Blueprintable)
class UWGAMEPLAY_API AUWMinion : public ACharacter
{
	GENERATED_BODY()

public:
	AUWMinion();

	// ========== Lane Binding ==========

	/** Lane this minion follows.  Set by AUWLanePath::SpawnWave at spawn time. */
	UPROPERTY(BlueprintReadWrite, Category = "UW MOBA|Minion")
	TWeakObjectPtr<AUWLanePath> LanePath;

	/** Cumulative distance along the lane spline (in cm). */
	UPROPERTY(BlueprintReadWrite, Category = "UW MOBA|Minion")
	float DistanceAlongLane = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MOBA|Minion")
	EUWMinionTargetingPriority TargetingPriority = EUWMinionTargetingPriority::NearestEnemyMinion;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "UW MOBA|Minion")
	int32 TeamID = 0;

	UPROPERTY(ReplicatedUsing = OnRep_IsAlive, BlueprintReadOnly, Category = "UW MOBA|Minion")
	bool bIsAlive = true;

	// ========== Combat Tuning ==========

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MOBA|Combat", meta = (ClampMin = "1.0"))
	float MoveSpeed = 350.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MOBA|Combat", meta = (ClampMin = "100.0"))
	float AttackRange = 250.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MOBA|Combat", meta = (ClampMin = "0.1"))
	float AttacksPerSecond = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MOBA|Combat", meta = (ClampMin = "0.0"))
	float AttackDamage = 15.f;

	/** Detection radius for SelectTarget queries. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MOBA|Combat", meta = (ClampMin = "100.0"))
	float DetectionRadius = 800.f;

	/** Hit points.  Server-authoritative; not GAS-driven for lane creeps. */
	UPROPERTY(BlueprintReadOnly, Category = "UW MOBA|Combat", Replicated)
	float CurrentHealth = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW MOBA|Combat", meta = (ClampMin = "1.0"))
	float MaxHealth = 100.f;

	// ========== Lifecycle ==========

	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Pick the best target according to TargetingPriority within DetectionRadius. */
	UFUNCTION(BlueprintCallable, Category = "UW MOBA|Minion")
	AActor* SelectTarget();

	/** Apply damage and possibly kill the minion. */
	UFUNCTION(BlueprintCallable, Category = "UW MOBA|Minion")
	void ApplyMinionDamage(float Damage, AActor* DamageInstigator);

	/** Server-only.  Mark minion as dead, broadcast kill event, schedule destroy. */
	UFUNCTION(BlueprintCallable, Category = "UW MOBA|Minion")
	virtual void Die(AActor* Killer);

	UPROPERTY(BlueprintAssignable, Category = "UW MOBA|Minion")
	FUWOnMinionKilled OnMinionKilled;

protected:
	virtual void BeginPlay() override;

	/** Drops this minion from the MOBA subsystem's live registry. */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION()
	void OnRep_IsAlive();

	/** Advance DistanceAlongLane and reposition the minion. */
	void AdvanceAlongLane(float DeltaTime);

	/** Perform an attack swing on CurrentTarget if cooldown allows. */
	void TryAttack();

	UPROPERTY(BlueprintReadOnly, Category = "UW MOBA|Minion")
	TObjectPtr<AActor> CurrentTarget;

private:
	float TimeSinceLastAttack = 0.f;
};
