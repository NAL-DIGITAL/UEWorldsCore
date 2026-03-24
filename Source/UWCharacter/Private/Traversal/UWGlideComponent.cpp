// Copyright NALWorlds Team. All Rights Reserved.

#include "Traversal/UWGlideComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "UWCharacterModule.h"

UUWGlideComponent::UUWGlideComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	SetIsReplicatedByDefault(true);
}

void UUWGlideComponent::BeginPlay()
{
	Super::BeginPlay();

	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (Character)
	{
		Character->LandedDelegate.AddDynamic(this, &UUWGlideComponent::OnLanded);

		if (UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement())
		{
			CachedGravityScale = MoveComp->GravityScale;
		}
	}
}

void UUWGlideComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWGlideComponent, bIsGliding);
}

void UUWGlideComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bIsGliding)
	{
		return;
	}

	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		RetractGlider();
		return;
	}

	UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement();
	if (!MoveComp)
	{
		RetractGlider();
		return;
	}

	// End glide if no longer falling (e.g., landed on a ledge)
	if (!MoveComp->IsFalling())
	{
		RetractGlider();
		return;
	}

	// Track glide time
	CurrentGlideTime += DeltaTime;
	if (MaxGlideTime > 0.0f && CurrentGlideTime >= MaxGlideTime)
	{
		RetractGlider();
		return;
	}

	// Drain stamina
	if (StaminaDrainRate > 0.0f)
	{
		DrainStamina(DeltaTime);
	}

	ApplyGlideMovement(DeltaTime);
}

bool UUWGlideComponent::DeployGlider()
{
	if (bIsGliding)
	{
		return false;
	}

	if (!CanDeploy())
	{
		return false;
	}

	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		return false;
	}

	UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement();
	if (!MoveComp)
	{
		return false;
	}

	// Cache current gravity scale
	CachedGravityScale = MoveComp->GravityScale;

	// Apply glide gravity
	MoveComp->GravityScale = GlideGravityScale;

	bIsGliding = true;
	CurrentGlideTime = 0.0f;
	PrimaryComponentTick.SetTickFunctionEnable(true);

	OnGlideStateChanged.Broadcast(true);

	UE_LOG(LogUWCharacter, Verbose, TEXT("GlideComponent %s: Glider deployed (height: %.0f)"),
		*GetOwner()->GetName(), GetHeightAboveGround());

	return true;
}

void UUWGlideComponent::RetractGlider()
{
	if (!bIsGliding)
	{
		return;
	}

	bIsGliding = false;
	PrimaryComponentTick.SetTickFunctionEnable(false);

	// Restore gravity
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (Character)
	{
		if (UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement())
		{
			MoveComp->GravityScale = CachedGravityScale;
		}
	}

	OnGlideStateChanged.Broadcast(false);

	UE_LOG(LogUWCharacter, Verbose, TEXT("GlideComponent %s: Glider retracted (glide time: %.1fs)"),
		*GetOwner()->GetName(), CurrentGlideTime);
}

bool UUWGlideComponent::CanDeploy() const
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		return false;
	}

	UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement();
	if (!MoveComp)
	{
		return false;
	}

	// Must be airborne
	if (!MoveComp->IsFalling())
	{
		return false;
	}

	// Must be above minimum height
	if (GetHeightAboveGround() < DeployMinHeight)
	{
		return false;
	}

	return true;
}

float UUWGlideComponent::GetGlideTimeRemaining() const
{
	if (MaxGlideTime <= 0.0f)
	{
		return MAX_FLT;
	}
	return FMath::Max(0.0f, MaxGlideTime - CurrentGlideTime);
}

void UUWGlideComponent::OnRep_bIsGliding()
{
	OnGlideStateChanged.Broadcast(bIsGliding);

	if (!bIsGliding)
	{
		ACharacter* Character = Cast<ACharacter>(GetOwner());
		if (Character)
		{
			if (UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement())
			{
				MoveComp->GravityScale = CachedGravityScale;
			}
		}
	}
}

void UUWGlideComponent::OnLanded(const FHitResult& Hit)
{
	if (bIsGliding)
	{
		RetractGlider();
	}
}

float UUWGlideComponent::GetHeightAboveGround() const
{
	AActor* Owner = GetOwner();
	if (!Owner || !GetWorld())
	{
		return 0.0f;
	}

	const FVector Start = Owner->GetActorLocation();
	const FVector End = Start - FVector(0.0f, 0.0f, 50000.0f);

	FHitResult Hit;
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(Owner);

	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_WorldStatic, QueryParams))
	{
		return Hit.Distance;
	}

	return 50000.0f; // No ground found, assume very high
}

void UUWGlideComponent::ApplyGlideMovement(float DeltaTime)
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

	// Apply forward speed in the character's facing direction
	const FVector Forward = Character->GetActorForwardVector();
	FVector CurrentVelocity = MoveComp->Velocity;

	// Set horizontal velocity to glide forward speed
	FVector HorizontalVelocity = FVector(Forward.X, Forward.Y, 0.0f).GetSafeNormal() * GlideForwardSpeed;

	// Allow player input to steer slightly
	const FVector InputDir = MoveComp->GetLastInputVector();
	if (!InputDir.IsNearlyZero())
	{
		HorizontalVelocity = FMath::VInterpTo(
			FVector(CurrentVelocity.X, CurrentVelocity.Y, 0.0f),
			HorizontalVelocity + FVector(InputDir.X, InputDir.Y, 0.0f) * GlideForwardSpeed * 0.3f,
			DeltaTime,
			3.0f);
	}

	// Cap descent speed
	float VerticalSpeed = CurrentVelocity.Z;
	if (VerticalSpeed < MaxDescentSpeed)
	{
		VerticalSpeed = MaxDescentSpeed;
	}

	MoveComp->Velocity = FVector(HorizontalVelocity.X, HorizontalVelocity.Y, VerticalSpeed);
}

void UUWGlideComponent::DrainStamina(float DeltaTime)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		return;
	}

	// Use the UWCharacter metric system if available
	// Try to call ModifyMetric on the character
	static const FName StaminaMetric(TEXT("Stamina"));

	// Use the IGameplayTagAssetInterface to check if this is a UWCharacter
	// and drain stamina through the metric system
	UFunction* ModifyMetricFunc = Character->FindFunction(FName(TEXT("ModifyMetric")));
	if (ModifyMetricFunc)
	{
		struct
		{
			FName MetricName;
			float Delta;
			AActor* Causer;
			bool bIsDamage;
		} Params;
		Params.MetricName = StaminaMetric;
		Params.Delta = -StaminaDrainRate * DeltaTime;
		Params.Causer = nullptr;
		Params.bIsDamage = false;
		Character->ProcessEvent(ModifyMetricFunc, &Params);
	}
}
