// SaveSlotsPanel.h
// The three save slots, and the menu buttons that use them. Opens on top of the main menu or the pause
// menu, like the settings screen, so it leaves pausing and input alone.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "SaveSlotsPanel.generated.h"

class USaveSlotsPanel;
class UTextBlock;
class UVerticalBox;

UENUM(BlueprintType)
enum class ESlotsMode : uint8
{
	NewGame,
	Load,
	Copy        // save what is being played into another slot too
};

UCLASS()
class GOLFGAME_API USaveSlotRow : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(USaveSlotsPanel* inPanel, int32 inNumber, bool inIsAsking, bool inIsDeleting);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UFUNCTION()
	void HandlePicked();

	UFUNCTION()
	void HandleDelete();

	UPROPERTY()
	TObjectPtr<USaveSlotsPanel> panel;

	int32 number = 0;           // from 0
	bool isAsking = false;      // pressed once: "Are you sure?"
	bool isDeleting = false;
};

UCLASS()
class GOLFGAME_API USaveSlotsPanel : public UUserWidget
{
	GENERATED_BODY()

public:
	static void Open(UWorld* world, ESlotsMode mode);

	void Pick(int32 number);
	void Delete(int32 number);
	ESlotsMode GetMode() const { return mode; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

private:
	UFUNCTION()
	void HandleClose();

	void Refresh();

	ESlotsMode mode = ESlotsMode::NewGame;
	int32 asking = -1;
	int32 deleting = -1;

	UPROPERTY()
	TObjectPtr<UVerticalBox> rows;
};

UENUM(BlueprintType)
enum class EGolfMenuAction : uint8
{
	Continue,
	NewGame,
	LoadGame,
	Save,
	SaveCopy,
	RestartDay,
	QuitToMenu
};

// Drop this into any menu and pick what it does. It turns itself off when there is nothing to do.
UCLASS()
class GOLFGAME_API UGolfMenuButton : public UButton
{
	GENERATED_BODY()

public:
	UGolfMenuButton();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Golf")
	EGolfMenuAction action = EGolfMenuAction::Continue;

protected:
	virtual void SynchronizeProperties() override;

private:
	UFUNCTION()
	void HandleClicked();

	void SetLabel(const FText& text);

	bool isAsking = false;
};
