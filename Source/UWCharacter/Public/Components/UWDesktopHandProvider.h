// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Interfaces/UWHandProvider.h"
#include "UWDesktopHandProvider.generated.h"

/**
 * Desktop (mouse + keyboard) hand provider.
 *
 * Simulates a single right hand by raycasting from the camera through the mouse cursor.
 * Left-click = trigger, Right-click = grip.
 * Attach to a Pawn/Character to enable flat-screen interaction with LGUI and VR-style objects.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent, DisplayName = "UW Desktop Hand Provider"))
class UWCHARACTER_API UUWDesktopHandProvider : public UActorComponent, public IUWHandProvider
{
	GENERATED_BODY()

public:
	UUWDesktopHandProvider();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// ========== IUWHandProvider ==========
	virtual EUWHandMode GetHandMode() const override { return EUWHandMode::Desktop; }
	virtual FUWHandState GetHandState(EUWHand Hand) const override;
	virtual FVector GetPointerOrigin(EUWHand Hand) const override;
	virtual FVector GetPointerDirection(EUWHand Hand) const override;
	virtual bool IsGripPressed(EUWHand Hand) const override;
	virtual bool IsTriggerPressed(EUWHand Hand) const override;
	virtual bool IsHandTracking(EUWHand Hand) const override;

protected:
	/** How far in front of the camera the virtual hand hovers (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Desktop Hand", meta = (ClampMin = "10.0"))
	float VirtualHandDistance = 150.0f;

private:
	/** Cached hand state, updated each tick */
	FUWHandState CachedState;

	/** Deproject mouse to world ray and update CachedState */
	void UpdateFromMouse();
};
