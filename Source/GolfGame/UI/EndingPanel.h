// EndingPanel.h
// The grand reopening: shown once, the morning after everything is restored and loved. Play goes on.

#pragma once

#include "CoreMinimal.h"
#include "UI/GolfPanelBase.h"
#include "EndingPanel.generated.h"

UCLASS()
class GOLFGAME_API UEndingPanel : public UGolfPanelBase
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UFUNCTION()
	void HandleClose();
};
