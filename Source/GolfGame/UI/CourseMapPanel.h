// CourseMapPanel.h
// The map on the M key: the course, where you are, where you left things, and which holes need work.
// Built in code and opened by URideSubsystem.

#pragma once

#include "CoreMinimal.h"
#include "UI/GolfPanelBase.h"
#include "CourseMapPanel.generated.h"

class UCanvasPanel;
class UImage;
class UVerticalBox;

UCLASS()
class GOLFGAME_API UCourseMapPanel : public UGolfPanelBase
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& geometry, const FKeyEvent& keyEvent) override;

private:
	UFUNCTION()
	void HandleClose();

	void AddMarkers();
	UImage* AddMarker(const TCHAR* picture, const FVector& worldLocation, float size, float angle = 0.0f);

	UPROPERTY()
	TObjectPtr<UCanvasPanel> markers;

	UPROPERTY()
	TObjectPtr<UVerticalBox> holeList;
};
