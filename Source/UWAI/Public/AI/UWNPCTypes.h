// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWNPCTypes.generated.h"

// ─── Enums ────────────────────────────────────────────────────────────

/** Locomotion mode — determines which navigation/movement system the NPC uses. */
UENUM(BlueprintType)
enum class EUWLocomotionType : uint8
{
	Ground   UMETA(DisplayName = "Ground"),
	Flying   UMETA(DisplayName = "Flying"),
	Swimming UMETA(DisplayName = "Swimming"),
	Hybrid   UMETA(DisplayName = "Hybrid (Ground + Flying)")
};

/** Cover usage preference for CombatProfile scoring. */
UENUM(BlueprintType)
enum class EUWCoverUsage : uint8
{
	Never         UMETA(DisplayName = "Never"),
	Opportunistic UMETA(DisplayName = "Opportunistic"),
	Preferred     UMETA(DisplayName = "Preferred")
};

/** Group coordination strategy. */
UENUM(BlueprintType)
enum class EUWGroupStrategy : uint8
{
	Solitary UMETA(DisplayName = "Solitary"),
	Peer     UMETA(DisplayName = "Peer (equals, Boids)"),
	Leader   UMETA(DisplayName = "Leader (top-down)")
};

/** Formation shape for group movement. */
UENUM(BlueprintType)
enum class EUWFormationType : uint8
{
	None   UMETA(DisplayName = "None"),
	Line   UMETA(DisplayName = "Line"),
	Wedge  UMETA(DisplayName = "Wedge"),
	Circle UMETA(DisplayName = "Circle"),
	Flock  UMETA(DisplayName = "Flock (Boids)")
};

/** NPC layer in the three-tier LOD system. */
UENUM(BlueprintType)
enum class EUWNPCLayerState : uint8
{
	Ghost            UMETA(DisplayName = "Ghost (data only)"),
	Mass             UMETA(DisplayName = "Mass (ECS + ISM)"),
	PendingPromotion UMETA(DisplayName = "Pending Promotion"),
	Actor            UMETA(DisplayName = "Actor (full UWAI)")
};

/** Group behavioral state. */
UENUM(BlueprintType)
enum class EUWGroupState : uint8
{
	Idle    UMETA(DisplayName = "Idle"),
	Moving  UMETA(DisplayName = "Moving"),
	Combat  UMETA(DisplayName = "Combat"),
	Fleeing UMETA(DisplayName = "Fleeing")
};

/** Tactical role assigned by a group leader. */
UENUM(BlueprintType)
enum class EUWTacticalRole : uint8
{
	None     UMETA(DisplayName = "None"),
	Flank    UMETA(DisplayName = "Flank"),
	Suppress UMETA(DisplayName = "Suppress"),
	Advance  UMETA(DisplayName = "Advance"),
	Guard    UMETA(DisplayName = "Guard"),
	Heal     UMETA(DisplayName = "Heal")
};

/** Mass-layer simplified combat state machine. */
UENUM(BlueprintType)
enum class EUWMassCombatState : uint8
{
	Idle    = 0,
	Alert   = 1,
	Combat  = 2,
	Fleeing = 3,
	Dead    = 4
};

/** Spawn method for Director wave spawning. */
UENUM(BlueprintType)
enum class EUWSpawnMethod : uint8
{
	SpawnPoints   UMETA(DisplayName = "Tagged Spawn Points"),
	EQS           UMETA(DisplayName = "EQS Query (out of view)"),
	Reinforcement UMETA(DisplayName = "Reinforcement (doors/caves)"),
	Ambient       UMETA(DisplayName = "Ambient (world edges)")
};

// ─── Handles ──────────────────────────────────────────────────────────

/** Lightweight handle for NPC identity across all three layers. */
USTRUCT(BlueprintType)
struct UWAI_API FUWNPCHandle
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI")
	int32 UniqueID = 0;

	bool IsValid() const { return UniqueID != 0; }
	bool operator==(const FUWNPCHandle& Other) const { return UniqueID == Other.UniqueID; }
	bool operator!=(const FUWNPCHandle& Other) const { return UniqueID != Other.UniqueID; }
	friend uint32 GetTypeHash(const FUWNPCHandle& Handle) { return static_cast<uint32>(Handle.UniqueID); }
};

/** Handle for group identity in UWNPCGroupSubsystem. */
USTRUCT(BlueprintType)
struct UWAI_API FUWGroupHandle
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI")
	int32 GroupID = 0;

	bool IsValid() const { return GroupID != 0; }
	bool operator==(const FUWGroupHandle& Other) const { return GroupID == Other.GroupID; }
	bool operator!=(const FUWGroupHandle& Other) const { return GroupID != Other.GroupID; }
	friend uint32 GetTypeHash(const FUWGroupHandle& Handle) { return static_cast<uint32>(Handle.GroupID); }
};

// ─── Signal Payload ───────────────────────────────────────────────────

/** AI signal payload for NPC-to-NPC communication via UWAISignalSubsystem. */
USTRUCT(BlueprintType)
struct UWAI_API FUWAISignal
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "UW|AI|Signal")
	FUWNPCHandle Sender;

	UPROPERTY(BlueprintReadWrite, Category = "UW|AI|Signal")
	FGameplayTag SignalType;

	UPROPERTY(BlueprintReadWrite, Category = "UW|AI|Signal")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(BlueprintReadWrite, Category = "UW|AI|Signal")
	float Radius = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "UW|AI|Signal")
	float Intensity = 1.0f;

	UPROPERTY(BlueprintReadWrite, Category = "UW|AI|Signal")
	TWeakObjectPtr<AActor> RelatedActor;

	UPROPERTY(BlueprintReadWrite, Category = "UW|AI|Signal")
	FGameplayTagContainer PayloadTags;
};

// ─── Group Data ───────────────────────────────────────────────────────

/** Group data struct managed by UWNPCGroupSubsystem. */
USTRUCT()
struct UWAI_API FUWNPCGroup
{
	GENERATED_BODY()

	UPROPERTY()
	FUWGroupHandle GroupHandle;

	UPROPERTY()
	EUWGroupStrategy Strategy = EUWGroupStrategy::Peer;

	UPROPERTY()
	FUWNPCHandle LeaderHandle;

	UPROPERTY()
	TArray<FUWNPCHandle> Members;

	UPROPERTY()
	EUWFormationType FormationType = EUWFormationType::None;

	UPROPERTY()
	EUWGroupState GroupState = EUWGroupState::Idle;

	UPROPERTY()
	FGameplayTagContainer GroupTags;

	/** Known threats: NPC handle → last known location */
	TMap<FUWNPCHandle, FVector> SharedThreatBoard;

	int32 GetMemberIndex(const FUWNPCHandle& Handle) const
	{
		return Members.IndexOfByKey(Handle);
	}
};

// ─── Wave Composition ─────────────────────────────────────────────────

/** Single entry in a spawn wave composition. */
USTRUCT(BlueprintType)
struct UWAI_API FUWWaveEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Wave")
	TObjectPtr<class UUWAINPCData> Archetype = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Wave", meta = (ClampMin = "1"))
	int32 Count = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Wave", meta = (ClampMin = "0.0"))
	float SpawnDelay = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Wave")
	EUWGroupStrategy GroupStrategy = EUWGroupStrategy::Peer;
};

// ─── Hybrid Locomotion Config ─────────────────────────────────────────

/** Configuration for NPCs that can switch between ground and flying. */
USTRUCT(BlueprintType)
struct UWAI_API FUWHybridLocomotionConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Hybrid")
	EUWLocomotionType DefaultMode = EUWLocomotionType::Ground;

	/** Tags that trigger takeoff (e.g., UW.AI.Condition.CombatPhase2, .Threatened) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Hybrid")
	FGameplayTagContainer TakeoffConditions;

	/** Tags that trigger landing (e.g., UW.AI.Condition.CombatPhase3, .Exhausted) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Hybrid")
	FGameplayTagContainer LandingConditions;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Hybrid")
	TObjectPtr<UAnimMontage> TransitionTakeoff = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Hybrid")
	TObjectPtr<UAnimMontage> TransitionLanding = nullptr;

	/** Seconds of continuous flight before forced landing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Hybrid", meta = (ClampMin = "0.0"))
	float FlightStamina = 30.0f;

	/** Preferred cruising altitude above ground */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Hybrid", meta = (ClampMin = "0.0"))
	float PreferredAltitude = 500.0f;
};
