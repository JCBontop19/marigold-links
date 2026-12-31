// StaffBoardPanel.cpp

#include "UI/StaffBoardPanel.h"
#include "Systems/CourseManager.h"
#include "Systems/GolfAudioSubsystem.h"
#include "Systems/PeopleSystem.h"
#include "Systems/StaffSystem.h"
#include "UI/ManagerPanel.h"
#include "World/ManagerView.h"
#include "Materials/MaterialInterface.h"
#include "Engine/GameInstance.h"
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
#include "Components/ProgressBar.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "UI/GolfUIStyle.h"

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
		UBorder* card = WidgetTree->ConstructWidget<UBorder>();
		card->SetBrush(GolfUI::Box(TEXT("UI_Row"), FVector2D(64.0, 64.0), FMargin(0.25f)));
		card->SetPadding(FMargin(20.0f, 10.0f));
		WidgetTree->RootWidget = card;
		UVerticalBox* lines = WidgetTree->ConstructWidget<UVerticalBox>();
		card->AddChild(lines);
		UHorizontalBox* row = WidgetTree->ConstructWidget<UHorizontalBox>();
		lines->AddChildToVerticalBox(row);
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

		// A photograph of whoever is walking around out there.
		UImage* portrait = GolfUI::Image(WidgetTree, TEXT("Ico_PersonA"), 72.0f);
		if (UMaterialInterface* photo = AManagerView::GetPortrait(GetWorld(), staff->staffName.ToString()))
		{
			portrait->SetBrushFromMaterial(photo);
			portrait->SetDesiredSizeOverride(FVector2D(72.0, 72.0));
		}
		add(portrait, false);
		UVerticalBox* about = WidgetTree->ConstructWidget<UVerticalBox>();
		add(about, true);
		// People sign the board themselves.
		UTextBlock* signature = GolfUI::Text(WidgetTree, FText::FromString(staff->staffName.ToString()), 23);
		signature->SetFont(GolfUI::Handwriting(staff->staffName.ToString(), 23));
		about->AddChildToVerticalBox(signature);

		const FText job = UStaffSystem::GetRoleName(staff->role);
		auto percent = [](float value) { return FMath::RoundToInt(value * 100.0f); };
		if (const FStaffState* state = isHired ? system->FindStaffState(staff) : nullptr)
		{
			about->AddChildToVerticalBox(GolfUI::Text(WidgetTree, FText::Format(NSLOCTEXT("Staff", "Hired", "{0}.  Skill {1}%.  ${2} a day"),
				job, percent(state->skill), state->wage), 14, false, GolfUI::SoftInk()));

			UVerticalBox* mood = WidgetTree->ConstructWidget<UVerticalBox>();
			mood->AddChildToVerticalBox(GolfUI::Text(WidgetTree, FText::Format(NSLOCTEXT("Staff", "Morale", "Morale {0}%"),
				FMath::RoundToInt(state->morale * 100.0f)), 14, false, GolfUI::SoftInk()));
			USizeBox* barSize = WidgetTree->ConstructWidget<USizeBox>();
			barSize->SetWidthOverride(120.0f);
			barSize->SetHeightOverride(12.0f);
			UProgressBar* bar = WidgetTree->ConstructWidget<UProgressBar>();
			FProgressBarStyle barStyle;
			barStyle.BackgroundImage = GolfUI::Box(TEXT("UI_Round"), FVector2D(12.0, 12.0), FMargin(0.4f));
			barStyle.BackgroundImage.TintColor = FSlateColor(GolfUI::Hex(TEXT("D9C08A")));
			barStyle.FillImage = GolfUI::Box(TEXT("UI_Round"), FVector2D(12.0, 12.0), FMargin(0.4f));
			bar->SetWidgetStyle(barStyle);
			bar->SetPercent(state->morale);
			bar->SetFillColorAndOpacity(state->morale >= 0.6f ? GolfUI::Hex(TEXT("7FB548")) : state->morale >= 0.3f ? GolfUI::Hex(TEXT("F59A22")) : GolfUI::Hex(TEXT("C4452A")));
			barSize->AddChild(bar);
			mood->AddChildToVerticalBox(barSize);
			add(mood, false);

			if (staff->role == EStaffRole::Groundskeeper)
			{
				UButton* previous = GolfUI::Button(WidgetTree, FText::FromString(TEXT("<")), TEXT("Cream"));
				previous->OnClicked.AddDynamic(this, &UStaffBoardRow::HandlePrevious);
				add(previous, false);
				USizeBox* holeSize = WidgetTree->ConstructWidget<USizeBox>();
				holeSize->SetWidthOverride(74.0f);
				UTextBlock* holeText = GolfUI::Text(WidgetTree, state->assignedHoleNumber >= 1
					? FText::Format(NSLOCTEXT("Staff", "OnHole", "Hole {0}"), state->assignedHoleNumber)
					: NSLOCTEXT("Staff", "NoHole", "No hole"), 17);
				holeText->SetJustification(ETextJustify::Center);
				holeSize->AddChild(holeText);
				add(holeSize, false);
				UButton* next = GolfUI::Button(WidgetTree, FText::FromString(TEXT(">")), TEXT("Cream"));
				next->OnClicked.AddDynamic(this, &UStaffBoardRow::HandleNext);
				add(next, false);
			}
			UButton* dayOff = GolfUI::Button(WidgetTree, state->isOffToday ? NSLOCTEXT("Staff", "OffToday", "Off today") : NSLOCTEXT("Staff", "GiveDayOff", "Day off"),
				state->isOffToday ? TEXT("Green") : TEXT("Cream"));
			dayOff->OnClicked.AddDynamic(this, &UStaffBoardRow::HandleDayOff);
			add(dayOff, false);

			UButton* letGo = GolfUI::Button(WidgetTree, NSLOCTEXT("Staff", "LetGo", "Let go"), TEXT("Red"));
			letGo->OnClicked.AddDynamic(this, &UStaffBoardRow::HandleAction);
			add(letGo, false);
			const UCourseManager* course = board->GetCourseManager();
			if (staff->role == EStaffRole::Groundskeeper && course && (state->hasGear || course->GetRestoredCount() >= UStaffSystem::gearRestored))
			{
				if (state->hasGear)
				{
					about->AddChildToVerticalBox(GolfUI::Text(WidgetTree, NSLOCTEXT("Staff", "HasMower", "Has a mower. Gets 40% more done"), 14, false, GolfUI::Leaf()));
				}
				else
				{
					UButton* gear = GolfUI::Button(WidgetTree, FText::Format(NSLOCTEXT("Staff", "BuyMower", "Buy a mower, 40% more work done  ${0}"), UStaffSystem::gearPrice), TEXT("Green"), 14);
					gear->SetIsEnabled(course->GetPlayerCash() >= UStaffSystem::gearPrice);
					gear->OnClicked.AddDynamic(this, &UStaffBoardRow::HandleGear);
					UVerticalBoxSlot* gearSlot = lines->AddChildToVerticalBox(gear);
					gearSlot->SetPadding(FMargin(66.0f, 2.0f, 0.0f, 2.0f));
					gearSlot->SetHorizontalAlignment(HAlign_Left);
				}
			}
			if (state->askWage > 0)
			{
				AddRaiseLine(lines, *state);
			}
		}
		else
		{
			about->AddChildToVerticalBox(GolfUI::Text(WidgetTree, FText::Format(NSLOCTEXT("Staff", "Passed", "{0}.  Skill {1}%.  ${2} a day"),
				job, percent(staff->skillLevel), staff->dailyWage), 14, false, GolfUI::SoftInk()));
			UButton* hire = GolfUI::Button(WidgetTree, FText::Format(NSLOCTEXT("Staff", "Hire", "Hire  ${0}"), staff->hireCost), TEXT("Green"));
			hire->OnClicked.AddDynamic(this, &UStaffBoardRow::HandleAction);
			const UCourseManager* course = board->GetCourseManager();
			hire->SetIsEnabled(course && course->GetPlayerCash() >= staff->hireCost);
			add(hire, false);
		}
	}
	return Super::RebuildWidget();
}

// Old skill and pay against new, and the two answers.
void UStaffBoardRow::AddRaiseLine(UVerticalBox* lines, const FStaffState& state)
{
	UHorizontalBox* row = WidgetTree->ConstructWidget<UHorizontalBox>();
	lines->AddChildToVerticalBox(row)->SetPadding(FMargin(66.0f, 4.0f, 0.0f, 2.0f));
	UVerticalBox* words = WidgetTree->ConstructWidget<UVerticalBox>();
	UHorizontalBoxSlot* wordsSlot = row->AddChildToHorizontalBox(words);
	wordsSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	wordsSlot->SetVerticalAlignment(VAlign_Center);
	words->AddChildToVerticalBox(GolfUI::Text(WidgetTree, NSLOCTEXT("Staff", "Asks", "Asks for a raise"), 18, true, GolfUI::Terracotta()));
	words->AddChildToVerticalBox(GolfUI::Text(WidgetTree, FText::Format(
		NSLOCTEXT("Staff", "Raise", "Was: skill {0}%, ${1} a day.  Now: skill {2}%, asks ${3} a day.\n{4}% chance to quit if you say no"),
		FMath::RoundToInt(state.skillAtRaise * 100.0f), state.wage, FMath::RoundToInt(state.skill * 100.0f), state.askWage,
		FMath::RoundToInt(UStaffSystem::GetLeaveChance(state) * 100.0f)), 14, false));

	UButton* allow = GolfUI::Button(WidgetTree, NSLOCTEXT("Staff", "Allow", "Give raise"), TEXT("Green"));
	allow->OnClicked.AddDynamic(this, &UStaffBoardRow::HandleAllow);
	row->AddChildToHorizontalBox(allow)->SetPadding(FMargin(6.0f, 0.0f));
	UButton* deny = GolfUI::Button(WidgetTree, NSLOCTEXT("Staff", "Deny", "Say no"), TEXT("Cream"));
	deny->OnClicked.AddDynamic(this, &UStaffBoardRow::HandleDeny);
	row->AddChildToHorizontalBox(deny);
}

void UStaffBoardRow::HandleAllow() { AnswerRaise(true); }
void UStaffBoardRow::HandleDeny() { AnswerRaise(false); }

void UStaffBoardRow::AnswerRaise(bool isAllowed)
{
	if (UStaffSystem* system = board ? board->GetStaffSystem() : nullptr)
	{
		bool hasLeft = false;
		system->AnswerRaise(staff, isAllowed, hasLeft);
		board->Refresh(hasLeft ? FText::Format(NSLOCTEXT("Staff", "Quit", "{0} has quit"), staff->staffName) : FText::GetEmpty());
	}
}

void UStaffBoardRow::HandleDayOff()
{
	UStaffSystem* system = board ? board->GetStaffSystem() : nullptr;
	const FStaffState* state = system ? system->FindStaffState(staff) : nullptr;
	if (state)
	{
		system->SetDayOff(staff, !state->isOffToday);
		board->Refresh();
	}
}

void UStaffBoardRow::HandleGear()
{
	UStaffSystem* system = board ? board->GetStaffSystem() : nullptr;
	if (system && system->BuyGear(staff))
	{
		UGolfAudioSubsystem::Play(this, TEXT("place_furniture"), 0.6f);
		board->Refresh();
	}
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

		UBorder* dim = WidgetTree->ConstructWidget<UBorder>();
		dim->SetBrushColor(FLinearColor(0.02f, 0.03f, 0.01f, 0.55f));
		UCanvasPanelSlot* dimSlot = canvas->AddChildToCanvas(dim);
		dimSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		dimSlot->SetOffsets(FMargin(0.0f));

		// Named Card so the panel manager pops it in like the others.
		UBorder* frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Card"));
		frame->SetBrush(GolfUI::Box(TEXT("UI_Card"), FVector2D(230.0, 230.0), FMargin(0.29f)));
		frame->SetPadding(FMargin(84.0f, 64.0f, 84.0f, 82.0f));
		UCanvasPanelSlot* frameSlot = canvas->AddChildToCanvas(frame);
		frameSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		frameSlot->SetAlignment(FVector2D(0.5, 0.5));
		frameSlot->SetSize(FVector2D(1280.0, 900.0));

		UVerticalBox* column = WidgetTree->ConstructWidget<UVerticalBox>();
		frame->AddChild(column);
		column->AddChildToVerticalBox(GolfUI::Text(WidgetTree, NSLOCTEXT("Staff", "Title", "Staff Board"), 40, true, GolfUI::Terracotta()))->SetHorizontalAlignment(HAlign_Center);
		summary = GolfUI::Text(WidgetTree, FText::GetEmpty(), 17, false, GolfUI::SoftInk());
		UVerticalBoxSlot* summarySlot = column->AddChildToVerticalBox(summary);
		summarySlot->SetPadding(FMargin(0.0f, 2.0f, 0.0f, 12.0f));
		summarySlot->SetHorizontalAlignment(HAlign_Center);

		uniforms = WidgetTree->ConstructWidget<UHorizontalBox>();
		UVerticalBoxSlot* uniformSlot = column->AddChildToVerticalBox(uniforms);
		uniformSlot->SetHorizontalAlignment(HAlign_Center);
		uniformSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 10.0f));

		list = WidgetTree->ConstructWidget<UVerticalBox>();
		UScrollBox* scroll = WidgetTree->ConstructWidget<UScrollBox>();
		scroll->AddChild(list);
		column->AddChildToVerticalBox(scroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

		UButton* close = GolfUI::Button(WidgetTree, NSLOCTEXT("Staff", "Close", "Close"), TEXT("Orange"), 20);
		close->OnClicked.AddDynamic(this, &UStaffBoardPanel::HandleClose);
		UVerticalBoxSlot* closeSlot = column->AddChildToVerticalBox(close);
		closeSlot->SetHorizontalAlignment(HAlign_Center);
		closeSlot->SetPadding(FMargin(0.0f, 12.0f, 0.0f, 0.0f));
	}
	return Super::RebuildWidget();
}

void UStaffBoardPanel::NativeConstruct()
{
	Super::NativeConstruct();
	Refresh();
	RefreshUniforms();
}

void UStaffBoardPanel::RefreshUniforms()
{
	UPeopleSystem* people = GetGameInstance() ? GetGameInstance()->GetSubsystem<UPeopleSystem>() : nullptr;
	if (!uniforms || !people)
	{
		return;
	}
	uniforms->ClearChildren();
	UHorizontalBoxSlot* labelSlot = uniforms->AddChildToHorizontalBox(GolfUI::Text(WidgetTree, NSLOCTEXT("Staff", "Uniforms", "Uniforms"), 19));
	labelSlot->SetVerticalAlignment(VAlign_Center);
	labelSlot->SetPadding(FMargin(0.0f, 0.0f, 14.0f, 0.0f));
	for (int32 i = 0; i < UPeopleSystem::clothCount; ++i)
	{
		ULookButton* pot = CreateWidget<ULookButton>(this, ULookButton::StaticClass());
		pot->SetupColor(UPeopleSystem::GetClothColor(i), UPeopleSystem::GetClothName(i), i == people->GetCrewColor(), 42.0f, [this, people, i]()
		{
			people->SetCrewColor(i);
			RefreshUniforms();
			Refresh();   // new photographs
		});
		uniforms->AddChildToHorizontalBox(pot)->SetPadding(FMargin(1.0f, 0.0f));
	}
}

void UStaffBoardPanel::HandleClose()
{
	ClosePanel();
}

void UStaffBoardPanel::Refresh(const FText& message)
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
			list->AddChildToVerticalBox(row)->SetPadding(FMargin(0.0f, 4.0f));
		}
	};

	for (const FStaffState& state : system->roster)
	{
		addRow(state.staffData, true);
	}
	if (system->rejectedApplicants.Num() > 0)
	{
		list->AddChildToVerticalBox(GolfUI::Text(WidgetTree, NSLOCTEXT("Staff", "PassedOver", "Still looking for work"), 23, true))
			->SetPadding(FMargin(0.0f, 14.0f, 0.0f, 4.0f));
		for (const TObjectPtr<UStaffData>& staff : system->rejectedApplicants)
		{
			addRow(staff, false);
		}
	}

	summary->SetText(!message.IsEmpty() ? message : system->roster.Num() > 0
		? FText::Format(NSLOCTEXT("Staff", "Summary", "{0} on staff, ${1} a day in wages"), system->roster.Num(), system->GetTotalWages())
		: NSLOCTEXT("Staff", "Nobody", "Nobody works here yet. Check the applications desk."));
}
