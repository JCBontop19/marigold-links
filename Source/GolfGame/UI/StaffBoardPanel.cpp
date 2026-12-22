// StaffBoardPanel.cpp

#include "UI/StaffBoardPanel.h"
#include "Systems/CourseManager.h"
#include "Systems/StaffSystem.h"
#include "Data/GolfData.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

namespace
{
	const FLinearColor ink(0.05f, 0.09f, 0.06f);

	UTextBlock* MakeText(UWidgetTree* tree, const FText& text, int32 size)
	{
		UTextBlock* block = tree->ConstructWidget<UTextBlock>();
		block->SetText(text);
		FSlateFontInfo font = block->GetFont();
		font.Size = size;
		block->SetFont(font);
		block->SetColorAndOpacity(FSlateColor(ink));
		return block;
	}

	UButton* MakeButton(UWidgetTree* tree, const FText& text)
	{
		UButton* button = tree->ConstructWidget<UButton>();
		button->AddChild(MakeText(tree, text, 16));
		return button;
	}
}

// ---------------------------------------------------------------- Row

void UStaffBoardRow::Setup(UStaffBoardPanel* inBoard, UStaffData* inStaff, bool inIsHired)
{
	board = inBoard;
	staff = inStaff;
	isHired = inIsHired;
}

TSharedRef<SWidget> UStaffBoardRow::RebuildWidget()
{
	const UStaffSystem* system = board ? board->GetStaffSystem() : nullptr;
	if (WidgetTree && !WidgetTree->RootWidget && staff && system)
	{
		UHorizontalBox* row = WidgetTree->ConstructWidget<UHorizontalBox>();
		WidgetTree->RootWidget = row;
		auto add = [row](UWidget* child, bool fill)
		{
			UHorizontalBoxSlot* boxSlot = row->AddChildToHorizontalBox(child);
			boxSlot->SetPadding(FMargin(6.0f, 4.0f));
			boxSlot->SetVerticalAlignment(VAlign_Center);
			if (fill)
			{
				boxSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			}
		};

		const int32 skill = FMath::RoundToInt(staff->skillLevel * 100.0f);
		if (const FStaffState* state = isHired ? system->FindStaffState(staff) : nullptr)
		{
			add(MakeText(WidgetTree, FText::Format(NSLOCTEXT("Staff", "Hired", "{0}   Skill {1}%   Morale {2}%   ${3} a day"),
				staff->staffName, skill, FMath::RoundToInt(state->morale * 100.0f), staff->dailyWage), 16), true);

			UButton* previous = MakeButton(WidgetTree, FText::FromString(TEXT("<")));
			previous->OnClicked.AddDynamic(this, &UStaffBoardRow::HandlePrevious);
			add(previous, false);
			add(MakeText(WidgetTree, state->assignedHoleNumber >= 1
				? FText::Format(NSLOCTEXT("Staff", "OnHole", "Hole {0}"), state->assignedHoleNumber)
				: NSLOCTEXT("Staff", "NoHole", "No hole"), 16), false);
			UButton* next = MakeButton(WidgetTree, FText::FromString(TEXT(">")));
			next->OnClicked.AddDynamic(this, &UStaffBoardRow::HandleNext);
			add(next, false);

			UButton* letGo = MakeButton(WidgetTree, NSLOCTEXT("Staff", "LetGo", "Let go"));
			letGo->OnClicked.AddDynamic(this, &UStaffBoardRow::HandleAction);
			add(letGo, false);
		}
		else
		{
			add(MakeText(WidgetTree, FText::Format(NSLOCTEXT("Staff", "Passed", "{0}   Skill {1}%   ${2} a day"),
				staff->staffName, skill, staff->dailyWage), 16), true);
			UButton* hire = MakeButton(WidgetTree, FText::Format(NSLOCTEXT("Staff", "Hire", "Hire (${0})"), staff->hireCost));
			hire->OnClicked.AddDynamic(this, &UStaffBoardRow::HandleAction);
			const UCourseManager* course = board->GetCourseManager();
			hire->SetIsEnabled(course && course->GetPlayerCash() >= staff->hireCost);
			add(hire, false);
		}
	}
	return Super::RebuildWidget();
}

void UStaffBoardRow::HandlePrevious() { CycleHole(-1); }
void UStaffBoardRow::HandleNext() { CycleHole(1); }

void UStaffBoardRow::CycleHole(int32 step)
{
	UStaffSystem* system = board ? board->GetStaffSystem() : nullptr;
	const UCourseManager* course = board ? board->GetCourseManager() : nullptr;
	const FStaffState* state = system ? system->FindStaffState(staff) : nullptr;
	if (!state || !course)
	{
		return;
	}

	TArray<int32> choices = { -1 };
	for (const int32 holeNumber : course->GetUnlockedHoleNumbers())
	{
		const UHoleData* hole = course->GetHoleData(holeNumber);
		if (hole && hole->countsForRevenue)
		{
			choices.Add(holeNumber);
		}
	}
	const int32 current = FMath::Max(0, choices.IndexOfByKey(state->assignedHoleNumber));
	system->AssignToHole(staff, choices[(current + step + choices.Num()) % choices.Num()]);
	board->Refresh();
}

void UStaffBoardRow::HandleAction()
{
	UStaffSystem* system = board ? board->GetStaffSystem() : nullptr;
	if (!system)
	{
		return;
	}
	if (isHired)
	{
		system->FireStaff(staff);
		system->RejectApplicant(staff);   // so they can be hired back
	}
	else
	{
		system->HireStaff(staff);
	}
	board->Refresh();
}

// ---------------------------------------------------------------- Board

TSharedRef<SWidget> UStaffBoardPanel::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
		WidgetTree->RootWidget = canvas;

		UBorder* frame = WidgetTree->ConstructWidget<UBorder>();
		frame->SetBrushColor(FLinearColor(0.93f, 0.88f, 0.75f, 0.97f));
		frame->SetPadding(FMargin(28.0f, 22.0f));
		UCanvasPanelSlot* frameSlot = canvas->AddChildToCanvas(frame);
		frameSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		frameSlot->SetAlignment(FVector2D(0.5, 0.5));
		frameSlot->SetSize(FVector2D(860.0, 620.0));

		UVerticalBox* column = WidgetTree->ConstructWidget<UVerticalBox>();
		frame->AddChild(column);
		column->AddChildToVerticalBox(MakeText(WidgetTree, NSLOCTEXT("Staff", "Title", "Staff Board"), 30));
		summary = MakeText(WidgetTree, FText::GetEmpty(), 16);
		column->AddChildToVerticalBox(summary)->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 12.0f));

		list = WidgetTree->ConstructWidget<UVerticalBox>();
		column->AddChildToVerticalBox(list)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		UButton* close = MakeButton(WidgetTree, NSLOCTEXT("Staff", "Close", "Close"));
		close->OnClicked.AddDynamic(this, &UStaffBoardPanel::HandleClose);
		column->AddChildToVerticalBox(close)->SetHorizontalAlignment(HAlign_Center);
	}
	return Super::RebuildWidget();
}

void UStaffBoardPanel::NativeConstruct()
{
	Super::NativeConstruct();
	Refresh();
}

void UStaffBoardPanel::HandleClose()
{
	ClosePanel();
}

void UStaffBoardPanel::Refresh()
{
	const UStaffSystem* system = GetStaffSystem();
	if (!list || !system)
	{
		return;
	}
	list->ClearChildren();

	auto addRow = [this](UStaffData* staff, bool isHired)
	{
		if (staff)
		{
			UStaffBoardRow* row = CreateWidget<UStaffBoardRow>(this, UStaffBoardRow::StaticClass());
			row->Setup(this, staff, isHired);
			list->AddChildToVerticalBox(row);
		}
	};

	for (const FStaffState& state : system->roster)
	{
		addRow(state.staffData, true);
	}
	if (system->rejectedApplicants.Num() > 0)
	{
		list->AddChildToVerticalBox(MakeText(WidgetTree, NSLOCTEXT("Staff", "PassedOver", "Still looking for work"), 20))
			->SetPadding(FMargin(0.0f, 14.0f, 0.0f, 4.0f));
		for (const TObjectPtr<UStaffData>& staff : system->rejectedApplicants)
		{
			addRow(staff, false);
		}
	}

	summary->SetText(system->roster.Num() > 0
		? FText::Format(NSLOCTEXT("Staff", "Summary", "{0} on staff, ${1} a day in wages"), system->roster.Num(), system->GetTotalWages())
		: NSLOCTEXT("Staff", "Nobody", "Nobody works here yet. Check the applications desk."));
}
