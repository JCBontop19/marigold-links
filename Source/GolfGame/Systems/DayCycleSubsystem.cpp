// DayCycleSubsystem.cpp

#include "Systems/DayCycleSubsystem.h"
#include "Data/GolfSaveGame.h"
#include "Systems/CourseManager.h"
#include "Systems/StaffSystem.h"
#include "Systems/GuestSystem.h"
#include "Systems/HazardSystem.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"

void UDayCycleSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Collection.InitializeDependency<UCourseManager>();
	Collection.InitializeDependency<UStaffSystem>();
	Collection.InitializeDependency<UGuestSystem>();
	Collection.InitializeDependency<UHazardSystem>();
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
	const FGuestDayResult guestResult = guestSystem->ProcessDay();
	const int32 revenue = guestResult.revenue;
	const int32 wages = staff->GetTotalWages();

	// Maintenance first, then natural decay (order matters because conditions clamp at 1.0).
	const TMap<int32, float> effects = staff->GetMaintenanceEffects();
	for (const TPair<int32, float>& effect : effects)
	{
		course->ApplyConditionChange(effect.Key, EConditionStat::Fairway, effect.Value);
		course->ApplyConditionChange(effect.Key, EConditionStat::Rough, effect.Value);
		course->ApplyConditionChange(effect.Key, EConditionStat::Green, effect.Value);
	}

	for (const int32 holeNumber : course->GetUnlockedHoleNumbers())
	{
		course->ApplyConditionChange(holeNumber, EConditionStat::Fairway, naturalDecayAmount);
		course->ApplyConditionChange(holeNumber, EConditionStat::Rough, naturalDecayAmount);
		course->ApplyConditionChange(holeNumber, EConditionStat::Green, naturalDecayAmount);
	}

	const int32 net = revenue - wages;
	course->AddCash(net);

	FDayReport report;
	report.day = currentDay;
	report.revenue = revenue;
	report.wages = wages;
	report.net = net;
	report.guests = guestResult.guests;
	report.satisfaction = guestResult.satisfaction;
	report.reputation = guestResult.reputation;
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
		if (UHazardSystem* hazards = gameInstance->GetSubsystem<UHazardSystem>())
		{
			hazards->StartNewDay();
		}
	}

	SetPhase(EDayPhase::MorningPrep);
	onDayStarted.Broadcast(currentDay);
	return true;
}

FString UDayCycleSubsystem::GetFormattedTime() const
{
	const int32 totalMinutes = FMath::FloorToInt(currentTimeMinutes) % 1440;
	const int32 hour24 = totalMinutes / 60;
	const int32 minute = totalMinutes % 60;
	const int32 hour12 = (hour24 % 12 == 0) ? 12 : (hour24 % 12);
	return FString::Printf(TEXT("%d:%02d %s"), hour12, minute, hour24 < 12 ? TEXT("AM") : TEXT("PM"));
}

// ---------------------------------------------------------------- Save and load

void UDayCycleSubsystem::WriteToSave(UGolfSaveGame& save) const
{
	save.currentDay = currentDay;
	save.currentTimeMinutes = currentTimeMinutes;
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
