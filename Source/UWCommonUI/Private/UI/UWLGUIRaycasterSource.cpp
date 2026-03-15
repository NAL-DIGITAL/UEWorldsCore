// Copyright NALWorlds Team. All Rights Reserved.

#include "UI/UWLGUIRaycasterSource.h"
#include "Interfaces/UWHandProvider.h"
#include "Event/LGUIBaseRaycaster.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"

void UUWLGUIRaycasterSource::Init(ULGUIBaseRaycaster* InRaycaster)
{
	Super::Init(InRaycaster);

	// Try to find the provider immediately
	FindHandProvider();
}

bool UUWLGUIRaycasterSource::GenerateRay(ULGUIPointerEventData* InPointerEventData, FVector& OutRayOrigin, FVector& OutRayDirection)
{
	IUWHandProvider* Provider = FindHandProvider();
	if (!Provider || !Provider->IsHandTracking(Hand))
	{
		return false;
	}

	OutRayOrigin = Provider->GetPointerOrigin(Hand);
	OutRayDirection = Provider->GetPointerDirection(Hand);
	return true;
}

bool UUWLGUIRaycasterSource::ShouldStartDrag(ULGUIPointerEventData* InPointerEventData)
{
	if (auto Raycaster = GetRaycasterObject())
	{
		float Threshold = Raycaster->GetClickThresholdSquare();
		Threshold *= InPointerEventData->pressDistance * RayDistanceDragMultiplier;

		const float DragDistance = (InPointerEventData->GetWorldPointSpherical() - InPointerEventData->pressWorldPoint).Size();
		return DragDistance > Threshold;
	}
	return false;
}

IUWHandProvider* UUWLGUIRaycasterSource::FindHandProvider() const
{
	// Return cached if still valid
	if (CachedProviderObject.IsValid())
	{
		return Cast<IUWHandProvider>(CachedProviderObject.Get());
	}

	const UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	const APlayerController* PC = World->GetFirstPlayerController();
	if (!PC)
	{
		return nullptr;
	}

	const APawn* Pawn = PC->GetPawn();
	if (!Pawn)
	{
		return nullptr;
	}

	// Search for any component implementing IUWHandProvider on the pawn
	TArray<UActorComponent*> Components = Pawn->GetComponentsByInterface(UUWHandProvider::StaticClass());
	if (Components.Num() > 0)
	{
		UObject* ProviderObj = Components[0];
		const_cast<UUWLGUIRaycasterSource*>(this)->CachedProviderObject = ProviderObj;
		return Cast<IUWHandProvider>(ProviderObj);
	}

	return nullptr;
}
