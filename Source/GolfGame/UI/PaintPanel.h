// PaintPanel.h
// The paint bench in the barn: a row per machine or building, a pot per color. Click one and it is
// painted. Free, and it can always be changed back. Built in code, so the bench (a GolfDesk) uses this class directly as its panelClass.

#pragma once

#include "CoreMinimal.h"
#include "UI/GolfPanelBase.h"
#include "Data/GolfTypes.h"
#include "PaintPanel.generated.h"

class UPaintPanel;
class UVerticalBox;

// Steps through the patterns.
UCLASS()
class GOLFGAME_API UPaintPatternButton : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(UPaintPanel* inPanel, int32 inTarget, int32 inPattern) { panel = inPanel; target = inTarget; pattern = inPattern; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UFUNCTION()
	void HandleClicked();

	UPROPERTY()
	TObjectPtr<UPaintPanel> panel;

	int32 target = 0;
	int32 pattern = 0;
};

// One pot of paint.
UCLASS()
class GOLFGAME_API UPaintPot : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(UPaintPanel* inPanel, int32 inTarget, int32 inPaint, bool inIsPicked);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UFUNCTION()
	void HandleClicked();

	UPROPERTY()
	TObjectPtr<UPaintPanel> panel;

	int32 target = 0;
	int32 paint = 0;
	bool isPicked = false;
};

UCLASS()
class GOLFGAME_API UPaintPanel : public UGolfPanelBase
{
	GENERATED_BODY()

public:
	// target: the machines in EGolfMachine order, then the buildings in EGolfBuilding order.
	void Pick(int32 target, int32 paint);
	void NextPattern(int32 target);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

private:
	UFUNCTION()
	void HandleClose();

	void Refresh();

	UPROPERTY()
	TObjectPtr<UVerticalBox> rows;
};
