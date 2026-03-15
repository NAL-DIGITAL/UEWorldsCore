// Copyright NALWorlds Team. All Rights Reserved.

#include "UWRemoteControlSubsystem.h"
#include "UWRemoteObserverPawn.h"
#include "UWRemoteControlComponent.h"
#include "UWRemoteControlRoutes.h"
#include "Creator/UWEditorHttpServer.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

bool UUWRemoteControlSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return true;
}

void UUWRemoteControlSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Create routes
	Routes = MakeUnique<FUWRemoteControlRoutes>(this);

	// Register routes with HTTP server
	UUWEditorHttpServer* HttpServer = GetGameInstance()->GetSubsystem<UUWEditorHttpServer>();
	if (HttpServer && HttpServer->IsRunning())
	{
		if (HttpServer->RegisterRouteProvider(Routes.Get()))
		{
			bRoutesRegistered = true;
			UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: Routes registered with HTTP server"));
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("UWRemoteControl: Failed to register routes"));
		}
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("UWRemoteControl: HTTP server not running — routes will be registered when server starts"));
		// The routes can be registered later when the server is started.
		// For now we defer registration by checking periodically.
	}

	// Defer player component attachment — pawn may not exist yet
	UWorld* World = GetGameWorld();
	if (World)
	{
		World->GetTimerManager().SetTimer(
			PlayerAttachTimerHandle,
			FTimerDelegate::CreateUObject(this, &UUWRemoteControlSubsystem::TryAttachPlayerDeferred),
			1.0f, // Check every second
			true,  // Looping
			2.0f   // Initial delay
		);
	}

	UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: Subsystem initialized"));
}

void UUWRemoteControlSubsystem::Deinitialize()
{
	// Clear timer
	UWorld* World = GetGameWorld();
	if (World)
	{
		World->GetTimerManager().ClearTimer(PlayerAttachTimerHandle);
	}

	// Unregister routes
	UUWEditorHttpServer* HttpServer = GetGameInstance()->GetSubsystem<UUWEditorHttpServer>();
	if (HttpServer && Routes.IsValid())
	{
		HttpServer->UnregisterRouteProvider(Routes.Get());
		UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: Routes unregistered"));
	}

	// Destroy observer pawn
	DestroyObserver();

	// Remove player component
	if (PlayerComponent && !PlayerComponent->IsBeingDestroyed())
	{
		PlayerComponent->DestroyComponent();
		PlayerComponent = nullptr;
	}

	Routes.Reset();

	UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: Subsystem deinitialized"));
	Super::Deinitialize();
}

AUWRemoteObserverPawn* UUWRemoteControlSubsystem::SpawnObserver(const FVector& Location, const FRotator& Rotation)
{
	if (ObserverPawn)
	{
		UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: Observer already exists, repositioning"));
		ObserverPawn->SetActorLocationAndRotation(Location, Rotation);
		return ObserverPawn;
	}

	UWorld* World = GetGameWorld();
	if (!World)
	{
		UE_LOG(LogTemp, Error, TEXT("UWRemoteControl: No world to spawn observer in"));
		return nullptr;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.Name = FName(TEXT("UWRemoteObserver"));
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ObserverPawn = World->SpawnActor<AUWRemoteObserverPawn>(
		AUWRemoteObserverPawn::StaticClass(), Location, Rotation, SpawnParams);

	if (ObserverPawn)
	{
		UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: Observer spawned at (%.1f, %.1f, %.1f)"),
			Location.X, Location.Y, Location.Z);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("UWRemoteControl: Failed to spawn observer"));
	}

	return ObserverPawn;
}

void UUWRemoteControlSubsystem::DestroyObserver()
{
	if (ObserverPawn)
	{
		ObserverPawn->Destroy();
		ObserverPawn = nullptr;
		UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: Observer destroyed"));
	}
}

void UUWRemoteControlSubsystem::AttachToLocalPlayer()
{
	UWorld* World = GetGameWorld();
	if (!World)
	{
		return;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	if (!PC)
	{
		return;
	}

	APawn* Pawn = PC->GetPawn();
	if (!Pawn)
	{
		return;
	}

	// Check if already attached
	if (PlayerComponent && PlayerComponent->GetOwner() == Pawn)
	{
		return;
	}

	// Remove old component if pawn changed
	if (PlayerComponent && !PlayerComponent->IsBeingDestroyed())
	{
		PlayerComponent->DestroyComponent();
		PlayerComponent = nullptr;
	}

	PlayerComponent = NewObject<UUWRemoteControlComponent>(Pawn, TEXT("RemoteControl"));
	PlayerComponent->Mode = EUWRemoteControlMode::Player;
	PlayerComponent->RegisterComponent();

	UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: Attached to player pawn '%s'"), *Pawn->GetName());
}

UWorld* UUWRemoteControlSubsystem::GetGameWorld() const
{
	UGameInstance* GI = GetGameInstance();
	return GI ? GI->GetWorld() : nullptr;
}

void UUWRemoteControlSubsystem::TryAttachPlayerDeferred()
{
	UWorld* World = GetGameWorld();
	if (!World)
	{
		return;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	if (PC && PC->GetPawn())
	{
		AttachToLocalPlayer();

		// Also try registering routes if server started after us
		if (Routes.IsValid() && !bRoutesRegistered)
		{
			UUWEditorHttpServer* HttpServer = GetGameInstance()->GetSubsystem<UUWEditorHttpServer>();
			if (HttpServer && HttpServer->IsRunning())
			{
				if (HttpServer->RegisterRouteProvider(Routes.Get()))
				{
					bRoutesRegistered = true;
					UE_LOG(LogTemp, Log, TEXT("UWRemoteControl: Routes registered with HTTP server (deferred)"));
				}
			}
		}

		// Stop polling
		World->GetTimerManager().ClearTimer(PlayerAttachTimerHandle);
	}
}
