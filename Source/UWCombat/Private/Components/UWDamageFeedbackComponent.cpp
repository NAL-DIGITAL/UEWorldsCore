// Copyright NALWorlds Team. All Rights Reserved.

#include "Components/UWDamageFeedbackComponent.h"
#include "Core/UWCoreDelegates.h"
#include "Blueprint/UserWidget.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

UUWDamageFeedbackComponent::UUWDamageFeedbackComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UUWDamageFeedbackComponent::BeginPlay()
{
	Super::BeginPlay();

	// Subscribe to cross-module damage visual delegate (publisher: AUWCharacter in UWCharacter module)
	FUWCoreDelegates::OnDamageVisualRequested.AddUObject(this, &UUWDamageFeedbackComponent::HandleDamageVisualRequested);
}

void UUWDamageFeedbackComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	FUWCoreDelegates::OnDamageVisualRequested.RemoveAll(this);
	Super::EndPlay(EndPlayReason);
}

void UUWDamageFeedbackComponent::HandleDamageVisualRequested(AActor* Target, float FinalDamage, const FUWDamageContext& Context)
{
	if (Target == GetOwner())
	{
		ShowDamageReceived(Context, FinalDamage);
	}
}

void UUWDamageFeedbackComponent::ShowDamageReceived(const FUWDamageContext& Context, float FinalDamage)
{
	if (FinalDamage <= 0.0f)
	{
		return;
	}

	// Show hit direction indicator toward the damage source
	AActor* DamageCauser = Context.DamageCauser.Get();
	if (DamageCauser)
	{
		ShowHitDirectionIndicator(DamageCauser->GetActorLocation());
	}
	else if (!Context.HitLocation.IsZero())
	{
		ShowHitDirectionIndicator(Context.HitLocation);
	}

	// Show damage number at the hit location
	const FVector SpawnLocation = Context.HitLocation.IsZero()
		? GetOwner()->GetActorLocation() + FVector(0.0f, 0.0f, 100.0f)
		: Context.HitLocation;

	const bool bCritical = Context.DamageTags.HasTagExact(
		FGameplayTag::RequestGameplayTag(FName("Damage.Critical"), false));

	SpawnDamageNumber(FinalDamage, SpawnLocation, bCritical);
}

void UUWDamageFeedbackComponent::ShowDamageDealt(const FUWDamageContext& Context, float FinalDamage)
{
	if (FinalDamage <= 0.0f)
	{
		return;
	}

	// Show damage number at the target/hit location
	const FVector SpawnLocation = Context.HitLocation.IsZero()
		? GetOwner()->GetActorLocation() + FVector(0.0f, 0.0f, 100.0f)
		: Context.HitLocation;

	const bool bCritical = Context.DamageTags.HasTagExact(
		FGameplayTag::RequestGameplayTag(FName("Damage.Critical"), false));

	SpawnDamageNumber(FinalDamage, SpawnLocation, bCritical);
}

void UUWDamageFeedbackComponent::SpawnDamageNumber(float Damage, FVector WorldLocation, bool bCritical)
{
	if (!DamageNumberWidgetClass)
	{
		return;
	}

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	// Only show for locally controlled pawns
	APawn* OwnerPawn = Cast<APawn>(Owner);
	if (!OwnerPawn || !OwnerPawn->IsLocallyControlled())
	{
		return;
	}

	APlayerController* PC = Cast<APlayerController>(OwnerPawn->GetController());
	if (!PC)
	{
		return;
	}

	UUserWidget* Widget = CreateWidget<UUserWidget>(PC, DamageNumberWidgetClass);
	if (!Widget)
	{
		return;
	}

	// The widget is responsible for its own animation, positioning, and removal.
	// We pass data through the widget's exposed properties or via a setup interface.
	// For now, add it to the viewport — the widget blueprint handles the rest.
	Widget->AddToViewport();
}

void UUWDamageFeedbackComponent::ShowHitDirectionIndicator(FVector DamageSourceLocation)
{
	if (!HitDirectionWidgetClass)
	{
		return;
	}

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	APawn* OwnerPawn = Cast<APawn>(Owner);
	if (!OwnerPawn || !OwnerPawn->IsLocallyControlled())
	{
		return;
	}

	APlayerController* PC = Cast<APlayerController>(OwnerPawn->GetController());
	if (!PC)
	{
		return;
	}

	// Calculate the angle from the owner's forward vector to the damage source
	const FVector OwnerLocation = Owner->GetActorLocation();
	const FVector ToSource = (DamageSourceLocation - OwnerLocation).GetSafeNormal2D();
	const FVector Forward = Owner->GetActorForwardVector().GetSafeNormal2D();

	const float DotProduct = FVector::DotProduct(Forward, ToSource);
	const float CrossZ = FVector::CrossProduct(Forward, ToSource).Z;
	const float AngleDegrees = FMath::RadiansToDegrees(FMath::Atan2(CrossZ, DotProduct));

	// Create the indicator widget — the widget blueprint uses the angle to position/rotate itself
	UUserWidget* Widget = CreateWidget<UUserWidget>(PC, HitDirectionWidgetClass);
	if (!Widget)
	{
		return;
	}

	// The widget should read the angle from its owning component or we set it directly.
	// For a clean API, the widget blueprint is expected to call GetOwner() and compute angle,
	// or expose a "SetAngle" function. We add to viewport and let the widget handle display.
	Widget->AddToViewport();
}
