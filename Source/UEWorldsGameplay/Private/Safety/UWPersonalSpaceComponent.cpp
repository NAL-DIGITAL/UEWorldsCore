// Copyright NALWorlds Team. All Rights Reserved.

#include "Safety/UWPersonalSpaceComponent.h"
#include "Social/UWSocialSubsystem.h"
#include "Moderation/UWModerationSubsystem.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/Engine.h"

UUWPersonalSpaceComponent::UUWPersonalSpaceComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.05f; // 20 fps
}

void UUWPersonalSpaceComponent::BeginPlay()
{
	Super::BeginPlay();

	CreateVisualComponents();

	// Apply initial settings
	if (Settings.bEnabled)
	{
		EnablePersonalSpace();
	}
}

void UUWPersonalSpaceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Clear all effects
	for (auto& Pair : CurrentViolations)
	{
		if (Pair.Value.PlayerActor)
		{
			RemoveEffect(Pair.Value.PlayerActor, Pair.Key);
		}
	}
	CurrentViolations.Empty();

	Super::EndPlay(EndPlayReason);
}

void UUWPersonalSpaceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Update quick shield timer
	if (bQuickShieldActive)
	{
		QuickShieldTimeRemaining -= DeltaTime;
		if (QuickShieldTimeRemaining <= 0.0f)
		{
			DeactivateQuickShield();
		}
	}

	if (!bIsActive)
	{
		return;
	}

	UpdateViolations(DeltaTime);
	UpdateVisualIndicator();
}

void UUWPersonalSpaceComponent::EnablePersonalSpace()
{
	if (bIsActive)
	{
		return;
	}

	bIsActive = true;

	if (TriggerSphere)
	{
		TriggerSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		TriggerSphere->SetSphereRadius(Settings.Radius);
	}

	if (IndicatorMesh && Settings.bShowVisualIndicator)
	{
		IndicatorMesh->SetVisibility(true);
	}

	OnPersonalSpaceModeChanged.Broadcast(Settings.Mode);
}

void UUWPersonalSpaceComponent::DisablePersonalSpace()
{
	if (!bIsActive)
	{
		return;
	}

	// Clear all current effects
	for (auto& Pair : CurrentViolations)
	{
		if (Pair.Value.PlayerActor)
		{
			RemoveEffect(Pair.Value.PlayerActor, Pair.Key);
		}
		OnPersonalSpaceExited.Broadcast(Pair.Key);
	}
	CurrentViolations.Empty();

	bIsActive = false;

	if (TriggerSphere)
	{
		TriggerSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	if (IndicatorMesh)
	{
		IndicatorMesh->SetVisibility(false);
	}

	OnPersonalSpaceModeChanged.Broadcast(EUWPersonalSpaceMode::Disabled);
}

void UUWPersonalSpaceComponent::TogglePersonalSpace()
{
	if (bIsActive)
	{
		DisablePersonalSpace();
	}
	else
	{
		EnablePersonalSpace();
	}
}

void UUWPersonalSpaceComponent::SetSettings(const FUWPersonalSpaceSettings& NewSettings)
{
	Settings = NewSettings;

	if (TriggerSphere)
	{
		TriggerSphere->SetSphereRadius(Settings.Radius);
	}

	if (IndicatorMesh)
	{
		IndicatorMesh->SetVisibility(bIsActive && Settings.bShowVisualIndicator);
	}

	UpdateVisualIndicator();
}

void UUWPersonalSpaceComponent::SetMode(EUWPersonalSpaceMode NewMode)
{
	if (Settings.Mode != NewMode)
	{
		Settings.Mode = NewMode;
		OnPersonalSpaceModeChanged.Broadcast(NewMode);

		// Reapply effects with new mode
		for (auto& Pair : CurrentViolations)
		{
			if (Pair.Value.PlayerActor)
			{
				ApplyEffect(Pair.Value.PlayerActor, Pair.Value);
			}
		}
	}
}

void UUWPersonalSpaceComponent::SetRadius(float NewRadius)
{
	Settings.Radius = FMath::Clamp(NewRadius, 10.0f, 500.0f);

	if (TriggerSphere)
	{
		TriggerSphere->SetSphereRadius(Settings.Radius);
	}

	UpdateVisualIndicator();
}

void UUWPersonalSpaceComponent::AddException(const FString& PlayerID)
{
	Settings.ExceptPlayerIDs.AddUnique(PlayerID);

	// Remove from violations if present
	if (FUWPersonalSpaceViolation* Violation = CurrentViolations.Find(PlayerID))
	{
		if (Violation->PlayerActor)
		{
			RemoveEffect(Violation->PlayerActor, PlayerID);
		}
		CurrentViolations.Remove(PlayerID);
		OnPersonalSpaceExited.Broadcast(PlayerID);
	}
}

void UUWPersonalSpaceComponent::RemoveException(const FString& PlayerID)
{
	Settings.ExceptPlayerIDs.Remove(PlayerID);
}

void UUWPersonalSpaceComponent::ClearExceptions()
{
	Settings.ExceptPlayerIDs.Empty();
}

bool UUWPersonalSpaceComponent::IsPlayerExcepted(const FString& PlayerID) const
{
	return Settings.ExceptPlayerIDs.Contains(PlayerID);
}

TArray<FUWPersonalSpaceViolation> UUWPersonalSpaceComponent::GetPlayersInPersonalSpace() const
{
	TArray<FUWPersonalSpaceViolation> Result;
	CurrentViolations.GenerateValueArray(Result);
	return Result;
}

bool UUWPersonalSpaceComponent::IsPlayerInPersonalSpace(const FString& PlayerID) const
{
	return CurrentViolations.Contains(PlayerID);
}

void UUWPersonalSpaceComponent::ActivateQuickShield(float Duration)
{
	if (bQuickShieldActive)
	{
		// Extend duration
		QuickShieldTimeRemaining = FMath::Max(QuickShieldTimeRemaining, Duration);
		return;
	}

	// Save current settings
	SavedSettings = Settings;

	// Apply maximum protection
	Settings.bEnabled = true;
	Settings.Mode = EUWPersonalSpaceMode::Hide;
	Settings.Target = EUWPersonalSpaceTarget::Everyone;
	Settings.Radius = 150.0f;
	Settings.bMuteVoice = true;
	Settings.bHideNameplates = true;

	bQuickShieldActive = true;
	QuickShieldTimeRemaining = Duration;

	// Ensure active
	if (!bIsActive)
	{
		EnablePersonalSpace();
	}

	// Update trigger radius
	if (TriggerSphere)
	{
		TriggerSphere->SetSphereRadius(Settings.Radius);
	}

	// Play feedback
	if (Settings.bPlayActivationSound)
	{
		// TODO: Play activation sound
	}

	if (Settings.bHapticFeedback)
	{
		if (APlayerController* PC = Cast<APlayerController>(GetOwner()->GetInstigatorController()))
		{
			PC->PlayHapticEffect(nullptr, EControllerHand::Left, 1.0f);
			PC->PlayHapticEffect(nullptr, EControllerHand::Right, 1.0f);
		}
	}
}

void UUWPersonalSpaceComponent::DeactivateQuickShield()
{
	if (!bQuickShieldActive)
	{
		return;
	}

	bQuickShieldActive = false;
	QuickShieldTimeRemaining = 0.0f;

	// Restore saved settings
	SetSettings(SavedSettings);

	if (!SavedSettings.bEnabled)
	{
		DisablePersonalSpace();
	}
}

void UUWPersonalSpaceComponent::CreateVisualComponents()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	// Create trigger sphere
	TriggerSphere = NewObject<USphereComponent>(Owner, USphereComponent::StaticClass(), TEXT("PersonalSpaceTrigger"));
	if (TriggerSphere)
	{
		TriggerSphere->SetupAttachment(Owner->GetRootComponent());
		TriggerSphere->SetSphereRadius(Settings.Radius);
		TriggerSphere->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
		TriggerSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		TriggerSphere->SetGenerateOverlapEvents(true);

		TriggerSphere->OnComponentBeginOverlap.AddDynamic(this, &UUWPersonalSpaceComponent::OnTriggerBeginOverlap);
		TriggerSphere->OnComponentEndOverlap.AddDynamic(this, &UUWPersonalSpaceComponent::OnTriggerEndOverlap);

		TriggerSphere->RegisterComponent();
	}

	// Create visual indicator (sphere mesh)
	IndicatorMesh = NewObject<UStaticMeshComponent>(Owner, UStaticMeshComponent::StaticClass(), TEXT("PersonalSpaceIndicator"));
	if (IndicatorMesh)
	{
		IndicatorMesh->SetupAttachment(Owner->GetRootComponent());

		// Load sphere mesh
		static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere"));
		if (SphereMesh.Succeeded())
		{
			IndicatorMesh->SetStaticMesh(SphereMesh.Object);
		}

		// Create and apply material
		UMaterial* BaseMaterial = LoadObject<UMaterial>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial"));
		if (BaseMaterial)
		{
			IndicatorMaterial = UMaterialInstanceDynamic::Create(BaseMaterial, this);
			IndicatorMaterial->SetVectorParameterValue(TEXT("Color"), Settings.IndicatorColor);
			IndicatorMesh->SetMaterial(0, IndicatorMaterial);
		}

		IndicatorMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		IndicatorMesh->SetVisibility(false);
		IndicatorMesh->SetCastShadow(false);

		float Scale = Settings.Radius / 50.0f; // Default sphere is 100 units diameter
		IndicatorMesh->SetWorldScale3D(FVector(Scale));

		IndicatorMesh->RegisterComponent();
	}
}

void UUWPersonalSpaceComponent::UpdateVisualIndicator()
{
	if (!IndicatorMesh || !Settings.bShowVisualIndicator)
	{
		return;
	}

	// Update scale
	float Scale = Settings.Radius / 50.0f;
	IndicatorMesh->SetWorldScale3D(FVector(Scale));

	// Update color based on violations
	if (IndicatorMaterial)
	{
		FLinearColor Color = Settings.IndicatorColor;

		// Intensify color when there are violations
		if (CurrentViolations.Num() > 0)
		{
			Color = FLinearColor(1.0f, 0.2f, 0.2f, 0.5f);
		}

		// Quick shield gets different color
		if (bQuickShieldActive)
		{
			Color = FLinearColor(1.0f, 0.8f, 0.0f, 0.6f);
		}

		IndicatorMaterial->SetVectorParameterValue(TEXT("Color"), Color);
	}
}

void UUWPersonalSpaceComponent::UpdateViolations(float DeltaTime)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	FVector OwnerLocation = Owner->GetActorLocation();

	// Update existing violations
	for (auto It = CurrentViolations.CreateIterator(); It; ++It)
	{
		FUWPersonalSpaceViolation& Violation = It.Value();

		if (!Violation.PlayerActor || !IsValid(Violation.PlayerActor))
		{
			// Actor no longer valid, remove
			OnPersonalSpaceExited.Broadcast(It.Key());
			It.RemoveCurrent();
			continue;
		}

		// Update distance
		float NewDistance = FVector::Dist(OwnerLocation, Violation.PlayerActor->GetActorLocation());
		Violation.Distance = NewDistance;
		Violation.TimeInside += DeltaTime;

		// Check if outside radius now
		if (NewDistance > Settings.Radius)
		{
			RemoveEffect(Violation.PlayerActor, It.Key());
			OnPersonalSpaceExited.Broadcast(It.Key());
			It.RemoveCurrent();
			continue;
		}

		// Check activation delay
		if (Violation.TimeInside >= Settings.ActivationDelay && !Violation.bIsBlocked)
		{
			Violation.bIsBlocked = true;
			ApplyEffect(Violation.PlayerActor, Violation);
			OnPersonalSpaceBlocked.Broadcast(Violation);
		}
	}
}

bool UUWPersonalSpaceComponent::ShouldAffectPlayer(AActor* PlayerActor, const FString& PlayerID) const
{
	// Check exceptions
	if (IsPlayerExcepted(PlayerID))
	{
		return false;
	}

	// Check target setting
	switch (Settings.Target)
	{
	case EUWPersonalSpaceTarget::Everyone:
		return true;

	case EUWPersonalSpaceTarget::StrangersOnly:
		return !IsPlayerFriend(PlayerID);

	case EUWPersonalSpaceTarget::NonTrusted:
		{
			FName TrustRank = GetPlayerTrustRank(PlayerID);
			// Check if they meet the minimum trust rank
			// For simplicity, this is a basic check
			return TrustRank != Settings.MinTrustRank;
		}

	case EUWPersonalSpaceTarget::Custom:
		// Custom list would be handled by exceptions
		return true;

	default:
		return true;
	}
}

void UUWPersonalSpaceComponent::ApplyEffect(AActor* PlayerActor, const FUWPersonalSpaceViolation& Violation)
{
	if (!PlayerActor)
	{
		return;
	}

	switch (Settings.Mode)
	{
	case EUWPersonalSpaceMode::Soft:
		// Just visual indicator, no effect
		break;

	case EUWPersonalSpaceMode::Push:
		// TODO: Apply gentle push force
		break;

	case EUWPersonalSpaceMode::Block:
		// TODO: Enable collision to block movement
		break;

	case EUWPersonalSpaceMode::Hide:
		// Hide the player
		PlayerActor->SetActorHiddenInGame(true);

		// Also hide voice if enabled
		if (Settings.bMuteVoice)
		{
			// TODO: Mute player's voice locally
		}

		// Hide nameplate if enabled
		if (Settings.bHideNameplates)
		{
			// TODO: Hide player's nameplate
		}
		break;

	default:
		break;
	}

	// Play activation feedback
	if (Settings.bPlayActivationSound)
	{
		// TODO: Play sound
	}

	if (Settings.bHapticFeedback)
	{
		if (AActor* Owner = GetOwner())
		{
			if (APlayerController* PC = Cast<APlayerController>(Owner->GetInstigatorController()))
			{
				// Light haptic pulse
				PC->PlayHapticEffect(nullptr, EControllerHand::Left, 0.3f);
			}
		}
	}
}

void UUWPersonalSpaceComponent::RemoveEffect(AActor* PlayerActor, const FString& PlayerID)
{
	if (!PlayerActor)
	{
		return;
	}

	switch (Settings.Mode)
	{
	case EUWPersonalSpaceMode::Hide:
		// Unhide the player
		PlayerActor->SetActorHiddenInGame(false);

		// Restore voice
		if (Settings.bMuteVoice)
		{
			// TODO: Unmute player's voice
		}

		// Restore nameplate
		if (Settings.bHideNameplates)
		{
			// TODO: Show player's nameplate
		}
		break;

	default:
		break;
	}
}

FString UUWPersonalSpaceComponent::GetPlayerIDFromActor(AActor* Actor) const
{
	if (APawn* Pawn = Cast<APawn>(Actor))
	{
		if (APlayerState* PS = Pawn->GetPlayerState())
		{
			return PS->GetUniqueId().ToString();
		}
	}
	return FString();
}

bool UUWPersonalSpaceComponent::IsPlayerFriend(const FString& PlayerID) const
{
	UGameInstance* GI = GetWorld()->GetGameInstance();
	if (GI)
	{
		if (UUWSocialSubsystem* Social = GI->GetSubsystem<UUWSocialSubsystem>())
		{
			return Social->IsFriend(PlayerID);
		}
	}
	return false;
}

FName UUWPersonalSpaceComponent::GetPlayerTrustRank(const FString& PlayerID) const
{
	UGameInstance* GI = GetWorld()->GetGameInstance();
	if (GI)
	{
		if (UUWModerationSubsystem* Moderation = GI->GetSubsystem<UUWModerationSubsystem>())
		{
			return Moderation->GetPlayerTrustRank(PlayerID);
		}
	}
	return NAME_None;
}

void UUWPersonalSpaceComponent::OnTriggerBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!bIsActive)
	{
		return;
	}

	// Ignore self
	if (OtherActor == GetOwner())
	{
		return;
	}

	// Only care about other pawns/characters
	if (!OtherActor->IsA<APawn>())
	{
		return;
	}

	FString PlayerID = GetPlayerIDFromActor(OtherActor);
	if (PlayerID.IsEmpty())
	{
		return;
	}

	// Check if should affect this player
	if (!ShouldAffectPlayer(OtherActor, PlayerID))
	{
		return;
	}

	// Create violation entry
	FUWPersonalSpaceViolation Violation;
	Violation.PlayerID = PlayerID;
	Violation.PlayerActor = OtherActor;
	Violation.Distance = FVector::Dist(GetOwner()->GetActorLocation(), OtherActor->GetActorLocation());
	Violation.TimeInside = 0.0f;
	Violation.bIsBlocked = false;

	CurrentViolations.Add(PlayerID, Violation);

	OnPersonalSpaceEntered.Broadcast(Violation);

	// Immediate effect if no delay
	if (Settings.ActivationDelay <= 0.0f)
	{
		Violation.bIsBlocked = true;
		CurrentViolations[PlayerID].bIsBlocked = true;
		ApplyEffect(OtherActor, Violation);
		OnPersonalSpaceBlocked.Broadcast(Violation);
	}
}

void UUWPersonalSpaceComponent::OnTriggerEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (!OtherActor)
	{
		return;
	}

	FString PlayerID = GetPlayerIDFromActor(OtherActor);
	if (PlayerID.IsEmpty())
	{
		return;
	}

	if (FUWPersonalSpaceViolation* Violation = CurrentViolations.Find(PlayerID))
	{
		if (Violation->bIsBlocked)
		{
			RemoveEffect(OtherActor, PlayerID);
		}

		CurrentViolations.Remove(PlayerID);
		OnPersonalSpaceExited.Broadcast(PlayerID);
	}
}
