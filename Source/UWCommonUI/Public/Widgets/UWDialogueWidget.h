// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CommonActivatableWidget.h"
#include "CommonUserWidget.h"
#include "CoreMinimal.h"
#include "Dialogue/UWDialogueTypes.h"
#include "UWDialogueWidget.generated.h"

class AActor;
class UUWDialogueComponent;
class UUWDialogueTree;

/**
 * Base widget for a running conversation, in the shape of UWQuestWidget: bind to the
 * component, receive its events as BlueprintNativeEvents, drive it back through a small
 * command surface. Everything drawn is left to Blueprint; everything decided is here.
 *
 * ── The snapshot, and why the widget does not pass an index straight through ──
 *
 * A dialogue UI does two things a frame apart: it draws the responses, then the player
 * clicks one. Between the two, anything may have changed the conditions those responses
 * were filtered by - a quest completing on a timer, another system granting an item, an
 * effect from the line itself. UUWDialogueComponent::SelectResponse takes an INDEX and
 * resolves it against the list as it is at click time, so a list that changed underneath
 * silently turns the player's click into a different line.
 *
 * So this widget keeps the exact list it handed to Blueprint, and on a click checks that
 * the response still sits where it did. If it does not, it refuses, refreshes, and tells
 * the UI - one wasted click instead of a sentence the player did not choose.
 */
UCLASS(Abstract)
class UWCOMMONUI_API UUWDialogueWidget : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	UUWDialogueWidget(const FObjectInitializer& ObjectInitializer);

	// ========== Binding ==========

	/** Bind to a specific NPC's dialogue component for a specific player. */
	UFUNCTION(BlueprintCallable, Category = "UW|Dialogue")
	void BindToDialogueComponent(UUWDialogueComponent* InComponent, AActor* InPlayerActor);

	/** Bind to whoever this player is talking to right now. Returns false if nobody. */
	UFUNCTION(BlueprintCallable, Category = "UW|Dialogue")
	bool BindToActiveConversation(AActor* InPlayerActor);

	UFUNCTION(BlueprintCallable, Category = "UW|Dialogue")
	void UnbindFromDialogueComponent();

	UFUNCTION(BlueprintPure, Category = "UW|Dialogue")
	UUWDialogueComponent* GetBoundDialogueComponent() const { return BoundComponent.Get(); }

	UFUNCTION(BlueprintPure, Category = "UW|Dialogue")
	AActor* GetBoundPlayerActor() const { return BoundPlayerActor.Get(); }

	// ========== What to draw ==========

	/** The line currently being said. False when there is no conversation. */
	UFUNCTION(BlueprintPure, Category = "UW|Dialogue")
	bool GetCurrentLine(FUWDialogueNode& OutNode) const;

	/** The responses this widget last handed to the UI - the list a click refers to. */
	UFUNCTION(BlueprintPure, Category = "UW|Dialogue")
	const TArray<FUWDialogueResponse>& GetDisplayedResponses() const { return DisplayedResponses; }

	/** Re-read the component and re-issue OnLineChanged. Called automatically on every
	 *  event from the component; exposed for a UI that needs to force it. */
	UFUNCTION(BlueprintCallable, Category = "UW|Dialogue")
	void RefreshFromComponent();

	// ========== Driving the conversation ==========

	/** Choose the response at this position IN THE DISPLAYED LIST.
	 *  False when there is no conversation, the index is not on the list, or the list has
	 *  moved since it was drawn - in the last case the widget refreshes first. */
	UFUNCTION(BlueprintCallable, Category = "UW|Dialogue")
	bool SelectDisplayedResponse(int32 Index);

	/** Continue past a line that has no responses of its own. False when the current line
	 *  is not one of those - a line with choices must be answered, not skipped. */
	UFUNCTION(BlueprintCallable, Category = "UW|Dialogue")
	bool AdvanceLine();

	/** Walk out of the conversation. */
	UFUNCTION(BlueprintCallable, Category = "UW|Dialogue")
	void EndDialogue();

protected:
	// UCommonActivatableWidget
	virtual void NativeOnDeactivated() override;

	/** A conversation started with the bound NPC. */
	UFUNCTION(BlueprintNativeEvent, Category = "UW|Dialogue")
	void OnDialogueOpened(UUWDialogueTree* Tree);

	/** A new line, with the responses to draw for it. The array is the same one
	 *  GetDisplayedResponses returns, and the index a click reports is an index into it. */
	UFUNCTION(BlueprintNativeEvent, Category = "UW|Dialogue")
	void OnLineChanged(const FUWDialogueNode& Node, const TArray<FUWDialogueResponse>& Responses);

	/** The conversation is over. */
	UFUNCTION(BlueprintNativeEvent, Category = "UW|Dialogue")
	void OnDialogueClosed();

	/** A click landed on a list that had already changed. The UI has been refreshed; this
	 *  exists so it can say so rather than looking like it ignored the player. */
	UFUNCTION(BlueprintNativeEvent, Category = "UW|Dialogue")
	void OnStaleResponseRejected(int32 Index);

	UFUNCTION()
	void HandleDialogueStarted(AActor* NPCActor, AActor* PlayerActor, UUWDialogueTree* Tree);

	UFUNCTION()
	void HandleNodeEntered(AActor* NPCActor, AActor* PlayerActor, UUWDialogueTree* Tree, FName NodeID);

	UFUNCTION()
	void HandleDialogueEnded(AActor* NPCActor, AActor* PlayerActor);

private:
	/** True when the event is about the conversation this widget is showing. */
	bool IsOurConversation(AActor* PlayerActor) const;

	UPROPERTY()
	TWeakObjectPtr<UUWDialogueComponent> BoundComponent;

	UPROPERTY()
	TWeakObjectPtr<AActor> BoundPlayerActor;

	/** The list as drawn. Not a cache to save work - the record a click is checked against. */
	UPROPERTY()
	TArray<FUWDialogueResponse> DisplayedResponses;
};

/**
 * One selectable line in the response list.
 *
 * It carries the index it was drawn at, because that index is what
 * UUWDialogueWidget::SelectDisplayedResponse is checked against; a button that forgot its
 * position would have to be found again by text, and two identical lines are legal.
 */
UCLASS(Abstract)
class UWCOMMONUI_API UUWDialogueResponseWidget : public UCommonUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "UW|Dialogue")
	void SetResponse(const FUWDialogueResponse& InResponse, int32 InIndex);

	UFUNCTION(BlueprintPure, Category = "UW|Dialogue")
	const FUWDialogueResponse& GetResponse() const { return Response; }

	/** Position in the displayed list. INDEX_NONE until SetResponse. */
	UFUNCTION(BlueprintPure, Category = "UW|Dialogue")
	int32 GetResponseIndex() const { return ResponseIndex; }

protected:
	UFUNCTION(BlueprintNativeEvent, Category = "UW|Dialogue")
	void OnResponseSet(const FUWDialogueResponse& InResponse, int32 InIndex);

private:
	UPROPERTY()
	FUWDialogueResponse Response;

	UPROPERTY()
	int32 ResponseIndex = INDEX_NONE;
};
