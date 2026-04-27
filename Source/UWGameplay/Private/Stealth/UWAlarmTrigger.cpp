// Copyright NALWorlds Team. All Rights Reserved.

#include "Stealth/UWAlarmTrigger.h"
#include "Components/StaticMeshComponent.h"
#include "Components/AudioComponent.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "UWGameplay.h"

AUWAlarmTrigger::AUWAlarmTrigger()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	AlarmMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AlarmMesh"));
	AlarmMesh->SetupAttachment(Root);
	AlarmMesh->SetCollisionProfileName(TEXT("BlockAll"));

	AlarmAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("AlarmAudio"));
	AlarmAudio->SetupAttachment(Root);
	AlarmAudio->bAutoActivate = false;
	AlarmAudio->bIsUISound = false;
}

void AUWAlarmTrigger::BeginPlay()
{
	Super::BeginPlay();
}

void AUWAlarmTrigger::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWAlarmTrigger, bIsAlarming);
	DOREPLIFETIME(AUWAlarmTrigger, AlarmEndTime);
}

float AUWAlarmTrigger::GetRemainingAlarmTime() const
{
	if (!bIsAlarming || !GetWorld())
	{
		return 0.0f;
	}

	return FMath::Max(0.0f, AlarmEndTime - GetWorld()->GetTimeSeconds());
}

void AUWAlarmTrigger::TriggerAlarm(AActor* Trigger)
{
	if (!HasAuthority())
	{
		return;
	}

	if (IsDisabled() || !IsActive())
	{
		return;
	}

	// If already alarming, extend the duration
	if (bIsAlarming)
	{
		AlarmEndTime = GetWorld()->GetTimeSeconds() + AlarmDuration;
		GetWorldTimerManager().ClearTimer(AlarmTimerHandle);
		GetWorldTimerManager().SetTimer(AlarmTimerHandle, this,
			&AUWAlarmTrigger::OnAlarmExpired, AlarmDuration, false);
		return;
	}

	bIsAlarming = true;
	AlarmEndTime = GetWorld()->GetTimeSeconds() + AlarmDuration;

	// Set timer for auto-deactivation
	GetWorldTimerManager().SetTimer(AlarmTimerHandle, this,
		&AUWAlarmTrigger::OnAlarmExpired, AlarmDuration, false);

	StartAlarmEffects();
	AlertNearbyAI(Trigger);

	OnAlarmActivated.Broadcast(this);
	K2_OnAlarmActivated();

	// Send signal to connected primitives
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("AlarmActivated"));
	Payload.bBoolValue = true;
	Payload.Value = AlarmDuration;
	Payload.RelatedActor = Trigger;
	if (AlertTag.IsValid())
	{
		Payload.Tags.AddTag(AlertTag);
	}
	SendSignal(FName(TEXT("AlarmActivated")), Payload);

	UE_LOG(LogUWGameplay, Verbose, TEXT("AlarmTrigger %s: Alarm activated for %.1fs (trigger: %s)"),
		*GetName(), AlarmDuration, Trigger ? *Trigger->GetName() : TEXT("NULL"));
}

void AUWAlarmTrigger::SilenceAlarm()
{
	if (!HasAuthority())
	{
		return;
	}

	if (!bIsAlarming)
	{
		return;
	}

	bIsAlarming = false;
	AlarmEndTime = 0.0f;

	GetWorldTimerManager().ClearTimer(AlarmTimerHandle);

	StopAlarmEffects();

	OnAlarmDeactivated.Broadcast(this);
	K2_OnAlarmDeactivated();

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("AlarmDeactivated"));
	Payload.bBoolValue = false;
	SendSignal(FName(TEXT("AlarmDeactivated")), Payload);

	UE_LOG(LogUWGameplay, Verbose, TEXT("AlarmTrigger %s: Alarm silenced"), *GetName());
}

void AUWAlarmTrigger::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Trigger")) ||
		SignalName == FName(TEXT("PlayerDetected")) ||
		SignalName == FName(TEXT("BeamBroken")))
	{
		TriggerAlarm(Payload.RelatedActor);
	}
	else if (SignalName == FName(TEXT("Silence")) || SignalName == FName(TEXT("Disable")))
	{
		SilenceAlarm();
	}
}

void AUWAlarmTrigger::Reset()
{
	Super::Reset();

	SilenceAlarm();
}

void AUWAlarmTrigger::OnRep_bIsAlarming()
{
	if (bIsAlarming)
	{
		StartAlarmEffects();
	}
	else
	{
		StopAlarmEffects();
	}
}

void AUWAlarmTrigger::OnAlarmExpired()
{
	SilenceAlarm();
}

void AUWAlarmTrigger::AlertNearbyAI(AActor* TriggerActor)
{
	if (!GetWorld())
	{
		return;
	}

	// Find all AI-controlled pawns within the alert radius
	TArray<AActor*> FoundActors;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), ACharacter::StaticClass(), FoundActors);

	const FVector AlarmLocation = GetActorLocation();
	const float AlertRadiusSq = FMath::Square(AlertRadius);

	for (AActor* Actor : FoundActors)
	{
		if (!IsValid(Actor))
		{
			continue;
		}

		ACharacter* Character = Cast<ACharacter>(Actor);
		if (!Character)
		{
			continue;
		}

		// Skip player-controlled characters
		if (Character->IsPlayerControlled())
		{
			continue;
		}

		const float DistSq = FVector::DistSquared(AlarmLocation, Character->GetActorLocation());
		if (DistSq > AlertRadiusSq)
		{
			continue;
		}

		// Notify the AI via the signal bus
		// AI agents should listen for the "AlarmAlert" signal
		FUWSignalPayload AlertPayload;
		AlertPayload.SignalName = FName(TEXT("AlarmAlert"));
		AlertPayload.bBoolValue = true;
		AlertPayload.Location = AlarmLocation;
		AlertPayload.RelatedActor = TriggerActor;
		if (AlertTag.IsValid())
		{
			AlertPayload.Tags.AddTag(AlertTag);
		}

		// Send to each AI as a direct signal if they are UWPrimitive-based
		if (AUWPrimitive* AIPrimitive = Cast<AUWPrimitive>(static_cast<AActor*>(Character)))
		{
			AIPrimitive->ReceiveSignal(this, FName(TEXT("AlarmAlert")), AlertPayload);
		}
	}

	UE_LOG(LogUWGameplay, Verbose, TEXT("AlarmTrigger %s: Alerted AI agents within %.0f units"),
		*GetName(), AlertRadius);
}

void AUWAlarmTrigger::StartAlarmEffects()
{
	if (AlarmAudio && !AlarmAudio->IsPlaying())
	{
		AlarmAudio->Play();
	}
}

void AUWAlarmTrigger::StopAlarmEffects()
{
	if (AlarmAudio && AlarmAudio->IsPlaying())
	{
		AlarmAudio->Stop();
	}
}
