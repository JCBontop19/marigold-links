// DecorPanel.cpp

#include "UI/DecorPanel.h"
#include "UI/GolfUIParts.h"
#include "UI/GolfUIStyle.h"
#include "Systems/CourseManager.h"
#include "World/CourseDecor.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

TSharedRef<SWidget> UDecorChoice::RebuildWidget()
{
	const UCourseManager* course = panel ? panel->GetCourseManager() : nullptr;
	if (WidgetTree && !WidgetTree->RootWidget && course)
	{
		const UCourseDecorSystem::FItem& data = UCourseDecorSystem::items[item];
		UBorder* card = WidgetTree->ConstructWidget<UBorder>();
		card->SetBrush(GolfUI::Box(TEXT("UI_Row"), FVector2D(64.0, 64.0), FMargin(0.25f)));
		card->SetPadding(FMargin(18.0f, 10.0f, 18.0f, 14.0f));
		WidgetTree->RootWidget = card;
		UVerticalBox* column = WidgetTree->ConstructWidget<UVerticalBox>();
		card->AddChild(column);
		column->AddChildToVerticalBox(GolfUI::Image(WidgetTree, FString::Printf(TEXT("Decor_%d"), item), 104.0f))->SetHorizontalAlignment(HAlign_Center);
		column->AddChildToVerticalBox(GolfUI::Text(WidgetTree, FText::FromString(data.name), 18, true))->SetHorizontalAlignment(HAlign_Center);
		UButton* buy = GolfUI::Button(WidgetTree, GolfUI::Dollars(data.cost), TEXT("Green"), 16);
		buy->SetIsEnabled(course->GetPlayerCash() >= data.cost);
		buy->OnClicked.AddDynamic(this, &UDecorChoice::HandleClicked);
		UVerticalBoxSlot* buySlot = column->AddChildToVerticalBox(buy);
		buySlot->SetHorizontalAlignment(HAlign_Center);
		buySlot->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f));
	}
	return Super::RebuildWidget();
}

void UDecorChoice::HandleClicked()
{
	if (panel)
	{
		panel->Pick(item);
	}
}

TSharedRef<SWidget> UDecorPanel::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UVerticalBox* column = GolfUI::Card(WidgetTree, FVector2D(1000.0, 940.0), NSLOCTEXT("Decor", "Title", "Garden catalogue"));
		UHorizontalBox* row = nullptr;
		for (int32 i = 0; i < UCourseDecorSystem::itemCount; ++i)
		{
			if (i % 3 == 0)
			{
				row = WidgetTree->ConstructWidget<UHorizontalBox>();
				column->AddChildToVerticalBox(row)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 10.0f));
			}
			UDecorChoice* choice = CreateWidget<UDecorChoice>(this, UDecorChoice::StaticClass());
			choice->Setup(this, i);
			UHorizontalBoxSlot* choiceSlot = row->AddChildToHorizontalBox(choice);
			choiceSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			choiceSlot->SetPadding(FMargin(6.0f, 0.0f));
		}
		UButton* close = GolfUI::Button(WidgetTree, NSLOCTEXT("Decor", "Close", "Close"), TEXT("Orange"), 20);
		close->OnClicked.AddDynamic(this, &UDecorPanel::HandleClose);
		column->AddChildToVerticalBox(close)->SetHorizontalAlignment(HAlign_Center);
	}
	return Super::RebuildWidget();
}

void UDecorPanel::Pick(int32 item)
{
	UWorld* world = GetWorld();
	ClosePanel();
	if (UCourseDecorSubsystem* decor = world ? world->GetSubsystem<UCourseDecorSubsystem>() : nullptr)
	{
		decor->StartPlacing(item);
	}
}

void UDecorPanel::HandleClose()
{
	ClosePanel();
}
