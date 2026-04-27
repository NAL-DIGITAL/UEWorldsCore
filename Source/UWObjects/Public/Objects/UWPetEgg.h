// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "OfflineProgression/UWOfflineTickable.h"
#include "UWPetEgg.generated.h"

class UStaticMeshComponent;

/**
 * AUWPetEgg — A primitive that incubates over real time and spawns a pet
 * companion when ready.
 *
 * Authority model: server only owns HatchProgress and runs the timer; clients
 * receive replicated progress for UI / VFX driving via OnRep_HatchProgress.
 *
 * Implements IUWOfflineTickable so eggs continue ticking while the player is
 * logged out (UWOfflineProgressionSubsystem fast-forwards them on rejoin).
 *
 * Signals out:
 *   "OnHatched" — fired after spawning the companion. Payload contains:
 *       CustomStrings["PetInstanceID"] = guid string
 *       CustomStrings["SpeciesID"]     = species fname
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWPetEgg : public AUWPrimitive, public IUWOfflineTickable
{
	GENERATED_BODY()

public:
	AUWPetEgg();

	// ========== Components ==========

	/** Visual mesh for the egg. Driver swaps the mesh via species data on spawn. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> EggMesh;

	// ========== Configuration ==========

	/** Species lookup key. Replicated InitialOnly — set on spawn, never mutated. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "UW Pet|Egg")
	FName SpeciesID;

	/** Total real seconds to hatch. Server only writes; clients read for UI. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "UW Pet|Egg", meta = (ClampMin = "1.0"))
	float HatchDurationSeconds = 600.f;

	/**
	 * Gambling layer: when false, clients receive a placeholder species and
	 * only learn the real species at hatch time. When true (default), species
	 * is visible immediately.
	 *
	 * NOTE: SpeciesID itself is replicated unconditionally — visual masking is
	 * the responsibility of the UI when bRevealOnHatch is false.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Pet|Egg")
	bool bRevealOnHatch = true;

	// ========== Replicated State ==========

	/** 0..1 hatch progress. Server-authoritative. Triggers OnRep on each replication tick. */
	UPROPERTY(ReplicatedUsing = OnRep_HatchProgress, BlueprintReadOnly, Category = "UW Pet|Egg")
	float HatchProgress = 0.f;

	// ========== Lifecycle ==========

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ========== IUWOfflineTickable ==========

	/** Server-side fast-forward of hatch progress; immediately hatches if past 1.0. */
	virtual void FastForward_Implementation(float ElapsedSeconds) override;

	/** Eggs cap at 7 days of offline accumulation. */
	virtual float GetMaxOfflineSeconds_Implementation() const override;

	// ========== Hatching ==========

	/** Server-only. Spawns the pet companion via UWPetSchoolSubsystem and destroys the egg. */
	UFUNCTION(BlueprintCallable, Category = "UW Pet|Egg")
	void Hatch();

protected:
	/** Client UI hook. */
	UFUNCTION()
	void OnRep_HatchProgress();

	/** Blueprint event for VFX / sound when progress crosses an arbitrary visible threshold. */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Pet|Egg", meta = (DisplayName = "On Progress Updated"))
	void K2_OnProgressUpdated(float NewProgress);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Pet|Egg", meta = (DisplayName = "On Hatched"))
	void K2_OnHatched();
};
