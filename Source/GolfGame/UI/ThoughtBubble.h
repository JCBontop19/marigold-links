// ThoughtBubble.h
// The little speech bubble over a golfer's head.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ThoughtBubble.generated.h"

UCLASS()
class GOLFGAME_API UThoughtBubble : public UUserWidget
{
	GENERATED_BODY()

public:
	// Set before the widget is shown for the first time.
	FString thought;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
};
