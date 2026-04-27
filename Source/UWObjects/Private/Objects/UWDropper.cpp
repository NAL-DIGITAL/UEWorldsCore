// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWDropper.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "GameFramework/MovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

AUWDropper::AUWDropper()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	NetworkOptimizationComponent = CreateDefaultSubobject<UUWNetworkOptimizationComponent>(TEXT("NetworkOptimization"));
	NetworkOptimizationComponent->NetworkPreset = EUWNetworkPreset::LowFrequency;

	DropperRoot = CreateDefaultSubobject<USceneComponent>(TEXT("DropperRoot"));
	RootComponent = DropperRoot;

	DropperMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DropperMesh"));
	DropperMesh->SetupAttachment(DropperRoot);
	DropperMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	SpawnPoint = CreateDefaultSubobject<USceneComponent>(TEXT("SpawnPoint"));
	SpawnPoint->SetupAttachment(DropperRoot);
	SpawnPoint->SetRelativeLocation(FVector(0.f, 0.f, 50.f));
}

void AUWDropper::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority() && bAutoStart)
	{
		StartDropping();
	}
}

void AUWDropper::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority())
	{
		StopDropping();
	}

	if (ClassLoadHandle.IsValid())
	{
		ClassLoadHandle->CancelHandle();
		ClassLoadHandle.Reset();
	}

	Super::EndPlay(EndPlayReason);
}

void AUWDropper::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWDropper, bIsActive);
	DOREPLIFETIME(AUWDropper, DropCount);
}

void AUWDropper::StartDropping()
{
	if (!HasAuthority() || bIsActive)
	{
		return;
	}

	bIsActive = true;
	OnRep_IsActive();

	if (UWorld* World = GetWorld())
	{
		const float Interval = FMath::Max(DropInterval, 0.05f);
		World->GetTimerManager().SetTimer(
			DropTimerHandle,
			this,
			&AUWDropper::SpawnDrop,
			Interval,
			true,
			Interval);
	}
}

void AUWDropper::StopDropping()
{
	if (!HasAuthority() || !bIsActive)
	{
		return;
	}

	bIsActive = false;
	OnRep_IsActive();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DropTimerHandle);
	}
}

void AUWDropper::OnRep_IsActive()
{
	// Subclasses may override to drive VFX / animation. No-op default.
}

void AUWDropper::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (!HasAuthority())
	{
		return;
	}

	// Toggle on any incoming signal.
	if (bIsActive)
	{
		StopDropping();
	}
	else
	{
		StartDropping();
	}
}

UClass* AUWDropper::ResolveDropClass()
{
	if (DropClassPath.IsNull())
	{
		return nullptr;
	}

	if (UClass* Loaded = DropClassPath.Get())
	{
		return Loaded;
	}

	// Kick off async load if not already pending.
	if (!ClassLoadHandle.IsValid() || !ClassLoadHandle->IsActive())
	{
		FStreamableManager& Streamable = UAssetManager::GetStreamableManager();
		ClassLoadHandle = Streamable.RequestAsyncLoad(DropClassPath.ToSoftObjectPath());
	}

	return nullptr;
}

void AUWDropper::SpawnDrop()
{
	if (!HasAuthority() || !bIsActive)
	{
		return;
	}

	UClass* DropClass = ResolveDropClass();
	if (!DropClass)
	{
		// Class not yet loaded; wait for next tick.
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const FVector SpawnLoc = SpawnPoint
		? SpawnPoint->GetComponentLocation()
		: GetActorLocation() + GetActorUpVector() * SpawnHeightOffset;

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	Params.Owner = this;

	AActor* Spawned = World->SpawnActor<AActor>(DropClass, SpawnLoc, GetActorRotation(), Params);
	if (!Spawned)
	{
		return;
	}

	// Apply initial velocity for physics objects.
	if (!InitialDropVelocity.IsNearlyZero())
	{
		if (UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(Spawned->GetRootComponent()))
		{
			if (Prim->IsSimulatingPhysics())
			{
				Prim->SetPhysicsLinearVelocity(InitialDropVelocity);
			}
		}
		else if (UMovementComponent* MoveComp = Spawned->FindComponentByClass<UMovementComponent>())
		{
			MoveComp->Velocity = InitialDropVelocity;
		}
	}

	++DropCount;

	OnDropSpawned.Broadcast(this, Spawned);

	// Emit signal to connected primitives (collectors, counters, etc.).
	FUWSignalPayload Payload;
	Payload.Value = DropValue;
	Payload.Location = SpawnLoc;
	Payload.RelatedActor = Spawned;
	SendSignal(TEXT("OnDrop"), Payload);
}

// ========== IUWOfflineTickable ==========

void AUWDropper::FastForward_Implementation(float ElapsedSeconds)
{
	if (!HasAuthority() || !bIsActive || DropInterval <= 0.f)
	{
		return;
	}

	const int32 Burst = FMath::Min(
		FMath::FloorToInt(ElapsedSeconds / DropInterval),
		MaxBufferedDrops);

	for (int32 i = 0; i < Burst; ++i)
	{
		SpawnDrop();
	}
}
