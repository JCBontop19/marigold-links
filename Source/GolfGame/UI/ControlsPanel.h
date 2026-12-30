// ControlsPanel.h
// Every key, with a button to pick another one, and what it is on a controller. Opens on top of the
// settings screen.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ControlsPanel.generated.h"

class UControlsPanel;
class UTextBlock;

UCLASS()
class GOLFGAME_API UControlRow : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(UControlsPanel* inPanel, int32 inControl) { panel = inPanel; control = inControl; }
	void Refresh(bool isPicking);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UFUNCTION()
	void HandleClicked();

	UPROPERTY()
	TObjectPtr<UControlsPanel> panel;

	UPROPERTY()
	TObjectPtr<UTextBlock> keyLabel;

	int32 control = 0;
};

UCLASS()
class GOLFGAME_API UControlsPanel : public UUserWidget
{
	GENERATED_BODY()

public:
	static void Open(UWorld* world);
	void Pick(int32 control);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	UFUNCTION()
	void HandleReset();

	UFUNCTION()
	void HandleClose();

	void Refresh();

	UPROPERTY()
	TArray<TObjectPtr<UControlRow>> rows;

	int32 picking = -1;
};
