// Copyright NALWorlds Team. All Rights Reserved.

#include "Metaverse/UWPortal.h"
#include "Character/UWCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "UEWorldsGameplay.h"

AUWPortal::AUWPortal()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	NetworkOptimizationComponent = CreateDefaultSubobject<UUWNetworkOptimizationComponent>(TEXT("NetworkOptimization"));
	NetworkOptimizationComponent->NetworkPreset = EUWNetworkPreset::LowFrequency;

	PortalFrame = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PortalFrame"));
	RootComponent = PortalFrame;

	PortalSurface = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PortalSurface"));
	PortalSurface->SetupAttachment(PortalFrame);
	PortalSurface->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	PortalTrigger = CreateDefaultSubobject<UBoxComponent>(TEXT("PortalTrigger"));
	PortalTrigger->SetupAttachment(PortalFrame);
	PortalTrigger->SetBoxExtent(FVector(50.0f, 100.0f, 150.0f));
	PortalTrigger->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	PortalTrigger->OnComponentBeginOverlap.AddDynamic(this, &AUWPortal::OnPortalOverlapBegin);
	PortalTrigger->OnComponentEndOverlap.AddDynamic(this, &AUWPortal::OnPortalOverlapEnd);
}

void AUWPortal::BeginPlay()
{
	Super::BeginPlay();

	UpdatePortalVisuals();
}

void AUWPortal::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Handle activation animation
	if (PortalState == EUWPortalState::Activating)
	{
		ActivationProgress += DeltaTime / FMath::Max(ActivationTime, 0.01f);
		if (ActivationProgress >= 1.0f)
		{
			ActivationProgress = 1.0f;
			SetPortalState(EUWPortalState::Active);
			K2_OnPortalActivated();
		}
		UpdatePortalVisuals();
	}
	else if (PortalState == EUWPortalState::Deactivating)
	{
		ActivationProgress -= DeltaTime / FMath::Max(ActivationTime, 0.01f);
		if (ActivationProgress <= 0.0f)
		{
			ActivationProgress = 0.0f;
			SetPortalState(EUWPortalState::Inactive);
		}
		UpdatePortalVisuals();
	}
}

void AUWPortal::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWPortal, PortalState);
}

void AUWPortal::OnRep_PortalState()
{
	UpdatePortalVisuals();
}

bool AUWPortal::MeetsRequirements(AActor* Actor) const
{
	if (!Actor)
	{
		return false;
	}

	// Get character (if the actor is a pawn, get the underlying character)
	AUWCharacter* Character = Cast<AUWCharacter>(Actor);
	if (!Character)
	{
		if (APawn* Pawn = Cast<APawn>(Actor))
		{
			Character = Cast<AUWCharacter>(Pawn);
		}
	}

	// Level check - uses "Level" metric on character
	if (RequiredLevel > 0 && Character)
	{
		float CharacterLevel = Character->GetMetricValue(FName("Level"));
		if (CharacterLevel < RequiredLevel)
		{
			UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("Portal %s: %s level %.0f < required %d"),
				*GetName(), *Character->GetName(), CharacterLevel, RequiredLevel);
			return false;
		}
	}

	// Quest check - character must have the quest completed
	if (!RequiredQuestID.IsNone() && Character)
	{
		// Check via character tags (completed quests should add a tag like "Quest.Completed.QuestID")
		FGameplayTag QuestCompletedTag = FGameplayTag::RequestGameplayTag(
			FName(*FString::Printf(TEXT("Quest.Completed.%s"), *RequiredQuestID.ToString())), false);

		if (QuestCompletedTag.IsValid())
		{
			FGameplayTagContainer CharacterTags;
			Character->GetOwnedGameplayTags(CharacterTags);

			if (!CharacterTags.HasTag(QuestCompletedTag))
			{
				UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("Portal %s: %s missing quest %s"),
					*GetName(), *Character->GetName(), *RequiredQuestID.ToString());
				return false;
			}
		}
	}

	// Item check - character must have the item (via tag or inventory system)
	if (!RequiredItemID.IsNone() && Character)
	{
		// Check via character tags (items can add tags like "Item.Has.ItemID")
		FGameplayTag ItemTag = FGameplayTag::RequestGameplayTag(
			FName(*FString::Printf(TEXT("Item.Has.%s"), *RequiredItemID.ToString())), false);

		if (ItemTag.IsValid())
		{
			FGameplayTagContainer CharacterTags;
			Character->GetOwnedGameplayTags(CharacterTags);

			if (!CharacterTags.HasTag(ItemTag))
			{
				UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("Portal %s: %s missing item %s"),
					*GetName(), *Character->GetName(), *RequiredItemID.ToString());
				return false;
			}
		}
	}

	// Required tags check
	if (!RequiredTags.IsEmpty())
	{
		if (IGameplayTagAssetInterface* TagInterface = Cast<IGameplayTagAssetInterface>(Actor))
		{
			FGameplayTagContainer ActorTags;
			TagInterface->GetOwnedGameplayTags(ActorTags);

			if (!ActorTags.HasAll(RequiredTags))
			{
				UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("Portal %s: %s missing required tags"),
					*GetName(), *Actor->GetName());
				return false;
			}
		}
		else
		{
			// Actor doesn't implement tag interface but we have required tags
			return false;
		}
	}

	return true;
}

void AUWPortal::ActivatePortal()
{
	if (PortalState == EUWPortalState::Locked)
	{
		return;
	}

	if (PortalState != EUWPortalState::Active && PortalState != EUWPortalState::Activating)
	{
		SetPortalState(EUWPortalState::Activating);
		UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("Portal %s: Activating"), *GetName());
	}
}

void AUWPortal::DeactivatePortal()
{
	if (PortalState == EUWPortalState::Active || PortalState == EUWPortalState::Activating)
	{
		SetPortalState(EUWPortalState::Deactivating);
		UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("Portal %s: Deactivating"), *GetName());
	}
}

void AUWPortal::LockPortal()
{
	SetPortalState(EUWPortalState::Locked);
	UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("Portal %s: Locked"), *GetName());
}

void AUWPortal::UnlockPortal()
{
	if (PortalState == EUWPortalState::Locked)
	{
		SetPortalState(EUWPortalState::Inactive);
		UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("Portal %s: Unlocked"), *GetName());
	}
}

bool AUWPortal::Travel(AActor* Traveler)
{
	if (!Traveler)
	{
		return false;
	}

	if (PortalState != EUWPortalState::Active)
	{
		return false;
	}

	if (!MeetsRequirements(Traveler))
	{
		return false;
	}

	// Pre-travel event
	if (!K2_OnPreTravel(Traveler))
	{
		return false;
	}

	OnTravelBegin.Broadcast(this, Traveler, Destination);

	// Execute travel
	ExecuteTravel(Traveler);

	return true;
}

void AUWPortal::ExecuteTravel_Implementation(AActor* Traveler)
{
	switch (PortalType)
	{
	case EUWPortalType::LevelTravel:
		ExecuteLevelTravel(Traveler);
		break;

	case EUWPortalType::ServerTravel:
		ExecuteServerTravel(Traveler);
		break;

	case EUWPortalType::InstanceTravel:
		ExecuteInstanceTravel(Traveler);
		break;

	case EUWPortalType::ExternalLink:
		ExecuteExternalLink(Traveler);
		break;
	}
}

void AUWPortal::ExecuteLevelTravel(AActor* Traveler)
{
	if (Destination.TargetLevel.IsNull())
	{
		UE_LOG(LogUEWorldsGameplay, Warning, TEXT("Portal %s: No target level set"), *GetName());
		return;
	}

	const FString LevelName = Destination.TargetLevel.GetAssetName();
	FString Options;

	if (!Destination.SpawnPointTag.IsNone())
	{
		Options = FString::Printf(TEXT("?SpawnPoint=%s"), *Destination.SpawnPointTag.ToString());
	}

	UGameplayStatics::OpenLevel(this, FName(*LevelName), true, Options);

	OnTravelComplete.Broadcast(this, Traveler, Destination);
	UE_LOG(LogUEWorldsGameplay, Log, TEXT("Portal %s: Level travel to %s"), *GetName(), *LevelName);
}

void AUWPortal::ExecuteServerTravel(AActor* Traveler)
{
	if (Destination.ServerAddress.IsEmpty())
	{
		UE_LOG(LogUEWorldsGameplay, Warning, TEXT("Portal %s: No server address set"), *GetName());
		return;
	}

	if (APlayerController* PC = Cast<APlayerController>(Cast<APawn>(Traveler)->GetController()))
	{
		PC->ClientTravel(Destination.ServerAddress, ETravelType::TRAVEL_Absolute);
		OnTravelComplete.Broadcast(this, Traveler, Destination);
		UE_LOG(LogUEWorldsGameplay, Log, TEXT("Portal %s: Server travel to %s"), *GetName(), *Destination.ServerAddress);
	}
}

void AUWPortal::ExecuteInstanceTravel(AActor* Traveler)
{
	// TODO: Implement instance travel via game instance or dedicated system
	UE_LOG(LogUEWorldsGameplay, Log, TEXT("Portal %s: Instance travel to %s (not implemented)"),
		*GetName(), *Destination.InstanceID);
}

void AUWPortal::ExecuteExternalLink(AActor* Traveler)
{
	if (Destination.ExternalURL.IsEmpty())
	{
		return;
	}

	FPlatformProcess::LaunchURL(*Destination.ExternalURL, nullptr, nullptr);
	UE_LOG(LogUEWorldsGameplay, Log, TEXT("Portal %s: External link to %s"), *GetName(), *Destination.ExternalURL);
}

void AUWPortal::SetPortalState(EUWPortalState NewState)
{
	if (PortalState != NewState)
	{
		PortalState = NewState;
		OnPortalStateChanged.Broadcast(this, NewState);
		UpdatePortalVisuals();
	}
}

void AUWPortal::UpdatePortalVisuals()
{
	if (!PortalSurface)
	{
		return;
	}

	// Update portal surface visibility/material based on state
	const bool bVisible = (PortalState == EUWPortalState::Active ||
		PortalState == EUWPortalState::Activating ||
		PortalState == EUWPortalState::Deactivating);

	PortalSurface->SetVisibility(bVisible);

	// Update material parameters for activation progress
	if (UMaterialInstanceDynamic* DynMaterial = Cast<UMaterialInstanceDynamic>(PortalSurface->GetMaterial(0)))
	{
		DynMaterial->SetScalarParameterValue(FName("ActivationProgress"), ActivationProgress);
		DynMaterial->SetVectorParameterValue(FName("PortalColor"), PortalColor);

		// Set state-specific parameters
		float EmissiveIntensity = 1.0f;
		switch (PortalState)
		{
		case EUWPortalState::Inactive:
			EmissiveIntensity = 0.0f;
			break;
		case EUWPortalState::Activating:
		case EUWPortalState::Deactivating:
			EmissiveIntensity = ActivationProgress;
			break;
		case EUWPortalState::Active:
			EmissiveIntensity = 1.0f;
			break;
		case EUWPortalState::Locked:
			EmissiveIntensity = 0.2f;
			break;
		}
		DynMaterial->SetScalarParameterValue(FName("EmissiveIntensity"), EmissiveIntensity);
	}

	// Update frame material for locked state
	if (PortalFrame)
	{
		if (UMaterialInstanceDynamic* FrameMaterial = Cast<UMaterialInstanceDynamic>(PortalFrame->GetMaterial(0)))
		{
			FLinearColor FrameColor = (PortalState == EUWPortalState::Locked) ?
				FLinearColor(1.0f, 0.2f, 0.2f, 1.0f) : PortalColor;
			FrameMaterial->SetVectorParameterValue(FName("FrameColor"), FrameColor);
		}
	}
}

void AUWPortal::OnPortalOverlapBegin(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!OtherActor || !OtherActor->IsA(APawn::StaticClass()))
	{
		return;
	}

	TravelersAtPortal.AddUnique(OtherActor);

	if (bTravelOnOverlap && PortalState == EUWPortalState::Active)
	{
		Travel(OtherActor);
	}
}

void AUWPortal::OnPortalOverlapEnd(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	TravelersAtPortal.Remove(OtherActor);
}
