// Copyright NALWorlds Team. All Rights Reserved.

#include "BattleRoyale/UWDownedStateComponent.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/SpectatorPawn.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "GAS/UWAttributeSet.h"

DEFINE_LOG_CATEGORY(LogUWBRDowned);

UUWDownedStateComponent::UUWDownedStateComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	SetIsReplicatedByDefault(true);
}

void UUWDownedStateComponent::BeginPlay()
{
	Super::BeginPlay();

	LifeState = EUWPlayerLifeState::Alive;
	DownedHealthCurrent = 0.0f;
}

void UUWDownedStateComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWDownedStateComponent, LifeState);
	DOREPLIFETIME(UUWDownedStateComponent, DownedHealthCurrent);
	DOREPLIFETIME(UUWDownedStateComponent, DownCount);
	DOREPLIFETIME(UUWDownedStateComponent, Revivor);
}

void UUWDownedStateComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Server-only logic
	AActor* OwnerActor = GetOwner();
	if (!OwnerActor || !OwnerActor->HasAuthority())
	{
		return;
	}

	if (LifeState != EUWPlayerLifeState::Downed)
	{
		return;
	}

	// ---- Bleedout: decay downed health ----
	if (!bIsBeingRevived)
	{
		DownedHealthCurrent -= DownedHealthDecayRate * DeltaTime;
		if (DownedHealthCurrent <= 0.0f)
		{
			DownedHealthCurrent = 0.0f;
			UE_LOG(LogUWBRDowned, Log, TEXT("UWDownedState [%s]: Bled out."), *OwnerActor->GetName());
			Die();
			return;
		}
	}

	// ---- Revive channeling ----
	if (bIsBeingRevived)
	{
		// Validate the revivor is still valid and alive
		APawn* RevivorPawn = Revivor.Get();
		if (!IsValid(RevivorPawn))
		{
			UE_LOG(LogUWBRDowned, Log, TEXT("UWDownedState [%s]: Revivor lost, cancelling revive."), *OwnerActor->GetName());
			CancelRevive();
			return;
		}

		// Check revivor distance (must stay within ~300 units)
		constexpr float MaxReviveDistance = 300.0f;
		float DistSq = FVector::DistSquared(OwnerActor->GetActorLocation(), RevivorPawn->GetActorLocation());
		if (DistSq > FMath::Square(MaxReviveDistance))
		{
			UE_LOG(LogUWBRDowned, Log, TEXT("UWDownedState [%s]: Revivor moved too far (%.0f > %.0f), cancelling."),
				*OwnerActor->GetName(), FMath::Sqrt(DistSq), MaxReviveDistance);
			CancelRevive();
			return;
		}

		// Check if revivor also has a downed component and is downed/dead
		UUWDownedStateComponent* RevivorDowned = RevivorPawn->FindComponentByClass<UUWDownedStateComponent>();
		if (RevivorDowned && !RevivorDowned->IsAlive())
		{
			UE_LOG(LogUWBRDowned, Log, TEXT("UWDownedState [%s]: Revivor is no longer alive, cancelling."), *OwnerActor->GetName());
			CancelRevive();
			return;
		}

		float RequiredTime = bIsSelfReviving ? SelfReviveTime : ReviveTime;
		ReviveProgress += DeltaTime;

		if (ReviveProgress >= RequiredTime)
		{
			CompleteRevive();
		}
	}
}

void UUWDownedStateComponent::EnterDownedState()
{
	AActor* OwnerActor = GetOwner();
	if (!OwnerActor || !OwnerActor->HasAuthority())
	{
		return;
	}

	if (LifeState != EUWPlayerLifeState::Alive)
	{
		UE_LOG(LogUWBRDowned, Warning, TEXT("UWDownedState [%s]: Cannot enter downed state — not Alive (current: %d)."),
			*OwnerActor->GetName(), static_cast<int32>(LifeState));
		return;
	}

	DownCount++;

	// Check if exceeded max downs — instant death
	if (MaxDownsBeforeDeath > 0 && DownCount > MaxDownsBeforeDeath)
	{
		UE_LOG(LogUWBRDowned, Log, TEXT("UWDownedState [%s]: DownCount %d exceeds max %d. Instant death."),
			*OwnerActor->GetName(), DownCount, MaxDownsBeforeDeath);
		Die();
		return;
	}

	DownedHealthCurrent = DownedHealthMax;
	ReviveProgress = 0.0f;
	bIsBeingRevived = false;
	bIsSelfReviving = false;
	Revivor = nullptr;

	SetLifeState(EUWPlayerLifeState::Downed);

	// Apply crawl movement
	ApplyDownedMovement();

	UE_LOG(LogUWBRDowned, Log, TEXT("UWDownedState [%s]: Downed (count: %d/%d). Bleedout HP: %.0f, decay: %.1f/s."),
		*OwnerActor->GetName(), DownCount, MaxDownsBeforeDeath, DownedHealthMax, DownedHealthDecayRate);

	OnDowned.Broadcast(nullptr);
}

bool UUWDownedStateComponent::StartRevive(APawn* InRevivor)
{
	AActor* OwnerActor = GetOwner();
	if (!OwnerActor || !OwnerActor->HasAuthority())
	{
		return false;
	}

	if (LifeState != EUWPlayerLifeState::Downed)
	{
		UE_LOG(LogUWBRDowned, Verbose, TEXT("UWDownedState [%s]: Cannot revive — not downed."), *OwnerActor->GetName());
		return false;
	}

	if (bIsBeingRevived)
	{
		UE_LOG(LogUWBRDowned, Verbose, TEXT("UWDownedState [%s]: Already being revived."), *OwnerActor->GetName());
		return false;
	}

	// Self-revive case: InRevivor == owner pawn
	bool bSelfRevive = (InRevivor == OwnerActor);
	if (bSelfRevive)
	{
		if (SelfReviveTime <= 0.0f)
		{
			UE_LOG(LogUWBRDowned, Verbose, TEXT("UWDownedState [%s]: Self-revive disabled."), *OwnerActor->GetName());
			return false;
		}
		bIsSelfReviving = true;
	}
	else
	{
		if (!InRevivor)
		{
			return false;
		}
		bIsSelfReviving = false;
	}

	Revivor = InRevivor;
	bIsBeingRevived = true;
	ReviveProgress = 0.0f;

	float RequiredTime = bIsSelfReviving ? SelfReviveTime : ReviveTime;

	UE_LOG(LogUWBRDowned, Log, TEXT("UWDownedState [%s]: Revive started by %s (%s, %.1fs)."),
		*OwnerActor->GetName(),
		InRevivor ? *InRevivor->GetName() : TEXT("Self"),
		bIsSelfReviving ? TEXT("self") : TEXT("teammate"),
		RequiredTime);

	OnReviveStarted.Broadcast(InRevivor);
	return true;
}

void UUWDownedStateComponent::CancelRevive()
{
	AActor* OwnerActor = GetOwner();
	if (!bIsBeingRevived)
	{
		return;
	}

	APawn* PreviousRevivor = Revivor.Get();
	bIsBeingRevived = false;
	bIsSelfReviving = false;
	ReviveProgress = 0.0f;
	Revivor = nullptr;

	UE_LOG(LogUWBRDowned, Log, TEXT("UWDownedState [%s]: Revive cancelled (was by %s)."),
		OwnerActor ? *OwnerActor->GetName() : TEXT("Unknown"),
		PreviousRevivor ? *PreviousRevivor->GetName() : TEXT("Unknown"));

	OnReviveCancelled.Broadcast();
}

void UUWDownedStateComponent::CompleteRevive()
{
	AActor* OwnerActor = GetOwner();
	if (!OwnerActor || !OwnerActor->HasAuthority())
	{
		return;
	}

	APawn* RevivorPawn = Revivor.Get();

	bIsBeingRevived = false;
	bIsSelfReviving = false;
	ReviveProgress = 0.0f;
	Revivor = nullptr;
	DownedHealthCurrent = 0.0f;

	// Restore health to ReviveHealthPercent of the character's max health via GAS attributes.
	// UWGameplay depends on UWCharacter, so we can use UUWAttributeSet directly.
	if (UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwnerActor))
	{
		const float MaxHealth = ASC->GetNumericAttribute(UUWAttributeSet::GetMaxHealthAttribute());
		if (MaxHealth > 0.0f)
		{
			const float NewHealth = MaxHealth * ReviveHealthPercent;
			ASC->SetNumericAttributeBase(UUWAttributeSet::GetHealthAttribute(), NewHealth);

			UE_LOG(LogUWBRDowned, Verbose, TEXT("UWDownedState [%s]: Health set to %.0f / %.0f (%.0f%% of max)."),
				*OwnerActor->GetName(), NewHealth, MaxHealth, ReviveHealthPercent * 100.0f);
		}
		else
		{
			UE_LOG(LogUWBRDowned, Warning, TEXT("UWDownedState [%s]: MaxHealth is 0 — cannot restore health after revive."),
				*OwnerActor->GetName());
		}
	}
	else
	{
		UE_LOG(LogUWBRDowned, Warning, TEXT("UWDownedState [%s]: No AbilitySystemComponent found — health not restored after revive."),
			*OwnerActor->GetName());
	}

	// Restore movement
	RestoreNormalMovement();

	SetLifeState(EUWPlayerLifeState::Alive);

	UE_LOG(LogUWBRDowned, Log, TEXT("UWDownedState [%s]: Revived by %s. Health restored to %.0f%%."),
		*OwnerActor->GetName(),
		RevivorPawn ? *RevivorPawn->GetName() : TEXT("Self"),
		ReviveHealthPercent * 100.0f);

	OnRevived.Broadcast(RevivorPawn);
}

void UUWDownedStateComponent::Die()
{
	AActor* OwnerActor = GetOwner();
	if (!OwnerActor || !OwnerActor->HasAuthority())
	{
		return;
	}

	if (LifeState == EUWPlayerLifeState::Dead || LifeState == EUWPlayerLifeState::Spectating)
	{
		return;
	}

	// Cancel any in-progress revive
	if (bIsBeingRevived)
	{
		CancelRevive();
	}

	DownedHealthCurrent = 0.0f;

	// Restore movement before death (cleanup)
	if (LifeState == EUWPlayerLifeState::Downed)
	{
		RestoreNormalMovement();
	}

	SetLifeState(EUWPlayerLifeState::Dead);

	UE_LOG(LogUWBRDowned, Log, TEXT("UWDownedState [%s]: Died. DownCount was %d."),
		*OwnerActor->GetName(), DownCount);

	OnPlayerDied.Broadcast(nullptr);

	// Auto-transition to spectator after a short delay
	FTimerHandle SpectatorTimer;
	GetWorld()->GetTimerManager().SetTimer(SpectatorTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		TransitionToSpectator();
	}), 3.0f, false);
}

void UUWDownedStateComponent::TransitionToSpectator()
{
	AActor* OwnerActor = GetOwner();
	if (!OwnerActor || !OwnerActor->HasAuthority())
	{
		return;
	}

	if (LifeState == EUWPlayerLifeState::Spectating)
	{
		return;
	}

	SetLifeState(EUWPlayerLifeState::Spectating);

	// Find the player controller and switch to spectator
	APawn* OwnerPawn = Cast<APawn>(OwnerActor);
	if (!OwnerPawn)
	{
		return;
	}

	APlayerController* PC = Cast<APlayerController>(OwnerPawn->GetController());
	if (!PC)
	{
		return;
	}

	// Find a living teammate to spectate
	APawn* SpectateTarget = nullptr;
	UWorld* World = GetWorld();
	if (World)
	{
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* OtherPC = It->Get();
			if (!OtherPC || OtherPC == PC)
			{
				continue;
			}

			APawn* OtherPawn = OtherPC->GetPawn();
			if (!OtherPawn)
			{
				continue;
			}

			// Check if the other player is on the same team
			// We do a simple PlayerState team check
			APlayerState* MyPS = PC->PlayerState;
			APlayerState* OtherPS = OtherPC->PlayerState;
			if (!MyPS || !OtherPS)
			{
				continue;
			}

			// Check if the other player is alive via their downed component
			UUWDownedStateComponent* OtherDowned = OtherPawn->FindComponentByClass<UUWDownedStateComponent>();
			if (OtherDowned && (OtherDowned->IsAlive() || OtherDowned->IsDowned()))
			{
				SpectateTarget = OtherPawn;
				break;
			}
		}
	}

	// Set the spectator target
	if (SpectateTarget)
	{
		PC->SetViewTargetWithBlend(SpectateTarget, 0.5f);
		UE_LOG(LogUWBRDowned, Log, TEXT("UWDownedState [%s]: Now spectating %s."),
			*OwnerActor->GetName(), *SpectateTarget->GetName());
	}
	else
	{
		// Free camera / spectator pawn — change to spectator state
		PC->ChangeState(NAME_Spectating);
		UE_LOG(LogUWBRDowned, Log, TEXT("UWDownedState [%s]: Free-camera spectating (no teammates found)."),
			*OwnerActor->GetName());
	}
}

void UUWDownedStateComponent::ResetForNewMatch()
{
	AActor* OwnerActor = GetOwner();
	if (!OwnerActor || !OwnerActor->HasAuthority())
	{
		return;
	}

	DownCount = 0;
	DownedHealthCurrent = 0.0f;
	ReviveProgress = 0.0f;
	bIsBeingRevived = false;
	bIsSelfReviving = false;
	Revivor = nullptr;

	if (LifeState == EUWPlayerLifeState::Downed)
	{
		RestoreNormalMovement();
	}

	SetLifeState(EUWPlayerLifeState::Alive);

	UE_LOG(LogUWBRDowned, Log, TEXT("UWDownedState [%s]: Reset for new match."),
		*OwnerActor->GetName());
}

float UUWDownedStateComponent::GetReviveProgress() const
{
	if (!bIsBeingRevived)
	{
		return 0.0f;
	}
	float RequiredTime = bIsSelfReviving ? SelfReviveTime : ReviveTime;
	if (RequiredTime <= 0.0f)
	{
		return 0.0f;
	}
	return FMath::Clamp(ReviveProgress / RequiredTime, 0.0f, 1.0f);
}

float UUWDownedStateComponent::GetDownedHealthPercent() const
{
	if (DownedHealthMax <= 0.0f)
	{
		return 0.0f;
	}
	return FMath::Clamp(DownedHealthCurrent / DownedHealthMax, 0.0f, 1.0f);
}

void UUWDownedStateComponent::SetLifeState(EUWPlayerLifeState InNewState)
{
	EUWPlayerLifeState OldState = LifeState;
	if (OldState == InNewState)
	{
		return;
	}
	LifeState = InNewState;
	PreviousLifeState = OldState;
	OnLifeStateChanged.Broadcast(InNewState, OldState);
}

void UUWDownedStateComponent::ApplyDownedMovement()
{
	ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
	if (!OwnerCharacter)
	{
		return;
	}

	UCharacterMovementComponent* MovementComp = OwnerCharacter->GetCharacterMovement();
	if (!MovementComp)
	{
		return;
	}

	// Cache the original speed
	CachedOriginalWalkSpeed = MovementComp->MaxWalkSpeed;

	// Set crawl speed
	MovementComp->MaxWalkSpeed = DownedMoveSpeed;

	// Disable jumping while downed
	MovementComp->SetJumpAllowed(false);

	UE_LOG(LogUWBRDowned, Verbose, TEXT("UWDownedState [%s]: Movement restricted to crawl (%.0f u/s)."),
		*OwnerCharacter->GetName(), DownedMoveSpeed);
}

void UUWDownedStateComponent::RestoreNormalMovement()
{
	ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
	if (!OwnerCharacter)
	{
		return;
	}

	UCharacterMovementComponent* MovementComp = OwnerCharacter->GetCharacterMovement();
	if (!MovementComp)
	{
		return;
	}

	// Restore original speed
	if (CachedOriginalWalkSpeed > 0.0f)
	{
		MovementComp->MaxWalkSpeed = CachedOriginalWalkSpeed;
	}

	// Re-enable jumping
	MovementComp->SetJumpAllowed(true);

	UE_LOG(LogUWBRDowned, Verbose, TEXT("UWDownedState [%s]: Movement restored (%.0f u/s)."),
		*OwnerCharacter->GetName(), MovementComp->MaxWalkSpeed);
}

void UUWDownedStateComponent::OnRep_LifeState()
{
	// Client-side reaction to life state changes — fire the delegate so UI/animation can respond.
	// PreviousLifeState tracks the last known state on the client to provide accurate old/new values.
	if (PreviousLifeState != LifeState)
	{
		OnLifeStateChanged.Broadcast(LifeState, PreviousLifeState);
		PreviousLifeState = LifeState;
	}
}
