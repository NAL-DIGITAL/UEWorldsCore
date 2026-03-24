// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWGrapplePoint.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "UWObjects.h"

AUWGrapplePoint::AUWGrapplePoint()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	PointMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PointMesh"));
	PointMesh->SetupAttachment(Root);
	PointMesh->SetCollisionProfileName(TEXT("BlockAll"));

	DetectionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("DetectionSphere"));
	DetectionSphere->SetupAttachment(Root);
	DetectionSphere->SetSphereRadius(DetectionRadius);
	DetectionSphere->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	DetectionSphere->SetGenerateOverlapEvents(false); // Used for visual indication only
	DetectionSphere->SetHiddenInGame(true);
	DetectionSphere->ShapeColor = FColor::Cyan;

	// Add the grapple point tag
	PrimitiveTags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Traversal.GrapplePoint")), false));
}

void AUWGrapplePoint::BeginPlay()
{
	Super::BeginPlay();

	// Ensure detection sphere matches the detection radius
	if (DetectionSphere)
	{
		DetectionSphere->SetSphereRadius(DetectionRadius);
	}
}

void AUWGrapplePoint::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWGrapplePoint, bIsAvailable);
	DOREPLIFETIME(AUWGrapplePoint, bInUse);
	DOREPLIFETIME(AUWGrapplePoint, CurrentUser);
}

bool AUWGrapplePoint::CanBeGrappled() const
{
	if (!bIsAvailable)
	{
		return false;
	}

	if (IsDisabled() || !IsActive())
	{
		return false;
	}

	if (bInUse)
	{
		return false;
	}

	if (IsOnCooldown())
	{
		return false;
	}

	return true;
}

void AUWGrapplePoint::OnGrappleAttach(AActor* User)
{
	if (!User || !HasAuthority())
	{
		return;
	}

	if (!CanBeGrappled())
	{
		return;
	}

	bInUse = true;
	CurrentUser = User;

	OnGrappleAttached.Broadcast(this, User);
	K2_OnGrappleAttached(User);

	// Send signal to connected primitives
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("GrappleAttached"));
	Payload.bBoolValue = true;
	Payload.RelatedActor = User;
	SendSignal(FName(TEXT("GrappleAttached")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("GrapplePoint %s: %s attached"),
		*GetName(), *User->GetName());
}

void AUWGrapplePoint::OnGrappleDetach(AActor* User)
{
	if (!User)
	{
		return;
	}

	// Verify this is the current user
	if (CurrentUser != User)
	{
		return;
	}

	bInUse = false;
	CurrentUser = nullptr;

	if (bSingleUse)
	{
		bIsAvailable = false;
	}
	else if (Cooldown > 0.0f)
	{
		StartCooldown();
	}

	OnGrappleDetached.Broadcast(this, User);
	K2_OnGrappleDetached(User);

	// Send signal to connected primitives
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("GrappleDetached"));
	Payload.bBoolValue = false;
	Payload.RelatedActor = User;
	SendSignal(FName(TEXT("GrappleDetached")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("GrapplePoint %s: %s detached"),
		*GetName(), *User->GetName());
}

void AUWGrapplePoint::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Enable")))
	{
		bIsAvailable = true;
	}
	else if (SignalName == FName(TEXT("Disable")))
	{
		bIsAvailable = false;
		if (bInUse)
		{
			OnGrappleDetach(CurrentUser);
		}
	}
	else if (SignalName == FName(TEXT("GrappleAttached")) || SignalName == FName(TEXT("Grappled")))
	{
		OnGrappleAttach(Payload.RelatedActor);
	}
	else if (SignalName == FName(TEXT("GrappleDetached")) || SignalName == FName(TEXT("Detached")))
	{
		OnGrappleDetach(Payload.RelatedActor);
	}
}

void AUWGrapplePoint::Reset()
{
	Super::Reset();

	if (bInUse && CurrentUser)
	{
		OnGrappleDetach(CurrentUser);
	}

	bIsAvailable = true;
	bInUse = false;
	CurrentUser = nullptr;
	LastUseTime = -100.0f;

	GetWorldTimerManager().ClearTimer(CooldownTimerHandle);
}

void AUWGrapplePoint::OnRep_bIsAvailable()
{
	// Visual update on clients (e.g., change material color)
}

bool AUWGrapplePoint::IsOnCooldown() const
{
	if (Cooldown <= 0.0f)
	{
		return false;
	}

	if (!GetWorld())
	{
		return false;
	}

	return (GetWorld()->GetTimeSeconds() - LastUseTime) < Cooldown;
}

void AUWGrapplePoint::StartCooldown()
{
	LastUseTime = GetWorld()->GetTimeSeconds();
	bIsAvailable = false;

	GetWorldTimerManager().SetTimer(CooldownTimerHandle, this,
		&AUWGrapplePoint::OnCooldownExpired, Cooldown, false);
}

void AUWGrapplePoint::OnCooldownExpired()
{
	bIsAvailable = true;

	UE_LOG(LogUWObjects, Verbose, TEXT("GrapplePoint %s: Cooldown expired, available again"),
		*GetName());
}
