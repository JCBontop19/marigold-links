// SaveSlotsPanel.cpp

#include "UI/SaveSlotsPanel.h"
#include "UI/GolfUIParts.h"
#include "UI/ManagerPanel.h"
#include "UI/GolfUIStyle.h"
#include "Systems/GolfSaveSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	const TCHAR* const courseLevel = TEXT("Lvl_Course");
	const TCHAR* const menuLevel = TEXT("MainMenu");

	UGolfSaveSubsystem* GetSaves(const UObject* object)
	{
		const UWorld* world = object ? object->GetWorld() : nullptr;
		return world && world->GetGameInstance() ? world->GetGameInstance()->GetSubsystem<UGolfSaveSubsystem>() : nullptr;
	}

	FString SlotName(const UGolfSaveSubsystem* saves, int32 number)
	{
		const TArray<FString> names = saves ? saves->GetSlotNames() : TArray<FString>();
		return names.IsValidIndex(number) ? names[number] : FString();
	}
}

// ---------------------------------------------------------------- One slot

void USaveSlotRow::Setup(USaveSlotsPanel* inPanel, int32 inNumber, bool inIsAsking, bool inIsDeleting)
{
	panel = inPanel;
	number = inNumber;
	isAsking = inIsAsking;
	isDeleting = inIsDeleting;
}

TSharedRef<SWidget> USaveSlotRow::RebuildWidget()
{
	const UGolfSaveSubsystem* saves = GetSaves(this);
	if (WidgetTree && !WidgetTree->RootWidget && panel && saves)
	{
		const FString slotName = SlotName(saves, number);
		const FGolfSlotInfo info = saves->GetSlotInfo(slotName);
		const ESlotsMode mode = panel->GetMode();
		const bool isPlaying = mode != ESlotsMode::NewGame && saves->GetCurrentSlot() == slotName && GetWorld()->GetName() != menuLevel;

		UBorder* card = WidgetTree->ConstructWidget<UBorder>();
		card->SetBrush(GolfUI::Box(TEXT("UI_Row"), FVector2D(64.0, 64.0), FMargin(0.25f)));
		card->SetPadding(FMargin(26.0f, 12.0f, 18.0f, 14.0f));
		WidgetTree->RootWidget = card;
		UHorizontalBox* row = WidgetTree->ConstructWidget<UHorizontalBox>();
		card->AddChild(row);

		UVerticalBox* words = WidgetTree->ConstructWidget<UVerticalBox>();
		UHorizontalBoxSlot* wordsSlot = row->AddChildToHorizontalBox(words);
		wordsSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		wordsSlot->SetVerticalAlignment(VAlign_Center);
		const FString club = info.clubName.IsEmpty() ? FString(TEXT("Marigold Links")) : info.clubName;
		words->AddChildToVerticalBox(GolfUI::Text(WidgetTree, FText::FromString(FString::Printf(TEXT("%d.  %s"), number + 1, info.isUsed ? *club : TEXT("Empty"))), 23, true, info.isUsed ? GolfUI::Ink() : GolfUI::SoftInk()));
		FString about = info.isUsed
			? FString::Printf(TEXT("Day %d, %s. Played %s"), info.day, *GolfUI::Dollars(info.cash).ToString(), *info.GetWhen())
			: FString(TEXT("Nothing here yet"));
		if (isPlaying)
		{
			about = TEXT("You are playing this one");
		}
		if (isAsking && info.isUsed)
		{
			about = isDeleting ? TEXT("Delete this game for good?") : TEXT("This replaces the game in this slot. Are you sure?");
		}
		UTextBlock* aboutText = GolfUI::Text(WidgetTree, FText::FromString(about), 16, false, isAsking ? GolfUI::Terracotta() : GolfUI::SoftInk());
		words->AddChildToVerticalBox(aboutText);

		if (mode == ESlotsMode::Load && info.isUsed && !isPlaying)
		{
			UButton* remove = GolfUI::Button(WidgetTree, isDeleting ? NSLOCTEXT("Slots", "DeleteSure", "Yes, delete") : NSLOCTEXT("Slots", "Delete", "Delete"), isDeleting ? TEXT("Red") : TEXT("Cream"), 16);
			remove->OnClicked.AddDynamic(this, &USaveSlotRow::HandleDelete);
			row->AddChildToHorizontalBox(remove)->SetVerticalAlignment(VAlign_Center);
		}
		const bool isReplacing = info.isUsed && mode != ESlotsMode::Load;
		const FText label = isAsking && !isDeleting ? NSLOCTEXT("Slots", "Sure", "Yes, replace")
			: mode == ESlotsMode::Load ? NSLOCTEXT("Slots", "Play", "Play")
			: isReplacing ? NSLOCTEXT("Slots", "Replace", "Replace")
			: mode == ESlotsMode::NewGame ? NSLOCTEXT("Slots", "Start", "Start here") : NSLOCTEXT("Slots", "SaveHere", "Save here");
		UButton* pick = GolfUI::Button(WidgetTree, label, isAsking && !isDeleting ? TEXT("Red") : isReplacing ? TEXT("Cream") : TEXT("Green"), 18);
		pick->SetIsEnabled(mode == ESlotsMode::Load ? info.isUsed : !isPlaying);
		pick->OnClicked.AddDynamic(this, &USaveSlotRow::HandlePicked);
		UHorizontalBoxSlot* pickSlot = row->AddChildToHorizontalBox(pick);
		pickSlot->SetVerticalAlignment(VAlign_Center);
		pickSlot->SetPadding(FMargin(8.0f, 0.0f, 0.0f, 0.0f));
	}
	return Super::RebuildWidget();
}

void USaveSlotRow::HandlePicked()
{
	if (panel)
	{
		panel->Pick(number);
	}
}

void USaveSlotRow::HandleDelete()
{
	if (panel)
	{
		panel->Delete(number);
	}
}

// ---------------------------------------------------------------- The screen

void USaveSlotsPanel::Open(UWorld* world, ESlotsMode mode)
{
	USaveSlotsPanel* panel = world ? CreateWidget<USaveSlotsPanel>(world, USaveSlotsPanel::StaticClass()) : nullptr;
	if (panel)
	{
		panel->mode = mode;
		panel->AddToViewport(50);
	}
}

TSharedRef<SWidget> USaveSlotsPanel::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		const FText title = mode == ESlotsMode::NewGame ? NSLOCTEXT("Slots", "New", "Start a new game")
			: mode == ESlotsMode::Load ? NSLOCTEXT("Slots", "Load", "Your games") : NSLOCTEXT("Slots", "Copy", "Save a copy");
		UVerticalBox* column = GolfUI::Card(WidgetTree, FVector2D(980.0, 640.0), title);
		const FText about = mode == ESlotsMode::Copy ? NSLOCTEXT("Slots", "CopyAbout", "You keep playing in the slot you are in now")
			: NSLOCTEXT("Slots", "About", "A slot saves itself every morning and when you quit to the menu");
		column->AddChildToVerticalBox(GolfUI::Text(WidgetTree, about, 16, false, GolfUI::SoftInk()))->SetHorizontalAlignment(HAlign_Center);
		rows = WidgetTree->ConstructWidget<UVerticalBox>();
		column->AddChildToVerticalBox(rows)->SetPadding(FMargin(0.0f, 14.0f, 0.0f, 0.0f));
		UButton* close = GolfUI::Button(WidgetTree, NSLOCTEXT("Slots", "Back", "Back"), TEXT("Orange"), 20);
		close->OnClicked.AddDynamic(this, &USaveSlotsPanel::HandleClose);
		UVerticalBoxSlot* closeSlot = column->AddChildToVerticalBox(close);
		closeSlot->SetHorizontalAlignment(HAlign_Center);
		closeSlot->SetPadding(FMargin(0.0f, 14.0f, 0.0f, 0.0f));
	}
	return Super::RebuildWidget();
}

void USaveSlotsPanel::NativeConstruct()
{
	Super::NativeConstruct();
	Refresh();
}

void USaveSlotsPanel::Refresh()
{
	const UGolfSaveSubsystem* saves = GetSaves(this);
	if (!rows || !saves)
	{
		return;
	}
	rows->ClearChildren();
	for (int32 number = 0; number < saves->GetSlotNames().Num(); ++number)
	{
		USaveSlotRow* row = CreateWidget<USaveSlotRow>(this, USaveSlotRow::StaticClass());
		row->Setup(this, number, asking == number || deleting == number, deleting == number);
		rows->AddChildToVerticalBox(row)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
	}
}

void USaveSlotsPanel::Pick(int32 number)
{
	UGolfSaveSubsystem* saves = GetSaves(this);
	const FString slotName = SlotName(saves, number);
	if (slotName.IsEmpty())
	{
		return;
	}
	deleting = -1;
	if (mode != ESlotsMode::Load && asking != number && saves->DoesSaveExist(slotName))
	{
		asking = number;
		Refresh();
		return;
	}
	UWorld* world = GetWorld();
	switch (mode)
	{
	case ESlotsMode::NewGame:
		saves->StartNewGameInSlot(slotName);
		RemoveFromParent();
		UManagerPanel::OpenForNewGame(world);   // opens the course once they are ready
		break;
	case ESlotsMode::Load:
		if (world->GetName() != menuLevel)
		{
			saves->SaveCurrent();   // leaving one game for another
		}
		saves->SetPendingLoadSlot(slotName);
		UGameplayStatics::OpenLevel(world, courseLevel);
		break;
	default:
		saves->SaveToSlot(slotName);
		asking = -1;
		Refresh();
		break;
	}
}

void USaveSlotsPanel::Delete(int32 number)
{
	UGolfSaveSubsystem* saves = GetSaves(this);
	asking = -1;
	if (deleting != number)
	{
		deleting = number;
	}
	else
	{
		deleting = -1;
		if (saves)
		{
			saves->DeleteSave(SlotName(saves, number));
		}
	}
	Refresh();
}

void USaveSlotsPanel::HandleClose()
{
	RemoveFromParent();
}

// ---------------------------------------------------------------- Menu buttons

UGolfMenuButton::UGolfMenuButton()
{
	if (!HasAnyFlags(RF_ClassDefaultObject))
	{
		OnClicked.AddDynamic(this, &UGolfMenuButton::HandleClicked);
	}
}

void UGolfMenuButton::SynchronizeProperties()
{
	Super::SynchronizeProperties();
	const UGolfSaveSubsystem* saves = IsDesignTime() ? nullptr : GetSaves(this);
	if (!saves)
	{
		return;
	}
	if (action == EGolfMenuAction::Continue || action == EGolfMenuAction::LoadGame)
	{
		SetIsEnabled(!saves->GetMostRecentSlot().IsEmpty());
	}
	else if (action == EGolfMenuAction::RestartDay)
	{
		SetIsEnabled(saves->CanRestartDay());
	}
}

void UGolfMenuButton::SetLabel(const FText& text)
{
	if (UTextBlock* label = Cast<UTextBlock>(GetChildAt(0)))
	{
		label->SetText(text);
	}
}

void UGolfMenuButton::HandleClicked()
{
	UWorld* world = GetWorld();
	UGolfSaveSubsystem* saves = GetSaves(this);
	if (!world || !saves)
	{
		return;
	}
	switch (action)
	{
	case EGolfMenuAction::Continue:
		saves->SetPendingLoadSlot(saves->GetMostRecentSlot());
		UGameplayStatics::OpenLevel(world, courseLevel);
		break;
	case EGolfMenuAction::NewGame:
		USaveSlotsPanel::Open(world, ESlotsMode::NewGame);
		break;
	case EGolfMenuAction::LoadGame:
		USaveSlotsPanel::Open(world, ESlotsMode::Load);
		break;
	case EGolfMenuAction::Save:
		SetLabel(saves->SaveCurrent() ? NSLOCTEXT("Slots", "Saved", "Saved") : NSLOCTEXT("Slots", "Failed", "Could not save"));
		break;
	case EGolfMenuAction::SaveCopy:
		USaveSlotsPanel::Open(world, ESlotsMode::Copy);
		break;
	case EGolfMenuAction::RestartDay:
		if (!isAsking)
		{
			isAsking = true;
			SetLabel(NSLOCTEXT("Slots", "RestartSure", "Back to 5 AM. Sure?"));
			break;
		}
		saves->SetPendingRestartDay();
		UGameplayStatics::OpenLevel(world, courseLevel);
		break;
	case EGolfMenuAction::QuitToMenu:
		saves->SaveCurrent();
		UGameplayStatics::OpenLevel(world, menuLevel);
		break;
	}
}
