// Copyright NALWorlds Team. All Rights Reserved.

#include "Social/UWNameplateComponent.h"
#include "UEWorldsGameplay.h"
#include "Components/WidgetComponent.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"

UUWNameplateComponent::UUWNameplateComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.1f; // 10 Hz visibility checks
	SetIsReplicatedByDefault(true);
}

void UUWNameplateComponent::BeginPlay()
{
	Super::BeginPlay();
	CreateWidget();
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
	UpdateVisibility();
}

void UUWNameplateComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWNameplateComponent, NameplateConfig);
	DOREPLIFETIME(UUWNameplateComponent, HealthPercent);
}

// ========================================================================
// Public API
// ========================================================================

void UUWNameplateComponent::SetDisplayName(const FText& NewName)
{
	NameplateConfig.DisplayName = NewName;
	RefreshWidget();
	OnNameplateConfigChanged.Broadcast(NameplateConfig);
}

void UUWNameplateComponent::SetTitle(const FText& NewTitle)
{
	NameplateConfig.Title = NewTitle;
	RefreshWidget();
	OnNameplateConfigChanged.Broadcast(NameplateConfig);
}

void UUWNameplateComponent::SetNameplateStyle(EUWNameplateStyle NewStyle)
{
	NameplateConfig.Style = NewStyle;
	RefreshWidget();
	OnNameplateConfigChanged.Broadcast(NameplateConfig);
}

void UUWNameplateComponent::SetVisibilityMode(EUWNameplateVisibility NewVisibility)
{
	NameplateConfig.Visibility = NewVisibility;
	UpdateVisibility();
}

void UUWNameplateComponent::SetHealthPercent(float Percent)
{
	HealthPercent = FMath::Clamp(Percent, 0.0f, 1.0f);
	RefreshWidget();
}

void UUWNameplateComponent::SetNameplateVisible(bool bVisible)
{
	bForceHidden = !bVisible;
	UpdateVisibility();
}

bool UUWNameplateComponent::IsNameplateVisible() const
{
	if (bForceHidden)
	{
		return false;
	}

	if (!WidgetComponent)
	{
		return false;
	}

	return WidgetComponent->IsVisible();
}

void UUWNameplateComponent::SetNameplateConfig(const FUWNameplateConfig& NewConfig)
{
	NameplateConfig = NewConfig;
	RefreshWidget();
	OnNameplateConfigChanged.Broadcast(NameplateConfig);
}

// ========================================================================
// Replication
// ========================================================================

void UUWNameplateComponent::OnRep_NameplateConfig()
{
	RefreshWidget();
	OnNameplateConfigChanged.Broadcast(NameplateConfig);
	K2_OnNameplateUpdated();
}

// ========================================================================
// Internal
// ========================================================================

void UUWNameplateComponent::UpdateVisibility()
{
	if (!WidgetComponent || !GetOwner())
	{
		return;
	}

	if (bForceHidden || NameplateConfig.Visibility == EUWNameplateVisibility::Never)
	{
		WidgetComponent->SetVisibility(false);
		return;
	}

	if (NameplateConfig.Visibility == EUWNameplateVisibility::Always)
	{
		WidgetComponent->SetVisibility(true);
		return;
	}

	// Need a local player controller for distance/look-at checks
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC)
	{
		WidgetComponent->SetVisibility(false);
		return;
	}

	// Don't show nameplate for the owning player's own pawn
	if (GetOwner() == PC->GetPawn())
	{
		WidgetComponent->SetVisibility(false);
		return;
	}

	const FVector OwnerLocation = GetOwner()->GetActorLocation();
	FVector ViewLocation;
	FRotator ViewRotation;
	PC->GetPlayerViewPoint(ViewLocation, ViewRotation);

	const float Distance = FVector::Dist(ViewLocation, OwnerLocation);

	if (Distance > NameplateConfig.MaxVisibleDistance)
	{
		WidgetComponent->SetVisibility(false);
		return;
	}

	if (NameplateConfig.Visibility == EUWNameplateVisibility::OnLook)
	{
		const FVector ToOwner = (OwnerLocation - ViewLocation).GetSafeNormal();
		const FVector ViewDir = ViewRotation.Vector();
		const float Dot = FVector::DotProduct(ViewDir, ToOwner);

		// Require roughly looking at the actor (within ~30 degrees)
		if (Dot < 0.866f)
		{
			WidgetComponent->SetVisibility(false);
			return;
		}
	}

	WidgetComponent->SetVisibility(true);
}

void UUWNameplateComponent::CreateWidget()
{
	if (!GetOwner())
	{
		return;
	}

	// Create a widget component and attach it above the actor
	WidgetComponent = NewObject<UWidgetComponent>(GetOwner(), NAME_None);
	if (!WidgetComponent)
	{
		return;
	}

	WidgetComponent->SetupAttachment(GetOwner()->GetRootComponent());
	WidgetComponent->SetRelativeLocation(FVector(0.0f, 0.0f, NameplateConfig.VerticalOffset));
	WidgetComponent->SetWidgetSpace(EWidgetSpace::Screen);
	WidgetComponent->SetDrawSize(FVector2D(200.0f * NameplateConfig.Scale, 50.0f * NameplateConfig.Scale));
	WidgetComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WidgetComponent->RegisterComponent();

	if (NameplateWidgetClass)
	{
		WidgetComponent->SetWidgetClass(NameplateWidgetClass);
	}

	RefreshWidget();
}

void UUWNameplateComponent::RefreshWidget()
{
	if (!WidgetComponent)
	{
		return;
	}

	WidgetComponent->SetRelativeLocation(FVector(0.0f, 0.0f, NameplateConfig.VerticalOffset));
	WidgetComponent->SetDrawSize(FVector2D(200.0f * NameplateConfig.Scale, 50.0f * NameplateConfig.Scale));

	// Widget data is typically pushed to the widget via interface or properties
	// The actual widget class reads from the component's NameplateConfig and HealthPercent
}
