// Copyright NALWorlds Team. All Rights Reserved.

#include "Social/UWEmoteComponent.h"
#include "UWSocial.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "GameplayTagAssetInterface.h"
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
	GetWorld()->GetTimerManager().ClearTimer(PendingRequestTimerHandle);
	bIsWaitingForPartner = false;
	PendingEmoteRequest = NAME_None;
	EmotePartners.Empty();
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

	// Clear paired/group state
	EmotePartners.Empty();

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

// ========================================================================
// Paired / Group Emote — Public API
// ========================================================================

bool UUWEmoteComponent::RequestPairedEmote(FName EmoteID)
{
	if (!CanPlayEmote(EmoteID))
	{
		return false;
	}

	const FUWEmoteDefinition* Emote = FindEmoteDefinition(EmoteID);
	if (!Emote || Emote->InteractionType != EUWEmoteInteraction::Paired)
	{
		UE_LOG(LogUWSocial, Warning, TEXT("RequestPairedEmote: %s is not a paired emote"), *EmoteID.ToString());
		return false;
	}

	// If already waiting, cancel the previous request
	if (bIsWaitingForPartner)
	{
		CancelEmoteRequest();
	}

	// Route through server in multiplayer
	if (!GetOwner()->HasAuthority())
	{
		ServerRequestPairedEmote(EmoteID);
		// Optimistic local state
		PendingEmoteRequest = EmoteID;
		bIsWaitingForPartner = true;
		return true;
	}

	// Server path: find nearby actors and notify them
	PendingEmoteRequest = EmoteID;
	bIsWaitingForPartner = true;

	TArray<AActor*> NearbyActors = FindNearbyEmoteActors(Emote->ProximityRadius);

	// Notify each nearby actor's emote component about the request
	for (AActor* NearbyActor : NearbyActors)
	{
		if (UUWEmoteComponent* OtherEmote = NearbyActor->FindComponentByClass<UUWEmoteComponent>())
		{
			// Send client RPC to notify them of the request
			OtherEmote->ClientReceiveEmoteRequest(GetOwner(), EmoteID);
		}
	}

	// Start timeout timer — cancel if no one accepts within SyncDelay
	const float TimeoutSeconds = Emote->SyncDelay;
	GetWorld()->GetTimerManager().SetTimer(
		PendingRequestTimerHandle, this, &UUWEmoteComponent::OnPairedEmoteRequestTimeout,
		TimeoutSeconds, false);

	UE_LOG(LogUWSocial, Log, TEXT("Requested paired emote: %s (waiting %.1fs for partner, %d nearby)"),
		*EmoteID.ToString(), TimeoutSeconds, NearbyActors.Num());

	return true;
}

bool UUWEmoteComponent::AcceptEmoteRequest(AActor* Requester, FName EmoteID)
{
	if (!Requester)
	{
		return false;
	}

	if (!CanPlayEmote(EmoteID))
	{
		return false;
	}

	// Route through server in multiplayer
	if (!GetOwner()->HasAuthority())
	{
		ServerAcceptEmoteRequest(Requester, EmoteID);
		return true;
	}

	// Validate the requester has a pending request for this emote
	UUWEmoteComponent* RequesterEmote = Requester->FindComponentByClass<UUWEmoteComponent>();
	if (!RequesterEmote || !RequesterEmote->bIsWaitingForPartner || RequesterEmote->PendingEmoteRequest != EmoteID)
	{
		UE_LOG(LogUWSocial, Warning, TEXT("AcceptEmoteRequest: Requester %s has no pending request for %s"),
			*Requester->GetName(), *EmoteID.ToString());
		return false;
	}

	// Validate proximity
	const FUWEmoteDefinition* Emote = FindEmoteDefinition(EmoteID);
	if (!Emote)
	{
		// Try the requester's library if we don't have this emote
		Emote = RequesterEmote->FindEmoteDefinition(EmoteID);
	}
	if (!Emote)
	{
		return false;
	}

	const float DistSq = FVector::DistSquared(GetOwner()->GetActorLocation(), Requester->GetActorLocation());
	const float MaxDist = Emote->ProximityRadius;
	if (DistSq > MaxDist * MaxDist)
	{
		UE_LOG(LogUWSocial, Warning, TEXT("AcceptEmoteRequest: %s is too far from %s (%.0f > %.0f)"),
			*GetOwner()->GetName(), *Requester->GetName(), FMath::Sqrt(DistSq), MaxDist);
		return false;
	}

	// Cancel the requester's timeout
	RequesterEmote->bIsWaitingForPartner = false;
	RequesterEmote->PendingEmoteRequest = NAME_None;
	GetWorld()->GetTimerManager().ClearTimer(RequesterEmote->PendingRequestTimerHandle);

	// Face each other
	FaceActorsTowardEachOther(Requester, GetOwner());

	// Stop any currently playing emotes on both participants
	if (RequesterEmote->CurrentEmoteState.bIsPlaying)
	{
		RequesterEmote->StopEmote();
	}
	if (CurrentEmoteState.bIsPlaying)
	{
		StopEmote();
	}

	// Set emote state on requester
	RequesterEmote->CurrentEmoteState.ActiveEmoteID = EmoteID;
	RequesterEmote->CurrentEmoteState.StartTime = GetWorld()->GetTimeSeconds();
	RequesterEmote->CurrentEmoteState.bIsPlaying = true;
	RequesterEmote->CurrentEmoteState.bIsLooping = (Emote->TriggerType == EUWEmoteTrigger::Looping);
	RequesterEmote->EmotePartners.Empty();
	RequesterEmote->EmotePartners.Add(GetOwner());
	RequesterEmote->SetCooldown(EmoteID, Emote->Cooldown);

	// Set emote state on accepter (this)
	CurrentEmoteState.ActiveEmoteID = EmoteID;
	CurrentEmoteState.StartTime = GetWorld()->GetTimeSeconds();
	CurrentEmoteState.bIsPlaying = true;
	CurrentEmoteState.bIsLooping = (Emote->TriggerType == EUWEmoteTrigger::Looping);
	EmotePartners.Empty();
	EmotePartners.Add(Requester);
	SetCooldown(EmoteID, Emote->Cooldown);

	// Multicast synced emote to all clients
	TArray<AActor*> Participants;
	Participants.Add(Requester);
	Participants.Add(GetOwner());
	MulticastPlaySyncedEmote(EmoteID, Participants);

	// Set duration timer on both if instant
	if (Emote->TriggerType == EUWEmoteTrigger::Instant)
	{
		float EmoteDuration = Emote->Duration;
		if (EmoteDuration <= 0.0f)
		{
			EmoteDuration = 3.0f;
		}

		GetWorld()->GetTimerManager().SetTimer(
			EmoteDurationHandle, this, &UUWEmoteComponent::OnEmoteDurationExpired,
			EmoteDuration, false);
		GetWorld()->GetTimerManager().SetTimer(
			RequesterEmote->EmoteDurationHandle, RequesterEmote, &UUWEmoteComponent::OnEmoteDurationExpired,
			EmoteDuration, false);
	}

	// Fire delegates
	RequesterEmote->OnEmoteStarted.Broadcast(EmoteID);
	RequesterEmote->OnPairedEmoteStarted.Broadcast(EmoteID, GetOwner());
	OnEmoteStarted.Broadcast(EmoteID);
	OnPairedEmoteStarted.Broadcast(EmoteID, Requester);

	UE_LOG(LogUWSocial, Log, TEXT("Paired emote %s started: %s <-> %s"),
		*EmoteID.ToString(), *Requester->GetName(), *GetOwner()->GetName());

	return true;
}

bool UUWEmoteComponent::StartGroupEmote(FName EmoteID)
{
	if (!CanPlayEmote(EmoteID))
	{
		return false;
	}

	const FUWEmoteDefinition* Emote = FindEmoteDefinition(EmoteID);
	if (!Emote || Emote->InteractionType != EUWEmoteInteraction::Group)
	{
		UE_LOG(LogUWSocial, Warning, TEXT("StartGroupEmote: %s is not a group emote"), *EmoteID.ToString());
		return false;
	}

	// Route through server in multiplayer
	if (!GetOwner()->HasAuthority())
	{
		ServerStartGroupEmote(EmoteID);
		return true;
	}

	// Find all nearby actors with emote components
	TArray<AActor*> NearbyActors = FindNearbyEmoteActors(Emote->ProximityRadius);

	// Build participant list — initiator is always included
	TArray<AActor*> Participants;
	Participants.Add(GetOwner());

	for (AActor* NearbyActor : NearbyActors)
	{
		UUWEmoteComponent* OtherEmote = NearbyActor->FindComponentByClass<UUWEmoteComponent>();
		if (!OtherEmote)
		{
			continue;
		}

		// For auto-join: any non-busy actor with this emote unlocked can participate
		if (Emote->bAutoJoin)
		{
			if (OtherEmote->CanPlayEmote(EmoteID) || OtherEmote->IsEmoteUnlocked(EmoteID))
			{
				Participants.Add(NearbyActor);
			}
		}
		else
		{
			// Non-auto-join: only actors already waiting for the same group emote participate
			if (OtherEmote->bIsWaitingForPartner && OtherEmote->PendingEmoteRequest == EmoteID)
			{
				Participants.Add(NearbyActor);
			}
		}
	}

	// Check if we have enough participants
	if (Participants.Num() < Emote->RequiredParticipants)
	{
		UE_LOG(LogUWSocial, Warning, TEXT("StartGroupEmote: %s needs %d participants, found %d"),
			*EmoteID.ToString(), Emote->RequiredParticipants, Participants.Num());
		return false;
	}

	// Set emote state on all participants
	for (AActor* Participant : Participants)
	{
		UUWEmoteComponent* ParticipantEmote = Participant->FindComponentByClass<UUWEmoteComponent>();
		if (!ParticipantEmote)
		{
			continue;
		}

		// Stop any current emote
		if (ParticipantEmote->CurrentEmoteState.bIsPlaying)
		{
			ParticipantEmote->StopEmote();
		}

		// Cancel pending requests
		ParticipantEmote->bIsWaitingForPartner = false;
		ParticipantEmote->PendingEmoteRequest = NAME_None;
		GetWorld()->GetTimerManager().ClearTimer(ParticipantEmote->PendingRequestTimerHandle);

		// Set state
		ParticipantEmote->CurrentEmoteState.ActiveEmoteID = EmoteID;
		ParticipantEmote->CurrentEmoteState.StartTime = GetWorld()->GetTimeSeconds();
		ParticipantEmote->CurrentEmoteState.bIsPlaying = true;
		ParticipantEmote->CurrentEmoteState.bIsLooping = (Emote->TriggerType == EUWEmoteTrigger::Looping);
		ParticipantEmote->SetCooldown(EmoteID, Emote->Cooldown);

		// Record partners (everyone except self)
		ParticipantEmote->EmotePartners.Empty();
		for (AActor* OtherParticipant : Participants)
		{
			if (OtherParticipant != Participant)
			{
				ParticipantEmote->EmotePartners.Add(OtherParticipant);
			}
		}

		// Set duration timer if instant
		if (Emote->TriggerType == EUWEmoteTrigger::Instant)
		{
			float EmoteDuration = Emote->Duration;
			if (EmoteDuration <= 0.0f)
			{
				EmoteDuration = 3.0f;
			}
			GetWorld()->GetTimerManager().SetTimer(
				ParticipantEmote->EmoteDurationHandle, ParticipantEmote,
				&UUWEmoteComponent::OnEmoteDurationExpired, EmoteDuration, false);
		}

		// Fire delegates
		ParticipantEmote->OnEmoteStarted.Broadcast(EmoteID);
		ParticipantEmote->OnGroupEmoteStarted.Broadcast(EmoteID, Participants);
	}

	// Multicast synced emote to all clients
	MulticastPlaySyncedEmote(EmoteID, Participants);

	UE_LOG(LogUWSocial, Log, TEXT("Group emote %s started with %d participants"),
		*EmoteID.ToString(), Participants.Num());

	return true;
}

bool UUWEmoteComponent::CheckEmoteContext(FName EmoteID) const
{
	const FUWEmoteDefinition* Emote = FindEmoteDefinition(EmoteID);
	if (!Emote)
	{
		return false;
	}

	// Non-contextual emotes always pass the context check
	if (Emote->InteractionType != EUWEmoteInteraction::Contextual || Emote->ContextTags.IsEmpty())
	{
		return true;
	}

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return false;
	}

	// Check overlapping actors/volumes for matching context tags
	TArray<AActor*> OverlappingActors;
	Owner->GetOverlappingActors(OverlappingActors);

	for (const AActor* OverlappingActor : OverlappingActors)
	{
		// Check if the overlapping actor has a tag component with matching tags
		// We use the actor's Tags array (FName) and also check for IGameplayTagAssetInterface
		if (const IGameplayTagAssetInterface* TagInterface = Cast<IGameplayTagAssetInterface>(OverlappingActor))
		{
			FGameplayTagContainer ActorTags;
			TagInterface->GetOwnedGameplayTags(ActorTags);

			if (ActorTags.HasAny(Emote->ContextTags))
			{
				return true;
			}
		}
	}

	// Also check if the owner itself has matching context tags (e.g. standing on a dance floor zone)
	if (const IGameplayTagAssetInterface* OwnerTagInterface = Cast<IGameplayTagAssetInterface>(Owner))
	{
		FGameplayTagContainer OwnerTags;
		OwnerTagInterface->GetOwnedGameplayTags(OwnerTags);

		if (OwnerTags.HasAny(Emote->ContextTags))
		{
			return true;
		}
	}

	UE_LOG(LogUWSocial, Verbose, TEXT("CheckEmoteContext: %s failed — no matching context tags found for %s"),
		*EmoteID.ToString(), *GetOwner()->GetName());

	return false;
}

void UUWEmoteComponent::CancelEmoteRequest()
{
	if (!bIsWaitingForPartner)
	{
		return;
	}

	const FName CancelledEmote = PendingEmoteRequest;
	bIsWaitingForPartner = false;
	PendingEmoteRequest = NAME_None;
	GetWorld()->GetTimerManager().ClearTimer(PendingRequestTimerHandle);

	UE_LOG(LogUWSocial, Log, TEXT("Cancelled emote request: %s"), *CancelledEmote.ToString());
}

TArray<AActor*> UUWEmoteComponent::GetEmotePartners() const
{
	TArray<AActor*> Result;
	for (const TWeakObjectPtr<AActor>& WeakPartner : EmotePartners)
	{
		if (AActor* Partner = WeakPartner.Get())
		{
			Result.Add(Partner);
		}
	}
	return Result;
}

// ========================================================================
// Paired / Group — Server RPCs
// ========================================================================

void UUWEmoteComponent::ServerRequestPairedEmote_Implementation(FName EmoteID)
{
	RequestPairedEmote(EmoteID);
}

void UUWEmoteComponent::ServerAcceptEmoteRequest_Implementation(AActor* Requester, FName EmoteID)
{
	AcceptEmoteRequest(Requester, EmoteID);
}

void UUWEmoteComponent::ServerStartGroupEmote_Implementation(FName EmoteID)
{
	StartGroupEmote(EmoteID);
}

// ========================================================================
// Paired / Group — Multicast & Client RPCs
// ========================================================================

void UUWEmoteComponent::MulticastPlaySyncedEmote_Implementation(FName EmoteID, const TArray<AActor*>& Participants)
{
	if (Participants.Num() < 2)
	{
		return;
	}

	// Find the emote definition — try our library first, then the first participant's
	const FUWEmoteDefinition* Emote = FindEmoteDefinition(EmoteID);
	if (!Emote)
	{
		for (AActor* Participant : Participants)
		{
			if (UUWEmoteComponent* ParticipantEmote = Participant->FindComponentByClass<UUWEmoteComponent>())
			{
				Emote = ParticipantEmote->FindEmoteDefinition(EmoteID);
				if (Emote)
				{
					break;
				}
			}
		}
	}

	if (!Emote)
	{
		return;
	}

	// For paired emotes: first participant plays main montage, second plays partner montage
	if (Emote->InteractionType == EUWEmoteInteraction::Paired && Participants.Num() == 2)
	{
		FaceActorsTowardEachOther(Participants[0], Participants[1]);

		// Requester (first) plays main montage
		if (Emote->AnimMontage.IsValid())
		{
			UAnimMontage* MainMontage = Emote->AnimMontage.LoadSynchronous();
			if (MainMontage)
			{
				PlayMontageOnActor(Participants[0], MainMontage);
			}
		}

		// Partner (second) plays partner montage, falling back to main montage
		UAnimMontage* PartnerAnim = nullptr;
		if (Emote->PartnerMontage.IsValid())
		{
			PartnerAnim = Emote->PartnerMontage.LoadSynchronous();
		}
		if (!PartnerAnim && Emote->AnimMontage.IsValid())
		{
			PartnerAnim = Emote->AnimMontage.LoadSynchronous();
		}
		if (PartnerAnim)
		{
			PlayMontageOnActor(Participants[1], PartnerAnim);
		}
	}
	else
	{
		// Group emote: everyone plays the same main montage
		UAnimMontage* GroupMontage = nullptr;
		if (Emote->AnimMontage.IsValid())
		{
			GroupMontage = Emote->AnimMontage.LoadSynchronous();
		}

		if (GroupMontage)
		{
			for (AActor* Participant : Participants)
			{
				PlayMontageOnActor(Participant, GroupMontage);
			}
		}
	}

	// Play sound at midpoint of all participants
	if (Emote->Sound.IsValid())
	{
		USoundBase* Sound = Emote->Sound.LoadSynchronous();
		if (Sound)
		{
			FVector MidPoint = FVector::ZeroVector;
			for (const AActor* Participant : Participants)
			{
				MidPoint += Participant->GetActorLocation();
			}
			MidPoint /= static_cast<float>(Participants.Num());
			UGameplayStatics::PlaySoundAtLocation(this, Sound, MidPoint);
		}
	}
}

void UUWEmoteComponent::ClientReceiveEmoteRequest_Implementation(AActor* Requester, FName EmoteID)
{
	// Broadcast the delegate so UI can show a prompt like "Player X wants to high-five!"
	OnEmoteRequestReceived.Broadcast(Requester, EmoteID);

	UE_LOG(LogUWSocial, Log, TEXT("Received emote request: %s from %s"),
		*EmoteID.ToString(), Requester ? *Requester->GetName() : TEXT("null"));
}

// ========================================================================
// Paired / Group — Internal Helpers
// ========================================================================

void UUWEmoteComponent::OnPairedEmoteRequestTimeout()
{
	if (bIsWaitingForPartner)
	{
		UE_LOG(LogUWSocial, Log, TEXT("Paired emote request timed out: %s"), *PendingEmoteRequest.ToString());
		CancelEmoteRequest();
	}
}

TArray<AActor*> UUWEmoteComponent::FindNearbyEmoteActors(float Radius) const
{
	TArray<AActor*> Result;

	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!Owner || !World)
	{
		return Result;
	}

	const FVector Origin = Owner->GetActorLocation();
	const float RadiusSq = Radius * Radius;

	// Iterate all actors with UUWEmoteComponent — use a sphere overlap for efficiency
	TArray<FOverlapResult> Overlaps;
	FCollisionShape SphereShape;
	SphereShape.SetSphere(Radius);

	const bool bHit = World->OverlapMultiByChannel(
		Overlaps,
		Origin,
		FQuat::Identity,
		ECC_Pawn,
		SphereShape);

	if (bHit)
	{
		for (const FOverlapResult& Overlap : Overlaps)
		{
			AActor* HitActor = Overlap.GetActor();
			if (!HitActor || HitActor == Owner)
			{
				continue;
			}

			// Must have an emote component
			if (!HitActor->FindComponentByClass<UUWEmoteComponent>())
			{
				continue;
			}

			// Double-check distance (sphere overlap can be approximate)
			const float DistSq = FVector::DistSquared(Origin, HitActor->GetActorLocation());
			if (DistSq <= RadiusSq)
			{
				Result.Add(HitActor);
			}
		}
	}

	return Result;
}

void UUWEmoteComponent::FaceActorsTowardEachOther(AActor* A, AActor* B)
{
	if (!A || !B)
	{
		return;
	}

	const FVector DirAToB = (B->GetActorLocation() - A->GetActorLocation()).GetSafeNormal();
	const FVector DirBToA = -DirAToB;

	if (!DirAToB.IsNearlyZero())
	{
		const FRotator RotA = FRotationMatrix::MakeFromX(DirAToB).Rotator();
		const FRotator RotB = FRotationMatrix::MakeFromX(DirBToA).Rotator();

		// Only adjust yaw — preserve pitch and roll
		FRotator FinalRotA = A->GetActorRotation();
		FinalRotA.Yaw = RotA.Yaw;
		A->SetActorRotation(FinalRotA);

		FRotator FinalRotB = B->GetActorRotation();
		FinalRotB.Yaw = RotB.Yaw;
		B->SetActorRotation(FinalRotB);
	}
}

void UUWEmoteComponent::PlayMontageOnActor(AActor* Actor, UAnimMontage* Montage)
{
	if (!Actor || !Montage)
	{
		return;
	}

	if (ACharacter* Character = Cast<ACharacter>(Actor))
	{
		if (USkeletalMeshComponent* Mesh = Character->GetMesh())
		{
			if (UAnimInstance* AnimInstance = Mesh->GetAnimInstance())
			{
				AnimInstance->Montage_Play(Montage);
			}
		}
	}
}
