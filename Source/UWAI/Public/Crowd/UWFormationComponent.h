// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWFormationComponent.generated.h"

class UUWCrowdComponent;

/**
 * Formation shape used by UUWFormationComponent for slot-location math.
 *
 * Named EUWCrowdFormationType (not EUWFormationType) to avoid collision with
 * the legacy NPC-layer enum in Source/UWAI/Public/AI/UWNPCTypes.h, which has
 * a different set of values (None / Line / Wedge / Circle / Flock).
 */
UENUM(BlueprintType)
enum class EUWCrowdFormationType : uint8
{
	Line   UMETA(DisplayName = "Line"),
	Wedge  UMETA(DisplayName = "Wedge"),
	Box    UMETA(DisplayName = "Box"),
	Column UMETA(DisplayName = "Column"),
	Free   UMETA(DisplayName = "Free"),
};

/**
 * UWFormationComponent — Group-level RTS formation coordinator.
 *
 * Lives on a leader actor or the GameState. Holds the member roster and
 * computes a slot location for each member based on the formation type,
 * spacing, and a facing direction supplied at command time.
 *
 * MoveAll dispatches per-slot goals into every member's UUWCrowdComponent.
 * Members that lack a crowd component are silently skipped.
 *
 * Designed to be edited live: AddMember / RemoveMember / SetFormationType
 * each trigger a slot rebuild and reissue the most recent move command if
 * one is active.
 */
UCLASS(ClassGroup = (UW), meta = (BlueprintSpawnableComponent))
class UWAI_API UUWFormationComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWFormationComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                           FActorComponentTickFunction* ThisTickFunction) override;

	// ===== Roster management =====

	UFUNCTION(BlueprintCallable, Category = "UW|Formation")
	void AddMember(AActor* Member);

	UFUNCTION(BlueprintCallable, Category = "UW|Formation")
	void RemoveMember(AActor* Member);

	UFUNCTION(BlueprintCallable, Category = "UW|Formation")
	void ClearMembers();

	UFUNCTION(BlueprintPure, Category = "UW|Formation")
	int32 GetMemberCount() const;

	/** Return all currently-valid member actor pointers (dead refs filtered out). */
	UFUNCTION(BlueprintPure, Category = "UW|Formation")
	TArray<AActor*> GetMembers() const;

	// ===== Formation configuration =====

	UFUNCTION(BlueprintCallable, Category = "UW|Formation")
	void SetFormationType(EUWCrowdFormationType InType);

	UFUNCTION(BlueprintPure, Category = "UW|Formation")
	EUWCrowdFormationType GetFormationType() const { return FormationType; }

	UFUNCTION(BlueprintCallable, Category = "UW|Formation")
	void SetFormationSpacing(float InSpacing);

	UFUNCTION(BlueprintPure, Category = "UW|Formation")
	float GetFormationSpacing() const { return FormationSpacing; }

	/**
	 * Compute world-space location of slot index relative to the supplied
	 * formation origin and facing rotation. Pure math — does NOT touch state.
	 */
	UFUNCTION(BlueprintPure, Category = "UW|Formation")
	FVector GetSlotLocation(int32 SlotIndex, FVector Origin, FRotator FacingDir) const;

	/** Convenience overload using current anchor / facing from MoveAll cache. */
	UFUNCTION(BlueprintPure, Category = "UW|Formation")
	FVector GetSlotLocationCurrent(int32 SlotIndex) const;

	// ===== Movement commands =====

	/**
	 * Issue a group move: every member is assigned to slot (its index in
	 * the Members array), goals are computed via GetSlotLocation, and pushed
	 * into each member's UUWCrowdComponent::SetCrowdGoal.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Formation")
	void MoveAll(FVector Dest, FRotator FacingDir);

	/** Halt all members (clears each crowd goal). */
	UFUNCTION(BlueprintCallable, Category = "UW|Formation")
	void HaltAll();

	// ===== Editor debug =====

#if WITH_EDITOR
	/** Draw slot positions in editor / debug. Reads bDrawDebug. */
	void DrawDebugFormation() const;
#endif

	// ===== Tunables =====

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Formation")
	EUWCrowdFormationType FormationType = EUWCrowdFormationType::Line;

	/** Distance (cm) between adjacent slots. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Formation",
	          meta = (ClampMin = "10.0"))
	float FormationSpacing = 200.f;

	/** Optional tag broadcast on the group — e.g. UW.Crowd.Selection.PartySquad. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Formation")
	FGameplayTagContainer GroupTags;

	/** Enable in-editor debug draw of slot anchor / target positions. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Formation|Debug")
	bool bDrawDebug = false;

protected:
	/**
	 * Member roster. TWeakObjectPtr so dead members auto-clear; the live array
	 * is compacted by RefreshMemberList() before any slot math runs.
	 * Not BlueprintReadOnly: TWeakObjectPtr arrays cannot be exposed to BP — use
	 * GetMembers() BlueprintCallable accessor below for read access.
	 */
	TArray<TWeakObjectPtr<AActor>> Members;

	/** Last anchor (group center) — set by MoveAll for re-issue on roster change. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Formation")
	FVector LastDestination = FVector::ZeroVector;

	/** Last facing rotation — set by MoveAll. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Formation")
	FRotator LastFacing = FRotator::ZeroRotator;

	/** True after MoveAll has been called at least once — used by re-issue logic. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Formation")
	bool bHasActiveCommand = false;

	/** Compact dead refs, push slot indices into each member's CrowdComponent. */
	void RefreshMemberList();

	/** Push goals to each member based on the current command + roster. */
	void RebroadcastSlots();
};
