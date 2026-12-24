// NamesPanel.h
// Name the club and all nine holes. The tee signs change with them.

#pragma once

#include "CoreMinimal.h"
#include "UI/GolfPanelBase.h"
#include "NamesPanel.generated.h"

class UEditableTextBox;

UCLASS()
class GOLFGAME_API UNamesPanel : public UGolfPanelBase
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

private:
	UFUNCTION()
	void HandleSave();

	// The club first, then holes 1 to 9.
	UPROPERTY()
	TArray<TObjectPtr<UEditableTextBox>> boxes;
};
