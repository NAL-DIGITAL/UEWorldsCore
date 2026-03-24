// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWLightController.h"
#include "Components/PointLightComponent.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWLightController::AUWLightController()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false; // Only tick for effects
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	PointLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("PointLight"));
	PointLight->SetupAttachment(Root);
	PointLight->SetIntensity(5000.0f);
	PointLight->SetAttenuationRadius(1000.0f);
}

void AUWLightController::BeginPlay()
{
	Super::BeginPlay();

	ApplyLightSettings();

	// Enable tick if we have effects
	if (bFlicker || bPulsate)
	{
		SetActorTickEnabled(true);
	}
}

void AUWLightController::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWLightController, bIsOn);
}

void AUWLightController::OnRep_IsOn()
{
	ApplyLightSettings();
	OnLightToggled.Broadcast(this, bIsOn);
	K2_OnLightToggled(bIsOn);
}

void AUWLightController::ApplyLightSettings()
{
	if (!PointLight)
	{
		return;
	}

	PointLight->SetVisibility(bIsOn);
	PointLight->SetLightColor(LightColor);
	PointLight->SetIntensity(bIsOn ? Intensity : 0.0f);
	PointLight->SetAttenuationRadius(Radius);
}

void AUWLightController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bIsOn || !PointLight)
	{
		return;
	}

	EffectTime += DeltaTime;

	if (bFlicker)
	{
		UpdateFlicker(DeltaTime);
	}

	if (bPulsate)
	{
		UpdatePulse(DeltaTime);
	}
}

void AUWLightController::UpdateFlicker(float DeltaTime)
{
	if (EffectTime >= NextFlickerTime)
	{
		bFlickerVisible = !bFlickerVisible;

		// Randomize next flicker interval for natural look
		const float BaseInterval = 1.0f / FlickerFrequency;
		NextFlickerTime = EffectTime + BaseInterval * FMath::FRandRange(0.3f, 1.7f);

		if (bFlickerVisible)
		{
			PointLight->SetIntensity(Intensity);
		}
		else
		{
			PointLight->SetIntensity(Intensity * MinIntensityRatio);
		}
	}
}

void AUWLightController::UpdatePulse(float DeltaTime)
{
	// Sinusoidal pulse
	const float PulseValue = (FMath::Sin(EffectTime * PulseSpeed * 2.0f * PI) + 1.0f) * 0.5f;
	const float PulsedIntensity = FMath::Lerp(Intensity * MinIntensityRatio, Intensity, PulseValue);

	// If also flickering, multiply; otherwise set directly
	if (!bFlicker)
	{
		PointLight->SetIntensity(PulsedIntensity);
	}
	else
	{
		// Combine: flickering controls visibility, pulse controls intensity when visible
		if (bFlickerVisible)
		{
			PointLight->SetIntensity(PulsedIntensity);
		}
	}
}

void AUWLightController::ToggleLight()
{
	SetLightOn(!bIsOn);
}

void AUWLightController::SetLightOn(bool bOn)
{
	if (!HasAuthority())
	{
		return;
	}

	if (bIsOn == bOn)
	{
		return;
	}

	bIsOn = bOn;

	ApplyLightSettings();

	OnLightToggled.Broadcast(this, bIsOn);
	K2_OnLightToggled(bIsOn);

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("LightToggled"));
	Payload.bBoolValue = bIsOn;
	Payload.Value = bIsOn ? 1.0f : 0.0f;
	Payload.RelatedActor = this;
	SendSignal(FName(TEXT("LightToggled")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("LightController %s: %s"),
		*GetName(), bIsOn ? TEXT("ON") : TEXT("OFF"));
}

void AUWLightController::SetLightColor(FLinearColor NewColor)
{
	LightColor = NewColor;

	if (PointLight)
	{
		PointLight->SetLightColor(LightColor);
	}
}

void AUWLightController::SetIntensity(float NewIntensity)
{
	Intensity = FMath::Max(0.0f, NewIntensity);

	if (PointLight && bIsOn)
	{
		PointLight->SetIntensity(Intensity);
	}
}

void AUWLightController::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Toggle")))
	{
		ToggleLight();
	}
	else if (SignalName == FName(TEXT("SetOn")))
	{
		SetLightOn(true);
	}
	else if (SignalName == FName(TEXT("SetOff")))
	{
		SetLightOn(false);
	}
	else if (SignalName == FName(TEXT("SetColor")))
	{
		// Color passed via Location (R, G, B)
		SetLightColor(FLinearColor(Payload.Location.X, Payload.Location.Y, Payload.Location.Z));
	}
	else if (SignalName == FName(TEXT("SetIntensity")))
	{
		SetIntensity(Payload.Value);
	}
}

void AUWLightController::Reset()
{
	Super::Reset();

	bIsOn = true;
	EffectTime = 0.0f;
	NextFlickerTime = 0.0f;
	bFlickerVisible = true;

	ApplyLightSettings();
}
