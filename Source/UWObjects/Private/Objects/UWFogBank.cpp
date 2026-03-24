// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWFogBank.h"
#include "Components/PostProcessComponent.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "UWObjects.h"

AUWFogBank::AUWFogBank()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	FogPostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("FogPostProcess"));
	FogPostProcess->SetupAttachment(RootComponent);
	FogPostProcess->bEnabled = true;
	FogPostProcess->bUnbound = false;
}

void AUWFogBank::BeginPlay()
{
	Super::BeginPlay();

	OnActorEntered.AddDynamic(this, &AUWFogBank::HandleActorEntered);
	OnActorExited.AddDynamic(this, &AUWFogBank::HandleActorExited);

	UpdatePostProcessSettings();
}

void AUWFogBank::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RemoveFogFromAll();
	Super::EndPlay(EndPlayReason);
}

void AUWFogBank::HandleActorEntered(AUWZone* Zone, AActor* Actor)
{
	if (!Actor)
	{
		return;
	}

	ApplyFogToActor(Actor);

	OnActorEnteredFog.Broadcast(this, Actor);
	K2_OnActorEnteredFog(Actor);

	// Send signal
	if (HasAuthority())
	{
		FUWSignalPayload Payload;
		Payload.SignalName = FName(TEXT("EnteredFog"));
		Payload.RelatedActor = Actor;
		Payload.Location = Actor->GetActorLocation();
		Payload.bBoolValue = true;
		SendSignal(FName(TEXT("EnteredFog")), Payload);
	}

	UE_LOG(LogUWObjects, Verbose, TEXT("FogBank %s: %s entered fog"), *GetName(), *Actor->GetName());
}

void AUWFogBank::HandleActorExited(AUWZone* Zone, AActor* Actor)
{
	if (!Actor)
	{
		return;
	}

	RemoveFogFromActor(Actor);

	OnActorExitedFog.Broadcast(this, Actor);
	K2_OnActorExitedFog(Actor);

	// Send signal
	if (HasAuthority())
	{
		FUWSignalPayload Payload;
		Payload.SignalName = FName(TEXT("ExitedFog"));
		Payload.RelatedActor = Actor;
		Payload.Location = Actor->GetActorLocation();
		Payload.bBoolValue = false;
		SendSignal(FName(TEXT("ExitedFog")), Payload);
	}

	UE_LOG(LogUWObjects, Verbose, TEXT("FogBank %s: %s exited fog"), *GetName(), *Actor->GetName());
}

void AUWFogBank::ApplyFogToActor(AActor* Actor)
{
	if (!bBlocksAIPerception)
	{
		ActorsInFog.Add(Actor, 0.0f);
		return;
	}

	float OriginalSightRadius = 0.0f;

	// Reduce AI perception sight range
	if (UAIPerceptionComponent* PerceptionComp = Actor->FindComponentByClass<UAIPerceptionComponent>())
	{
		if (UAISenseConfig_Sight* SightConfig = PerceptionComp->GetSenseConfig<UAISenseConfig_Sight>())
		{
			OriginalSightRadius = SightConfig->SightRadius;
			SightConfig->SightRadius *= AISightMultiplier;
			SightConfig->LoseSightRadius *= AISightMultiplier;
			PerceptionComp->RequestStimuliListenerUpdate();
		}
	}

	ActorsInFog.Add(Actor, OriginalSightRadius);
}

void AUWFogBank::RemoveFogFromActor(AActor* Actor)
{
	float OriginalSightRadius = 0.0f;
	if (!ActorsInFog.RemoveAndCopyValue(Actor, OriginalSightRadius))
	{
		return;
	}

	if (!bBlocksAIPerception || OriginalSightRadius <= 0.0f)
	{
		return;
	}

	// Restore AI perception sight range
	if (UAIPerceptionComponent* PerceptionComp = Actor->FindComponentByClass<UAIPerceptionComponent>())
	{
		if (UAISenseConfig_Sight* SightConfig = PerceptionComp->GetSenseConfig<UAISenseConfig_Sight>())
		{
			// Restore the original sight radius
			if (AISightMultiplier > 0.0f)
			{
				SightConfig->LoseSightRadius = SightConfig->LoseSightRadius / AISightMultiplier;
			}
			SightConfig->SightRadius = OriginalSightRadius;
			PerceptionComp->RequestStimuliListenerUpdate();
		}
	}
}

void AUWFogBank::RemoveFogFromAll()
{
	TArray<TWeakObjectPtr<AActor>> ActorsToClean;
	ActorsInFog.GetKeys(ActorsToClean);

	for (const TWeakObjectPtr<AActor>& WeakActor : ActorsToClean)
	{
		if (AActor* Actor = WeakActor.Get())
		{
			RemoveFogFromActor(Actor);
		}
	}

	ActorsInFog.Empty();
}

TArray<AActor*> AUWFogBank::GetActorsInFog() const
{
	TArray<AActor*> Result;
	for (const auto& Pair : ActorsInFog)
	{
		if (AActor* Actor = Pair.Key.Get())
		{
			Result.Add(Actor);
		}
	}
	return Result;
}

void AUWFogBank::UpdatePostProcessSettings()
{
	if (!FogPostProcess)
	{
		return;
	}

	FPostProcessSettings& Settings = FogPostProcess->Settings;

	// Use exponential height fog settings for fog effect
	Settings.bOverride_AmbientOcclusionIntensity = true;
	Settings.AmbientOcclusionIntensity = FogDensity;

	// Reduce auto-exposure in fog
	Settings.bOverride_AutoExposureBias = true;
	Settings.AutoExposureBias = -0.5f * FogDensity;

	// Color grading for fog tint
	Settings.bOverride_SceneColorTint = true;
	Settings.SceneColorTint = FogColor;

	// Depth of field to simulate reduced visibility
	Settings.bOverride_DepthOfFieldFocalDistance = true;
	Settings.DepthOfFieldFocalDistance = VisibilityRange * 0.5f;

	Settings.bOverride_DepthOfFieldFstop = true;
	Settings.DepthOfFieldFstop = FMath::Lerp(32.0f, 1.4f, FogDensity);
}

void AUWFogBank::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Disperse")) || SignalName == FName(TEXT("Deactivate")))
	{
		RemoveFogFromAll();

		if (FogPostProcess)
		{
			FogPostProcess->bEnabled = false;
		}

		Deactivate();
	}
	else if (SignalName == FName(TEXT("Activate")))
	{
		Activate();

		if (FogPostProcess)
		{
			FogPostProcess->bEnabled = true;
		}
	}
	else if (SignalName == FName(TEXT("SetDensity")))
	{
		FogDensity = FMath::Clamp(Payload.Value, 0.0f, 1.0f);
		UpdatePostProcessSettings();
	}
}

void AUWFogBank::Reset()
{
	Super::Reset();

	RemoveFogFromAll();

	if (FogPostProcess)
	{
		FogPostProcess->bEnabled = true;
	}

	UpdatePostProcessSettings();
}
