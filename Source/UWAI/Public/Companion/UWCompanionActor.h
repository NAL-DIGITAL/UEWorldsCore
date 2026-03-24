// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Interfaces/UWMountable.h"
#include "UWCompanionActor.generated.h"

class UUWCompanionComponent;

/**
 * AUWCompanionActor — Base actor class for spawning companions.
 *
 * A Character with UWCompanionComponent pre-attached and IUWMountable
 * interface implemented. This is the recommended base class for companion
 * definitions (FUWCompanionDefinition::CompanionClass).
 *
 * Using a Character provides:
 *  - CharacterMovementComponent for ground movement
 *  - CapsuleComponent for collision
 *  - SkeletalMeshComponent for animations and mount socket
 *
 * The IUWMountable interface allows UWMountComponent (on the rider)
 * to communicate with this actor without a direct UWAI dependency.
 *
 * For custom companion actors, either:
 *  1. Inherit from this class, or
 *  2. Implement IUWMountable on your own actor and add UWCompanionComponent
 */
UCLASS(Blueprintable)
class UWAI_API AUWCompanionActor : public ACharacter, public IUWMountable
{
	GENERATED_BODY()

public:
	AUWCompanionActor();

	/** Pre-created companion component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW Companion")
	TObjectPtr<UUWCompanionComponent> CompanionComponent;

	// ===== IUWMountable =====

	virtual bool CanBeMounted_Implementation(ACharacter* Rider) const override;
	virtual bool MountRider_Implementation(ACharacter* Rider) override;
	virtual void DismountRider_Implementation() override;
	virtual float GetMountMoveSpeed_Implementation() const override;
	virtual float GetMountStaminaPercent_Implementation() const override;
	virtual bool CanMountSprint_Implementation() const override;
	virtual void SetMountSprinting_Implementation(bool bSprinting) override;
};
