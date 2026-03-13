// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UWRagdollComponent.generated.h"

class UAnimMontage;

/**
 * Manages ragdoll activation/deactivation on the owning character.
 * Can auto-trigger on death if the owner is an AUWCharacter.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UEWORLDSGAMEPLAY_API UUWRagdollComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWRagdollComponent();

	/** If true, automatically activate ragdoll when the owner dies */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Ragdoll")
	bool bRagdollOnDeath = true;

	/** Duration (seconds) to stay in ragdoll before auto-recovering. 0 = no auto-recovery. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Ragdoll", meta = (ClampMin = "0.0"))
	float RagdollDuration = 3.0f;

	/** Optional montage to play when getting up from ragdoll */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Ragdoll")
	TObjectPtr<UAnimMontage> GetUpMontage;

	/** Activate ragdoll physics on the owner's skeletal mesh */
	UFUNCTION(BlueprintCallable, Category = "UW|Ragdoll")
	void ActivateRagdoll();

	/** Deactivate ragdoll physics and optionally play get-up montage */
	UFUNCTION(BlueprintCallable, Category = "UW|Ragdoll")
	void DeactivateRagdoll();

	/** Returns true if currently in ragdoll state */
	UFUNCTION(BlueprintPure, Category = "UW|Ragdoll")
	bool IsRagdollActive() const { return bIsRagdollActive; }

protected:
	virtual void BeginPlay() override;

	FTimerHandle RagdollTimerHandle;

	bool bIsRagdollActive = false;

private:
	/** Internal handler matching the FUWCharacterDeathDelegate signature */
	UFUNCTION()
	void HandleOwnerDeath(class AUWCharacter* Character, const struct FUWDeathContext& DeathContext);
};
