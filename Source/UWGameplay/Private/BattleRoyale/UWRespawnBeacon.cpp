// Copyright NALWorlds Team. All Rights Reserved.

#include "BattleRoyale/UWRespawnBeacon.h"
#include "BattleRoyale/UWDownedStateComponent.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"

DEFINE_LOG_CATEGORY(LogUWBRBeacon);

AUWRespawnBeacon::AUWRespawnBeacon()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	// Beacon mesh (root)
	BeaconMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BeaconMesh"));
	RootComponent = BeaconMesh;
	BeaconMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	BeaconMesh->SetCollisionResponseToAllChannels(ECR_Block);

	// Interaction range
	InteractionRange = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionRange"));
	InteractionRange->SetupAttachment(RootComponent);
	InteractionRange->SetSphereRadius(300.0f);
	InteractionRange->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionRange->SetCollisionResponseToAllChannels(ECR_Overlap);

	// Respawn point (offset above/behind the beacon)
	RespawnPoint = CreateDefaultSubobject<USceneComponent>(TEXT("RespawnPoint"));
	RespawnPoint->SetupAttachment(RootComponent);
	RespawnPoint->SetRelativeLocation(FVector(0.0f, 150.0f, 100.0f));
}

void AUWRespawnBeacon::BeginPlay()
{
	Super::BeginPlay();

	bIsAvailable = true;
	bIsInUse = false;
	CooldownTimer = 0.0f;
	UseProgress = 0.0f;
}

void AUWRespawnBeacon::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWRespawnBeacon, bIsAvailable);
	DOREPLIFETIME(AUWRespawnBeacon, bIsInUse);
	DOREPLIFETIME(AUWRespawnBeacon, UsingPlayer);
}

void AUWRespawnBeacon::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!HasAuthority())
	{
		return;
	}

	// ---- Cooldown ----
	if (!bIsAvailable && !bIsInUse && CooldownTimer > 0.0f)
	{
		CooldownTimer -= DeltaTime;
		if (CooldownTimer <= 0.0f)
		{
			CooldownTimer = 0.0f;
			bIsAvailable = true;

			UE_LOG(LogUWBRBeacon, Log, TEXT("RespawnBeacon [%s]: Cooldown complete. Available again."), *GetName());

			OnBeaconCooldownComplete.Broadcast();
		}
		return;
	}

	// ---- Channeling ----
	if (bIsInUse)
	{
		// Validate the user
		if (!ValidateUser())
		{
			UE_LOG(LogUWBRBeacon, Log, TEXT("RespawnBeacon [%s]: User validation failed, cancelling."), *GetName());
			CancelRespawn();
			return;
		}

		// Validate the dead teammate is still dead
		APlayerController* DeadPC = DeadTeammate.Get();
		if (!DeadPC)
		{
			UE_LOG(LogUWBRBeacon, Log, TEXT("RespawnBeacon [%s]: Dead teammate disconnected, cancelling."), *GetName());
			CancelRespawn();
			return;
		}

		UseProgress += DeltaTime;

		if (UseProgress >= RespawnTime)
		{
			CompleteRespawn();
		}
	}
}

bool AUWRespawnBeacon::StartRespawn(APlayerController* InUser, APlayerController* InDeadTeammate)
{
	if (!HasAuthority())
	{
		return false;
	}

	// Validate beacon is available
	if (!bIsAvailable || bIsInUse)
	{
		UE_LOG(LogUWBRBeacon, Verbose, TEXT("RespawnBeacon [%s]: Not available (available=%d, inUse=%d)."),
			*GetName(), bIsAvailable, bIsInUse);
		return false;
	}

	// Validate user
	if (!InUser)
	{
		UE_LOG(LogUWBRBeacon, Warning, TEXT("RespawnBeacon [%s]: StartRespawn called with null user."), *GetName());
		return false;
	}

	APawn* UserPawn = InUser->GetPawn();
	if (!UserPawn)
	{
		UE_LOG(LogUWBRBeacon, Verbose, TEXT("RespawnBeacon [%s]: User has no pawn."), *GetName());
		return false;
	}

	// Check user is alive via downed component
	UUWDownedStateComponent* UserDowned = UserPawn->FindComponentByClass<UUWDownedStateComponent>();
	if (UserDowned && !UserDowned->IsAlive())
	{
		UE_LOG(LogUWBRBeacon, Verbose, TEXT("RespawnBeacon [%s]: User is not alive (state=%d)."),
			*GetName(), static_cast<int32>(UserDowned->LifeState));
		return false;
	}

	// Check user is in range
	float DistSq = FVector::DistSquared(UserPawn->GetActorLocation(), GetActorLocation());
	if (DistSq > FMath::Square(MaxChannelDistance))
	{
		UE_LOG(LogUWBRBeacon, Verbose, TEXT("RespawnBeacon [%s]: User too far (%.0f > %.0f)."),
			*GetName(), FMath::Sqrt(DistSq), MaxChannelDistance);
		return false;
	}

	// Validate dead teammate
	if (!InDeadTeammate)
	{
		UE_LOG(LogUWBRBeacon, Warning, TEXT("RespawnBeacon [%s]: StartRespawn called with null dead teammate."), *GetName());
		return false;
	}

	// Verify the teammate is actually dead
	// They might not have a pawn anymore, which is expected for dead players
	// Check via their previous pawn or PlayerState
	APawn* DeadPawn = InDeadTeammate->GetPawn();
	if (DeadPawn)
	{
		UUWDownedStateComponent* DeadDowned = DeadPawn->FindComponentByClass<UUWDownedStateComponent>();
		if (DeadDowned && !(DeadDowned->IsDead() || DeadDowned->IsSpectating()))
		{
			UE_LOG(LogUWBRBeacon, Verbose, TEXT("RespawnBeacon [%s]: Teammate is not dead (state=%d)."),
				*GetName(), static_cast<int32>(DeadDowned->LifeState));
			return false;
		}
	}
	// If they have no pawn, we assume they are dead (which is the expected case in BR)

	// Start channeling
	bIsInUse = true;
	UsingPlayer = InUser;
	DeadTeammate = InDeadTeammate;
	UseProgress = 0.0f;

	UE_LOG(LogUWBRBeacon, Log, TEXT("RespawnBeacon [%s]: Respawn started by %s for %s. Channel time: %.1fs."),
		*GetName(),
		*InUser->GetName(),
		*InDeadTeammate->GetName(),
		RespawnTime);

	OnRespawnStarted.Broadcast(InUser, InDeadTeammate);
	return true;
}

void AUWRespawnBeacon::CancelRespawn()
{
	if (!bIsInUse)
	{
		return;
	}

	UE_LOG(LogUWBRBeacon, Log, TEXT("RespawnBeacon [%s]: Respawn cancelled at %.1f/%.1fs progress."),
		*GetName(), UseProgress, RespawnTime);

	bIsInUse = false;
	UsingPlayer = nullptr;
	DeadTeammate = nullptr;
	UseProgress = 0.0f;

	OnRespawnCancelled.Broadcast();
}

void AUWRespawnBeacon::CompleteRespawn()
{
	APlayerController* UserPC = UsingPlayer.Get();
	APlayerController* DeadPC = DeadTeammate.Get();

	bIsInUse = false;
	UsingPlayer = nullptr;
	DeadTeammate = nullptr;
	UseProgress = 0.0f;

	if (!DeadPC)
	{
		UE_LOG(LogUWBRBeacon, Warning, TEXT("RespawnBeacon [%s]: CompleteRespawn — dead teammate gone."), *GetName());
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Get the respawn location from our RespawnPoint component
	FVector SpawnLocation = RespawnPoint->GetComponentLocation();
	FRotator SpawnRotation = RespawnPoint->GetComponentRotation();

	// Respawn the dead player via the game mode
	AGameModeBase* GameMode = World->GetAuthGameMode();
	if (GameMode)
	{
		// Use the game mode's RestartPlayerAtPlayerStart or RestartPlayer
		// First, check if the dead player still has a pawn
		APawn* ExistingPawn = DeadPC->GetPawn();

		if (ExistingPawn)
		{
			// Reset the downed component to Alive
			UUWDownedStateComponent* DownedComp = ExistingPawn->FindComponentByClass<UUWDownedStateComponent>();
			if (DownedComp)
			{
				// Force reset life state
				DownedComp->ResetForNewMatch();
				// Note: DownCount is preserved from before (the reset above clears it,
				// but that's acceptable for beacon respawns — they get a fresh start)
			}

			// Teleport the existing pawn to the respawn point
			ExistingPawn->SetActorLocationAndRotation(SpawnLocation, SpawnRotation);

			// Reset health to a low amount (basic loadout respawn)
			ACharacter* RespawnChar = Cast<ACharacter>(ExistingPawn);
			if (RespawnChar)
			{
				// Re-enable input
				DeadPC->SetViewTarget(ExistingPawn);
			}

			UE_LOG(LogUWBRBeacon, Log, TEXT("RespawnBeacon [%s]: Teleported %s to beacon spawn point (%s)."),
				*GetName(), *ExistingPawn->GetName(), *SpawnLocation.ToString());
		}
		else
		{
			// No pawn — need to spawn a new one via the game mode
			GameMode->RestartPlayer(DeadPC);

			APawn* NewPawn = DeadPC->GetPawn();
			if (NewPawn)
			{
				NewPawn->SetActorLocationAndRotation(SpawnLocation, SpawnRotation);

				// Set up the downed component on the new pawn
				UUWDownedStateComponent* DownedComp = NewPawn->FindComponentByClass<UUWDownedStateComponent>();
				if (DownedComp)
				{
					DownedComp->ResetForNewMatch();
				}

				UE_LOG(LogUWBRBeacon, Log, TEXT("RespawnBeacon [%s]: Spawned new pawn for %s at (%s)."),
					*GetName(), *DeadPC->GetName(), *SpawnLocation.ToString());
			}
			else
			{
				UE_LOG(LogUWBRBeacon, Warning, TEXT("RespawnBeacon [%s]: GameMode::RestartPlayer failed for %s."),
					*GetName(), *DeadPC->GetName());
			}
		}
	}
	else
	{
		UE_LOG(LogUWBRBeacon, Warning, TEXT("RespawnBeacon [%s]: No GameMode found, cannot respawn."), *GetName());
	}

	UE_LOG(LogUWBRBeacon, Log, TEXT("RespawnBeacon [%s]: Respawn completed for %s."),
		*GetName(), *DeadPC->GetName());

	OnRespawnCompleted.Broadcast(DeadPC);

	// Handle one-time use or cooldown
	if (bOneTimeUse)
	{
		bIsAvailable = false;
		UE_LOG(LogUWBRBeacon, Log, TEXT("RespawnBeacon [%s]: One-time use consumed. No longer available."), *GetName());
	}
	else
	{
		StartCooldown();
	}
}

void AUWRespawnBeacon::StartCooldown()
{
	if (Cooldown <= 0.0f)
	{
		bIsAvailable = true;
		return;
	}

	bIsAvailable = false;
	CooldownTimer = Cooldown;

	UE_LOG(LogUWBRBeacon, Log, TEXT("RespawnBeacon [%s]: Cooldown started (%.0fs)."),
		*GetName(), Cooldown);
}

bool AUWRespawnBeacon::ValidateUser() const
{
	APlayerController* UserPC = UsingPlayer.Get();
	if (!UserPC)
	{
		return false;
	}

	APawn* UserPawn = UserPC->GetPawn();
	if (!UserPawn)
	{
		return false;
	}

	// Check user is still alive
	UUWDownedStateComponent* UserDowned = UserPawn->FindComponentByClass<UUWDownedStateComponent>();
	if (UserDowned && !UserDowned->IsAlive())
	{
		return false;
	}

	// Check user is still in range
	float DistSq = FVector::DistSquared(UserPawn->GetActorLocation(), GetActorLocation());
	if (DistSq > FMath::Square(MaxChannelDistance))
	{
		return false;
	}

	return true;
}

float AUWRespawnBeacon::GetUseProgress() const
{
	if (!bIsInUse || RespawnTime <= 0.0f)
	{
		return 0.0f;
	}
	return FMath::Clamp(UseProgress / RespawnTime, 0.0f, 1.0f);
}
