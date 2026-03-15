// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "Navigation/PathFollowingComponent.h"
#include "UWRemoteControlComponent.generated.h"

UENUM(BlueprintType)
enum class EUWRemoteControlMode : uint8
{
	Player,
	Spectator
};

UENUM(BlueprintType)
enum class EUWMoveRequestStatus : uint8
{
	Idle,
	InProgress,
	Completed,
	Failed,
	NoPath
};

/**
 * Component for remote-controlling a player pawn.
 * Provides MoveTo (NavMesh), LookAt, Interact, Attack, UseAbility, UseItem.
 */
UCLASS(ClassGroup = (UEWorlds), meta = (BlueprintSpawnableComponent))
class GFREMOTECONTROL_API UUWRemoteControlComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWRemoteControlComponent();

	// ========== Mode ==========

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW RemoteControl")
	EUWRemoteControlMode Mode = EUWRemoteControlMode::Player;

	// ========== Movement ==========

	/** Move to a location using NavMesh. Returns a request ID for tracking. */
	FString MoveTo(const FVector& Location);

	/** Look at a target location. */
	void LookAt(const FVector& Target);

	/** Get current location of the owner. */
	FVector GetCurrentLocation() const;

	/** Get current rotation of the owner. */
	FRotator GetCurrentRotation() const;

	/** Get current move status. */
	EUWMoveRequestStatus GetMoveStatus() const { return MoveStatus; }

	/** Get the request ID of the current/last move. */
	FString GetCurrentRequestId() const { return CurrentRequestId; }

	// ========== Player Actions (require Mode == Player) ==========

	/** Interact with nearest or specified actor. */
	void Interact(const FString& ActorId = TEXT(""));

	/** Activate an ability by gameplay tag. */
	void UseAbility(FGameplayTag AbilityTag);

	/** Use an item by ID. */
	void UseItem(const FString& ItemId);

	/** Attack nearest or specified target. */
	void Attack(const FString& TargetId = TEXT(""));

private:
	UPROPERTY()
	FString CurrentRequestId;

	UPROPERTY()
	EUWMoveRequestStatus MoveStatus = EUWMoveRequestStatus::Idle;

	/** Callback when path following request completes. */
	void OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result);

	/** Cached AI request ID for the current move. */
	FAIRequestID CurrentAIRequestID;

	/** Check if Mode is Player and log error if not. */
	bool RequirePlayerMode(const TCHAR* ActionName) const;
};
