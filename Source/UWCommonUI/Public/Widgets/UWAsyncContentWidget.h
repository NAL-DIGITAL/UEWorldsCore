// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "UWAsyncContentWidget.generated.h"

class UUWWorldsServiceClient;

/**
 * Base class for widgets that display asynchronously-loaded content from the worlds-service.
 * Manages loading/error/empty states with BlueprintNativeEvent hooks for visual customization.
 *
 * Subclasses fetch data in NativeOnActivated() and call SetLoading/SetError/SetEmpty
 * to transition between states. Blueprint subclasses override the On* events to drive
 * widget switchers, spinners, error panels, etc.
 */
UCLASS(Abstract)
class UWCOMMONUI_API UUWAsyncContentWidget : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	UUWAsyncContentWidget(const FObjectInitializer& ObjectInitializer);

protected:
	// --- State ---

	/** True while an async request is in flight. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|AsyncContent")
	bool bIsLoading = false;

	/** True when the last request returned an error. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|AsyncContent")
	bool bHasError = false;

	/** Human-readable error message from the last failed request. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|AsyncContent")
	FString ErrorMessage;

	/** True when content loaded successfully but the result set is empty. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|AsyncContent")
	bool bIsEmpty = false;

	// --- Blueprint events for state transitions ---

	/** Called when an async request begins. Show spinner / disable interactions. */
	UFUNCTION(BlueprintNativeEvent, Category = "UW|AsyncContent")
	void OnLoadingStarted();

	/** Called when an async request completes (success or failure). Hide spinner. */
	UFUNCTION(BlueprintNativeEvent, Category = "UW|AsyncContent")
	void OnLoadingFinished();

	/** Called when an async request fails. Display the error message. */
	UFUNCTION(BlueprintNativeEvent, Category = "UW|AsyncContent")
	void OnErrorOccurred(const FString& Error);

	/** Called when the result set is empty. Show an empty-state placeholder. */
	UFUNCTION(BlueprintNativeEvent, Category = "UW|AsyncContent")
	void OnContentEmpty();

	/** Called when content is available and non-empty. Show the main content panel. */
	UFUNCTION(BlueprintNativeEvent, Category = "UW|AsyncContent")
	void OnContentReady();

	// --- State helpers (call from subclass async handlers) ---

	/** Transition to or from loading state. Broadcasts OnLoadingStarted / OnLoadingFinished. */
	void SetLoading(bool bLoading);

	/** Transition to error state. Clears loading. Broadcasts OnErrorOccurred. */
	void SetError(const FString& Error);

	/** Mark content as empty or populated. Broadcasts OnContentEmpty / OnContentReady. */
	void SetEmpty(bool bEmpty);

	/** Convenience: clear error state (e.g., before a retry). */
	void ClearError();

	// --- Service client access ---

	/** Returns the worlds-service HTTP client subsystem. May be null outside PIE/standalone. */
	UUWWorldsServiceClient* GetServiceClient() const;
};
