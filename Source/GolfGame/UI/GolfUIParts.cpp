// GolfUIParts.cpp

#include "UI/GolfUIParts.h"
#include "UI/GolfUIStyle.h"
#include "UI/PinButton.h"
#include "Data/GolfData.h"
#include "Systems/CourseManager.h"
#include "Systems/CourseJobsSystem.h"
#include "Systems/DayCycleSubsystem.h"
#include "Systems/GardenSystem.h"
#include "Systems/GuestSystem.h"
#include "Systems/HazardSystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ProgressBar.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"

void GolfUI::AddHoleRow(UWidgetTree* tree, UVerticalBox* list, const UGameInstance* gameInstance, int32 holeNumber)
{
	const UCourseManager* course = gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr;
	const UHoleData* hole = course ? course->GetHoleData(holeNumber) : nullptr;
	const UHazardSystem* hazards = gameInstance ? gameInstance->GetSubsystem<UHazardSystem>() : nullptr;
	const UGardenSystem* garden = gameInstance ? gameInstance->GetSubsystem<UGardenSystem>() : nullptr;
	if (!hole || !hazards || !garden)
	{
		return;
	}
	const bool isOpen = course->IsHoleUnlocked(holeNumber);
	const float fairway = course->GetCondition(holeNumber, EConditionStat::Fairway);
	const float green = course->GetCondition(holeNumber, EConditionStat::Green);
	const float condition = course->GetHoleCondition(holeNumber);
	const bool isRestored = course->IsRestored(holeNumber);

	TArray<FString> jobs;
	if (FMath::Min(fairway, green) < 0.7f)
	{
		jobs.Add(TEXT("Mow"));
	}
	if (hazards->NeedsRaking(holeNumber))
	{
		jobs.Add(TEXT("Rake"));
	}
	if (hazards->HasWater(holeNumber) && hazards->GetWaterCondition(holeNumber) < UHazardSystem::waterAttentionThreshold)
	{
		jobs.Add(TEXT("Pond"));
	}
	if (isOpen && !course->IsLandmarkReady(holeNumber))
	{
		const FString name(UCourseManager::GetLandmark(holeNumber)->name);
		jobs.Add(name.Left(1).ToUpper() + name.RightChop(1));
	}
	int32 weeds = 0;
	for (int32 slot = 0; slot < UGardenSystem::weedSlots; ++slot)
	{
		weeds += garden->HasWeed(holeNumber, slot) ? 1 : 0;
	}
	if (weeds > 0)
	{
		jobs.Add(weeds == 1 ? FString(TEXT("1 weed")) : FString::Printf(TEXT("%d weeds"), weeds));
	}
	const UCourseJobsSystem* small = gameInstance->GetSubsystem<UCourseJobsSystem>();
	const int32 smallJobs = small ? small->CountJobs(holeNumber) : 0;
	if (smallJobs > 0)
	{
		jobs.Add(smallJobs == 1 ? FString(TEXT("1 job")) : FString::Printf(TEXT("%d jobs"), smallJobs));
	}
	const FString note = !isOpen ? FString(TEXT("Not open yet")) : jobs.Num() > 0 ? FString::Join(jobs, TEXT(", ")) : FString(TEXT("Looking good"));
	const FString shown = isRestored ? TEXT("Restored.  ") + note : note;

	UBorder* card = tree->ConstructWidget<UBorder>();
	card->SetBrush(Box(TEXT("UI_Row"), FVector2D(64.0, 64.0), FMargin(0.25f)));
	card->SetPadding(FMargin(18.0f, 7.0f, 18.0f, 8.0f));
	card->SetRenderOpacity(isOpen ? 1.0f : 0.6f);
	list->AddChildToVerticalBox(card)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 4.0f));
	UHorizontalBox* row = tree->ConstructWidget<UHorizontalBox>();
	card->AddChild(row);
	USizeBox* numberBox = tree->ConstructWidget<USizeBox>();
	numberBox->SetWidthOverride(38.0f);
	numberBox->AddChild(Text(tree, FText::AsNumber(holeNumber), 27, EFace::Number, Terracotta()));
	row->AddChildToHorizontalBox(numberBox)->SetVerticalAlignment(VAlign_Center);
	UVerticalBox* words = tree->ConstructWidget<UVerticalBox>();
	UHorizontalBoxSlot* wordsSlot = row->AddChildToHorizontalBox(words);
	wordsSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	wordsSlot->SetVerticalAlignment(VAlign_Center);
	words->AddChildToVerticalBox(Text(tree, FText::FromString(course->GetHoleName(holeNumber)), 17, true));
	words->AddChildToVerticalBox(Text(tree, FText::FromString(shown), 13, false, isOpen && jobs.Num() > 0 ? Terracotta() : SoftInk()));
	if (!isOpen)
	{
		return;
	}
	UPinButton* pin = tree->ConstructWidget<UPinButton>();
	pin->Setup(tree, holeNumber);
	UHorizontalBoxSlot* pinSlot = row->AddChildToHorizontalBox(pin);
	pinSlot->SetVerticalAlignment(VAlign_Center);
	pinSlot->SetPadding(FMargin(0.0f, 0.0f, 10.0f, 0.0f));
	USizeBox* barBox = tree->ConstructWidget<USizeBox>();
	barBox->SetWidthOverride(110.0f);
	barBox->SetHeightOverride(14.0f);
	UProgressBar* bar = tree->ConstructWidget<UProgressBar>();
	FProgressBarStyle style;
	FSlateBrush back = Box(TEXT("UI_Round"), FVector2D(14.0, 14.0), FMargin(0.4f));
	back.TintColor = FSlateColor(Hex(TEXT("D9C08A")));
	FSlateBrush fill = Box(TEXT("UI_Round"), FVector2D(14.0, 14.0), FMargin(0.4f));
	style.SetBackgroundImage(back);
	style.SetFillImage(fill);
	bar->SetWidgetStyle(style);
	bar->SetPercent(condition);
	bar->SetFillColorAndOpacity(condition < 0.5f ? Terracotta() : condition < 0.75f ? Hex(TEXT("E08A1E")) : Leaf());
	barBox->AddChild(bar);
	row->AddChildToHorizontalBox(barBox)->SetVerticalAlignment(VAlign_Center);
}

UVerticalBox* GolfUI::Card(UWidgetTree* tree, const FVector2D& size, const FText& title, EFace face)
{
	UCanvasPanel* canvas = tree->ConstructWidget<UCanvasPanel>();
	tree->RootWidget = canvas;
	UBorder* dim = tree->ConstructWidget<UBorder>();
	dim->SetBrushColor(FLinearColor(0.02f, 0.03f, 0.01f, 0.55f));
	UCanvasPanelSlot* dimSlot = canvas->AddChildToCanvas(dim);
	dimSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
	dimSlot->SetOffsets(FMargin(0.0f));
	UBorder* frame = tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Card"));
	frame->SetBrush(Box(TEXT("UI_Card"), FVector2D(230.0, 230.0), FMargin(0.29f)));
	frame->SetPadding(FMargin(80.0f, 60.0f, 80.0f, 74.0f));
	UCanvasPanelSlot* frameSlot = canvas->AddChildToCanvas(frame);
	frameSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	frameSlot->SetAlignment(FVector2D(0.5, 0.5));
	frameSlot->SetSize(size);
	UVerticalBox* column = tree->ConstructWidget<UVerticalBox>();
	frame->AddChild(column);
	UVerticalBoxSlot* titleSlot = column->AddChildToVerticalBox(Text(tree, title, 38, face, Terracotta()));
	titleSlot->SetHorizontalAlignment(HAlign_Center);
	titleSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 14.0f));
	return column;
}

UEditableTextBox* GolfUI::TextBox(UWidgetTree* tree, const FText& hint)
{
	UEditableTextBox* box = tree->ConstructWidget<UEditableTextBox>();
	FEditableTextBoxStyle style = box->GetWidgetStyle();
	FSlateBrush back = GolfUI::Box(TEXT("UI_Round"), FVector2D(24.0, 24.0), FMargin(0.4f));
	back.TintColor = FSlateColor(Hex(TEXT("FFFAEC")));
	FSlateBrush focused = back;
	focused.TintColor = FSlateColor(FLinearColor::White);
	style.SetBackgroundImageNormal(back).SetBackgroundImageHovered(focused).SetBackgroundImageFocused(focused).SetBackgroundImageReadOnly(back);
	style.SetPadding(FMargin(16.0f, 9.0f));
	style.SetForegroundColor(FSlateColor(Ink())).SetFocusedForegroundColor(FSlateColor(Ink())).SetBackgroundColor(FSlateColor(FLinearColor::White));
	FTextBlockStyle textStyle = style.TextStyle;
	textStyle.SetFont(Font(18)).SetColorAndOpacity(FSlateColor(Ink()));
	style.SetTextStyle(textStyle);
	box->SetWidgetStyle(style);
	box->SetHintText(hint);
	return box;
}

UHorizontalBox* GolfUI::Stars(UWidgetTree* tree, int32 halfStars, float size)
{
	UHorizontalBox* row = tree->ConstructWidget<UHorizontalBox>();
	for (int32 i = 0; i < 5; ++i)
	{
		const int32 left = halfStars - i * 2;
		row->AddChildToHorizontalBox(Image(tree, left >= 2 ? TEXT("Ico_Star") : left == 1 ? TEXT("Ico_StarHalf") : TEXT("Ico_StarNone"), size))
			->SetPadding(FMargin(1.0f, 0.0f));
	}
	return row;
}

static UTextBlock* AddLine(UWidgetTree* tree, UVerticalBox* list, const FString& text, int32 size, const FLinearColor& color, float above)
{
	UTextBlock* block = GolfUI::Text(tree, FText::FromString(text), size, GolfUI::EFace::News, color);
	block->SetAutoWrapText(true);
	list->AddChildToVerticalBox(block)->SetPadding(FMargin(0.0f, above, 0.0f, 0.0f));
	return block;
}

void GolfUI::AddReportNotes(UWidgetTree* tree, const UGameInstance* gameInstance)
{
	UCanvasPanel* canvas = tree ? Cast<UCanvasPanel>(tree->RootWidget) : nullptr;
	const UDayCycleSubsystem* dayCycle = gameInstance ? gameInstance->GetSubsystem<UDayCycleSubsystem>() : nullptr;
	const UGuestSystem* guests = gameInstance ? gameInstance->GetSubsystem<UGuestSystem>() : nullptr;
	const UWidget* card = tree ? tree->FindWidget(TEXT("Card")) : nullptr;
	UCanvasPanelSlot* cardSlot = card ? Cast<UCanvasPanelSlot>(card->Slot) : nullptr;
	if (!canvas || !cardSlot || !dayCycle || !guests || tree->FindWidget(TEXT("NotesCard")))
	{
		return;
	}
	const FDayReport report = dayCycle->GetLastReport();
	if (report.day <= 0)
	{
		return;
	}

	constexpr float notesWidth = 500.0f;
	const FVector2D cardSize = cardSlot->GetSize();
	cardSlot->SetPosition(FVector2D(-(notesWidth + 14.0) * 0.5, cardSlot->GetPosition().Y));

	UBorder* frame = tree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("NotesCard"));
	frame->SetBrush(Box(TEXT("UI_Card"), FVector2D(230.0, 230.0), FMargin(0.29f)));
	frame->SetPadding(FMargin(78.0f, 60.0f, 72.0f, 72.0f));
	UCanvasPanelSlot* frameSlot = canvas->AddChildToCanvas(frame);
	frameSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	frameSlot->SetAlignment(FVector2D(0.5, 0.5));
	frameSlot->SetSize(FVector2D(notesWidth, cardSize.Y));
	frameSlot->SetPosition(FVector2D((cardSize.X + 14.0) * 0.5, cardSlot->GetPosition().Y));

	UVerticalBox* column = tree->ConstructWidget<UVerticalBox>();
	frame->AddChild(column);
	column->AddChildToVerticalBox(Stars(tree, guests->GetHalfStars(), 38.0f))->SetHorizontalAlignment(HAlign_Center);

	UScrollBox* scroll = tree->ConstructWidget<UScrollBox>();
	column->AddChildToVerticalBox(scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	UVerticalBox* list = tree->ConstructWidget<UVerticalBox>();
	scroll->AddChild(list);

	list->AddChildToVerticalBox(Text(tree, NSLOCTEXT("Report", "Said", "What golfers said"), 21, true, Terracotta()))->SetPadding(FMargin(0.0f, 10.0f, 0.0f, 0.0f));
	if (report.reviews.Num() == 0)
	{
		AddLine(tree, list, TEXT("Nobody left a review today"), 15, SoftInk(), 4.0f);
	}
	for (const FString& review : report.reviews)
	{
		TArray<FString> parts;   // stars, who, what
		review.ParseIntoArray(parts, TEXT("|"));
		if (parts.Num() == 3)
		{
			UHorizontalBox* head = tree->ConstructWidget<UHorizontalBox>();
			head->AddChildToHorizontalBox(Stars(tree, FCString::Atoi(*parts[0]) * 2, 17.0f))->SetVerticalAlignment(VAlign_Center);
			head->AddChildToHorizontalBox(Text(tree, FText::FromString(parts[1]), 14, EFace::NewsBold, SoftInk()))->SetPadding(FMargin(8.0f, 0.0f, 0.0f, 0.0f));
			list->AddChildToVerticalBox(head)->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f));
			FString who;   // "Dana, hole 4"
			parts[1].Split(TEXT(","), &who, nullptr);
			AddLine(tree, list, parts[2], 16, Ink(), 0.0f)->SetFont(Handwriting(who, 17));   // golfers fill in their own cards
		}
	}

	list->AddChildToVerticalBox(Text(tree, NSLOCTEXT("Report", "Books", "In the books"), 21, true, Terracotta()))->SetPadding(FMargin(0.0f, 16.0f, 0.0f, 0.0f));
	AddLine(tree, list, FString::Printf(TEXT("Water, power and seed: %s"), *Dollars(-report.runningCosts).ToString()), 16, Ink(), 4.0f);
	if (report.memberDues > 0)
	{
		AddLine(tree, list, FString::Printf(TEXT("Member dues: %s"), *Dollars(report.memberDues).ToString()), 16, Ink(), 2.0f);
	}
	if (report.rangeIncome > 0)
	{
		AddLine(tree, list, FString::Printf(TEXT("Driving range: %s"), *Dollars(report.rangeIncome).ToString()), 16, Ink(), 2.0f);
	}
	if (report.cartIncome > 0)
	{
		AddLine(tree, list, FString::Printf(TEXT("Cart rentals: %s"), *Dollars(report.cartIncome).ToString()), 16, Ink(), 2.0f);
	}
	if (report.snackIncome > 0)
	{
		AddLine(tree, list, FString::Printf(TEXT("Snack cart: %s"), *Dollars(report.snackIncome).ToString()), 16, Ink(), 2.0f);
	}
	if (report.snacksSold > 0)
	{
		AddLine(tree, list, FString::Printf(TEXT("Snacks you sold: %s (already paid)"), *Dollars(report.snacksSold).ToString()), 16, Ink(), 2.0f);
	}
	if (report.restoredBonus > 0)
	{
		AddLine(tree, list, FString::Printf(TEXT("Restoration grant: %s"), *Dollars(report.restoredBonus).ToString()), 16, Ink(), 2.0f);
	}
	if (report.tournamentPrize > 0)
	{
		AddLine(tree, list, FString::Printf(TEXT("Tournament prize: %s"), *Dollars(report.tournamentPrize).ToString()), 16, Ink(), 2.0f);
	}
	if (report.members > 0 || report.memberChange != 0)
	{
		AddLine(tree, list, FString::Printf(TEXT("Members: %d%s"), report.members,
			report.memberChange > 0 ? *FString::Printf(TEXT(" (%d joined)"), report.memberChange)
			: report.memberChange < 0 ? *FString::Printf(TEXT(" (%d left)"), -report.memberChange) : TEXT("")), 16, Ink(), 2.0f);
	}
	if (!guests->GetNightNote().IsEmpty())
	{
		AddLine(tree, list, guests->GetNightNote() + TEXT(" (paid this morning)"), 16, Ink(), 2.0f);
	}
	for (const FString& line : report.news)
	{
		AddLine(tree, list, line, 16, Leaf(), 6.0f);
	}
}
