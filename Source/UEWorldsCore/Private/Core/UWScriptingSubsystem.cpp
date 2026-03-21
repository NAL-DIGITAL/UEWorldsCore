// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWScriptingSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Character.h"
#include "Engine/World.h"
#include "EngineUtils.h"

DEFINE_LOG_CATEGORY_STATIC(LogUWScripting, Log, All);

// ========== World Manipulation ==========

AActor* UUWScriptingSubsystem::SpawnPrimitive(const FString& ClassPath, FVector Location, FRotator Rotation)
{
	UWorld* World = GetGameInstance()->GetWorld();
	if (!World) return nullptr;

	UClass* ActorClass = LoadClass<AActor>(nullptr, *ClassPath);
	if (!ActorClass)
	{
		UE_LOG(LogUWScripting, Warning, TEXT("SpawnPrimitive: class not found: %s"), *ClassPath);
		return nullptr;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	AActor* Spawned = World->SpawnActor(ActorClass, nullptr, nullptr, Params);
	if (Spawned)
	{
		Spawned->SetActorLocationAndRotation(Location, Rotation);
	}
	return Spawned;
}

bool UUWScriptingSubsystem::DestroyActorByID(const FString& ActorID)
{
	AActor* Actor = FindActorByID(ActorID);
	if (Actor)
	{
		Actor->Destroy();
		return true;
	}
	return false;
}

bool UUWScriptingSubsystem::SetActorLocation(const FString& ActorID, FVector NewLocation)
{
	AActor* Actor = FindActorByID(ActorID);
	if (Actor)
	{
		return Actor->SetActorLocation(NewLocation);
	}
	return false;
}

FVector UUWScriptingSubsystem::GetActorLocation(const FString& ActorID) const
{
	AActor* Actor = FindActorByID(ActorID);
	return Actor ? Actor->GetActorLocation() : FVector::ZeroVector;
}

// ========== Signal System ==========

bool UUWScriptingSubsystem::ConnectPrimitives(const FString& SourceID, const FString& TargetID)
{
	// Delegate to Creator Subsystem or Signal Bus when available
	UE_LOG(LogUWScripting, Log, TEXT("ConnectPrimitives: %s -> %s"), *SourceID, *TargetID);
	return false; // Requires UWCreatorSubsystem integration
}

bool UUWScriptingSubsystem::DisconnectPrimitives(const FString& SourceID, const FString& TargetID)
{
	UE_LOG(LogUWScripting, Log, TEXT("DisconnectPrimitives: %s -> %s"), *SourceID, *TargetID);
	return false;
}

bool UUWScriptingSubsystem::SendSignal(const FString& TargetID, FName SignalName, float Value)
{
	UE_LOG(LogUWScripting, Log, TEXT("SendSignal: %s.%s = %f"), *TargetID, *SignalName.ToString(), Value);
	return false; // Requires Signal Bus integration
}

// ========== Game State ==========

FString UUWScriptingSubsystem::GetGameModeName() const
{
	UWorld* World = GetGameInstance()->GetWorld();
	if (World && World->GetAuthGameMode())
	{
		return World->GetAuthGameMode()->GetClass()->GetName();
	}
	return TEXT("None");
}

int32 UUWScriptingSubsystem::GetPlayerCount() const
{
	UWorld* World = GetGameInstance()->GetWorld();
	if (World && World->GetGameState())
	{
		return World->GetGameState()->PlayerArray.Num();
	}
	return 0;
}

float UUWScriptingSubsystem::GetGameVariable(FName Key, float DefaultValue) const
{
	if (const float* Value = ScriptVariables.Find(Key))
	{
		return *Value;
	}
	return DefaultValue;
}

void UUWScriptingSubsystem::SetGameVariable(FName Key, float Value)
{
	ScriptVariables.Add(Key, Value);
}

// ========== Player ==========

float UUWScriptingSubsystem::GetPlayerHealthPercent() const
{
	UWorld* World = GetGameInstance()->GetWorld();
	if (!World) return 0.0f;

	APlayerController* PC = World->GetFirstPlayerController();
	if (!PC || !PC->GetCharacter()) return 0.0f;

	// Try to get health via GAS attribute set
	// This is a simplified version — real implementation would use ASC
	return 1.0f;
}

FVector UUWScriptingSubsystem::GetPlayerLocation() const
{
	UWorld* World = GetGameInstance()->GetWorld();
	if (!World) return FVector::ZeroVector;

	APlayerController* PC = World->GetFirstPlayerController();
	if (PC && PC->GetPawn())
	{
		return PC->GetPawn()->GetActorLocation();
	}
	return FVector::ZeroVector;
}

bool UUWScriptingSubsystem::GivePlayerCurrency(FName CurrencyID, int64 Amount)
{
	// Delegate to Economy Subsystem
	UE_LOG(LogUWScripting, Log, TEXT("GivePlayerCurrency: %s x%lld"), *CurrencyID.ToString(), Amount);
	return false; // Requires cross-module integration
}

// ========== Messaging ==========

void UUWScriptingSubsystem::BroadcastMessage(FGameplayTag Channel, const FString& Payload)
{
	UE_LOG(LogUWScripting, Log, TEXT("BroadcastMessage: [%s] %s"), *Channel.ToString(), *Payload);
	// Delegate to GameplayMessageSubsystem
}

void UUWScriptingSubsystem::ScriptLog(const FString& Message)
{
	UE_LOG(LogUWScripting, Log, TEXT("[Script] %s"), *Message);
}

void UUWScriptingSubsystem::ScriptWarning(const FString& Message)
{
	UE_LOG(LogUWScripting, Warning, TEXT("[Script] %s"), *Message);
}

// ========== Utilities ==========

float UUWScriptingSubsystem::GetWorldTime() const
{
	UWorld* World = GetGameInstance()->GetWorld();
	return World ? World->GetTimeSeconds() : 0.0f;
}

float UUWScriptingSubsystem::RandomFloat(float Min, float Max)
{
	return FMath::RandRange(Min, Max);
}

int32 UUWScriptingSubsystem::RandomInt(int32 Min, int32 Max)
{
	return FMath::RandRange(Min, Max);
}

void UUWScriptingSubsystem::DelayedCall(float Seconds, const FString& CallbackName)
{
	UE_LOG(LogUWScripting, Log, TEXT("DelayedCall: %fs -> %s"), Seconds, *CallbackName);
	// Integrate with UWDeferredTaskSubsystem for actual delayed execution
}

// ========== Internal ==========

AActor* UUWScriptingSubsystem::FindActorByID(const FString& ActorID) const
{
	UWorld* World = GetGameInstance()->GetWorld();
	if (!World) return nullptr;

	FName SearchName(*ActorID);
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->GetFName() == SearchName)
		{
			return *It;
		}
	}
	return nullptr;
}
