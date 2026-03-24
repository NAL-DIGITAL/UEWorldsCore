// Copyright NALWorlds Team. All Rights Reserved.

#include "Building/UWBuildZone.h"
#include "Building/UWOwnershipComponent.h"
#include "UWGameplay.h"
#include "Net/UnrealNetwork.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "DrawDebugHelpers.h"

AUWBuildZone::AUWBuildZone()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	ZoneVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("ZoneVolume"));
	ZoneVolume->SetupAttachment(SceneRoot);
	ZoneVolume->SetBoxExtent(FVector(500.0f, 500.0f, 300.0f));
	ZoneVolume->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	ZoneVolume->SetGenerateOverlapEvents(true);
	ZoneVolume->SetLineThickness(2.0f);
	ZoneVolume->ShapeColor = FColor::Cyan;

	// Bind overlap events
	ZoneVolume->OnComponentBeginOverlap.AddDynamic(this, &AUWBuildZone::OnVolumeBeginOverlap);
	ZoneVolume->OnComponentEndOverlap.AddDynamic(this, &AUWBuildZone::OnVolumeEndOverlap);

	// Default: public zone, anyone can interact but only owner can build/destroy
	ZoneOwnership.bIsPublic = true;
	ZoneOwnership.DefaultPermission = EUWPermissionLevel::Interact;
}

void AUWBuildZone::BeginPlay()
{
	Super::BeginPlay();
}

void AUWBuildZone::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWBuildZone, ZoneOwnership);
}

#if WITH_EDITOR
void AUWBuildZone::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	// Update visual appearance in editor when zone settings change
	if (ZoneVolume)
	{
		// Color-code by default permission for visual clarity
		switch (ZoneOwnership.DefaultPermission)
		{
		case EUWPermissionLevel::None:
			ZoneVolume->ShapeColor = FColor::Red;
			break;
		case EUWPermissionLevel::View:
			ZoneVolume->ShapeColor = FColor::Orange;
			break;
		case EUWPermissionLevel::Interact:
			ZoneVolume->ShapeColor = FColor::Yellow;
			break;
		case EUWPermissionLevel::Place:
			ZoneVolume->ShapeColor = FColor::Green;
			break;
		case EUWPermissionLevel::Destroy:
			ZoneVolume->ShapeColor = FColor::Blue;
			break;
		case EUWPermissionLevel::Admin:
			ZoneVolume->ShapeColor = FColor::Cyan;
			break;
		}
	}
}
#endif

// ========================================================================
// Permission Queries
// ========================================================================

bool AUWBuildZone::CanPlayerBuild(const FUniqueNetIdRepl& PlayerID) const
{
	return static_cast<uint8>(GetEffectivePermission(PlayerID)) >= static_cast<uint8>(EUWPermissionLevel::Place);
}

bool AUWBuildZone::CanPlayerDestroy(const FUniqueNetIdRepl& PlayerID) const
{
	return static_cast<uint8>(GetEffectivePermission(PlayerID)) >= static_cast<uint8>(EUWPermissionLevel::Destroy);
}

bool AUWBuildZone::CanPlayerInteract(const FUniqueNetIdRepl& PlayerID) const
{
	return static_cast<uint8>(GetEffectivePermission(PlayerID)) >= static_cast<uint8>(EUWPermissionLevel::Interact);
}

EUWPermissionLevel AUWBuildZone::GetEffectivePermission(const FUniqueNetIdRepl& PlayerID) const
{
	return ResolvePermissionWithInheritance(PlayerID, 0);
}

EUWPermissionLevel AUWBuildZone::ResolvePermissionWithInheritance(const FUniqueNetIdRepl& PlayerID, int32 Depth) const
{
	// Guard against infinite loops in misconfigured parent chains
	if (Depth >= MaxInheritanceDepth)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWBuildZone: %s max inheritance depth (%d) reached"), *GetName(), MaxInheritanceDepth);
		return EUWPermissionLevel::None;
	}

	// Owner always gets Admin at the zone level
	if (ZoneOwnership.OwnerPlayerID.IsValid() && ZoneOwnership.OwnerPlayerID == PlayerID)
	{
		return EUWPermissionLevel::Admin;
	}

	// Check per-player overrides on this zone
	if (const FUWPlayerPermission* Override = ZoneOwnership.FindPlayerOverride(PlayerID))
	{
		return Override->PermissionLevel;
	}

	// If inheriting from parent and a parent exists, walk up
	if (bInheritFromParentZone && !ParentZone.IsNull())
	{
		AUWBuildZone* Parent = ParentZone.Get();
		if (Parent && Parent != this)
		{
			return Parent->ResolvePermissionWithInheritance(PlayerID, Depth + 1);
		}
	}

	// Fall back to this zone's default
	if (ZoneOwnership.bIsPublic)
	{
		return ZoneOwnership.DefaultPermission;
	}

	return EUWPermissionLevel::None;
}

bool AUWBuildZone::IsPointInZone(FVector WorldPoint) const
{
	if (!ZoneVolume)
	{
		return false;
	}

	// Transform the world point into the box component's local space
	const FTransform& BoxTransform = ZoneVolume->GetComponentTransform();
	FVector LocalPoint = BoxTransform.InverseTransformPosition(WorldPoint);
	FVector BoxExtent = ZoneVolume->GetUnscaledBoxExtent();

	return FMath::Abs(LocalPoint.X) <= BoxExtent.X
		&& FMath::Abs(LocalPoint.Y) <= BoxExtent.Y
		&& FMath::Abs(LocalPoint.Z) <= BoxExtent.Z;
}

bool AUWBuildZone::IsActorInZone(AActor* Actor) const
{
	if (!Actor)
	{
		return false;
	}

	return IsPointInZone(Actor->GetActorLocation());
}

// ========================================================================
// Zone Management (public API — routes through Server RPCs)
// ========================================================================

void AUWBuildZone::SetZoneOwner(const FUniqueNetIdRepl& NewOwnerID)
{
	if (GetLocalRole() == ROLE_Authority)
	{
		ServerSetZoneOwner_Implementation(NewOwnerID);
	}
	else
	{
		ServerSetZoneOwner(NewOwnerID);
	}
}

void AUWBuildZone::GrantZonePermission(const FUniqueNetIdRepl& PlayerID, EUWPermissionLevel Level)
{
	if (GetLocalRole() == ROLE_Authority)
	{
		ServerGrantZonePermission_Implementation(PlayerID, Level);
	}
	else
	{
		ServerGrantZonePermission(PlayerID, Level);
	}
}

void AUWBuildZone::RevokeZonePermission(const FUniqueNetIdRepl& PlayerID)
{
	if (GetLocalRole() == ROLE_Authority)
	{
		ServerRevokeZonePermission_Implementation(PlayerID);
	}
	else
	{
		ServerRevokeZonePermission(PlayerID);
	}
}

// ========================================================================
// Server RPCs
// ========================================================================

void AUWBuildZone::ServerSetZoneOwner_Implementation(const FUniqueNetIdRepl& NewOwnerID)
{
	// Allow setting owner on unclaimed zones, or by current Admin
	const FUniqueNetIdRepl CallerID = GetCallingPlayerID();
	if (ZoneOwnership.OwnerPlayerID.IsValid())
	{
		if (!ZoneOwnership.HasPermission(CallerID, EUWPermissionLevel::Admin))
		{
			UE_LOG(LogUWGameplay, Warning, TEXT("UWBuildZone: %s denied ownership transfer on %s (not Admin)"),
				*CallerID.ToString(), *GetName());
			return;
		}
	}

	ZoneOwnership.OwnerPlayerID = NewOwnerID;

	UE_LOG(LogUWGameplay, Log, TEXT("UWBuildZone: %s owner set to %s"), *GetName(), *NewOwnerID.ToString());
}

void AUWBuildZone::ServerGrantZonePermission_Implementation(const FUniqueNetIdRepl& PlayerID, EUWPermissionLevel Level)
{
	const FUniqueNetIdRepl CallerID = GetCallingPlayerID();
	if (!ZoneOwnership.HasPermission(CallerID, EUWPermissionLevel::Admin))
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWBuildZone: %s denied granting permission on %s (not Admin)"),
			*CallerID.ToString(), *GetName());
		return;
	}

	bool bFound = false;
	for (FUWPlayerPermission& Entry : ZoneOwnership.AllowedPlayers)
	{
		if (Entry.PlayerID == PlayerID)
		{
			Entry.PermissionLevel = Level;
			bFound = true;
			break;
		}
	}

	if (!bFound)
	{
		FUWPlayerPermission NewEntry;
		NewEntry.PlayerID = PlayerID;
		NewEntry.PermissionLevel = Level;
		ZoneOwnership.AllowedPlayers.Add(NewEntry);
	}

	UE_LOG(LogUWGameplay, Log, TEXT("UWBuildZone: %s granted %s permission level %d on %s"),
		*CallerID.ToString(), *PlayerID.ToString(), static_cast<int32>(Level), *GetName());
}

void AUWBuildZone::ServerRevokeZonePermission_Implementation(const FUniqueNetIdRepl& PlayerID)
{
	const FUniqueNetIdRepl CallerID = GetCallingPlayerID();
	if (!ZoneOwnership.HasPermission(CallerID, EUWPermissionLevel::Admin))
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWBuildZone: %s denied revoking permission on %s (not Admin)"),
			*CallerID.ToString(), *GetName());
		return;
	}

	ZoneOwnership.AllowedPlayers.RemoveAll([&PlayerID](const FUWPlayerPermission& Entry)
	{
		return Entry.PlayerID == PlayerID;
	});

	UE_LOG(LogUWGameplay, Log, TEXT("UWBuildZone: %s revoked override for %s on %s"),
		*CallerID.ToString(), *PlayerID.ToString(), *GetName());
}

// ========================================================================
// Replication Callbacks
// ========================================================================

void AUWBuildZone::OnRep_ZoneOwnership()
{
	// Client-side can bind to delegates or query zone state directly
}

// ========================================================================
// Overlap Events
// ========================================================================

void AUWBuildZone::OnVolumeBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex,
	bool bFromSweep, const FHitResult& SweepResult)
{
	if (!OtherActor || OtherActor == this)
	{
		return;
	}

	// Only track on server
	if (GetLocalRole() != ROLE_Authority)
	{
		return;
	}

	CleanupStaleActors();

	// Avoid duplicate entries
	bool bAlreadyTracked = ActorsInZone.ContainsByPredicate([OtherActor](const TWeakObjectPtr<AActor>& Weak)
	{
		return Weak.Get() == OtherActor;
	});

	if (!bAlreadyTracked)
	{
		ActorsInZone.Add(TWeakObjectPtr<AActor>(OtherActor));
		OnActorEnteredZone.Broadcast(this, OtherActor);
		K2_OnActorEnteredZone(OtherActor);

		UE_LOG(LogUWGameplay, Verbose, TEXT("UWBuildZone: %s entered %s"), *OtherActor->GetName(), *GetName());
	}
}

void AUWBuildZone::OnVolumeEndOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (!OtherActor || OtherActor == this)
	{
		return;
	}

	if (GetLocalRole() != ROLE_Authority)
	{
		return;
	}

	int32 RemovedCount = ActorsInZone.RemoveAll([OtherActor](const TWeakObjectPtr<AActor>& Weak)
	{
		return Weak.Get() == OtherActor;
	});

	if (RemovedCount > 0)
	{
		OnActorExitedZone.Broadcast(this, OtherActor);
		K2_OnActorExitedZone(OtherActor);

		UE_LOG(LogUWGameplay, Verbose, TEXT("UWBuildZone: %s exited %s"), *OtherActor->GetName(), *GetName());
	}

	CleanupStaleActors();
}

void AUWBuildZone::CleanupStaleActors()
{
	ActorsInZone.RemoveAll([](const TWeakObjectPtr<AActor>& Weak)
	{
		return !Weak.IsValid();
	});
}

// ========================================================================
// Static Utility
// ========================================================================

AUWBuildZone* AUWBuildZone::FindZoneAtLocation(const UObject* WorldContextObject, FVector Location)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}

	UWorld* World = WorldContextObject->GetWorld();
	if (!World)
	{
		return nullptr;
	}

	AUWBuildZone* InnermostZone = nullptr;
	float SmallestVolume = TNumericLimits<float>::Max();

	for (TActorIterator<AUWBuildZone> It(World); It; ++It)
	{
		AUWBuildZone* Zone = *It;
		if (!Zone || !Zone->ZoneVolume)
		{
			continue;
		}

		if (Zone->IsPointInZone(Location))
		{
			// Pick the zone with the smallest volume (innermost)
			FVector Extent = Zone->ZoneVolume->GetScaledBoxExtent();
			float Volume = Extent.X * Extent.Y * Extent.Z * 8.0f; // box volume = (2*extent)^3 / simplification

			if (Volume < SmallestVolume)
			{
				SmallestVolume = Volume;
				InnermostZone = Zone;
			}
		}
	}

	return InnermostZone;
}

// ========================================================================
// Internal
// ========================================================================

FUniqueNetIdRepl AUWBuildZone::GetCallingPlayerID() const
{
	FUniqueNetIdRepl Result;

	// For zone actors, the "caller" is typically the first local player controller.
	// In a real multiplayer scenario, this would be the RPC caller which the engine
	// handles via the connection owning the RPC. On the server, we can get it from
	// the instigator or the first player controller if this is a listen server.
	if (APawn* PawnInstigator = GetInstigator())
	{
		if (APlayerController* PC = Cast<APlayerController>(PawnInstigator->GetController()))
		{
			if (APlayerState* PS = PC->PlayerState)
			{
				Result = PS->GetUniqueId();
			}
		}
	}

	return Result;
}
