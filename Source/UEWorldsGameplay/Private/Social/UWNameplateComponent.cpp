// Copyright NALWorlds Team. All Rights Reserved.

#include "Social/UWNameplateComponent.h"
#include "Social/UWSocialSubsystem.h"
#include "Social/UWVoiceChatSubsystem.h"
#include "Moderation/UWModerationSubsystem.h"
#include "Components/WidgetComponent.h"
#include "Blueprint/UserWidget.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Camera/CameraComponent.h"
#include "Net/UnrealNetwork.h"

// Forward declaration for widget interface
class UUWNameplateWidget : public UUserWidget
{
public:
	virtual void UpdateNameplateData(const FUWNameplateData& Data) {}
	virtual void SetDisplayMode(EUWNameplateDisplayMode Mode) {}
	virtual void SetOpacity(float Opacity) {}
};

UUWNameplateComponent::UUWNameplateComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.033f; // ~30 fps
	SetIsReplicatedByDefault(true);
}

void UUWNameplateComponent::BeginPlay()
{
	Super::BeginPlay();

	CreateWidgetComponent();
	ApplyLocalSettings();

	// Get initial data from subsystems
	if (AActor* Owner = GetOwner())
	{
		// Check if this is a player-controlled pawn
		if (APawn* Pawn = Cast<APawn>(Owner))
		{
			if (APlayerState* PS = Pawn->GetPlayerState())
			{
				NameplateData.PlayerID = PS->GetUniqueId().ToString();
				NameplateData.DisplayName = PS->GetPlayerName();
			}
		}
	}

	UpdateWidget();
}

void UUWNameplateComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (WidgetComponent)
	{
		WidgetComponent->DestroyComponent();
		WidgetComponent = nullptr;
	}

	Super::EndPlay(EndPlayReason);
}

void UUWNameplateComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Calculate distance to local player
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (APawn* LocalPawn = PC->GetPawn())
		{
			if (AActor* Owner = GetOwner())
			{
				DistanceToLocalPlayer = FVector::Dist(Owner->GetActorLocation(), LocalPawn->GetActorLocation());
			}
		}
	}

	// Update look-at detection
	if (VisibilityMode == EUWNameplateVisibility::OnLook)
	{
		bool bWasLookedAt = bIsBeingLookedAt;
		bIsBeingLookedAt = CheckLookAt();

		if (bIsBeingLookedAt)
		{
			TimeSinceLookedAt = 0.0f;
		}
		else
		{
			TimeSinceLookedAt += DeltaTime;
		}
	}

	UpdateVisibility();
	UpdateScale();
}

void UUWNameplateComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWNameplateComponent, NameplateData);
}

void UUWNameplateComponent::OnRep_NameplateData()
{
	UpdateWidget();
	OnNameplateDataChanged.Broadcast(NameplateData);
}

void UUWNameplateComponent::SetNameplateData(const FUWNameplateData& Data)
{
	NameplateData = Data;
	UpdateWidget();
	OnNameplateDataChanged.Broadcast(NameplateData);
}

void UUWNameplateComponent::SetDisplayName(const FString& NewName)
{
	NameplateData.DisplayName = NewName;
	UpdateWidget();
}

void UUWNameplateComponent::SetPlayerStatus(EUWPlayerStatus NewStatus, const FString& CustomText)
{
	EUWPlayerStatus OldStatus = NameplateData.Status;
	NameplateData.Status = NewStatus;

	if (NewStatus == EUWPlayerStatus::CustomStatus)
	{
		NameplateData.CustomStatusText = CustomText;
	}

	UpdateWidget();

	if (OldStatus != NewStatus)
	{
		OnPlayerStatusChanged.Broadcast(NewStatus);
	}
}

void UUWNameplateComponent::SetCustomStatus(const FString& StatusText)
{
	SetPlayerStatus(EUWPlayerStatus::CustomStatus, StatusText);
}

void UUWNameplateComponent::SetTrustRank(const FString& RankName, FLinearColor RankColor)
{
	NameplateData.TrustRankName = RankName;
	NameplateData.TrustColor = RankColor;
	UpdateWidget();
}

void UUWNameplateComponent::AddIcon(EUWNameplateIcon Icon)
{
	if (!NameplateData.Icons.Contains(Icon))
	{
		NameplateData.Icons.Add(Icon);
		UpdateWidget();
	}
}

void UUWNameplateComponent::RemoveIcon(EUWNameplateIcon Icon)
{
	if (NameplateData.Icons.Remove(Icon) > 0)
	{
		UpdateWidget();
	}
}

void UUWNameplateComponent::ClearIcons()
{
	NameplateData.Icons.Empty();
	UpdateWidget();
}

bool UUWNameplateComponent::HasIcon(EUWNameplateIcon Icon) const
{
	return NameplateData.Icons.Contains(Icon);
}

void UUWNameplateComponent::AddBadge(const FUWNameplateBadge& Badge)
{
	// Remove if already exists
	RemoveBadge(Badge.BadgeID);

	// Add and sort by priority
	NameplateData.Badges.Add(Badge);
	NameplateData.Badges.Sort([](const FUWNameplateBadge& A, const FUWNameplateBadge& B) {
		return A.Priority > B.Priority;
	});

	UpdateWidget();
}

void UUWNameplateComponent::RemoveBadge(FName BadgeID)
{
	int32 Removed = NameplateData.Badges.RemoveAll([BadgeID](const FUWNameplateBadge& B) {
		return B.BadgeID == BadgeID;
	});

	if (Removed > 0)
	{
		UpdateWidget();
	}
}

void UUWNameplateComponent::ClearBadges()
{
	NameplateData.Badges.Empty();
	UpdateWidget();
}

void UUWNameplateComponent::SetSpeaking(bool bSpeaking, float Level)
{
	bool bWasSpeaking = NameplateData.bIsSpeaking;
	NameplateData.bIsSpeaking = bSpeaking;
	NameplateData.SpeakingLevel = FMath::Clamp(Level, 0.0f, 1.0f);

	// Update voice icon
	if (bSpeaking)
	{
		RemoveIcon(EUWNameplateIcon::Microphone);
		RemoveIcon(EUWNameplateIcon::MicrophoneMuted);
		AddIcon(EUWNameplateIcon::Speaking);
	}
	else if (bWasSpeaking)
	{
		RemoveIcon(EUWNameplateIcon::Speaking);
		AddIcon(EUWNameplateIcon::Microphone);
	}

	UpdateWidget();
}

void UUWNameplateComponent::SetStyle(const FUWNameplateStyle& NewStyle)
{
	NameplateData.Style = NewStyle;
	UpdateWidget();
}

void UUWNameplateComponent::ShowNameplate()
{
	if (!bIsVisible && !bForceState)
	{
		bIsVisible = true;
		if (WidgetComponent)
		{
			WidgetComponent->SetVisibility(true);
		}
		OnNameplateVisibilityChanged.Broadcast(true);
	}
}

void UUWNameplateComponent::HideNameplate()
{
	if (bIsVisible && !bForceState)
	{
		bIsVisible = false;
		if (WidgetComponent)
		{
			WidgetComponent->SetVisibility(false);
		}
		OnNameplateVisibilityChanged.Broadcast(false);
	}
}

void UUWNameplateComponent::SetVisibilityMode(EUWNameplateVisibility Mode)
{
	VisibilityMode = Mode;
	UpdateVisibility();
}

void UUWNameplateComponent::SetForcedVisibility(bool bVisible, bool bForce)
{
	bForceState = bForce;
	bForcedVisibility = bVisible;

	if (bForce)
	{
		bIsVisible = bVisible;
		if (WidgetComponent)
		{
			WidgetComponent->SetVisibility(bVisible);
		}
	}
	else
	{
		UpdateVisibility();
	}
}

void UUWNameplateComponent::SetFriend(bool bIsFriend)
{
	NameplateData.bIsFriend = bIsFriend;

	if (bIsFriend)
	{
		AddIcon(EUWNameplateIcon::Friend);
	}
	else
	{
		RemoveIcon(EUWNameplateIcon::Friend);
		RemoveIcon(EUWNameplateIcon::BestFriend);
	}

	UpdateWidget();
}

void UUWNameplateComponent::SetInParty(bool bInParty)
{
	NameplateData.bIsInParty = bInParty;

	if (bInParty)
	{
		AddIcon(EUWNameplateIcon::PartyMember);
	}
	else
	{
		RemoveIcon(EUWNameplateIcon::PartyMember);
		RemoveIcon(EUWNameplateIcon::PartyLeader);
	}

	UpdateWidget();
}

void UUWNameplateComponent::SetBlocked(bool bBlocked)
{
	NameplateData.bIsBlocked = bBlocked;

	if (bBlocked)
	{
		HideNameplate();
	}
	else
	{
		UpdateVisibility();
	}
}

FUWNameplateSettings UUWNameplateComponent::GetLocalNameplateSettings()
{
	// TODO: Load from save/settings system
	return FUWNameplateSettings();
}

void UUWNameplateComponent::ApplyLocalSettings()
{
	FUWNameplateSettings Settings = GetLocalNameplateSettings();

	// Apply visibility mode from settings
	// This affects how we show OTHER player's nameplates
}

UUserWidget* UUWNameplateComponent::GetNameplateWidget() const
{
	if (WidgetComponent)
	{
		return Cast<UUWNameplateWidget>(WidgetComponent->GetWidget());
	}
	return nullptr;
}

void UUWNameplateComponent::CreateWidgetComponent()
{
	if (WidgetComponent)
	{
		return;
	}

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	WidgetComponent = NewObject<UWidgetComponent>(Owner, UWidgetComponent::StaticClass(), TEXT("NameplateWidget"));
	if (WidgetComponent)
	{
		WidgetComponent->SetupAttachment(Owner->GetRootComponent());
		WidgetComponent->SetRelativeLocation(FVector(0.0f, 0.0f, HeightOffset));
		WidgetComponent->SetWidgetSpace(EWidgetSpace::Screen);
		WidgetComponent->SetDrawSize(FVector2D(300.0f, 100.0f));
		WidgetComponent->SetPivot(FVector2D(0.5f, 1.0f)); // Anchor at bottom center
		WidgetComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);

		if (NameplateWidgetClass)
		{
			WidgetComponent->SetWidgetClass(NameplateWidgetClass);
		}

		WidgetComponent->RegisterComponent();
	}
}

void UUWNameplateComponent::UpdateWidget()
{
	if (UUWNameplateWidget* Widget = Cast<UUWNameplateWidget>(GetNameplateWidget()))
	{
		Widget->UpdateNameplateData(NameplateData);
		Widget->SetDisplayMode(GetCurrentDisplayMode());
		Widget->SetOpacity(GetDistanceOpacity());
	}
}

void UUWNameplateComponent::UpdateVisibility()
{
	if (bForceState)
	{
		return;
	}

	if (NameplateData.bIsBlocked)
	{
		HideNameplate();
		return;
	}

	FUWNameplateSettings Settings = GetLocalNameplateSettings();

	// Check if nameplates are disabled
	if (!Settings.bShowOtherNameplates)
	{
		HideNameplate();
		return;
	}

	// Check friends only mode
	if (Settings.bFriendsOnly && !NameplateData.bIsFriend)
	{
		HideNameplate();
		return;
	}

	// Check distance
	if (DistanceToLocalPlayer > Settings.FadeOutDistance)
	{
		HideNameplate();
		return;
	}

	// Check visibility mode
	bool bShouldShow = false;

	switch (VisibilityMode)
	{
	case EUWNameplateVisibility::Always:
		bShouldShow = true;
		break;

	case EUWNameplateVisibility::OnLook:
		bShouldShow = bIsBeingLookedAt || TimeSinceLookedAt < Settings.LookAtPersistTime;
		break;

	case EUWNameplateVisibility::OnSpeaking:
		bShouldShow = NameplateData.bIsSpeaking;
		break;

	case EUWNameplateVisibility::OnInteract:
		// Would need interaction system integration
		bShouldShow = false;
		break;

	case EUWNameplateVisibility::Never:
		bShouldShow = false;
		break;
	}

	if (bShouldShow)
	{
		ShowNameplate();
	}
	else
	{
		HideNameplate();
	}
}

void UUWNameplateComponent::UpdateScale()
{
	if (!WidgetComponent)
	{
		return;
	}

	FUWNameplateSettings Settings = GetLocalNameplateSettings();

	if (!Settings.bScaleWithDistance)
	{
		return;
	}

	// Calculate scale based on distance
	float NormalizedDistance = FMath::Clamp(
		DistanceToLocalPlayer / Settings.MaxMinimalDistance,
		0.0f, 1.0f
	);

	float Scale = FMath::Lerp(BaseScale, BaseScale * Settings.MinDistanceScale, NormalizedDistance);

	WidgetComponent->SetWorldScale3D(FVector(Scale));
}

EUWNameplateDisplayMode UUWNameplateComponent::GetCurrentDisplayMode() const
{
	FUWNameplateSettings Settings = GetLocalNameplateSettings();

	if (DistanceToLocalPlayer <= Settings.MaxFullDistance)
	{
		return EUWNameplateDisplayMode::Full;
	}
	else if (DistanceToLocalPlayer <= Settings.MaxMinimalDistance)
	{
		return EUWNameplateDisplayMode::Minimal;
	}
	else
	{
		return EUWNameplateDisplayMode::IconsOnly;
	}
}

float UUWNameplateComponent::GetDistanceOpacity() const
{
	FUWNameplateSettings Settings = GetLocalNameplateSettings();

	if (DistanceToLocalPlayer <= Settings.MaxMinimalDistance)
	{
		return 1.0f;
	}

	float FadeRange = Settings.FadeOutDistance - Settings.MaxMinimalDistance;
	if (FadeRange <= 0.0f)
	{
		return 1.0f;
	}

	float FadeProgress = (DistanceToLocalPlayer - Settings.MaxMinimalDistance) / FadeRange;
	return FMath::Clamp(1.0f - FadeProgress, 0.0f, 1.0f);
}

bool UUWNameplateComponent::CheckLookAt() const
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC)
	{
		return false;
	}

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return false;
	}

	FUWNameplateSettings Settings = GetLocalNameplateSettings();

	// Get camera forward vector
	FVector CameraLocation;
	FRotator CameraRotation;
	PC->GetPlayerViewPoint(CameraLocation, CameraRotation);

	FVector CameraForward = CameraRotation.Vector();
	FVector ToNameplate = (Owner->GetActorLocation() + FVector(0, 0, HeightOffset)) - CameraLocation;
	ToNameplate.Normalize();

	// Check angle
	float DotProduct = FVector::DotProduct(CameraForward, ToNameplate);
	float Angle = FMath::RadiansToDegrees(FMath::Acos(DotProduct));

	return Angle <= Settings.LookAtAngle;
}

// ===== UWNameplateHelper =====

FText UUWNameplateHelper::GetStatusDisplayText(EUWPlayerStatus Status)
{
	switch (Status)
	{
	case EUWPlayerStatus::Active:
		return NSLOCTEXT("Nameplate", "StatusActive", "");
	case EUWPlayerStatus::AFK:
		return NSLOCTEXT("Nameplate", "StatusAFK", "AFK");
	case EUWPlayerStatus::Busy:
		return NSLOCTEXT("Nameplate", "StatusBusy", "Do Not Disturb");
	case EUWPlayerStatus::InMenu:
		return NSLOCTEXT("Nameplate", "StatusInMenu", "In Menu");
	case EUWPlayerStatus::InPhoto:
		return NSLOCTEXT("Nameplate", "StatusInPhoto", "Photo Mode");
	case EUWPlayerStatus::Streaming:
		return NSLOCTEXT("Nameplate", "StatusStreaming", "Streaming");
	case EUWPlayerStatus::JoinMe:
		return NSLOCTEXT("Nameplate", "StatusJoinMe", "Join Me!");
	case EUWPlayerStatus::AskMe:
		return NSLOCTEXT("Nameplate", "StatusAskMe", "Ask to Join");
	default:
		return FText::GetEmpty();
	}
}

EUWNameplateIcon UUWNameplateHelper::GetStatusIcon(EUWPlayerStatus Status)
{
	switch (Status)
	{
	case EUWPlayerStatus::AFK:
	case EUWPlayerStatus::InMenu:
		return EUWNameplateIcon::None; // Could have custom icons
	case EUWPlayerStatus::Streaming:
		return EUWNameplateIcon::Verified; // Placeholder
	default:
		return EUWNameplateIcon::None;
	}
}

FLinearColor UUWNameplateHelper::GetTrustRankColor(const FString& RankName)
{
	// VRChat-inspired trust colors
	if (RankName == TEXT("Visitor"))
	{
		return FLinearColor(0.5f, 0.5f, 0.5f); // Gray
	}
	else if (RankName == TEXT("New User"))
	{
		return FLinearColor(0.2f, 0.4f, 1.0f); // Blue
	}
	else if (RankName == TEXT("User"))
	{
		return FLinearColor(0.2f, 0.8f, 0.2f); // Green
	}
	else if (RankName == TEXT("Known User"))
	{
		return FLinearColor(1.0f, 0.5f, 0.0f); // Orange
	}
	else if (RankName == TEXT("Trusted User"))
	{
		return FLinearColor(0.6f, 0.2f, 0.8f); // Purple
	}
	else if (RankName == TEXT("Veteran"))
	{
		return FLinearColor(1.0f, 0.8f, 0.0f); // Gold
	}
	else if (RankName == TEXT("Moderator"))
	{
		return FLinearColor(1.0f, 0.2f, 0.2f); // Red
	}
	else if (RankName == TEXT("Developer"))
	{
		return FLinearColor(0.0f, 0.8f, 0.8f); // Cyan
	}

	return FLinearColor::White;
}
