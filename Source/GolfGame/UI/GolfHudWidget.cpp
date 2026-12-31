#include "UI/GolfHudWidget.h"
#include "UI/GolfControls.h"
#include "UI/GolfUIManager.h"
#include "Systems/CourseManager.h"
#include "Systems/DayCycleSubsystem.h"
#include "Systems/GardenSystem.h"
#include "Systems/GoalSystem.h"
#include "Systems/HazardSystem.h"
#include "Interaction/InteractionComponent.h"
#include "UI/GolfUIStyle.h"
#include "UI/GolfPrefs.h"
#include "UI/CourseMapPanel.h"
#include "UI/CourseOfficePanel.h"
#include "UI/EndingPanel.h"
#include "Systems/MachineSystem.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Systems/ClubhouseSystem.h"
#include "Data/GolfData.h"
#include "World/ClubhouseDecorSubsystem.h"
#include "World/RideSubsystem.h"
#include "World/Leisure.h"
#include "World/WeatherSubsystem.h"
#include "World/CourseDecor.h"
#include "Systems/GuestSystem.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ProgressBar.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Containers/Ticker.h"
#include "GameFramework/Pawn.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"

static UDayCycleSubsystem* GetDayCycleFor(const UUserWidget* widget)
{
	UGameInstance* gameInstance = UGameplayStatics::GetGameInstance(widget);
	return gameInstance ? gameInstance->GetSubsystem<UDayCycleSubsystem>() : nullptr;
}

static UCourseManager* GetCourseFor(const UUserWidget* widget)
{
	UGameInstance* gameInstance = UGameplayStatics::GetGameInstance(widget);
	return gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr;
}

// Everything on the HUD that moves. One HUD exists at a time, so one of these is enough.
struct FFirstSteps
{
	bool hasMower = false;
	float mowed = 0.0f;      // seconds
	bool hasSeenMap = false;
	bool hasTidied = false;
	bool hasSeenOffice = false;
	bool AreAllDone() const { return hasMower && mowed > 6.0f && hasSeenMap && hasTidied && hasSeenOffice; }
	int32 Count() const { return hasMower + (mowed > 6.0f) + hasSeenMap + hasTidied + hasSeenOffice; }
};

struct FHudMotion
{
	FFirstSteps steps;
	int32 stepsShown = 0;
	int32 messy = -1;        // bunkers and ponds that needed care at the start
	FTSTicker::FDelegateHandle ticker;
	float banner = -1.0f;    // seconds since the banner appeared, below 0 = not showing
	float cashPop = -1.0f;   // same for the "+$50" that floats up beside the cash
	TArray<FString> restored;   // wait for the closing banner to finish
	int32 lastCash = 0;
	int32 lastMask = -1;
	int32 isDay = -1;
	int32 hudStyle = -1;     // the settings choice that is on screen now, -1 = put it on again
	TMap<FName, FLinearColor> plateColors;
};
static FHudMotion motion;

static void SetWidgetText(const UUserWidget* widget, const TCHAR* name, const FText& text)
{
	if (UTextBlock* block = Cast<UTextBlock>(widget->GetWidgetFromName(name)))
	{
		if (!block->GetText().EqualTo(text))
		{
			block->SetText(text);
		}
	}
}

static void ShowWidget(const UUserWidget* widget, const TCHAR* name, bool isShown)
{
	if (UWidget* child = widget->GetWidgetFromName(name))
	{
		const ESlateVisibility wanted = isShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
		if (child->GetVisibility() != wanted)
		{
			child->SetVisibility(wanted);
		}
	}
}

static void ShowBanner(const UUserWidget* widget, const FString& title, const FString& subtitle)
{
	SetWidgetText(widget, TEXT("BannerTitle"), FText::FromString(title));
	SetWidgetText(widget, TEXT("BannerSub"), FText::FromString(subtitle));
	motion.banner = 0.0f;
}

static void PaintPhasePill(const UUserWidget* widget)
{
	const UDayCycleSubsystem* dayCycle = GetDayCycleFor(widget);
	if (UBorder* pill = Cast<UBorder>(widget->GetWidgetFromName(TEXT("PhasePill"))))
	{
		const EDayPhase phase = dayCycle ? dayCycle->GetCurrentPhase() : EDayPhase::Close;
		pill->SetBrushColor(phase == EDayPhase::OpenHours ? GolfUI::Hex(TEXT("6FA53C"))
			: phase == EDayPhase::MorningPrep ? GolfUI::Hex(TEXT("E08A1E")) : GolfUI::Hex(TEXT("B9431F")));
	}
}

// Settings > On-screen info. Background keeps the plates, Transparent hides them, and Bordered hides
// them and puts a dark edge on the letters.
static void ApplyHudStyle(const UUserWidget* widget, int32 style)
{
	for (const TCHAR* name : { TEXT("HudPlate"), TEXT("GoalsCard"), TEXT("PromptPill"), TEXT("BannerSubPill") })
	{
		if (UBorder* plate = Cast<UBorder>(widget->GetWidgetFromName(name)))
		{
			const FLinearColor original = motion.plateColors.FindOrAdd(name, plate->GetBrushColor());
			plate->SetBrushColor(style == 0 ? original : FLinearColor(original.R, original.G, original.B, 0.0f));
		}
	}
	// These three sit on art of their own in every style.
	const TSet<FName> keep = { TEXT("PhaseText"), TEXT("KeyText"), TEXT("BannerTitle") };
	if (widget->WidgetTree)
	{
		widget->WidgetTree->ForEachWidget([&keep, style](UWidget* child)
		{
			UTextBlock* block = Cast<UTextBlock>(child);
			if (block && !keep.Contains(block->GetFName()))
			{
				GolfUI::Outline(block, style == 2 ? GolfUI::hudOutline : 0);
			}
		});
	}
}

// Runs every frame, also while the game is paused.
static bool TickHud(TWeakObjectPtr<UUserWidget> weakHud, float deltaTime)
{
	UUserWidget* hud = weakHud.Get();
	UWorld* world = hud ? hud->GetWorld() : nullptr;
	if (!world)
	{
		return false;
	}
	if (world->GetName() == TEXT("MainMenu"))
	{
		hud->SetVisibility(ESlateVisibility::Collapsed);
		return true;
	}

	// The course maps (office wall and hole panel) color in a hole once it is restored.
	if (const UCourseManager* course = GetCourseFor(hud))
	{
		int32 mask = 0;
		for (int32 holeNumber = 1; holeNumber <= 9; ++holeNumber)
		{
			if (course->IsRestored(holeNumber))
			{
				mask |= 1 << (holeNumber - 1);
			}
		}
		if (mask != motion.lastMask)
		{
			if (UMaterialParameterCollection* collection = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/MPC_Course.MPC_Course")))
			{
				UKismetMaterialLibrary::SetScalarParameterValue(world, collection, TEXT("HolesUnlocked"), static_cast<float>(mask));
				motion.lastMask = mask;
			}
		}
	}

	UGameInstance* gameInstance = world->GetGameInstance();
	UGolfUIManager* ui = gameInstance ? gameInstance->GetSubsystem<UGolfUIManager>() : nullptr;
	if (ui)
	{
		// The first morning ticks itself off.
		FFirstSteps& steps = motion.steps;
		const URideSubsystem* riding = world->GetSubsystem<URideSubsystem>();
		const UGardenSystem* garden = gameInstance->GetSubsystem<UGardenSystem>();
		const APlayerController* controller = UGameplayStatics::GetPlayerController(world, 0);
		steps.hasMower |= riding && UMachineSystem::IsMower(riding->GetMachineInUse());
		steps.mowed += steps.hasMower && riding && riding->GetMachineInUse() != EGolfMachine::None && controller && !world->IsPaused() && controller->IsInputKeyDown(EKeys::LeftMouseButton) ? deltaTime : 0.0f;
		const UHazardSystem* hazards = gameInstance->GetSubsystem<UHazardSystem>();
		motion.messy = motion.messy < 0 && hazards ? hazards->GetAttentionCount() : motion.messy;
		steps.hasTidied |= garden && (garden->GetCompost() > 0 || (hazards && hazards->GetAttentionCount() < motion.messy));
		const UUserWidget* open = ui->GetActivePanel();
		steps.hasSeenMap |= open && open->IsA<UCourseMapPanel>();
		steps.hasSeenOffice |= open && open->IsA<UCourseOfficePanel>();
		if (steps.Count() != motion.stepsShown)
		{
			motion.stepsShown = steps.Count();
			if (UGoalSystem* goals = gameInstance->GetSubsystem<UGoalSystem>())
			{
				goals->onGoalsChanged.Broadcast();   // draws the list again
			}
		}

		UGoalSystem* goals = gameInstance->GetSubsystem<UGoalSystem>();
		const UDayCycleSubsystem* cycle = GetDayCycleFor(hud);
		if (goals && goals->IsEndingReady() && !open && cycle && cycle->GetCurrentPhase() == EDayPhase::MorningPrep)
		{
			goals->TakeEnding();
			ui->ShowPanel(UEndingPanel::StaticClass(), nullptr);
			return true;
		}
	}

	if (!hud->IsVisible())
	{
		return true;   // a panel is open: hold every animation until it closes
	}

	if (motion.hudStyle != FGolfPrefs::Get().hudStyle)
	{
		motion.hudStyle = FGolfPrefs::Get().hudStyle;
		ApplyHudStyle(hud, motion.hudStyle);
	}

	// Sun, moon, and how much of the day has gone (5 AM to midnight).
	if (const UDayCycleSubsystem* dayCycle = GetDayCycleFor(hud))
	{
		const float minutes = dayCycle->GetCurrentTimeMinutes();
		if (UProgressBar* bar = Cast<UProgressBar>(hud->GetWidgetFromName(TEXT("DayBar"))))
		{
			bar->SetPercent(FMath::Clamp((minutes - UDayCycleSubsystem::dayStartMinutes) / (1440.0f - UDayCycleSubsystem::dayStartMinutes), 0.0f, 1.0f));
		}
		const int32 isDay = minutes >= 360.0f && minutes < UDayCycleSubsystem::closeStartMinutes ? 1 : 0;
		if (isDay != motion.isDay)
		{
			if (UImage* icon = Cast<UImage>(hud->GetWidgetFromName(TEXT("SkyIcon"))))
			{
				icon->SetBrush(GolfUI::Picture(isDay ? TEXT("Ico_Sun") : TEXT("Ico_Moon"), 48.0f));
				motion.isDay = isDay;
			}
		}
	}

	if (const UGameInstance* instance = UGameplayStatics::GetGameInstance(hud))
	{
		const UHazardSystem* hazards = instance->GetSubsystem<UHazardSystem>();
		ShowWidget(hud, TEXT("HazardRow"), hazards && hazards->GetAttentionCount() > 0);
	}

	// "Press E to rake" becomes an E key and "Rake". Anything else is a plain message.
	const APawn* pawn = hud->GetOwningPlayerPawn();
	const UInteractionComponent* interaction = pawn ? pawn->FindComponentByClass<UInteractionComponent>() : nullptr;
	FString prompt = interaction ? interaction->GetCurrentPrompt().ToString() : FString();
	if (const UClubhouseDecorSubsystem* decor = world->GetSubsystem<UClubhouseDecorSubsystem>())
	{
		// Holding furniture: its instructions replace whatever the player happens to look at.
		const FString decorPrompt = decor->GetHudPrompt(!prompt.IsEmpty()).ToString();
		prompt = decorPrompt.IsEmpty() ? prompt : decorPrompt;
	}
	if (const UCourseDecorSubsystem* garden = world->GetSubsystem<UCourseDecorSubsystem>())
	{
		const FString gardenPrompt = garden->GetHudPrompt().ToString();
		prompt = gardenPrompt.IsEmpty() ? prompt : gardenPrompt;
	}
	const FString fishing = AFishingDock::GetHudPrompt(world).ToString();
	prompt = fishing.IsEmpty() ? prompt : fishing;
	if (const URideSubsystem* ride = prompt.IsEmpty() ? world->GetSubsystem<URideSubsystem>() : nullptr)
	{
		prompt = ride->GetHudPrompt().ToString();
	}
	const UGolfControls* controls = UGolfControls::Get(hud);
	const bool canPress = prompt.RemoveFromStart(TEXT("Press E to "));
	if (canPress && controls)
	{
		SetWidgetText(hud, TEXT("KeyText"), FText::FromString(controls->GetKeyName(EKeys::E)));
	}
	else if (controls)
	{
		prompt = controls->Describe(prompt);
	}
	if (canPress && !prompt.IsEmpty())
	{
		prompt[0] = FChar::ToUpper(prompt[0]);
	}
	if (!prompt.IsEmpty())
	{
		SetWidgetText(hud, TEXT("PromptLabel"), FText::FromString(prompt));
		ShowWidget(hud, TEXT("KeyCap"), canPress);
	}
	ShowWidget(hud, TEXT("PromptPill"), !prompt.IsEmpty());

	// Banner: drops in with a small bounce, waits, then lifts away.
	const float bannerLength = 3.6f;
	ShowWidget(hud, TEXT("Banner"), motion.banner >= 0.0f);
	if (motion.banner >= 0.0f)
	{
		motion.banner += deltaTime;
		const float in = FMath::Clamp(motion.banner / 0.45f, 0.0f, 1.0f) - 1.0f;
		const float bounce = 1.0f + 2.7f * in * in * in + 1.7f * in * in;
		const float out = FMath::Clamp((bannerLength - motion.banner) / 0.35f, 0.0f, 1.0f);
		if (UWidget* banner = hud->GetWidgetFromName(TEXT("Banner")))
		{
			banner->SetRenderTranslation(FVector2D(0.0, -170.0 * (1.0 - bounce * out)));
			banner->SetRenderOpacity(FMath::Min(1.0f, motion.banner / 0.2f) * out);
		}
		if (motion.banner >= bannerLength)
		{
			motion.banner = -1.0f;
			FString title;
			FString subtitle;
			if (motion.restored.Num() > 0 && motion.restored[0].Split(TEXT("|"), &title, &subtitle))
			{
				motion.restored.RemoveAt(0);   // two holes in one day get a banner each
				ShowBanner(hud, title, subtitle);
			}
		}
	}

	ShowWidget(hud, TEXT("CashPop"), motion.cashPop >= 0.0f);
	if (motion.cashPop >= 0.0f)
	{
		motion.cashPop += deltaTime;
		const float t = FMath::Clamp(motion.cashPop / 1.6f, 0.0f, 1.0f);
		if (UWidget* pop = hud->GetWidgetFromName(TEXT("CashPop")))
		{
			pop->SetRenderTranslation(FVector2D(0.0, -34.0 * FMath::Sqrt(t)));
			pop->SetRenderOpacity(FMath::Clamp((1.0f - t) * 2.5f, 0.0f, 1.0f));
		}
		if (UWidget* cash = hud->GetWidgetFromName(TEXT("CashText")))
		{
			cash->SetRenderScale(FVector2D(1.0 + 0.18 * FMath::Max(0.0, 1.0 - motion.cashPop / 0.3)));
		}
		if (t >= 1.0f)
		{
			motion.cashPop = -1.0f;
		}
	}
	return true;
}

void UGolfHudWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (UGameInstance* gameInstance = UGameplayStatics::GetGameInstance(this))
	{
		if (UGolfUIManager* ui = gameInstance->GetSubsystem<UGolfUIManager>())
		{
			ui->RegisterHud(this);
		}
	}

	if (UDayCycleSubsystem* dayCycle = GetDayCycleFor(this))
	{
		dayCycle->onPhaseChanged.AddDynamic(this, &UGolfHudWidget::HandlePhaseChanged);
		dayCycle->onDayEnded.AddDynamic(this, &UGolfHudWidget::HandleDayEnded);
	}
	if (UCourseManager* course = GetCourseFor(this))
	{
		course->onCashChanged.AddDynamic(this, &UGolfHudWidget::HandleCashChanged);
		course->onHoleRestored.AddDynamic(this, &UGolfHudWidget::HandleHoleRestored);
	}

	BuildGoalsText();
	if (UGameInstance* gameInstance = UGameplayStatics::GetGameInstance(this))
	{
		if (UGoalSystem* goals = gameInstance->GetSubsystem<UGoalSystem>())
		{
			goals->onGoalsChanged.AddDynamic(this, &UGolfHudWidget::RefreshGoals);
		}
		if (UGardenSystem* garden = gameInstance->GetSubsystem<UGardenSystem>())
		{
			garden->onGardenChanged.AddDynamic(this, &UGolfHudWidget::HandleGardenChanged);
		}
		if (UClubhouseSystem* clubhouse = gameInstance->GetSubsystem<UClubhouseSystem>())
		{
			clubhouse->onRoomBuilt.AddDynamic(this, &UGolfHudWidget::HandleRoomBuilt);
		}
	}
	RefreshGoals();

	FTSTicker::RemoveTicker(motion.ticker);
	motion = FHudMotion();
	motion.lastCash = GetCourseFor(this) ? GetCourseFor(this)->GetPlayerCash() : 0;
	motion.ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
		[weakHud = TWeakObjectPtr<UUserWidget>(this)](float deltaTime) { return TickHud(weakHud, deltaTime); }));
	PaintPhasePill(this);

	OnStateChanged();
}

void UGolfHudWidget::BuildGoalsText()
{
	// The goals card is part of WBP_Hud now; RefreshGoals fills its GoalsList.
}

void UGolfHudWidget::RefreshGoals()
{
	const UGameInstance* gameInstance = UGameplayStatics::GetGameInstance(this);
	const UGoalSystem* goals = gameInstance ? gameInstance->GetSubsystem<UGoalSystem>() : nullptr;
	const UGardenSystem* garden = gameInstance ? gameInstance->GetSubsystem<UGardenSystem>() : nullptr;
	UVerticalBox* goalsList = Cast<UVerticalBox>(GetWidgetFromName(TEXT("GoalsList")));
	if (!goalsList || !goals || !garden)
	{
		return;
	}

	goalsList->ClearChildren();
	const TArray<FDailyGoal> today = goals->GetGoals();
	auto addTitle = [this, goalsList](const FText& title)
	{
		goalsList->AddChildToVerticalBox(GolfUI::Text(WidgetTree, title, 15, true, GolfUI::Gold()))->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f));
	};
	auto addRow = [this, goalsList](const FText& text, bool isDone)
	{
		UHorizontalBox* row = WidgetTree->ConstructWidget<UHorizontalBox>();
		UHorizontalBoxSlot* iconSlot = row->AddChildToHorizontalBox(GolfUI::Image(WidgetTree, isDone ? TEXT("Ico_Check") : TEXT("Ico_Box"), 24.0f));
		iconSlot->SetVerticalAlignment(VAlign_Top);
		iconSlot->SetPadding(FMargin(0.0f, 1.0f, 8.0f, 0.0f));

		UTextBlock* label = GolfUI::Text(WidgetTree, text, 15, GolfUI::EFace::ReadingBold, isDone ? GolfUI::Hex(TEXT("B7E57C")) : GolfUI::Cream());
		label->SetWrapTextAt(270.0f);
		row->AddChildToHorizontalBox(label)->SetVerticalAlignment(VAlign_Center);
		goalsList->AddChildToVerticalBox(row)->SetPadding(FMargin(0.0f, 3.0f));
	};
	const UDayCycleSubsystem* dayCycle = GetDayCycleFor(this);
	const bool isFirstDay = dayCycle && dayCycle->GetCurrentDay() == 1;
	if (isFirstDay && !motion.steps.AreAllDone())
	{
		// The first day shows the ropes instead of a list of goals.
		const auto keys = [controls = UGolfControls::Get(this)](const FText& step)
		{
			return controls ? FText::FromString(controls->Describe(step.ToString())) : step;
		};
		addTitle(NSLOCTEXT("Hud", "FirstDay", "Your first morning"));
		addRow(NSLOCTEXT("Hud", "Step1", "Fetch the push mower from the barn"), motion.steps.hasMower);
		addRow(keys(NSLOCTEXT("Hud", "Step2", "Hold left click to mow a fairway")), motion.steps.mowed > 6.0f);
		addRow(keys(NSLOCTEXT("Hud", "Step3", "Press M to see what every hole needs")), motion.steps.hasSeenMap);
		addRow(NSLOCTEXT("Hud", "Step4", "Pull a weed or rake a bunker"), motion.steps.hasTidied);
		addRow(NSLOCTEXT("Hud", "Step5", "Set your green fee in the course office"), motion.steps.hasSeenOffice);
	}
	else
	{
		for (const FDailyGoal& goal : today)
		{
			addRow(goals->GetGoalText(goal), goal.isComplete);
		}
		if (dayCycle && !isFirstDay)
		{
			for (const FDailyGoal& goal : goals->GetLongGoals())
			{
				const int32 left = goal.lastDay - dayCycle->GetCurrentDay();
				addTitle(FText::Format(goal.days == UGoalSystem::weekDays ? NSLOCTEXT("Hud", "Week", "This week ({0})") : NSLOCTEXT("Hud", "Season", "This season ({0})"),
					left > 0 ? FText::Format(NSLOCTEXT("Hud", "Left", "{0} {0}|plural(one=day,other=days) left"), left) : NSLOCTEXT("Hud", "LastDay", "last day")));
				addRow(goals->GetGoalText(goal), goal.isComplete);
			}
		}
	}
	ShowWidget(this, TEXT("CompostRow"), garden->GetCompost() > 0);
	SetWidgetText(this, TEXT("CompostText"), FText::FromString(FString::Printf(TEXT("Compost: %d"), garden->GetCompost())));
	ShowWidget(this, TEXT("GoalsCard"), today.Num() > 0 || garden->GetCompost() > 0);
	motion.hudStyle = -1;   // the rows are new text
}

void UGolfHudWidget::HandleGardenChanged(int32 holeNumber)
{
	RefreshGoals();
}

void UGolfHudWidget::NativeDestruct()
{
	if (UGameInstance* gameInstance = UGameplayStatics::GetGameInstance(this))
	{
		if (UGoalSystem* goals = gameInstance->GetSubsystem<UGoalSystem>())
		{
			goals->onGoalsChanged.RemoveDynamic(this, &UGolfHudWidget::RefreshGoals);
		}
		if (UGardenSystem* garden = gameInstance->GetSubsystem<UGardenSystem>())
		{
			garden->onGardenChanged.RemoveDynamic(this, &UGolfHudWidget::HandleGardenChanged);
		}
		if (UClubhouseSystem* clubhouse = gameInstance->GetSubsystem<UClubhouseSystem>())
		{
			clubhouse->onRoomBuilt.RemoveDynamic(this, &UGolfHudWidget::HandleRoomBuilt);
		}
	}
	if (UDayCycleSubsystem* dayCycle = GetDayCycleFor(this))
	{
		dayCycle->onPhaseChanged.RemoveDynamic(this, &UGolfHudWidget::HandlePhaseChanged);
		dayCycle->onDayEnded.RemoveDynamic(this, &UGolfHudWidget::HandleDayEnded);
	}
	if (UCourseManager* course = GetCourseFor(this))
	{
		course->onCashChanged.RemoveDynamic(this, &UGolfHudWidget::HandleCashChanged);
		course->onHoleRestored.RemoveDynamic(this, &UGolfHudWidget::HandleHoleRestored);
	}

	Super::NativeDestruct();
}

FText UGolfHudWidget::GetDayText() const
{
	const UDayCycleSubsystem* dayCycle = GetDayCycleFor(this);
	const int32 day = dayCycle ? dayCycle->GetCurrentDay() : 0;
	const EWeather weather = UWeatherSubsystem::GetWeather(day);
	return FText::FromString(weather == EWeather::Sunny ? FString::Printf(TEXT("Day %d"), day)
		: FString::Printf(TEXT("Day %d, %s"), day, *UWeatherSubsystem::GetName(weather).ToString().ToLower()));
}

FText UGolfHudWidget::GetCashText() const
{
	const UCourseManager* course = GetCourseFor(this);
	return GolfUI::Dollars(course ? course->GetPlayerCash() : 0);
}

FText UGolfHudWidget::GetPhaseText() const
{
	const UDayCycleSubsystem* dayCycle = GetDayCycleFor(this);
	if (!dayCycle)
	{
		return FText::GetEmpty();
	}
	switch (dayCycle->GetCurrentPhase())
	{
	case EDayPhase::MorningPrep: return FText::FromString(TEXT("Getting ready"));
	case EDayPhase::OpenHours:   return FText::FromString(TEXT("Open"));
	default:                     return FText::FromString(TEXT("Closed"));
	}
}

FText UGolfHudWidget::GetTimeText() const
{
	const UDayCycleSubsystem* dayCycle = GetDayCycleFor(this);
	return FText::FromString(FString::Printf(TEXT("%s"), dayCycle ? *dayCycle->GetFormattedTime() : TEXT("--")));
}

FText UGolfHudWidget::GetCloseTimerText() const
{
	const UDayCycleSubsystem* dayCycle = GetDayCycleFor(this);
	return FText::FromString(FString::Printf(TEXT("Close Time: %d"), dayCycle ? FMath::RoundToInt(dayCycle->GetCloseElapsedMinutes()) : 0));
}

void UGolfHudWidget::HandlePhaseChanged(EDayPhase newPhase)
{
	PaintPhasePill(this);
	const UDayCycleSubsystem* dayCycle = GetDayCycleFor(this);
	switch (newPhase)
	{
	case EDayPhase::MorningPrep:
	{
		const UGameInstance* gameInstance = GetGameInstance();
		const UGuestSystem* guests = gameInstance ? gameInstance->GetSubsystem<UGuestSystem>() : nullptr;
		ShowBanner(this, FString::Printf(TEXT("Day %d"), dayCycle ? dayCycle->GetCurrentDay() : 1), guests && !guests->GetNightNote().IsEmpty() ? guests->GetNightNote() : FString(TEXT("Tidy the course before we open at 7")));
	}
		break;
	case EDayPhase::OpenHours:
		ShowBanner(this, dayCycle && UGuestSystem::IsTournamentDay(dayCycle->GetCurrentDay()) ? TEXT("Tournament day!") : TEXT("We're open!"),
			dayCycle && UGuestSystem::IsTournamentDay(dayCycle->GetCurrentDay()) ? TEXT("The whole county came to play") : TEXT("Golfers are on their way"));
		break;
	default:
		ShowBanner(this, TEXT("Closed for the day"), TEXT("Write up the day at the report desk"));
		break;
	}
	OnStateChanged();
}

void UGolfHudWidget::HandleRoomBuilt(FName roomID)
{
	const UGameInstance* gameInstance = UGameplayStatics::GetGameInstance(this);
	const UClubhouseSystem* clubhouse = gameInstance ? gameInstance->GetSubsystem<UClubhouseSystem>() : nullptr;
	if (const URoomData* room = clubhouse ? clubhouse->GetRoomData(roomID) : nullptr)
	{
		ShowBanner(this, FString::Printf(TEXT("%s is open!"), *room->displayName.ToString()), TEXT("Pick furniture at the catalogue stand"));
	}
}

void UGolfHudWidget::HandleHoleRestored(int32 holeNumber)
{
	const UCourseManager* course = GetCourseFor(this);
	if (!course)
	{
		return;
	}
	motion.restored.Add(FString::Printf(TEXT("Hole %d is restored!|%s is back to its best"), holeNumber, *course->GetHoleName(holeNumber)));
}

void UGolfHudWidget::HandleDayEnded()
{
	OnStateChanged();
}

void UGolfHudWidget::HandleCashChanged(int32 newCash)
{
	const int32 change = newCash - motion.lastCash;
	motion.lastCash = newCash;
	if (UTextBlock* pop = change != 0 ? Cast<UTextBlock>(GetWidgetFromName(TEXT("CashPop"))) : nullptr)
	{
		pop->SetText(FText::FromString((change > 0 ? TEXT("+") : TEXT("")) + GolfUI::Dollars(change).ToString()));
		pop->SetColorAndOpacity(FSlateColor(change > 0 ? GolfUI::Hex(TEXT("B7E57C")) : GolfUI::Hex(TEXT("FF9C78"))));
		motion.cashPop = 0.0f;
	}
	OnStateChanged();
}
