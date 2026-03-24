// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UWPhotoMode.generated.h"

UENUM(BlueprintType)
enum class EUWPhotoFilter : uint8
{
	None,
	Vintage,
	BlackAndWhite,
	Sepia,
	Cool,
	Warm,
	Dramatic,
	Bright,
	Film,
	Noir
};

UENUM(BlueprintType)
enum class EUWPhotoFrame : uint8
{
	None,
	Polaroid,
	Classic,
	Modern,
	Rounded,
	Vignette,
	Film35mm,
	Cinematic
};

USTRUCT(BlueprintType)
struct UWCHARACTER_API FUWPhotoSettings
{
	GENERATED_BODY()

	// Field of view
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo", meta = (ClampMin = "10", ClampMax = "120"))
	float FieldOfView = 90.0f;

	// Depth of field
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo")
	bool bEnableDepthOfField = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo", meta = (ClampMin = "0.1", ClampMax = "10.0"))
	float FocalDistance = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo", meta = (ClampMin = "0.5", ClampMax = "32.0"))
	float Aperture = 2.8f;

	// Filter
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo")
	EUWPhotoFilter Filter = EUWPhotoFilter::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FilterIntensity = 1.0f;

	// Frame
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo")
	EUWPhotoFrame Frame = EUWPhotoFrame::None;

	// Exposure
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo", meta = (ClampMin = "-5.0", ClampMax = "5.0"))
	float Exposure = 0.0f;

	// Saturation
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float Saturation = 1.0f;

	// Contrast
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float Contrast = 1.0f;

	// Brightness
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float Brightness = 1.0f;

	// Hide UI elements
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo")
	bool bHideUI = true;

	// Hide other players
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo")
	bool bHideOtherPlayers = false;

	// Show selfie mode (see self)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo")
	bool bSelfieMode = false;

	// Camera roll angle
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo", meta = (ClampMin = "-180.0", ClampMax = "180.0"))
	float CameraRoll = 0.0f;

	// Resolution multiplier
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo", meta = (ClampMin = "1", ClampMax = "4"))
	int32 ResolutionMultiplier = 1;
};

USTRUCT(BlueprintType)
struct UWCHARACTER_API FUWPhotoData
{
	GENERATED_BODY()

	// Photo ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo")
	FString PhotoID;

	// Thumbnail
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo")
	TArray<uint8> ThumbnailData;

	// Full resolution path
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo")
	FString FullResolutionPath;

	// World ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo")
	FString WorldID;

	// World name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo")
	FString WorldName;

	// Location in world
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo")
	FVector Location;

	// Camera rotation
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo")
	FRotator Rotation;

	// Settings used
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo")
	FUWPhotoSettings Settings;

	// Timestamp
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo")
	FDateTime Timestamp;

	// Players in photo
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo")
	TArray<FString> PlayersInPhoto;

	// Is favorite
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Photo")
	bool bIsFavorite = false;

	FUWPhotoData() : Location(FVector::ZeroVector), Rotation(FRotator::ZeroRotator), Timestamp(FDateTime::Now()) {}
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPhotoModeEntered);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPhotoModeExited);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPhotoTaken, const FUWPhotoData&, Photo);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPhotoSettingsChanged, const FUWPhotoSettings&, Settings);

/**
 * Photo mode component - allows taking screenshots with effects
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class UWCHARACTER_API UUWPhotoModeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWPhotoModeComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// --- Photo Mode Control ---

	// Enter photo mode
	UFUNCTION(BlueprintCallable, Category = "PhotoMode")
	void EnterPhotoMode();

	// Exit photo mode
	UFUNCTION(BlueprintCallable, Category = "PhotoMode")
	void ExitPhotoMode();

	// Is in photo mode
	UFUNCTION(BlueprintCallable, Category = "PhotoMode")
	bool IsInPhotoMode() const { return bIsInPhotoMode; }

	// Toggle photo mode
	UFUNCTION(BlueprintCallable, Category = "PhotoMode")
	void TogglePhotoMode();

	// --- Camera Control ---

	// Move camera
	UFUNCTION(BlueprintCallable, Category = "PhotoMode")
	void MoveCamera(FVector Delta);

	// Rotate camera
	UFUNCTION(BlueprintCallable, Category = "PhotoMode")
	void RotateCamera(FRotator Delta);

	// Reset camera position
	UFUNCTION(BlueprintCallable, Category = "PhotoMode")
	void ResetCamera();

	// Get camera transform
	UFUNCTION(BlueprintCallable, Category = "PhotoMode")
	FTransform GetCameraTransform() const;

	// Set camera transform
	UFUNCTION(BlueprintCallable, Category = "PhotoMode")
	void SetCameraTransform(const FTransform& Transform);

	// --- Settings ---

	// Get photo settings
	UFUNCTION(BlueprintCallable, Category = "PhotoMode")
	FUWPhotoSettings GetPhotoSettings() const { return PhotoSettings; }

	// Set photo settings
	UFUNCTION(BlueprintCallable, Category = "PhotoMode")
	void SetPhotoSettings(const FUWPhotoSettings& Settings);

	// Set FOV
	UFUNCTION(BlueprintCallable, Category = "PhotoMode")
	void SetFieldOfView(float FOV);

	// Set filter
	UFUNCTION(BlueprintCallable, Category = "PhotoMode")
	void SetFilter(EUWPhotoFilter Filter);

	// Set frame
	UFUNCTION(BlueprintCallable, Category = "PhotoMode")
	void SetFrame(EUWPhotoFrame Frame);

	// Toggle depth of field
	UFUNCTION(BlueprintCallable, Category = "PhotoMode")
	void SetDepthOfFieldEnabled(bool bEnabled);

	// Set focal distance
	UFUNCTION(BlueprintCallable, Category = "PhotoMode")
	void SetFocalDistance(float Distance);

	// Toggle selfie mode
	UFUNCTION(BlueprintCallable, Category = "PhotoMode")
	void SetSelfieMode(bool bEnabled);

	// --- Capture ---

	// Take photo
	UFUNCTION(BlueprintCallable, Category = "PhotoMode")
	FUWPhotoData TakePhoto();

	// Get all saved photos
	UFUNCTION(BlueprintCallable, Category = "PhotoMode")
	TArray<FUWPhotoData> GetSavedPhotos() const { return SavedPhotos; }

	// Delete photo
	UFUNCTION(BlueprintCallable, Category = "PhotoMode")
	bool DeletePhoto(const FString& PhotoID);

	// Set photo favorite
	UFUNCTION(BlueprintCallable, Category = "PhotoMode")
	bool SetPhotoFavorite(const FString& PhotoID, bool bFavorite);

	// --- Events ---

	UPROPERTY(BlueprintAssignable, Category = "PhotoMode|Events")
	FOnPhotoModeEntered OnPhotoModeEntered;

	UPROPERTY(BlueprintAssignable, Category = "PhotoMode|Events")
	FOnPhotoModeExited OnPhotoModeExited;

	UPROPERTY(BlueprintAssignable, Category = "PhotoMode|Events")
	FOnPhotoTaken OnPhotoTaken;

	UPROPERTY(BlueprintAssignable, Category = "PhotoMode|Events")
	FOnPhotoSettingsChanged OnPhotoSettingsChanged;

protected:
	// Is in photo mode
	UPROPERTY()
	bool bIsInPhotoMode = false;

	// Current settings
	UPROPERTY()
	FUWPhotoSettings PhotoSettings;

	// Camera offset from player
	UPROPERTY()
	FVector CameraOffset;

	UPROPERTY()
	FRotator CameraRotation;

	// Camera move speed
	UPROPERTY(EditAnywhere, Category = "PhotoMode")
	float CameraMoveSpeed = 500.0f;

	// Camera rotate speed
	UPROPERTY(EditAnywhere, Category = "PhotoMode")
	float CameraRotateSpeed = 100.0f;

	// Max camera distance
	UPROPERTY(EditAnywhere, Category = "PhotoMode")
	float MaxCameraDistance = 2000.0f;

	// Saved photos
	UPROPERTY()
	TArray<FUWPhotoData> SavedPhotos;

	// Original camera state
	FVector OriginalCameraLocation;
	FRotator OriginalCameraRotation;

	// Apply photo settings to scene
	void ApplyPhotoSettings();

	// Reset photo settings
	void ResetPhotoSettings();

	// Capture screen to texture
	UTexture2D* CaptureScreen();

	// Save photo to disk
	FString SavePhotoToDisk(UTexture2D* Photo, const FString& PhotoID);

	// Load saved photos
	void LoadSavedPhotos();

	// Persist photos metadata to disk
	void SavePhotosMetadata();
};
