// GolfSettingsPanel.h
// The settings screen, built in code like the staff board, and the button that opens it. It opens on
// top of the main menu or the pause menu, so it is a plain widget and leaves pausing and input alone.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "GolfSettingsPanel.generated.h"

class UBorder;
class USlider;
class UTextBlock;

UCLASS()
class GOLFGAME_API UGolfSettingsPanel : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UFUNCTION()
	void HandleBackground();

	UFUNCTION()
	void HandleTransparent();

	UFUNCTION()
	void HandleBordered();

	// All the sliders share this. It reads every one of them.
	UFUNCTION()
	void HandleSlider(float newValue);

	UFUNCTION()
	void HandleBallFlight();

	UFUNCTION()
	void HandleUnits();

	UFUNCTION()
	void HandleCameraMotion();

	UFUNCTION()
	void HandlePlayerView();

	UFUNCTION()
	void HandleQuality();

	UFUNCTION()
	void HandleWindow();

	UFUNCTION()
	void HandleControls();

	UFUNCTION()
	void HandleDone();

	void PickHudStyle(int32 style);
	void Refresh();
	UWidget* MakeStyleChoice(int32 style);
	UWidget* MakeSliderRow(const FText& label, int32 index);

	// Background, Transparent, Bordered.
	UPROPERTY()
	TArray<TObjectPtr<UButton>> styleButtons;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> styleLabels;

	UPROPERTY()
	TObjectPtr<UTextBlock> ballLabel;

	UPROPERTY()
	TObjectPtr<UTextBlock> unitsLabel;

	UPROPERTY()
	TObjectPtr<UTextBlock> motionLabel;

	UPROPERTY()
	TObjectPtr<UTextBlock> viewLabel;

	UPROPERTY()
	TObjectPtr<UTextBlock> qualityLabel;

	UPROPERTY()
	TObjectPtr<UTextBlock> windowLabel;

	// Volume, effects, nature, mouse, music.
	UPROPERTY()
	TArray<TObjectPtr<USlider>> sliders;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> sliderValues;
};

// Drop this into any menu. It opens the settings screen when it is clicked.
UCLASS()
class GOLFGAME_API UGolfSettingsButton : public UButton
{
	GENERATED_BODY()

public:
	UGolfSettingsButton();

private:
	UFUNCTION()
	void HandleClicked();
};
