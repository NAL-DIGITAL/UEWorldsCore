// Copyright NALWorlds Team. All Rights Reserved.

#include "Social/UWEmoteComponent.h"
#include "UEWorldsGameplay.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

UUWEmoteComponent::UUWEmoteComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);

	// Initialize 8 emote wheel slots
	EmoteWheelSlots.SetNum(8);
}

void UUWEmoteComponent::BeginPlay()
{
	Super::BeginPlay();

	// Mark default-unlocked emotes
	for (const FUWEmoteDefinition& Emote : EmoteLibrary)
	{
		if (Emote.bDefaultUnlocked)
		{
			UnlockedEmotes.Add(Emote.EmoteID);
		}
	}
}

void UUWEmoteComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorld()->GetTimerManager().ClearTimer(EmoteDurationHandle);
	StopEmoteCosmetic();
	Super::EndPlay(EndPlayReason);
}

void UUWEmoteComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWEmoteComponent, CurrentEmoteState);
}

// ========================================================================
// Public API
// ========================================================================

bool UUWEmoteComponent::PlayEmote(FName EmoteID)
{
	if (!CanPlayEmote(EmoteID))
	{
		return false;
	}

	// Client sends RPC, server performs emote
	if (!GetOwner()->HasAuthority())
	{
		ServerPlayEmote(EmoteID);
		return true;
	}

	const FUWEmoteDefinition* Emote = FindEmoteDefinition(EmoteID);
	if (!Emote)
	{
		return false;
	}

	// Stop any currently playing emote
	if (CurrentEmoteState.bIsPlaying)
	{
		StopEmote();
	}

	// Set state
	CurrentEmoteState.ActiveEmoteID = EmoteID;
	CurrentEmoteState.StartTime = GetWorld()->GetTimeSeconds();
	CurrentEmoteState.bIsPlaying = true;
	CurrentEmoteState.bIsLooping = (Emote->TriggerType == EUWEmoteTrigger::Looping);

	// Set cooldown
	SetCooldown(EmoteID, Emote->Cooldown);

	// Play cosmetics on all clients
	MulticastPlayEmoteCosmetic(EmoteID);

	// Set duration timer if not looping
	if (Emote->TriggerType == EUWEmoteTrigger::Instant)
	{
		float EmoteDuration = Emote->Duration;
		if (EmoteDuration <= 0.0f && Emote->AnimMontage.IsValid())
		{
			// Will be determined by montage length; use a fallback
			EmoteDuration = 3.0f;
		}

		if (EmoteDuration > 0.0f)
		{
			GetWorld()->GetTimerManager().SetTimer(
				EmoteDurationHandle, this, &UUWEmoteComponent::OnEmoteDurationExpired,
				EmoteDuration, false);
		}
	}

	OnEmoteStarted.Broadcast(EmoteID);

	UE_LOG(LogUWSocial, Log, TEXT("Playing emote: %s"), *EmoteID.ToString());

	return true;
}

void UUWEmoteComponent::StopEmote()
{
	if (!CurrentEmoteState.bIsPlaying)
	{
		return;
	}

	if (!GetOwner()->HasAuthority())
	{
		ServerStopEmote();
		return;
	}

	const FName StoppedEmoteID = CurrentEmoteState.ActiveEmoteID;

	CurrentEmoteState.ActiveEmoteID = NAME_None;
	CurrentEmoteState.bIsPlaying = false;
	CurrentEmoteState.bIsLooping = false;

	GetWorld()->GetTimerManager().ClearTimer(EmoteDurationHandle);
	StopEmoteCosmetic();

	OnEmoteStopped.Broadcast(StoppedEmoteID);
}

bool UUWEmoteComponent::CanPlayEmote(FName EmoteID) const
{
	if (EmoteID.IsNone())
	{
		return false;
	}

	if (!IsEmoteUnlocked(EmoteID))
	{
		return false;
	}

	if (!IsCooldownExpired(EmoteID))
	{
		return false;
	}

	// Verify the emote exists in the library
	return FindEmoteDefinition(EmoteID) != nullptr;
}

bool UUWEmoteComponent::IsPlayingEmote() const
{
	return CurrentEmoteState.bIsPlaying;
}

bool UUWEmoteComponent::GetEmoteDefinition(FName EmoteID, FUWEmoteDefinition& OutDefinition) const
{
	const FUWEmoteDefinition* Def = FindEmoteDefinition(EmoteID);
	if (!Def)
	{
		return false;
	}

	OutDefinition = *Def;
	return true;
}

TArray<FUWEmoteDefinition> UUWEmoteComponent::GetAvailableEmotes() const
{
	TArray<FUWEmoteDefinition> Result;
	for (const FUWEmoteDefinition& Emote : EmoteLibrary)
	{
		if (UnlockedEmotes.Contains(Emote.EmoteID))
		{
			Result.Add(Emote);
		}
	}
	return Result;
}

void UUWEmoteComponent::UnlockEmote(FName EmoteID)
{
	if (EmoteID.IsNone())
	{
		return;
	}

	if (UnlockedEmotes.Contains(EmoteID))
	{
		return;
	}

	UnlockedEmotes.Add(EmoteID);
	OnEmoteUnlocked.Broadcast(EmoteID);
	UE_LOG(LogUWSocial, Log, TEXT("Unlocked emote: %s"), *EmoteID.ToString());
}

bool UUWEmoteComponent::IsEmoteUnlocked(FName EmoteID) const
{
	return UnlockedEmotes.Contains(EmoteID);
}

TArray<FUWEmoteDefinition> UUWEmoteComponent::GetEmotesByCategory(EUWEmoteCategory Category) const
{
	TArray<FUWEmoteDefinition> Result;
	for (const FUWEmoteDefinition& Emote : EmoteLibrary)
	{
		if (Emote.Category == Category && UnlockedEmotes.Contains(Emote.EmoteID))
		{
			Result.Add(Emote);
		}
	}
	return Result;
}

void UUWEmoteComponent::SetEmoteWheelSlot(int32 SlotIndex, FName EmoteID)
{
	if (SlotIndex < 0 || SlotIndex >= EmoteWheelSlots.Num())
	{
		return;
	}

	EmoteWheelSlots[SlotIndex] = EmoteID;
}

// ========================================================================
// Server RPCs
// ========================================================================

void UUWEmoteComponent::ServerPlayEmote_Implementation(FName EmoteID)
{
	PlayEmote(EmoteID);
}

void UUWEmoteComponent::ServerStopEmote_Implementation()
{
	StopEmote();
}

// ========================================================================
// Multicast RPCs
// ========================================================================

void UUWEmoteComponent::MulticastPlayEmoteCosmetic_Implementation(FName EmoteID)
{
	const FUWEmoteDefinition* Emote = FindEmoteDefinition(EmoteID);
	if (Emote)
	{
		PlayEmoteCosmetic(*Emote);
	}
}

// ========================================================================
// Replication Callbacks
// ========================================================================

void UUWEmoteComponent::OnRep_EmoteState()
{
	if (CurrentEmoteState.bIsPlaying)
	{
		OnEmoteStarted.Broadcast(CurrentEmoteState.ActiveEmoteID);
		K2_OnEmoteStarted(CurrentEmoteState.ActiveEmoteID);
	}
	else
	{
		OnEmoteStopped.Broadcast(CurrentEmoteState.ActiveEmoteID);
		K2_OnEmoteStopped(CurrentEmoteState.ActiveEmoteID);
	}
}

// ========================================================================
// Internal
// ========================================================================

const FUWEmoteDefinition* UUWEmoteComponent::FindEmoteDefinition(FName EmoteID) const
{
	return EmoteLibrary.FindByPredicate([EmoteID](const FUWEmoteDefinition& Def)
	{
		return Def.EmoteID == EmoteID;
	});
}

void UUWEmoteComponent::PlayEmoteCosmetic(const FUWEmoteDefinition& Emote)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	// Play animation montage
	if (Emote.AnimMontage.IsValid())
	{
		if (ACharacter* Character = Cast<ACharacter>(Owner))
		{
			if (UAnimInstance* AnimInstance = Character->GetMesh()->GetAnimInstance())
			{
				UAnimMontage* Montage = Emote.AnimMontage.LoadSynchronous();
				if (Montage)
				{
					AnimInstance->Montage_Play(Montage);
				}
			}
		}
	}

	// Play sound
	if (Emote.Sound.IsValid())
	{
		USoundBase* Sound = Emote.Sound.LoadSynchronous();
		if (Sound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, Sound, Owner->GetActorLocation());
		}
	}

	K2_OnEmoteStarted(Emote.EmoteID);
}

void UUWEmoteComponent::StopEmoteCosmetic()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	if (ACharacter* Character = Cast<ACharacter>(Owner))
	{
		if (UAnimInstance* AnimInstance = Character->GetMesh()->GetAnimInstance())
		{
			AnimInstance->Montage_Stop(0.25f);
		}
	}
}

void UUWEmoteComponent::OnEmoteDurationExpired()
{
	StopEmote();
}

bool UUWEmoteComponent::IsCooldownExpired(FName EmoteID) const
{
	const float* EndTime = EmoteCooldowns.Find(EmoteID);
	if (!EndTime)
	{
		return true;
	}

	return GetWorld()->GetTimeSeconds() >= *EndTime;
}

void UUWEmoteComponent::SetCooldown(FName EmoteID, float CooldownSeconds)
{
	const float EndTime = GetWorld()->GetTimeSeconds() + CooldownSeconds;
	EmoteCooldowns.Add(EmoteID, EndTime);
}
