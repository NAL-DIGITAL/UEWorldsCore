// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWBuffShrine.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "GameplayEffect.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UWObjects.h"

AUWBuffShrine::AUWBuffShrine()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	ShrineMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShrineMesh"));
	ShrineMesh->SetupAttachment(Root);
	ShrineMesh->SetCollisionProfileName(TEXT("BlockAll"));

	InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionBox"));
	InteractionBox->SetupAttachment(Root);
	InteractionBox->SetBoxExtent(FVector(150.0f, 150.0f, 150.0f));
	InteractionBox->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	InteractionBox->SetGenerateOverlapEvents(true);
}

void AUWBuffShrine::BeginPlay()
{
	Super::BeginPlay();
}

void AUWBuffShrine::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWBuffShrine, bOnCooldown);
	DOREPLIFETIME(AUWBuffShrine, CooldownEndTime);
}

void AUWBuffShrine::OnRep_OnCooldown()
{
	if (bOnCooldown)
	{
		K2_OnCooldownStarted();
	}
	else
	{
		K2_OnCooldownEnded();
	}
}

float AUWBuffShrine::GetCooldownRemaining() const
{
	if (!bOnCooldown || !GetWorld())
	{
		return 0.0f;
	}

	return FMath::Max(0.0f, CooldownEndTime - GetWorld()->GetTimeSeconds());
}

bool AUWBuffShrine::ApplyBuff(AActor* TargetActor)
{
	if (!TargetActor || !BuffEffectClass)
	{
		return false;
	}

	// Get ASC from target
	const IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(TargetActor);
	if (!ASI)
	{
		UE_LOG(LogUWObjects, Warning, TEXT("BuffShrine %s: Actor %s has no AbilitySystemInterface"),
			*GetName(), *TargetActor->GetName());
		return false;
	}

	UAbilitySystemComponent* ASC = ASI->GetAbilitySystemComponent();
	if (!ASC)
	{
		UE_LOG(LogUWObjects, Warning, TEXT("BuffShrine %s: Actor %s has no AbilitySystemComponent"),
			*GetName(), *TargetActor->GetName());
		return false;
	}

	// Create and apply the effect
	FGameplayEffectContextHandle ContextHandle = ASC->MakeEffectContext();
	ContextHandle.AddSourceObject(this);

	FGameplayEffectSpecHandle SpecHandle = ASC->MakeOutgoingSpec(BuffEffectClass, static_cast<float>(EffectLevel), ContextHandle);
	if (!SpecHandle.IsValid())
	{
		UE_LOG(LogUWObjects, Warning, TEXT("BuffShrine %s: Failed to create effect spec"), *GetName());
		return false;
	}

	// Override duration if specified
	if (BuffDuration > 0.0f)
	{
		SpecHandle.Data->SetDuration(BuffDuration, true);
	}

	// Add buff tag if specified
	if (BuffTag.IsValid())
	{
		FGameplayTagContainer TagContainer;
		TagContainer.AddTag(BuffTag);
		SpecHandle.Data->AppendDynamicAssetTags(TagContainer);
	}

	FActiveGameplayEffectHandle Handle = ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
	if (!Handle.IsValid())
	{
		UE_LOG(LogUWObjects, Warning, TEXT("BuffShrine %s: Failed to apply effect to %s"),
			*GetName(), *TargetActor->GetName());
		return false;
	}

	UE_LOG(LogUWObjects, Log, TEXT("BuffShrine %s: Applied buff to %s for %.1f seconds"),
		*GetName(), *TargetActor->GetName(), BuffDuration);

	return true;
}

void AUWBuffShrine::EndCooldown()
{
	bOnCooldown = false;
	CooldownEndTime = 0.0f;

	K2_OnCooldownEnded();

	UE_LOG(LogUWObjects, Verbose, TEXT("BuffShrine %s: Cooldown ended"), *GetName());
}

bool AUWBuffShrine::CanInteract_Implementation(AActor* InInstigator) const
{
	if (IsDisabled() || !IsActive())
	{
		return false;
	}

	if (bOnCooldown)
	{
		return false;
	}

	if (!BuffEffectClass)
	{
		return false;
	}

	return true;
}

bool AUWBuffShrine::Interact_Implementation(AActor* InInstigator)
{
	if (!CanInteract_Implementation(InInstigator))
	{
		return false;
	}

	if (!HasAuthority())
	{
		return false;
	}

	// Apply the buff
	if (!ApplyBuff(InInstigator))
	{
		return false;
	}

	// Start cooldown
	bOnCooldown = true;
	CooldownEndTime = GetWorld() ? GetWorld()->GetTimeSeconds() + Cooldown : 0.0f;

	if (GetWorld() && Cooldown > 0.0f)
	{
		GetWorld()->GetTimerManager().SetTimer(
			CooldownTimerHandle,
			this,
			&AUWBuffShrine::EndCooldown,
			Cooldown,
			false
		);
	}

	OnShrineActivated.Broadcast(this, InInstigator);
	K2_OnShrineActivated(InInstigator);
	K2_OnCooldownStarted();

	// Send activated signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("Activated"));
	Payload.bBoolValue = true;
	Payload.Value = BuffDuration;
	Payload.RelatedActor = InInstigator;
	Payload.Location = GetActorLocation();
	SendSignal(FName(TEXT("Activated")), Payload);

	UE_LOG(LogUWObjects, Log, TEXT("BuffShrine %s: Activated by %s, cooldown %.1f seconds"),
		*GetName(), *InInstigator->GetName(), Cooldown);

	return true;
}

FText AUWBuffShrine::GetInteractionText_Implementation() const
{
	if (bOnCooldown)
	{
		const float Remaining = GetCooldownRemaining();
		return FText::Format(NSLOCTEXT("UWBuffShrine", "CooldownFormat", "Shrine (Cooldown: {0}s)"),
			FText::AsNumber(FMath::CeilToInt(Remaining)));
	}

	return InteractionPrompt;
}

void AUWBuffShrine::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("ResetCooldown")))
	{
		bOnCooldown = false;
		CooldownEndTime = 0.0f;
		if (GetWorld())
		{
			GetWorld()->GetTimerManager().ClearTimer(CooldownTimerHandle);
		}
		K2_OnCooldownEnded();
	}
	else if (SignalName == FName(TEXT("Reset")))
	{
		Reset();
	}
}

void AUWBuffShrine::Reset()
{
	Super::Reset();

	bOnCooldown = false;
	CooldownEndTime = 0.0f;

	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(CooldownTimerHandle);
	}
}
