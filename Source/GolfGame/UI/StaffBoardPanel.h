// StaffBoardPanel.h
// Staff board: everyone on the payroll with their hole and morale, plus the applicants you passed
// over. Built entirely in code, so a desk can use this class directly as its panelClass.

#pragma once

#include "CoreMinimal.h"
#include "UI/GolfPanelBase.h"
#include "StaffBoardPanel.generated.h"

class UStaffData;
class UStaffBoardPanel;
class UTextBlock;
class UVerticalBox;
struct FStaffState;

// One line of the board. isHired decides which buttons it gets.
UCLASS()
class GOLFGAME_API UStaffBoardRow : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(UStaffBoardPanel* inBoard, UStaffData* inStaff, bool inIsHired);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UFUNCTION()
	void HandlePrevious();

	UFUNCTION()
	void HandleNext();

	UFUNCTION()
	void HandleAction();   // let go, or hire

	UFUNCTION()
	void HandleDayOff();

	UFUNCTION()
	void HandleGear();

	UFUNCTION()
	void HandleAllow();

	UFUNCTION()
	void HandleDeny();

	void CycleHole(int32 step);
	void AnswerRaise(bool isAllowed);
	void AddRaiseLine(UVerticalBox* lines, const FStaffState& state);

	UPROPERTY()
	TObjectPtr<UStaffBoardPanel> board;

	UPROPERTY()
	TObjectPtr<UStaffData> staff;

	bool isHired = false;
};

UCLASS()
class GOLFGAME_API UStaffBoardPanel : public UGolfPanelBase
{
	GENERATED_BODY()

public:
	// Rebuilds every row from the staff system. The message takes the place of the wages line.
	void Refresh(const FText& message = FText::GetEmpty());

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

private:
	UFUNCTION()
	void HandleClose();

	// One pot per color, for everybody who works here.
	void RefreshUniforms();

	UPROPERTY()
	TObjectPtr<class UHorizontalBox> uniforms;

	UPROPERTY()
	TObjectPtr<UVerticalBox> list;

	UPROPERTY()
	TObjectPtr<UTextBlock> summary;
};
