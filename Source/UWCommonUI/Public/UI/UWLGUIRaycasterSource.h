// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Event/LGUIWorldSpaceRaycaster.h"
#include "Core/UWHandTypes.h"
#include "UWLGUIRaycasterSource.generated.h"

class IUWHandProvider;

/**
 * LGUI raycaster source driven by IUWHandProvider.
 *
 * Bridges the UW hand abstraction into LGUI's WorldSpace raycaster system.
 * Works identically for Desktop (mouse ray) and VR (controller ray) — the
 * IUWHandProvider resolves the actual pointer origin/direction.
 *
 * Usage: On an actor with a ULGUIWorldSpaceRaycaster, set the RaycasterSource
 * to an instance of this class. It will find the IUWHandProvider on the local
 * player's pawn at runtime.
 */
UCLASS(ClassGroup = LGUI, Blueprintable, meta = (DisplayName = "UW Hand"))
class UWCOMMONUI_API UUWLGUIRaycasterSource : public ULGUIWorldSpaceRaycasterSource
{
	GENERATED_BODY()

public:
	virtual void Init(ULGUIBaseRaycaster* InRaycaster) override;
	virtual bool GenerateRay(ULGUIPointerEventData* InPointerEventData, FVector& OutRayOrigin, FVector& OutRayDirection) override;
	virtual bool ShouldStartDrag(ULGUIPointerEventData* InPointerEventData) override;

protected:
	/** Which hand to read from the provider */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|LGUI")
	EUWHand Hand = EUWHand::Right;

	/** Drag threshold multiplied by ray hit distance (same convention as LGUI's World source) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|LGUI")
	float RayDistanceDragMultiplier = 0.003f;

private:
	/** Cached provider found on the local player's pawn */
	TWeakObjectPtr<UObject> CachedProviderObject;

	IUWHandProvider* FindHandProvider() const;
};
