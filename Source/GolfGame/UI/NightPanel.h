// NightPanel.h
// Pick the holes that stay lit tonight. Golfers play them while the player sleeps.

#pragma once

#include "CoreMinimal.h"
#include "UI/GolfPanelBase.h"
#include "NightPanel.generated.h"

class UNightPanel;
class UTextBlock;
class UVerticalBox;

UCLASS()
class GOLFGAME_API UNightRow : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(UNightPanel* inPanel, int32 inHole) { panel = inPanel; holeNumber = inHole; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UFUNCTION()
	void HandleClicked();

	UPROPERTY()
	TObjectPtr<UNightPanel> panel;

	int32 holeNumber = 0;
};

UCLASS()
class GOLFGAME_API UNightPanel : public UGolfPanelBase
{
	GENERATED_BODY()

public:
	void Toggle(int32 holeNumber);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

private:
	UFUNCTION()
	void HandleClose();

	void Refresh();

	UPROPERTY()
	TObjectPtr<UVerticalBox> rows;

	UPROPERTY()
	TObjectPtr<UTextBlock> total;
};
