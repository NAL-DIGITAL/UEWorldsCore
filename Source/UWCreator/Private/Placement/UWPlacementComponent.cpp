// Copyright NALWorlds Team. All Rights Reserved.

#include "Placement/UWPlacementComponent.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagAssetInterface.h"
#include "Placement/UWPlacementRules.h"
#include "UWInteractionInstigatorComponent.h"
#include "UWInteractionTargetComponent.h"

UUWPlacementComponent::UUWPlacementComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UUWPlacementComponent::BeginPlay()
{
	Super::BeginPlay();

	CachedRules = UUWPlacementRules::Get();

	if (AActor* Owner = GetOwner())
	{
		BoundInstigator = Owner->FindComponentByClass<UUWInteractionInstigatorComponent>();
		if (BoundInstigator)
		{
			BoundInstigator->OnStartInteractionDelegate.AddDynamic(this, &UUWPlacementComponent::HandleInteractionStart);
			BoundInstigator->OnFinishInteractionDelegate.AddDynamic(this, &UUWPlacementComponent::HandleInteractionFinish);
		}
	}
}

void UUWPlacementComponent::HandleInteractionStart(UUWInteractionTargetComponent* InTarget)
{
	if (InTarget && InTarget->GetOwner())
	{
		BeginPlacement(InTarget->GetOwner());
	}
}

void UUWPlacementComponent::HandleInteractionFinish(UUWInteractionTargetComponent* /*InTarget*/)
{
	CommitPlacement();
}

bool UUWPlacementComponent::BeginPlacement(AActor* InTargetActor)
{
	if (IsPlacing() || !IsValid(InTargetActor))
	{
		return false;
	}

	TargetActor = InTargetActor;
	DesiredLocation = TargetActor->GetActorLocation();
	DesiredRotation = TargetActor->GetActorQuat();
	AccumulatedYaw = 0.f;
	bRotationDirty = false;

	SpawnGhost();
	if (!GhostActor)
	{
		TargetActor = nullptr;
		return false;
	}

	if (USceneComponent* Root = TargetActor->GetRootComponent())
	{
		Root->SetMobility(EComponentMobility::Movable);
	}
	SetComponentTickEnabled(true);
	return true;
}

void UUWPlacementComponent::CancelPlacement()
{
	if (TargetActor && GhostActor)
	{
		// Snap target back to its position before move started — ghost has source transform stored
		TargetActor->SetActorLocationAndRotation(GhostActor->GetActorLocation(), GhostActor->GetActorQuat());
	}
	DestroyGhost();
	TargetActor = nullptr;
	SetComponentTickEnabled(false);
}

bool UUWPlacementComponent::CommitPlacement()
{
	if (!TargetActor)
	{
		return false;
	}

	TargetActor->SetActorLocationAndRotation(DesiredLocation, DesiredRotation);
	if (USceneComponent* Root = TargetActor->GetRootComponent())
	{
		Root->SetMobility(EComponentMobility::Stationary);
	}

	DestroyGhost();
	TargetActor = nullptr;
	SetComponentTickEnabled(false);
	return true;
}

void UUWPlacementComponent::AddYawRotation(float InDeltaYawDegrees)
{
	AccumulatedYaw = FMath::Fmod(AccumulatedYaw + InDeltaYawDegrees, 360.f);
	bRotationDirty = true;
}

void UUWPlacementComponent::SpawnGhost()
{
	if (!TargetActor || !GetWorld())
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.Template = TargetActor;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	GhostActor = GetWorld()->SpawnActor<AActor>(TargetActor->GetClass(), Params);
	if (!GhostActor)
	{
		return;
	}

	GhostActor->SetActorTransform(TargetActor->GetActorTransform());

	if (USceneComponent* Root = GhostActor->GetRootComponent())
	{
		Root->SetMobility(EComponentMobility::Movable);
	}

	UMaterialInterface* GhostMat = GhostMaterial.LoadSynchronous();

	TArray<UStaticMeshComponent*> GhostMeshes;
	GhostActor->GetComponents<UStaticMeshComponent>(GhostMeshes);
	for (UStaticMeshComponent* Mesh : GhostMeshes)
	{
		if (!Mesh) continue;
		Mesh->SetCollisionObjectType(ECC_WorldStatic);
		Mesh->SetCollisionResponseToAllChannels(ECollisionResponse::ECR_Overlap);
		Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Mesh->bRenderCustomDepth = true;
		Mesh->CustomDepthStencilValue = GhostStencilValue;
		if (GhostMat)
		{
			const int32 NumMats = Mesh->GetNumMaterials();
			for (int32 i = 0; i < NumMats; ++i)
			{
				Mesh->SetMaterial(i, GhostMat);
			}
		}
	}
}

void UUWPlacementComponent::DestroyGhost()
{
	if (IsValid(GhostActor))
	{
		GhostActor->Destroy();
	}
	GhostActor = nullptr;
}

bool UUWPlacementComponent::IsGhostBlocked() const
{
	if (!GhostActor)
	{
		return false;
	}

	TArray<AActor*> Overlapping;
	GhostActor->GetOverlappingActors(Overlapping);
	for (AActor* Other : Overlapping)
	{
		if (Other != TargetActor && Other != GhostActor && Other != GetOwner())
		{
			return true;
		}
	}
	return false;
}

bool UUWPlacementComponent::TraceCursor(FHitResult& OutHit) const
{
	APawn* Pawn = Cast<APawn>(GetOwner());
	APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!PC || !GetWorld())
	{
		return false;
	}

	FVector MouseWorldPos, MouseWorldDir;
	if (!PC->DeprojectMousePositionToWorld(MouseWorldPos, MouseWorldDir))
	{
		return false;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(UWPlacementCursor), true);
	Params.AddIgnoredActor(GetOwner());
	if (TargetActor) Params.AddIgnoredActor(TargetActor);
	if (GhostActor)  Params.AddIgnoredActor(GhostActor);

	const FVector End = MouseWorldPos + MouseWorldDir * TraceDistance;
	return GetWorld()->LineTraceSingleByChannel(OutHit, MouseWorldPos, End, SurfaceTraceChannel, Params);
}

bool UUWPlacementComponent::ResolvePlacement(const FHitResult& Hit, FVector& OutLocation, FQuat& OutRotation) const
{
	OutLocation = Hit.Location;
	OutRotation = TargetActor ? TargetActor->GetActorQuat() : FQuat::Identity;

	if (!CachedRules || !ObjectTag.IsValid())
	{
		return true;
	}

	// Surface tag derivation: hit actor's gameplay tags via IGameplayTagAssetInterface.
	FGameplayTag SurfaceTag;
	if (AActor* HitActor = Hit.GetActor())
	{
		if (const IGameplayTagAssetInterface* TagAsset = Cast<IGameplayTagAssetInterface>(HitActor))
		{
			FGameplayTagContainer TagContainer;
			TagAsset->GetOwnedGameplayTags(TagContainer);
			if (!TagContainer.IsEmpty())
			{
				SurfaceTag = TagContainer.First();
			}
		}
	}

	if (!SurfaceTag.IsValid())
	{
		return true;
	}

	FUWPlacementBehavior Behavior;
	if (!CachedRules->GetBehavior(ObjectTag, SurfaceTag, Behavior))
	{
		return true;
	}

	if (Behavior.bSnapToSurface)
	{
		const FQuat SurfaceAlign = FRotationMatrix::MakeFromZ(Hit.ImpactNormal).ToQuat();
		const FQuat YawOnly = FQuat(FRotator(0.f, AccumulatedYaw, 0.f));
		OutRotation = SurfaceAlign * YawOnly;
		if (Behavior.bInvertRotation)
		{
			OutRotation = OutRotation * FQuat(FRotator(180.f, 0.f, 0.f));
		}
	}
	else if (Behavior.bCanRotate && bRotationDirty)
	{
		OutRotation = FQuat(FRotator(0.f, AccumulatedYaw, 0.f));
	}

	if (Behavior.bKeepZ && TargetActor)
	{
		OutLocation.Z = TargetActor->GetActorLocation().Z;
	}

	return true;
}

void UUWPlacementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!TargetActor || !GhostActor)
	{
		return;
	}

	FHitResult Hit;
	if (TraceCursor(Hit))
	{
		FVector NewLocation;
		FQuat NewRotation;
		ResolvePlacement(Hit, NewLocation, NewRotation);

		GhostActor->SetActorLocationAndRotation(NewLocation, NewRotation);

		if (!IsGhostBlocked())
		{
			DesiredLocation = NewLocation;
			DesiredRotation = NewRotation;
		}
	}

	// Interp target actor toward desired transform
	const FVector InterpLoc = FMath::VInterpTo(TargetActor->GetActorLocation(), DesiredLocation, DeltaTime, MovementInterpSpeed);
	const FQuat InterpRot = FQuat::Slerp(TargetActor->GetActorQuat(), DesiredRotation, FMath::Clamp(DeltaTime * MovementInterpSpeed, 0.f, 1.f));
	TargetActor->SetActorLocationAndRotation(InterpLoc, InterpRot);

	bRotationDirty = false;
}
