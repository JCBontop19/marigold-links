// EndingPanel.cpp

#include "UI/EndingPanel.h"
#include "UI/GolfUIParts.h"
#include "UI/GolfUIStyle.h"
#include "Systems/CourseManager.h"
#include "Systems/DayCycleSubsystem.h"
#include "Systems/GuestSystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"

TSharedRef<SWidget> UEndingPanel::RebuildWidget()
{
	const UCourseManager* course = GetCourseManager();
	const UDayCycleSubsystem* dayCycle = GetDayCycle();
	const UGuestSystem* guests = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGuestSystem>() : nullptr;
	if (WidgetTree && !WidgetTree->RootWidget && course && dayCycle && guests)
	{
		UVerticalBox* column = GolfUI::Card(WidgetTree, FVector2D(980.0, 700.0), NSLOCTEXT("Ending", "Title", "The grand reopening"), GolfUI::EFace::Celebrate);
		auto add = [column](UWidget* child, float above)
		{
			UVerticalBoxSlot* boxSlot = column->AddChildToVerticalBox(child);
			boxSlot->SetHorizontalAlignment(HAlign_Center);
			boxSlot->SetPadding(FMargin(0.0f, above, 0.0f, 0.0f));
		};
		add(GolfUI::Stars(WidgetTree, guests->GetHalfStars(), 64.0f), 10.0f);
		auto say = [this, &add](const FText& words, int32 size, float above)
		{
			UTextBlock* block = GolfUI::Text(WidgetTree, words, size);
			block->SetJustification(ETextJustify::Center);
			block->SetWrapTextAt(760.0f);
			add(block, above);
		};
		say(FText::Format(NSLOCTEXT("Ending", "Story", "All nine holes of {0} are back to their best, {1} {1}|plural(one=day,other=days) after you first walked in with a push mower."),
			FText::FromString(course->GetClubName()), dayCycle->GetCurrentDay()), 23, 26.0f);
		say(FText::Format(NSLOCTEXT("Ending", "People", "{0} members call it home, and the whole county wants a tee time."), guests->GetMembers()), 20, 18.0f);
		say(NSLOCTEXT("Ending", "On", "The grass will keep growing, though. See you at five."), 20, 18.0f);
		UButton* close = GolfUI::Button(WidgetTree, NSLOCTEXT("Ending", "Close", "Keep playing"), TEXT("Orange"), 24);
		close->OnClicked.AddDynamic(this, &UEndingPanel::HandleClose);
		add(close, 40.0f);
	}
	return Super::RebuildWidget();
}

void UEndingPanel::HandleClose()
{
	ClosePanel();
}
