// Copyright NALWorlds Team. All Rights Reserved.

#include "Traversal/UWWallRunComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "UWCharacterModule.h"

UUWWallRunComponent::UUWWallRunComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

void UUWWallRunComponent::BeginPlay()
{
	Super::BeginPlay();

	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (Character)
	{
		Character->LandedDelegate.AddDynamic(this, &UUWWallRunComponent::OnLanded);

		if (UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement())
		{
			CachedGravityScale = MoveComp->GravityScale;
		}
	}
}

void UUWWallRunComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWWallRunComponent, bIsWallRunning);
	DOREPLIFETIME(UUWWallRunComponent, WallNormal);
	DOREPLIFETIME(UUWWallRunComponent, WallSide);
}

void UUWWallRunComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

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

	if (bIsWallRunning)
	{
		// Check if we should end the wall run
		CurrentWallRunTime += DeltaTime;

		if (CurrentWallRunTime >= MaxWallRunTime)
		{
			EndWallRun();
			return;
		}

		if (!IsWallStillPresent())
		{
			EndWallRun();
			return;
		}

		// Character is no longer in the air (landed somehow)
		if (!MoveComp->IsFalling())
		{
			EndWallRun();
			return;
		}

		ApplyWallRunMovement(DeltaTime);
	}
	else
	{
		// Only try to detect wall when airborne, moving fast enough, and not on cooldown
		if (!MoveComp->IsFalling())
		{
			return;
		}

		if (!HasSufficientSpeed())
		{
			return;
		}

		if (IsOnCooldown())
		{
			return;
		}

		FHitResult WallHit;
		EUWWallRunSide DetectedSide;
		if (DetectWall(WallHit, DetectedSide))
		{
			BeginWallRun(WallHit, DetectedSide);
		}
	}
}

bool UUWWallRunComponent::WallJump()
{
	if (!bIsWallRunning)
	{
		return false;
	}

	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		return false;
	}

	// Calculate wall jump direction in world space
	// WallJumpForce.X = away from wall, WallJumpForce.Z = upward
	const FVector AwayFromWall = WallNormal * WallJumpForce.X;
	const FVector Upward = FVector::UpVector * WallJumpForce.Z;

	// Add forward momentum based on character facing
	const FVector Forward = Character->GetActorForwardVector();
	const FVector ForwardComponent = Forward * WallJumpForce.Y;

	const FVector LaunchVelocity = AwayFromWall + Upward + ForwardComponent;

	EndWallRun();

	Character->LaunchCharacter(LaunchVelocity, true, true);

	OnWallJumped.Broadcast();

	UE_LOG(LogUWCharacter, Verbose, TEXT("WallRun %s: Wall jumped (velocity: %s)"),
		*GetOwner()->GetName(), *LaunchVelocity.ToString());

	return true;
}

void UUWWallRunComponent::EndWallRun()
{
	if (!bIsWallRunning)
	{
		return;
	}

	bIsWallRunning = false;
	WallNormal = FVector::ZeroVector;
	WallSide = EUWWallRunSide::None;
	CurrentWallRunTime = 0.0f;
	LastWallRunEndTime = GetWorld()->GetTimeSeconds();

	// Restore gravity
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (Character)
	{
		if (UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement())
		{
			MoveComp->GravityScale = CachedGravityScale;
		}
	}

	OnWallRunStateChanged.Broadcast(false, EUWWallRunSide::None);

	UE_LOG(LogUWCharacter, Verbose, TEXT("WallRun %s: Wall run ended"),
		*GetOwner()->GetName());
}

float UUWWallRunComponent::GetWallRunTimeRemaining() const
{
	if (!bIsWallRunning)
	{
		return 0.0f;
	}
	return FMath::Max(0.0f, MaxWallRunTime - CurrentWallRunTime);
}

void UUWWallRunComponent::OnRep_bIsWallRunning()
{
	OnWallRunStateChanged.Broadcast(bIsWallRunning, WallSide);

	if (!bIsWallRunning)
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

void UUWWallRunComponent::OnLanded(const FHitResult& Hit)
{
	if (bIsWallRunning)
	{
		EndWallRun();
	}
}

bool UUWWallRunComponent::HasSufficientSpeed() const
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

	// Use horizontal speed only
	const FVector HorizontalVelocity = FVector(MoveComp->Velocity.X, MoveComp->Velocity.Y, 0.0f);
	return HorizontalVelocity.Size() >= MinRequiredSpeed;
}

bool UUWWallRunComponent::DetectWall(FHitResult& OutHit, EUWWallRunSide& OutSide) const
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		return false;
	}

	const FVector CharLoc = Character->GetActorLocation();
	const FVector RightDir = Character->GetActorRightVector();

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(Character);

	// Trace right
	{
		const FVector End = CharLoc + RightDir * WallDetectionDistance;
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByChannel(Hit, CharLoc, End, ECC_WorldStatic, QueryParams))
		{
			// Ensure it's a vertical wall (normal is mostly horizontal)
			if (FMath::Abs(Hit.ImpactNormal.Z) < 0.3f)
			{
				OutHit = Hit;
				OutSide = EUWWallRunSide::Right;
				return true;
			}
		}
	}

	// Trace left
	{
		const FVector End = CharLoc - RightDir * WallDetectionDistance;
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByChannel(Hit, CharLoc, End, ECC_WorldStatic, QueryParams))
		{
			if (FMath::Abs(Hit.ImpactNormal.Z) < 0.3f)
			{
				OutHit = Hit;
				OutSide = EUWWallRunSide::Left;
				return true;
			}
		}
	}

	return false;
}

void UUWWallRunComponent::BeginWallRun(const FHitResult& WallHit, EUWWallRunSide Side)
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

	bIsWallRunning = true;
	WallNormal = WallHit.ImpactNormal;
	WallSide = Side;
	CurrentWallRunTime = 0.0f;

	// Cache and override gravity
	CachedGravityScale = MoveComp->GravityScale;
	MoveComp->GravityScale = WallRunGravityScale;

	// Kill vertical velocity to stick to the wall
	MoveComp->Velocity.Z = 0.0f;

	OnWallRunStateChanged.Broadcast(true, Side);

	UE_LOG(LogUWCharacter, Verbose, TEXT("WallRun %s: Started wall run (side: %s)"),
		*GetOwner()->GetName(),
		Side == EUWWallRunSide::Left ? TEXT("Left") : TEXT("Right"));
}

void UUWWallRunComponent::ApplyWallRunMovement(float DeltaTime)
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

	// Calculate movement direction: along the wall in the character's forward direction
	// WallNormal points away from wall. Cross with Up gives the wall tangent.
	FVector WallTangent = FVector::CrossProduct(WallNormal, FVector::UpVector);

	// Ensure tangent goes in the character's forward direction
	const FVector CharForward = Character->GetActorForwardVector();
	if (FVector::DotProduct(WallTangent, CharForward) < 0.0f)
	{
		WallTangent = -WallTangent;
	}

	// Apply wall run velocity
	FVector WallRunVelocity = WallTangent * WallRunSpeed;

	// Slight downward drift over time (makes it feel more natural)
	const float DriftRate = -50.0f * (CurrentWallRunTime / MaxWallRunTime);
	WallRunVelocity.Z = DriftRate;

	// Push character slightly toward the wall to maintain contact
	WallRunVelocity += (-WallNormal) * 20.0f;

	MoveComp->Velocity = WallRunVelocity;
}

bool UUWWallRunComponent::IsWallStillPresent() const
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		return false;
	}

	const FVector CharLoc = Character->GetActorLocation();
	const FVector TraceDir = -WallNormal; // Toward the wall
	const FVector End = CharLoc + TraceDir * (WallDetectionDistance * 2.0f);

	FHitResult Hit;
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(Character);

	if (!GetWorld()->LineTraceSingleByChannel(Hit, CharLoc, End, ECC_WorldStatic, QueryParams))
	{
		return false;
	}

	// Check the wall normal hasn't changed dramatically (e.g., hit a corner)
	const float NormalDot = FVector::DotProduct(Hit.ImpactNormal, WallNormal);
	return NormalDot > 0.7f;
}

bool UUWWallRunComponent::IsOnCooldown() const
{
	if (!GetWorld())
	{
		return false;
	}
	return (GetWorld()->GetTimeSeconds() - LastWallRunEndTime) < WallRunCooldown;
}
