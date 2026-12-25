// ClubhousePanel.cpp

#include "UI/ClubhousePanel.h"
#include "UI/GolfUIStyle.h"
#include "Data/GolfData.h"
#include "Data/GolfSettings.h"
#include "Systems/ClubhouseSystem.h"
#include "Systems/CourseManager.h"
#include "World/ClubhouseDecorSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/BorderSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"

// ---------------------------------------------------------------- Card

void UClubhouseCard::SetupRoom(UClubhousePanel* inBook, URoomData* inRoom)
{
	book = inBook;
	room = inRoom;
}

void UClubhouseCard::SetupFurniture(UClubhousePanel* inBook, UFurnitureItemData* inFurniture)
{
	book = inBook;
	furniture = inFurniture;
}

TSharedRef<SWidget> UClubhouseCard::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget && book && (room || furniture))
	{
		UBorder* card = WidgetTree->ConstructWidget<UBorder>();
		card->SetBrush(GolfUI::Box(TEXT("UI_Row"), FVector2D(64.0, 64.0), FMargin(0.25f)));
		card->SetPadding(FMargin(18.0f, 12.0f));
		WidgetTree->RootWidget = card;
		// The slot has padding of its own, and that is the one that counts.
		if (UBorderSlot* inside = Cast<UBorderSlot>(card->AddChild(room ? BuildRoom() : BuildFurniture())))
		{
			inside->SetPadding(FMargin(24.0f, 16.0f, 24.0f, 18.0f));
		}
	}
	return Super::RebuildWidget();
}

UWidget* UClubhouseCard::BuildRoom()
{
	const UClubhouseSystem* clubhouse = book->GetClubhouseSystem();
	const UCourseManager* course = book->GetCourseManager();
	const int32 cash = course ? course->GetPlayerCash() : 0;
	const bool isBuilt = clubhouse && clubhouse->IsRoomBuilt(room->roomID);
	const bool needsWork = clubhouse && !isBuilt && !clubhouse->CanUnlock(room->roomID);
	const int32 price = needsWork ? UClubhouseSystem::renovationCost : room->buildCost;

	UVerticalBox* column = WidgetTree->ConstructWidget<UVerticalBox>();
	column->AddChildToVerticalBox(GolfUI::Text(WidgetTree, room->displayName, 24, GolfUI::EFace::Place));
	UTextBlock* about = GolfUI::Text(WidgetTree, needsWork
		? NSLOCTEXT("Clubhouse", "NeedsWork", "Renovate the clubhouse first, then this room can open.") : room->description, 15, false, GolfUI::SoftInk());
	about->SetWrapTextAt(400.0f);
	UVerticalBoxSlot* aboutSlot = column->AddChildToVerticalBox(about);
	aboutSlot->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 8.0f));
	aboutSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	const FText lock = clubhouse && !isBuilt ? clubhouse->GetLockReason(room->roomID) : FText::GetEmpty();
	if (!lock.IsEmpty())
	{
		column->AddChildToVerticalBox(GolfUI::Text(WidgetTree, lock, 19, false, GolfUI::Terracotta()));
		return column;
	}
	if (isBuilt)
	{
		column->AddChildToVerticalBox(GolfUI::Text(WidgetTree, NSLOCTEXT("Clubhouse", "RoomOpen", "Open"), 19, false, GolfUI::Leaf()));
		return column;
	}
	const bool canPay = cash >= price;
	const FText label = !canPay
		? FText::Format(NSLOCTEXT("Clubhouse", "Short", "Need {0} more"), GolfUI::Dollars(price - cash))
		: FText::Format(needsWork ? NSLOCTEXT("Clubhouse", "Renovate", "Renovate  {0}") : NSLOCTEXT("Clubhouse", "OpenIt", "Open it  {0}"), GolfUI::Dollars(price));
	UButton* button = GolfUI::Button(WidgetTree, label, needsWork ? TEXT("Orange") : TEXT("Green"));
	button->SetIsEnabled(canPay);
	if (UTextBlock* text = canPay ? nullptr : Cast<UTextBlock>(button->GetChildAt(0)))
	{
		text->SetColorAndOpacity(FSlateColor(GolfUI::Ink()));
	}
	button->OnClicked.AddDynamic(this, &UClubhouseCard::HandleClicked);
	column->AddChildToVerticalBox(button)->SetHorizontalAlignment(HAlign_Left);
	return column;
}

UWidget* UClubhouseCard::BuildFurniture()
{
	const UClubhouseSystem* clubhouse = book->GetClubhouseSystem();
	const UCourseManager* course = book->GetCourseManager();
	const int32 cash = course ? course->GetPlayerCash() : 0;

	UHorizontalBox* row = WidgetTree->ConstructWidget<UHorizontalBox>();
	row->AddChildToHorizontalBox(GolfUI::Image(WidgetTree, TEXT("Furn_") + furniture->itemID.ToString(), 96.0f))->SetPadding(FMargin(0.0f, 0.0f, 12.0f, 0.0f));
	UVerticalBox* column = WidgetTree->ConstructWidget<UVerticalBox>();
	UHorizontalBoxSlot* columnSlot = row->AddChildToHorizontalBox(column);
	columnSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	columnSlot->SetVerticalAlignment(VAlign_Center);
	column->AddChildToVerticalBox(GolfUI::Text(WidgetTree, furniture->displayName, 18, true));

	FString rooms;
	bool hasRoom = false;
	for (const FName& roomID : furniture->roomTypes)
	{
		const URoomData* place = clubhouse ? clubhouse->GetRoomData(roomID) : nullptr;
		rooms += (rooms.IsEmpty() ? TEXT("") : TEXT(" or ")) + (place ? place->displayName.ToString().ToLower() : roomID.ToString());
		hasRoom |= clubhouse && clubhouse->IsRoomBuilt(roomID);
	}
	column->AddChildToVerticalBox(GolfUI::Text(WidgetTree, FText::FromString(FString::Printf(TEXT("Comfort +%d.  For %s"), furniture->comfort, *rooms)), 13, false, GolfUI::SoftInk()))
		->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 4.0f));

	const bool canPay = cash >= furniture->cost;
	const bool canBuy = hasRoom && canPay;
	const FText label = !hasRoom ? NSLOCTEXT("Clubhouse", "NoRoom", "Room is shut")
		: !canPay ? FText::Format(NSLOCTEXT("Clubhouse", "Short", "Need {0} more"), GolfUI::Dollars(furniture->cost - cash))
		: FText::Format(NSLOCTEXT("Clubhouse", "Place", "Place  {0}"), GolfUI::Dollars(furniture->cost));
	UButton* button = GolfUI::Button(WidgetTree, label, TEXT("Green"), 15);
	button->SetIsEnabled(canBuy);
	if (UTextBlock* text = canBuy ? nullptr : Cast<UTextBlock>(button->GetChildAt(0)))
	{
		text->SetColorAndOpacity(FSlateColor(GolfUI::Ink()));
	}
	button->OnClicked.AddDynamic(this, &UClubhouseCard::HandleClicked);
	column->AddChildToVerticalBox(button)->SetHorizontalAlignment(HAlign_Left);
	return row;
}

void UClubhouseCard::HandleClicked()
{
	if (book && room)
	{
		book->OpenRoom(room);
	}
	else if (book && furniture)
	{
		book->BuyFurniture(furniture);
	}
}

// ---------------------------------------------------------------- Book

TSharedRef<SWidget> UClubhousePanel::RebuildWidget()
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

		// Named Card so the panel manager pops it in like the others.
		UBorder* frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Card"));
		frame->SetBrush(GolfUI::Box(TEXT("UI_Card"), FVector2D(230.0, 230.0), FMargin(0.29f)));
		frame->SetPadding(FMargin(80.0f, 60.0f, 80.0f, 78.0f));
		UCanvasPanelSlot* frameSlot = canvas->AddChildToCanvas(frame);
		frameSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		frameSlot->SetAlignment(FVector2D(0.5, 0.5));
		frameSlot->SetSize(FVector2D(1240.0, 940.0));

		UVerticalBox* column = WidgetTree->ConstructWidget<UVerticalBox>();
		frame->AddChild(column);
		column->AddChildToVerticalBox(GolfUI::Text(WidgetTree, NSLOCTEXT("Clubhouse", "Title", "Clubhouse"), 40, GolfUI::EFace::Place, GolfUI::Terracotta()))->SetHorizontalAlignment(HAlign_Center);
		cashText = GolfUI::Text(WidgetTree, FText::GetEmpty(), 22, GolfUI::EFace::Number, GolfUI::Leaf());
		column->AddChildToVerticalBox(cashText)->SetHorizontalAlignment(HAlign_Center);
		summary = GolfUI::Text(WidgetTree, FText::GetEmpty(), 16, false, GolfUI::SoftInk());
		UVerticalBoxSlot* summarySlot = column->AddChildToVerticalBox(summary);
		summarySlot->SetHorizontalAlignment(HAlign_Center);
		summarySlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 10.0f));

		roomRow = WidgetTree->ConstructWidget<UHorizontalBox>();
		column->AddChildToVerticalBox(roomRow);

		shelves = WidgetTree->ConstructWidget<UVerticalBox>();
		UScrollBox* scroll = WidgetTree->ConstructWidget<UScrollBox>();
		scroll->AddChild(shelves);
		UVerticalBoxSlot* scrollSlot = column->AddChildToVerticalBox(scroll);
		scrollSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		scrollSlot->SetPadding(FMargin(0.0f, 10.0f, 0.0f, 0.0f));

		UHorizontalBox* buttons = WidgetTree->ConstructWidget<UHorizontalBox>();
		arrangeButton = GolfUI::Button(WidgetTree, NSLOCTEXT("Clubhouse", "Arrange", "Move or sell furniture"), TEXT("Cream"), 18);
		arrangeButton->OnClicked.AddDynamic(this, &UClubhousePanel::HandleArrange);
		buttons->AddChildToHorizontalBox(arrangeButton)->SetPadding(FMargin(0.0f, 0.0f, 14.0f, 0.0f));
		UButton* close = GolfUI::Button(WidgetTree, NSLOCTEXT("Clubhouse", "Close", "Close"), TEXT("Orange"), 20);
		close->OnClicked.AddDynamic(this, &UClubhousePanel::HandleClose);
		buttons->AddChildToHorizontalBox(close);
		UVerticalBoxSlot* buttonsSlot = column->AddChildToVerticalBox(buttons);
		buttonsSlot->SetHorizontalAlignment(HAlign_Center);
		buttonsSlot->SetPadding(FMargin(0.0f, 12.0f, 0.0f, 0.0f));
	}
	return Super::RebuildWidget();
}

void UClubhousePanel::NativeConstruct()
{
	Super::NativeConstruct();
	Refresh();
}

void UClubhousePanel::Refresh()
{
	const UClubhouseSystem* clubhouse = GetClubhouseSystem();
	const UCourseManager* course = GetCourseManager();
	const UClubhouseDecorSubsystem* decor = GetWorld() ? GetWorld()->GetSubsystem<UClubhouseDecorSubsystem>() : nullptr;
	if (!clubhouse || !course || !roomRow || !shelves)
	{
		return;
	}

	cashText->SetText(GolfUI::Dollars(course->GetPlayerCash()));
	roomRow->ClearChildren();
	int32 openRooms = 0;
	int32 placedCount = 0;
	for (const TObjectPtr<URoomData>& room : clubhouse->allRooms)
	{
		if (room)
		{
			openRooms += clubhouse->IsRoomBuilt(room->roomID) ? 1 : 0;
			placedCount += clubhouse->GetItemsInRoom(room->roomID).Num();
			UClubhouseCard* card = CreateWidget<UClubhouseCard>(this, UClubhouseCard::StaticClass());
			card->SetupRoom(this, room);
			UHorizontalBoxSlot* cardSlot = roomRow->AddChildToHorizontalBox(card);
			cardSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			cardSlot->SetPadding(FMargin(5.0f, 0.0f));
		}
	}

	const int32 percent = FMath::RoundToInt(100.0f * FMath::Min(clubhouse->GetComfort(), UClubhouseSystem::comfortForFullEffect) / UClubhouseSystem::comfortForFullEffect);
	summary->SetText(openRooms > 0
		? FText::Format(NSLOCTEXT("Clubhouse", "Summary", "Comfort {0}%.  Every 10 guests spend about {1} here a day."), percent, GolfUI::Dollars(clubhouse->GetDailyIncome(10)))
		: NSLOCTEXT("Clubhouse", "Intro", "Give your golfers somewhere to eat and they'll spend money here too."));

	// Furniture, two to a row. It is placed by hand, so the player has to be in there.
	shelves->ClearChildren();
	const bool isInside = decor && decor->IsPlayerInOpenRoom();
	const UWidget* page = GetWidgetFromName(TEXT("Card"));
	if (UCanvasPanelSlot* pageSlot = page ? Cast<UCanvasPanelSlot>(page->Slot) : nullptr)
	{
		pageSlot->SetSize(FVector2D(1240.0, isInside ? 960.0 : 560.0));   // a short page when there is nothing to shop for
	}
	arrangeButton->SetVisibility(isInside && placedCount > 0 ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (!isInside)
	{
		if (openRooms > 0)
		{
			shelves->AddChildToVerticalBox(GolfUI::Text(WidgetTree, NSLOCTEXT("Clubhouse", "GoInside", "Go in and use the catalogue stand to pick furniture."), 18))->SetHorizontalAlignment(HAlign_Center);
		}
		return;
	}
	const UGolfSettings* settings = GetDefault<UGolfSettings>();
	const UGolfDataRegistry* registry = settings ? settings->dataRegistry.LoadSynchronous() : nullptr;
	UHorizontalBox* shelf = nullptr;
	int32 count = 0;
	for (UFurnitureItemData* item : registry ? registry->furniture : TArray<TObjectPtr<UFurnitureItemData>>())
	{
		if (!item)
		{
			continue;
		}
		if (count++ % 2 == 0)
		{
			shelf = WidgetTree->ConstructWidget<UHorizontalBox>();
			shelves->AddChildToVerticalBox(shelf)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
		}
		UClubhouseCard* card = CreateWidget<UClubhouseCard>(this, UClubhouseCard::StaticClass());
		card->SetupFurniture(this, item);
		UHorizontalBoxSlot* cardSlot = shelf->AddChildToHorizontalBox(card);
		cardSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		cardSlot->SetPadding(FMargin(5.0f, 0.0f));
	}
	if (shelf && count % 2 == 1)
	{
		// Keeps a lone last card at half width.
		USizeBox* gap = WidgetTree->ConstructWidget<USizeBox>();
		shelf->AddChildToHorizontalBox(gap)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
}

void UClubhousePanel::OpenRoom(URoomData* chosen)
{
	UClubhouseSystem* clubhouse = GetClubhouseSystem();
	if (!clubhouse || !chosen)
	{
		return;
	}
	if (!clubhouse->CanUnlock(chosen->roomID))
	{
		clubhouse->UpgradeClubhouseTier(UClubhouseSystem::renovationCost);
		Refresh();
	}
	else if (clubhouse->BuildRoom(chosen->roomID))
	{
		ClosePanel();   // so the door and the banner are seen
	}
}

void UClubhousePanel::BuyFurniture(UFurnitureItemData* chosen)
{
	UClubhouseDecorSubsystem* decor = GetWorld() ? GetWorld()->GetSubsystem<UClubhouseDecorSubsystem>() : nullptr;
	ClosePanel();
	if (decor && chosen)
	{
		decor->StartPlacing(chosen);
	}
}

void UClubhousePanel::HandleArrange()
{
	UClubhouseDecorSubsystem* decor = GetWorld() ? GetWorld()->GetSubsystem<UClubhouseDecorSubsystem>() : nullptr;
	ClosePanel();
	if (decor)
	{
		decor->StartArranging();
	}
}

void UClubhousePanel::HandleClose()
{
	ClosePanel();
}
