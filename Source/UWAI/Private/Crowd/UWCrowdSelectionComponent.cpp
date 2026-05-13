// Copyright NALWorlds Team. All Rights Reserved.

#include "Crowd/UWCrowdSelectionComponent.h"

#include "Crowd/UWCrowdComponent.h"
#include "Crowd/UWCrowdSubsystem.h"

#include "GameFramework/PlayerController.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "CanvasItem.h"
#include "CollisionQueryParams.h"

UUWCrowdSelectionComponent::UUWCrowdSelectionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UUWCrowdSelectionComponent::BeginPlay()
{
	Super::BeginPlay();
}

void UUWCrowdSelectionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Drop selection state so we don't leave dangling bSelected=true on units.
	if (CurrentSelection.Num() > 0)
	{
		ClearSelectionInternal();
	}
	Super::EndPlay(EndPlayReason);
}

// ===== Lifecycle =====

void UUWCrowdSelectionComponent::StartSelection(FVector2D ScreenPos)
{
	DragStart = ScreenPos;
	DragCurrent = ScreenPos;
	bDragging = true;
}

void UUWCrowdSelectionComponent::UpdateSelection(FVector2D ScreenPos)
{
	if (!bDragging)
	{
		return;
	}
	DragCurrent = ScreenPos;
}

void UUWCrowdSelectionComponent::EndSelection()
{
	if (!bDragging)
	{
		return;
	}
	bDragging = false;

	const FVector2D Delta = DragCurrent - DragStart;
	if (Delta.Size() < ClickPickThreshold)
	{
		// Single-click pick path.
		if (AActor* Picked = PickActorUnderScreenPoint(DragCurrent))
		{
			ApplySelection({ Picked });
		}
		else if (SelectionMode == EUWSelectionMode::Replace)
		{
			ClearSelectionInternal();
			OnSelectionChanged.Broadcast(CurrentSelection);
		}
		return;
	}

	const FBox WorldBox = ProjectScreenRectToWorld();
	if (!WorldBox.IsValid)
	{
		return;
	}

	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	UUWCrowdSubsystem* Sys = World->GetSubsystem<UUWCrowdSubsystem>();
	if (!Sys)
	{
		return;
	}

	const TArray<AActor*> Candidates = Sys->GetCrowdActorsInBox(WorldBox);
	ApplySelection(Candidates);
}

void UUWCrowdSelectionComponent::CancelSelection()
{
	bDragging = false;
}

// ===== HUD =====

void UUWCrowdSelectionComponent::DrawSelectionBox(UCanvas* Canvas) const
{
	if (!bDragging || !Canvas)
	{
		return;
	}

	const float X0 = FMath::Min(DragStart.X, DragCurrent.X);
	const float Y0 = FMath::Min(DragStart.Y, DragCurrent.Y);
	const float X1 = FMath::Max(DragStart.X, DragCurrent.X);
	const float Y1 = FMath::Max(DragStart.Y, DragCurrent.Y);

	const float W = X1 - X0;
	const float H = Y1 - Y0;

	// Fill — translucent quad.
	FCanvasTileItem Tile(FVector2D(X0, Y0), FVector2D(W, H), BoxFillColor);
	Tile.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Tile);

	// Border — four line items.
	const float T = BorderThickness;
	const FLinearColor& BC = BoxBorderColor;
	FCanvasTileItem Top   (FVector2D(X0, Y0    ), FVector2D(W, T), BC);
	FCanvasTileItem Bot   (FVector2D(X0, Y1 - T), FVector2D(W, T), BC);
	FCanvasTileItem Left  (FVector2D(X0,     Y0), FVector2D(T, H), BC);
	FCanvasTileItem Right (FVector2D(X1 - T, Y0), FVector2D(T, H), BC);
	Top.BlendMode = Bot.BlendMode = Left.BlendMode = Right.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Top);
	Canvas->DrawItem(Bot);
	Canvas->DrawItem(Left);
	Canvas->DrawItem(Right);
}

// ===== Internals =====

APlayerController* UUWCrowdSelectionComponent::GetOwningPC() const
{
	return Cast<APlayerController>(GetOwner());
}

FBox UUWCrowdSelectionComponent::ProjectScreenRectToWorld() const
{
	APlayerController* PC = GetOwningPC();
	if (!PC)
	{
		return FBox(EForceInit::ForceInitToZero);
	}

	const float X0 = FMath::Min(DragStart.X, DragCurrent.X);
	const float Y0 = FMath::Min(DragStart.Y, DragCurrent.Y);
	const float X1 = FMath::Max(DragStart.X, DragCurrent.X);
	const float Y1 = FMath::Max(DragStart.Y, DragCurrent.Y);

	// Deproject the four corners — get a world origin + direction for each.
	// We then intersect each ray against a horizontal slab of height
	// ProjectionWorldHeight centered on the camera target's Z to form an AABB.
	const FVector2D Corners[4] = {
		{X0, Y0}, {X1, Y0}, {X1, Y1}, {X0, Y1}
	};

	FBox Box(EForceInit::ForceInit);

	for (const FVector2D& Corner : Corners)
	{
		FVector WorldOrigin = FVector::ZeroVector;
		FVector WorldDir    = FVector::ForwardVector;
		if (!PC->DeprojectScreenPositionToWorld(Corner.X, Corner.Y, WorldOrigin, WorldDir))
		{
			continue;
		}

		// Intersect with horizontal plane at Z = WorldOrigin.Z - 1000 (rough ground).
		// Fallback: just take a point far along the ray.
		const FVector Near = WorldOrigin;
		const FVector Far  = WorldOrigin + WorldDir * ProjectionWorldHeight;
		Box += Near;
		Box += Far;
	}

	return Box;
}

AActor* UUWCrowdSelectionComponent::PickActorUnderScreenPoint(FVector2D ScreenPos) const
{
	APlayerController* PC = GetOwningPC();
	if (!PC)
	{
		return nullptr;
	}
	const UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	FVector WorldOrigin, WorldDir;
	if (!PC->DeprojectScreenPositionToWorld(ScreenPos.X, ScreenPos.Y, WorldOrigin, WorldDir))
	{
		return nullptr;
	}

	const FVector End = WorldOrigin + WorldDir * ProjectionWorldHeight;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(UWCrowdSelectionPick), false);
	FHitResult Hit;
	if (World->LineTraceSingleByChannel(Hit, WorldOrigin, End, ECC_Pawn, Params))
	{
		AActor* Actor = Hit.GetActor();
		if (Actor && Actor->FindComponentByClass<UUWCrowdComponent>())
		{
			return Actor;
		}
	}
	return nullptr;
}

void UUWCrowdSelectionComponent::ApplySelection(const TArray<AActor*>& Candidates)
{
	auto Mark = [](AActor* Actor, bool bNewSelected)
	{
		if (!Actor)
		{
			return;
		}
		if (UUWCrowdComponent* Crowd = Actor->FindComponentByClass<UUWCrowdComponent>())
		{
			Crowd->SetSelected(bNewSelected);
		}
	};

	switch (SelectionMode)
	{
	case EUWSelectionMode::Replace:
	{
		// Deselect previous, select new.
		for (AActor* Old : CurrentSelection)
		{
			if (!Candidates.Contains(Old))
			{
				Mark(Old, false);
			}
		}
		for (AActor* New : Candidates)
		{
			Mark(New, true);
		}
		CurrentSelection = Candidates;
		break;
	}
	case EUWSelectionMode::Add:
	{
		for (AActor* New : Candidates)
		{
			Mark(New, true);
			CurrentSelection.AddUnique(New);
		}
		break;
	}
	case EUWSelectionMode::Remove:
	{
		for (AActor* New : Candidates)
		{
			Mark(New, false);
			CurrentSelection.Remove(New);
		}
		break;
	}
	case EUWSelectionMode::Toggle:
	{
		for (AActor* New : Candidates)
		{
			if (CurrentSelection.Contains(New))
			{
				Mark(New, false);
				CurrentSelection.Remove(New);
			}
			else
			{
				Mark(New, true);
				CurrentSelection.AddUnique(New);
			}
		}
		break;
	}
	}

	OnSelectionChanged.Broadcast(CurrentSelection);
}

void UUWCrowdSelectionComponent::ClearSelectionInternal()
{
	for (AActor* Actor : CurrentSelection)
	{
		if (!Actor)
		{
			continue;
		}
		if (UUWCrowdComponent* Crowd = Actor->FindComponentByClass<UUWCrowdComponent>())
		{
			Crowd->SetSelected(false);
		}
	}
	CurrentSelection.Reset();
}
