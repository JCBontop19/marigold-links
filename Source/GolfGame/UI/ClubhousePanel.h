// ClubhousePanel.h
// The clubhouse book: open the kitchen and bar, renovate, and buy furniture. Built in code, so the
// kitchen door and the catalogue stand (both GolfDesks) use this class directly as their panelClass.

#pragma once

#include "CoreMinimal.h"
#include "UI/GolfPanelBase.h"
#include "ClubhousePanel.generated.h"

class UButton;
class UClubhousePanel;
class UFurnitureItemData;
class UHorizontalBox;
class URoomData;
class UTextBlock;
class UVerticalBox;

// One card: a room, or a piece of furniture.
UCLASS()
class GOLFGAME_API UClubhouseCard : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetupRoom(UClubhousePanel* inBook, URoomData* inRoom);
	void SetupFurniture(UClubhousePanel* inBook, UFurnitureItemData* inFurniture);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UFUNCTION()
	void HandleClicked();

	UWidget* BuildRoom();
	UWidget* BuildFurniture();

	UPROPERTY()
	TObjectPtr<UClubhousePanel> book;

	UPROPERTY()
	TObjectPtr<URoomData> room;

	UPROPERTY()
	TObjectPtr<UFurnitureItemData> furniture;
};

UCLASS()
class GOLFGAME_API UClubhousePanel : public UGolfPanelBase
{
	GENERATED_BODY()

public:
	// Rebuilds every card from the clubhouse system.
	void Refresh();

	void OpenRoom(URoomData* chosen);
	void BuyFurniture(UFurnitureItemData* chosen);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

private:
	UFUNCTION()
	void HandleClose();

	UFUNCTION()
	void HandleArrange();

	UPROPERTY()
	TObjectPtr<UHorizontalBox> roomRow;

	UPROPERTY()
	TObjectPtr<UVerticalBox> shelves;

	UPROPERTY()
	TObjectPtr<UTextBlock> cashText;

	UPROPERTY()
	TObjectPtr<UTextBlock> summary;

	UPROPERTY()
	TObjectPtr<UButton> arrangeButton;
};
