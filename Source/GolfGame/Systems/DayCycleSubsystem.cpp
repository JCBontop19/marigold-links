// DayCycleSubsystem.cpp

#include "Systems/DayCycleSubsystem.h"
#include "Data/GolfSaveGame.h"
#include "Systems/CourseManager.h"
#include "Systems/StaffSystem.h"
#include "Systems/GuestSystem.h"
#include "Systems/ExtrasSystem.h"
#include "Systems/ClubhouseSystem.h"
#include "Data/GolfData.h"
#include "Systems/HazardSystem.h"
#include "Systems/CourseJobsSystem.h"
#include "World/WeatherSubsystem.h"
#include "Systems/GardenSystem.h"
#include "Systems/GoalSystem.h"
#include "Systems/MachineSystem.h"
#include "HAL/IConsoleManager.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"

void UDayCycleSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Collection.InitializeDependency<UCourseManager>();
	Collection.InitializeDependency<UStaffSystem>();
	Collection.InitializeDependency<UGuestSystem>();
	Collection.InitializeDependency<UHazardSystem>();
	Collection.InitializeDependency<UGoalSystem>();
	Super::Initialize(Collection);

	currentDay = 1;
	currentTimeMinutes = dayStartMinutes;
	closeElapsedMinutes = 0.0f;
	currentPhase = EDayPhase::MorningPrep;
	lastReport = FDayReport();
	tickAccumulator = 0.0f;
}

void UDayCycleSubsystem::Tick(float deltaTime)
{
	// IsTickableWhenPaused() is not honored for an object that has no world (a GameInstance
	// subsystem has none), so the clock must check the pause state itself. The pause menu and the
	// panels all pause the game. No world (for example mid level-load) also means no time passes.
	UGameInstance* gameInstance = GetGameInstance();
	const UWorld* world = gameInstance ? gameInstance->GetWorld() : nullptr;
	if (!world || world->IsPaused())
	{
		return;
	}

	// No time passes on the main menu (or any level that is not the course).
	if (UGameplayStatics::GetCurrentLevelName(world, true) != courseLevelName)
	{
		return;
	}

	if (tickIntervalSeconds <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	tickAccumulator += deltaTime;
	while (tickAccumulator >= tickIntervalSeconds)
	{
		tickAccumulator -= tickIntervalSeconds;
		AdvanceOneTick();
	}
}

void UDayCycleSubsystem::AdvanceOneTick()
{
	if (currentPhase != EDayPhase::Close)
	{
		currentTimeMinutes += minutesPerTick;

		if (currentTimeMinutes >= closeStartMinutes)
		{
			SetPhase(EDayPhase::Close);
			RunCloseProcessing();
		}
		else if (currentTimeMinutes >= openStartMinutes)
		{
			if (currentPhase != EDayPhase::OpenHours)
			{
				SetPhase(EDayPhase::OpenHours);
			}
		}
		else
		{
			if (currentPhase != EDayPhase::MorningPrep)
			{
				SetPhase(EDayPhase::MorningPrep);
			}
		}
	}
	else
	{
		// The clock is frozen during Close; only the midnight countdown advances.
		closeElapsedMinutes += minutesPerTick;
		if (closeElapsedMinutes >= closeDeadlineMinutes)
		{
			TriggerMidnightPenalty();
		}
	}
}

void UDayCycleSubsystem::SetPhase(EDayPhase newPhase)
{
	currentPhase = newPhase;
	onPhaseChanged.Broadcast(currentPhase);
}

void UDayCycleSubsystem::RunCloseProcessing()
{
	UGameInstance* gameInstance = GetGameInstance();
	UCourseManager* course = gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr;
	UStaffSystem* staff = gameInstance ? gameInstance->GetSubsystem<UStaffSystem>() : nullptr;
	UGuestSystem* guestSystem = gameInstance ? gameInstance->GetSubsystem<UGuestSystem>() : nullptr;
	if (!course || !staff || !guestSystem)
	{
		UE_LOG(LogTemp, Error, TEXT("DayCycle: missing CourseManager, StaffSystem or GuestSystem during close processing"));
		return;
	}

	// Guests play on the course as it stands now, before maintenance and decay change it.
	FGuestDayResult guestResult = guestSystem->ProcessDay();
	const int32 revenue = guestResult.revenue;
	const int32 wages = staff->GetTotalWages();

	// Maintenance first, then natural decay (order matters because conditions clamp at 1.0).
	const TMap<int32, float> effects = staff->GetMaintenanceEffects();
	for (const TPair<int32, float>& effect : effects)
	{
		if (UCourseJobsSystem* jobs = gameInstance->GetSubsystem<UCourseJobsSystem>())
		{
			jobs->TidyHole(effect.Key);
		}
		course->ApplyConditionChange(effect.Key, EConditionStat::Fairway, effect.Value);
		course->ApplyConditionChange(effect.Key, EConditionStat::Rough, effect.Value);
		course->ApplyConditionChange(effect.Key, EConditionStat::Green, effect.Value);
	}

	// Sprinklers keep the grass from drying out.
	const UMachineSystem* bought = gameInstance->GetSubsystem<UMachineSystem>();
	const float dryness = bought && bought->HasUpgrade(TEXT("Sprinklers")) ? 0.75f : 1.0f;
	for (const int32 holeNumber : course->GetUnlockedHoleNumbers())
	{
		// A restored hole has strong roots and wears more slowly.
		// Rain gives a little back.
		const float decay = (course->IsRestored(holeNumber) ? restoredDecayAmount : naturalDecayAmount) * dryness
			+ (UWeatherSubsystem::GetWeather(currentDay) == EWeather::Rain ? UWeatherSubsystem::rainRestore : 0.0f);
		course->ApplyConditionChange(holeNumber, EConditionStat::Fairway, decay);
		course->ApplyConditionChange(holeNumber, EConditionStat::Rough, decay);
		course->ApplyConditionChange(holeNumber, EConditionStat::Green, decay);
	}


	int32 restoredSoFar = course->GetRestoredCount();
	const TArray<int32> restored = course->CheckRestoredHoles();
	guestResult.restoredToday = restored.Num();
	UGoalSystem* goals = gameInstance->GetSubsystem<UGoalSystem>();
	const int32 goalBonus = goals ? goals->EvaluateDay(guestResult) : 0;

	const UClubhouseSystem* clubhouse = gameInstance->GetSubsystem<UClubhouseSystem>();
	const int32 clubhouseIncome = clubhouse ? clubhouse->GetDailyIncome(guestResult.guests) : 0;
	const int32 serviceIncome = staff->GetServiceIncome(guestResult.guests);   // before anybody's mood changes

	FDayReport report;
	report.day = currentDay;
	report.guests = guestResult.guests;
	guestSystem->FinishReport(report);
	if (UExtrasSystem* extras = gameInstance->GetSubsystem<UExtrasSystem>())
	{
		extras->FinishReport(report);
	}
	for (const int32 holeNumber : restored)
	{
		report.restoredBonus += UCourseManager::restoredReward;
		++restoredSoFar;
		report.news.Add(FString::Printf(TEXT("Hole %d, %s, is restored"), holeNumber, *course->GetHoleName(holeNumber)));
		const FString opened = course->GetOpenedBy(restoredSoFar);
		if (!opened.IsEmpty())
		{
			report.news.Add(TEXT("New to buy: ") + opened);
		}
	}
	staff->FinishDay(report.news);

	const int32 net = revenue + clubhouseIncome + serviceIncome + report.memberDues + report.rangeIncome + report.cartIncome + report.snackIncome + report.restoredBonus + report.tournamentPrize
		- wages - report.runningCosts + goalBonus;
	course->AddCash(net);
	staff->LeaveUnpaid(course->GetPlayerCash(), report.news);
	report.revenue = revenue;
	report.wages = wages;
	report.net = net;
	report.goalBonus = goalBonus;
	report.clubhouseIncome = clubhouseIncome + serviceIncome;
	report.satisfaction = guestResult.satisfaction;
	report.reputation = guestSystem->GetReputation();   // includes any goal bonus
	lastReport = report;

	onDayReportReady.Broadcast(lastReport);
	onDayEnded.Broadcast();
}

void UDayCycleSubsystem::TriggerMidnightPenalty()
{
	onMidnightPenaltyTriggered.Broadcast();

	UGameInstance* gameInstance = GetGameInstance();
	if (UCourseManager* course = gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr)
	{
		course->AddCash(-midnightCashPenalty);
	}
	if (UStaffSystem* staff = gameInstance ? gameInstance->GetSubsystem<UStaffSystem>() : nullptr)
	{
		staff->ApplyMoralePenalty(midnightMoralePenalty);
	}

	CloseOutDay();
}

bool UDayCycleSubsystem::CloseOutDay()
{
	if (currentPhase != EDayPhase::Close)
	{
		UE_LOG(LogTemp, Warning, TEXT("DayCycle: CloseOutDay called outside the Close phase"));
		return false;
	}

	++currentDay;
	currentTimeMinutes = dayStartMinutes;
	closeElapsedMinutes = 0.0f;
	tickAccumulator = 0.0f;

	// Roll the new day's hazards before anything else (the autosave included) looks at them.
	if (UGameInstance* gameInstance = GetGameInstance())
	{
		if (UGuestSystem* guests = gameInstance->GetSubsystem<UGuestSystem>())
		{
			guests->ProcessNight();
		}
		if (UHazardSystem* hazards = gameInstance->GetSubsystem<UHazardSystem>())
		{
			hazards->StartNewDay();
		}
		if (UCourseJobsSystem* jobs = gameInstance->GetSubsystem<UCourseJobsSystem>())
		{
			jobs->StartNewDay();
		}
		if (UExtrasSystem* extras = gameInstance->GetSubsystem<UExtrasSystem>())
		{
			extras->StartDay();
		}
		if (UGardenSystem* garden = gameInstance->GetSubsystem<UGardenSystem>())
		{
			garden->StartNewDay();
		}
		// After the hazards and weeds, so the goals can ask for work that exists today.
		if (UGoalSystem* goals = gameInstance->GetSubsystem<UGoalSystem>())
		{
			goals->StartNewDay();
		}
	}

	SetPhase(EDayPhase::MorningPrep);
	if (UMachineSystem* machines = GetGameInstance() ? GetGameInstance()->GetSubsystem<UMachineSystem>() : nullptr)
	{
		machines->PutAllInBarn();   // before the event, because the autosave listens to it
	}
	onDayStarted.Broadcast(currentDay);
	onMorningReady.Broadcast(currentDay);
	return true;
}

float UDayCycleSubsystem::GetCurrentTimeMinutes() const
{
	return previewMinutes >= 0.0f ? previewMinutes : GetClockMinutes();
}

float UDayCycleSubsystem::GetClockMinutes() const
{
	if (currentPhase == EDayPhase::Close || tickIntervalSeconds <= KINDA_SMALL_NUMBER)
	{
		return currentTimeMinutes;   // the clock is frozen while the day is being closed
	}
	const float part = FMath::Clamp(tickAccumulator / tickIntervalSeconds, 0.0f, 1.0f);
	return FMath::Min(currentTimeMinutes + part * minutesPerTick, closeStartMinutes);
}

FString UDayCycleSubsystem::GetFormattedTime() const
{
	const int32 totalMinutes = FMath::FloorToInt(GetCurrentTimeMinutes()) % 1440;
	const int32 hour24 = totalMinutes / 60;
	const int32 minute = totalMinutes % 60;
	const int32 hour12 = (hour24 % 12 == 0) ? 12 : (hour24 % 12);
	return FString::Printf(TEXT("%d:%02d %s"), hour12, minute, hour24 < 12 ? TEXT("AM") : TEXT("PM"));
}

// ---------------------------------------------------------------- Save and load

void UDayCycleSubsystem::WriteToSave(UGolfSaveGame& save) const
{
	save.currentDay = currentDay;
	save.currentTimeMinutes = GetClockMinutes();
	save.closeElapsedMinutes = closeElapsedMinutes;
	save.currentPhase = currentPhase;
	save.lastReport = lastReport;
}

void UDayCycleSubsystem::ReadFromSave(const UGolfSaveGame& save)
{
	currentDay = save.currentDay;
	currentTimeMinutes = save.currentTimeMinutes;
	closeElapsedMinutes = save.closeElapsedMinutes;
	currentPhase = save.currentPhase;
	lastReport = save.lastReport;
	tickAccumulator = 0.0f;
	if (currentPhase != EDayPhase::Close)
	{
		// Split the saved time into whole steps and the part of a step already gone.
		const float past = FMath::Fmod(FMath::Max(0.0f, currentTimeMinutes), static_cast<float>(minutesPerTick));
		currentTimeMinutes -= past;
		tickAccumulator = past / minutesPerTick * tickIntervalSeconds;
	}
}

void UDayCycleSubsystem::ResetToNewGame()
{
	// Sets fields directly (no onDayStarted), so it does not trigger an autosave.
	currentDay = 1;
	currentTimeMinutes = dayStartMinutes;
	closeElapsedMinutes = 0.0f;
	currentPhase = EDayPhase::MorningPrep;
	lastReport = FDayReport();
	tickAccumulator = 0.0f;
}

// ---------------------------------------------------------------- Testing

void UDayCycleSubsystem::DebugSkipToClose()
{
	for (int32 i = 0; i < 200 && currentPhase != EDayPhase::Close; ++i)
	{
		AdvanceOneTick();
	}
}

static FAutoConsoleCommandWithWorld GolfSkipToCloseCmd(
	TEXT("golf.SkipToClose"),
	TEXT("golf.SkipToClose: jump to 7 PM and run the end of the day."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* world)
	{
		UGameInstance* gameInstance = world ? world->GetGameInstance() : nullptr;
		if (UDayCycleSubsystem* dayCycle = gameInstance ? gameInstance->GetSubsystem<UDayCycleSubsystem>() : nullptr)
		{
			dayCycle->DebugSkipToClose();
		}
	}));
