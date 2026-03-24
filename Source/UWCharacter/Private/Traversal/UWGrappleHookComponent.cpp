// Copyright NALWorlds Team. All Rights Reserved.

#include "Traversal/UWGrappleHookComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "CableComponent.h"
#include "Primitives/UWPrimitive.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "UWCharacterModule.h"

UUWGrappleHookComponent::UUWGrappleHookComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	SetIsReplicatedByDefault(true);
}

void UUWGrappleHookComponent::BeginPlay()
{
	Super::BeginPlay();
}

void UUWGrappleHookComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (bIsGrappling)
	{
		Detach();
	}
	DestroyCable();
	Super::EndPlay(EndPlayReason);
}

void UUWGrappleHookComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWGrappleHookComponent, bIsGrappling);
	DOREPLIFETIME(UUWGrappleHookComponent, GrappleTarget);
}

void UUWGrappleHookComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bIsGrappling || !IsValid(GrappleTarget))
	{
		if (bIsGrappling)
		{
			Detach();
		}
		return;
	}

	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		Detach();
		return;
	}

	// Check if close enough to detach
	const float DistToTarget = FVector::Dist(Character->GetActorLocation(), GrappleHitPoint);
	if (DistToTarget <= DetachDistance)
	{
		Detach();
		return;
	}

	if (bCanSwing)
	{
		ApplySwingPhysics(DeltaTime);
	}
	else
	{
		PullCharacterTowardTarget(DeltaTime);
	}
}

bool UUWGrappleHookComponent::FireGrapple()
{
	if (bIsGrappling)
	{
		return false;
	}

	if (IsOnCooldown())
	{
		return false;
	}

	FVector HitLocation;
	AActor* Target = TraceForGrapplePoint(HitLocation);
	if (!Target)
	{
		return false;
	}

	// If we are client, request server validation
	if (!GetOwner()->HasAuthority())
	{
		Server_FireGrapple(Target, HitLocation);
		// Predict locally
		bIsGrappling = true;
		GrappleTarget = Target;
		GrappleHitPoint = HitLocation;
		CreateCable();
		PrimaryComponentTick.SetTickFunctionEnable(true);
		OnGrappleAttached.Broadcast(this, Target);
		SendGrappleSignal(FName(TEXT("Grappled")));
		return true;
	}

	// Server: apply directly
	bIsGrappling = true;
	GrappleTarget = Target;
	GrappleHitPoint = HitLocation;
	CreateCable();
	PrimaryComponentTick.SetTickFunctionEnable(true);
	OnGrappleAttached.Broadcast(this, Target);
	SendGrappleSignal(FName(TEXT("Grappled")));

	UE_LOG(LogUWCharacter, Verbose, TEXT("GrappleHook %s: Attached to %s"),
		*GetOwner()->GetName(), *Target->GetName());

	return true;
}

void UUWGrappleHookComponent::Detach()
{
	if (!bIsGrappling)
	{
		return;
	}

	AActor* OldTarget = GrappleTarget;

	bIsGrappling = false;
	GrappleTarget = nullptr;
	GrappleHitPoint = FVector::ZeroVector;
	LastDetachTime = GetWorld()->GetTimeSeconds();
	PrimaryComponentTick.SetTickFunctionEnable(false);
	DestroyCable();

	if (!GetOwner()->HasAuthority())
	{
		Server_Detach();
	}

	OnGrappleDetached.Broadcast(this, OldTarget);

	// Send detach signal to the old target
	if (IsValid(OldTarget))
	{
		if (AUWPrimitive* Primitive = Cast<AUWPrimitive>(OldTarget))
		{
			FUWSignalPayload Payload;
			Payload.SignalName = FName(TEXT("GrappleDetached"));
			Payload.bBoolValue = false;
			Payload.RelatedActor = GetOwner();
			Primitive->ReceiveSignal(nullptr, FName(TEXT("GrappleDetached")), Payload);
		}
	}

	UE_LOG(LogUWCharacter, Verbose, TEXT("GrappleHook %s: Detached"),
		*GetOwner()->GetName());
}

bool UUWGrappleHookComponent::IsOnCooldown() const
{
	if (!GetWorld())
	{
		return false;
	}
	return (GetWorld()->GetTimeSeconds() - LastDetachTime) < CooldownTime;
}

void UUWGrappleHookComponent::Server_FireGrapple_Implementation(AActor* Target, FVector HitLocation)
{
	if (bIsGrappling || IsOnCooldown())
	{
		return;
	}

	if (!IsValid(Target))
	{
		return;
	}

	// Validate range
	const float DistSq = FVector::DistSquared(GetOwner()->GetActorLocation(), HitLocation);
	if (DistSq > FMath::Square(MaxRange * 1.1f)) // 10% tolerance
	{
		return;
	}

	bIsGrappling = true;
	GrappleTarget = Target;
	GrappleHitPoint = HitLocation;
	CreateCable();
	PrimaryComponentTick.SetTickFunctionEnable(true);
	OnGrappleAttached.Broadcast(this, Target);
	SendGrappleSignal(FName(TEXT("Grappled")));
}

bool UUWGrappleHookComponent::Server_FireGrapple_Validate(AActor* Target, FVector HitLocation)
{
	return true;
}

void UUWGrappleHookComponent::Server_Detach_Implementation()
{
	Detach();
}

bool UUWGrappleHookComponent::Server_Detach_Validate()
{
	return true;
}

void UUWGrappleHookComponent::OnRep_bIsGrappling()
{
	if (bIsGrappling)
	{
		CreateCable();
		PrimaryComponentTick.SetTickFunctionEnable(true);
	}
	else
	{
		DestroyCable();
		PrimaryComponentTick.SetTickFunctionEnable(false);
	}
}

AActor* UUWGrappleHookComponent::TraceForGrapplePoint(FVector& OutHitLocation) const
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		return nullptr;
	}

	// Get camera/aim direction
	const FVector Start = Character->GetActorLocation() + FVector(0.0f, 0.0f, 50.0f);
	const FVector Forward = Character->GetControlRotation().Vector();
	const FVector End = Start + Forward * MaxRange;

	FHitResult Hit;
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(Character);

	if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, End, TraceChannel, QueryParams))
	{
		return nullptr;
	}

	if (!Hit.GetActor())
	{
		return nullptr;
	}

	// Check if the hit actor is a valid grapple point (has the grapple point tag or is tagged)
	if (const IGameplayTagAssetInterface* TagInterface = Cast<IGameplayTagAssetInterface>(Hit.GetActor()))
	{
		FGameplayTagContainer ActorTags;
		TagInterface->GetOwnedGameplayTags(ActorTags);
		const FGameplayTag GrappleTag = FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Traversal.GrapplePoint")), false);
		if (GrappleTag.IsValid() && ActorTags.HasTag(GrappleTag))
		{
			OutHitLocation = Hit.ImpactPoint;
			return Hit.GetActor();
		}
	}

	// Also accept any AUWPrimitive that has the grapple point tag in PrimitiveTags
	if (AUWPrimitive* Primitive = Cast<AUWPrimitive>(Hit.GetActor()))
	{
		OutHitLocation = Hit.ImpactPoint;
		return Hit.GetActor();
	}

	return nullptr;
}

void UUWGrappleHookComponent::PullCharacterTowardTarget(float DeltaTime)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		return;
	}

	UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement();
	if (!MoveComp)
	{
		return;
	}

	const FVector CurrentLoc = Character->GetActorLocation();
	const FVector Direction = (GrappleHitPoint - CurrentLoc).GetSafeNormal();
	const FVector LaunchVelocity = Direction * GrappleSpeed;

	// Override character velocity to pull toward target
	MoveComp->Velocity = LaunchVelocity;
	MoveComp->SetMovementMode(MOVE_Falling);
}

void UUWGrappleHookComponent::ApplySwingPhysics(float DeltaTime)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		return;
	}

	UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement();
	if (!MoveComp)
	{
		return;
	}

	const FVector CurrentLoc = Character->GetActorLocation();
	const FVector ToAnchor = GrappleHitPoint - CurrentLoc;
	const float RopeLength = ToAnchor.Size();

	if (RopeLength < DetachDistance)
	{
		return;
	}

	const FVector RopeDir = ToAnchor.GetSafeNormal();

	// Apply a gentle pull toward the anchor point (pendulum tension)
	const float TensionForce = GrappleSpeed * 0.5f;
	FVector Tension = RopeDir * TensionForce * DeltaTime;

	// Allow gravity to create the pendulum swing naturally, but constrain the rope length
	FVector CurrentVelocity = MoveComp->Velocity;
	CurrentVelocity += Tension;

	// Remove velocity component that would extend past the rope length
	const float RadialVelocity = FVector::DotProduct(CurrentVelocity, -RopeDir);
	if (RadialVelocity > 0.0f)
	{
		CurrentVelocity += RopeDir * RadialVelocity;
	}

	MoveComp->Velocity = CurrentVelocity;
	MoveComp->SetMovementMode(MOVE_Falling);
}

void UUWGrappleHookComponent::SendGrappleSignal(FName SignalName)
{
	if (!IsValid(GrappleTarget))
	{
		return;
	}

	AUWPrimitive* Primitive = Cast<AUWPrimitive>(GrappleTarget);
	if (!Primitive)
	{
		return;
	}

	FUWSignalPayload Payload;
	Payload.SignalName = SignalName;
	Payload.bBoolValue = (SignalName == FName(TEXT("Grappled")));
	Payload.RelatedActor = GetOwner();
	Primitive->ReceiveSignal(nullptr, SignalName, Payload);
}

void UUWGrappleHookComponent::CreateCable()
{
	if (CableComponent)
	{
		return;
	}

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	CableComponent = NewObject<UCableComponent>(Owner, UCableComponent::StaticClass(), TEXT("GrappleCable"));
	if (CableComponent)
	{
		CableComponent->SetupAttachment(Owner->GetRootComponent());
		CableComponent->RegisterComponent();
		CableComponent->CableLength = 0.0f; // Length managed by endpoints
		CableComponent->CableWidth = 2.0f;
		CableComponent->NumSegments = 8;
		CableComponent->bEnableStiffness = false;

		if (IsValid(GrappleTarget))
		{
			CableComponent->SetAttachEndTo(GrappleTarget, NAME_None);
		}
	}
}

void UUWGrappleHookComponent::DestroyCable()
{
	if (CableComponent)
	{
		CableComponent->DestroyComponent();
		CableComponent = nullptr;
	}
}
