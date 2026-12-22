#include "UI/GolfHudWidget.h"
#include "UI/GolfUIManager.h"
#include "Systems/CourseManager.h"
#include "Systems/DayCycleSubsystem.h"
#include "Systems/GardenSystem.h"
#include "Systems/GoalSystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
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
	}
	RefreshGoals();

	OnStateChanged();
}

void UGolfHudWidget::BuildGoalsText()
{
	UCanvasPanel* canvas = WidgetTree ? Cast<UCanvasPanel>(WidgetTree->RootWidget) : nullptr;
	if (!canvas || goalsText)
	{
		return;
	}
	goalsText = WidgetTree->ConstructWidget<UTextBlock>();
	goalsText->SetJustification(ETextJustify::Right);
	FSlateFontInfo font = goalsText->GetFont();
	font.Size = 18;
	goalsText->SetFont(font);
	goalsText->SetShadowOffset(FVector2D(1.0, 1.0));
	goalsText->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.6f));

	UCanvasPanelSlot* canvasSlot = canvas->AddChildToCanvas(goalsText);
	canvasSlot->SetAnchors(FAnchors(1.0f, 0.0f));
	canvasSlot->SetAlignment(FVector2D(1.0, 0.0));
	canvasSlot->SetPosition(FVector2D(-20.0, 20.0));
	canvasSlot->SetAutoSize(true);
}

void UGolfHudWidget::RefreshGoals()
{
	const UGameInstance* gameInstance = UGameplayStatics::GetGameInstance(this);
	const UGoalSystem* goals = gameInstance ? gameInstance->GetSubsystem<UGoalSystem>() : nullptr;
	const UGardenSystem* garden = gameInstance ? gameInstance->GetSubsystem<UGardenSystem>() : nullptr;
	if (!goalsText || !goals || !garden)
	{
		return;
	}
	FString text;
	const FString summary = goals->GetGoalsSummary().ToString();
	if (!summary.IsEmpty())
	{
		text = TEXT("Today's goals\n") + summary;
	}
	if (garden->GetCompost() > 0)
	{
		text += FString::Printf(TEXT("%sCompost: %d"), text.IsEmpty() ? TEXT("") : TEXT("\n\n"), garden->GetCompost());
	}
	goalsText->SetText(FText::FromString(text));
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
	}
	if (UDayCycleSubsystem* dayCycle = GetDayCycleFor(this))
	{
		dayCycle->onPhaseChanged.RemoveDynamic(this, &UGolfHudWidget::HandlePhaseChanged);
		dayCycle->onDayEnded.RemoveDynamic(this, &UGolfHudWidget::HandleDayEnded);
	}
	if (UCourseManager* course = GetCourseFor(this))
	{
		course->onCashChanged.RemoveDynamic(this, &UGolfHudWidget::HandleCashChanged);
	}

	Super::NativeDestruct();
}

FText UGolfHudWidget::GetDayText() const
{
	const UDayCycleSubsystem* dayCycle = GetDayCycleFor(this);
	return FText::FromString(FString::Printf(TEXT("Day: %d"), dayCycle ? dayCycle->GetCurrentDay() : 0));
}

FText UGolfHudWidget::GetCashText() const
{
	const UCourseManager* course = GetCourseFor(this);
	return FText::FromString(FString::Printf(TEXT("Cash: $%d"), course ? course->GetPlayerCash() : 0));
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
	case EDayPhase::MorningPrep: return FText::FromString(TEXT("Closed - Prep"));
	case EDayPhase::OpenHours:   return FText::FromString(TEXT("Open"));
	default:                     return FText::FromString(TEXT("Closed"));
	}
}

FText UGolfHudWidget::GetTimeText() const
{
	const UDayCycleSubsystem* dayCycle = GetDayCycleFor(this);
	return FText::FromString(FString::Printf(TEXT("Time: %s"), dayCycle ? *dayCycle->GetFormattedTime() : TEXT("--")));
}

FText UGolfHudWidget::GetCloseTimerText() const
{
	const UDayCycleSubsystem* dayCycle = GetDayCycleFor(this);
	return FText::FromString(FString::Printf(TEXT("Close Time: %d"), dayCycle ? FMath::RoundToInt(dayCycle->GetCloseElapsedMinutes()) : 0));
}

void UGolfHudWidget::HandlePhaseChanged(EDayPhase newPhase)
{
	OnStateChanged();
}

void UGolfHudWidget::HandleDayEnded()
{
	OnStateChanged();
}

void UGolfHudWidget::HandleCashChanged(int32 newCash)
{
	OnStateChanged();
}
