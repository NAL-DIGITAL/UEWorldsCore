// Copyright NALWorlds Team. All Rights Reserved.

#include "Emotes/UWEmoteComponent.h"
#include "Net/UnrealNetwork.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

UUWEmoteComponent::UUWEmoteComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UUWEmoteComponent::BeginPlay()
{
	Super::BeginPlay();

	MeshComponent = FindMeshComponent();
	InitializeDefaultEmotes();
	InitializeDefaultWheels();
	LoadData();
}

void UUWEmoteComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWEmoteComponent, bIsPlayingEmote);
	DOREPLIFETIME(UUWEmoteComponent, CurrentEmoteID);
}

bool UUWEmoteComponent::PlayEmote(FName EmoteID)
{
	FUWEmoteDefinition Emote;
	if (!GetEmoteDefinition(EmoteID, Emote))
	{
		return false;
	}

	return PlayEmoteFromDefinition(Emote);
}

bool UUWEmoteComponent::PlayEmoteFromDefinition(const FUWEmoteDefinition& Emote)
{
	if (!CanPlayEmote())
	{
		return false;
	}

	// Check if owned
	if (!OwnsEmote(Emote.EmoteID))
	{
		return false;
	}

	// Stop current emote if any
	if (bIsPlayingEmote)
	{
		StopEmote();
	}

	CurrentEmote = Emote;
	CurrentEmoteID = Emote.EmoteID;
	bIsPlayingEmote = true;

	Internal_PlayEmote(Emote);

	OnEmoteStarted.Broadcast(Emote);

	return true;
}

void UUWEmoteComponent::StopEmote()
{
	if (!bIsPlayingEmote)
	{
		return;
	}

	Internal_StopEmote();

	bIsPlayingEmote = false;
	CurrentEmoteID = NAME_None;
	CurrentEmote = FUWEmoteDefinition();

	OnEmoteStopped.Broadcast();
}

bool UUWEmoteComponent::CanPlayEmote() const
{
	// Check if mesh component is valid
	if (!MeshComponent.IsValid())
	{
		return false;
	}

	// Check if character is in valid state
	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		// Can't emote while in air (unless specific emotes allow it)
		if (Character->GetCharacterMovement() && Character->GetCharacterMovement()->IsFalling())
		{
			return false;
		}
	}

	return true;
}

bool UUWEmoteComponent::PlayEmoteFromWheel(int32 WheelIndex, int32 SlotIndex)
{
	if (WheelIndex < 0 || WheelIndex >= EmoteWheels.Num())
	{
		return false;
	}

	const FUWEmoteWheel& Wheel = EmoteWheels[WheelIndex];

	for (const FUWEmoteWheelSlot& Slot : Wheel.Slots)
	{
		if (Slot.SlotIndex == SlotIndex)
		{
			return PlayEmote(Slot.EmoteID);
		}
	}

	return false;
}

void UUWEmoteComponent::SetEmoteWheelSlot(int32 WheelIndex, int32 SlotIndex, FName EmoteID)
{
	if (WheelIndex < 0 || WheelIndex >= EmoteWheels.Num())
	{
		return;
	}

	if (SlotIndex < 0 || SlotIndex >= 8)
	{
		return;
	}

	FUWEmoteWheel& Wheel = EmoteWheels[WheelIndex];

	// Find existing slot
	for (FUWEmoteWheelSlot& Slot : Wheel.Slots)
	{
		if (Slot.SlotIndex == SlotIndex)
		{
			Slot.EmoteID = EmoteID;
			SaveData();
			return;
		}
	}

	// Add new slot
	FUWEmoteWheelSlot NewSlot;
	NewSlot.SlotIndex = SlotIndex;
	NewSlot.EmoteID = EmoteID;
	Wheel.Slots.Add(NewSlot);

	SaveData();
}

void UUWEmoteComponent::CreateEmoteWheel(const FString& WheelName)
{
	FUWEmoteWheel NewWheel;
	NewWheel.WheelName = WheelName;
	EmoteWheels.Add(NewWheel);

	SaveData();
}

void UUWEmoteComponent::SetCurrentWheelIndex(int32 Index)
{
	if (Index >= 0 && Index < EmoteWheels.Num())
	{
		CurrentWheelIndex = Index;
	}
}

TArray<FUWEmoteDefinition> UUWEmoteComponent::GetAllEmotes() const
{
	TArray<FUWEmoteDefinition> Emotes;
	EmoteLibrary.GenerateValueArray(Emotes);
	return Emotes;
}

TArray<FUWEmoteDefinition> UUWEmoteComponent::GetEmotesByCategory(EUWEmoteCategory Category) const
{
	TArray<FUWEmoteDefinition> Result;

	for (const auto& Pair : EmoteLibrary)
	{
		if (Pair.Value.Category == Category)
		{
			Result.Add(Pair.Value);
		}
	}

	return Result;
}

TArray<FUWEmoteDefinition> UUWEmoteComponent::GetOwnedEmotes() const
{
	TArray<FUWEmoteDefinition> Result;

	for (const FName& EmoteID : OwnedEmotes)
	{
		if (const FUWEmoteDefinition* Emote = EmoteLibrary.Find(EmoteID))
		{
			Result.Add(*Emote);
		}
	}

	return Result;
}

bool UUWEmoteComponent::OwnsEmote(FName EmoteID) const
{
	// Default emotes are always owned
	if (const FUWEmoteDefinition* Emote = EmoteLibrary.Find(EmoteID))
	{
		if (Emote->bIsDefault)
		{
			return true;
		}
	}

	return OwnedEmotes.Contains(EmoteID);
}

bool UUWEmoteComponent::UnlockEmote(FName EmoteID)
{
	if (OwnsEmote(EmoteID))
	{
		return false;
	}

	FUWEmoteDefinition Emote;
	if (!GetEmoteDefinition(EmoteID, Emote))
	{
		return false;
	}

	OwnedEmotes.Add(EmoteID);
	OnEmoteUnlocked.Broadcast(Emote);

	SaveData();
	return true;
}

bool UUWEmoteComponent::GetEmoteDefinition(FName EmoteID, FUWEmoteDefinition& OutEmote) const
{
	if (const FUWEmoteDefinition* Emote = EmoteLibrary.Find(EmoteID))
	{
		OutEmote = *Emote;
		return true;
	}
	return false;
}

void UUWEmoteComponent::AddFavoriteEmote(FName EmoteID)
{
	FavoriteEmotes.AddUnique(EmoteID);
	SaveData();
}

void UUWEmoteComponent::RemoveFavoriteEmote(FName EmoteID)
{
	FavoriteEmotes.Remove(EmoteID);
	SaveData();
}

bool UUWEmoteComponent::IsFavoriteEmote(FName EmoteID) const
{
	return FavoriteEmotes.Contains(EmoteID);
}

void UUWEmoteComponent::OnRep_IsPlayingEmote()
{
	if (bIsPlayingEmote)
	{
		// Play emote locally
		FUWEmoteDefinition Emote;
		if (GetEmoteDefinition(CurrentEmoteID, Emote))
		{
			Internal_PlayEmote(Emote);
		}
	}
	else
	{
		Internal_StopEmote();
	}
}

void UUWEmoteComponent::OnRep_CurrentEmoteID()
{
	if (!CurrentEmoteID.IsNone() && bIsPlayingEmote)
	{
		FUWEmoteDefinition Emote;
		if (GetEmoteDefinition(CurrentEmoteID, Emote))
		{
			CurrentEmote = Emote;
			Internal_PlayEmote(Emote);
		}
	}
}

void UUWEmoteComponent::Internal_PlayEmote(const FUWEmoteDefinition& Emote)
{
	if (!MeshComponent.IsValid())
	{
		return;
	}

	UAnimInstance* AnimInstance = MeshComponent->GetAnimInstance();
	if (!AnimInstance)
	{
		return;
	}

	// Load and play montage
	if (!Emote.AnimMontage.IsNull())
	{
		UAnimMontage* Montage = Emote.AnimMontage.LoadSynchronous();
		if (Montage)
		{
			AnimInstance->Montage_Play(Montage);

			// Bind end notification for one-shot emotes
			if (Emote.Type == EUWEmoteType::OneShot)
			{
				FOnMontageEnded EndDelegate;
				EndDelegate.BindUObject(this, &UUWEmoteComponent::OnMontageEnded);
				AnimInstance->Montage_SetEndDelegate(EndDelegate, Montage);
			}
		}
	}

	// Play sound
	if (!Emote.Sound.IsNull())
	{
		USoundBase* Sound = Emote.Sound.LoadSynchronous();
		if (Sound)
		{
			// TODO: Play sound
		}
	}

	// Spawn prop
	if (!Emote.PropClass.IsNull())
	{
		UClass* PropClass = Emote.PropClass.LoadSynchronous();
		if (PropClass)
		{
			FActorSpawnParameters SpawnParams;
			SpawnParams.Owner = GetOwner();
			SpawnedProp = GetWorld()->SpawnActor<AActor>(PropClass, GetOwner()->GetActorLocation(), GetOwner()->GetActorRotation(), SpawnParams);

			if (SpawnedProp.IsValid())
			{
				SpawnedProp->AttachToActor(GetOwner(), FAttachmentTransformRules::SnapToTargetIncludingScale);
			}
		}
	}

	// Disable movement if needed
	if (!Emote.bCanMove)
	{
		if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
		{
			if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
			{
				Movement->DisableMovement();
			}
		}
	}
}

void UUWEmoteComponent::Internal_StopEmote()
{
	if (MeshComponent.IsValid())
	{
		UAnimInstance* AnimInstance = MeshComponent->GetAnimInstance();
		if (AnimInstance)
		{
			AnimInstance->Montage_Stop(0.25f);
		}
	}

	// Destroy prop
	if (SpawnedProp.IsValid())
	{
		SpawnedProp->Destroy();
		SpawnedProp.Reset();
	}

	// Re-enable movement
	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			Movement->SetMovementMode(MOVE_Walking);
		}
	}
}

void UUWEmoteComponent::OnMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
	if (CurrentEmote.Type == EUWEmoteType::OneShot)
	{
		StopEmote();
	}
}

void UUWEmoteComponent::InitializeDefaultEmotes()
{
	// Greetings
	{
		FUWEmoteDefinition Emote;
		Emote.EmoteID = FName("Emote_Wave");
		Emote.DisplayName = NSLOCTEXT("Emotes", "Wave", "Wave");
		Emote.Description = NSLOCTEXT("Emotes", "WaveDesc", "A friendly wave");
		Emote.Category = EUWEmoteCategory::Greetings;
		Emote.Type = EUWEmoteType::OneShot;
		Emote.bIsDefault = true;
		EmoteLibrary.Add(Emote.EmoteID, Emote);
	}
	{
		FUWEmoteDefinition Emote;
		Emote.EmoteID = FName("Emote_Bow");
		Emote.DisplayName = NSLOCTEXT("Emotes", "Bow", "Bow");
		Emote.Description = NSLOCTEXT("Emotes", "BowDesc", "A respectful bow");
		Emote.Category = EUWEmoteCategory::Greetings;
		Emote.Type = EUWEmoteType::OneShot;
		Emote.bIsDefault = true;
		EmoteLibrary.Add(Emote.EmoteID, Emote);
	}

	// Expressions
	{
		FUWEmoteDefinition Emote;
		Emote.EmoteID = FName("Emote_Laugh");
		Emote.DisplayName = NSLOCTEXT("Emotes", "Laugh", "Laugh");
		Emote.Description = NSLOCTEXT("Emotes", "LaughDesc", "Laughing out loud");
		Emote.Category = EUWEmoteCategory::Expressions;
		Emote.Type = EUWEmoteType::OneShot;
		Emote.bIsDefault = true;
		EmoteLibrary.Add(Emote.EmoteID, Emote);
	}
	{
		FUWEmoteDefinition Emote;
		Emote.EmoteID = FName("Emote_Cry");
		Emote.DisplayName = NSLOCTEXT("Emotes", "Cry", "Cry");
		Emote.Description = NSLOCTEXT("Emotes", "CryDesc", "Crying");
		Emote.Category = EUWEmoteCategory::Expressions;
		Emote.Type = EUWEmoteType::OneShot;
		Emote.bIsDefault = true;
		EmoteLibrary.Add(Emote.EmoteID, Emote);
	}

	// Actions
	{
		FUWEmoteDefinition Emote;
		Emote.EmoteID = FName("Emote_Sit");
		Emote.DisplayName = NSLOCTEXT("Emotes", "Sit", "Sit");
		Emote.Description = NSLOCTEXT("Emotes", "SitDesc", "Sit down");
		Emote.Category = EUWEmoteCategory::Actions;
		Emote.Type = EUWEmoteType::Toggle;
		Emote.bIsDefault = true;
		Emote.bCanMove = false;
		EmoteLibrary.Add(Emote.EmoteID, Emote);
	}
	{
		FUWEmoteDefinition Emote;
		Emote.EmoteID = FName("Emote_Clap");
		Emote.DisplayName = NSLOCTEXT("Emotes", "Clap", "Clap");
		Emote.Description = NSLOCTEXT("Emotes", "ClapDesc", "Applause");
		Emote.Category = EUWEmoteCategory::Actions;
		Emote.Type = EUWEmoteType::Looping;
		Emote.bIsDefault = true;
		EmoteLibrary.Add(Emote.EmoteID, Emote);
	}

	// Reactions
	{
		FUWEmoteDefinition Emote;
		Emote.EmoteID = FName("Emote_ThumbsUp");
		Emote.DisplayName = NSLOCTEXT("Emotes", "ThumbsUp", "Thumbs Up");
		Emote.Description = NSLOCTEXT("Emotes", "ThumbsUpDesc", "Showing approval");
		Emote.Category = EUWEmoteCategory::Reactions;
		Emote.Type = EUWEmoteType::OneShot;
		Emote.bIsDefault = true;
		EmoteLibrary.Add(Emote.EmoteID, Emote);
	}
	{
		FUWEmoteDefinition Emote;
		Emote.EmoteID = FName("Emote_Facepalm");
		Emote.DisplayName = NSLOCTEXT("Emotes", "Facepalm", "Facepalm");
		Emote.Description = NSLOCTEXT("Emotes", "FacepalmDesc", "Expressing disbelief");
		Emote.Category = EUWEmoteCategory::Reactions;
		Emote.Type = EUWEmoteType::OneShot;
		Emote.bIsDefault = true;
		EmoteLibrary.Add(Emote.EmoteID, Emote);
	}

	// Dances
	{
		FUWEmoteDefinition Emote;
		Emote.EmoteID = FName("Emote_Dance1");
		Emote.DisplayName = NSLOCTEXT("Emotes", "Dance1", "Dance");
		Emote.Description = NSLOCTEXT("Emotes", "Dance1Desc", "Basic dance moves");
		Emote.Category = EUWEmoteCategory::Dances;
		Emote.Type = EUWEmoteType::Looping;
		Emote.bIsDefault = true;
		EmoteLibrary.Add(Emote.EmoteID, Emote);
	}
}

void UUWEmoteComponent::InitializeDefaultWheels()
{
	// Default wheel
	FUWEmoteWheel DefaultWheel;
	DefaultWheel.WheelName = TEXT("Default");

	FUWEmoteWheelSlot Slot0;
	Slot0.SlotIndex = 0;
	Slot0.EmoteID = FName("Emote_Wave");
	DefaultWheel.Slots.Add(Slot0);

	FUWEmoteWheelSlot Slot1;
	Slot1.SlotIndex = 1;
	Slot1.EmoteID = FName("Emote_ThumbsUp");
	DefaultWheel.Slots.Add(Slot1);

	FUWEmoteWheelSlot Slot2;
	Slot2.SlotIndex = 2;
	Slot2.EmoteID = FName("Emote_Sit");
	DefaultWheel.Slots.Add(Slot2);

	FUWEmoteWheelSlot Slot3;
	Slot3.SlotIndex = 3;
	Slot3.EmoteID = FName("Emote_Dance1");
	DefaultWheel.Slots.Add(Slot3);

	EmoteWheels.Add(DefaultWheel);
}

USkeletalMeshComponent* UUWEmoteComponent::FindMeshComponent() const
{
	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		return Character->GetMesh();
	}

	return GetOwner()->FindComponentByClass<USkeletalMeshComponent>();
}

void UUWEmoteComponent::LoadData()
{
	// TODO: Load from save game
}

void UUWEmoteComponent::SaveData()
{
	// TODO: Save to save game
}
