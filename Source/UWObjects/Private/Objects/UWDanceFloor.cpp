// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWDanceFloor.h"
#include "Objects/UWMusicPlayer.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWDanceFloor::AUWDanceFloor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.0f; // Every frame for smooth light pulsing
	bReplicates = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	FloorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FloorMesh"));
	FloorMesh->SetupAttachment(SceneRoot);
	FloorMesh->SetCollisionProfileName(TEXT("BlockAll"));

	DanceVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("DanceVolume"));
	DanceVolume->SetupAttachment(SceneRoot);
	DanceVolume->SetBoxExtent(FVector(300.0f, 300.0f, 150.0f));
	DanceVolume->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	DanceVolume->SetGenerateOverlapEvents(true);

	FloorLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FloorLight"));
	FloorLight->SetupAttachment(SceneRoot);
	FloorLight->SetRelativeLocation(FVector(0.0f, 0.0f, 200.0f));
	FloorLight->SetIntensity(5000.0f);
	FloorLight->SetAttenuationRadius(600.0f);
}

void AUWDanceFloor::BeginPlay()
{
	Super::BeginPlay();

	// Apply initial light color
	FloorLight->SetLightColor(LightColor);
	BaseLightIntensity = FloorLight->Intensity;

	// Set initial active state
	bIsActive = bAutoActivate;

	// Bind overlap events
	DanceVolume->OnComponentBeginOverlap.AddDynamic(this, &AUWDanceFloor::OnDanceVolumeBeginOverlap);
	DanceVolume->OnComponentEndOverlap.AddDynamic(this, &AUWDanceFloor::OnDanceVolumeEndOverlap);

	// Disable tick if not active
	SetActorTickEnabled(bIsActive);
}

void AUWDanceFloor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bIsActive)
	{
		return;
	}

	// Clean up stale weak pointers
	CleanupStaleDancers();

	// Determine pulse speed multiplier
	float EffectivePulseSpeed = LightPulseSpeed;

	// If syncing to music, only pulse when music is playing
	if (bSyncToMusic)
	{
		if (!IsNearestMusicPlayerPlaying())
		{
			// Music not playing: dim the light, don't pulse
			FloorLight->SetIntensity(BaseLightIntensity * 0.3f);
			return;
		}
	}

	// Pulse the light using a sine wave
	PulseAccumulator += DeltaTime * EffectivePulseSpeed * 2.0f * PI;

	// Keep accumulator from growing unbounded
	if (PulseAccumulator > 2.0f * PI * 1000.0f)
	{
		PulseAccumulator = FMath::Fmod(PulseAccumulator, 2.0f * PI);
	}

	// Sine wave oscillates between 0 and 1, mapped to 0.3 - 1.0 intensity range
	const float SineValue = (FMath::Sin(PulseAccumulator) + 1.0f) * 0.5f;
	const float IntensityMultiplier = 0.3f + SineValue * 0.7f;
	FloorLight->SetIntensity(BaseLightIntensity * IntensityMultiplier);
}

void AUWDanceFloor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWDanceFloor, bIsActive);
}

void AUWDanceFloor::OnRep_IsActive()
{
	SetActorTickEnabled(bIsActive);
	if (!bIsActive)
	{
		FloorLight->SetIntensity(BaseLightIntensity * 0.1f);
	}
}

void AUWDanceFloor::Activate()
{
	if (bIsActive)
	{
		return;
	}

	bIsActive = true;
	SetActorTickEnabled(true);
	FloorLight->SetLightColor(LightColor);

	UE_LOG(LogUWObjects, Verbose, TEXT("DanceFloor %s: Activated."), *GetName());
}

void AUWDanceFloor::Deactivate()
{
	if (!bIsActive)
	{
		return;
	}

	bIsActive = false;
	SetActorTickEnabled(false);
	FloorLight->SetIntensity(BaseLightIntensity * 0.1f);

	UE_LOG(LogUWObjects, Verbose, TEXT("DanceFloor %s: Deactivated."), *GetName());
}

int32 AUWDanceFloor::GetDancerCount() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<APawn>& Dancer : CurrentDancers)
	{
		if (Dancer.IsValid())
		{
			++Count;
		}
	}
	return Count;
}

void AUWDanceFloor::OnDanceVolumeBeginOverlap(
	UPrimitiveComponent* OverlappedComp,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	APawn* Pawn = Cast<APawn>(OtherActor);
	if (!Pawn || !bIsActive)
	{
		return;
	}

	AddDancer(Pawn);
}

void AUWDanceFloor::OnDanceVolumeEndOverlap(
	UPrimitiveComponent* OverlappedComp,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex)
{
	APawn* Pawn = Cast<APawn>(OtherActor);
	if (!Pawn)
	{
		return;
	}

	RemoveDancer(Pawn);
}

void AUWDanceFloor::AddDancer(APawn* Pawn)
{
	// Check if already in the list
	for (const TWeakObjectPtr<APawn>& Existing : CurrentDancers)
	{
		if (Existing.Get() == Pawn)
		{
			return;
		}
	}

	CurrentDancers.Add(TWeakObjectPtr<APawn>(Pawn));

	// Pick and log which dance animation tag would be sent
	const FGameplayTag DanceTag = PickDanceAnimation();
	if (DanceTag.IsValid())
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("DanceFloor %s: Pawn %s joined, dance tag: %s"),
			*GetName(), *Pawn->GetName(), *DanceTag.ToString());
	}

	OnDancerJoined.Broadcast(Pawn);
	K2_OnDancerJoined(Pawn);
}

void AUWDanceFloor::RemoveDancer(APawn* Pawn)
{
	for (int32 i = CurrentDancers.Num() - 1; i >= 0; --i)
	{
		if (CurrentDancers[i].Get() == Pawn)
		{
			CurrentDancers.RemoveAt(i);

			OnDancerLeft.Broadcast(Pawn);
			K2_OnDancerLeft(Pawn);

			UE_LOG(LogUWObjects, Verbose, TEXT("DanceFloor %s: Pawn %s left."),
				*GetName(), *Pawn->GetName());
			return;
		}
	}
}

void AUWDanceFloor::CleanupStaleDancers()
{
	for (int32 i = CurrentDancers.Num() - 1; i >= 0; --i)
	{
		if (!CurrentDancers[i].IsValid())
		{
			CurrentDancers.RemoveAt(i);
		}
	}
}

bool AUWDanceFloor::IsNearestMusicPlayerPlaying() const
{
	// Find the nearest AUWMusicPlayer in the world
	TArray<AActor*> MusicPlayers;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AUWMusicPlayer::StaticClass(), MusicPlayers);

	if (MusicPlayers.Num() == 0)
	{
		return false;
	}

	const FVector MyLocation = GetActorLocation();
	float ClosestDistSq = TNumericLimits<float>::Max();
	AUWMusicPlayer* NearestPlayer = nullptr;

	for (AActor* Actor : MusicPlayers)
	{
		const float DistSq = FVector::DistSquared(MyLocation, Actor->GetActorLocation());
		if (DistSq < ClosestDistSq)
		{
			ClosestDistSq = DistSq;
			NearestPlayer = Cast<AUWMusicPlayer>(Actor);
		}
	}

	return NearestPlayer && NearestPlayer->IsPlaying();
}

FGameplayTag AUWDanceFloor::PickDanceAnimation() const
{
	if (DanceAnimations.Num() == 0)
	{
		return FGameplayTag();
	}

	if (bRandomDance)
	{
		const int32 Index = FMath::RandRange(0, DanceAnimations.Num() - 1);
		return DanceAnimations[Index];
	}

	// Sequential: just return the first one
	return DanceAnimations[0];
}
