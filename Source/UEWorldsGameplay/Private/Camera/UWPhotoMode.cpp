// Copyright NALWorlds Team. All Rights Reserved.

#include "Camera/UWPhotoMode.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "HAL/PlatformFileManager.h"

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

	// Update camera position based on offset
	// TODO: Apply camera transform in rendering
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

	// Toggle local player visibility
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

	// TODO: Get world info
	// PhotoData.WorldID = ...
	// PhotoData.WorldName = ...

	// Capture screen
	UTexture2D* CapturedTexture = CaptureScreen();
	if (CapturedTexture)
	{
		PhotoData.FullResolutionPath = SavePhotoToDisk(CapturedTexture, PhotoData.PhotoID);
	}

	// Add to saved photos
	SavedPhotos.Add(PhotoData);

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
	// TODO: Apply post-process effects based on settings
	// This would involve modifying post-process volumes or camera settings
}

void UUWPhotoModeComponent::ResetPhotoSettings()
{
	// TODO: Reset post-process effects to defaults
}

UTexture2D* UUWPhotoModeComponent::CaptureScreen()
{
	// TODO: Implement screen capture
	// This would use high-resolution screenshot functionality
	return nullptr;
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

	// TODO: Save texture to file
	// This would involve reading texture data and saving as PNG

	return FilePath;
}

void UUWPhotoModeComponent::LoadSavedPhotos()
{
	// TODO: Load saved photos metadata from disk
}
