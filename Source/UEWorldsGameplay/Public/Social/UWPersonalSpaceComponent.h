// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWPersonalSpaceComponent.generated.h"

/** Response when personal space is violated */
UENUM(BlueprintType)
enum class EUWPersonalSpaceResponse : uint8
{
	None       UMETA(DisplayName = "None"),
	FadeOut    UMETA(DisplayName = "Fade Out Violator"),
	Push       UMETA(DisplayName = "Push Away"),
	Ghost      UMETA(DisplayName = "Ghost Mode"),
	Notify     UMETA(DisplayName = "Notify Only")
};

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnPersonalSpaceViolated, AActor*, Violator);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnPersonalSpaceRestored, AActor*, PreviousViolator);

/**
 * UWPersonalSpaceComponent - Enforces a personal space bubble around the actor.
 * When another actor enters the space, a configurable response is triggered
 * (fade-out, push, ghost mode, or notification). Used for player safety
 * to prevent harassment through close proximity.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UEWORLDSGAMEPLAY_API UUWPersonalSpaceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWPersonalSpaceComponent();

	// ========== Configuration ==========

	/** Radius of the personal space bubble (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Safety|PersonalSpace", meta = (ClampMin = "0.0"))
	float PersonalSpaceRadius = 100.0f;

	/** How to respond when space is violated */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Safety|PersonalSpace")
	EUWPersonalSpaceResponse Response = EUWPersonalSpaceResponse::FadeOut;

	/** Whether personal space enforcement is enabled */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Safety|PersonalSpace")
	bool bEnabled = true;

	/** Whether to only react to player-controlled actors */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Safety|PersonalSpace")
	bool bPlayersOnly = true;

	/** Whether friends are exempt from personal space enforcement */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Safety|PersonalSpace")
	bool bExemptFriends = true;

	/** Whether group members are exempt */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Safety|PersonalSpace")
	bool bExemptGroupMembers = true;

	/** Time in seconds a violator must stay in the bubble before triggering */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Safety|PersonalSpace", meta = (ClampMin = "0.0"))
	float GracePeriod = 0.5f;

	/** Fade duration for FadeOut response (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Safety|PersonalSpace", meta = (ClampMin = "0.0", EditCondition = "Response == EUWPersonalSpaceResponse::FadeOut"))
	float FadeDuration = 0.3f;

	/** Push force for Push response */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Safety|PersonalSpace", meta = (ClampMin = "0.0", EditCondition = "Response == EUWPersonalSpaceResponse::Push"))
	float PushForce = 500.0f;

	/** Tags used for filtering and logic */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Safety|PersonalSpace")
	FGameplayTagContainer SafetyTags;

	// ========== Public API ==========

	/** Enable or disable personal space enforcement */
	UFUNCTION(BlueprintCallable, Category = "UW Safety|PersonalSpace")
	void SetEnabled(bool bNewEnabled);

	/** Set the personal space radius */
	UFUNCTION(BlueprintCallable, Category = "UW Safety|PersonalSpace")
	void SetRadius(float NewRadius);

	/** Set the response type */
	UFUNCTION(BlueprintCallable, Category = "UW Safety|PersonalSpace")
	void SetResponse(EUWPersonalSpaceResponse NewResponse);

	/** Get all actors currently violating personal space */
	UFUNCTION(BlueprintPure, Category = "UW Safety|PersonalSpace")
	TArray<AActor*> GetViolators() const;

	/** Check if any actor is currently violating personal space */
	UFUNCTION(BlueprintPure, Category = "UW Safety|PersonalSpace")
	bool IsPersonalSpaceViolated() const;

	/** Add an actor to the exempt list */
	UFUNCTION(BlueprintCallable, Category = "UW Safety|PersonalSpace")
	void AddExemptActor(AActor* Actor);

	/** Remove an actor from the exempt list */
	UFUNCTION(BlueprintCallable, Category = "UW Safety|PersonalSpace")
	void RemoveExemptActor(AActor* Actor);

	// ========== Events ==========

	/** Fired when an actor enters personal space (after grace period) */
	UPROPERTY(BlueprintAssignable, Category = "UW Safety|PersonalSpace|Events")
	FUWOnPersonalSpaceViolated OnPersonalSpaceViolated;

	/** Fired when a violating actor leaves personal space */
	UPROPERTY(BlueprintAssignable, Category = "UW Safety|PersonalSpace|Events")
	FUWOnPersonalSpaceRestored OnPersonalSpaceRestored;

	/** Called when personal space is violated (Blueprint override) */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Safety|PersonalSpace|Events", meta = (DisplayName = "On Space Violated"))
	void K2_OnSpaceViolated(AActor* Violator);

	/** Called when personal space is restored (Blueprint override) */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Safety|PersonalSpace|Events", meta = (DisplayName = "On Space Restored"))
	void K2_OnSpaceRestored(AActor* PreviousViolator);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Actors currently inside the personal space bubble, with entry time */
	TMap<TWeakObjectPtr<AActor>, float> NearbyActors;

	/** Actors that have triggered the violation response */
	TSet<TWeakObjectPtr<AActor>> ActiveViolators;

	/** Actors manually exempted from enforcement */
	UPROPERTY()
	TArray<TObjectPtr<AActor>> ExemptActors;

	/** Check if an actor is exempt from personal space enforcement */
	bool IsActorExempt(AActor* Actor) const;

	/** Apply the configured response to a violator */
	void ApplyResponse(AActor* Violator);

	/** Remove the response from a previous violator */
	void RemoveResponse(AActor* PreviousViolator);

	/** Scan for nearby actors within the personal space radius */
	void ScanForNearbyActors();
};
