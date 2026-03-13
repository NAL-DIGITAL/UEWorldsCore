// Copyright NALWorlds Team. All Rights Reserved.

#include "Components/UWRagdollComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimMontage.h"
#include "Character/UWCharacter.h"
#include "Character/UWCharacterTypes.h"

UUWRagdollComponent::UUWRagdollComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UUWRagdollComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!bRagdollOnDeath)
	{
		return;
	}

	// Try to bind to AUWCharacter::OnDeath for auto-trigger
	AUWCharacter* UWCharacter = Cast<AUWCharacter>(GetOwner());
	if (UWCharacter)
	{
		UWCharacter->OnDeath.AddDynamic(this, &UUWRagdollComponent::HandleOwnerDeath);
	}
}

void UUWRagdollComponent::HandleOwnerDeath(AUWCharacter* Character, const FUWDeathContext& DeathContext)
{
	ActivateRagdoll();
}

void UUWRagdollComponent::ActivateRagdoll()
{
	if (bIsRagdollActive)
	{
		return;
	}

	ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
	if (!OwnerCharacter)
	{
		return;
	}

	USkeletalMeshComponent* MeshComp = OwnerCharacter->GetMesh();
	if (!MeshComp)
	{
		return;
	}

	bIsRagdollActive = true;

	// Enable physics simulation on the mesh
	MeshComp->SetSimulatePhysics(true);
	MeshComp->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);

	// Disable character movement
	UCharacterMovementComponent* MovementComp = OwnerCharacter->GetCharacterMovement();
	if (MovementComp)
	{
		MovementComp->DisableMovement();
		MovementComp->StopMovementImmediately();
	}

	// Stop any playing montages
	if (UAnimInstance* AnimInst = MeshComp->GetAnimInstance())
	{
		AnimInst->Montage_Stop(0.0f);
	}

	// Set up auto-recovery timer if duration is positive
	if (RagdollDuration > 0.0f)
	{
		GetWorld()->GetTimerManager().SetTimer(
			RagdollTimerHandle,
			this,
			&UUWRagdollComponent::DeactivateRagdoll,
			RagdollDuration,
			false
		);
	}
}

void UUWRagdollComponent::DeactivateRagdoll()
{
	if (!bIsRagdollActive)
	{
		return;
	}

	ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
	if (!OwnerCharacter)
	{
		return;
	}

	USkeletalMeshComponent* MeshComp = OwnerCharacter->GetMesh();
	if (!MeshComp)
	{
		return;
	}

	// Clear the timer in case this was called manually
	GetWorld()->GetTimerManager().ClearTimer(RagdollTimerHandle);

	bIsRagdollActive = false;

	// Snap the mesh back to the capsule location before disabling physics
	const FVector MeshLocation = MeshComp->GetComponentLocation();
	OwnerCharacter->SetActorLocation(MeshLocation);

	// Disable physics simulation
	MeshComp->SetSimulatePhysics(false);
	MeshComp->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	MeshComp->AttachToComponent(
		OwnerCharacter->GetRootComponent(),
		FAttachmentTransformRules::SnapToTargetNotIncludingScale
	);

	// Re-enable movement
	UCharacterMovementComponent* MovementComp = OwnerCharacter->GetCharacterMovement();
	if (MovementComp)
	{
		MovementComp->SetMovementMode(MOVE_Walking);
	}

	// Play get-up montage if available
	if (GetUpMontage)
	{
		if (UAnimInstance* AnimInst = MeshComp->GetAnimInstance())
		{
			AnimInst->Montage_Play(GetUpMontage);
		}
	}
}
