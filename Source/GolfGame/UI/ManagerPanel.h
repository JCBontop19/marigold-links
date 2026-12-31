// ManagerPanel.h
// The player picks who they are: face, skin, hair and clothes, with a picture that changes at once.
// Opens when a new game starts, and later from the course office.

#pragma once

#include "CoreMinimal.h"
#include "UI/GolfPanelBase.h"
#include "Systems/PeopleSystem.h"
#include "ManagerPanel.generated.h"

class AManagerView;
class UVerticalBox;

// One color to pick, or one small button. Does whatever it was given.
UCLASS()
class GOLFGAME_API ULookButton : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetupColor(const FLinearColor& inColor, const FText& tip, bool inIsPicked, float inSize, TFunction<void()> inPick);
	void SetupText(const FText& inText, const FString& inKind, TFunction<void()> inPick);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UFUNCTION()
	void HandleClicked();

	TFunction<void()> pick;
	FLinearColor color;
	FText text;
	FString kind;
	float size = 44.0f;
	bool isPicked = false;
	bool isColor = false;
};

UCLASS()
class GOLFGAME_API UManagerPanel : public UGolfPanelBase
{
	GENERATED_BODY()

public:
	// In the main menu, right after a slot was picked. Starts the game when done.
	static void OpenForNewGame(UWorld* world);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	UFUNCTION()
	void HandleDone();

	UFUNCTION()
	void HandleSurprise();

	UFUNCTION()
	void HandleLeft();

	UFUNCTION()
	void HandleRight();

	UFUNCTION()
	void HandleClose();

	void Refresh();
	void Change(TFunctionRef<void(FPersonLook&)> edit);
	void AddColors(const FText& label, int32 count, int32 current, TFunction<FLinearColor(int32)> getColor, TFunction<FText(int32)> getName, TFunction<void(FPersonLook&, int32)> set, bool isBeside = false);
	class UHorizontalBox* StartRow(const FText& label, bool isBeside);   // or carry on in the last row
	void AddChoice(const FText& label, const TArray<FText>& choices, int32 current, TFunction<void(FPersonLook&, int32)> set, bool isBeside = false);

	bool isNewGame = false;
	bool isClose = false;
	FPersonLook look;

	UPROPERTY()
	TObjectPtr<UVerticalBox> rows;

	UPROPERTY()
	TObjectPtr<class UImage> photo;

	UPROPERTY()
	TObjectPtr<class UTextBlock> closeLabel;

	UPROPERTY()
	TObjectPtr<AManagerView> view;
};
