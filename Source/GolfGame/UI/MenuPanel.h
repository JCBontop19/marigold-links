// MenuPanel.h
// Write the menu: type a name, pick a picture, put it on the board.

#pragma once

#include "CoreMinimal.h"
#include "UI/GolfPanelBase.h"
#include "MenuPanel.generated.h"

class UEditableTextBox;
class UHorizontalBox;
class UMenuPanel;
class UTextBlock;
class UVerticalBox;

// A small button that remembers a number: an icon to pick, or a dish to take off.
UCLASS()
class GOLFGAME_API UMenuPick : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(UMenuPanel* inPanel, int32 inIndex, bool inIsRemove, bool inIsPicked);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UFUNCTION()
	void HandleClicked();

	UPROPERTY()
	TObjectPtr<UMenuPanel> panel;

	int32 index = 0;
	bool isRemove = false;
	bool isPicked = false;
};

UCLASS()
class GOLFGAME_API UMenuPanel : public UGolfPanelBase
{
	GENERATED_BODY()

public:
	void Pick(int32 icon);
	void Remove(int32 index);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

private:
	UFUNCTION()
	void HandleAdd();

	UFUNCTION()
	void HandleClose();

	void Refresh();

	UPROPERTY()
	TObjectPtr<UVerticalBox> list;

	UPROPERTY()
	TObjectPtr<UVerticalBox> icons;

	UPROPERTY()
	TObjectPtr<UEditableTextBox> nameBox;

	UPROPERTY()
	TObjectPtr<UTextBlock> note;

	int32 pickedIcon = 0;
};
