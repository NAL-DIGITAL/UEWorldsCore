// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWEmoteTypes.generated.h"

// Emote category
UENUM(BlueprintType)
enum class EUWEmoteCategory : uint8
{
	Greetings,      // Wave, bow, hello
	Expressions,    // Happy, sad, angry
	Dances,         // Dance moves
	Actions,        // Sit, lay, clap
	Poses,          // Photo poses
	Reactions,      // Thumbs up, facepalm
	Props,          // Emotes with props
	Special         // Limited/event emotes
};

// Emote type
UENUM(BlueprintType)
enum class EUWEmoteType : uint8
{
	OneShot,        // Plays once
	Looping,        // Loops until cancelled
	Toggle,         // Toggle on/off (sit, lay)
	Holdable        // Plays while button held
};

// Emote definition
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWEmoteDefinition
{
	GENERATED_BODY()

	// Emote ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Emote")
	FName EmoteID;

	// Display name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Emote")
	FText DisplayName;

	// Description
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Emote")
	FText Description;

	// Category
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Emote")
	EUWEmoteCategory Category = EUWEmoteCategory::Expressions;

	// Type
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Emote")
	EUWEmoteType Type = EUWEmoteType::OneShot;

	// Animation montage
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Emote")
	TSoftObjectPtr<UAnimMontage> AnimMontage;

	// Icon
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Emote")
	TSoftObjectPtr<UTexture2D> Icon;

	// Duration (for one-shot, 0 = animation length)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Emote")
	float Duration = 0.0f;

	// Can move while emoting
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Emote")
	bool bCanMove = false;

	// Has audio
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Emote")
	TSoftObjectPtr<USoundBase> Sound;

	// Prop to spawn (if any)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Emote")
	TSoftClassPtr<AActor> PropClass;

	// Tags
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Emote")
	FGameplayTagContainer Tags;

	// Is default/free
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Emote")
	bool bIsDefault = false;

	// Shop price (soft currency)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Emote")
	int32 Price = 0;

	// Premium price
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Emote")
	int32 PremiumPrice = 0;
};

// Emote wheel slot
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWEmoteWheelSlot
{
	GENERATED_BODY()

	// Slot index (0-7)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Emote")
	int32 SlotIndex = 0;

	// Emote ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Emote")
	FName EmoteID;
};

// Emote wheel configuration
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWEmoteWheel
{
	GENERATED_BODY()

	// Wheel name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Emote")
	FString WheelName;

	// Slots (8 slots per wheel)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Emote")
	TArray<FUWEmoteWheelSlot> Slots;
};
