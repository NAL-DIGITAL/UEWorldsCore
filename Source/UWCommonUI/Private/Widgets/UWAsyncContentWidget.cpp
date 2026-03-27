// Copyright NALWorlds Team. All Rights Reserved.

#include "Widgets/UWAsyncContentWidget.h"
#include "Network/UWWorldsServiceClient.h"
#include "Engine/GameInstance.h"

UUWAsyncContentWidget::UUWAsyncContentWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

// --- State helpers ---

void UUWAsyncContentWidget::SetLoading(bool bLoading)
{
	if (bIsLoading == bLoading)
	{
		return;
	}

	bIsLoading = bLoading;

	if (bIsLoading)
	{
		// Clear previous error when starting a new request
		bHasError = false;
		ErrorMessage.Empty();
		OnLoadingStarted();
	}
	else
	{
		OnLoadingFinished();
	}
}

void UUWAsyncContentWidget::SetError(const FString& Error)
{
	bIsLoading = false;
	bHasError = true;
	ErrorMessage = Error;

	OnLoadingFinished();
	OnErrorOccurred(Error);
}

void UUWAsyncContentWidget::SetEmpty(bool bEmpty)
{
	bIsEmpty = bEmpty;

	if (bIsEmpty)
	{
		OnContentEmpty();
	}
	else
	{
		OnContentReady();
	}
}

void UUWAsyncContentWidget::ClearError()
{
	bHasError = false;
	ErrorMessage.Empty();
}

// --- Service client ---

UUWWorldsServiceClient* UUWAsyncContentWidget::GetServiceClient() const
{
	if (const UWorld* World = GetWorld())
	{
		if (const UGameInstance* GI = World->GetGameInstance())
		{
			return GI->GetSubsystem<UUWWorldsServiceClient>();
		}
	}
	return nullptr;
}

// --- Default NativeEvent implementations (no-ops; BP overrides for visuals) ---

void UUWAsyncContentWidget::OnLoadingStarted_Implementation()
{
}

void UUWAsyncContentWidget::OnLoadingFinished_Implementation()
{
}

void UUWAsyncContentWidget::OnErrorOccurred_Implementation(const FString& Error)
{
}

void UUWAsyncContentWidget::OnContentEmpty_Implementation()
{
}

void UUWAsyncContentWidget::OnContentReady_Implementation()
{
}
