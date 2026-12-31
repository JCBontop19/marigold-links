// CourseOfficePanel.h
// The desk under the office map: set the green fee, and see the rating, the members, and the
// condition of all nine holes. Replaced the hole unlock panel once every hole was open from day one.

#pragma once

#include "CoreMinimal.h"
#include "UI/GolfPanelBase.h"
#include "CourseOfficePanel.generated.h"

class UTextBlock;
class UVerticalBox;

UCLASS()
class GOLFGAME_API UCourseOfficePanel : public UGolfPanelBase
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

private:
	UFUNCTION()
	void HandleLess();

	UFUNCTION()
	void HandleMore();

	UFUNCTION()
	void HandleNames();

	UFUNCTION()
	void HandleManager();

	UFUNCTION()
	void HandleNight();

	UFUNCTION()
	void HandleClose();

	void ChangeFee(int32 steps);
	void Refresh();

	UPROPERTY()
	TObjectPtr<UTextBlock> feeText;

	UPROPERTY()
	TObjectPtr<UTextBlock> feeNote;

	UPROPERTY()
	TObjectPtr<UTextBlock> title;

	UPROPERTY()
	TObjectPtr<class UButton> nightButton;

	UPROPERTY()
	TObjectPtr<UTextBlock> summary;

	UPROPERTY()
	TObjectPtr<UVerticalBox> starBox;

	UPROPERTY()
	TObjectPtr<UVerticalBox> holeList;
};
