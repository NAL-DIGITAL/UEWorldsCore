// Copyright NALWorlds Team. All Rights Reserved.

#include "Stealth/UWSecurityCamera.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "UWGameplay.h"

AUWSecurityCamera::AUWSecurityCamera()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	CameraMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CameraMesh"));
	CameraMesh->SetupAttachment(Root);
	CameraMesh->SetCollisionProfileName(TEXT("BlockAll"));

	DetectionConeLight = CreateDefaultSubobject<USpotLightComponent>(TEXT("DetectionConeLight"));
	DetectionConeLight->SetupAttachment(CameraMesh);
	DetectionConeLight->SetRelativeLocation(FVector(20.0f, 0.0f, 0.0f));
	DetectionConeLight->Intensity = 500.0f;
	DetectionConeLight->AttenuationRadius = 2000.0f;
	DetectionConeLight->OuterConeAngle = 45.0f;
	DetectionConeLight->InnerConeAngle = 30.0f;
	DetectionConeLight->SetLightColor(FLinearColor::Green);

	DetectionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("DetectionSphere"));
	DetectionSphere->SetupAttachment(Root);
	DetectionSphere->SetSphereRadius(DetectionRange);
	DetectionSphere->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	DetectionSphere->SetGenerateOverlapEvents(true);
	DetectionSphere->SetHiddenInGame(true);
}

void AUWSecurityCamera::BeginPlay()
{
	Super::BeginPlay();

	BaseRotation = GetActorRotation();
	UpdateSpotlightCone();
}

void AUWSecurityCamera::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bIsDisabledCamera)
	{
		return;
	}

	// Update sweep rotation
	if (SweepAngle > 0.0f)
	{
		UpdateSweep(DeltaTime);
	}

	// Detection check on authority only
	if (HasAuthority())
	{
		DetectionTimer += DeltaTime;
		if (DetectionTimer >= DetectionInterval)
		{
			DetectionTimer = 0.0f;
			PerformDetection();
		}
	}
}

void AUWSecurityCamera::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWSecurityCamera, bIsDisabledCamera);
	DOREPLIFETIME(AUWSecurityCamera, DetectedActor);
}

void AUWSecurityCamera::DisableCamera()
{
	if (!bCanBeDisabled)
	{
		return;
	}

	bIsDisabledCamera = true;

	// Lose current detection
	if (IsValid(DetectedActor))
	{
		AActor* Lost = DetectedActor;
		DetectedActor = nullptr;
		SendLostSignal(Lost);
		OnPlayerLost.Broadcast(this, Lost);
		K2_OnPlayerLost(Lost);
	}

	// Turn off the spotlight
	if (DetectionConeLight)
	{
		DetectionConeLight->SetVisibility(false);
	}

	UE_LOG(LogUWGameplay, Verbose, TEXT("SecurityCamera %s: Disabled"), *GetName());
}

void AUWSecurityCamera::EnableCamera()
{
	bIsDisabledCamera = false;

	if (DetectionConeLight)
	{
		DetectionConeLight->SetVisibility(true);
		DetectionConeLight->SetLightColor(FLinearColor::Green);
	}

	UE_LOG(LogUWGameplay, Verbose, TEXT("SecurityCamera %s: Enabled"), *GetName());
}

void AUWSecurityCamera::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Disable")))
	{
		DisableCamera();
	}
	else if (SignalName == FName(TEXT("Enable")))
	{
		EnableCamera();
	}
}

void AUWSecurityCamera::Reset()
{
	Super::Reset();

	bIsDisabledCamera = false;
	DetectedActor = nullptr;
	CurrentSweepAngle = 0.0f;
	SweepDirection = 1.0f;
	DetectionTimer = 0.0f;

	if (DetectionConeLight)
	{
		DetectionConeLight->SetVisibility(true);
		DetectionConeLight->SetLightColor(FLinearColor::Green);
	}
}

void AUWSecurityCamera::OnRep_bIsDisabledCamera()
{
	if (DetectionConeLight)
	{
		DetectionConeLight->SetVisibility(!bIsDisabledCamera);
	}
}

void AUWSecurityCamera::UpdateSweep(float DeltaTime)
{
	CurrentSweepAngle += SweepSpeed * SweepDirection * DeltaTime;

	const float HalfSweep = SweepAngle * 0.5f;

	if (CurrentSweepAngle >= HalfSweep)
	{
		CurrentSweepAngle = HalfSweep;
		SweepDirection = -1.0f;
	}
	else if (CurrentSweepAngle <= -HalfSweep)
	{
		CurrentSweepAngle = -HalfSweep;
		SweepDirection = 1.0f;
	}

	FRotator NewRotation = BaseRotation;
	NewRotation.Yaw += CurrentSweepAngle;
	SetActorRotation(NewRotation);
}

void AUWSecurityCamera::PerformDetection()
{
	// Check all player characters in the detection sphere
	TArray<AActor*> OverlappingActors;
	DetectionSphere->GetOverlappingActors(OverlappingActors, ACharacter::StaticClass());

	AActor* NewDetectedActor = nullptr;
	float ClosestDistSq = MAX_FLT;

	for (AActor* Actor : OverlappingActors)
	{
		if (!IsValid(Actor))
		{
			continue;
		}

		// Only detect player-controlled characters
		ACharacter* Character = Cast<ACharacter>(Actor);
		if (!Character || !Character->IsPlayerControlled())
		{
			continue;
		}

		// Check if actor has the Hidden tag (skip hidden actors)
		if (const IGameplayTagAssetInterface* TagInterface = Cast<IGameplayTagAssetInterface>(Actor))
		{
			FGameplayTagContainer ActorTags;
			TagInterface->GetOwnedGameplayTags(ActorTags);
			const FGameplayTag HiddenTag = FGameplayTag::RequestGameplayTag(FName(TEXT("UW.State.Hidden")), false);
			if (HiddenTag.IsValid() && ActorTags.HasTag(HiddenTag))
			{
				continue;
			}
		}

		if (!IsActorInCone(Actor))
		{
			continue;
		}

		if (!HasLineOfSight(Actor))
		{
			continue;
		}

		const float DistSq = FVector::DistSquared(GetActorLocation(), Actor->GetActorLocation());
		if (DistSq < ClosestDistSq)
		{
			ClosestDistSq = DistSq;
			NewDetectedActor = Actor;
		}
	}

	// Handle detection state changes
	if (NewDetectedActor && NewDetectedActor != DetectedActor)
	{
		// Lost previous target
		if (IsValid(DetectedActor))
		{
			AActor* Lost = DetectedActor;
			SendLostSignal(Lost);
			OnPlayerLost.Broadcast(this, Lost);
			K2_OnPlayerLost(Lost);
		}

		// New detection
		DetectedActor = NewDetectedActor;
		SendDetectionAlert(NewDetectedActor);
		OnPlayerDetected.Broadcast(this, NewDetectedActor);
		K2_OnPlayerDetected(NewDetectedActor);

		// Change spotlight to red when detecting
		if (DetectionConeLight)
		{
			DetectionConeLight->SetLightColor(FLinearColor::Red);
		}

		UE_LOG(LogUWGameplay, Verbose, TEXT("SecurityCamera %s: Detected %s"),
			*GetName(), *NewDetectedActor->GetName());
	}
	else if (!NewDetectedActor && IsValid(DetectedActor))
	{
		// Lost detection
		AActor* Lost = DetectedActor;
		DetectedActor = nullptr;
		SendLostSignal(Lost);
		OnPlayerLost.Broadcast(this, Lost);
		K2_OnPlayerLost(Lost);

		if (DetectionConeLight)
		{
			DetectionConeLight->SetLightColor(FLinearColor::Green);
		}

		UE_LOG(LogUWGameplay, Verbose, TEXT("SecurityCamera %s: Lost detection of %s"),
			*GetName(), *Lost->GetName());
	}
}

bool AUWSecurityCamera::IsActorInCone(AActor* Actor) const
{
	if (!Actor)
	{
		return false;
	}

	const FVector CamLoc = GetActorLocation();
	const FVector CamForward = GetActorForwardVector();
	const FVector ToActor = (Actor->GetActorLocation() - CamLoc);
	const float Distance = ToActor.Size();

	if (Distance > DetectionRange)
	{
		return false;
	}

	if (Distance < KINDA_SMALL_NUMBER)
	{
		return true;
	}

	const FVector ToActorNormalized = ToActor / Distance;
	const float DotProduct = FVector::DotProduct(CamForward, ToActorNormalized);
	const float AngleCos = FMath::Cos(FMath::DegreesToRadians(DetectionAngle));

	return DotProduct >= AngleCos;
}

bool AUWSecurityCamera::HasLineOfSight(AActor* Actor) const
{
	if (!Actor || !GetWorld())
	{
		return false;
	}

	const FVector Start = GetActorLocation();
	const FVector End = Actor->GetActorLocation();

	FHitResult Hit;
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);
	QueryParams.AddIgnoredActor(Actor);

	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, QueryParams))
	{
		// Something is blocking line of sight
		return false;
	}

	return true;
}

void AUWSecurityCamera::SendDetectionAlert(AActor* Actor)
{
	if (!bAlertOnDetect)
	{
		return;
	}

	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("PlayerDetected"));
	Payload.bBoolValue = true;
	Payload.RelatedActor = Actor;
	Payload.Location = Actor->GetActorLocation();
	if (AlertTag.IsValid())
	{
		Payload.Tags.AddTag(AlertTag);
	}
	SendSignal(FName(TEXT("PlayerDetected")), Payload);
}

void AUWSecurityCamera::SendLostSignal(AActor* Actor)
{
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("PlayerLost"));
	Payload.bBoolValue = false;
	Payload.RelatedActor = Actor;
	SendSignal(FName(TEXT("PlayerLost")), Payload);
}

void AUWSecurityCamera::UpdateSpotlightCone()
{
	if (DetectionConeLight)
	{
		DetectionConeLight->OuterConeAngle = DetectionAngle;
		DetectionConeLight->InnerConeAngle = DetectionAngle * 0.7f;
		DetectionConeLight->AttenuationRadius = DetectionRange;
	}

	if (DetectionSphere)
	{
		DetectionSphere->SetSphereRadius(DetectionRange);
	}
}
