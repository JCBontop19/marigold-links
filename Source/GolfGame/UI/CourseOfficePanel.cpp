// CourseOfficePanel.cpp

#include "UI/CourseOfficePanel.h"
#include "UI/GolfUIParts.h"
#include "UI/GolfUIStyle.h"
#include "UI/GolfUIManager.h"
#include "UI/ManagerPanel.h"
#include "UI/NamesPanel.h"
#include "UI/NightPanel.h"
#include "World/WeatherSubsystem.h"
#include "Systems/DayCycleSubsystem.h"
#include "Data/GolfData.h"
#include "Systems/CourseManager.h"
#include "Systems/GuestSystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"

TSharedRef<SWidget> UCourseOfficePanel::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
		WidgetTree->RootWidget = canvas;
		UBorder* dim = WidgetTree->ConstructWidget<UBorder>();
		dim->SetBrushColor(FLinearColor(0.02f, 0.03f, 0.01f, 0.55f));
		UCanvasPanelSlot* dimSlot = canvas->AddChildToCanvas(dim);
		dimSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		dimSlot->SetOffsets(FMargin(0.0f));

		UBorder* frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Card"));
		frame->SetBrush(GolfUI::Box(TEXT("UI_Card"), FVector2D(230.0, 230.0), FMargin(0.29f)));
		frame->SetPadding(FMargin(76.0f, 58.0f, 76.0f, 72.0f));
		UCanvasPanelSlot* frameSlot = canvas->AddChildToCanvas(frame);
		frameSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		frameSlot->SetAlignment(FVector2D(0.5, 0.5));
		frameSlot->SetSize(FVector2D(1200.0, 900.0));

		UHorizontalBox* page = WidgetTree->ConstructWidget<UHorizontalBox>();
		frame->AddChild(page);

		// Left: the rating and the green fee.
		USizeBox* leftBox = WidgetTree->ConstructWidget<USizeBox>();
		leftBox->SetWidthOverride(430.0f);
		page->AddChildToHorizontalBox(leftBox)->SetPadding(FMargin(0.0f, 0.0f, 34.0f, 0.0f));
		UVerticalBox* left = WidgetTree->ConstructWidget<UVerticalBox>();
		leftBox->AddChild(left);
		auto addLeft = [left](UWidget* child, float above)
		{
			UVerticalBoxSlot* boxSlot = left->AddChildToVerticalBox(child);
			boxSlot->SetHorizontalAlignment(HAlign_Center);
			boxSlot->SetPadding(FMargin(0.0f, above, 0.0f, 0.0f));
		};
		title = GolfUI::Text(WidgetTree, FText::GetEmpty(), 34, GolfUI::EFace::Headline, GolfUI::Terracotta());
		title->SetWrapTextAt(420.0f);
		title->SetJustification(ETextJustify::Center);
		addLeft(title, 4.0f);
		starBox = WidgetTree->ConstructWidget<UVerticalBox>();
		addLeft(starBox, 14.0f);
		summary = GolfUI::Text(WidgetTree, FText::GetEmpty(), 17, false, GolfUI::SoftInk());
		summary->SetJustification(ETextJustify::Center);
		addLeft(summary, 8.0f);

		addLeft(GolfUI::Text(WidgetTree, NSLOCTEXT("Office", "Fee", "Green fee"), 26, true), 34.0f);
		UHorizontalBox* feeRow = WidgetTree->ConstructWidget<UHorizontalBox>();
		addLeft(feeRow, 8.0f);
		UButton* less = GolfUI::Button(WidgetTree, FText::FromString(TEXT("-")), TEXT("Cream"), 26);
		less->OnClicked.AddDynamic(this, &UCourseOfficePanel::HandleLess);
		feeRow->AddChildToHorizontalBox(less)->SetVerticalAlignment(VAlign_Center);
		USizeBox* feeBox = WidgetTree->ConstructWidget<USizeBox>();
		feeBox->SetWidthOverride(150.0f);
		feeText = GolfUI::Text(WidgetTree, FText::GetEmpty(), 44, GolfUI::EFace::Number, GolfUI::Leaf());
		feeText->SetJustification(ETextJustify::Center);
		feeBox->AddChild(feeText);
		feeRow->AddChildToHorizontalBox(feeBox)->SetVerticalAlignment(VAlign_Center);
		UButton* more = GolfUI::Button(WidgetTree, FText::FromString(TEXT("+")), TEXT("Cream"), 26);
		more->OnClicked.AddDynamic(this, &UCourseOfficePanel::HandleMore);
		feeRow->AddChildToHorizontalBox(more)->SetVerticalAlignment(VAlign_Center);
		feeNote = GolfUI::Text(WidgetTree, FText::GetEmpty(), 17, false, GolfUI::SoftInk());
		feeNote->SetJustification(ETextJustify::Center);
		feeNote->SetWrapTextAt(400.0f);
		addLeft(feeNote, 10.0f);

		UButton* names = GolfUI::Button(WidgetTree, NSLOCTEXT("Office", "Names", "Name the club and holes"), TEXT("Cream"), 17);
		names->OnClicked.AddDynamic(this, &UCourseOfficePanel::HandleNames);
		addLeft(names, 22.0f);
		UButton* manager = GolfUI::Button(WidgetTree, NSLOCTEXT("Office", "Manager", "Change how you look"), TEXT("Cream"), 17);
		manager->OnClicked.AddDynamic(this, &UCourseOfficePanel::HandleManager);
		addLeft(manager, 8.0f);
		nightButton = GolfUI::Button(WidgetTree, NSLOCTEXT("Office", "Night", "Night golf"), TEXT("Cream"), 17);
		nightButton->OnClicked.AddDynamic(this, &UCourseOfficePanel::HandleNight);
		addLeft(nightButton, 8.0f);
		UButton* close = GolfUI::Button(WidgetTree, NSLOCTEXT("Office", "Close", "Close"), TEXT("Orange"), 20);
		close->OnClicked.AddDynamic(this, &UCourseOfficePanel::HandleClose);
		addLeft(close, 14.0f);

		// Right: all nine holes.
		holeList = WidgetTree->ConstructWidget<UVerticalBox>();
		UHorizontalBoxSlot* listSlot = page->AddChildToHorizontalBox(holeList);
		listSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		listSlot->SetVerticalAlignment(VAlign_Center);
	}
	return Super::RebuildWidget();
}

void UCourseOfficePanel::NativeConstruct()
{
	Super::NativeConstruct();
	const UCourseManager* course = GetCourseManager();
	if (course && holeList && holeList->GetChildrenCount() == 0)
	{
		for (const UHoleData* hole : course->GetAllHoleData())
		{
			if (hole && hole->countsForRevenue)
			{
				GolfUI::AddHoleRow(WidgetTree, holeList, GetGameInstance(), hole->holeNumber);
			}
		}
	}
	Refresh();
}

void UCourseOfficePanel::Refresh()
{
	const UCourseManager* course = GetCourseManager();
	const UGuestSystem* guests = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGuestSystem>() : nullptr;
	if (!course || !guests || !starBox || !feeText)
	{
		return;
	}
	starBox->ClearChildren();
	starBox->AddChildToVerticalBox(GolfUI::Stars(WidgetTree, guests->GetHalfStars(), 46.0f));

	nightButton->SetVisibility(course->GetRestoredCount() >= UGuestSystem::nightRestored ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	const UDayCycleSubsystem* dayCycle = GetDayCycle();
	int32 expected = 0;
	for (const UHoleData* hole : course->GetAllHoleData())
	{
		expected += hole ? guests->GetExpectedGuests(hole->holeNumber) : 0;
	}
	summary->SetText(FText::Format(NSLOCTEXT("Office", "Summary", "{0} of {1} holes restored\n{2} {2}|plural(one=member,other=members)\nAbout {3} {3}|plural(one=golfer,other=golfers) expected today\nTomorrow: {4}"),
		course->GetRestoredCount(), course->GetRevenueHoleCount(), guests->GetMembers(), expected,
		UWeatherSubsystem::GetName(UWeatherSubsystem::GetWeather((dayCycle ? dayCycle->GetCurrentDay() : 1) + 1))));
	title->SetText(FText::FromString(course->GetClubName()));

	const int32 fee = guests->GetGreenFee();
	const float ratio = fee / guests->GetFairFee();
	feeText->SetText(GolfUI::Dollars(fee));
	feeText->SetColorAndOpacity(FSlateColor(ratio > 1.2f ? GolfUI::Terracotta() : GolfUI::Leaf()));
	feeNote->SetText(ratio > 1.5f ? NSLOCTEXT("Office", "FarTooHigh", "Most golfers will turn around at the gate")
		: ratio > 1.2f ? NSLOCTEXT("Office", "TooHigh", "Golfers will find this expensive")
		: ratio > 0.8f ? NSLOCTEXT("Office", "Fair", "A fair price for a course like this")
		: NSLOCTEXT("Office", "Cheap", "A bargain. You could ask for more"));
}

void UCourseOfficePanel::ChangeFee(int32 steps)
{
	if (UGuestSystem* guests = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGuestSystem>() : nullptr)
	{
		guests->SetGreenFee(guests->GetGreenFee() + steps * UGuestSystem::feeStep);
	}
	Refresh();
}

void UCourseOfficePanel::HandleLess() { ChangeFee(-1); }
void UCourseOfficePanel::HandleMore() { ChangeFee(1); }

void UCourseOfficePanel::HandleNames()
{
	UGolfUIManager* ui = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGolfUIManager>() : nullptr;
	ClosePanel();
	if (ui)
	{
		ui->ShowPanel(UNamesPanel::StaticClass(), nullptr);
	}
}

void UCourseOfficePanel::HandleManager()
{
	UGolfUIManager* ui = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGolfUIManager>() : nullptr;
	ClosePanel();
	if (ui)
	{
		ui->ShowPanel(UManagerPanel::StaticClass(), nullptr);
	}
}

void UCourseOfficePanel::HandleNight()
{
	UGolfUIManager* ui = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGolfUIManager>() : nullptr;
	ClosePanel();
	if (ui)
	{
		ui->ShowPanel(UNightPanel::StaticClass(), nullptr);
	}
}

void UCourseOfficePanel::HandleClose()
{
	ClosePanel();
}
