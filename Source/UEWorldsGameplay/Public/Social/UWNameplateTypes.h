// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWNameplateTypes.generated.h"

// Nameplate visibility mode
UENUM(BlueprintType)
enum class EUWNameplateVisibility : uint8
{
	Always,         // Always visible
	OnLook,         // Visible when looking at player
	OnInteract,     // Visible when interacting
	OnSpeaking,     // Visible when speaking
	Never           // Never visible (incognito)
};

// Nameplate display mode
UENUM(BlueprintType)
enum class EUWNameplateDisplayMode : uint8
{
	Full,           // Name + status + icons
	Minimal,        // Name only
	IconsOnly,      // Just voice/status icons
	Hidden          // Completely hidden
};

// Player status for nameplate
UENUM(BlueprintType)
enum class EUWPlayerStatus : uint8
{
	Active,         // Normal activity
	AFK,            // Away from keyboard
	Busy,           // Do not disturb
	InMenu,         // Viewing menu/UI
	InPhoto,        // Photo mode
	Streaming,      // Broadcasting/recording
	JoinMe,         // Open to invites
	AskMe,          // Ask before inviting
	CustomStatus    // Custom status text
};

// Nameplate icon types
UENUM(BlueprintType)
enum class EUWNameplateIcon : uint8
{
	None,
	Microphone,
	MicrophoneMuted,
	Speaking,
	Deafened,
	Friend,
	BestFriend,
	PartyMember,
	PartyLeader,
	Moderator,
	Developer,
	Patron,
	Verified,
	NewUser,
	Trusted,
	VIP
};

// Nameplate badge for special roles/achievements
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWNameplateBadge
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	FName BadgeID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	UTexture2D* Icon = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	FLinearColor TintColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	FText TooltipText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	int32 Priority = 0; // Higher priority = displayed first

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	bool bAnimated = false;
};

// Nameplate visual configuration
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWNameplateStyle
{
	GENERATED_BODY()

	// Background color
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	FLinearColor BackgroundColor = FLinearColor(0.0f, 0.0f, 0.0f, 0.5f);

	// Name text color (overrides trust color if set)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	FLinearColor NameColor = FLinearColor::White;

	// Use trust rank color for name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	bool bUseTrustColor = true;

	// Status text color
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	FLinearColor StatusColor = FLinearColor(0.7f, 0.7f, 0.7f, 1.0f);

	// Border color (for premium users)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	FLinearColor BorderColor = FLinearColor::Transparent;

	// Border width (0 = no border)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	float BorderWidth = 0.0f;

	// Glow effect color
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	FLinearColor GlowColor = FLinearColor::Transparent;

	// Font size multiplier
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate", meta = (ClampMin = "0.5", ClampMax = "2.0"))
	float FontScale = 1.0f;

	// Custom background texture
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	UTexture2D* BackgroundTexture = nullptr;
};

// Nameplate data for a specific player
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWNameplateData
{
	GENERATED_BODY()

	// Player identifier
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	FString PlayerID;

	// Display name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	FString DisplayName;

	// Current status
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	EUWPlayerStatus Status = EUWPlayerStatus::Active;

	// Custom status text (if Status == CustomStatus)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	FString CustomStatusText;

	// Trust rank name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	FString TrustRankName;

	// Trust rank color
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	FLinearColor TrustColor = FLinearColor::White;

	// Active icons
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	TArray<EUWNameplateIcon> Icons;

	// Badges
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	TArray<FUWNameplateBadge> Badges;

	// Custom style (null = default)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	FUWNameplateStyle Style;

	// Is speaking (for voice indicator)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	bool bIsSpeaking = false;

	// Speaking volume level (0-1)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	float SpeakingLevel = 0.0f;

	// Is friend
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	bool bIsFriend = false;

	// Is in party
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	bool bIsInParty = false;

	// Is blocked (nameplate may be hidden)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	bool bIsBlocked = false;
};

// Nameplate settings for local player
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWNameplateSettings
{
	GENERATED_BODY()

	// --- Visibility Settings ---

	// Who can see my nameplate
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	EUWNameplateVisibility MyNameplateVisibility = EUWNameplateVisibility::Always;

	// Display mode for my nameplate
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	EUWNameplateDisplayMode MyDisplayMode = EUWNameplateDisplayMode::Full;

	// --- Other Players Settings ---

	// Show nameplates for other players
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	bool bShowOtherNameplates = true;

	// Display mode for other nameplates
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	EUWNameplateDisplayMode OtherDisplayMode = EUWNameplateDisplayMode::Full;

	// Show nameplates only for friends
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	bool bFriendsOnly = false;

	// Show trust rank on nameplates
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	bool bShowTrustRank = true;

	// Show voice indicators
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	bool bShowVoiceIndicators = true;

	// Show status icons
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	bool bShowStatusIcons = true;

	// Show badges
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	bool bShowBadges = true;

	// --- Distance Settings ---

	// Max distance to show full nameplate (cm)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate", meta = (ClampMin = "100", ClampMax = "10000"))
	float MaxFullDistance = 1000.0f;

	// Max distance to show minimal nameplate (cm)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate", meta = (ClampMin = "100", ClampMax = "20000"))
	float MaxMinimalDistance = 3000.0f;

	// Fade out distance (cm)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate", meta = (ClampMin = "100", ClampMax = "30000"))
	float FadeOutDistance = 5000.0f;

	// Scale reduction with distance
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	bool bScaleWithDistance = true;

	// Minimum scale at max distance
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float MinDistanceScale = 0.5f;

	// --- Look Detection ---

	// Require looking at player to show nameplate
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate")
	bool bRequireLookAt = false;

	// Angle threshold for "looking at" detection (degrees)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate", meta = (ClampMin = "5", ClampMax = "90"))
	float LookAtAngle = 30.0f;

	// Time to show nameplate after looking away (seconds)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate", meta = (ClampMin = "0", ClampMax = "10"))
	float LookAtPersistTime = 2.0f;

	// --- Performance ---

	// Max nameplates to render at once
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate", meta = (ClampMin = "5", ClampMax = "100"))
	int32 MaxVisibleNameplates = 30;

	// Update frequency for distant nameplates (seconds)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nameplate", meta = (ClampMin = "0.1", ClampMax = "2.0"))
	float DistantUpdateInterval = 0.5f;
};

// Status text helper
UCLASS(BlueprintType)
class UEWORLDSGAMEPLAY_API UUWNameplateHelper : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// Get display text for status
	UFUNCTION(BlueprintPure, Category = "Nameplate")
	static FText GetStatusDisplayText(EUWPlayerStatus Status);

	// Get icon for status
	UFUNCTION(BlueprintPure, Category = "Nameplate")
	static EUWNameplateIcon GetStatusIcon(EUWPlayerStatus Status);

	// Get default trust color for rank name
	UFUNCTION(BlueprintPure, Category = "Nameplate")
	static FLinearColor GetTrustRankColor(const FString& RankName);
};
