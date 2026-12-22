// GoalSystem.cpp

#include "Systems/GoalSystem.h"
#include "Systems/CourseCoverageSubsystem.h"
#include "Systems/CourseManager.h"
#include "Systems/GardenSystem.h"
#include "Systems/GuestSystem.h"
#include "Systems/HazardSystem.h"
#include "Data/GolfData.h"
#include "Data/GolfSaveGame.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

void UGoalSystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Collection.InitializeDependency<UCourseManager>();
	UHazardSystem* hazards = Collection.InitializeDependency<UHazardSystem>();
	UGardenSystem* garden = Collection.InitializeDependency<UGardenSystem>();
	Collection.InitializeDependency<UGuestSystem>();
	Super::Initialize(Collection);

	if (hazards)
	{
		hazards->onHazardTended.AddDynamic(this, &UGoalSystem::HandleHazardTended);
	}
	if (garden)
	{
		garden->onWeedPulled.AddDynamic(this, &UGoalSystem::HandleWeedPulled);
	}
	StartNewDay();
}

void UGoalSystem::Deinitialize()
{
	if (UGameInstance* gameInstance = GetGameInstance())
	{
		if (UHazardSystem* hazards = gameInstance->GetSubsystem<UHazardSystem>())
		{
			hazards->onHazardTended.RemoveDynamic(this, &UGoalSystem::HandleHazardTended);
		}
		if (UGardenSystem* garden = gameInstance->GetSubsystem<UGardenSystem>())
		{
			garden->onWeedPulled.RemoveDynamic(this, &UGoalSystem::HandleWeedPulled);
		}
	}
	Super::Deinitialize();
}

void UGoalSystem::StartNewDay()
{
	goals.Reset();

	UGameInstance* gameInstance = GetGameInstance();
	const UCourseManager* course = gameInstance ? gameInstance->GetSubsystem<UCourseManager>() : nullptr;
	const UHazardSystem* hazards = gameInstance ? gameInstance->GetSubsystem<UHazardSystem>() : nullptr;
	const UGuestSystem* guests = gameInstance ? gameInstance->GetSubsystem<UGuestSystem>() : nullptr;
	if (!course || !hazards || !guests)
	{
		return;
	}

	TArray<int32> playable;
	int32 expectedGuests = 0;
	float satisfactionSum = 0.0f;
	for (const int32 holeNumber : course->GetUnlockedHoleNumbers())
	{
		const UHoleData* hole = course->GetHoleData(holeNumber);
		if (hole && hole->countsForRevenue)
		{
			playable.Add(holeNumber);
			expectedGuests += guests->GetExpectedGuests(holeNumber);
			satisfactionSum += guests->GetHoleSatisfaction(holeNumber);
		}
	}
	if (playable.Num() == 0)
	{
		return;
	}

	// Mowing: one of the three fairways that need it most, so it is not the same hole every day.
	{
		playable.Sort([course](int32 a, int32 b)
		{
			return course->GetCondition(a, EConditionStat::Fairway) < course->GetCondition(b, EConditionStat::Fairway);
		});
		FDailyGoal goal;
		goal.type = EGoalType::MowHole;
		goal.holeNumber = playable[FMath::RandHelper(FMath::Min(3, playable.Num()))];
		goal.target = mowCoveragePercent;
		goal.rewardCash = mowReward;
		goals.Add(goal);
	}

	// One tidying goal: hazards or weeds, whichever exist (a coin flip when both do).
	const UGardenSystem* garden = gameInstance->GetSubsystem<UGardenSystem>();
	const int32 needCare = hazards->GetAttentionCount();
	const int32 weeds = garden ? garden->GetWeedCount() : 0;
	if (weeds > 0 && (needCare == 0 || FMath::RandBool()))
	{
		FDailyGoal goal;
		goal.type = EGoalType::PullWeeds;
		goal.target = FMath::Min(weeds, 5);
		goal.rewardCash = weedReward;
		goals.Add(goal);
	}
	else if (needCare > 0)
	{
		FDailyGoal goal;
		goal.type = EGoalType::TendHazards;
		goal.target = FMath::Min(needCare, 3);
		goal.rewardCash = goal.target * hazardRewardEach;
		goals.Add(goal);
	}

	// One guest-facing goal, just above what the course would do if left alone.
	FDailyGoal guestGoal;
	const float averageSatisfaction = satisfactionSum / playable.Num();
	if (averageSatisfaction < 0.9f && FMath::RandBool())
	{
		guestGoal.type = EGoalType::Satisfaction;
		guestGoal.target = FMath::Min(95, (FMath::FloorToInt(averageSatisfaction * 20.0f) + 1) * 5);
		guestGoal.rewardReputation = satisfactionReputation;
	}
	else
	{
		guestGoal.type = EGoalType::Guests;
		// A course that is already nearly perfect cannot draw more, so match the forecast instead.
		guestGoal.target = expectedGuests + (averageSatisfaction < 0.9f ? 1 : 0);
		guestGoal.rewardCash = guestsReward;
	}
	goals.Add(guestGoal);

	if (goals.Num() > maxGoalsPerDay)
	{
		goals.SetNum(maxGoalsPerDay);
	}
	onGoalsChanged.Broadcast();
}

void UGoalSystem::HandleHazardTended(int32 holeNumber)
{
	CountOne(EGoalType::TendHazards);
}

void UGoalSystem::HandleWeedPulled(int32 holeNumber)
{
	CountOne(EGoalType::PullWeeds);
}

void UGoalSystem::CountOne(EGoalType type)
{
	for (FDailyGoal& goal : goals)
	{
		if (goal.type == type && goal.progress < goal.target)
		{
			++goal.progress;
			goal.isComplete = goal.progress >= goal.target;
			onGoalsChanged.Broadcast();
			return;
		}
	}
}

int32 UGoalSystem::EvaluateDay(const FGuestDayResult& result)
{
	UGameInstance* gameInstance = GetGameInstance();
	UWorld* world = gameInstance ? gameInstance->GetWorld() : nullptr;
	const UCourseCoverageSubsystem* coverage = world ? world->GetSubsystem<UCourseCoverageSubsystem>() : nullptr;

	int32 cash = 0;
	float reputation = 0.0f;
	for (FDailyGoal& goal : goals)
	{
		switch (goal.type)
		{
		case EGoalType::MowHole:
			// The coverage subsystem measured the mask when the Close phase began, just before this.
			goal.progress = coverage
				? FMath::RoundToInt(coverage->GetLastCoverage(goal.holeNumber, EConditionStat::Fairway) * 100.0f) : 0;
			break;
		case EGoalType::Guests:
			goal.progress = result.guests;
			break;
		case EGoalType::Satisfaction:
			goal.progress = FMath::RoundToInt(result.satisfaction * 100.0f);
			break;
		case EGoalType::TendHazards:
		case EGoalType::PullWeeds:
			break;   // counted live
		}

		goal.isComplete = goal.progress >= goal.target;
		if (goal.isComplete)
		{
			cash += goal.rewardCash;
			reputation += goal.rewardReputation;
		}
		UE_LOG(LogTemp, Display, TEXT("[Goals] %s: %s"),
			*GetGoalText(goal).ToString(), goal.isComplete ? TEXT("done") : TEXT("missed"));
	}

	if (reputation > 0.0f && gameInstance)
	{
		if (UGuestSystem* guests = gameInstance->GetSubsystem<UGuestSystem>())
		{
			guests->AddReputation(reputation);
		}
	}
	onGoalsChanged.Broadcast();
	return cash;
}

FText UGoalSystem::GetGoalText(const FDailyGoal& goal) const
{
	switch (goal.type)
	{
	case EGoalType::MowHole:
		return FText::Format(NSLOCTEXT("Goals", "Mow", "Mow {0}% of hole {1}'s fairway"),
			goal.target, goal.holeNumber);
	case EGoalType::TendHazards:
		return FText::Format(NSLOCTEXT("Goals", "Tend", "Rake or clean {1} {1}|plural(one=hazard,other=hazards) ({0}/{1})"),
			goal.progress, goal.target);
	case EGoalType::PullWeeds:
		return FText::Format(NSLOCTEXT("Goals", "Weeds", "Pull {1} {1}|plural(one=weed,other=weeds) ({0}/{1})"),
			goal.progress, goal.target);
	case EGoalType::Guests:
		return FText::Format(NSLOCTEXT("Goals", "Guests", "Welcome {0} guests"), goal.target);
	case EGoalType::Satisfaction:
		return FText::Format(NSLOCTEXT("Goals", "Satisfaction", "Reach {0}% satisfaction"), goal.target);
	}
	return FText::GetEmpty();
}

FText UGoalSystem::GetGoalsSummary() const
{
	FString lines;
	for (const FDailyGoal& goal : goals)
	{
		if (!lines.IsEmpty())
		{
			lines += TEXT("\n");
		}
		lines += goal.isComplete ? TEXT("[x] ") : TEXT("[ ] ");
		lines += GetGoalText(goal).ToString();
	}
	return FText::FromString(lines);
}

void UGoalSystem::ClearGoals()
{
	goals.Reset();
	onGoalsChanged.Broadcast();
}

// ---------------------------------------------------------------- Save and load

void UGoalSystem::ResetToNewGame()
{
	// Runs after Course, Guest and Hazard have been reset, so the roll reads day 1 values.
	StartNewDay();
}

void UGoalSystem::WriteToSave(UGolfSaveGame& save) const
{
	save.goals = goals;
}

void UGoalSystem::ReadFromSave(const UGolfSaveGame& save)
{
	if (save.goals.Num() == 0)
	{
		StartNewDay();   // saved before goals existed
		return;
	}
	goals = save.goals;
	onGoalsChanged.Broadcast();
}
