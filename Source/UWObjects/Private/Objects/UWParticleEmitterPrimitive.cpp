// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWParticleEmitterPrimitive.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UWObjects.h"

AUWParticleEmitterPrimitive::AUWParticleEmitterPrimitive()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	NiagaraComponent = CreateDefaultSubobject<UNiagaraComponent>(TEXT("NiagaraComponent"));
	NiagaraComponent->SetupAttachment(Root);
	NiagaraComponent->bAutoActivate = false;
}

void AUWParticleEmitterPrimitive::BeginPlay()
{
	Super::BeginPlay();

	ConfigureNiagaraComponent();

	if (bAutoActivate)
	{
		ActivateEmitter();
	}
}

void AUWParticleEmitterPrimitive::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWParticleEmitterPrimitive, bIsEmitterActive);
}

void AUWParticleEmitterPrimitive::OnRep_IsEmitterActive()
{
	if (bIsEmitterActive)
	{
		ConfigureNiagaraComponent();
		NiagaraComponent->Activate(true);
		K2_OnEmitterActivated();
	}
	else
	{
		NiagaraComponent->Deactivate();
		K2_OnEmitterDeactivated();
	}
}

void AUWParticleEmitterPrimitive::ConfigureNiagaraComponent()
{
	if (!NiagaraComponent)
	{
		return;
	}

	if (NiagaraSystemAsset)
	{
		NiagaraComponent->SetAsset(NiagaraSystemAsset);
	}

	NiagaraComponent->SetRelativeScale3D(FVector(EmitterScale));

	// Looping is typically controlled by the Niagara system itself
	// but we can force-deactivate after LifetimeOverride
}

void AUWParticleEmitterPrimitive::ActivateEmitter()
{
	if (bIsEmitterActive)
	{
		return;
	}

	if (!NiagaraSystemAsset)
	{
		UE_LOG(LogUWObjects, Warning, TEXT("ParticleEmitter %s: No Niagara system set"), *GetName());
		return;
	}

	bIsEmitterActive = true;

	ConfigureNiagaraComponent();
	NiagaraComponent->Activate(true);

	OnEmitterStateChanged.Broadcast(this, true);
	K2_OnEmitterActivated();

	// Send activated signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("Activated"));
	Payload.bBoolValue = true;
	Payload.RelatedActor = this;
	SendSignal(FName(TEXT("Activated")), Payload);

	// Set lifetime timer if override is specified
	if (LifetimeOverride > 0.0f && !bLoop && GetWorld())
	{
		GetWorld()->GetTimerManager().SetTimer(
			LifetimeTimerHandle,
			this,
			&AUWParticleEmitterPrimitive::DeactivateEmitter,
			LifetimeOverride,
			false
		);
	}

	UE_LOG(LogUWObjects, Verbose, TEXT("ParticleEmitter %s: Activated"), *GetName());
}

void AUWParticleEmitterPrimitive::DeactivateEmitter()
{
	if (!bIsEmitterActive)
	{
		return;
	}

	bIsEmitterActive = false;

	if (NiagaraComponent)
	{
		NiagaraComponent->Deactivate();
	}

	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(LifetimeTimerHandle);
	}

	OnEmitterStateChanged.Broadcast(this, false);
	K2_OnEmitterDeactivated();

	// Send deactivated signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("Deactivated"));
	Payload.bBoolValue = false;
	Payload.RelatedActor = this;
	SendSignal(FName(TEXT("Deactivated")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("ParticleEmitter %s: Deactivated"), *GetName());
}

void AUWParticleEmitterPrimitive::ToggleEmitter()
{
	if (bIsEmitterActive)
	{
		DeactivateEmitter();
	}
	else
	{
		ActivateEmitter();
	}
}

void AUWParticleEmitterPrimitive::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Activate")))
	{
		ActivateEmitter();
	}
	else if (SignalName == FName(TEXT("Deactivate")))
	{
		DeactivateEmitter();
	}
	else if (SignalName == FName(TEXT("Toggle")))
	{
		ToggleEmitter();
	}
}

void AUWParticleEmitterPrimitive::Reset()
{
	Super::Reset();

	DeactivateEmitter();

	if (bAutoActivate)
	{
		ActivateEmitter();
	}
}
