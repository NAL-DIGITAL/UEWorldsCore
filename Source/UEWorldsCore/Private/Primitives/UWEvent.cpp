// Copyright NALWorlds Team. All Rights Reserved.

#include "Primitives/UWEvent.h"
#include "Primitives/UWZone.h"
#include "Core/UWSubsystem.h"
#include "UEWorldsCore.h"
#include "TimerManager.h"

AUWEvent::AUWEvent()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AUWEvent::BeginPlay()
{
	Super::BeginPlay();
}

void AUWEvent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DelayedExecuteHandle);
		World->GetTimerManager().ClearTimer(DurationHandle);
	}

	Super::EndPlay(EndPlayReason);
}

bool AUWEvent::CanExecute() const
{
	if (!IsActive())
	{
		return false;
	}

	if (bSingleUse && bHasExecuted)
	{
		return false;
	}

	if (bIsExecuting && !bAllowStacking)
	{
		return false;
	}

	return true;
}

void AUWEvent::Execute(AActor* EventInstigator)
{
	if (!CanExecute())
	{
		UE_LOG(LogUEWorldsCore, Verbose, TEXT("Event %s cannot execute (CanExecute=false)"), *PrimitiveID.ToString());
		return;
	}

	if (ExecutionDelay > 0.0f)
	{
		PendingInstigator = EventInstigator;

		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(
				DelayedExecuteHandle,
				FTimerDelegate::CreateWeakLambda(this, [this]()
				{
					AActor* DelayedInstigator = PendingInstigator.Get();
					// PendingInstigator may have been destroyed during the delay — safe to pass nullptr
					Internal_Execute(DelayedInstigator);
				}),
				ExecutionDelay,
				false
			);
		}
	}
	else
	{
		Internal_Execute(EventInstigator);
	}
}

void AUWEvent::Internal_Execute(AActor* EventInstigator)
{
	if (!IsActive())
	{
		return;
	}

	bHasExecuted = true;
	bIsExecuting = true;
	ExecutionCount++;

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Event %s executing (count: %d)"), *PrimitiveID.ToString(), ExecutionCount);

	// Execute all effects
	for (const FUWEventEffectDef& Effect : Effects)
	{
		if (Effect.EffectDelay > 0.0f)
		{
			// Schedule delayed effect — capture instigator as WeakObjectPtr to avoid dangling pointer
			if (UWorld* World = GetWorld())
			{
				FTimerHandle EffectTimerHandle;
				TWeakObjectPtr<AActor> WeakInstigator = EventInstigator;
				World->GetTimerManager().SetTimer(
					EffectTimerHandle,
					FTimerDelegate::CreateWeakLambda(this, [this, Effect, WeakInstigator]()
					{
						ExecuteEffect(Effect, WeakInstigator.Get());
					}),
					Effect.EffectDelay,
					false
				);
			}
		}
		else
		{
			ExecuteEffect(Effect, EventInstigator);
		}
	}

	// Fire executed event
	OnEventExecuted.Broadcast(this, EventInstigator);
	K2_OnEventExecuted(EventInstigator);

	// Handle duration
	if (Duration > 0.0f)
	{
		PendingInstigator = EventInstigator;

		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(
				DurationHandle,
				FTimerDelegate::CreateWeakLambda(this, [this]()
				{
					OnDurationComplete();
				}),
				Duration,
				false
			);
		}
	}
	else
	{
		bIsExecuting = false;
		OnEventCompleted.Broadcast(this, EventInstigator);
		K2_OnEventCompleted(EventInstigator);
	}
}

void AUWEvent::OnDurationComplete()
{
	bIsExecuting = false;

	AActor* EventInstigator = PendingInstigator.Get();

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Event %s duration completed"), *PrimitiveID.ToString());

	OnEventCompleted.Broadcast(this, EventInstigator);
	K2_OnEventCompleted(EventInstigator);
}

void AUWEvent::Cancel()
{
	if (!bIsExecuting)
	{
		return;
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DelayedExecuteHandle);
		World->GetTimerManager().ClearTimer(DurationHandle);
	}

	bIsExecuting = false;

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Event %s cancelled"), *PrimitiveID.ToString());
}

void AUWEvent::Reset()
{
	Super::Reset();

	Cancel();
	bHasExecuted = false;
	ExecutionCount = 0;
	PendingInstigator.Reset();

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Event %s reset"), *PrimitiveID.ToString());
}

void AUWEvent::ExecuteEffect(const FUWEventEffectDef& Effect, AActor* EffectInstigator)
{
	UUWSubsystem* Subsystem = UUWSubsystem::Get(this);

	switch (Effect.Effect)
	{
	case EUWEventEffect::ModifyMetric:
		if (Subsystem)
		{
			const float CurrentValue = Subsystem->GetWorldStateFloat(Effect.MetricKey);
			Subsystem->SetWorldStateFloat(Effect.MetricKey, CurrentValue + Effect.MetricValue);
			UE_LOG(LogUEWorldsCore, Verbose, TEXT("Event %s: Modified metric %s by %f"),
				*PrimitiveID.ToString(), *Effect.MetricKey.ToString(), Effect.MetricValue);
		}
		break;

	case EUWEventEffect::SetMetric:
		if (Subsystem)
		{
			Subsystem->SetWorldStateFloat(Effect.MetricKey, Effect.MetricValue);
			UE_LOG(LogUEWorldsCore, Verbose, TEXT("Event %s: Set metric %s to %f"),
				*PrimitiveID.ToString(), *Effect.MetricKey.ToString(), Effect.MetricValue);
		}
		break;

	case EUWEventEffect::EnablePrimitive:
		if (AUWPrimitive* Target = Effect.TargetPrimitive.Get())
		{
			Target->Activate();
			UE_LOG(LogUEWorldsCore, Verbose, TEXT("Event %s: Enabled primitive %s"),
				*PrimitiveID.ToString(), *Target->GetPrimitiveID().ToString());
		}
		break;

	case EUWEventEffect::DisablePrimitive:
		if (AUWPrimitive* Target = Effect.TargetPrimitive.Get())
		{
			Target->Disable();
			UE_LOG(LogUEWorldsCore, Verbose, TEXT("Event %s: Disabled primitive %s"),
				*PrimitiveID.ToString(), *Target->GetPrimitiveID().ToString());
		}
		break;

	case EUWEventEffect::TogglePrimitive:
		if (AUWPrimitive* Target = Effect.TargetPrimitive.Get())
		{
			if (Target->IsActive())
			{
				Target->Deactivate();
			}
			else
			{
				Target->Activate();
			}
			UE_LOG(LogUEWorldsCore, Verbose, TEXT("Event %s: Toggled primitive %s"),
				*PrimitiveID.ToString(), *Target->GetPrimitiveID().ToString());
		}
		break;

	case EUWEventEffect::ActivatePrimitive:
		if (AUWPrimitive* Target = Effect.TargetPrimitive.Get())
		{
			Target->Activate();
		}
		break;

	case EUWEventEffect::DeactivatePrimitive:
		if (AUWPrimitive* Target = Effect.TargetPrimitive.Get())
		{
			Target->Deactivate();
		}
		break;

	case EUWEventEffect::SendSignal:
		if (AUWPrimitive* Target = Effect.TargetPrimitive.Get())
		{
			FUWSignalPayload SignalPayload;
			SignalPayload.SignalName = Effect.SignalName;
			SignalPayload.Value = Effect.Intensity;
			SignalPayload.Location = GetActorLocation();
			SignalPayload.RelatedActor = EffectInstigator;
			Target->ReceiveSignal(this, Effect.SignalName, SignalPayload);
			UE_LOG(LogUEWorldsCore, Verbose, TEXT("Event %s: Sent signal %s to %s"),
				*PrimitiveID.ToString(), *Effect.SignalName.ToString(), *Target->GetPrimitiveID().ToString());
		}
		break;

	case EUWEventEffect::SpawnActor:
		if (Effect.ActorToSpawn && GetWorld())
		{
			FVector SpawnLocation = GetActorLocation();
			FRotator SpawnRotation = GetActorRotation();

			// Use zone center if specified
			if (AUWZone* SpawnZone = Effect.SpawnZone.Get())
			{
				SpawnLocation = SpawnZone->GetActorLocation();
			}

			FActorSpawnParameters SpawnParams;
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

			AActor* SpawnedActor = GetWorld()->SpawnActor<AActor>(Effect.ActorToSpawn, SpawnLocation, SpawnRotation, SpawnParams);

			if (SpawnedActor)
			{
				UE_LOG(LogUEWorldsCore, Verbose, TEXT("Event %s: Spawned actor %s at %s"),
					*PrimitiveID.ToString(), *SpawnedActor->GetName(), *SpawnLocation.ToString());
			}
		}
		break;

	case EUWEventEffect::DestroyActor:
		// DestroyActor effect targets the instigator by default
		if (Effect.Target == EUWEventTarget::Instigator && EffectInstigator)
		{
			EffectInstigator->Destroy();
			UE_LOG(LogUEWorldsCore, Verbose, TEXT("Event %s: Destroyed instigator actor"), *PrimitiveID.ToString());
		}
		break;

	case EUWEventEffect::PlayEffect:
		// PlayEffect is meant to be handled by game-specific code or Blueprint
		UE_LOG(LogUEWorldsCore, Verbose, TEXT("Event %s: PlayEffect with tag %s (intensity: %f)"),
			*PrimitiveID.ToString(), *Effect.EffectTag.ToString(), Effect.Intensity);
		break;

	case EUWEventEffect::Custom:
		ExecuteCustomEffect(Effect, EffectInstigator);
		break;

	default:
		UE_LOG(LogUEWorldsCore, Warning, TEXT("Event %s: Unknown effect type"), *PrimitiveID.ToString());
		break;
	}
}

void AUWEvent::ExecuteCustomEffect_Implementation(const FUWEventEffectDef& Effect, AActor* EventInstigator)
{
	// Default implementation does nothing
	// Override in Blueprint or C++ subclass
	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Event %s: Custom effect (no implementation)"), *PrimitiveID.ToString());
}
