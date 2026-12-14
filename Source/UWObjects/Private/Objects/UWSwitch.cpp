// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWSwitch.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWSwitch::AUWSwitch()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	SwitchMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SwitchMesh"));
	SwitchMesh->SetupAttachment(Root);
	SwitchMesh->SetCollisionProfileName(TEXT("BlockAll"));

	InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionBox"));
	InteractionBox->SetupAttachment(Root);
	InteractionBox->SetBoxExtent(FVector(100.0f, 100.0f, 100.0f));
	InteractionBox->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	InteractionBox->SetGenerateOverlapEvents(true);
}

void AUWSwitch::BeginPlay()
{
	Super::BeginPlay();
}

void AUWSwitch::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWSwitch, bIsOn);
	DOREPLIFETIME(AUWSwitch, bHasBeenUsed);
}

void AUWSwitch::OnRep_IsOn()
{
	OnSwitched.Broadcast(this, bIsOn);
}

bool AUWSwitch::IsOnCooldown() const
{
	if (!GetWorld())
	{
		return false;
	}
	return (GetWorld()->GetTimeSeconds() - LastActivationTime) < Cooldown;
}

bool AUWSwitch::Toggle(AActor* InteractingActor)
{
	return SetState(!bIsOn, InteractingActor);
}

bool AUWSwitch::SetState(bool bNewOn, AActor* InteractingActor)
{
	if (IsDisabled())
	{
		return false;
	}

	if (!IsActive())
	{
		return false;
	}

	if (IsOnCooldown())
	{
		return false;
	}

	// OneShot: once used, cannot be used again
	if (SwitchType == EUWSwitchType::OneShot && bHasBeenUsed)
	{
		return false;
	}

	// No change
	if (bIsOn == bNewOn)
	{
		return false;
	}

	bIsOn = bNewOn;
	LastActivationTime = GetWorld()->GetTimeSeconds();

	if (SwitchType == EUWSwitchType::OneShot && bIsOn)
	{
		bHasBeenUsed = true;
	}

	BroadcastStateChange();

	UE_LOG(LogUWObjects, Verbose, TEXT("Switch %s: State set to %s by %s"),
		*GetName(),
		bIsOn ? TEXT("ON") : TEXT("OFF"),
		InteractingActor ? *InteractingActor->GetName() : TEXT("NULL"));

	return true;
}

void AUWSwitch::Release(AActor* InteractingActor)
{
	if (SwitchType != EUWSwitchType::Momentary)
	{
		return;
	}

	if (!bIsOn)
	{
		return;
	}

	bIsOn = false;
	BroadcastStateChange();
	K2_OnSwitchReleasedFX();

	UE_LOG(LogUWObjects, Verbose, TEXT("Switch %s: Released by %s"),
		*GetName(),
		InteractingActor ? *InteractingActor->GetName() : TEXT("NULL"));
}

void AUWSwitch::BroadcastStateChange()
{
	OnSwitched.Broadcast(this, bIsOn);
	K2_OnSwitched(bIsOn);
	K2_OnSwitchActivatedFX(bIsOn);

	// Send signal to connected primitives
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("Switched"));
	Payload.bBoolValue = bIsOn;
	Payload.Value = bIsOn ? 1.0f : 0.0f;
	Payload.RelatedActor = this;
	SendSignal(FName(TEXT("Switched")), Payload);
}

bool AUWSwitch::CanInteract_Implementation(AActor* InInstigator) const
{
	if (IsDisabled() || !IsActive())
	{
		return false;
	}

	if (IsOnCooldown())
	{
		return false;
	}

	if (SwitchType == EUWSwitchType::OneShot && bHasBeenUsed)
	{
		return false;
	}

	return true;
}

bool AUWSwitch::Interact_Implementation(AActor* InInstigator)
{
	if (SwitchType == EUWSwitchType::Momentary)
	{
		// Momentary: turn on. Release() must be called separately.
		return SetState(true, InInstigator);
	}

	return Toggle(InInstigator);
}

FText AUWSwitch::GetInteractionText_Implementation() const
{
	if (SwitchType == EUWSwitchType::OneShot && bHasBeenUsed)
	{
		return FText::FromString(TEXT("(Used)"));
	}
	return InteractionPrompt;
}

void AUWSwitch::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Toggle")))
	{
		Toggle(Sender);
	}
	else if (SignalName == FName(TEXT("SetOn")))
	{
		SetState(true, Sender);
	}
	else if (SignalName == FName(TEXT("SetOff")))
	{
		SetState(false, Sender);
	}
	else if (SignalName == FName(TEXT("Release")))
	{
		Release(Sender);
	}
	else
	{
		// Default: any other signal toggles. Both docs/PRIMITIVES.md and the plugin's
		// CLAUDE.md state the switch's input contract as "any signal -> Toggle", and
		// AUWDoor::ReceiveSignal is written exactly this way - but without this branch the
		// three named signals above were the ONLY ones that did anything, and no primitive
		// in the plugin emits them. Emitted names are "Activated", "Pressed",
		// "TargetReached", "Switched"... so every documented wiring pattern that ends at a
		// switch - Counter -> Switch, PressurePlate -> Switch - was silently dead.
		// Cascades are bounded by UWSignal::FDepthGuard, as they are for the door.
		Toggle(Sender);
	}
}

void AUWSwitch::Reset()
{
	Super::Reset();

	bIsOn = false;
	bHasBeenUsed = false;
	LastActivationTime = -100.0f;
	OnSwitched.Broadcast(this, bIsOn);
}
