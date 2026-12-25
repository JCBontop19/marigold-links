// MenuPanel.cpp

#include "UI/MenuPanel.h"
#include "UI/GolfUIParts.h"
#include "UI/GolfUIStyle.h"
#include "Systems/MenuSystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"

static UMenuSystem* GetMenu(const UUserWidget* widget)
{
	return widget->GetGameInstance() ? widget->GetGameInstance()->GetSubsystem<UMenuSystem>() : nullptr;
}

static FString IconName(int32 icon)
{
	return FString::Printf(TEXT("Food_%d"), icon);
}

// ---------------------------------------------------------------- Small button

void UMenuPick::Setup(UMenuPanel* inPanel, int32 inIndex, bool inIsRemove, bool inIsPicked)
{
	panel = inPanel;
	index = inIndex;
	isRemove = inIsRemove;
	isPicked = inIsPicked;
}

TSharedRef<SWidget> UMenuPick::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UButton* button = GolfUI::Button(WidgetTree, isRemove ? NSLOCTEXT("Menu", "Remove", "Take off") : FText::GetEmpty(), isRemove ? TEXT("Cream") : isPicked ? TEXT("Green") : TEXT("Cream"), 14);
		if (!isRemove)
		{
			button->ClearChildren();
			FButtonStyle style = GolfUI::ButtonStyle(isPicked ? TEXT("Green") : TEXT("Cream"));
			style.SetNormalPadding(FMargin(8.0f, 6.0f, 8.0f, 11.0f));
			style.SetPressedPadding(FMargin(8.0f, 10.0f, 8.0f, 7.0f));
			button->SetStyle(style);
			button->AddChild(GolfUI::Image(WidgetTree, IconName(index), 54.0f));
		}
		button->OnClicked.AddDynamic(this, &UMenuPick::HandleClicked);
		WidgetTree->RootWidget = button;
	}
	return Super::RebuildWidget();
}

void UMenuPick::HandleClicked()
{
	if (panel)
	{
		isRemove ? panel->Remove(index) : panel->Pick(index);
	}
}

// ---------------------------------------------------------------- Panel

TSharedRef<SWidget> UMenuPanel::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UVerticalBox* column = GolfUI::Card(WidgetTree, FVector2D(1180.0, 900.0), NSLOCTEXT("Menu", "Title", "Kitchen and bar menu"), GolfUI::EFace::Place);
		UHorizontalBox* page = WidgetTree->ConstructWidget<UHorizontalBox>();
		column->AddChildToVerticalBox(page)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		// Left: what is on it now.
		list = WidgetTree->ConstructWidget<UVerticalBox>();
		page->AddChildToHorizontalBox(list)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		// Right: a new dish.
		USizeBox* width = WidgetTree->ConstructWidget<USizeBox>();
		width->SetWidthOverride(400.0f);
		page->AddChildToHorizontalBox(width)->SetPadding(FMargin(30.0f, 0.0f, 0.0f, 0.0f));
		UVerticalBox* right = WidgetTree->ConstructWidget<UVerticalBox>();
		width->AddChild(right);
		right->AddChildToVerticalBox(GolfUI::Text(WidgetTree, NSLOCTEXT("Menu", "New", "Something new"), 24, true));
		nameBox = GolfUI::TextBox(WidgetTree, NSLOCTEXT("Menu", "Hint", "Type any name"));
		right->AddChildToVerticalBox(nameBox)->SetPadding(FMargin(0.0f, 10.0f, 0.0f, 12.0f));
		icons = WidgetTree->ConstructWidget<UVerticalBox>();
		right->AddChildToVerticalBox(icons);
		UButton* add = GolfUI::Button(WidgetTree, NSLOCTEXT("Menu", "Add", "Put it on the menu"), TEXT("Green"), 18);
		add->OnClicked.AddDynamic(this, &UMenuPanel::HandleAdd);
		right->AddChildToVerticalBox(add)->SetPadding(FMargin(0.0f, 14.0f, 0.0f, 8.0f));
		note = GolfUI::Text(WidgetTree, FText::GetEmpty(), 15, false, GolfUI::SoftInk());
		note->SetAutoWrapText(true);
		right->AddChildToVerticalBox(note);

		UButton* close = GolfUI::Button(WidgetTree, NSLOCTEXT("Menu", "Close", "Close"), TEXT("Orange"), 20);
		close->OnClicked.AddDynamic(this, &UMenuPanel::HandleClose);
		column->AddChildToVerticalBox(close)->SetHorizontalAlignment(HAlign_Center);
	}
	return Super::RebuildWidget();
}

void UMenuPanel::NativeConstruct()
{
	Super::NativeConstruct();
	note->SetText(NSLOCTEXT("Menu", "About", "Food sells when a cook is at work, drinks when a bartender is. More choice sells more"));
	Refresh();
}

void UMenuPanel::Refresh()
{
	const UMenuSystem* menu = GetMenu(this);
	if (!menu || !list || !icons)
	{
		return;
	}
	list->ClearChildren();
	const TArray<FMenuDish> dishes = menu->GetDishes();
	if (dishes.Num() == 0)
	{
		list->AddChildToVerticalBox(GolfUI::Text(WidgetTree, NSLOCTEXT("Menu", "Empty", "Nothing on the menu yet"), 18, false, GolfUI::SoftInk()));
	}
	for (int32 i = 0; i < dishes.Num(); ++i)
	{
		UBorder* card = WidgetTree->ConstructWidget<UBorder>();
		card->SetBrush(GolfUI::Box(TEXT("UI_Row"), FVector2D(64.0, 64.0), FMargin(0.25f)));
		card->SetPadding(FMargin(16.0f, 5.0f, 12.0f, 6.0f));
		list->AddChildToVerticalBox(card)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
		UHorizontalBox* row = WidgetTree->ConstructWidget<UHorizontalBox>();
		card->AddChild(row);
		row->AddChildToHorizontalBox(GolfUI::Image(WidgetTree, IconName(dishes[i].icon), 46.0f))->SetVerticalAlignment(VAlign_Center);
		UHorizontalBoxSlot* nameSlot = row->AddChildToHorizontalBox(GolfUI::Text(WidgetTree, FText::FromString(dishes[i].name), 20, true));
		nameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		nameSlot->SetVerticalAlignment(VAlign_Center);
		nameSlot->SetPadding(FMargin(14.0f, 0.0f));
		UMenuPick* remove = CreateWidget<UMenuPick>(this, UMenuPick::StaticClass());
		remove->Setup(this, i, true, false);
		row->AddChildToHorizontalBox(remove)->SetVerticalAlignment(VAlign_Center);
	}

	icons->ClearChildren();
	UHorizontalBox* row = nullptr;
	for (int32 i = 0; i < UMenuSystem::iconCount; ++i)
	{
		if (i % 4 == 0)
		{
			row = WidgetTree->ConstructWidget<UHorizontalBox>();
			icons->AddChildToVerticalBox(row);
		}
		UMenuPick* pick = CreateWidget<UMenuPick>(this, UMenuPick::StaticClass());
		pick->Setup(this, i, false, i == pickedIcon);
		row->AddChildToHorizontalBox(pick)->SetPadding(FMargin(3.0f));
	}
}

void UMenuPanel::Pick(int32 icon)
{
	pickedIcon = icon;
	Refresh();
}

void UMenuPanel::Remove(int32 index)
{
	if (UMenuSystem* menu = GetMenu(this))
	{
		menu->RemoveDish(index);
	}
	Refresh();
}

void UMenuPanel::HandleAdd()
{
	UMenuSystem* menu = GetMenu(this);
	if (!menu)
	{
		return;
	}
	const FString typed = nameBox->GetText().ToString().TrimStartAndEnd();
	if (menu->AddDish(typed, pickedIcon))
	{
		nameBox->SetText(FText::GetEmpty());
		note->SetText(FText::Format(NSLOCTEXT("Menu", "Added", "{0} is on the menu"), FText::FromString(typed.Left(UMenuSystem::maxNameLength))));
	}
	else
	{
		note->SetText(typed.IsEmpty() ? NSLOCTEXT("Menu", "NeedName", "Give it a name first")
			: menu->GetDishes().Num() >= UMenuSystem::maxDishes ? NSLOCTEXT("Menu", "Full", "The menu is full. Take something off first")
			: NSLOCTEXT("Menu", "Twice", "That is already on the menu"));
	}
	Refresh();
}

void UMenuPanel::HandleClose()
{
	ClosePanel();
}
