// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWHoop.generated.h"

class UStaticMeshComponent;
class UBoxComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FUWHoopScoredDelegate, AUWHoop*, Hoop, AActor*, ScoringActor, int32, Points, bool, bSwish);

/**
 * UWHoop - Basketball-style vertical goal.
 * Detects when a ball passes through the hoop from top to bottom.
 * Awards bonus points for a "swish" (no rim contact).
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWHoop : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWHoop();

	// ========== Components ==========

	/** Backboard and rim mesh */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> HoopMesh;

	/** Score detection zone (positioned inside the hoop) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> ScoreZone;

	/** Rim contact detector (ring around the rim) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> RimDetector;

	// ========== Settings ==========

	/** Height of the hoop from ground */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Hoop|Settings", meta = (ClampMin = "100.0"))
	float Height = 305.0f;

	/** Diameter of the rim */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Hoop|Settings", meta = (ClampMin = "10.0"))
	float RimDiameter = 45.0f;

	/** Base score value */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Hoop|Settings", meta = (ClampMin = "1"))
	int32 ScoreValue = 2;

	/** Bonus points for a swish (no rim touch) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Hoop|Settings", meta = (ClampMin = "0"))
	int32 BonusForSwish = 1;

	/** Team ID that owns this hoop */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Hoop|Settings")
	int32 TeamID = 0;

	/** Cooldown between scores */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Hoop|Settings", meta = (ClampMin = "0.0"))
	float ScoreCooldown = 1.0f;

	// ========== State ==========

	/** Total points scored at this hoop */
	UPROPERTY(BlueprintReadOnly, Category = "UW Hoop|State", Replicated)
	int32 TotalPoints = 0;

	/** Total baskets made */
	UPROPERTY(BlueprintReadOnly, Category = "UW Hoop|State", Replicated)
	int32 TotalBaskets = 0;

	/** Get total points */
	UFUNCTION(BlueprintPure, Category = "UW Hoop|State")
	int32 GetTotalPoints() const { return TotalPoints; }

	// ========== Events ==========

	/** Called when a basket is scored */
	UPROPERTY(BlueprintAssignable, Category = "UW Hoop|Events")
	FUWHoopScoredDelegate OnBasketScored;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Hoop|Events", meta = (DisplayName = "On Basket Scored"))
	void K2_OnBasketScored(AActor* ScoringActor, int32 Points, bool bWasSwish);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Hoop|Events", meta = (DisplayName = "Play Score Effect"))
	void K2_PlayScoreEffect(bool bWasSwish);

	UFUNCTION()
	void OnScoreZoneOverlapBegin(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnRimOverlapBegin(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

private:
	/** Track actors that touched the rim (for swish detection) */
	TSet<TWeakObjectPtr<AActor>> RimTouchedActors;

	/** Timestamp of last score for cooldown */
	float LastScoreTime = -100.0f;

	/** Timer handle for clearing rim touch tracking */
	FTimerHandle RimClearTimerHandle;

	/** Check if actor is a ball */
	bool IsBallActor(AActor* Actor) const;

	/** Check if ball entered from above (velocity check) */
	bool IsEnteringFromAbove(AActor* Actor) const;

	/** Process a scored basket */
	void ProcessScore(AActor* ScoringActor);

	/** Clear stale rim touch entries */
	void ClearStaleRimTouches();
};
