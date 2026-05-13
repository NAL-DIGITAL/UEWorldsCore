// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWScriptingSubsystem.h"
#include "Core/UWPropertySecurity.h"
#include "Core/UWCoreDelegates.h"
#include "Core/UWGameplayMessageSubsystem.h"
#include "Core/UWClassAllowlist.h"
#include "Primitives/UWPrimitive.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Character.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UObject/UnrealType.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/StaticMesh.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogUWScripting, Log, All);

// ========== World Manipulation ==========

AActor* UUWScriptingSubsystem::SpawnPrimitive(const FString& ClassPath, FVector Location, FRotator Rotation)
{
	UWorld* World = GetGameInstance()->GetWorld();
	if (!World) return nullptr;

	UClass* ActorClass = nullptr;

	// Check the class cache first to avoid synchronous LoadClass hitches on repeat spawns
	if (UClass** CachedClass = ClassPathCache.Find(ClassPath))
	{
		ActorClass = *CachedClass;
	}

	if (!ActorClass)
	{
		// Auto-resolve: try Blueprint path first, then C++ path
		// If user passes "/Script/UWObjects.UWSwitch" or just "UWSwitch",
		// try "/UEWorldsCore/Blueprints/Objects/BP_UWSwitch.BP_UWSwitch_C" first
		FString ResolvedPath = ClassPath;

		if (ClassPath.StartsWith(TEXT("/Script/UWObjects.")) || ClassPath.StartsWith(TEXT("/Script/UWAI.")) ||
			ClassPath.StartsWith(TEXT("/Script/UWEnvironment.")) || ClassPath.StartsWith(TEXT("/Script/UWConnect.")))
		{
			// Extract class name: "/Script/UWObjects.UWSwitch" → "UWSwitch"
			FString ClassName;
			ClassPath.Split(TEXT("."), nullptr, &ClassName);

			// Try Blueprint path: "/UEWorldsCore/Blueprints/Objects/BP_UWSwitch.BP_UWSwitch_C"
			FString BPPath = FString::Printf(TEXT("/UEWorldsCore/Blueprints/Objects/BP_%s.BP_%s_C"), *ClassName, *ClassName);
			ActorClass = LoadClass<AActor>(nullptr, *BPPath);

			if (!ActorClass)
			{
				// Also try other Blueprint directories
				static const FString BPDirs[] = {
					TEXT("/UEWorldsCore/Blueprints/AI/"),
					TEXT("/UEWorldsCore/Blueprints/Environment/"),
					TEXT("/UEWorldsCore/Blueprints/Gameplay/Actors/"),
					TEXT("/UEWorldsCore/Blueprints/Gameplay/"),
					TEXT("/UEWorldsCore/Blueprints/Character/"),
					TEXT("/UEWorldsCore/Blueprints/Combat/"),
				};
				for (const FString& Dir : BPDirs)
				{
					FString Path = Dir + TEXT("BP_") + ClassName + TEXT(".BP_") + ClassName + TEXT("_C");
					ActorClass = LoadClass<AActor>(nullptr, *Path);
					if (ActorClass) break;
				}
			}

			if (ActorClass)
			{
				UE_LOG(LogUWScripting, Log, TEXT("SpawnPrimitive: auto-resolved '%s' → Blueprint '%s'"),
					*ClassPath, *ActorClass->GetPathName());
			}
		}

		// Fallback: try the exact path as given
		if (!ActorClass)
		{
			ActorClass = LoadClass<AActor>(nullptr, *ClassPath);
		}

		if (!ActorClass)
		{
			UE_LOG(LogUWScripting, Warning, TEXT("SpawnPrimitive: class not found: %s"), *ClassPath);
			return nullptr;
		}

		// SECURITY: defense-in-depth allowlist enforced here as well as the script
		// callsite. Anything that is NOT a /Script/UWObjects.* or /Script/UEWorldsCore.UW*
		// class AND does NOT implement IUWScriptableTarget is rejected.
		if (!UWClassAllowlist::IsSpawnAllowed(ClassPath, ActorClass))
		{
			UE_LOG(LogUWScripting, Warning,
				TEXT("SpawnPrimitive: rejected '%s' — class not on the script allowlist"), *ClassPath);
			return nullptr;
		}

		// Cache the resolved class for subsequent spawns
		ClassPathCache.Add(ClassPath, ActorClass);
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	AActor* Spawned = World->SpawnActor(ActorClass, nullptr, nullptr, Params);
	if (Spawned)
	{
		Spawned->SetActorLocationAndRotation(Location, Rotation);

		// Add to actor ID cache immediately so subsequent Lua calls can find it without a full scan
		ActorIDCache.Add(Spawned->GetFName(), Spawned);
	}
	return Spawned;
}

bool UUWScriptingSubsystem::DestroyActorByID(const FString& ActorID)
{
	AActor* Actor = FindActorByID(ActorID);
	if (Actor)
	{
		// Remove from cache before destroying
		ActorIDCache.Remove(FName(*ActorID));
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
	AActor* SourceActor = FindActorByID(SourceID);
	if (!SourceActor)
	{
		UE_LOG(LogUWScripting, Warning, TEXT("ConnectPrimitives: source actor not found: %s"), *SourceID);
		return false;
	}

	AActor* TargetActor = FindActorByID(TargetID);
	if (!TargetActor)
	{
		UE_LOG(LogUWScripting, Warning, TEXT("ConnectPrimitives: target actor not found: %s"), *TargetID);
		return false;
	}

	AUWPrimitive* SourcePrimitive = Cast<AUWPrimitive>(SourceActor);
	if (!SourcePrimitive)
	{
		UE_LOG(LogUWScripting, Warning, TEXT("ConnectPrimitives: source '%s' is not a UWPrimitive (class: %s)"),
			*SourceID, *SourceActor->GetClass()->GetName());
		return false;
	}

	AUWPrimitive* TargetPrimitive = Cast<AUWPrimitive>(TargetActor);
	if (!TargetPrimitive)
	{
		UE_LOG(LogUWScripting, Warning, TEXT("ConnectPrimitives: target '%s' is not a UWPrimitive (class: %s)"),
			*TargetID, *TargetActor->GetClass()->GetName());
		return false;
	}

	// Multiplayer safety: only the server should modify connections
	if (!SourcePrimitive->HasAuthority())
	{
		UE_LOG(LogUWScripting, Warning, TEXT("ConnectPrimitives: no authority on source '%s' — connection must be made on server"),
			*SourceID);
		return false;
	}

	// AddConnection handles duplicate check and push-model dirty marking
	if (!SourcePrimitive->AddConnection(TargetPrimitive))
	{
		UE_LOG(LogUWScripting, Log, TEXT("ConnectPrimitives: '%s' -> '%s' already connected"), *SourceID, *TargetID);
		return true;
	}

	UE_LOG(LogUWScripting, Log, TEXT("ConnectPrimitives: connected '%s' -> '%s'"), *SourceID, *TargetID);
	return true;
}

bool UUWScriptingSubsystem::DisconnectPrimitives(const FString& SourceID, const FString& TargetID)
{
	AActor* SourceActor = FindActorByID(SourceID);
	if (!SourceActor)
	{
		UE_LOG(LogUWScripting, Warning, TEXT("DisconnectPrimitives: source actor not found: %s"), *SourceID);
		return false;
	}

	AActor* TargetActor = FindActorByID(TargetID);
	if (!TargetActor)
	{
		UE_LOG(LogUWScripting, Warning, TEXT("DisconnectPrimitives: target actor not found: %s"), *TargetID);
		return false;
	}

	AUWPrimitive* SourcePrimitive = Cast<AUWPrimitive>(SourceActor);
	if (!SourcePrimitive)
	{
		UE_LOG(LogUWScripting, Warning, TEXT("DisconnectPrimitives: source '%s' is not a UWPrimitive (class: %s)"),
			*SourceID, *SourceActor->GetClass()->GetName());
		return false;
	}

	AUWPrimitive* TargetPrimitive = Cast<AUWPrimitive>(TargetActor);
	if (!TargetPrimitive)
	{
		UE_LOG(LogUWScripting, Warning, TEXT("DisconnectPrimitives: target '%s' is not a UWPrimitive (class: %s)"),
			*TargetID, *TargetActor->GetClass()->GetName());
		return false;
	}

	// Multiplayer safety: only the server should modify connections
	if (!SourcePrimitive->HasAuthority())
	{
		UE_LOG(LogUWScripting, Warning, TEXT("DisconnectPrimitives: no authority on source '%s' — disconnection must be made on server"),
			*SourceID);
		return false;
	}

	// RemoveConnection handles push-model dirty marking
	if (SourcePrimitive->RemoveConnection(TargetPrimitive))
	{
		UE_LOG(LogUWScripting, Log, TEXT("DisconnectPrimitives: disconnected '%s' -> '%s'"), *SourceID, *TargetID);
		return true;
	}

	UE_LOG(LogUWScripting, Warning, TEXT("DisconnectPrimitives: '%s' was not connected to '%s'"), *SourceID, *TargetID);
	return false;
}

bool UUWScriptingSubsystem::SendSignal(const FString& TargetID, FName SignalName, float Value)
{
	AActor* TargetActor = FindActorByID(TargetID);
	if (!TargetActor)
	{
		UE_LOG(LogUWScripting, Warning, TEXT("SendSignal: actor not found: %s"), *TargetID);
		return false;
	}

	AUWPrimitive* TargetPrimitive = Cast<AUWPrimitive>(TargetActor);
	if (!TargetPrimitive)
	{
		UE_LOG(LogUWScripting, Warning, TEXT("SendSignal: actor '%s' is not a UWPrimitive (class: %s)"),
			*TargetID, *TargetActor->GetClass()->GetName());
		return false;
	}

	// Multiplayer safety: signals should originate from the server
	if (!TargetPrimitive->HasAuthority())
	{
		UE_LOG(LogUWScripting, Warning, TEXT("SendSignal: no authority on '%s' — signal must be sent on server"),
			*TargetID);
		return false;
	}

	// Build the signal payload
	FUWSignalPayload Payload;
	Payload.SignalName = SignalName;
	Payload.Value = Value;
	Payload.bBoolValue = (Value != 0.0f);
	Payload.RelatedActor = nullptr; // Script-originated, no specific sender actor

	// Use SendSignal to propagate to all connected primitives (matches the signal system's
	// cycle detection and depth limiting), rather than ReceiveSignal which would only affect
	// this single primitive without propagation.
	TargetPrimitive->SendSignal(SignalName, Payload);

	UE_LOG(LogUWScripting, Log, TEXT("SendSignal: sent '%s' to '%s' (value=%.2f)"),
		*SignalName.ToString(), *TargetID, Value);
	return true;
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
	if (!World) return 1.0f;

	APlayerController* PC = World->GetFirstPlayerController();
	if (!PC) return 1.0f;

	APawn* Pawn = PC->GetPawn();
	if (!Pawn) return 1.0f;

	// Call GetHealthPercent() via UE reflection to avoid compile-time dependency on UWCharacter module.
	// AUWCharacter::GetHealthPercent() is a BlueprintPure UFUNCTION returning float (no input params).
	UFunction* Func = Pawn->GetClass()->FindFunctionByName(TEXT("GetHealthPercent"));
	if (Func)
	{
		struct { float ReturnValue; } Params;
		Params.ReturnValue = 1.0f;
		Pawn->ProcessEvent(Func, &Params);
		return Params.ReturnValue;
	}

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
	if (FUWCoreDelegates::OnGivePlayerCurrency.IsBound())
	{
		bool bSuccess = FUWCoreDelegates::OnGivePlayerCurrency.Execute(CurrencyID, Amount);
		UE_LOG(LogUWScripting, Log, TEXT("GivePlayerCurrency: %s x%lld → %s"),
			*CurrencyID.ToString(), Amount, bSuccess ? TEXT("Success") : TEXT("Failed"));
		return bSuccess;
	}

	UE_LOG(LogUWScripting, Warning, TEXT("GivePlayerCurrency: no economy handler bound (UWProgression module may not be loaded)"));
	return false;
}

// ========== Messaging ==========

void UUWScriptingSubsystem::BroadcastMessage(FGameplayTag Channel, const FString& Payload)
{
	UE_LOG(LogUWScripting, Log, TEXT("BroadcastMessage: [%s] %s"), *Channel.ToString(), *Payload);

	UUWGameplayMessageSubsystem* MessageSub = UUWGameplayMessageSubsystem::Get(this);
	if (MessageSub)
	{
		FUWGameplayMessage Message;
		Message.Channel = Channel;
		Message.Metadata.Add(FName("Payload"), Payload);
		MessageSub->BroadcastMessage(Channel, Message);
	}
	else
	{
		UE_LOG(LogUWScripting, Warning, TEXT("BroadcastMessage: UUWGameplayMessageSubsystem not available"));
	}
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

	UWorld* World = GetGameInstance()->GetWorld();
	if (!World)
	{
		UE_LOG(LogUWScripting, Warning, TEXT("DelayedCall: no world available"));
		return;
	}

	FTimerHandle Handle;
	FString CapturedCallback = CallbackName;
	World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this,
		[this, CapturedCallback]()
		{
			UFunction* Func = GetClass()->FindFunctionByName(*CapturedCallback);
			if (Func)
			{
				ProcessEvent(Func, nullptr);
			}
			else
			{
				UE_LOG(LogUWScripting, Warning, TEXT("DelayedCall: callback '%s' not found as UFUNCTION"), *CapturedCallback);
			}
		}), Seconds, false);
}

// ========== Actor Transforms (NEW — for AI Editor Lua) ==========

bool UUWScriptingSubsystem::SetActorRotation(const FString& ActorID, FRotator NewRotation)
{
	AActor* Actor = FindActorByID(ActorID);
	if (Actor)
	{
		return Actor->SetActorRotation(NewRotation);
	}
	UE_LOG(LogUWScripting, Warning, TEXT("SetActorRotation: actor not found: %s"), *ActorID);
	return false;
}

FRotator UUWScriptingSubsystem::GetActorRotation(const FString& ActorID) const
{
	AActor* Actor = FindActorByID(ActorID);
	if (Actor)
	{
		return Actor->GetActorRotation();
	}
	UE_LOG(LogUWScripting, Warning, TEXT("GetActorRotation: actor not found: %s"), *ActorID);
	return FRotator::ZeroRotator;
}

bool UUWScriptingSubsystem::SetActorScale(const FString& ActorID, FVector NewScale)
{
	AActor* Actor = FindActorByID(ActorID);
	if (Actor)
	{
		Actor->SetActorScale3D(NewScale);
		return true;
	}
	UE_LOG(LogUWScripting, Warning, TEXT("SetActorScale: actor not found: %s"), *ActorID);
	return false;
}

bool UUWScriptingSubsystem::SetActorProperty(const FString& ActorID, FName PropertyName, const FString& Value)
{
	AActor* Actor = FindActorByID(ActorID);
	if (!Actor)
	{
		UE_LOG(LogUWScripting, Warning, TEXT("SetActorProperty: actor not found: %s"), *ActorID);
		return false;
	}

	// Try the actor class first
	FProperty* Prop = Actor->GetClass()->FindPropertyByName(PropertyName);
	UObject* Container = Actor;

	// If not found on actor, search components
	if (!Prop)
	{
		for (UActorComponent* Comp : Actor->GetComponents())
		{
			Prop = Comp->GetClass()->FindPropertyByName(PropertyName);
			if (Prop)
			{
				Container = Comp;
				break;
			}
		}
	}

	if (!Prop)
	{
		UE_LOG(LogUWScripting, Warning, TEXT("SetActorProperty: property '%s' not found on actor '%s' or its components"),
			*PropertyName.ToString(), *ActorID);
		return false;
	}

	// --- Security filter: validate the property is safe to write via scripting ---
	const bool bHasAuthority = Actor->HasAuthority();
	FString BlockReason;
	if (!FUWPropertySecurity::IsPropertyWritable(Prop, Container, bHasAuthority, BlockReason))
	{
		UE_LOG(LogUWScripting, Warning,
			TEXT("SetActorProperty: BLOCKED write to '%s.%s' (actor '%s'): %s"),
			*Container->GetClass()->GetName(), *PropertyName.ToString(), *ActorID, *BlockReason);
		return false;
	}

	// SECURITY: ImportText_Direct supports object refs, struct literals, and complex
	// types that we don't want scripts to forge.
	//   - FObjectProperty: would let a script point any UObject* at an arbitrary asset/actor
	//     ("/Game/...") and bypass authority checks.
	//   - FStructProperty: structs may embed object refs / replicated state we can't
	//     individually filter.
	//   - FStrProperty: cap to 1KB to prevent unbounded heap blow-up.
	if (CastField<FObjectProperty>(Prop) != nullptr)
	{
		UE_LOG(LogUWScripting, Warning,
			TEXT("SetActorProperty: rejected FObjectProperty '%s' on '%s' — object refs cannot be set via script"),
			*PropertyName.ToString(), *ActorID);
		return false;
	}
	if (CastField<FStructProperty>(Prop) != nullptr)
	{
		UE_LOG(LogUWScripting, Warning,
			TEXT("SetActorProperty: rejected FStructProperty '%s' on '%s' — struct literals not allowed via script"),
			*PropertyName.ToString(), *ActorID);
		return false;
	}
	if (CastField<FStrProperty>(Prop) != nullptr && Value.Len() > 1024)
	{
		UE_LOG(LogUWScripting, Warning,
			TEXT("SetActorProperty: rejected FStrProperty '%s' on '%s' — value length %d exceeds 1024-byte cap"),
			*PropertyName.ToString(), *ActorID, Value.Len());
		return false;
	}
	// SECURITY: container properties (TArray/TMap/TSet) accept literal-form text that
	// can embed object references and may bypass the per-element checks above.
	// Block them outright — scripts should use dedicated APIs for array mutations.
	if (CastField<FArrayProperty>(Prop) != nullptr)
	{
		UE_LOG(LogUWScripting, Warning,
			TEXT("SetActorProperty: rejected FArrayProperty '%s' on '%s' — container literals not allowed via script"),
			*PropertyName.ToString(), *ActorID);
		return false;
	}
	if (CastField<FMapProperty>(Prop) != nullptr)
	{
		UE_LOG(LogUWScripting, Warning,
			TEXT("SetActorProperty: rejected FMapProperty '%s' on '%s' — container literals not allowed via script"),
			*PropertyName.ToString(), *ActorID);
		return false;
	}
	if (CastField<FSetProperty>(Prop) != nullptr)
	{
		UE_LOG(LogUWScripting, Warning,
			TEXT("SetActorProperty: rejected FSetProperty '%s' on '%s' — container literals not allowed via script"),
			*PropertyName.ToString(), *ActorID);
		return false;
	}

	// Use UE reflection to set from string
	void* ValuePtr = Prop->ContainerPtrToValuePtr<void>(Container);
	if (Prop->ImportText_Direct(*Value, ValuePtr, Container, PPF_None))
	{
		UE_LOG(LogUWScripting, Log, TEXT("SetActorProperty: %s.%s = %s"), *ActorID, *PropertyName.ToString(), *Value);
		return true;
	}

	UE_LOG(LogUWScripting, Warning, TEXT("SetActorProperty: failed to parse value '%s' for property '%s' on '%s'"),
		*Value, *PropertyName.ToString(), *ActorID);
	return false;
}

FString UUWScriptingSubsystem::GetActorProperty(const FString& ActorID, FName PropertyName) const
{
	AActor* Actor = FindActorByID(ActorID);
	if (!Actor)
	{
		UE_LOG(LogUWScripting, Warning, TEXT("GetActorProperty: actor not found: %s"), *ActorID);
		return FString();
	}

	// Try the actor class first
	FProperty* Prop = Actor->GetClass()->FindPropertyByName(PropertyName);
	const void* Container = Actor;

	// If not found on actor, search components
	if (!Prop)
	{
		for (UActorComponent* Comp : Actor->GetComponents())
		{
			Prop = Comp->GetClass()->FindPropertyByName(PropertyName);
			if (Prop)
			{
				Container = Comp;
				break;
			}
		}
	}

	if (!Prop)
	{
		UE_LOG(LogUWScripting, Warning, TEXT("GetActorProperty: property '%s' not found on actor '%s' or its components"),
			*PropertyName.ToString(), *ActorID);
		return FString();
	}

	FString Result;
	const void* ValuePtr = Prop->ContainerPtrToValuePtr<void>(Container);
	Prop->ExportText_Direct(Result, ValuePtr, ValuePtr, nullptr, PPF_None);
	return Result;
}

// ========== Actor Queries (NEW) ==========

TArray<FString> UUWScriptingSubsystem::GetAllActorIDs(const FString& ClassFilter) const
{
	TArray<FString> Result;
	UWorld* World = GetGameInstance()->GetWorld();
	if (!World) return Result;

	UClass* FilterClass = nullptr;
	if (!ClassFilter.IsEmpty())
	{
		FilterClass = LoadClass<AActor>(nullptr, *ClassFilter);
		if (!FilterClass)
		{
			UE_LOG(LogUWScripting, Warning, TEXT("GetAllActorIDs: class filter not found: %s"), *ClassFilter);
			return Result;
		}
	}

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (FilterClass && !Actor->IsA(FilterClass))
		{
			continue;
		}
		Result.Add(Actor->GetFName().ToString());
	}

	return Result;
}

TArray<FString> UUWScriptingSubsystem::GetActorsInRadius(FVector Center, float Radius) const
{
	TArray<FString> Result;
	UWorld* World = GetGameInstance()->GetWorld();
	if (!World) return Result;

	const float RadiusSq = Radius * Radius;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (FVector::DistSquared(Actor->GetActorLocation(), Center) <= RadiusSq)
		{
			Result.Add(Actor->GetFName().ToString());
		}
	}

	return Result;
}

FString UUWScriptingSubsystem::FindActorByName(const FString& NameSubstring) const
{
	UWorld* World = GetGameInstance()->GetWorld();
	if (!World) return FString();

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		FString ActorName = Actor->GetFName().ToString();
		if (ActorName.Contains(NameSubstring, ESearchCase::IgnoreCase))
		{
			return ActorName;
		}
	}

	return FString();
}

FString UUWScriptingSubsystem::GetActorClass(const FString& ActorID) const
{
	AActor* Actor = FindActorByID(ActorID);
	if (Actor)
	{
		return Actor->GetClass()->GetPathName();
	}
	UE_LOG(LogUWScripting, Warning, TEXT("GetActorClass: actor not found: %s"), *ActorID);
	return FString();
}

// ========== Undo/Redo (NEW) ==========

bool UUWScriptingSubsystem::Undo()
{
	if (FUWCoreDelegates::OnUndoRequested.IsBound())
	{
		bool bResult = FUWCoreDelegates::OnUndoRequested.Execute();
		UE_LOG(LogUWScripting, Log, TEXT("Undo: %s"), bResult ? TEXT("Success") : TEXT("Nothing to undo"));
		return bResult;
	}

	UE_LOG(LogUWScripting, Warning, TEXT("Undo: no handler bound (UWCreator module may not be loaded)"));
	return false;
}

bool UUWScriptingSubsystem::Redo()
{
	if (FUWCoreDelegates::OnRedoRequested.IsBound())
	{
		bool bResult = FUWCoreDelegates::OnRedoRequested.Execute();
		UE_LOG(LogUWScripting, Log, TEXT("Redo: %s"), bResult ? TEXT("Success") : TEXT("Nothing to redo"));
		return bResult;
	}

	UE_LOG(LogUWScripting, Warning, TEXT("Redo: no handler bound (UWCreator module may not be loaded)"));
	return false;
}

// ========== Scene Context (NEW) ==========

FVector UUWScriptingSubsystem::GetCameraLocation() const
{
	UWorld* World = GetGameInstance()->GetWorld();
	if (!World) return FVector::ZeroVector;

	APlayerController* PC = World->GetFirstPlayerController();
	if (PC && PC->PlayerCameraManager)
	{
		return PC->PlayerCameraManager->GetCameraLocation();
	}
	return FVector::ZeroVector;
}

FRotator UUWScriptingSubsystem::GetCameraRotation() const
{
	UWorld* World = GetGameInstance()->GetWorld();
	if (!World) return FRotator::ZeroRotator;

	APlayerController* PC = World->GetFirstPlayerController();
	if (PC && PC->PlayerCameraManager)
	{
		return PC->PlayerCameraManager->GetCameraRotation();
	}
	return FRotator::ZeroRotator;
}

// ========== Game Mode (NEW) ==========

bool UUWScriptingSubsystem::SetGameMode(const FString& GameModeClass)
{
	// SECURITY: restrict the next-level GameMode to NAL-owned classes so a malicious
	// script cannot pivot the session into a relaxed/cheat-friendly mode.
	if (!UWClassAllowlist::IsGameModeAllowed(GameModeClass))
	{
		UE_LOG(LogUWScripting, Warning,
			TEXT("SetGameMode: rejected '%s' — not on the GameMode allowlist"), *GameModeClass);
		return false;
	}

	// Validate the class exists and is a GameModeBase subclass
	UClass* ModeClass = LoadClass<AGameModeBase>(nullptr, *GameModeClass);
	if (!ModeClass)
	{
		UE_LOG(LogUWScripting, Warning, TEXT("SetGameMode: class not found: %s"), *GameModeClass);
		return false;
	}

	// Store for next level transition. The GameInstance or Creator subsystem reads
	// PendingGameModeClass during ServerTravel/OpenLevel and appends it as a URL option:
	//   ?Game=/Script/UWGameplay.UWDeathmatchGameMode
	// After consumption, ClearPendingGameMode() should be called.
	PendingGameModeClass = GameModeClass;

	UE_LOG(LogUWScripting, Log, TEXT("SetGameMode: stored '%s' for next map load (use GetPendingGameModeClass() to consume)"),
		*GameModeClass);
	return true;
}

// ========== Progress Reporting (NEW — for AI Editor streaming) ==========

void UUWScriptingSubsystem::ReportProgress(const FString& Message)
{
	UE_LOG(LogUWScripting, Log, TEXT("[Script Progress] %s"), *Message);
	OnProgress.Broadcast(Message);
}

// ========== Asset Discovery ==========

TArray<FString> UUWScriptingSubsystem::GetSpawnableClasses() const
{
	if (bSpawnableCacheValid)
	{
		return CachedSpawnableClasses;
	}

	CachedSpawnableClasses.Reset();

	// Collect all UW* actor subclasses (lazy, one-time scan)
	for (TObjectIterator<UClass> It; It; ++It)
	{
		UClass* Class = *It;
		if (Class->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated))
		{
			continue;
		}

		// Include classes from UWObjects module (primitives)
		FString ClassName = Class->GetName();
		if (ClassName.StartsWith(TEXT("UW")) && Class->IsChildOf(AActor::StaticClass()))
		{
			CachedSpawnableClasses.Add(Class->GetPathName());
		}
	}

	// Also include common engine actor types
	CachedSpawnableClasses.Add(TEXT("/Script/Engine.AStaticMeshActor"));
	CachedSpawnableClasses.Add(TEXT("/Script/Engine.APointLight"));
	CachedSpawnableClasses.Add(TEXT("/Script/Engine.ASpotLight"));
	CachedSpawnableClasses.Add(TEXT("/Script/Engine.ADirectionalLight"));
	CachedSpawnableClasses.Add(TEXT("/Script/Engine.ACameraActor"));
	CachedSpawnableClasses.Add(TEXT("/Script/Engine.APlayerStart"));

	bSpawnableCacheValid = true;
	UE_LOG(LogUWScripting, Log, TEXT("GetSpawnableClasses: cached %d classes"), CachedSpawnableClasses.Num());

	return CachedSpawnableClasses;
}

TMap<FString, FString> UUWScriptingSubsystem::GetClassProperties(const FString& ClassPath) const
{
	TMap<FString, FString> Result;

	UClass* Class = LoadClass<AActor>(nullptr, *ClassPath);
	if (!Class)
	{
		UE_LOG(LogUWScripting, Warning, TEXT("GetClassProperties: class not found: %s"), *ClassPath);
		return Result;
	}

	// Iterate EditAnywhere/BlueprintReadWrite properties
	for (TFieldIterator<FProperty> PropIt(Class, EFieldIteratorFlags::IncludeSuper); PropIt; ++PropIt)
	{
		FProperty* Prop = *PropIt;

		// Only include properties editable in editor or BP
		if (!Prop->HasAnyPropertyFlags(CPF_Edit | CPF_BlueprintVisible))
		{
			continue;
		}

		// Skip inherited engine properties (too noisy)
		if (Prop->GetOwnerClass() == AActor::StaticClass() ||
			Prop->GetOwnerClass() == UObject::StaticClass())
		{
			continue;
		}

		FString TypeName;
		if (CastField<FBoolProperty>(Prop)) TypeName = TEXT("bool");
		else if (CastField<FIntProperty>(Prop)) TypeName = TEXT("int");
		else if (CastField<FFloatProperty>(Prop)) TypeName = TEXT("float");
		else if (CastField<FDoubleProperty>(Prop)) TypeName = TEXT("double");
		else if (CastField<FStrProperty>(Prop)) TypeName = TEXT("string");
		else if (CastField<FNameProperty>(Prop)) TypeName = TEXT("name");
		else if (CastField<FTextProperty>(Prop)) TypeName = TEXT("text");
		else if (CastField<FEnumProperty>(Prop)) TypeName = TEXT("enum");
		else if (CastField<FStructProperty>(Prop))
		{
			FStructProperty* StructProp = CastField<FStructProperty>(Prop);
			TypeName = FString::Printf(TEXT("struct:%s"), *StructProp->Struct->GetName());
		}
		else TypeName = Prop->GetCPPType();

		Result.Add(Prop->GetName(), TypeName);
	}

	return Result;
}

TArray<FString> UUWScriptingSubsystem::FindAssets(const FString& SearchQuery, int32 MaxResults) const
{
	TArray<FString> Result;

	if (SearchQuery.IsEmpty())
	{
		return Result;
	}

	FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
	IAssetRegistry& AssetRegistry = AssetRegistryModule.Get();

	// Search StaticMesh assets
	TArray<FAssetData> Assets;
	AssetRegistry.GetAssetsByClass(UStaticMesh::StaticClass()->GetClassPathName(), Assets, true);

	for (const FAssetData& Asset : Assets)
	{
		FString AssetName = Asset.AssetName.ToString();
		if (AssetName.Contains(SearchQuery, ESearchCase::IgnoreCase))
		{
			Result.Add(Asset.GetSoftObjectPath().ToString());
			if (Result.Num() >= MaxResults)
			{
				break;
			}
		}
	}

	return Result;
}

// ========== Internal ==========

AActor* UUWScriptingSubsystem::FindActorByID(const FString& ActorID) const
{
	UWorld* World = GetGameInstance()->GetWorld();
	if (!World) return nullptr;

	FName SearchName(*ActorID);

	// Check cache first — O(1) lookup
	if (const TWeakObjectPtr<AActor>* CachedPtr = ActorIDCache.Find(SearchName))
	{
		if (CachedPtr->IsValid())
		{
			return CachedPtr->Get();
		}
		// Stale entry — remove it and fall through to scan
		ActorIDCache.Remove(SearchName);
	}

	// Cache miss — do the full TActorIterator scan and update cache
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->GetFName() == SearchName)
		{
			AActor* Found = *It;
			ActorIDCache.Add(SearchName, Found);
			return Found;
		}
	}
	return nullptr;
}

void UUWScriptingSubsystem::ClearActorCache()
{
	ActorIDCache.Empty();
	ClassPathCache.Empty();
	UE_LOG(LogUWScripting, Log, TEXT("ClearActorCache: actor ID cache and class path cache cleared"));
}

void UUWScriptingSubsystem::InvalidateSpawnableCache()
{
	bSpawnableCacheValid = false;
	CachedSpawnableClasses.Empty();
	UE_LOG(LogUWScripting, Log, TEXT("InvalidateSpawnableCache: spawnable class cache invalidated"));
}
