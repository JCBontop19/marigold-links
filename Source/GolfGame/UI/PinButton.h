// PinButton.h
// The little flag on a hole's row. Each click moves the cup: easy, medium, hard.

#pragma once

#include "CoreMinimal.h"
#include "Components/Button.h"
#include "PinButton.generated.h"

class UImage;
class UWidgetTree;

UCLASS()
class GOLFGAME_API UPinButton : public UButton
{
	GENERATED_BODY()

public:
	void Setup(UWidgetTree* tree, int32 inHoleNumber);

private:
	UFUNCTION()
	void HandlePick();

	void Refresh();

	UPROPERTY()
	TObjectPtr<UImage> picture;

	int32 holeNumber = 0;
};
