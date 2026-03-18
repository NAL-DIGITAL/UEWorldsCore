// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWPhotoSpot.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/Pawn.h"
#include "UWObjects.h"

AUWPhotoSpot::AUWPhotoSpot()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	SpotMarker = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SpotMarker"));
	SpotMarker->SetupAttachment(SceneRoot);
	SpotMarker->SetCollisionProfileName(TEXT("NoCollision"));
	SpotMarker->SetRelativeScale3D(FVector(1.0f, 1.0f, 0.1f));

	SuggestedCamera = CreateDefaultSubobject<USceneComponent>(TEXT("SuggestedCamera"));
	SuggestedCamera->SetupAttachment(SceneRoot);
	// Default position: 300 units back and 150 up, looking toward origin
	SuggestedCamera->SetRelativeLocation(FVector(-300.0f, 0.0f, 150.0f));
	SuggestedCamera->SetRelativeRotation(FRotator(-15.0f, 0.0f, 0.0f));

	DetectionVolume = CreateDefaultSubobject<USphereComponent>(TEXT("DetectionVolume"));
	DetectionVolume->SetupAttachment(SceneRoot);
	DetectionVolume->SetSphereRadius(300.0f);
	DetectionVolume->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	DetectionVolume->SetGenerateOverlapEvents(true);
}

void AUWPhotoSpot::BeginPlay()
{
	Super::BeginPlay();

	DetectionVolume->OnComponentBeginOverlap.AddDynamic(this, &AUWPhotoSpot::OnDetectionVolumeBeginOverlap);
	DetectionVolume->OnComponentEndOverlap.AddDynamic(this, &AUWPhotoSpot::OnDetectionVolumeEndOverlap);
}

bool AUWPhotoSpot::TakePhoto(APawn* Photographer)
{
	if (!Photographer)
	{
		return false;
	}

	// Check once-only restriction
	if (bCanOnlyPhotoOnce && HasPhotographed(Photographer))
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("PhotoSpot %s: Pawn %s already photographed (once-only)."),
			*GetName(), *Photographer->GetName());
		return false;
	}

	// Record this photographer
	Photographers.Add(TWeakObjectPtr<APawn>(Photographer));

	// Fire events
	OnPhotoTaken.Broadcast(Photographer, LocationName);
	K2_OnPhotoTaken(Photographer, LocationName);

	UE_LOG(LogUWObjects, Log, TEXT("PhotoSpot %s: Photo taken by %s at '%s' (reward: %d)."),
		*GetName(), *Photographer->GetName(), *LocationName.ToString(), ScoreReward);

	return true;
}

bool AUWPhotoSpot::HasPhotographed(APawn* Pawn) const
{
	if (!Pawn)
	{
		return false;
	}

	return Photographers.Contains(TWeakObjectPtr<APawn>(Pawn));
}

FTransform AUWPhotoSpot::GetSuggestedCameraTransform() const
{
	if (SuggestedCamera)
	{
		return SuggestedCamera->GetComponentTransform();
	}

	return GetActorTransform();
}

void AUWPhotoSpot::OnDetectionVolumeBeginOverlap(
	UPrimitiveComponent* OverlappedComp,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	APawn* Pawn = Cast<APawn>(OtherActor);
	if (!Pawn)
	{
		return;
	}

	K2_OnPlayerEnteredPhotoZone(Pawn);

	UE_LOG(LogUWObjects, Verbose, TEXT("PhotoSpot %s: Pawn %s entered detection zone."),
		*GetName(), *Pawn->GetName());
}

void AUWPhotoSpot::OnDetectionVolumeEndOverlap(
	UPrimitiveComponent* OverlappedComp,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex)
{
	APawn* Pawn = Cast<APawn>(OtherActor);
	if (!Pawn)
	{
		return;
	}

	K2_OnPlayerLeftPhotoZone(Pawn);

	UE_LOG(LogUWObjects, Verbose, TEXT("PhotoSpot %s: Pawn %s left detection zone."),
		*GetName(), *Pawn->GetName());
}
