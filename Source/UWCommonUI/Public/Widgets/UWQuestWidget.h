// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "CommonUserWidget.h"
#include "Quest/UWQuestTypes.h"
#include "Quest/UWQuestComponent.h"
#include "Quest/UWQuest.h"
#include "UWQuestWidget.generated.h"

/**
 * Base widget for displaying quest information.
 * Provides common functionality for quest log UI.
 */
UCLASS(Abstract)
class UWCOMMONUI_API UUWQuestWidget : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	UUWQuestWidget(const FObjectInitializer& ObjectInitializer);

	// Bind to a quest component
	UFUNCTION(BlueprintCallable, Category = "UW|Quest")
	void BindToQuestComponent(UUWQuestComponent* InQuestComponent);

	// Unbind from current quest component
	UFUNCTION(BlueprintCallable, Category = "UW|Quest")
	void UnbindFromQuestComponent();

	// Get bound quest component
	UFUNCTION(BlueprintPure, Category = "UW|Quest")
	UUWQuestComponent* GetBoundQuestComponent() const { return BoundQuestComponent.Get(); }

protected:
	// UCommonActivatableWidget interface
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;

	// Called to refresh quest list display
	UFUNCTION(BlueprintNativeEvent, Category = "UW|Quest")
	void OnRefreshQuestList();

	// Called when quest state changes
	UFUNCTION(BlueprintNativeEvent, Category = "UW|Quest")
	void OnQuestStateChanged(UUWQuest* Quest, EUWQuestState NewState);

	// Called when quest objective progress updates
	UFUNCTION(BlueprintNativeEvent, Category = "UW|Quest")
	void OnObjectiveProgressChanged(UUWQuest* Quest, FName ObjectiveID, int32 NewCount);

	// Handle quest state changed
	UFUNCTION()
	void HandleQuestStateChanged(UUWQuestComponent* QuestComp, UUWQuest* Quest, EUWQuestState NewState);

	// Handle objective progress
	UFUNCTION()
	void HandleObjectiveProgress(UUWQuestComponent* QuestComp, UUWQuest* Quest, FName ObjectiveID, int32 NewCount);

private:
	UPROPERTY()
	TWeakObjectPtr<UUWQuestComponent> BoundQuestComponent;
};

/**
 * Widget for displaying a single quest entry in a list.
 */
UCLASS(Abstract)
class UWCOMMONUI_API UUWQuestEntryWidget : public UCommonUserWidget
{
	GENERATED_BODY()

public:
	// Set the quest to display
	UFUNCTION(BlueprintCallable, Category = "UW|Quest")
	void SetQuest(UUWQuest* InQuest);

	// Get the displayed quest
	UFUNCTION(BlueprintPure, Category = "UW|Quest")
	UUWQuest* GetQuest() const { return DisplayedQuest.Get(); }

protected:
	// Called when quest is set
	UFUNCTION(BlueprintNativeEvent, Category = "UW|Quest")
	void OnQuestSet(UUWQuest* Quest);

	// Update display from quest data
	UFUNCTION(BlueprintNativeEvent, Category = "UW|Quest")
	void RefreshDisplay();

private:
	UPROPERTY()
	TWeakObjectPtr<UUWQuest> DisplayedQuest;
};
