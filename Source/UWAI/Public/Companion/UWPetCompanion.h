// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWPetCompanion.generated.h"

class USkeletalMeshComponent;
class UCapsuleComponent;
class UCharacterMovementComponent;
class UAIPerceptionComponent;
class UBehaviorTree;
class UBlackboardData;

UENUM(BlueprintType)
enum class EUWPetType : uint8
{
	Dog,
	Cat,
	Bird,
	Custom
};

UENUM(BlueprintType)
enum class EUWPetBehavior : uint8
{
	/** Following the owner */
	Following,
	/** Idle (sitting, resting) */
	Idle,
	/** Attacking a hostile target */
	Attacking,
	/** Fetching an item */
	Fetching,
	/** Returning to owner after fetch */
	Returning
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWPetActionDelegate, AUWPetCompanion*, Pet, EUWPetBehavior, Behavior, AActor*, Target);

/**
 * AUWPetCompanion - A companion pet actor that follows the owner, attacks hostiles,
 * and fetches items. Uses AI perception and pathfinding for navigation.
 * Extends AUWPrimitive for signal system integration.
 */
UCLASS(Blueprintable)
class UWAI_API AUWPetCompanion : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWPetCompanion();

	// ========== Components ==========

	/** Collision capsule */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UCapsuleComponent> CapsuleComp;

	/** Visual mesh */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USkeletalMeshComponent> PetMesh;

	/** AI perception for detecting enemies and items */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UAIPerceptionComponent> PerceptionComp;

	// ========== Identity ==========

	/** Display name of the pet */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Pet|Identity", Replicated)
	FText PetName;

	/** Type of pet (affects default behavior) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Pet|Identity")
	EUWPetType PetType = EUWPetType::Dog;

	// ========== Following ==========

	/** Distance to maintain from the owner */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Pet|Following", meta = (ClampMin = "50.0"))
	float FollowDistance = 200.0f;

	/** Maximum distance before the pet teleports to the owner */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Pet|Following", meta = (ClampMin = "500.0"))
	float MaxLeashDistance = 1500.0f;

	/** Movement speed while following */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Pet|Following", meta = (ClampMin = "100.0"))
	float FollowSpeed = 400.0f;

	/** Sprint speed (when owner is far away) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Pet|Following", meta = (ClampMin = "100.0"))
	float SprintSpeed = 700.0f;

	// ========== Combat ==========

	/** Whether the pet can attack enemies */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Pet|Combat")
	bool bCanAttack = true;

	/** Damage dealt per attack */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Pet|Combat", meta = (ClampMin = "0.0", EditCondition = "bCanAttack"))
	float AttackDamage = 10.0f;

	/** Attack range */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Pet|Combat", meta = (ClampMin = "50.0", EditCondition = "bCanAttack"))
	float AttackRange = 150.0f;

	/** Attacks per second */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Pet|Combat", meta = (ClampMin = "0.1", EditCondition = "bCanAttack"))
	float AttackRate = 1.0f;

	// ========== Abilities ==========

	/** Whether the pet can fetch items */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Pet|Abilities")
	bool bCanFetch = true;

	/** Whether the pet can revive the owner */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Pet|Abilities")
	bool bCanRevive = false;

	/** Revive time in seconds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Pet|Abilities", meta = (ClampMin = "1.0", EditCondition = "bCanRevive"))
	float ReviveTime = 5.0f;

	// ========== State ==========

	/** The actor this pet follows */
	UPROPERTY(ReplicatedUsing = OnRep_OwnerActor, BlueprintReadOnly, Category = "UW Pet|State")
	TObjectPtr<AActor> OwnerActor;

	/** Current behavior state */
	UPROPERTY(ReplicatedUsing = OnRep_CurrentBehavior, BlueprintReadOnly, Category = "UW Pet|State")
	EUWPetBehavior CurrentBehavior = EUWPetBehavior::Idle;

	/** Happiness level (0-100, affects behavior responsiveness) */
	UPROPERTY(ReplicatedUsing = OnRep_Happiness, BlueprintReadOnly, Category = "UW Pet|State")
	float Happiness = 75.0f;

	/** Current attack target */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW Pet|State")
	TObjectPtr<AActor> AttackTarget;

	/** Current fetch target */
	UPROPERTY(BlueprintReadOnly, Category = "UW Pet|State")
	TObjectPtr<AActor> FetchTarget;

	// ========== Functions ==========

	/** Set the pet's owner actor */
	UFUNCTION(BlueprintCallable, Category = "UW Pet")
	void SetPetOwner(AActor* NewOwner);

	/** Command the pet to follow the owner */
	UFUNCTION(BlueprintCallable, Category = "UW Pet")
	void CommandFollow();

	/** Command the pet to stay (idle) */
	UFUNCTION(BlueprintCallable, Category = "UW Pet")
	void CommandStay();

	/** Command the pet to attack a target */
	UFUNCTION(BlueprintCallable, Category = "UW Pet")
	void CommandAttack(AActor* Target);

	/** Command the pet to fetch an item */
	UFUNCTION(BlueprintCallable, Category = "UW Pet")
	void CommandFetch(AActor* Item);

	/** Pet the companion (increases happiness) */
	UFUNCTION(BlueprintCallable, Category = "UW Pet")
	void Pet();

	/** Get happiness as a percent (0-1) */
	UFUNCTION(BlueprintPure, Category = "UW Pet")
	float GetHappinessPercent() const { return Happiness / 100.0f; }

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW Pet|Events")
	FUWPetActionDelegate OnPetAction;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Pet|Events", meta = (DisplayName = "On Behavior Changed"))
	void K2_OnBehaviorChanged(EUWPetBehavior NewBehavior);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Pet|Events", meta = (DisplayName = "On Pet Action"))
	void K2_OnPetAction(EUWPetBehavior Behavior, AActor* Target);

	UFUNCTION()
	void OnRep_OwnerActor();

	UFUNCTION()
	void OnRep_CurrentBehavior();

	UFUNCTION()
	void OnRep_Happiness();

private:
	/** Time since last attack */
	float TimeSinceLastAttack = 0.0f;

	/** Set the behavior state and broadcast */
	void SetBehavior(EUWPetBehavior NewBehavior, AActor* Target = nullptr);

	/** Following behavior logic */
	void UpdateFollowing(float DeltaTime);

	/** Attack behavior logic */
	void UpdateAttacking(float DeltaTime);

	/** Fetch behavior logic */
	void UpdateFetching(float DeltaTime);

	/** Return to owner after fetch */
	void UpdateReturning(float DeltaTime);

	/** Move toward a world location using simple pathfinding */
	void MoveToward(const FVector& TargetLocation, float Speed, float DeltaTime);

	/** Check if close enough to a location */
	bool IsNearLocation(const FVector& Location, float Threshold) const;

	/** Perform a melee attack on the current target */
	void PerformAttack();

	/** Send a pet action signal */
	void SendPetActionSignal(EUWPetBehavior Behavior, AActor* Target);

	/** Drain happiness over time */
	void UpdateHappiness(float DeltaTime);

	/** Teleport to owner if too far */
	void CheckLeashDistance();
};
