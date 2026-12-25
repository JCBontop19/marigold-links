// LetterPanel.h
// A letter from the mailbox, in the handwriting of whoever sent it.

#pragma once

#include "CoreMinimal.h"
#include "UI/GolfPanelBase.h"
#include "LetterPanel.generated.h"

UCLASS()
class GOLFGAME_API ULetterPanel : public UGolfPanelBase
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UFUNCTION()
	void HandleClose();
};
