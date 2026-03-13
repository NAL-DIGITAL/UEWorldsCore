// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWGameInstance.h"
#include "Core/UWSubsystem.h"
#include "UWCommonUI.h"

UUWGameInstance::UUWGameInstance(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UUWGameInstance::Init()
{
	Super::Init();

	UE_LOG(LogUWCommonUI, Log, TEXT("UWGameInstance initializing"));

	// Subscribe to world lifecycle events
	FWorldDelegates::OnPostWorldCreation.AddUObject(this, &UUWGameInstance::OnWorldBeginPlay);
	FWorldDelegates::OnWorldBeginTearDown.AddUObject(this, &UUWGameInstance::OnWorldBeginTearDown);
}

void UUWGameInstance::Shutdown()
{
	FWorldDelegates::OnPostWorldCreation.RemoveAll(this);
	FWorldDelegates::OnWorldBeginTearDown.RemoveAll(this);

	UE_LOG(LogUWCommonUI, Log, TEXT("UWGameInstance shutting down"));

	Super::Shutdown();
}

UUWSubsystem* UUWGameInstance::GetUWSubsystem() const
{
	return GetSubsystem<UUWSubsystem>();
}

void UUWGameInstance::OnWorldLoaded_Implementation(UWorld* World)
{
	// Blueprint can override for custom initialization
}

void UUWGameInstance::OnWorldUnloaded_Implementation(UWorld* World)
{
	// Blueprint can override for custom cleanup
}

void UUWGameInstance::OnWorldBeginPlay(UWorld* World)
{
	if (World && World->WorldType == EWorldType::Game)
	{
		OnWorldLoaded(World);
	}
}

void UUWGameInstance::OnWorldBeginTearDown(UWorld* World)
{
	if (World && World->WorldType == EWorldType::Game)
	{
		OnWorldUnloaded(World);
	}
}
