// NamesPanel.cpp

#include "UI/NamesPanel.h"
#include "UI/GolfUIParts.h"
#include "UI/GolfUIStyle.h"
#include "Systems/CourseManager.h"
#include "Blueprint/WidgetTree.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

TSharedRef<SWidget> UNamesPanel::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UVerticalBox* column = GolfUI::Card(WidgetTree, FVector2D(900.0, 960.0), NSLOCTEXT("Names", "Title", "Names"));
		for (int32 i = 0; i <= 9; ++i)
		{
			UHorizontalBox* row = WidgetTree->ConstructWidget<UHorizontalBox>();
			column->AddChildToVerticalBox(row)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, i == 0 ? 16.0f : 6.0f));
			USizeBox* labelSize = WidgetTree->ConstructWidget<USizeBox>();
			labelSize->SetWidthOverride(120.0f);
			labelSize->AddChild(GolfUI::Text(WidgetTree, i == 0 ? NSLOCTEXT("Names", "Club", "The club") : FText::Format(NSLOCTEXT("Names", "Hole", "Hole {0}"), i), 19, i == 0));
			row->AddChildToHorizontalBox(labelSize)->SetVerticalAlignment(VAlign_Center);
			UEditableTextBox* box = GolfUI::TextBox(WidgetTree, NSLOCTEXT("Names", "Hint", "Leave it empty for the original name"));
			boxes.Add(box);
			row->AddChildToHorizontalBox(box)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}
		UButton* save = GolfUI::Button(WidgetTree, NSLOCTEXT("Names", "Save", "Done"), TEXT("Orange"), 20);
		save->OnClicked.AddDynamic(this, &UNamesPanel::HandleSave);
		UVerticalBoxSlot* saveSlot = column->AddChildToVerticalBox(save);
		saveSlot->SetHorizontalAlignment(HAlign_Center);
		saveSlot->SetPadding(FMargin(0.0f, 14.0f, 0.0f, 0.0f));
	}
	return Super::RebuildWidget();
}

void UNamesPanel::NativeConstruct()
{
	Super::NativeConstruct();
	const UCourseManager* course = GetCourseManager();
	for (int32 i = 0; course && i < boxes.Num(); ++i)
	{
		boxes[i]->SetText(FText::FromString(i == 0 ? course->GetClubName() : course->GetHoleName(i)));
	}
}

void UNamesPanel::HandleSave()
{
	if (UCourseManager* course = GetCourseManager())
	{
		for (int32 i = 0; i < boxes.Num(); ++i)
		{
			const FString name = boxes[i]->GetText().ToString();
			i == 0 ? course->SetClubName(name) : course->SetHoleName(i, name);
		}
	}
	ClosePanel();
}
