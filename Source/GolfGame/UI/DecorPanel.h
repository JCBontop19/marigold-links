// DecorPanel.h
// The garden catalogue: pick something to put on the course.

#pragma once

#include "CoreMinimal.h"
#include "UI/GolfPanelBase.h"
#include "DecorPanel.generated.h"

class UDecorPanel;

UCLASS()
class GOLFGAME_API UDecorChoice : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(UDecorPanel* inPanel, int32 inItem) { panel = inPanel; item = inItem; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UFUNCTION()
	void HandleClicked();

	UFUNCTION()
	void HandleCompost();

	UPROPERTY()
	TObjectPtr<UDecorPanel> panel;

	int32 item = 0;
};

UCLASS()
class GOLFGAME_API UDecorPanel : public UGolfPanelBase
{
	GENERATED_BODY()

public:
	void Pick(int32 item, bool payCompost);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UFUNCTION()
	void HandleClose();
};
