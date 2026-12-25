// NightPanel.cpp

#include "UI/NightPanel.h"
#include "UI/GolfUIParts.h"
#include "UI/GolfUIStyle.h"
#include "Data/GolfData.h"
#include "Systems/CourseManager.h"
#include "Systems/GuestSystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"

TSharedRef<SWidget> UNightRow::RebuildWidget()
{
	const UGameInstance* gameInstance = GetGameInstance();
	const UCourseManager* course = panel ? panel->GetCourseManager() : nullptr;
	const UGuestSystem* guests = gameInstance ? gameInstance->GetSubsystem<UGuestSystem>() : nullptr;
	if (WidgetTree && !WidgetTree->RootWidget && course && guests)
	{
		UBorder* card = WidgetTree->ConstructWidget<UBorder>();
		card->SetBrush(GolfUI::Box(TEXT("UI_Row"), FVector2D(64.0, 64.0), FMargin(0.25f)));
		card->SetPadding(FMargin(20.0f, 1.0f, 20.0f, 3.0f));
		WidgetTree->RootWidget = card;
		UHorizontalBox* row = WidgetTree->ConstructWidget<UHorizontalBox>();
		card->AddChild(row);
		const bool isRestored = course->IsRestored(holeNumber);
		const bool isLit = guests->IsLit(holeNumber);
		const int32 golfers = guests->GetNightGuests(holeNumber);
		UVerticalBox* words = WidgetTree->ConstructWidget<UVerticalBox>();
		UHorizontalBoxSlot* wordsSlot = row->AddChildToHorizontalBox(words);
		wordsSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		wordsSlot->SetVerticalAlignment(VAlign_Center);
		words->AddChildToVerticalBox(GolfUI::Text(WidgetTree, FText::FromString(FString::Printf(TEXT("%d.  %s"), holeNumber, *course->GetHoleName(holeNumber))), 18, true));
		words->AddChildToVerticalBox(GolfUI::Text(WidgetTree, isRestored
			? FText::Format(NSLOCTEXT("Night", "Expect", "About {0} {0}|plural(one=golfer,other=golfers), ${1} for the lights"), golfers, UGuestSystem::lightCost)
			: NSLOCTEXT("Night", "NotRestored", "Restore this hole first"), 14, false, GolfUI::SoftInk()));
		UButton* button = GolfUI::Button(WidgetTree, isLit ? NSLOCTEXT("Night", "On", "Lights on") : NSLOCTEXT("Night", "Off", "Lights off"), isLit ? TEXT("Green") : TEXT("Cream"), 16);
		button->SetIsEnabled(isRestored || isLit);
		button->OnClicked.AddDynamic(this, &UNightRow::HandleClicked);
		row->AddChildToHorizontalBox(button)->SetVerticalAlignment(VAlign_Center);
	}
	return Super::RebuildWidget();
}

void UNightRow::HandleClicked()
{
	if (panel)
	{
		panel->Toggle(holeNumber);
	}
}

TSharedRef<SWidget> UNightPanel::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UVerticalBox* column = GolfUI::Card(WidgetTree, FVector2D(860.0, 1020.0), NSLOCTEXT("Night", "Title", "Night golf"));
		column->AddChildToVerticalBox(GolfUI::Text(WidgetTree, NSLOCTEXT("Night", "About", "Lit holes are played while you sleep. The greens wear a little"), 16, false, GolfUI::SoftInk()))->SetHorizontalAlignment(HAlign_Center);
		rows = WidgetTree->ConstructWidget<UVerticalBox>();
		column->AddChildToVerticalBox(rows)->SetPadding(FMargin(0.0f, 6.0f));
		total = GolfUI::Text(WidgetTree, FText::GetEmpty(), 20, GolfUI::EFace::Number);
		column->AddChildToVerticalBox(total)->SetHorizontalAlignment(HAlign_Center);
		UButton* close = GolfUI::Button(WidgetTree, NSLOCTEXT("Night", "Close", "Done"), TEXT("Orange"), 20);
		close->OnClicked.AddDynamic(this, &UNightPanel::HandleClose);
		UVerticalBoxSlot* closeSlot = column->AddChildToVerticalBox(close);
		closeSlot->SetHorizontalAlignment(HAlign_Center);
		closeSlot->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f));
	}
	return Super::RebuildWidget();
}

void UNightPanel::NativeConstruct()
{
	Super::NativeConstruct();
	Refresh();
}

void UNightPanel::Refresh()
{
	const UCourseManager* course = GetCourseManager();
	const UGuestSystem* guests = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGuestSystem>() : nullptr;
	if (!rows || !course || !guests)
	{
		return;
	}
	rows->ClearChildren();
	int32 golfers = 0;
	int32 lit = 0;
	for (const UHoleData* hole : course->GetAllHoleData())
	{
		if (!hole || !hole->countsForRevenue)
		{
			continue;
		}
		if (guests->IsLit(hole->holeNumber))
		{
			++lit;
			golfers += guests->GetNightGuests(hole->holeNumber);
		}
		UNightRow* row = CreateWidget<UNightRow>(this, UNightRow::StaticClass());
		row->Setup(this, hole->holeNumber);
		rows->AddChildToVerticalBox(row)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 3.0f));
	}
	const int32 income = golfers * guests->GetGreenFee() - lit * UGuestSystem::lightCost;
	total->SetText(lit == 0 ? NSLOCTEXT("Night", "Dark", "All dark tonight") : FText::Format(NSLOCTEXT("Night", "Total", "Tonight: about {0}"), GolfUI::Dollars(income)));
	total->SetColorAndOpacity(FSlateColor(income < 0 ? GolfUI::Terracotta() : GolfUI::Leaf()));
}

void UNightPanel::Toggle(int32 holeNumber)
{
	if (UGuestSystem* guests = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGuestSystem>() : nullptr)
	{
		guests->ToggleLights(holeNumber);
	}
	Refresh();
}

void UNightPanel::HandleClose()
{
	ClosePanel();
}
