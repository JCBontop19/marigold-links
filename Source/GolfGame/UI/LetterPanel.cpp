// LetterPanel.cpp

#include "UI/LetterPanel.h"
#include "UI/GolfUIParts.h"
#include "UI/GolfUIStyle.h"
#include "Systems/ExtrasSystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"

TSharedRef<SWidget> ULetterPanel::RebuildWidget()
{
	UExtrasSystem* extras = GetGameInstance() ? GetGameInstance()->GetSubsystem<UExtrasSystem>() : nullptr;
	if (WidgetTree && !WidgetTree->RootWidget && extras)
	{
		const UExtrasSystem::FLetter letter = extras->OpenLetter();
		UVerticalBox* column = GolfUI::Card(WidgetTree, FVector2D(820.0, 780.0), NSLOCTEXT("Mail", "Title", "In the mail"));
		USizeBox* room = WidgetTree->ConstructWidget<USizeBox>();
		room->SetMinDesiredHeight(400.0f);
		column->AddChildToVerticalBox(room)->SetPadding(FMargin(34.0f, 18.0f, 34.0f, 0.0f));
		UTextBlock* words = GolfUI::Text(WidgetTree, FText::FromString(letter.words), 26);
		words->SetFont(GolfUI::Handwriting(letter.from, 25));
		words->SetAutoWrapText(true);
		words->SetLineHeightPercentage(1.15f);
		room->AddChild(words);
		UTextBlock* from = GolfUI::Text(WidgetTree, FText::FromString(letter.from), 28);
		from->SetFont(GolfUI::Handwriting(letter.from, 30));
		UVerticalBoxSlot* fromSlot = column->AddChildToVerticalBox(from);
		fromSlot->SetHorizontalAlignment(HAlign_Right);
		fromSlot->SetPadding(FMargin(0.0f, 4.0f, 44.0f, 10.0f));

		TArray<FString> gifts;
		if (letter.cash > 0)
		{
			gifts.Add(GolfUI::Dollars(letter.cash).ToString());
		}
		if (letter.compost > 0)
		{
			gifts.Add(FString::Printf(TEXT("%d compost"), letter.compost));
		}
		if (letter.reputation > 0.0f)
		{
			gifts.Add(TEXT("a little more reputation"));
		}
		if (gifts.Num() > 0)
		{
			column->AddChildToVerticalBox(GolfUI::Text(WidgetTree, FText::FromString(TEXT("You got ") + FString::Join(gifts, TEXT(" and "))), 18, false, GolfUI::Leaf()))->SetHorizontalAlignment(HAlign_Center);
		}
		UButton* close = GolfUI::Button(WidgetTree, NSLOCTEXT("Mail", "Close", "Close"), TEXT("Orange"), 20);
		close->OnClicked.AddDynamic(this, &ULetterPanel::HandleClose);
		UVerticalBoxSlot* closeSlot = column->AddChildToVerticalBox(close);
		closeSlot->SetHorizontalAlignment(HAlign_Center);
		closeSlot->SetPadding(FMargin(0.0f, 12.0f, 0.0f, 0.0f));
	}
	return Super::RebuildWidget();
}

void ULetterPanel::HandleClose()
{
	ClosePanel();
}
