// Copyright NALWorlds Team. All Rights Reserved.

#include "Actions/UWAction.h"
#include "Actions/UWActionTypes.h"
#include "Primitives/UWPrimitive.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"

// ============================================================================
// Send Signal
// ============================================================================

void UUWAction_SendSignal::Execute_Implementation(AActor* Context)
{
	if (!Context || TargetActorID.IsEmpty())
	{
		return;
	}

	UWorld* World = Context->GetWorld();
	if (!World)
	{
		return;
	}

	// Find target primitive by ID
	for (TActorIterator<AUWPrimitive> It(World); It; ++It)
	{
		AUWPrimitive* Primitive = *It;
		if (Primitive->GetName() == TargetActorID || Primitive->GetActorNameOrLabel() == TargetActorID)
		{
			FUWSignalPayload Signal;
			Signal.SignalName = SignalName;
			Signal.Value = SignalValue;
			Signal.bBoolValue = bSignalBool;
			Signal.RelatedActor = Context;
			Primitive->ReceiveSignal(nullptr, SignalName, Signal);
			return;
		}
	}

	UE_LOG(LogTemp, Warning, TEXT("UUWAction_SendSignal: Target '%s' not found"), *TargetActorID);
}

FString UUWAction_SendSignal::GetDescription() const
{
	return FString::Printf(TEXT("Send '%s' to %s"), *SignalName.ToString(), *TargetActorID);
}

// ============================================================================
// Set Property
// ============================================================================

void UUWAction_SetProperty::Execute_Implementation(AActor* Context)
{
	if (!Context || PropertyName.IsNone())
	{
		return;
	}

	FProperty* Prop = Context->GetClass()->FindPropertyByName(PropertyName);
	if (!Prop)
	{
		UE_LOG(LogTemp, Warning, TEXT("UUWAction_SetProperty: Property '%s' not found on %s"),
			*PropertyName.ToString(), *Context->GetName());
		return;
	}

	void* ValuePtr = Prop->ContainerPtrToValuePtr<void>(Context);

	if (FFloatProperty* FloatProp = CastField<FFloatProperty>(Prop))
	{
		float Current = FloatProp->GetPropertyValue(ValuePtr);
		switch (Mode)
		{
		case EUWPropertySetMode::Set:		Current = Value; break;
		case EUWPropertySetMode::Add:		Current += Value; break;
		case EUWPropertySetMode::Multiply:	Current *= Value; break;
		}
		FloatProp->SetPropertyValue(ValuePtr, Current);
	}
	else if (FDoubleProperty* DoubleProp = CastField<FDoubleProperty>(Prop))
	{
		double Current = DoubleProp->GetPropertyValue(ValuePtr);
		switch (Mode)
		{
		case EUWPropertySetMode::Set:		Current = Value; break;
		case EUWPropertySetMode::Add:		Current += Value; break;
		case EUWPropertySetMode::Multiply:	Current *= Value; break;
		}
		DoubleProp->SetPropertyValue(ValuePtr, Current);
	}
	else if (FIntProperty* IntProp = CastField<FIntProperty>(Prop))
	{
		int32 Current = IntProp->GetPropertyValue(ValuePtr);
		switch (Mode)
		{
		case EUWPropertySetMode::Set:		Current = FMath::RoundToInt32(Value); break;
		case EUWPropertySetMode::Add:		Current += FMath::RoundToInt32(Value); break;
		case EUWPropertySetMode::Multiply:	Current = FMath::RoundToInt32(Current * Value); break;
		}
		IntProp->SetPropertyValue(ValuePtr, Current);
	}
}

FString UUWAction_SetProperty::GetDescription() const
{
	const TCHAR* ModeStr = Mode == EUWPropertySetMode::Set ? TEXT("=") :
		Mode == EUWPropertySetMode::Add ? TEXT("+=") : TEXT("*=");
	return FString::Printf(TEXT("%s %s %.1f"), *PropertyName.ToString(), ModeStr, Value);
}

// ============================================================================
// Broadcast Message
// ============================================================================

void UUWAction_BroadcastMessage::Execute_Implementation(AActor* Context)
{
	if (!Context || !Channel.IsValid())
	{
		return;
	}

	// GameplayMessageSubsystem integration deferred to wiring task (4.x)
	// For now, log the intent
	UE_LOG(LogTemp, Log, TEXT("UUWAction_BroadcastMessage: Channel '%s' from %s"),
		*Channel.ToString(), *Context->GetName());
}

FString UUWAction_BroadcastMessage::GetDescription() const
{
	return FString::Printf(TEXT("Broadcast on '%s'"), *Channel.ToString());
}

// ============================================================================
// Spawn Actor
// ============================================================================

void UUWAction_SpawnActor::Execute_Implementation(AActor* Context)
{
	if (!Context || ClassPath.IsEmpty())
	{
		return;
	}

	UWorld* World = Context->GetWorld();
	if (!World)
	{
		return;
	}

	UClass* ActorClass = LoadClass<AActor>(nullptr, *ClassPath);
	if (!ActorClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("UUWAction_SpawnActor: Class '%s' not found"), *ClassPath);
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	const FVector SpawnLocation = Context->GetActorLocation() + LocationOffset;
	World->SpawnActor<AActor>(ActorClass, &SpawnLocation, nullptr, Params);
}

FString UUWAction_SpawnActor::GetDescription() const
{
	return FString::Printf(TEXT("Spawn '%s'"), *ClassPath);
}

// ============================================================================
// Delay
// ============================================================================

void UUWAction_Delay::Execute_Implementation(AActor* Context)
{
	if (!Context || !Action)
	{
		return;
	}

	UWorld* World = Context->GetWorld();
	if (!World)
	{
		return;
	}

	// Capture weak references for the timer callback
	TWeakObjectPtr<AActor> WeakContext = Context;
	TWeakObjectPtr<UUWAction> WeakAction = Action;

	FTimerHandle Handle;
	World->GetTimerManager().SetTimer(Handle, [WeakContext, WeakAction]()
	{
		if (WeakAction.IsValid() && WeakContext.IsValid())
		{
			WeakAction->Execute(WeakContext.Get());
		}
	}, DelaySeconds, false);
}

FString UUWAction_Delay::GetDescription() const
{
	return FString::Printf(TEXT("Delay %.1fs → %s"), DelaySeconds,
		Action ? *Action->GetDescription() : TEXT("null"));
}

// ============================================================================
// Sequence
// ============================================================================

void UUWAction_Sequence::Execute_Implementation(AActor* Context)
{
	for (UUWAction* SubAction : Actions)
	{
		if (SubAction)
		{
			SubAction->Execute(Context);
		}
	}
}

FString UUWAction_Sequence::GetDescription() const
{
	return FString::Printf(TEXT("Sequence (%d actions)"), Actions.Num());
}
