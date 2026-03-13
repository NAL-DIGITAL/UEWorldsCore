// Copyright NALWorlds Team. All Rights Reserved.

#include "Primitives/UWZone.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Components/CapsuleComponent.h"
#include "UEWorldsCore.h"

AUWZone::AUWZone()
{
	ZoneShape = EUWZoneShape::Box;
	BoxExtent = FVector(100.0f, 100.0f, 100.0f);
	SphereRadius = 100.0f;
	CapsuleRadius = 50.0f;
	CapsuleHalfHeight = 100.0f;

	// Create default box component
	UBoxComponent* BoxComp = CreateDefaultSubobject<UBoxComponent>(TEXT("ShapeComponent"));
	BoxComp->SetBoxExtent(BoxExtent);
	BoxComp->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	BoxComp->SetGenerateOverlapEvents(true);
	RootComponent = BoxComp;
	ShapeComponent = BoxComp;
}

void AUWZone::BeginPlay()
{
	Super::BeginPlay();

	if (ShapeComponent)
	{
		ShapeComponent->OnComponentBeginOverlap.AddDynamic(this, &AUWZone::OnComponentBeginOverlap);
		ShapeComponent->OnComponentEndOverlap.AddDynamic(this, &AUWZone::OnComponentEndOverlap);
	}
}

void AUWZone::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	UpdateShapeComponent();
}

void AUWZone::UpdateShapeComponent()
{
	if (!ShapeComponent)
	{
		return;
	}

	// Update shape based on ZoneShape
	switch (ZoneShape)
	{
	case EUWZoneShape::Box:
		if (UBoxComponent* BoxComp = Cast<UBoxComponent>(ShapeComponent))
		{
			BoxComp->SetBoxExtent(BoxExtent);
		}
		break;

	case EUWZoneShape::Sphere:
		if (USphereComponent* SphereComp = Cast<USphereComponent>(ShapeComponent))
		{
			SphereComp->SetSphereRadius(SphereRadius);
		}
		break;

	case EUWZoneShape::Capsule:
		if (UCapsuleComponent* CapsuleComp = Cast<UCapsuleComponent>(ShapeComponent))
		{
			CapsuleComp->SetCapsuleSize(CapsuleRadius, CapsuleHalfHeight);
		}
		break;
	}
}

bool AUWZone::ShouldTrackActor_Implementation(AActor* Actor) const
{
	if (!Actor || Actor == this)
	{
		return false;
	}

	// Check class filter
	if (TrackedClasses.Num() > 0)
	{
		bool bMatchesClass = false;
		for (const TSubclassOf<AActor>& TrackedClass : TrackedClasses)
		{
			if (Actor->IsA(TrackedClass))
			{
				bMatchesClass = true;
				break;
			}
		}
		if (!bMatchesClass)
		{
			return false;
		}
	}

	// Check tag filter
	if (!RequiredTags.IsEmpty())
	{
		if (IGameplayTagAssetInterface* TagInterface = Cast<IGameplayTagAssetInterface>(Actor))
		{
			FGameplayTagContainer ActorTags;
			TagInterface->GetOwnedGameplayTags(ActorTags);
			if (!ActorTags.HasAll(RequiredTags))
			{
				return false;
			}
		}
		else
		{
			return false;
		}
	}

	return true;
}

TArray<AActor*> AUWZone::GetActorsInZone() const
{
	TArray<AActor*> Result;
	for (const TWeakObjectPtr<AActor>& WeakActor : OverlappingActors)
	{
		if (AActor* Actor = WeakActor.Get())
		{
			Result.Add(Actor);
		}
	}
	return Result;
}

int32 AUWZone::GetActorCount() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AActor>& WeakActor : OverlappingActors)
	{
		if (WeakActor.IsValid())
		{
			Count++;
		}
	}
	return Count;
}

bool AUWZone::ContainsActor(AActor* Actor) const
{
	return Actor && OverlappingActors.Contains(Actor);
}

void AUWZone::OnComponentBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!IsActive())
	{
		return;
	}

	if (!ShouldTrackActor(OtherActor))
	{
		return;
	}

	if (OverlappingActors.Contains(OtherActor))
	{
		return;
	}

	OverlappingActors.Add(OtherActor);
	OnActorEntered.Broadcast(this, OtherActor);
	K2_OnActorEntered(OtherActor);

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Zone %s: Actor entered: %s"), *PrimitiveID.ToString(), *OtherActor->GetName());
}

void AUWZone::OnComponentEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (OverlappingActors.Remove(OtherActor) > 0)
	{
		OnActorExited.Broadcast(this, OtherActor);
		K2_OnActorExited(OtherActor);

		UE_LOG(LogUEWorldsCore, Verbose, TEXT("Zone %s: Actor exited: %s"), *PrimitiveID.ToString(), *OtherActor->GetName());
	}
}
