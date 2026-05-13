// Copyright NALWorlds Team. All Rights Reserved.

#include "Incremental/UWClickerComponent.h"

#include "Incremental/UWIncrementalSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

UUWClickerComponent::UUWClickerComponent()
{
	// We need a tick only when auto-clicker is on. Component starts ticking
	// disabled and SetComponentTickEnabled in BeginPlay flips it based on config.
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UUWClickerComponent::BeginPlay()
{
	Super::BeginPlay();
	SetComponentTickEnabled(bAutoClickerEnabled);
}

void UUWClickerComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CachedSubsystem.Reset();
	Super::EndPlay(EndPlayReason);
}

void UUWClickerComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bAutoClickerEnabled || AutoClickerTarget.IsNone() || AutoClickerRate <= 0.0f)
	{
		// Skip the accumulator entirely so re-enabling later doesn't trigger a burst of clicks.
		AutoClickerAccumulator = 0.0f;
		return;
	}

	AutoClickerAccumulator += DeltaTime;
	const float Period = 1.0f / AutoClickerRate;

	// Multiple clicks in one frame are possible when the frame is long; we cap
	// to a sane limit so a hitched frame doesn't spam thousands of clicks.
	int32 ClicksThisFrame = 0;
	while (AutoClickerAccumulator >= Period && ClicksThisFrame < 16)
	{
		AutoClickerAccumulator -= Period;
		OnClick(AutoClickerTarget);
		++ClicksThisFrame;
	}
	if (ClicksThisFrame == 16)
	{
		AutoClickerAccumulator = 0.0f;
	}
}

bool UUWClickerComponent::OnClick(FName GeneratorID)
{
	UUWIncrementalSubsystem* Subsystem = GetSubsystem();
	if (!Subsystem)
	{
		return false;
	}
	const bool bAccepted = Subsystem->ApplyManualClick(GeneratorID, ClickPowerMultiplier);
	if (bAccepted)
	{
		OnClicked.Broadcast(GeneratorID);
	}
	return bAccepted;
}

UUWIncrementalSubsystem* UUWClickerComponent::GetSubsystem() const
{
	if (CachedSubsystem.IsValid())
	{
		return CachedSubsystem.Get();
	}
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return nullptr;
	}
	const UWorld* World = Owner->GetWorld();
	if (!World)
	{
		return nullptr;
	}
	UGameInstance* GI = World->GetGameInstance();
	if (!GI)
	{
		return nullptr;
	}
	UUWIncrementalSubsystem* Resolved = GI->GetSubsystem<UUWIncrementalSubsystem>();
	CachedSubsystem = Resolved;
	return Resolved;
}
