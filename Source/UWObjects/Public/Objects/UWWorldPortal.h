// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Interfaces/UWInteractable.h"
#include "Types/UWPortalTypes.h"
#include "UWWorldPortal.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UNiagaraComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWPortalStateChangedDelegate, AUWWorldPortal*, Portal, EUWPortalState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWPortalPlayerTravelDelegate, AUWWorldPortal*, Portal, APlayerController*, Player);

/**
 * UWWorldPortal - Cross-world travel primitive.
 *
 * Enables players to travel between different worlds/maps, supporting both
 * same-server seamless level travel and cross-server transfers. Player data
 * (inventory, currency, quests, avatar) can be serialized and carried through
 * the transition according to the configured transfer policy.
 *
 * Signal integration:
 *   Receive: "Activate", "Deactivate", "SetDestination" (CustomStrings["WorldID"])
 *   Send:    "OnPortalActivated", "OnPlayerEntering", "OnPlayerDeparted", "OnPortalError"
 *
 * Implements IUWInteractable for player interaction when bRequireInteraction is true.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWWorldPortal : public AUWPrimitive, public IUWInteractable
{
	GENERATED_BODY()

public:
	AUWWorldPortal();

	// ========== Components ==========

	/** Visual portal frame mesh */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> PortalMesh;

	/** Overlap trigger volume for auto-travel or proximity detection */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> PortalTrigger;

	// ========== Configuration ==========

	/** Full portal configuration (destination, transfer policy, limits) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Portal|Config")
	FUWPortalConfig PortalConfig;

	/** Visual style of the portal effect */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Portal|Visuals")
	EUWPortalVisual VisualStyle = EUWPortalVisual::Swirl;

	/** Portal effect color */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Portal|Visuals")
	FLinearColor PortalColor = FLinearColor(0.2f, 0.5f, 1.0f, 1.0f);

	/** Label shown to players approaching the portal */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Portal|Visuals")
	FText DestinationLabel;

	/** Duration of the camera fade effect during travel (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Portal|Visuals", meta = (ClampMin = "0.0", ClampMax = "5.0"))
	float FadeDuration = 0.8f;

	/** Fade color during travel transition */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Portal|Visuals")
	FLinearColor FadeColor = FLinearColor::Black;

	// ========== State ==========

	/** Current portal operational state */
	UPROPERTY(ReplicatedUsing = OnRep_PortalState, BlueprintReadOnly, Category = "UW Portal|State")
	EUWPortalState CurrentPortalState = EUWPortalState::Inactive;

	/** Whether the portal is currently accepting travelers */
	UPROPERTY(ReplicatedUsing = OnRep_IsPortalActive, BlueprintReadOnly, Category = "UW Portal|State")
	bool bIsPortalActive = false;

	/** Number of players currently in transit through this portal */
	UPROPERTY(BlueprintReadOnly, Category = "UW Portal|State")
	int32 TravelersInTransit = 0;

	/** Is the portal active and ready for travel? */
	UFUNCTION(BlueprintPure, Category = "UW Portal|State")
	bool IsPortalActive() const { return bIsPortalActive && CurrentPortalState == EUWPortalState::Active; }

	/** Get the current portal state */
	UFUNCTION(BlueprintPure, Category = "UW Portal|State")
	EUWPortalState GetPortalState() const { return CurrentPortalState; }

	// ========== Events ==========

	/** Fired when the portal state changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Portal|Events")
	FUWPortalStateChangedDelegate OnPortalStateChanged;

	/** Fired when a player begins traveling through the portal */
	UPROPERTY(BlueprintAssignable, Category = "UW Portal|Events")
	FUWPortalPlayerTravelDelegate OnPlayerTravelStarted;

	/** Fired when a player has departed through the portal */
	UPROPERTY(BlueprintAssignable, Category = "UW Portal|Events")
	FUWPortalPlayerTravelDelegate OnPlayerDeparted;

	// ========== Control ==========

	/** Activate the portal (make it usable) */
	UFUNCTION(BlueprintCallable, Category = "UW Portal|Control")
	void ActivatePortal();

	/** Deactivate the portal (close it) */
	UFUNCTION(BlueprintCallable, Category = "UW Portal|Control")
	void DeactivatePortal();

	/** Initiate travel for a player through this portal */
	UFUNCTION(BlueprintCallable, Category = "UW Portal|Control")
	bool TravelToDestination(APlayerController* Player);

	/** Check if a specific player can currently travel through this portal */
	UFUNCTION(BlueprintPure, Category = "UW Portal|Control")
	bool CanPlayerTravel(APlayerController* Player) const;

	/** Build a transfer payload from the current player state */
	UFUNCTION(BlueprintCallable, Category = "UW Portal|Control")
	FUWWorldTransferPayload GetTransferPayload(APlayerController* Player) const;

	/** Change the portal's destination at runtime */
	UFUNCTION(BlueprintCallable, Category = "UW Portal|Control")
	void SetDestination(const FUWWorldReference& NewDestination);

	// ========== IUWInteractable ==========
	virtual bool CanInteract_Implementation(AActor* InInstigator) const override;
	virtual bool Interact_Implementation(AActor* InInstigator) override;
	virtual FText GetInteractionText_Implementation() const override;
	virtual int32 GetInteractionPriority_Implementation() const override { return 20; }

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Activate() override;
	virtual void Deactivate() override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Called on clients when portal state replicates */
	UFUNCTION()
	void OnRep_PortalState();

	/** Called on clients when active flag replicates */
	UFUNCTION()
	void OnRep_IsPortalActive();

	// ========== Blueprint Events ==========

	/** Blueprint event when portal state changes */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Portal|Events", meta = (DisplayName = "On Portal State Changed"))
	void K2_OnPortalStateChanged(EUWPortalState NewState);

	/** Blueprint event when a player starts traveling */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Portal|Events", meta = (DisplayName = "On Player Travel Started"))
	void K2_OnPlayerTravelStarted(APlayerController* Player);

	/** Blueprint event when a player departs */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Portal|Events", meta = (DisplayName = "On Player Departed"))
	void K2_OnPlayerDeparted(APlayerController* Player);

	/** Blueprint event for custom travel effect (use with EUWPortalVisual::Custom) */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Portal|Events", meta = (DisplayName = "Custom Portal Effect"))
	void K2_CustomPortalEffect(APlayerController* Player);

private:
	/** Timestamp of the last successful travel (for cooldown) */
	float LastUseTime = -100.0f;

	/** Players currently on cooldown (player → cooldown expiry world time) */
	TMap<TWeakObjectPtr<APlayerController>, float> PlayerCooldowns;

	/** Set the portal state and broadcast events */
	void SetPortalState(EUWPortalState NewState);

	/** Execute local map travel (seamless level travel) */
	void ExecuteLocalTravel(APlayerController* Player, const FUWWorldTransferPayload& Payload);

	/** Execute remote server travel */
	void ExecuteRemoteTravel(APlayerController* Player, const FUWWorldTransferPayload& Payload);

	/** Execute the camera fade transition before travel */
	void ExecuteFadeTransition(APlayerController* Player, const FUWWorldTransferPayload& Payload);

	/** Actually perform the travel after any transition effects */
	void PerformTravel(APlayerController* Player, const FUWWorldTransferPayload& Payload);

	/** Complete the travel sequence: update state, send signals, broadcast delegates */
	void CompleteTravelSequence(APlayerController* Player);

	/** Check if the portal is on global cooldown */
	bool IsOnCooldown() const;

	/** Check if a specific player is on per-player cooldown */
	bool IsPlayerOnCooldown(APlayerController* Player) const;

	/** Handle overlap begin for auto-travel mode */
	UFUNCTION()
	void OnPortalOverlapBegin(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);
};
