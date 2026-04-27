// Copyright NALWorlds Team. All Rights Reserved.

#include "Camera/UWPhotoMode.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "HighResScreenshot.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/PlatformFileManager.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonReader.h"

DEFINE_LOG_CATEGORY_STATIC(LogUWPhotoMode, Log, All);

UUWPhotoModeComponent::UUWPhotoModeComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UUWPhotoModeComponent::BeginPlay()
{
	Super::BeginPlay();
	LoadSavedPhotos();
}

void UUWPhotoModeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bIsInPhotoMode)
	{
		return;
	}

	// Apply camera transform: override the player camera manager's view target
	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (APlayerController* PC = Cast<APlayerController>(Character->GetController()))
		{
			if (APlayerCameraManager* CameraManager = PC->PlayerCameraManager)
			{
				FVector CameraLocation = Character->GetActorLocation() + CameraOffset;
				FRotator FinalRotation = CameraRotation;
				FinalRotation.Roll += PhotoSettings.CameraRoll;

				CameraManager->SetActorLocationAndRotation(CameraLocation, FinalRotation);

				// Apply FOV
				CameraManager->SetFOV(PhotoSettings.FieldOfView);
			}
		}
	}
}

void UUWPhotoModeComponent::EnterPhotoMode()
{
	if (bIsInPhotoMode)
	{
		return;
	}

	bIsInPhotoMode = true;
	PrimaryComponentTick.SetTickFunctionEnable(true);

	// Store original camera state
	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		// Disable character movement
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			Movement->DisableMovement();
		}
	}

	// Reset camera offset
	CameraOffset = FVector::ZeroVector;
	CameraRotation = FRotator::ZeroRotator;

	ApplyPhotoSettings();
	OnPhotoModeEntered.Broadcast();
}

void UUWPhotoModeComponent::ExitPhotoMode()
{
	if (!bIsInPhotoMode)
	{
		return;
	}

	bIsInPhotoMode = false;
	PrimaryComponentTick.SetTickFunctionEnable(false);

	// Re-enable character movement
	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			Movement->SetMovementMode(MOVE_Walking);
		}
	}

	// Restore player visibility in case selfie mode had toggled it
	if (AActor* Owner = GetOwner())
	{
		Owner->SetActorHiddenInGame(false);
	}
	PhotoSettings.bSelfieMode = false;

	ResetPhotoSettings();
	OnPhotoModeExited.Broadcast();
}

void UUWPhotoModeComponent::TogglePhotoMode()
{
	if (bIsInPhotoMode)
	{
		ExitPhotoMode();
	}
	else
	{
		EnterPhotoMode();
	}
}

void UUWPhotoModeComponent::MoveCamera(FVector Delta)
{
	if (!bIsInPhotoMode)
	{
		return;
	}

	// Transform delta by camera rotation
	FVector WorldDelta = CameraRotation.RotateVector(Delta * CameraMoveSpeed * GetWorld()->GetDeltaSeconds());
	CameraOffset += WorldDelta;

	// Clamp distance
	if (CameraOffset.Size() > MaxCameraDistance)
	{
		CameraOffset = CameraOffset.GetSafeNormal() * MaxCameraDistance;
	}
}

void UUWPhotoModeComponent::RotateCamera(FRotator Delta)
{
	if (!bIsInPhotoMode)
	{
		return;
	}

	CameraRotation += Delta * CameraRotateSpeed * GetWorld()->GetDeltaSeconds();
	CameraRotation.Normalize();

	// Clamp pitch
	CameraRotation.Pitch = FMath::Clamp(CameraRotation.Pitch, -89.0f, 89.0f);
}

void UUWPhotoModeComponent::ResetCamera()
{
	CameraOffset = FVector::ZeroVector;
	CameraRotation = FRotator::ZeroRotator;
}

FTransform UUWPhotoModeComponent::GetCameraTransform() const
{
	FVector Location = GetOwner()->GetActorLocation() + CameraOffset;
	return FTransform(CameraRotation, Location);
}

void UUWPhotoModeComponent::SetCameraTransform(const FTransform& Transform)
{
	CameraOffset = Transform.GetLocation() - GetOwner()->GetActorLocation();
	CameraRotation = Transform.GetRotation().Rotator();
}

void UUWPhotoModeComponent::SetPhotoSettings(const FUWPhotoSettings& Settings)
{
	PhotoSettings = Settings;

	if (bIsInPhotoMode)
	{
		ApplyPhotoSettings();
	}

	OnPhotoSettingsChanged.Broadcast(PhotoSettings);
}

void UUWPhotoModeComponent::SetFieldOfView(float FOV)
{
	PhotoSettings.FieldOfView = FMath::Clamp(FOV, 10.0f, 120.0f);

	if (bIsInPhotoMode)
	{
		ApplyPhotoSettings();
	}
}

void UUWPhotoModeComponent::SetFilter(EUWPhotoFilter Filter)
{
	PhotoSettings.Filter = Filter;

	if (bIsInPhotoMode)
	{
		ApplyPhotoSettings();
	}
}

void UUWPhotoModeComponent::SetFrame(EUWPhotoFrame Frame)
{
	PhotoSettings.Frame = Frame;
}

void UUWPhotoModeComponent::SetDepthOfFieldEnabled(bool bEnabled)
{
	PhotoSettings.bEnableDepthOfField = bEnabled;

	if (bIsInPhotoMode)
	{
		ApplyPhotoSettings();
	}
}

void UUWPhotoModeComponent::SetFocalDistance(float Distance)
{
	PhotoSettings.FocalDistance = FMath::Clamp(Distance, 0.1f, 10.0f);

	if (bIsInPhotoMode)
	{
		ApplyPhotoSettings();
	}
}

void UUWPhotoModeComponent::SetSelfieMode(bool bEnabled)
{
	PhotoSettings.bSelfieMode = bEnabled;

	// In selfie mode, show the player (hidden=false); otherwise hide them (hidden=true)
	if (AActor* Owner = GetOwner())
	{
		Owner->SetActorHiddenInGame(!bEnabled);
	}
}

FUWPhotoData UUWPhotoModeComponent::TakePhoto()
{
	FUWPhotoData PhotoData;
	PhotoData.PhotoID = FGuid::NewGuid().ToString();
	PhotoData.Timestamp = FDateTime::Now();
	PhotoData.Settings = PhotoSettings;
	PhotoData.Location = GetOwner()->GetActorLocation() + CameraOffset;
	PhotoData.Rotation = CameraRotation;

	// Populate world info from current world
	if (UWorld* World = GetWorld())
	{
		PhotoData.WorldName = World->GetMapName();
		PhotoData.WorldName.RemoveFromStart(World->StreamingLevelsPrefix);
		PhotoData.WorldID = PhotoData.WorldName;
	}

	// Capture screen — may fail if viewport is not ready or ReadPixels fails
	UTexture2D* CapturedTexture = CaptureScreen();
	if (CapturedTexture)
	{
		PhotoData.FullResolutionPath = SavePhotoToDisk(CapturedTexture, PhotoData.PhotoID);
	}
	else
	{
		UE_LOG(LogUWPhotoMode, Warning, TEXT("TakePhoto: Screen capture failed — photo saved without image"));
	}

	// Add to saved photos and persist metadata
	SavedPhotos.Add(PhotoData);
	SavePhotosMetadata();

	OnPhotoTaken.Broadcast(PhotoData);

	return PhotoData;
}

bool UUWPhotoModeComponent::DeletePhoto(const FString& PhotoID)
{
	int32 Index = SavedPhotos.IndexOfByPredicate([&PhotoID](const FUWPhotoData& P) {
		return P.PhotoID == PhotoID;
	});

	if (Index == INDEX_NONE)
	{
		return false;
	}

	// Delete file
	if (!SavedPhotos[Index].FullResolutionPath.IsEmpty())
	{
		IFileManager::Get().Delete(*SavedPhotos[Index].FullResolutionPath);
	}

	SavedPhotos.RemoveAt(Index);
	SavePhotosMetadata();
	return true;
}

bool UUWPhotoModeComponent::SetPhotoFavorite(const FString& PhotoID, bool bFavorite)
{
	for (FUWPhotoData& Photo : SavedPhotos)
	{
		if (Photo.PhotoID == PhotoID)
		{
			Photo.bIsFavorite = bFavorite;
			return true;
		}
	}
	return false;
}

void UUWPhotoModeComponent::ApplyPhotoSettings()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		return;
	}

	APlayerController* PC = Cast<APlayerController>(Character->GetController());
	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}

	// Apply FOV
	PC->PlayerCameraManager->SetFOV(PhotoSettings.FieldOfView);

	// Apply post-process settings via camera manager's post-process blend
	FPostProcessSettings PPSettings;
	PPSettings.bOverride_AutoExposureBias = true;
	PPSettings.AutoExposureBias = PhotoSettings.Exposure;

	PPSettings.bOverride_ColorSaturation = true;
	PPSettings.ColorSaturation = FVector4(PhotoSettings.Saturation, PhotoSettings.Saturation, PhotoSettings.Saturation, 1.0f);

	PPSettings.bOverride_ColorContrast = true;
	PPSettings.ColorContrast = FVector4(PhotoSettings.Contrast, PhotoSettings.Contrast, PhotoSettings.Contrast, 1.0f);

	PPSettings.bOverride_ColorGain = true;
	PPSettings.ColorGain = FVector4(PhotoSettings.Brightness, PhotoSettings.Brightness, PhotoSettings.Brightness, 1.0f);

	// Depth of field
	if (PhotoSettings.bEnableDepthOfField)
	{
		PPSettings.bOverride_DepthOfFieldFstop = true;
		PPSettings.DepthOfFieldFstop = PhotoSettings.Aperture;

		PPSettings.bOverride_DepthOfFieldFocalDistance = true;
		PPSettings.DepthOfFieldFocalDistance = PhotoSettings.FocalDistance * 100.0f; // Convert meters to UU
	}

	// Apply filter-specific color grading
	switch (PhotoSettings.Filter)
	{
	case EUWPhotoFilter::Vintage:
		PPSettings.bOverride_ColorSaturation = true;
		PPSettings.ColorSaturation = FVector4(0.7f, 0.7f, 0.7f, 1.0f) * PhotoSettings.FilterIntensity + FVector4(1,1,1,1) * (1.0f - PhotoSettings.FilterIntensity);
		PPSettings.bOverride_ColorGamma = true;
		PPSettings.ColorGamma = FVector4(1.0f, 0.95f, 0.85f, 1.0f);
		break;

	case EUWPhotoFilter::BlackAndWhite:
		PPSettings.bOverride_ColorSaturation = true;
		PPSettings.ColorSaturation = FVector4(FMath::Lerp(1.0f, 0.0f, PhotoSettings.FilterIntensity), FMath::Lerp(1.0f, 0.0f, PhotoSettings.FilterIntensity), FMath::Lerp(1.0f, 0.0f, PhotoSettings.FilterIntensity), 1.0f);
		break;

	case EUWPhotoFilter::Sepia:
		PPSettings.bOverride_ColorSaturation = true;
		PPSettings.ColorSaturation = FVector4(FMath::Lerp(1.0f, 0.1f, PhotoSettings.FilterIntensity), FMath::Lerp(1.0f, 0.1f, PhotoSettings.FilterIntensity), FMath::Lerp(1.0f, 0.1f, PhotoSettings.FilterIntensity), 1.0f);
		PPSettings.bOverride_ColorGain = true;
		PPSettings.ColorGain = FVector4(FMath::Lerp(1.0f, 1.2f, PhotoSettings.FilterIntensity), FMath::Lerp(1.0f, 1.0f, PhotoSettings.FilterIntensity), FMath::Lerp(1.0f, 0.8f, PhotoSettings.FilterIntensity), 1.0f);
		break;

	case EUWPhotoFilter::Cool:
		PPSettings.bOverride_ColorGain = true;
		PPSettings.ColorGain = FVector4(FMath::Lerp(1.0f, 0.9f, PhotoSettings.FilterIntensity), FMath::Lerp(1.0f, 0.95f, PhotoSettings.FilterIntensity), FMath::Lerp(1.0f, 1.15f, PhotoSettings.FilterIntensity), 1.0f);
		break;

	case EUWPhotoFilter::Warm:
		PPSettings.bOverride_ColorGain = true;
		PPSettings.ColorGain = FVector4(FMath::Lerp(1.0f, 1.15f, PhotoSettings.FilterIntensity), FMath::Lerp(1.0f, 1.05f, PhotoSettings.FilterIntensity), FMath::Lerp(1.0f, 0.9f, PhotoSettings.FilterIntensity), 1.0f);
		break;

	case EUWPhotoFilter::Dramatic:
		PPSettings.bOverride_ColorContrast = true;
		PPSettings.ColorContrast = FVector4(FMath::Lerp(1.0f, 1.4f, PhotoSettings.FilterIntensity), FMath::Lerp(1.0f, 1.4f, PhotoSettings.FilterIntensity), FMath::Lerp(1.0f, 1.4f, PhotoSettings.FilterIntensity), 1.0f);
		PPSettings.bOverride_ColorSaturation = true;
		PPSettings.ColorSaturation = FVector4(FMath::Lerp(1.0f, 1.2f, PhotoSettings.FilterIntensity), FMath::Lerp(1.0f, 1.2f, PhotoSettings.FilterIntensity), FMath::Lerp(1.0f, 1.2f, PhotoSettings.FilterIntensity), 1.0f);
		break;

	case EUWPhotoFilter::Bright:
		PPSettings.bOverride_AutoExposureBias = true;
		PPSettings.AutoExposureBias = PhotoSettings.Exposure + PhotoSettings.FilterIntensity * 1.5f;
		PPSettings.bOverride_BloomIntensity = true;
		PPSettings.BloomIntensity = FMath::Lerp(0.675f, 1.5f, PhotoSettings.FilterIntensity);
		break;

	case EUWPhotoFilter::Film:
		PPSettings.bOverride_FilmGrainIntensity = true;
		PPSettings.FilmGrainIntensity = PhotoSettings.FilterIntensity * 0.5f;
		PPSettings.bOverride_ColorSaturation = true;
		PPSettings.ColorSaturation = FVector4(FMath::Lerp(1.0f, 0.85f, PhotoSettings.FilterIntensity), FMath::Lerp(1.0f, 0.85f, PhotoSettings.FilterIntensity), FMath::Lerp(1.0f, 0.85f, PhotoSettings.FilterIntensity), 1.0f);
		break;

	case EUWPhotoFilter::Noir:
		PPSettings.bOverride_ColorSaturation = true;
		PPSettings.ColorSaturation = FVector4(FMath::Lerp(1.0f, 0.0f, PhotoSettings.FilterIntensity), FMath::Lerp(1.0f, 0.0f, PhotoSettings.FilterIntensity), FMath::Lerp(1.0f, 0.0f, PhotoSettings.FilterIntensity), 1.0f);
		PPSettings.bOverride_ColorContrast = true;
		PPSettings.ColorContrast = FVector4(FMath::Lerp(1.0f, 1.6f, PhotoSettings.FilterIntensity), FMath::Lerp(1.0f, 1.6f, PhotoSettings.FilterIntensity), FMath::Lerp(1.0f, 1.6f, PhotoSettings.FilterIntensity), 1.0f);
		PPSettings.bOverride_VignetteIntensity = true;
		PPSettings.VignetteIntensity = FMath::Lerp(0.4f, 1.0f, PhotoSettings.FilterIntensity);
		break;

	case EUWPhotoFilter::None:
	default:
		break;
	}

	// Apply via camera manager's post-process blend weight
	PC->PlayerCameraManager->SetGameCameraCutThisFrame();
}

void UUWPhotoModeComponent::ResetPhotoSettings()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		return;
	}

	APlayerController* PC = Cast<APlayerController>(Character->GetController());
	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}

	// Reset FOV to default
	PC->PlayerCameraManager->SetFOV(0.0f); // 0 = use default FOV
}

UTexture2D* UUWPhotoModeComponent::CaptureScreen()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	UGameViewportClient* ViewportClient = World->GetGameViewport();
	if (!ViewportClient || !ViewportClient->Viewport)
	{
		UE_LOG(LogUWPhotoMode, Warning, TEXT("CaptureScreen: No viewport client available"));
		return nullptr;
	}

	// Request a high-resolution screenshot via the viewport
	// The resolution multiplier scales the render resolution
	FHighResScreenshotConfig& Config = GetHighResScreenshotConfig();
	Config.SetResolution(
		ViewportClient->Viewport->GetSizeXY().X * PhotoSettings.ResolutionMultiplier,
		ViewportClient->Viewport->GetSizeXY().Y * PhotoSettings.ResolutionMultiplier,
		1.0f);

	// Use viewport to read pixels directly for the texture
	TArray<FColor> Bitmap;
	FIntVector Size(ViewportClient->Viewport->GetSizeXY().X, ViewportClient->Viewport->GetSizeXY().Y, 0);

	if (!ViewportClient->Viewport->ReadPixels(Bitmap))
	{
		UE_LOG(LogUWPhotoMode, Warning, TEXT("CaptureScreen: Failed to read viewport pixels"));
		return nullptr;
	}

	// Create texture from captured pixels
	UTexture2D* Texture = UTexture2D::CreateTransient(Size.X, Size.Y, PF_B8G8R8A8);
	if (!Texture)
	{
		UE_LOG(LogUWPhotoMode, Warning, TEXT("CaptureScreen: Failed to create transient texture"));
		return nullptr;
	}

	// Lock and copy pixel data
	void* TextureData = Texture->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
	FMemory::Memcpy(TextureData, Bitmap.GetData(), Bitmap.Num() * sizeof(FColor));
	Texture->GetPlatformData()->Mips[0].BulkData.Unlock();
	Texture->UpdateResource();

	UE_LOG(LogUWPhotoMode, Log, TEXT("CaptureScreen: Captured %dx%d screenshot"), Size.X, Size.Y);

	return Texture;
}

FString UUWPhotoModeComponent::SavePhotoToDisk(UTexture2D* Photo, const FString& PhotoID)
{
	if (!Photo)
	{
		return FString();
	}

	// Get save directory
	FString SaveDir = FPaths::ProjectSavedDir() / TEXT("Photos");
	IFileManager::Get().MakeDirectory(*SaveDir, true);

	FString FilePath = SaveDir / (PhotoID + TEXT(".png"));

	// Read texture data from the texture's platform data
	FTexturePlatformData* PlatformData = Photo->GetPlatformData();
	if (!PlatformData || PlatformData->Mips.Num() == 0)
	{
		UE_LOG(LogUWPhotoMode, Warning, TEXT("SavePhotoToDisk: No mip data in texture for photo %s"), *PhotoID);
		return FString();
	}

	int32 Width = PlatformData->Mips[0].SizeX;
	int32 Height = PlatformData->Mips[0].SizeY;

	const void* MipData = PlatformData->Mips[0].BulkData.LockReadOnly();
	if (!MipData)
	{
		UE_LOG(LogUWPhotoMode, Warning, TEXT("SavePhotoToDisk: Failed to lock mip data for photo %s"), *PhotoID);
		return FString();
	}

	// Convert to FColor array for image export
	TArray<FColor> Bitmap;
	Bitmap.SetNumUninitialized(Width * Height);
	FMemory::Memcpy(Bitmap.GetData(), MipData, Width * Height * sizeof(FColor));
	PlatformData->Mips[0].BulkData.Unlock();

	// Save as PNG using FImageUtils
	TArray64<uint8> PNGData;
	FImageUtils::PNGCompressImageArray(Width, Height, Bitmap, PNGData);

	if (PNGData.Num() > 0 && FFileHelper::SaveArrayToFile(PNGData, *FilePath))
	{
		UE_LOG(LogUWPhotoMode, Log, TEXT("SavePhotoToDisk: Saved photo %s to %s (%dx%d)"), *PhotoID, *FilePath, Width, Height);
	}
	else
	{
		UE_LOG(LogUWPhotoMode, Warning, TEXT("SavePhotoToDisk: Failed to save photo %s to %s"), *PhotoID, *FilePath);
		return FString();
	}

	return FilePath;
}

void UUWPhotoModeComponent::LoadSavedPhotos()
{
	SavedPhotos.Empty();

	FString SaveDir = FPaths::ProjectSavedDir() / TEXT("Photos");
	FString MetadataFile = SaveDir / TEXT("photos_metadata.json");

	FString JsonString;
	if (!FFileHelper::LoadFileToString(JsonString, *MetadataFile))
	{
		// No saved photos metadata file yet — not an error on first run
		return;
	}

	TSharedPtr<FJsonValue> JsonParsed;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonString);
	if (!FJsonSerializer::Deserialize(Reader, JsonParsed) || !JsonParsed.IsValid())
	{
		UE_LOG(LogUWPhotoMode, Warning, TEXT("LoadSavedPhotos: Failed to parse metadata JSON"));
		return;
	}

	const TArray<TSharedPtr<FJsonValue>>* PhotoArray;
	if (!JsonParsed->TryGetArray(PhotoArray))
	{
		return;
	}

	for (const TSharedPtr<FJsonValue>& PhotoVal : *PhotoArray)
	{
		const TSharedPtr<FJsonObject>* PhotoObj;
		if (!PhotoVal->TryGetObject(PhotoObj))
		{
			continue;
		}

		FUWPhotoData Photo;
		Photo.PhotoID = (*PhotoObj)->GetStringField(TEXT("PhotoID"));
		Photo.FullResolutionPath = (*PhotoObj)->GetStringField(TEXT("FullResolutionPath"));
		Photo.WorldID = (*PhotoObj)->GetStringField(TEXT("WorldID"));
		Photo.WorldName = (*PhotoObj)->GetStringField(TEXT("WorldName"));
		Photo.bIsFavorite = (*PhotoObj)->GetBoolField(TEXT("bIsFavorite"));

		// Location
		const TSharedPtr<FJsonObject>* LocObj;
		if ((*PhotoObj)->TryGetObjectField(TEXT("Location"), LocObj))
		{
			Photo.Location.X = (*LocObj)->GetNumberField(TEXT("X"));
			Photo.Location.Y = (*LocObj)->GetNumberField(TEXT("Y"));
			Photo.Location.Z = (*LocObj)->GetNumberField(TEXT("Z"));
		}

		// Rotation
		const TSharedPtr<FJsonObject>* RotObj;
		if ((*PhotoObj)->TryGetObjectField(TEXT("Rotation"), RotObj))
		{
			Photo.Rotation.Pitch = (*RotObj)->GetNumberField(TEXT("Pitch"));
			Photo.Rotation.Yaw = (*RotObj)->GetNumberField(TEXT("Yaw"));
			Photo.Rotation.Roll = (*RotObj)->GetNumberField(TEXT("Roll"));
		}

		// Timestamp
		FString TimestampStr;
		if ((*PhotoObj)->TryGetStringField(TEXT("Timestamp"), TimestampStr))
		{
			FDateTime::ParseIso8601(*TimestampStr, Photo.Timestamp);
		}

		// Only add if the image file still exists on disk
		if (!Photo.FullResolutionPath.IsEmpty() && IFileManager::Get().FileExists(*Photo.FullResolutionPath))
		{
			SavedPhotos.Add(Photo);
		}
	}

	UE_LOG(LogUWPhotoMode, Log, TEXT("LoadSavedPhotos: Loaded %d photos from metadata"), SavedPhotos.Num());
}

void UUWPhotoModeComponent::SavePhotosMetadata()
{
	FString SaveDir = FPaths::ProjectSavedDir() / TEXT("Photos");
	IFileManager::Get().MakeDirectory(*SaveDir, true);

	FString MetadataFile = SaveDir / TEXT("photos_metadata.json");

	TArray<TSharedPtr<FJsonValue>> PhotoArray;
	for (const FUWPhotoData& Photo : SavedPhotos)
	{
		TSharedPtr<FJsonObject> PhotoObj = MakeShared<FJsonObject>();
		PhotoObj->SetStringField(TEXT("PhotoID"), Photo.PhotoID);
		PhotoObj->SetStringField(TEXT("FullResolutionPath"), Photo.FullResolutionPath);
		PhotoObj->SetStringField(TEXT("WorldID"), Photo.WorldID);
		PhotoObj->SetStringField(TEXT("WorldName"), Photo.WorldName);
		PhotoObj->SetBoolField(TEXT("bIsFavorite"), Photo.bIsFavorite);

		// Location
		TSharedPtr<FJsonObject> LocObj = MakeShared<FJsonObject>();
		LocObj->SetNumberField(TEXT("X"), Photo.Location.X);
		LocObj->SetNumberField(TEXT("Y"), Photo.Location.Y);
		LocObj->SetNumberField(TEXT("Z"), Photo.Location.Z);
		PhotoObj->SetObjectField(TEXT("Location"), LocObj);

		// Rotation
		TSharedPtr<FJsonObject> RotObj = MakeShared<FJsonObject>();
		RotObj->SetNumberField(TEXT("Pitch"), Photo.Rotation.Pitch);
		RotObj->SetNumberField(TEXT("Yaw"), Photo.Rotation.Yaw);
		RotObj->SetNumberField(TEXT("Roll"), Photo.Rotation.Roll);
		PhotoObj->SetObjectField(TEXT("Rotation"), RotObj);

		// Timestamp
		PhotoObj->SetStringField(TEXT("Timestamp"), Photo.Timestamp.ToIso8601());

		// Players in photo
		TArray<TSharedPtr<FJsonValue>> PlayersArray;
		for (const FString& Player : Photo.PlayersInPhoto)
		{
			PlayersArray.Add(MakeShared<FJsonValueString>(Player));
		}
		PhotoObj->SetArrayField(TEXT("PlayersInPhoto"), PlayersArray);

		PhotoArray.Add(MakeShared<FJsonValueObject>(PhotoObj));
	}

	FString OutputString;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(PhotoArray, Writer);

	if (FFileHelper::SaveStringToFile(OutputString, *MetadataFile))
	{
		UE_LOG(LogUWPhotoMode, Log, TEXT("SavePhotosMetadata: Saved %d photos metadata"), SavedPhotos.Num());
	}
	else
	{
		UE_LOG(LogUWPhotoMode, Warning, TEXT("SavePhotosMetadata: Failed to save metadata to %s"), *MetadataFile);
	}
}
