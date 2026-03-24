// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Tutorial/UWTutorialTypes.h"
#include "UWHintVolume.generated.h"

class UBoxComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWHintVolumeDelegate, AUWHintVolume*, HintVolume, APlayerController*, Player);

/**
 * UWHintVolume — Zone-based contextual hint primitive.
 *
 * When a player enters the trigger volume the hint is shown;
 * when they leave it is dismissed. Supports per-player show count
 * limits and can be wired into the signal system like any other primitive.
 *
 * Signals emitted: OnHintShown, OnHintDismissed
 * Signals received: ShowHint, HideHint, ResetHintCount
 */
UCLASS(Blueprintable)
class UWGAMEPLAY_API AUWHintVolume : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWHintVolume();

	// ========== Components ==========

	/** Trigger volume for detecting player overlap */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> TriggerBox;

	// ========== Hint Configuration ==========

	/** The hint data to display */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tutorial|Hint")
	FUWHintData HintData;

	/** Automatically show the hint when a player enters the volume */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tutorial|Hint")
	bool bShowOnEntry = true;

	/** Automatically dismiss the hint when a player exits the volume */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tutorial|Hint")
	bool bDismissOnExit = true;

	/** Maximum number of times the hint will be shown per player. 0 = unlimited. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tutorial|Hint", meta = (ClampMin = "0"))
	int32 MaxShowCount = 0;

	// ========== State Queries ==========

	/** Get how many times this hint has been shown to a specific player */
	UFUNCTION(BlueprintPure, Category = "UW Tutorial|Hint")
	int32 GetShowCount(APlayerController* Player) const;

	/** Check whether the hint is currently visible to a specific player */
	UFUNCTION(BlueprintPure, Category = "UW Tutorial|Hint")
	bool IsHintVisibleTo(APlayerController* Player) const;

	// ========== Manual Control ==========

	/** Force-show the hint to a specific player, bypassing overlap */
	UFUNCTION(BlueprintCallable, Category = "UW Tutorial|Hint")
	void ShowHint(APlayerController* Player);

	/** Force-hide the hint for a specific player */
	UFUNCTION(BlueprintCallable, Category = "UW Tutorial|Hint")
	void HideHint(APlayerController* Player);

	/** Reset the per-player show count so the hint can be triggered again */
	UFUNCTION(BlueprintCallable, Category = "UW Tutorial|Hint")
	void ResetShowCounts();

	// ========== Events ==========

	/** Fired when the hint becomes visible to a player */
	UPROPERTY(BlueprintAssignable, Category = "UW Tutorial|Events")
	FUWHintVolumeDelegate OnHintShown;

	/** Fired when the hint is dismissed for a player */
	UPROPERTY(BlueprintAssignable, Category = "UW Tutorial|Events")
	FUWHintVolumeDelegate OnHintDismissed;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Blueprint event when hint is shown */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Tutorial|Events", meta = (DisplayName = "On Hint Shown"))
	void K2_OnHintShown(APlayerController* Player);

	/** Blueprint event when hint is dismissed */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Tutorial|Events", meta = (DisplayName = "On Hint Dismissed"))
	void K2_OnHintDismissed(APlayerController* Player);

private:
	/** Per-player show count, keyed by PlayerController UniqueId string */
	TMap<FString, int32> PlayerShowCounts;

	/** Players currently seeing the hint */
	TSet<TWeakObjectPtr<APlayerController>> ActivePlayers;

	/** Timer handles for duration-based auto-dismiss, keyed by player ID */
	TMap<FString, FTimerHandle> DurationTimers;

	/** Get a stable string key for a player controller */
	static FString GetPlayerKey(APlayerController* PC);

	/** Internal show logic (shared by overlap and manual paths) */
	void ShowHintInternal(APlayerController* Player);

	/** Internal hide logic (shared by overlap and manual paths) */
	void HideHintInternal(APlayerController* Player);

	/** Resolve APlayerController from an overlap actor */
	APlayerController* GetPlayerControllerFromActor(AActor* Actor) const;

	// ========== Overlap Callbacks ==========

	UFUNCTION()
	void OnTriggerBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnTriggerEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);
};
