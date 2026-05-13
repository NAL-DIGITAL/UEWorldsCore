// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWPetEgg.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

// NOTE: We deliberately do NOT include the Pet School subsystem here — UWObjects
// must not depend on UWAI directly (UWObjects sits below UWAI in the module
// graph and UWAI already depends on UWObjects transitively via UWInventory).
// Calling UUWPetSchoolSubsystem::RegisterEgg(this) from BeginPlay would
// introduce a cycle.  Instead we drive the subsystem through the
// UWGameplayMessageSubsystem channel "UW.Pet.Action.Hatched", which the
// subsystem listens to in Initialize() (see UWPetSchoolSubsystem.cpp).
//
// The subsystem's HandleEggHatchedMessage() handler synthesises a transient
// FUWEggInstance from the message metadata when no pre-registered entry
// exists, so the RegisterEgg call site is effectively covered without a
// direct dependency.
//
// TODO[STUB:agent] Optional improvement: when FUWCoreDelegates gains a
// dedicated OnPetEggSpawned multicast (publisher: UWObjects, subscriber:
// UWAI), broadcast EggID + SpeciesID + OwnerID from BeginPlay so the
// subsystem can register the in-progress egg eagerly instead of recovering
// from the hatch event.  Not required for the current feature set.
#include "Core/UWGameplayMessageSubsystem.h"
#include "Core/UWPetGameplayTags.h"

AUWPetEgg::AUWPetEgg()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	bReplicates = true;
	SetReplicatingMovement(true);

	EggMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("EggMesh"));
	if (EggMesh)
	{
		EggMesh->SetMobility(EComponentMobility::Movable);
		EggMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		RootComponent = EggMesh;
	}
}

void AUWPetEgg::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		HatchProgress = FMath::Clamp(HatchProgress, 0.f, 1.f);
	}
}

void AUWPetEgg::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!HasAuthority())
	{
		return;
	}

	if (HatchProgress >= 1.f)
	{
		return;
	}

	const float Duration = FMath::Max(HatchDurationSeconds, 1.f);
	HatchProgress = FMath::Min(1.f, HatchProgress + (DeltaTime / Duration));

	if (HatchProgress >= 1.f)
	{
		Hatch();
	}
}

void AUWPetEgg::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWPetEgg, SpeciesID);
	DOREPLIFETIME(AUWPetEgg, HatchDurationSeconds);
	DOREPLIFETIME(AUWPetEgg, HatchProgress);
}

void AUWPetEgg::FastForward_Implementation(float ElapsedSeconds)
{
	if (!HasAuthority())
	{
		return;
	}

	if (HatchProgress >= 1.f)
	{
		return;
	}

	const float Duration = FMath::Max(HatchDurationSeconds, 1.f);
	HatchProgress = FMath::Min(1.f, HatchProgress + (ElapsedSeconds / Duration));

	if (HatchProgress >= 1.f)
	{
		Hatch();
	}
}

float AUWPetEgg::GetMaxOfflineSeconds_Implementation() const
{
	return 7.f * 86400.f; // 7 days
}

void AUWPetEgg::Hatch()
{
	if (!HasAuthority())
	{
		return;
	}

	HatchProgress = 1.f;

	// Build a signal payload carrying egg + species identity.  The Pet School
	// subsystem promotes the egg → baby pet on receipt.
	FUWSignalPayload Payload;
	Payload.SignalName = TEXT("OnHatched");
	Payload.Value = 1.f;
	Payload.bBoolValue = true;
	Payload.Location = GetActorLocation();
	Payload.RelatedActor = this;
	Payload.CustomStrings.Add(TEXT("EggID"), GetName());
	Payload.CustomStrings.Add(TEXT("SpeciesID"), SpeciesID.ToString());

	// 1) Signal-system broadcast to wired primitives (legacy/Lua wiring)
	SendSignal(TEXT("OnHatched"), Payload);

	// 2) Tag-channel broadcast for the subsystem listener.
	if (UWorld* World = GetWorld())
	{
		if (UGameInstance* GI = World->GetGameInstance())
		{
			if (UUWGameplayMessageSubsystem* Bus = GI->GetSubsystem<UUWGameplayMessageSubsystem>())
			{
				FUWGameplayMessage Message;
				Message.Channel = UWTags::Pet_Action_Hatched;
				Message.Source = this;
				Message.Location = GetActorLocation();
				Message.bFlag = true;
				Message.Metadata.Add(TEXT("EggID"), GetName());
				Message.Metadata.Add(TEXT("SpeciesID"), SpeciesID.ToString());
				Bus->BroadcastMessage(UWTags::Pet_Action_Hatched, Message);
			}
		}
	}

	K2_OnHatched();

	// Egg is consumed. Defer destruction by one frame so signal listeners can
	// safely pull state from the actor before it disappears.
	if (UWorld* W = GetWorld())
	{
		FTimerHandle TempHandle;
		W->GetTimerManager().SetTimer(TempHandle, FTimerDelegate::CreateLambda([WeakSelf = TWeakObjectPtr<AUWPetEgg>(this)]()
		{
			if (WeakSelf.IsValid())
			{
				WeakSelf->Destroy();
			}
		}), 0.1f, false);
	}
}

void AUWPetEgg::OnRep_HatchProgress()
{
	K2_OnProgressUpdated(HatchProgress);
}
